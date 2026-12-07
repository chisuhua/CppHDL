// examples/riscv-full-soc/tests/test_full_soc_l2.cpp
//
// **SoC 级 L2 的组件级判据**（change `rv32i-full-l2-dram-2026-12` · **b2/b3** 批 · T3.2）
//
// ## 判什么
//
// | 判据 | 内容 | 手推依据 |
// |---|---|---|
// | **J1** | 一次 4-beat 写 ⇒ ⇒ DRAM 侧收到 **4 笔同值写**（写穿）⇒ 且上游 `bvalid` **严格晚于**最后一笔写 | ADR-086 **D3**（write-through）+ **D2**（写完成后再应答）|
// | **J2** | 一次 4-beat 读（**未命中**）⇒ ⇒ DRAM 侧收到 **4 笔读请求**（取行）⇒ ⇒ 4 个 R beat **逐个**返回**手推值** | 行 16 B ⇒ 一次取满 4 字 |
// | **J3** | **再次**读同一行 ⇒ ⇒ DRAM 侧**不再**收到读请求 ⇒ ⇒ 命中缓存 | 直接映射 + 段等容 ⇒ 同址必同索引 |
// | **J4** | 写穿之后**再读**同一行 ⇒ ⇒ DRAM 侧**重新**收到读请求（缓存行被**作废**）⇒ ⇒ 返回**写后的新值** | 「**无 dirty**」⇒ 写必作废缓存副本（ADR-086 D3）|
//
// ## 期望值**手推**（禁从仿真输出转录）
//
// · DRAM 的字内容 = `0xA000_0000 + 字下标`（**派生** pattern ⇒ 禁抄输出）；
// · 读 burst（`arlen = 3` ⇒ 4 beat）落在段内偏移 `0x00` ⇒ ⇒ 4 个 beat 依次是
//   `0xA000_0000` / `0xA000_0001` / `0xA000_0002` / `0xA000_0003`（字下标 0..3）；
// · 写 burst 落在段内偏移 `0x40`（字下标 16）⇒ ⇒ 4 笔写的偏移 = `0x40 / 0x44 / 0x48 / 0x4C`
//   ⇒ ⇒ 数据 = `0xDEAD_0000 + beat`（手推常量）；
// · 「**应答在写之后**」= `bvalid` 的拍号 **>** 最后一笔写的拍号（**严格**）⇒ ⇒
//!   ⇒ 若 L2 提前应答（不等 DRAM 落定）⇒ ⇒ 拍号相等或更早 ⇒ ⇒ 红。
//
// ## 判据的**层次**（诚实声明）
//
// · 本文件是**组件级**判据（SoC 装配级判据在 `test_full_interconnect.cpp` 的 U8 与
//   `test_full_soc_dual_parity.cpp`）⇒ ⇒ 本文件**不**代表产品级等价；
// · 「记录型 DRAM」是**测试替身**（test-only）⇒ ⇒ 它观测的是 **L2 的下游私有链路**
//   ⇒ ⇒ 生产实现里的 DRAM 在 `examples/riscv-full-soc/src/rv32i_full_soc_top.h`（SoC 内联
//   `ch_mem`）⇒ ⇒ 两者接口**逐字同型**（本文件的替身即照该接口写）。

#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"

#include "full_soc_l2.h"

#include "axi4/byte_lane.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace {

using ch::core::ch_bool;
using ch::core::ch_mem;
using ch::core::ch_reg;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_uint;
using riscv_full_soc::FullSocL2;

/// DRAM 的**字内容** pattern（**手推**常量 ⇒ 禁抄仿真输出）
constexpr std::uint32_t kDramPattern = 0xA000'0000u;

/// DRAM 容量（= 段大小 = 16 KiB ⇒ 4096 字）
constexpr std::size_t kDramWords = 4096;

/// 写 burst 落的段内偏移（字下标 16 ⇒ 字节偏移 `0x40`）
constexpr std::uint32_t kWriteOff = 0x40u;

/// 写数据的基准（beat i ⇒ `kWriteDataBase + i`）
constexpr std::uint32_t kWriteDataBase = 0xDEAD'0000u;

/// 读 burst 落的段内偏移（字下标 0）
constexpr std::uint32_t kReadOff = 0x00u;

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

/// **记录型 DRAM**（test-only 替身 · 实现 L2 的**下游私有链路**接口）
///
/// 职责：① 记录收到的**写**（偏移 / 合并后的值）② 记录**读请求**笔数
/// ③ 用 `ch_mem`（0 拍 `aread`）供数 ⇒ ⇒ 与生产侧 DRAM 的接口**逐字同型**。
class RecordingDram : public ch::Component {
public:
    __io(
        ch_in<ch_uint<14>> addr{"addr"};
        ch_in<ch_uint<32>> wdata{"wdata"};
        ch_in<ch_uint<4>>  wstrb{"wstrb"};
        ch_in<ch_bool>     we{"we"};
        ch_in<ch_bool>     req{"req"};
        ch_out<ch_uint<32>> rdata{"rdata"};
        // ---- test-only 观测面（**组合**脉冲 ⇒ ⇒ 拍号判据不受「寄存器滞后一拍」影响）----
        ch_out<ch_bool>     obs_wr_now{"obs_wr_now"};     ///< 本拍有写请求
        ch_out<ch_uint<14>> obs_wr_addr{"obs_wr_addr"};    ///< 本拍写的段内偏移（组合）
        ch_out<ch_uint<32>> obs_wr_data{"obs_wr_data"};    ///< 本拍写的合并值（组合）
        ch_out<ch_bool>     obs_rd_now{"obs_rd_now"};     ///< 本拍有读请求
    )

