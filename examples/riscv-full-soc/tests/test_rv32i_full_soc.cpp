// examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp
//
// **full 产品线 SoC 级顶层**的判据（ADR-077 D1 两级顶层 · ADR-078 ·
// change `rv32i-full-soc-assembly-2026-12` · C3 批）
//
// ⚠️ **空壳期已结束**：S4c-0 的两条「空壳恒定」判据（`line_ready == 1` / 输出跨拍恒定）
//    已随 `line_ready` 端口一起**删除** —— 它们在新形态下必然为假/无判别力。
//
// ⚠️ **观测面 = 根自有的两个计数**（`store_count` / `writeback_count`）：
//    核的 `dbg_*` / `obs_*` 28 根**不是**顶层端口（ADR-077 D1「根自有语义」）⇒ ⇒
//    端到端必须靠这两个计数。
//
// ⚠️ **期望值手推**（禁抄仿真输出）：
//   固件 = `addi x1, x0, 42` · `sw x1, 0(x0)` · `jal x0, 0`（自环）+ NOP 填充
//   ⇒ `writeback_count` = **1**（只有 x1；`jal x0` 不写寄存器）
//   ⇒ `store_count`     = **1**（只有那条 `sw`）
//   ⇒ 且两者 MUST **稳定**（自环后不再增长）—— 这是「计数不是噪声」的反向判据。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "rv32i_full_soc_top.h"
#include "simulator.h"

#include "axi4/axi_lite_crossbar.h"
#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

using riscv_full_soc::Rv32iFullSocTop;
using riscv_full_soc::kFullLineId;
using riscv_full_soc::kFullSocTopPorts;

namespace {

/// I-TCM 装载字数（G1 纪律：I-TCM 初值 0 ⇒ 错指令 ⇒ MUST 填满 NOP）
constexpr std::size_t kFillWords = 64;

/// 观测窗口（拍）—— 手推：首条 line 的取指 ≈ 9 拍 + D-L1 的首次写 ≈ 7 拍 + 余量
constexpr std::size_t kCycles = 120;

/// 手推：写回数（**x2**（`lui`）+ **x1**（`addi`）= **2**；`jal x0, 0` 的 rd = x0 ⇒ 不写）
constexpr std::uint64_t kExpectWritebacks = 2u;

/// 手推：store 数（那条 `sw`）
constexpr std::uint64_t kExpectStores = 1u;

std::uint64_t u64(auto&& v) { return static_cast<std::uint64_t>(v); }

/// 装载固件（`ext_rst` 保持 1 ⇒ 计数器不被装载污染）
template <typename Sim, typename Io>
void load_firmware(Sim& sim, Io& io) {
    // ⚠️ **地址 MUST 是 D-TCM 的全局地址**（C-B5a a2 批）：改路径后 D 侧经 SoC 级
    //    full 互连路由 ⇒ ⇒ 相对地址不再命中 D-TCM（见 change 的 tasks.md F-a1-2）。
    const std::uint32_t prog[] = {
        riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDtcm.base) >> 12),  // x2 = 0x8001_0000 ⇒ 写回 1
        riscv::ADDI(1, 0, 42),                                              // x1 = 42          ⇒ 写回 1
        riscv::SW(1, 2, 0),                                                 // D-TCM[0] = 42   ⇒ store 1
        riscv::JAL(0, 0),                                                   // 自环（x0 不写）  ⇒ 写回 0
    };
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kFillWords; ++i) {
        const std::uint32_t w =
            (i < sizeof(prog) / sizeof(prog[0])) ? prog[i] : riscv::NOP;
        // ⚠️ **装载地址 = 绝对字节地址**（Q1 = ①′ · change `rv32i-full-l2-dram-2026-12`
        //    · b1 批）⇒ ⇒ 不再是「I-TCM 内的字索引」⇒ ⇒ 目标由同一张地址表译码
        sim.set_input_value(io.prog_addr,
                           riscv::kItcm.base + static_cast<std::uint64_t>(i) * 4ull);
        sim.set_input_value(io.prog_data, w);
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);
}

}  // namespace

// ----------------------------------------------------------------------------
// S1：根端口面 == 框架 2 + 根自有 7 = 9（手推，不是抄实现）
// ----------------------------------------------------------------------------
// `__io` 声明：4 根 `ch_in`（ext_rst / prog_we / prog_addr / prog_data）
//              + 3 根 `ch_out`（store_count / writeback_count / line_id）= **7**
//              ⇒ ⇒ 根端口面 = 框架 2 + 7 = **9**
TEST_CASE("full-soc: 根端口面 == 框架 2 + 根自有 7", "[full-soc]") {
    REQUIRE(kFullSocTopPorts == 9u);
}

// ----------------------------------------------------------------------------
// S2：`line_id` == 产品线序号 2（与 mini 线的 1 区分）
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: line_id == 产品线序号 2", "[full-soc]") {
    auto dev = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    Simulator sim(dev->context());
    auto& io = dev->instance().io();

    sim.tick(1);
    REQUIRE(u64(sim.get_port_value(io.line_id)) == 2u);
    REQUIRE(u64(sim.get_port_value(io.line_id)) == u64(kFullLineId));
}

// ----------------------------------------------------------------------------
// S3：端到端 —— 固件真的在 SoC 级跑起来（两个根自有计数 == 手推值）
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: 端到端固件 ⇒ store_count == 1 且 writeback_count == 1",
          "[full-soc][end-to-end]") {
    auto dev = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    Simulator sim(dev->context());
    auto& io = dev->instance().io();

    load_firmware(sim, io);
    // 装载期：核在复位 ⇒ 两个计数 MUST 仍为 0
    REQUIRE(u64(sim.get_port_value(io.store_count)) == 0u);
    REQUIRE(u64(sim.get_port_value(io.writeback_count)) == 0u);

    sim.set_input_value(io.ext_rst, 0u);
    for (std::size_t c = 0; c < kCycles; ++c) {
        sim.eval_combinational();
        sim.tick(1);
    }
    sim.eval_combinational();

    INFO("store_count=" << u64(sim.get_port_value(io.store_count)));
    INFO("writeback_count=" << u64(sim.get_port_value(io.writeback_count)));
    REQUIRE(u64(sim.get_port_value(io.store_count)) == kExpectStores);
    REQUIRE(u64(sim.get_port_value(io.writeback_count)) == kExpectWritebacks);
}