    RecordingDram(ch::Component *parent = nullptr,
                  const std::string &name = "recording_dram")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ⚠️ **初值 = pattern**（手推常量 ⇒ 判据的期望值由它派生 ⇒ 不是抄输出）
        std::vector<std::uint32_t> init(kDramWords, 0u);
        for (std::size_t i = 0; i < kDramWords; ++i) {
            init[i] = kDramPattern + static_cast<std::uint32_t>(i);
        }
        ch_mem<ch_uint<32>, kDramWords> mem{init, "rec_dram_mem"};

        // 字下标 = 段内字节偏移 >> 2（偏移 14 bit ⇒ 字下标 12 bit）
        const auto word_idx = bits<13, 2>(io().addr);
        const ch_bool wr = io().req & io().we;
        const ch_bool rd = io().req & !io().we;

        // 字节写 = **读-改-写**（`ch_mem` 只写整字）
        ch_uint<32> old_word;
        old_word <<= mem.aread(ch_uint<12>(word_idx));
        const auto lane = axi4::detail::byte_lane_mask<32>(io().wstrb);
        const auto merged =
            axi4::detail::byte_lane_apply<32, 32>(old_word, io().wdata, lane);
        mem.write(ch_uint<12>(word_idx), merged, wr);

        io().rdata <<= mem.aread(ch_uint<12>(word_idx));
        io().obs_wr_now <<= wr;
        io().obs_wr_addr <<= io().addr;
        io().obs_wr_data <<= merged;
        io().obs_rd_now <<= rd;
    }
};

/// **L2 + 记录型 DRAM 的装配**（test 侧 harness · L2 的上游 = AXI4 从口）
class L2Harness : public ch::Component {
public:
    __io(
        // ── L2 上游（AXI4 从口 · test 驱动）──
        ch_in<ch_uint<32>> aw_addr{"aw_addr"};
        ch_in<ch_uint<4>>  aw_id{"aw_id"};
        ch_in<ch_uint<4>>  aw_len{"aw_len"};
        ch_in<ch_uint<3>>  aw_size{"aw_size"};
        ch_in<ch_uint<2>>  aw_burst{"aw_burst"};
        ch_in<ch_bool>     aw_valid{"aw_valid"};
        ch_out<ch_bool>    aw_ready{"aw_ready"};

        ch_in<ch_uint<32>> w_data{"w_data"};
        ch_in<ch_uint<4>>  w_strb{"w_strb"};
        ch_in<ch_bool>     w_last{"w_last"};
        ch_in<ch_bool>     w_valid{"w_valid"};
        ch_out<ch_bool>    w_ready{"w_ready"};

        ch_out<ch_uint<4>> bid{"bid"};
        ch_out<ch_uint<2>> bresp{"bresp"};
        ch_out<ch_bool>    bvalid{"bvalid"};
        ch_in<ch_bool>     bready{"bready"};

        ch_in<ch_uint<32>> ar_addr{"ar_addr"};
        ch_in<ch_uint<4>>  ar_id{"ar_id"};
        ch_in<ch_uint<4>>  ar_len{"ar_len"};
        ch_in<ch_uint<3>>  ar_size{"ar_size"};
        ch_in<ch_uint<2>>  ar_burst{"ar_burst"};
        ch_in<ch_bool>     ar_valid{"ar_valid"};
        ch_out<ch_bool>    ar_ready{"ar_ready"};

        ch_out<ch_uint<32>> r_data{"r_data"};
        ch_out<ch_uint<4>>  r_id{"r_id"};
        ch_out<ch_uint<2>>  r_resp{"r_resp"};
        ch_out<ch_bool>     r_last{"r_last"};
        ch_out<ch_bool>     r_valid{"r_valid"};
        ch_in<ch_bool>      r_ready{"r_ready"};

        ch_in<ch_bool>     rst_n{"rst_n"};

        // ---- 观测面（**组合**脉冲）----
        ch_out<ch_bool>     obs_wr_now{"obs_wr_now"};
        ch_out<ch_uint<14>> obs_wr_addr{"obs_wr_addr"};
        ch_out<ch_uint<32>> obs_wr_data{"obs_wr_data"};
        ch_out<ch_bool>     obs_rd_now{"obs_rd_now"};
    )

    L2Harness(ch::Component *parent = nullptr, const std::string &name = "l2_harness")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::ch_layer<FullSocL2> l2{"l2", "FullSocL2"};
        ch::ch_layer<RecordingDram> dram{"dram", "RecordingDram"};

        l2.io().aw_addr <<= io().aw_addr;
        l2.io().aw_id <<= io().aw_id;
        l2.io().aw_len <<= io().aw_len;
        l2.io().aw_size <<= io().aw_size;
        l2.io().aw_burst <<= io().aw_burst;
        l2.io().aw_valid <<= io().aw_valid;
        io().aw_ready <<= l2.io().aw_ready;

        l2.io().w_data <<= io().w_data;
        l2.io().w_strb <<= io().w_strb;
        l2.io().w_last <<= io().w_last;
        l2.io().w_valid <<= io().w_valid;
        io().w_ready <<= l2.io().w_ready;

        io().bid <<= l2.io().bid;
        io().bresp <<= l2.io().bresp;
        io().bvalid <<= l2.io().bvalid;
        l2.io().bready <<= io().bready;