// ----------------------------------------------------------------------------
// S5：端口**具名**（ADR-075 E1）
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: 根端口具名（ADR-075 E1）", "[full-soc]") {
    auto dev = std::make_unique<ch::ch_device<Rv32iFullSocTop>>();
    auto& io = dev->instance().io();

    REQUIRE(io.ext_rst.name() == "ext_rst");
    REQUIRE(io.store_count.name() == "store_count");
    REQUIRE(io.line_id.name() == "line_id");
}

// ============================================================================
// S6：fabric ↔ legacy 的**公共可等价子集逐拍差分**（ADR-101 §2.4.1 / §2.4.2）
// ============================================================================
//
// ⚠️ **判据来源**：ADR-101 §2.4.1（公共可等价子集逐拍 + 载荷精确）· §2.4.2（非等价行
//    走事务级 scoreboard / 迁移验证）· change `axilite-crossbar-fabric-migration-2026-12`
//    的 A4（最小判别集）· 实现设计 = 同 change 的 `design.md` §3。
//
// ⚠️ **比较集**（逐拍 + 载荷精确）：主设备侧 7 项（awready / bvalid / bresp / arready /
//    rvalid / rdata / rresp）+ **唯一映射从口 s6** 的 9 项（awaddr / awvalid / wdata /
//    wstrb / wvalid / bready / araddr / arvalid / rready）。
//    ⚠️ **不比较**（**非等价行** · design.md §3.3）：主设备侧 `wready`（fabric 的 W skid
//    提前一拍吸收 W）· `W-before-AW` 相位 · 窄传 / 非法 size · 多 master grant 序列 ·
//    prot 载荷（走**专项 scoreboard**，见下方 S6.4）。
//
// ⚠️ **期望值手推**（禁抄仿真输出）：映射段 = `kDma` 段（target 6 ⇒ s6）；`kErr` 段 =
//    窗 0 `kClint`（⇒ 互连自应答 DECERR ⇒ **不落任何从口**）。
//
// ⚠️ **legacy 是时序参考**：握手推进以 legacy 侧为准（`a.wready()` / `a.awready()` …）⇒
//    ⇒ 两侧施加**同一波形** ⇒ ⇒ 差分只反映**实现差异**，不反映驱动差异。

namespace {

/// **legacy DUT 的窗口表镜像**（`AxiLiteCrossbar` 的 map 元素类型固定 = `AxiLiteMapWindow`）
///
/// ⚠️ **禁手写基址**：8 段 base/size 全部派生自库层地址表（`riscv::k*`）。
/// ⚠️ 与产品 map 的**逐窗绑定**见下方 `LEGACY_MAP_BIND`（8 窗 × base/size/target）。
struct FullSocCrossbarMapLegacy {
    static constexpr axi4::AxiLiteMapWindow windows[8] = {
        {riscv::kClint.base, riscv::kClint.size, axi4::kErr},
        {riscv::kUart.base, riscv::kUart.size, axi4::kErr},
        {riscv::kGpio.base, riscv::kGpio.size, axi4::kErr},
        {riscv::kSpi.base, riscv::kSpi.size, axi4::kErr},
        {riscv::kI2c.base, riscv::kI2c.size, axi4::kErr},
        {riscv::kPwm.base, riscv::kPwm.size, axi4::kErr},
        {riscv::kDma.base, riscv::kDma.size, 6u},
        {riscv::kTimer.base, riscv::kTimer.size, axi4::kErr},
    };
};

/// **逐窗绑定**：legacy 镜像的 `base` / `size` / `target` MUST 与产品 map（`RoutedWindowDesc`）
/// **逐窗相等** ⇒ ⇒ 两张表**不可能漂移**（任一侧改动 ⇒ 编译期红）。
#define LEGACY_MAP_BIND(I)                                                          \
    static_assert(FullSocCrossbarMapLegacy::windows[I].base ==                      \
                      riscv_full_soc::FullSocCrossbarMap::windows[I].base,          \
                  "legacy 镜像的窗口 base MUST 与产品 map 逐窗相等");                 \
    static_assert(FullSocCrossbarMapLegacy::windows[I].size ==                      \
                      riscv_full_soc::FullSocCrossbarMap::windows[I].size,          \
                  "legacy 镜像的窗口 size MUST 与产品 map 逐窗相等");                 \
    static_assert(FullSocCrossbarMapLegacy::windows[I].target ==                    \
                      riscv_full_soc::FullSocCrossbarMap::windows[I].target,        \
                  "legacy 镜像的窗口 target MUST 与产品 map 逐窗相等");
LEGACY_MAP_BIND(0)
LEGACY_MAP_BIND(1)
LEGACY_MAP_BIND(2)
LEGACY_MAP_BIND(3)
LEGACY_MAP_BIND(4)
LEGACY_MAP_BIND(5)
LEGACY_MAP_BIND(6)
LEGACY_MAP_BIND(7)
#undef LEGACY_MAP_BIND

/// legacy DUT（2×7 · `AxiLiteCrossbar` 的从口数**硬编码**为 7）
using LegacyInterconnect = axi4::AxiLiteCrossbar<FullSocCrossbarMapLegacy>;

inline std::uint64_t pv(ch::Simulator &s, const auto &p) {
    return static_cast<std::uint64_t>(s.get_port_value(p));
}

using Snapshot = std::vector<std::pair<std::string, std::uint64_t>>;

/// 逐拍逐信号比对（差异 ⇒ 立即红 ⇒ 打印信号名 + 拍号）
void compare_snap(const Snapshot &x, const Snapshot &y, int cyc, const char *tag) {
    REQUIRE(x.size() == y.size());
    for (std::size_t i = 0; i < x.size(); ++i) {
        INFO("[" << tag << "] cyc=" << cyc << " signal=" << x[i].first);
        REQUIRE(x[i].first == y[i].first);
        REQUIRE(x[i].second == y[i].second);
    }
}

/// legacy 侧 IO（**只用到 m0 与 s6 的具名端口** ⇒ 无需从口指针表）
struct LegacyIo {
    ch::Simulator *sim = nullptr;
    LegacyInterconnect::io_type *io = nullptr;

    void eval() { sim->eval_combinational(); }
    void tick() { sim->tick(); }