        l2.io().ar_addr <<= io().ar_addr;
        l2.io().ar_id <<= io().ar_id;
        l2.io().ar_len <<= io().ar_len;
        l2.io().ar_size <<= io().ar_size;
        l2.io().ar_burst <<= io().ar_burst;
        l2.io().ar_valid <<= io().ar_valid;
        io().ar_ready <<= l2.io().ar_ready;

        io().r_data <<= l2.io().r_data;
        io().r_id <<= l2.io().r_id;
        io().r_resp <<= l2.io().r_resp;
        io().r_last <<= l2.io().r_last;
        io().r_valid <<= l2.io().r_valid;
        l2.io().r_ready <<= io().r_ready;

        l2.io().rst_n <<= io().rst_n;

        // ── 下游**私有**链路（L2 ↔ DRAM · 不经互连）──
        dram.io().addr <<= l2.io().mem_addr;
        dram.io().wdata <<= l2.io().mem_wdata;
        dram.io().wstrb <<= l2.io().mem_wstrb;
        dram.io().we <<= l2.io().mem_we;
        dram.io().req <<= l2.io().mem_req;
        l2.io().mem_rdata <<= dram.io().rdata;

        io().obs_wr_now <<= dram.io().obs_wr_now;
        io().obs_wr_addr <<= dram.io().obs_wr_addr;
        io().obs_wr_data <<= dram.io().obs_wr_data;
        io().obs_rd_now <<= dram.io().obs_rd_now;
    }
};

/// 一次观测到的写事件
struct WriteEvent {
    std::uint64_t cycle = 0;    ///< 拍号（test 侧计数）
    std::uint32_t addr = 0;     ///< 段内字节偏移
    std::uint32_t data = 0;     ///< 合并后的值
};

/// 发一次 4-beat 读（`arlen = 3` · 段内偏移 `kReadOff`），收集 4 个 R beat 的数据
/// 与本次读期间 DRAM 收到的读请求笔数（都按**组合**观测 ⇒ ⇒ 拍号/笔数精确）。
template <typename Io>
void read_line(Simulator &sim, Io &io, std::vector<std::uint32_t> &beats,
               std::uint32_t &rd_count, std::uint32_t off = kReadOff) {
    beats.clear();
    rd_count = 0;
    sim.set_input_value(io.ar_addr, riscv::kDram.base + off);
    sim.set_input_value(io.ar_id, 0x5u);
    sim.set_input_value(io.ar_len, 0x3u);
    sim.set_input_value(io.ar_size, 0x2u);
    sim.set_input_value(io.ar_burst, 0x1u);
    sim.set_input_value(io.ar_valid, 1u);
    for (int step = 0; step < 64; ++step) {
        sim.eval_combinational();   // settle 组合值（`tick()` 开头才重算 ⇒ 采样前手动一次）
        if (u64(sim.get_port_value(io.obs_rd_now)) != 0u) ++rd_count;
        if (u64(sim.get_port_value(io.r_valid)) != 0u) {
            beats.push_back(static_cast<std::uint32_t>(
                u64(sim.get_port_value(io.r_data))));
        }
        sim.tick(1);
        if (step == 0) sim.set_input_value(io.ar_valid, 0u);
        if (beats.size() == 4u) break;
    }
}

/// 驱动 L2Harness 的**全部** `ch_in` 到空闲态（未驱动输入读到未定义值 ⇒ 判据会「碰巧」通过）
template <typename Io>
void drive_idle(Simulator &sim, Io &io) {
    sim.set_input_value(io.rst_n, 0u);
    sim.set_input_value(io.aw_addr, 0u);
    sim.set_input_value(io.aw_id, 0u);
    sim.set_input_value(io.aw_len, 0u);
    sim.set_input_value(io.aw_size, 0u);
    sim.set_input_value(io.aw_burst, 0u);
    sim.set_input_value(io.aw_valid, 0u);
    sim.set_input_value(io.w_data, 0u);
    sim.set_input_value(io.w_strb, 0u);
    sim.set_input_value(io.w_last, 0u);
    sim.set_input_value(io.w_valid, 0u);
    sim.set_input_value(io.bready, 1u);
    sim.set_input_value(io.ar_addr, 0u);
    sim.set_input_value(io.ar_id, 0u);
    sim.set_input_value(io.ar_len, 0u);
    sim.set_input_value(io.ar_size, 0u);
    sim.set_input_value(io.ar_burst, 0u);
    sim.set_input_value(io.ar_valid, 0u);
    sim.set_input_value(io.r_ready, 1u);
}

}  // namespace

// ===========================================================================
// J1：写穿 + 上游应答**严格晚于** DRAM 写
// ===========================================================================
TEST_CASE("full-soc L2: 写穿 ⇒ DRAM 收到同值写，且 bvalid 严格晚于最后一笔写",
          "[riscv-full-soc][l2][write-through]") {
    ch::ch_device<L2Harness> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // ⚠️ **全部 `ch_in` 显式驱动**（未驱动的输入读到未定义值 ⇒ 期望值会「碰巧」通过）
    drive_idle(sim, io);

    // ── 复位窗口（4 拍）⇒ ⇒ 复位代自增 ⇒ ⇒ 复位前的行全失效 ──
    for (int c = 0; c < 4; ++c) sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);

    // ── 写 burst（4 beat · `awlen = 3` · INCR · 4 byte）──
    //   ⚠️ **AW 与第一个 W 同拍**（AXI 允许 ⇒ ⇒ L2 MUST 用 **AW** 的地址 ⇒ 判据覆盖该形态）
    sim.set_input_value(io.aw_addr, riscv::kDram.base + kWriteOff);
    sim.set_input_value(io.aw_id, 0x3u);
    sim.set_input_value(io.aw_len, 0x3u);
    sim.set_input_value(io.aw_size, 0x2u);
    sim.set_input_value(io.aw_burst, 0x1u);
    sim.set_input_value(io.aw_valid, 1u);
    sim.set_input_value(io.w_data, kWriteDataBase + 0u);
    sim.set_input_value(io.w_strb, 0xFu);
    sim.set_input_value(io.w_last, 0u);
    sim.set_input_value(io.w_valid, 1u);

    std::vector<WriteEvent> writes;
    std::uint64_t bvalid_cycle = 0;
    bool saw_bvalid = false;

    for (std::uint64_t cycle = 0; cycle < 32; ++cycle) {
        // ⚠️ 先 settle 组合值：`tick()` 开头才会 `eval_combinational()`，而本循环在
        //    tick **之前**采样 ⇒ ⇒ 必须先手动重算一次，否则**首拍**读到的是复位期的
        //    陈旧组合值（实测：首个写 beat 被漏记 ⇒ ⇒ 只观察到 3 笔写）。
        sim.eval_combinational();
        // 采样**本拍**组合观测（写请求在**本拍**被呈现 ⇒ ⇒ 拍号精确；
        //   ⚠️ 不能用「计数寄存器」⇒ ⇒ 它滞后一拍 ⇒ ⇒ 「应答晚于写」会退化成相等）
        if (u64(sim.get_port_value(io.obs_wr_now)) != 0u) {
            writes.push_back(WriteEvent{
                cycle,
                static_cast<std::uint32_t>(u64(sim.get_port_value(io.obs_wr_addr))),
                static_cast<std::uint32_t>(u64(sim.get_port_value(io.obs_wr_data)))});
        }
        if (u64(sim.get_port_value(io.bvalid)) != 0u && !saw_bvalid) {
            saw_bvalid = true;
            bvalid_cycle = cycle;
        }

        sim.tick(1);

        // ── 为**下一拍**准备输入（cycle0 已在循环前驱动为 beat0）──
        if (cycle == 0) sim.set_input_value(io.aw_valid, 0u);
        const std::uint64_t nb = cycle + 1;
        if (nb < 4) {
            sim.set_input_value(io.w_data,
                                kWriteDataBase + static_cast<std::uint32_t>(nb));
            sim.set_input_value(io.w_last, nb == 3 ? 1u : 0u);
            sim.set_input_value(io.w_valid, 1u);
        } else {
            sim.set_input_value(io.w_valid, 0u);
        }
        if (saw_bvalid) break;
    }

    // ── J1a：DRAM 侧收到 **4 笔**写（写穿）──
    REQUIRE(writes.size() == 4u);
    for (std::size_t i = 0; i < writes.size(); ++i) {
        INFO("write[" << i << "] cycle=" << writes[i].cycle
                      << " addr=0x" << std::hex << writes[i].addr << std::dec
                      << " data=0x" << std::hex << writes[i].data << std::dec);
        // 手推：偏移 = `0x40 + 4 × beat` · 数据 = `0xDEAD_0000 + beat`
        REQUIRE(writes[i].addr == kWriteOff + 4u * static_cast<std::uint32_t>(i));
        REQUIRE(writes[i].data == kWriteDataBase + static_cast<std::uint32_t>(i));
    }
    // ── J1b：上游应答**严格晚于**最后一笔写（写完成后再应答 · ADR-086 D2）──
    REQUIRE(saw_bvalid);
    INFO("last write cycle=" << writes.back().cycle << " bvalid cycle=" << bvalid_cycle);
    REQUIRE(bvalid_cycle > writes.back().cycle);
}