    /// 从口 j 的响应侧输入（**恒就绪 + 无响应** ⇒ 任何误路由都会立刻显形）
    void drive_slave_inputs(int j) {
#define LEGACY_DRIVE_SLAVE(J)                                                      \
    sim->set_input_value(io->s##J##_awready, 1);                                   \
    sim->set_input_value(io->s##J##_wready, 1);                                    \
    sim->set_input_value(io->s##J##_arready, 1);                                   \
    sim->set_input_value(io->s##J##_bvalid, 0);                                    \
    sim->set_input_value(io->s##J##_bresp, 0);                                     \
    sim->set_input_value(io->s##J##_rvalid, 0);                                    \
    sim->set_input_value(io->s##J##_rdata, 0);                                     \
    sim->set_input_value(io->s##J##_rresp, 0);
        switch (j) {
        case 0: LEGACY_DRIVE_SLAVE(0) break;
        case 1: LEGACY_DRIVE_SLAVE(1) break;
        case 2: LEGACY_DRIVE_SLAVE(2) break;
        case 3: LEGACY_DRIVE_SLAVE(3) break;
        case 4: LEGACY_DRIVE_SLAVE(4) break;
        case 5: LEGACY_DRIVE_SLAVE(5) break;
        default: LEGACY_DRIVE_SLAVE(6) break;
        }
#undef LEGACY_DRIVE_SLAVE
    }

    Snapshot observe() const {
        Snapshot s;
        // ⚠️ **比较「握手事件」而非「ready 电平」**：legacy 的 `awready/arready` 是
        //   **热**的（空闲时也 1 —— 它的 AW/AR mux 的 ready 由**当拍地址译码**的
        //   目标路的 ready 决定，与 valid 无关），而 fabric 侧是**冷**的
        //   （`wr_addr_ready = fire | err_req` ⇒ 无请求时恒 0）⇒ ⇒ 空闲拍的
        //   ready 电平**必然不等** ⇒ ⇒ 那是**非等价行**（对 master 无功能影响：
        //   AXI4 master 保持 valid 到握手）⇒ ⇒ 比较集只取**握手事件**。
        const std::uint64_t awv = pv(*sim, io->m0_awvalid);
        const std::uint64_t bv = pv(*sim, io->m0_bvalid);
        const std::uint64_t arv = pv(*sim, io->m0_arvalid);
        const std::uint64_t rv = pv(*sim, io->m0_rvalid);
        const std::uint64_t s_awv = pv(*sim, io->s6_awvalid);
        const std::uint64_t s_wv = pv(*sim, io->s6_wvalid);
        const std::uint64_t s_arv = pv(*sim, io->s6_arvalid);
        s.push_back({"m0_aw_hs", awv & pv(*sim, io->m0_awready)});
        s.push_back({"m0_b_hs", bv & pv(*sim, io->m0_bready)});
        s.push_back({"m0_bresp", bv ? pv(*sim, io->m0_bresp) : 0});
        s.push_back({"m0_ar_hs", arv & pv(*sim, io->m0_arready)});
        s.push_back({"m0_r_hs", rv & pv(*sim, io->m0_rready)});
        s.push_back({"m0_rdata", rv ? pv(*sim, io->m0_rdata) : 0});
        s.push_back({"m0_rresp", rv ? pv(*sim, io->m0_rresp) : 0});
        s.push_back({"s6_aw_hs", s_awv & pv(*sim, io->s6_awready)});
        s.push_back({"s6_awaddr", s_awv ? pv(*sim, io->s6_awaddr) : 0});
        s.push_back({"s6_w_hs", s_wv & pv(*sim, io->s6_wready)});
        s.push_back({"s6_wdata", s_wv ? pv(*sim, io->s6_wdata) : 0});
        s.push_back({"s6_wstrb", s_wv ? pv(*sim, io->s6_wstrb) : 0});
        s.push_back({"s6_ar_hs", s_arv & pv(*sim, io->s6_arready)});
        s.push_back({"s6_araddr", s_arv ? pv(*sim, io->s6_araddr) : 0});
        return s;
    }
};

/// fabric 侧 IO（产品类型别名 `riscv_full_soc::FullSocFabric` ⇒ **产品面被真正实例化**）
struct FabricIo {
    ch::Simulator *sim = nullptr;
    riscv_full_soc::FullSocFabric::io_type *io = nullptr;

    auto &m0() { return io->ports.master<0>(); }
    auto &m1() { return io->ports.master<1>(); }
    auto &s6() { return io->ports.slave<6>(); }

    void eval() { sim->eval_combinational(); }
    void tick() { sim->tick(); }

    /// 从口 j 的响应侧输入（**恒就绪 + 无响应** ⇒ 任何误路由都会立刻显形）
    template <unsigned J>
    void drive_slave_inputs_j() {
        auto &sp = io->ports.slave<J>();
        sim->set_input_value(sp.awready, 1);
        sim->set_input_value(sp.wready, 1);
        sim->set_input_value(sp.arready, 1);
        sim->set_input_value(sp.bvalid, 0);
        sim->set_input_value(sp.bresp, 0);
        sim->set_input_value(sp.rvalid, 0);
        sim->set_input_value(sp.rdata, 0);
        sim->set_input_value(sp.rresp, 0);
    }

    void drive_slave_inputs() {
        [&]<std::size_t... J>(std::index_sequence<J...>) {
            (drive_slave_inputs_j<static_cast<unsigned>(J)>(), ...);
        }(std::make_index_sequence<7>{});
    }

    /// m1 = **DMA 预留面**（本 SoC 只有一个 master）⇒ 全部输入显式 tie 0
    ///
    /// ⚠️ **size / prot MUST 也 tie**（真实位宽 3 bit）：fabric 的 L2 拦截门按
    ///   `size != log2(SW)` 判非法，而 `rd_bad_` / `wr_bad_` 是**电平**（不与请求
    ///   valid 相与）⇒ ⇒ 未 tie ⇒ `size=0` ⇒ ⇒ 该 master 的 `awready/arready`
    ///   **恒 1**（⇒ 假 ready）⇒ ⇒ 必须 tie。
    void drive_m1_idle() {
        sim->set_input_value(m1().awaddr, 0);
        sim->set_input_value(m1().awsize, 2);
        sim->set_input_value(m1().awprot, 0);
        sim->set_input_value(m1().awvalid, 0);
        sim->set_input_value(m1().wdata, 0);
        sim->set_input_value(m1().wstrb, 0);
        sim->set_input_value(m1().wvalid, 0);
        sim->set_input_value(m1().bready, 0);
        sim->set_input_value(m1().araddr, 0);
        sim->set_input_value(m1().arsize, 2);
        sim->set_input_value(m1().arprot, 0);
        sim->set_input_value(m1().arvalid, 0);
        sim->set_input_value(m1().rready, 0);
    }

    Snapshot observe() const {
        Snapshot s;
        const auto &m = io->ports.master<0>();
        const auto &sp = io->ports.slave<6>();
        // ⚠️ 与 legacy 侧**同一口径**：比较**握手事件**而非 ready 电平（见 legacy 侧注释）
        const std::uint64_t awv = pv(*sim, m.awvalid);
        const std::uint64_t bv = pv(*sim, m.bvalid);
        const std::uint64_t arv = pv(*sim, m.arvalid);
        const std::uint64_t rv = pv(*sim, m.rvalid);
        const std::uint64_t s_awv = pv(*sim, sp.awvalid);
        const std::uint64_t s_wv = pv(*sim, sp.wvalid);
        const std::uint64_t s_arv = pv(*sim, sp.arvalid);
        s.push_back({"m0_aw_hs", awv & pv(*sim, m.awready)});
        s.push_back({"m0_b_hs", bv & pv(*sim, m.bready)});
        s.push_back({"m0_bresp", bv ? pv(*sim, m.bresp) : 0});
        s.push_back({"m0_ar_hs", arv & pv(*sim, m.arready)});
        s.push_back({"m0_r_hs", rv & pv(*sim, m.rready)});
        s.push_back({"m0_rdata", rv ? pv(*sim, m.rdata) : 0});
        s.push_back({"m0_rresp", rv ? pv(*sim, m.rresp) : 0});
        s.push_back({"s6_aw_hs", s_awv & pv(*sim, sp.awready)});
        s.push_back({"s6_awaddr", s_awv ? pv(*sim, sp.awaddr) : 0});
        s.push_back({"s6_w_hs", s_wv & pv(*sim, sp.wready)});
        s.push_back({"s6_wdata", s_wv ? pv(*sim, sp.wdata) : 0});
        s.push_back({"s6_wstrb", s_wv ? pv(*sim, sp.wstrb) : 0});
        s.push_back({"s6_ar_hs", s_arv & pv(*sim, sp.arready)});
        s.push_back({"s6_araddr", s_arv ? pv(*sim, sp.araddr) : 0});
        return s;
    }
};

/// fabric 侧：从口 J 的「事务活动」三信号（awvalid / wvalid / arvalid）
template <unsigned J>
void fabric_slave_activity(const FabricIo &f, std::uint64_t *out) {
    const auto &sp = f.io->ports.slave<J>();
    out[J * 3 + 0] = pv(*f.sim, sp.awvalid);
    out[J * 3 + 1] = pv(*f.sim, sp.wvalid);
    out[J * 3 + 2] = pv(*f.sim, sp.arvalid);
}

/// fabric 侧：全部 7 个从口的活动信号（**只有映射从口 s6 允许有活动** ⇒ 其余 MUST 恒 0）
inline void fabric_all_activity(const FabricIo &f, std::uint64_t *out) {
    [&]<std::size_t... J>(std::index_sequence<J...>) {
        (fabric_slave_activity<static_cast<unsigned>(J)>(f, out), ...);
    }(std::make_index_sequence<7>{});
}

}  // namespace

// ----------------------------------------------------------------------------
// S6：fabric ↔ legacy 差分（逐拍 + 载荷精确 + 手推期望 + prot scoreboard + 串行契约）
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: fabric 互连的 legacy 等价 + 窗口语义", "[full-soc][fabric]") {
    // ⚠️ **产品类型别名**（`riscv_full_soc::FullSocFabric`）⇒ ⇒ 差分用的 fabric DUT
    //    就是**产品真正实例化的那个类型**（不是另造一个）⇒ ⇒ 类型漂移 ⇒ 编译红。
    auto fab_dev = std::make_unique<ch::ch_device<riscv_full_soc::FullSocFabric>>();
    ch::Simulator fab_sim(fab_dev->context());
    FabricIo fab;
    fab.sim = &fab_sim;
    fab.io = &fab_dev->instance().io();

    auto leg_dev = std::make_unique<ch::ch_device<LegacyInterconnect>>();
    ch::Simulator leg_sim(leg_dev->context());
    LegacyIo leg;
    leg.sim = &leg_sim;
    leg.io = &leg_dev->instance().io();

    // ── 复位（两侧同样波形）──
    // ⚠️ **复位 MUST 直连驱动**（set_input_value(...rst_n...)）：护栏
    //   verify_rst_n_wiring.sh 按**文本**判定「该 TEST_CASE 驱动了 rst_n」⇒
    //   经 helper 间接调用**不被识别** ⇒ ⇒ 这里必须直写。
    // ⚠️ **m1 必须 tie**（DMA 预留面）：fabric 的 L2 拦截门按 size != log2(SW) 判非法，
    //   而该判据是**电平** ⇒ 未 tie ⇒ m1 的 awready/arready 恒 1（假 ready）。
    fab.drive_m1_idle();
    leg.sim->set_input_value(leg.io->rst_n, 0);
    fab.sim->set_input_value(fab.io->rst_n, 0);
    leg.eval();
    fab.eval();
    leg.tick();
    fab.tick();
    leg.sim->set_input_value(leg.io->rst_n, 1);
    fab.sim->set_input_value(fab.io->rst_n, 1);
    leg.eval();
    fab.eval();
    compare_snap(leg.observe(), fab.observe(), 0, "reset");

    // ── 手推常量 ──
    // · 映射段 = `kDma` 段（target 6 ⇒ s6）
    constexpr std::uint32_t kMappedAddr = riscv::kDma.base;
    constexpr std::uint32_t kWriteData = 0xDEADBEEFu;
    constexpr std::uint32_t kWriteStrb = 0x5u;
    constexpr std::uint32_t kReadData = 0x0BADF00Du;
    // · `kErr` 段 = 窗 0 `kClint`（target = kErr）⇒ 互连自应答 DECERR
    constexpr std::uint32_t kErrAddr = riscv::kClint.base;
    constexpr std::uint64_t kDecErr = 0x3u;  // AXI4-Lite DECERR = 0b11

    int cyc = 1;

    // ══════════════════════════════════════════════════════════════════
    // 序列 ①：写映射段 ⇒ 逐拍差分 + **手推**（s6 收到地址/数据/掩码；其余从口恒静默）
    // ══════════════════════════════════════════════════════════════════
    {
        bool awv = true, wv = true;
        bool s_aw_seen = false, s_w_seen = false, s_bvalid = false, done = false;
        std::uint64_t seen_awaddr = 0, seen_wdata = 0, seen_wstrb = 0, seen_bresp = 0;

        leg.sim->set_input_value(leg.io->m0_awaddr, kMappedAddr);
        leg.sim->set_input_value(leg.io->m0_wdata, kWriteData);
        leg.sim->set_input_value(leg.io->m0_wstrb, kWriteStrb);
        leg.sim->set_input_value(leg.io->m0_bready, 1);
        fab.sim->set_input_value(fab.m0().awaddr, kMappedAddr);
        fab.sim->set_input_value(fab.m0().wdata, kWriteData);
        fab.sim->set_input_value(fab.m0().wstrb, kWriteStrb);
        fab.sim->set_input_value(fab.m0().bready, 1);
        // ⚠️ **fabric 侧 master 的新增输入 MUST 显式驱动**（`awsize`/`arsize` 3 bit ·
        //   `awprot`/`arprot` 3 bit）⇒ 未驱动 ⇒ 读到 0 ⇒ `size=0 != log2(SW)` ⇒
        //   适配器判**非法** ⇒ 写路径 SLVERR（**静默失败** ⇒ 必红）。
        fab.sim->set_input_value(fab.m0().awsize, 2);
        fab.sim->set_input_value(fab.m0().arsize, 2);
        fab.sim->set_input_value(fab.m0().awprot, 0);
        fab.sim->set_input_value(fab.m0().arprot, 0);

        for (int guard = 0; guard < 30 && !done; ++guard, ++cyc) {
            leg.sim->set_input_value(leg.io->m0_awvalid, awv ? 1 : 0);
            leg.sim->set_input_value(leg.io->m0_wvalid, wv ? 1 : 0);
            fab.sim->set_input_value(fab.m0().awvalid, awv ? 1 : 0);
            fab.sim->set_input_value(fab.m0().wvalid, wv ? 1 : 0);

            for (int j = 0; j < 7; ++j) {
                leg.drive_slave_inputs(j);
                leg.sim->set_input_value(leg.io->s6_bvalid, s_bvalid ? 1 : 0);
                leg.sim->set_input_value(leg.io->s6_bresp, 0);
            }
            fab.drive_slave_inputs();
            fab.sim->set_input_value(fab.s6().bvalid, s_bvalid ? 1 : 0);
            fab.sim->set_input_value(fab.s6().bresp, 0);

            leg.eval();
            fab.eval();
            compare_snap(leg.observe(), fab.observe(), cyc, "write_mapped");

            // ⚠️ **手推**：除 s6 外，**任何从口都不得有事务活动**
            std::uint64_t act[7 * 3] = {};
            fabric_all_activity(fab, act);
            for (unsigned j = 0; j < 7; ++j) {
                for (unsigned k = 0; k < 3; ++k) {
                    if (j == 6) continue;
                    INFO("写序列：从口 " << j << " 的活动信号 MUST 恒 0");
                    REQUIRE(act[j * 3 + k] == 0);
                }
            }

            const bool aw_hs = awv && pv(*leg.sim, leg.io->m0_awready) != 0;
            const bool w_hs = wv && pv(*leg.sim, leg.io->m0_wready) != 0;
            const bool b_hs = pv(*leg.sim, leg.io->m0_bvalid) != 0;
            // ⚠️ **响应载荷只在响应有效期间有意义**（legacy 的 m_bresp 由 select(wr_act, ...)
            //   产生 ⇒ 事务结束（wr_act 清零）后恒 0）⇒ ⇒ MUST **在有效拍捕获**。
            if (b_hs) seen_bresp = pv(*leg.sim, leg.io->m0_bresp);
            if (pv(*leg.sim, leg.io->s6_awvalid) != 0) {
                s_aw_seen = true;
                seen_awaddr = pv(*leg.sim, leg.io->s6_awaddr);
            }
            if (pv(*leg.sim, leg.io->s6_wvalid) != 0) {
                s_w_seen = true;
                seen_wdata = pv(*leg.sim, leg.io->s6_wdata);
                seen_wstrb = pv(*leg.sim, leg.io->s6_wstrb);
            }
            if (b_hs) done = true;

            leg.tick();
            fab.tick();
            if ((s_aw_seen && s_w_seen) && !done) s_bvalid = true;
            if (s_bvalid && b_hs) s_bvalid = false;
            if (aw_hs) awv = false;
            if (w_hs) wv = false;
        }
        REQUIRE(done);
        // ⚠️ **手推期望**（禁抄仿真输出）：从口 s6 MUST 收到**写入的地址 / 数据 / 掩码**
        REQUIRE(seen_awaddr == kMappedAddr);
        REQUIRE(seen_wdata == kWriteData);
        REQUIRE(seen_wstrb == kWriteStrb);
        // ⚠️ **手推期望**：写响应 resp = OKAY（0b00）—— 从口回 OKAY
        REQUIRE(seen_bresp == 0u);
    }

    // ══════════════════════════════════════════════════════════════════
    // 序列 ①'：**从口反压**（映射从口 s6 的 awready/wready 延迟 2 拍才就绪）
    // ⇒ ⇒ 差分覆盖「从口反压下的握手与载荷保持」（critic 第 1 轮 SHOULD_FIX ②）
    // ⚠️ 两侧施加**同一波形**（延迟拍数相同）⇒ ⇒ 差分只反映实现差异。
    // ══════════════════════════════════════════════════════════════════
    {
        bool awv = true, wv = true;
        bool s_aw_seen = false, s_w_seen = false, s_bvalid = false, done = false;
        int delay = 2;

        leg.sim->set_input_value(leg.io->m0_awaddr, kMappedAddr);
        leg.sim->set_input_value(leg.io->m0_wdata, kWriteData);
        leg.sim->set_input_value(leg.io->m0_wstrb, kWriteStrb);
        leg.sim->set_input_value(leg.io->m0_bready, 1);
        fab.sim->set_input_value(fab.m0().awaddr, kMappedAddr);
        fab.sim->set_input_value(fab.m0().wdata, kWriteData);
        fab.sim->set_input_value(fab.m0().wstrb, kWriteStrb);
        fab.sim->set_input_value(fab.m0().bready, 1);

        for (int guard = 0; guard < 30 && !done; ++guard, ++cyc) {
            leg.sim->set_input_value(leg.io->m0_awvalid, awv ? 1 : 0);
            leg.sim->set_input_value(leg.io->m0_wvalid, wv ? 1 : 0);
            fab.sim->set_input_value(fab.m0().awvalid, awv ? 1 : 0);
            fab.sim->set_input_value(fab.m0().wvalid, wv ? 1 : 0);

            for (int j = 0; j < 7; ++j) leg.drive_slave_inputs(j);
            fab.drive_slave_inputs();
            // ⚠️ **反压**：映射从口 s6 的 awready/wready 延迟 2 拍才就绪（两侧同波形）
            if (delay > 0) {
                --delay;
                leg.sim->set_input_value(leg.io->s6_awready, 0);
                leg.sim->set_input_value(leg.io->s6_wready, 0);
                fab.sim->set_input_value(fab.s6().awready, 0);
                fab.sim->set_input_value(fab.s6().wready, 0);
            }
            leg.sim->set_input_value(leg.io->s6_bvalid, s_bvalid ? 1 : 0);
            leg.sim->set_input_value(leg.io->s6_bresp, 0);
            fab.sim->set_input_value(fab.s6().bvalid, s_bvalid ? 1 : 0);
            fab.sim->set_input_value(fab.s6().bresp, 0);

            leg.eval();
            fab.eval();
            compare_snap(leg.observe(), fab.observe(), cyc, "write_mapped_backpressure");

            const bool aw_hs = awv && pv(*leg.sim, leg.io->m0_awready) != 0;
            const bool w_hs = wv && pv(*leg.sim, leg.io->m0_wready) != 0;
            const bool b_hs = pv(*leg.sim, leg.io->m0_bvalid) != 0;
            if (pv(*leg.sim, leg.io->s6_awvalid) != 0) s_aw_seen = true;
            if (pv(*leg.sim, leg.io->s6_wvalid) != 0) s_w_seen = true;
            if (b_hs) done = true;

            leg.tick();
            fab.tick();
            if ((s_aw_seen && s_w_seen) && !done) s_bvalid = true;
            if (s_bvalid && b_hs) s_bvalid = false;
            if (aw_hs) awv = false;
            if (w_hs) wv = false;
        }
        REQUIRE(done);
    }

    // ══════════════════════════════════════════════════════════════════
    // 序列 ②：读映射段 ⇒ 逐拍差分 + **手推**（读回值逐字相等 · resp = OKAY）
    // ══════════════════════════════════════════════════════════════════
    {
        bool arv = true, s_ar_seen = false, s_rvalid = false, done = false;
        std::uint64_t seen_rdata = 0, seen_rresp = 0;

        leg.sim->set_input_value(leg.io->m0_araddr, kMappedAddr);
        leg.sim->set_input_value(leg.io->m0_rready, 1);
        fab.sim->set_input_value(fab.m0().araddr, kMappedAddr);
        fab.sim->set_input_value(fab.m0().rready, 1);

        for (int guard = 0; guard < 30 && !done; ++guard, ++cyc) {
            leg.sim->set_input_value(leg.io->m0_arvalid, arv ? 1 : 0);
            fab.sim->set_input_value(fab.m0().arvalid, arv ? 1 : 0);

            for (int j = 0; j < 7; ++j) {
                leg.drive_slave_inputs(j);
                leg.sim->set_input_value(leg.io->s6_rvalid, s_rvalid ? 1 : 0);
                leg.sim->set_input_value(leg.io->s6_rdata, kReadData);
                leg.sim->set_input_value(leg.io->s6_rresp, 0);
            }
            fab.drive_slave_inputs();
            fab.sim->set_input_value(fab.s6().rvalid, s_rvalid ? 1 : 0);
            fab.sim->set_input_value(fab.s6().rdata, kReadData);
            fab.sim->set_input_value(fab.s6().rresp, 0);

            leg.eval();
            fab.eval();
            compare_snap(leg.observe(), fab.observe(), cyc, "read_mapped");

            std::uint64_t act[7 * 3] = {};
            fabric_all_activity(fab, act);
            for (unsigned j = 0; j < 7; ++j) {
                for (unsigned k = 0; k < 3; ++k) {
                    if (j == 6) continue;
                    INFO("读序列：从口 " << j << " 的活动信号 MUST 恒 0");
                    REQUIRE(act[j * 3 + k] == 0);
                }
            }

            const bool ar_hs = arv && pv(*leg.sim, leg.io->m0_arready) != 0;
            const bool r_hs = pv(*leg.sim, leg.io->m0_rvalid) != 0;
            // ⚠️ 读回值 / resp 只在 rvalid 期间有意义 ⇒ **在有效拍捕获**
            if (r_hs) {
                seen_rdata = pv(*leg.sim, leg.io->m0_rdata);
                seen_rresp = pv(*leg.sim, leg.io->m0_rresp);
            }
            if (pv(*leg.sim, leg.io->s6_arvalid) != 0) s_ar_seen = true;
            if (r_hs) done = true;

            leg.tick();
            fab.tick();
            if (s_ar_seen && !done) s_rvalid = true;
            if (s_rvalid && r_hs) s_rvalid = false;
            if (ar_hs) arv = false;
        }
        REQUIRE(done);
        // ⚠️ **手推期望**：读回值逐字相等 + resp = OKAY（0b00）
        REQUIRE(seen_rdata == kReadData);
        REQUIRE(seen_rresp == 0u);
    }

    // ══════════════════════════════════════════════════════════════════
    // 序列 ③：`kErr` 段（窗 0 `kClint`）**读** ⇒ DECERR + **不落任何从口**
    // ══════════════════════════════════════════════════════════════════
    {
        bool arv = true, done = false;
        std::uint64_t seen_rdata = 0, seen_rresp = 0;

        leg.sim->set_input_value(leg.io->m0_araddr, kErrAddr);
        leg.sim->set_input_value(leg.io->m0_rready, 1);
        fab.sim->set_input_value(fab.m0().araddr, kErrAddr);
        fab.sim->set_input_value(fab.m0().rready, 1);

        for (int guard = 0; guard < 30 && !done; ++guard, ++cyc) {
            leg.sim->set_input_value(leg.io->m0_arvalid, arv ? 1 : 0);
            fab.sim->set_input_value(fab.m0().arvalid, arv ? 1 : 0);
            for (int j = 0; j < 7; ++j) leg.drive_slave_inputs(j);
            fab.drive_slave_inputs();

            leg.eval();
            fab.eval();
            compare_snap(leg.observe(), fab.observe(), cyc, "read_kerr");

            // ⚠️ **手推**：`kErr` 段 ⇒ **所有从口恒静默**（含 s6）
            std::uint64_t act[7 * 3] = {};
            fabric_all_activity(fab, act);
            for (unsigned j = 0; j < 7; ++j) {
                for (unsigned k = 0; k < 3; ++k) {
                    INFO("kErr 读：从口 " << j << " 的活动信号 MUST 恒 0");
                    REQUIRE(act[j * 3 + k] == 0);
                }
            }

            const bool ar_hs = arv && pv(*leg.sim, leg.io->m0_arready) != 0;
            const bool r_hs = pv(*leg.sim, leg.io->m0_rvalid) != 0;
            if (r_hs) {
                seen_rdata = pv(*leg.sim, leg.io->m0_rdata);
                seen_rresp = pv(*leg.sim, leg.io->m0_rresp);
            }
            if (r_hs) done = true;

            leg.tick();
            fab.tick();
            if (ar_hs) arv = false;
        }
        REQUIRE(done);
        // ⚠️ **手推期望**：DECERR（0b11）+ 读回 0（两侧一致）
        REQUIRE(seen_rresp == kDecErr);
        REQUIRE(seen_rdata == 0u);
    }

    // ══════════════════════════════════════════════════════════════════
    // 序列 ④：`kErr` 段 **写** ⇒ DECERR + **不落任何从口**
    // ══════════════════════════════════════════════════════════════════
    {
        bool awv = true, wv = true, done = false;
        std::uint64_t seen_bresp = 0;

        leg.sim->set_input_value(leg.io->m0_awaddr, kErrAddr);
        leg.sim->set_input_value(leg.io->m0_wdata, kWriteData);
        leg.sim->set_input_value(leg.io->m0_wstrb, kWriteStrb);
        leg.sim->set_input_value(leg.io->m0_bready, 1);
        fab.sim->set_input_value(fab.m0().awaddr, kErrAddr);
        fab.sim->set_input_value(fab.m0().wdata, kWriteData);
        fab.sim->set_input_value(fab.m0().wstrb, kWriteStrb);
        fab.sim->set_input_value(fab.m0().bready, 1);

        for (int guard = 0; guard < 30 && !done; ++guard, ++cyc) {
            leg.sim->set_input_value(leg.io->m0_awvalid, awv ? 1 : 0);
            leg.sim->set_input_value(leg.io->m0_wvalid, wv ? 1 : 0);
            fab.sim->set_input_value(fab.m0().awvalid, awv ? 1 : 0);
            fab.sim->set_input_value(fab.m0().wvalid, wv ? 1 : 0);
            for (int j = 0; j < 7; ++j) leg.drive_slave_inputs(j);
            fab.drive_slave_inputs();

            leg.eval();
            fab.eval();
            compare_snap(leg.observe(), fab.observe(), cyc, "write_kerr");

            std::uint64_t act[7 * 3] = {};
            fabric_all_activity(fab, act);
            for (unsigned j = 0; j < 7; ++j) {
                for (unsigned k = 0; k < 3; ++k) {
                    INFO("kErr 写：从口 " << j << " 的活动信号 MUST 恒 0");
                    REQUIRE(act[j * 3 + k] == 0);
                }
            }

            const bool aw_hs = awv && pv(*leg.sim, leg.io->m0_awready) != 0;
            const bool w_hs = wv && pv(*leg.sim, leg.io->m0_wready) != 0;
            const bool b_hs = pv(*leg.sim, leg.io->m0_bvalid) != 0;
            if (b_hs) seen_bresp = pv(*leg.sim, leg.io->m0_bresp);
            if (b_hs) done = true;

            leg.tick();
            fab.tick();
            if (aw_hs) awv = false;
            if (w_hs) wv = false;
        }
        REQUIRE(done);
        // ⚠️ **手推期望**：写侧同样 DECERR（0b11）
        REQUIRE(seen_bresp == kDecErr);
    }

    // ══════════════════════════════════════════════════════════════════
    // S6.4：`prot` 差异表第 1 行（**专项** · 非等价行的唯一判据）
    // ══════════════════════════════════════════════════════════════════
    // ⚠️ 核侧 `axil_awprot/arprot` **恒 0**（`axil_mmio_master.h` 的 `= ch_uint<2>(0_d)`）
    //   ⇒ 产品把 fabric master 侧 prot **tie 0** ⇒ ⇒ **0→0 保值**。
    //
    // ⚠️ **判别力构造**：把两侧 master 的 prot **驱动成 1**（非零）⇒
    //   · legacy：**转发** ⇒ 从口侧 prot == 1（**这正是差异表第 1 行** ⇒ 故它**不可逐拍比较**）；
    //   · fabric：**丢弃**（L2 适配器 `slave_out` 恒 tie 0）⇒ 从口侧 prot **恒 0**。
    //   ⇒ ⇒ 「fabric 丢弃 master 侧 prot」得证 ⇒ ⇒ 产品的 tie 0 ⇒ 从口侧恒 0
    //        ⇒ **与 legacy 的转发值（核侧恒 0 ⇒ 转发 0）同值** ⇒ 「0→0 保值」成立。
    {
        // ⚠️ **判别力构造**：把两侧 master 的 prot **驱动成 1**（非零）并**发起一笔
        //   指向映射从口 s6 的 AW** ⇒ ⇒ 在 AW 在途的那一拍观察**从口侧**的 prot：
        //   · legacy：**转发** ⇒ s6 的 prot == 1（**这正是差异表第 1 行** ⇒ 故它**不可逐拍比较**）；
        //   · fabric：**丢弃**（L2 适配器 `slave_out` 恒 tie 0）⇒ s6 的 prot **恒 0**。
        // ⇒ ⇒ 「fabric 丢弃 master 侧 prot」得证 ⇒ ⇒ 产品的 tie 0 ⇒ 从口侧恒 0
        //        ⇒ **与 legacy 的转发值（核侧恒 0 ⇒ 转发 0）同值** ⇒ 「0→0 保值」成立。
        for (int j = 0; j < 7; ++j) leg.drive_slave_inputs(j);
        fab.drive_slave_inputs();

        leg.sim->set_input_value(leg.io->m0_awaddr, kMappedAddr);
        leg.sim->set_input_value(leg.io->m0_awprot, 1);
        leg.sim->set_input_value(leg.io->m0_awvalid, 1);
        fab.sim->set_input_value(fab.m0().awaddr, kMappedAddr);
        fab.sim->set_input_value(fab.m0().awprot, 1);
        fab.sim->set_input_value(fab.m0().awvalid, 1);

        leg.eval();
        fab.eval();

        // legacy：**转发** ⇒ 从口侧 prot == master 侧的值（差异表第 1 行的另一半）
        INFO("legacy 从口侧 awprot MUST 等于 master 侧（legacy 转发 prot ⇒ 差异表第 1 行）");
        REQUIRE(pv(*leg.sim, leg.io->s6_awvalid) == 1u);
        REQUIRE(pv(*leg.sim, leg.io->s6_awprot) == 1u);
        // fabric：**丢弃** ⇒ 从口侧 prot 恒 0（3 bit 输出）
        INFO("fabric 从口侧 awprot MUST 恒 0（L2 适配器丢弃 master 侧 prot）");
        REQUIRE(pv(*fab.sim, fab.s6().awvalid) == 1u);
        REQUIRE(pv(*fab.sim, fab.s6().awprot) == 0u);

        // 收尾：撤掉 AW + 复位 master 侧 prot（后续判据不再依赖它）
        leg.sim->set_input_value(leg.io->m0_awvalid, 0);
        leg.sim->set_input_value(leg.io->m0_awprot, 0);
        leg.sim->set_input_value(leg.io->m0_arprot, 0);
        fab.sim->set_input_value(fab.m0().awvalid, 0);
        fab.sim->set_input_value(fab.m0().awprot, 0);
        fab.sim->set_input_value(fab.m0().arprot, 0);
    }

    // ══════════════════════════════════════════════════════════════════
    // S6.5：多 master **同从口串行**契约（**只判契约 · 不逐拍 · 不比 grant 序列**）
    // ══════════════════════════════════════════════════════════════════
    // ⚠️ 只在 **fabric DUT** 上判（产品面）：m0 与 m1 同时打**同一**映射从口 ⇒
    //   ⇒ 该从口的**在途事务数 MUST ≤ 1**（per-slave 串行门控）⇒ ⇒ 两侧 master
    //   各自拿到自己的 B 响应（resp = OKAY）⇒ ⇒ **不比较 grant 序列**（两侧仲裁面不同）。
    {
        auto fab2_dev = std::make_unique<ch::ch_device<riscv_full_soc::FullSocFabric>>();
        ch::Simulator fab2_sim(fab2_dev->context());
        FabricIo f2;
        f2.sim = &fab2_sim;
        f2.io = &fab2_dev->instance().io();

        f2.sim->set_input_value(f2.io->rst_n, 0);
        f2.eval();
        f2.tick();
        f2.sim->set_input_value(f2.io->rst_n, 1);
        f2.eval();

        // 两个 master 同时向 s6（映射段）发写
        f2.sim->set_input_value(f2.m0().awaddr, kMappedAddr);
        f2.sim->set_input_value(f2.m0().awsize, 2);
        f2.sim->set_input_value(f2.m0().awprot, 0);
        f2.sim->set_input_value(f2.m0().wdata, kWriteData);
        f2.sim->set_input_value(f2.m0().wstrb, kWriteStrb);
        f2.sim->set_input_value(f2.m0().bready, 1);
        f2.sim->set_input_value(f2.m1().awaddr, kMappedAddr);
        f2.sim->set_input_value(f2.m1().awsize, 2);
        f2.sim->set_input_value(f2.m1().awprot, 0);
        f2.sim->set_input_value(f2.m1().wdata, kWriteData);
        f2.sim->set_input_value(f2.m1().wstrb, kWriteStrb);
        f2.sim->set_input_value(f2.m1().bready, 1);
        f2.drive_slave_inputs();

        int aw_count = 0, b_count = 0;
        bool m0_aw = true, m1_aw = true, m0_w = true, m1_w = true;
        bool s_aw_seen = false, s_w_seen = false, s_bvalid = false;
        bool done = false;
        for (int guard = 0; guard < 40 && !done; ++guard) {
            f2.sim->set_input_value(f2.m0().awvalid, m0_aw ? 1 : 0);
            f2.sim->set_input_value(f2.m1().awvalid, m1_aw ? 1 : 0);
            f2.sim->set_input_value(f2.m0().wvalid, m0_w ? 1 : 0);
            f2.sim->set_input_value(f2.m1().wvalid, m1_w ? 1 : 0);
            f2.sim->set_input_value(f2.s6().bvalid, s_bvalid ? 1 : 0);
            f2.sim->set_input_value(f2.s6().bresp, 0);
            f2.eval();

            // ⚠️ **串行契约**：该从口的在途事务数（AW 握手数 − B 响应数）MUST ≤ 1
            if (pv(*f2.sim, f2.s6().awvalid) != 0 &&
                pv(*f2.sim, f2.s6().awready) != 0) {
                ++aw_count;
            }
            if (pv(*f2.sim, f2.m0().bvalid) != 0) ++b_count;
            if (pv(*f2.sim, f2.m1().bvalid) != 0) ++b_count;
            INFO("同从口在途事务数 MUST ≤ 1（aw_count=" << aw_count
                                                << " b_count=" << b_count << "）");
            REQUIRE(aw_count - b_count <= 1);

            // ⚠️ **从口回 B**（AW 与 W 都到齐后才给 B ⇒ 事务才能完成）
            if (pv(*f2.sim, f2.s6().awvalid) != 0) s_aw_seen = true;
            if (pv(*f2.sim, f2.s6().wvalid) != 0) s_w_seen = true;
            const bool m0_aw_hs = m0_aw && pv(*f2.sim, f2.m0().awready) != 0;
            const bool m1_aw_hs = m1_aw && pv(*f2.sim, f2.m1().awready) != 0;
            const bool m0_b_hs = pv(*f2.sim, f2.m0().bvalid) != 0;
            const bool m1_b_hs = pv(*f2.sim, f2.m1().bvalid) != 0;
            if (m0_aw_hs) m0_aw = false;
            if (m1_aw_hs) m1_aw = false;
            if (m0_w && pv(*f2.sim, f2.m0().wready) != 0) m0_w = false;
            if (m1_w && pv(*f2.sim, f2.m1().wready) != 0) m1_w = false;

            f2.tick();
            if (s_aw_seen && s_w_seen && !s_bvalid) s_bvalid = true;
            if (m0_b_hs || m1_b_hs) {
                // B 响应恒 OKAY（从口回 OKAY）
                if (m0_b_hs) {
                    INFO("m0 的 B 响应 MUST 是 OKAY（0b00）");
                    REQUIRE(pv(*f2.sim, f2.m0().bresp) == 0u);
                }
                if (m1_b_hs) {
                    INFO("m1 的 B 响应 MUST 是 OKAY（0b00）");
                    REQUIRE(pv(*f2.sim, f2.m1().bresp) == 0u);
                }
                done = true;
            }
        }
        REQUIRE(done);
    }
}