// ===========================================================================
// J2 / J3 / J4：读路径（miss 取行 → hit → 写后必重取）
// ===========================================================================
TEST_CASE("full-soc L2: 读未命中取行 → 再读命中 → 写后必重取（无 dirty ⇒ 写必作废缓存）",
          "[riscv-full-soc][l2][read-path]") {
    ch::ch_device<L2Harness> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    drive_idle(sim, io);

    for (int c = 0; c < 4; ++c) sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);

    // ── J2：未命中 ⇒ 取行（4 笔读请求）+ 4 个 R beat 的值 = 手推 pattern ──
    std::vector<std::uint32_t> beats;
    std::uint32_t rd_count = 0;
    read_line(sim, io, beats, rd_count);
    REQUIRE(beats.size() == 4u);
    for (std::size_t i = 0; i < beats.size(); ++i) {
        INFO("beat[" << i << "] = 0x" << std::hex << beats[i] << std::dec);
        REQUIRE(beats[i] == kDramPattern + static_cast<std::uint32_t>(i));
    }
    // 手推：取一整行 = **4 笔**读请求（行 16 B = 4 字）
    REQUIRE(rd_count == 4u);

    // ── J3：再读同一行 ⇒ ⇒ **不再**回 DRAM（命中）──
    read_line(sim, io, beats, rd_count);
    REQUIRE(beats.size() == 4u);
    for (std::size_t i = 0; i < beats.size(); ++i) {
        REQUIRE(beats[i] == kDramPattern + static_cast<std::uint32_t>(i));
    }
    REQUIRE(rd_count == 0u);

    // ── 写同一行的 **beat 0**（**单 beat** · `awlen = 0` ⇒ 只有 word0 变）
    //    写穿 ⇒ ⇒ 缓存行**作废**（后续再读必重取）──
    sim.set_input_value(io.aw_addr, riscv::kDram.base + kReadOff);
    sim.set_input_value(io.aw_id, 0x3u);
    sim.set_input_value(io.aw_len, 0x0u);
    sim.set_input_value(io.aw_size, 0x2u);
    sim.set_input_value(io.aw_burst, 0x1u);
    sim.set_input_value(io.aw_valid, 1u);
    sim.set_input_value(io.w_data, 0x1234'5678u);
    sim.set_input_value(io.w_strb, 0xFu);
    sim.set_input_value(io.w_last, 1u);
    sim.set_input_value(io.w_valid, 1u);
    for (int step = 0; step < 16; ++step) {
        const bool bv = u64(sim.get_port_value(io.bvalid)) != 0u;
        sim.tick(1);
        if (step == 0) {
            sim.set_input_value(io.aw_valid, 0u);
            sim.set_input_value(io.w_valid, 0u);
            sim.set_input_value(io.w_last, 0u);
        }
        if (bv) break;
    }

    // ── J4：写后再读 ⇒ ⇒ **必须重取**（无 dirty ⇒ 写必作废缓存）⇒ 且值 = 写后的新值 ──
    read_line(sim, io, beats, rd_count);
    REQUIRE(beats.size() == 4u);
    // 手推：只写了 beat 0 ⇒ ⇒ 第 0 个 beat = 新值，其余 3 个 = 原 pattern
    REQUIRE(beats[0] == 0x1234'5678u);
    REQUIRE(beats[1] == kDramPattern + 1u);
    REQUIRE(beats[2] == kDramPattern + 2u);
    REQUIRE(beats[3] == kDramPattern + 3u);
    REQUIRE(rd_count == 4u);

    // ── J6：**非零行**读取（`r_off` MUST 是行的**字节**基址，不是行号）──
    //   行偏移 `0x80`（= word 32）⇒ ⇒ 4 个 beat 手推 = `0xA0000020..0x23`
    //   ⇒ ⇒ 若 `r_off` 误用行号 ⇒ 取到 word 2..5（`0xA0000002..05`）⇒ 红。
    constexpr std::uint32_t kLine2Off = 0x80u;
    read_line(sim, io, beats, rd_count, kLine2Off);
    REQUIRE(beats.size() == 4u);
    for (std::size_t i = 0; i < beats.size(); ++i) {
        INFO("line2 beat[" << i << "] = 0x" << std::hex << beats[i] << std::dec);
        REQUIRE(beats[i] == kDramPattern + 32u + static_cast<std::uint32_t>(i));
    }
    REQUIRE(rd_count == 4u);
}

// ===========================================================================
// J5：复位使缓存行失效（**复位代机制** ⇒ ADR-086 D2 / V9）
// ===========================================================================
// 判据（**数据无关** ⇒ 只数 DRAM 读请求笔数，不依赖内容）：
//   取行(miss=4 笔) → 再读(hit=0 笔) → **再复位** → 再读 ⇒ ⇒ **必须又是 miss(4 笔)**
// 依据：`stamp` 存在 `ch_mem` 里、**无法被复位** ⇒ ⇒ 若「行有效」跨复位残留 ⇒ ⇒ 复位后
//   会**命中陈旧行**（本判据只数请求笔数 ⇒ 内容相同也能判别）。⇒ ⇒ 复位代 `gen` 在复位期
//   自增 ⇒ ⇒ 旧 stamp 的 gen 与当前 gen 失配 ⇒ ⇒ 行自动失效 ⇒ ⇒ 复位后必重取。
TEST_CASE("full-soc L2: 复位使缓存行失效（复位代）⇒ 复位后再读必重取",
          "[riscv-full-soc][l2][reset-generation]") {
    ch::ch_device<L2Harness> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    drive_idle(sim, io);
    for (int c = 0; c < 4; ++c) sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);

    std::vector<std::uint32_t> beats;
    std::uint32_t rd_count = 0;

    // 取行（miss ⇒ 4 笔）
    read_line(sim, io, beats, rd_count);
    REQUIRE(beats.size() == 4u);
    REQUIRE(rd_count == 4u);

    // 再读 ⇒ 命中（0 笔）
    read_line(sim, io, beats, rd_count);
    REQUIRE(beats.size() == 4u);
    REQUIRE(rd_count == 0u);

    // ── 再复位（4 拍）⇒ ⇒ 复位代自增 ⇒ ⇒ 已填行的 stamp gen 失配 ──
    sim.set_input_value(io.rst_n, 0u);
    for (int c = 0; c < 4; ++c) sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);

    // 复位后再读 ⇒ ⇒ **必须重取**（4 笔）⇒ ⇒ 若 gen 冻结 ⇒ 命中陈旧行 ⇒ 0 笔 ⇒ 红
    read_line(sim, io, beats, rd_count);
    REQUIRE(beats.size() == 4u);
    REQUIRE(rd_count == 4u);
}

// ===========================================================================
// J7：**异拍**写（AW 先握手 · W 下一拍）⇒ 4 个 beat 的落点仍按 **AW 偏移**前进
// ===========================================================================
// 判据（**生产形态**）：AW 在拍 N 握手、W 在拍 N+1 才给出
//   （= D-L1 的 `w_hold` 形态 ⇒ `include/cpu/cache/d_cache_sync.h:299-308`）⇒ ⇒ 4 个 beat
//   的落点 MUST 仍是 `kWriteOff + 4*i`（**手推**）。
//
// ⚠️ **为什么 J1（同拍）覆盖不到这个形态**（本判据的存在理由）：
//   J1（`:301-379`）把 AW 与首拍 W 放在**同拍** ⇒ ⇒ `w_beat_off`（`full_soc_l2.h:184`）走
//   `aw_fire` 分支取 `aw_off` ⇒ ⇒ 与「AW 偏移是否被锁存进状态」**无关** ⇒ ⇒
//   「AW 偏移未锁存」这一缺陷在同拍形态下**结构性不可观测**（同拍落点恒正确）。
//   ⇒ ⇒ 本判据是 J1 的**镜像**：AW 与 W **不同拍** ⇒ ⇒ 落点 MUST 仍按 AW 偏移前进。
//
// 手推依据：写 burst 落段内偏移 `0x40`（字下标 16）⇒ ⇒ 4 笔写偏移 = `0x40/0x44/0x48/0x4C`
//   ⇒ ⇒ 数据 = `0xDEAD_0000 + beat`（手推常量）；应答 `bvalid` 拍号 **>** 最后一笔写的拍号。
TEST_CASE("full-soc L2: 异拍写（AW 先握手 · W 下一拍）⇒ 4 个 beat 落点仍按 AW 偏移前进",
          "[riscv-full-soc][l2][write-through]") {
    ch::ch_device<L2Harness> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // ⚠️ **全部 `ch_in` 显式驱动**（未驱动的输入读到未定义值 ⇒ 期望值会「碰巧」通过）
    drive_idle(sim, io);

    // ── 复位窗口（4 拍）⇒ ⇒ 复位代自增 ⇒ ⇒ 复位前的行全失效 ──
    for (int c = 0; c < 4; ++c) sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);

    // ── 拍 N：**只有 AW**（`w_valid` 保持 0 ⇒ `drive_idle` 已置 0）⇒ AW 握手 ──
    sim.set_input_value(io.aw_addr, riscv::kDram.base + kWriteOff);
    sim.set_input_value(io.aw_id, 0x3u);
    sim.set_input_value(io.aw_len, 0x3u);
    sim.set_input_value(io.aw_size, 0x2u);
    sim.set_input_value(io.aw_burst, 0x1u);
    sim.set_input_value(io.aw_valid, 1u);

    std::vector<WriteEvent> writes;
    std::uint64_t bvalid_cycle = 0;
    bool saw_bvalid = false;

    for (std::uint64_t cycle = 0; cycle < 32; ++cycle) {
        // ⚠️ 先 settle 组合值（同 J1 `:335`）⇒ ⇒ 否则**首拍**读到的是复位期的陈旧组合值
        sim.eval_combinational();
        // 采样**本拍**组合观测（写请求在**本拍**被呈现 ⇒ ⇒ 拍号精确）
        if (u64(sim.get_port_value(io.obs_wr_now)) != 0u) {
            writes.push_back(WriteEvent{
                cycle,
                static_cast<std::uint32_t>(u64(sim.get_port_value(io.obs_wr_addr))),
                static_cast<std::uint32_t>(u64(sim.get_port_value(io.obs_wr_data)))});
        }
        if (u64(sim.get_port_value(io.bvalid)) != 0u && !saw_bvalid) {
            saw_bvalid = true;
            bvalid_cycle = cycle;
        }

        sim.tick(1);

        // ── 为**下一拍**准备输入 ──
        //   拍 N   ：只有 AW（无 W）· 拍 N+1 ：撤 AW · 给 W（beat 0）
        //   拍 N+2 ：beat 1 · 拍 N+3 ：beat 2 · 拍 N+4 ：beat 3（`w_last=1`）
        if (cycle == 0) {
            sim.set_input_value(io.aw_valid, 0u);
            sim.set_input_value(io.w_data, kWriteDataBase + 0u);
            sim.set_input_value(io.w_strb, 0xFu);
            sim.set_input_value(io.w_last, 0u);
            sim.set_input_value(io.w_valid, 1u);
        } else if (cycle <= 3) {
            const std::uint64_t nb = cycle;   // 1 ⇒ beat1 · 2 ⇒ beat2 · 3 ⇒ beat3
            sim.set_input_value(io.w_data,
                                kWriteDataBase + static_cast<std::uint32_t>(nb));
            sim.set_input_value(io.w_last, nb == 3 ? 1u : 0u);
            sim.set_input_value(io.w_valid, 1u);
        } else {
            sim.set_input_value(io.w_valid, 0u);
        }
        if (saw_bvalid) break;
    }

    // ── J7：DRAM 侧收到 **4 笔**写，且落点 = `kWriteOff + 4*i`（**手推**）──
    REQUIRE(writes.size() == 4u);
    for (std::size_t i = 0; i < writes.size(); ++i) {
        INFO("write[" << i << "] cycle=" << writes[i].cycle
                      << " addr=0x" << std::hex << writes[i].addr << std::dec
                      << " data=0x" << std::hex << writes[i].data << std::dec);
        REQUIRE(writes[i].addr == kWriteOff + 4u * static_cast<std::uint32_t>(i));
        REQUIRE(writes[i].data == kWriteDataBase + static_cast<std::uint32_t>(i));
    }
    // ── 应答仍**严格晚于**最后一笔写（ADR-086 D2 · 与 J1 同口径）──
    REQUIRE(saw_bvalid);
    INFO("last write cycle=" << writes.back().cycle << " bvalid cycle=" << bvalid_cycle);
    REQUIRE(bvalid_cycle > writes.back().cycle);
}

// ===========================================================================
// J8：**异拍**写 @ **非零偏移** ⇒ 写必**作废**该行 ⇒ 再读必重取**新值**
// ===========================================================================
// 判据（三步 · 顺序固定）：
//   ① 预载读 `0x40` ⇒ 把该行填成 valid（miss ⇒ 4 笔读请求）
//   ② **异拍**单 beat 写 `0x40`（拍 N 只握手 AW · 拍 N+1 才给 W）
//   ③ 再读 `0x40` ⇒ ⇒ MUST **重取**（`rd_count == 4` ⇒ 该行被作废）且值 = 写后的新值
//
// ⚠️ **偏移 MUST 非 0**（本判据的判别力来源）：
//   · 偏移 0 时，「AW 偏移未锁存」的错误落点（= `w_addr` 的复位值 0）与**正确**落点
//     **逐字相同** ⇒ ⇒ 该形态对「地址面缺陷」**零判别力**；
//   · 偏移 0 时，「只修地址不修作废」作废的恰是**正确行** ⇒ ⇒ 对**半修**同样恒绿。
//   ⇒ ⇒ MUST 取非零偏移（本判据取 `0x40` = 字下标 16）· MUST NOT 复用 `kReadOff`（= 0）。
//
// 手推依据：DRAM 字内容 = `0xA000_0000 + 字下标` ⇒ 偏移 `0x40` ⇒ 字 16..19 ⇒
//   `0xA0000010..13`；只写了 beat 0 ⇒ ⇒ 再读得 `0x1234'5678` / `0xA0000011..13`。
TEST_CASE("full-soc L2: 异拍写 @ 非零偏移 ⇒ 写必作废该行（再读必重取新值）",
          "[riscv-full-soc][l2][write-through][read-path]") {
    ch::ch_device<L2Harness> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    drive_idle(sim, io);

    for (int c = 0; c < 4; ++c) sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);

    // ⚠️ **非零偏移**（MUST NOT 取 0 · MUST NOT 复用 `kReadOff`）
    constexpr std::uint32_t kOff = 0x40u;        // 段内字节偏移 = 字下标 16
    constexpr std::uint32_t kWordBase = kOff / 4u;   // 16

    std::vector<std::uint32_t> beats;
    std::uint32_t rd_count = 0;

    // ── ① 预载读（miss ⇒ 4 笔读请求）⇒ 把 `0x40` 行填成 valid ──
    read_line(sim, io, beats, rd_count, kOff);
    REQUIRE(beats.size() == 4u);
    for (std::size_t i = 0; i < beats.size(); ++i) {
        INFO("preload beat[" << i << "] = 0x" << std::hex << beats[i] << std::dec);
        REQUIRE(beats[i] == kDramPattern + kWordBase + static_cast<std::uint32_t>(i));
    }
    REQUIRE(rd_count == 4u);

    // ── ② **异拍**单 beat 写 `0x40`（拍 N 只握手 AW · 拍 N+1 才给 W）──
    sim.set_input_value(io.aw_addr, riscv::kDram.base + kOff);
    sim.set_input_value(io.aw_id, 0x3u);
    sim.set_input_value(io.aw_len, 0x0u);
    sim.set_input_value(io.aw_size, 0x2u);
    sim.set_input_value(io.aw_burst, 0x1u);
    sim.set_input_value(io.aw_valid, 1u);
    sim.set_input_value(io.w_data, 0x1234'5678u);
    sim.set_input_value(io.w_strb, 0xFu);
    sim.set_input_value(io.w_last, 1u);
    // ⚠️ `w_valid` 保持 0 ⇒ 拍 N **只有 AW** ⇒ AW 握手

    bool saw_bvalid = false;
    for (int step = 0; step < 16; ++step) {
        if (step == 1) {
            // 拍 N+1：撤 AW · 才给 W（beat 0 · `w_last=1`）
            sim.set_input_value(io.aw_valid, 0u);
            sim.set_input_value(io.w_valid, 1u);
        }
        const bool bv = u64(sim.get_port_value(io.bvalid)) != 0u;
        sim.tick(1);
        if (bv) {
            saw_bvalid = true;
            break;
        }
    }
    REQUIRE(saw_bvalid);

    // ── ③ 再读 `0x40` ⇒ ⇒ MUST **重取**（行被作废）且值 = 写后的新值 ──
    read_line(sim, io, beats, rd_count, kOff);
    REQUIRE(beats.size() == 4u);
    // 手推：只写了 beat 0 ⇒ ⇒ 第 0 个 beat = 新值，其余 3 个 = 原 pattern
    REQUIRE(beats[0] == 0x1234'5678u);
    for (std::size_t i = 1; i < beats.size(); ++i) {
        INFO("post beat[" << i << "] = 0x" << std::hex << beats[i] << std::dec);
        REQUIRE(beats[i] == kDramPattern + kWordBase + static_cast<std::uint32_t>(i));
    }
    // ⚠️ **关键判别点**：该行 MUST 被作废 ⇒ ⇒ 必须回 DRAM 重取（4 笔读请求）
    //   ⇒ 若「只修地址不修作废」⇒ 命中旧行 ⇒ `rd_count == 0` ⇒ ⇒ 红
    REQUIRE(rd_count == 4u);
}

// ===========================================================================
// J9：同拍 AW + AR ⇒ 接受互斥（至多一笔 ready）· ADR-086 D2 · §6 ⑥（N1）
// ===========================================================================
// 判据：busy=0 的拍上同拍给 AW + AR ⇒ ⇒ `aw_ready=1`（写优先接受）且 `ar_ready=0`
//   ⇒ ⇒ 两者 MUST NOT 同拍为高（否则下一拍写 + 填充同真 ⇒ `mem_addr` 写优先 ⇒ 填充 beat 静默丢弃）。
// 反向：写完成后 AR 不得**永久饥饿**（`ar_ready` MUST 恢复为 1）。
TEST_CASE("full-soc L2: 同拍 AW+AR ⇒ 接受互斥（至多一笔 ready · N1）",
          "[riscv-full-soc][l2][arbitration]") {
    ch::ch_device<L2Harness> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    drive_idle(sim, io);

    for (int c = 0; c < 4; ++c) sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);

    // ── 同拍给 AW（单 beat 写）与 AR（4-beat 读）⇒ busy=0 ──
    sim.set_input_value(io.aw_addr, riscv::kDram.base + kWriteOff);
    sim.set_input_value(io.aw_id, 0x7u);
    sim.set_input_value(io.aw_len, 0x0u);      // 单 beat 写
    sim.set_input_value(io.aw_size, 0x2u);
    sim.set_input_value(io.aw_burst, 0x1u);
    sim.set_input_value(io.aw_valid, 1u);
    sim.set_input_value(io.ar_addr, riscv::kDram.base + 0x80u);
    sim.set_input_value(io.ar_id, 0x8u);
    sim.set_input_value(io.ar_len, 0x3u);
    sim.set_input_value(io.ar_size, 0x2u);
    sim.set_input_value(io.ar_burst, 0x1u);
    sim.set_input_value(io.ar_valid, 1u);

    sim.eval_combinational();
    const std::uint64_t aw_r = u64(sim.get_port_value(io.aw_ready));
    const std::uint64_t ar_r = u64(sim.get_port_value(io.ar_ready));
    INFO("aw_ready=" << aw_r << " ar_ready=" << ar_r);
    // 手推：busy=0 ⇒ `aw_ready=1`（写优先接受）；接受互斥 ⇒ `ar_ready` MUST = 0
    REQUIRE(aw_r == 1u);
    REQUIRE(ar_r == 0u);
    // 反向：两者 MUST NOT 同拍为高（= N1 的根因）——先算 bool 避免 Catch2 链式比较展开
    const bool both_ready = (aw_r == 1u) && (ar_r == 1u);
    REQUIRE_FALSE(both_ready);

    // ── AW 已握手 ⇒ 撤 AW · 点 W（单 beat · w_last=1）完成写 ──
    sim.tick(1);
    sim.set_input_value(io.aw_valid, 0u);
    sim.set_input_value(io.w_data, 0xCAFE'1234u);
    sim.set_input_value(io.w_strb, 0xFu);
    sim.set_input_value(io.w_last, 1u);
    sim.set_input_value(io.w_valid, 1u);

    bool saw_bvalid = false;
    for (int step = 0; step < 16; ++step) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.bvalid)) != 0u) saw_bvalid = true;
        sim.tick(1);
        sim.set_input_value(io.w_valid, 0u);   // 单 beat ⇒ 撤 W
        if (saw_bvalid) break;
    }
    REQUIRE(saw_bvalid);

    // ── 写完成（bready=1 ⇒ b_valid 清）后 ⇒ AR 不再被挡（不永久饥饿）──
    bool ar_fired = false;
    for (int step = 0; step < 32; ++step) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.ar_ready)) != 0u) {
            ar_fired = true;
            break;
        }
        sim.tick(1);
    }
    REQUIRE(ar_fired);
}

// ===========================================================================
// J10：偏移读 ⇒ 从行内偏移供数（不再返回行首字）· ADR-086 D2 · §6 ⑨
// ===========================================================================
// 判据：单 beat 读 @ 段内偏移 8（行内字 2）⇒ ⇒ 返回 **行内 word 2** = `pattern + 2`
//   ⇒ ⇒ 若仍按 `r_beat`（= 0）供数 ⇒ 返回行首字 `pattern + 0` ⇒ 红（= ⑨ 的判别点）。
// 手推依据：DRAM 字内容 = `0xA000_0000 + 字下标`；偏移 8 ⇒ 行 0 的 word 2 ⇒ `0xA000_0002`。
TEST_CASE("full-soc L2: 偏移读 ⇒ 从行内偏移供数（不返回行首字 · §6 ⑨）",
          "[riscv-full-soc][l2][read-path][offset]") {
    ch::ch_device<L2Harness> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    drive_idle(sim, io);

    for (int c = 0; c < 4; ++c) sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);

    // ── 单 beat 读 @ 段内偏移 8（= 行内字 2）──
    constexpr std::uint32_t kOff = 0x8u;
    sim.set_input_value(io.ar_addr, riscv::kDram.base + kOff);
    sim.set_input_value(io.ar_id, 0x9u);
    sim.set_input_value(io.ar_len, 0x0u);      // 单 beat
    sim.set_input_value(io.ar_size, 0x2u);
    sim.set_input_value(io.ar_burst, 0x1u);
    sim.set_input_value(io.ar_valid, 1u);

    bool got = false;
    std::uint32_t data = 0;
    for (int step = 0; step < 64; ++step) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.r_valid)) != 0u) {
            data = static_cast<std::uint32_t>(u64(sim.get_port_value(io.r_data)));
            got = true;
            break;
        }
        sim.tick(1);
        if (step == 0) sim.set_input_value(io.ar_valid, 0u);
    }
    REQUIRE(got);
    INFO("offset-read data = 0x" << std::hex << data << std::dec);
    REQUIRE(data == kDramPattern + 2u);
}
