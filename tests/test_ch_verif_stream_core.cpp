// tests/test_ch_verif_stream_core.cpp
//
// ADR-105 边界流族 · **表 B 行 2**（`ChCpuCoreT` 的 I/D 腿：`i_a` / `i_r` / `d_a` /
// `d_dw` / `d_r`）：
//   · 激励 = 流族 BFM（`i_a`/`d_a`/`d_dw` → `StreamConsumer` · `i_r`/`d_r` →
//     `StreamProducer`）+ TB 侧指令/数据存储模型（复用 `tests/ch_cpu_tb.h` 的
//     `Ram` / 指令编码器）。
//   · **跨通道 request-response 关联归测试侧脚本**：A 请求被观测后 ⇒ 按 `tag`
//     回显构造 R 响应（`ch_verif_stream_codec.h` 纯宿主打包）· 带 `max_cycles` 超时。
//   · 期望 = **手推**（指令程序 + 访存地址/数据/opcode/tag 全部手推）。
//   · 观测 = DUT 输出端口（`i_a.payload` / `d_a.payload` / `d_dw.payload` /
//     `rsp_*` / `obs_instret` / `fetch_err` / `data_err`）。
//
// ⚠️ 单元内 `r_in`/`d_r` 的 `ready` 恒 1 ⇒ 响应**必须**在观测到 A 握手之后提交。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch_verif_stream_codec.h"
#include "ch_verif_stream_faces.h"
#include "ch_cpu_tb.h"

#include "ch-verif/ch_verif_stream.h"
#include "ch-cpu/riscv/rv32i_isa.h"
#include "ch-cpu/core/pipeline_core.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace ch;
using namespace ch::core;
using namespace ch::ch_verif;
using namespace ch_verif_test;
namespace codec = ch_verif_stream_codec;

namespace {

using RyCoreDut = ch::ch_cpu::ChCpuCoreT<ch::ch_cpu::Rv32iIsa, 32, 4, 32, 4>;
using CorePA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
using CorePDW = ch::ch_cpu::ChCpuDataPayload<32, 4, 4>;
using CorePR = ch::ch_cpu::ChCpuRspPayload<32, 4, 4>;

// ── 面构造（core 的通道组名与 fetch/data 单元不同）──────────────────────
template <typename DutT> AOutFace ia_face_of(DutT &dut) {
    return AOutFace{dut.io().i_a.payload, dut.io().i_a.valid, dut.io().i_a.ready};
}
template <typename DutT> RInFace ir_face_of(DutT &dut) {
    return RInFace{dut.io().i_r.payload, dut.io().i_r.valid, dut.io().i_r.ready};
}
template <typename DutT> AOutFace da_face_of(DutT &dut) {
    return AOutFace{dut.io().d_a.payload, dut.io().d_a.valid, dut.io().d_a.ready};
}
template <typename DutT> DwOutFace ddw_face_of(DutT &dut) {
    return DwOutFace{dut.io().d_dw.payload, dut.io().d_dw.valid, dut.io().d_dw.ready};
}
template <typename DutT> RInFace dr_face_of(DutT &dut) {
    return RInFace{dut.io().d_r.payload, dut.io().d_r.valid, dut.io().d_r.ready};
}

/// 通道句柄（测试侧令牌对象 ⇒ 生命周期限于本 TEST_CASE）
struct ChannelToken {
    int id = 0;
};

// ── 手推常量 ────────────────────────────────────────────────────────────
inline constexpr std::uint32_t kCoreIBase = 0x8000'0000u;
inline constexpr std::uint32_t kCoreDAddr = 0x8001'0000u;
inline constexpr std::uint32_t kStoreValue = 0x2au;  // addi x1, x0, 0x2a
inline constexpr std::uint64_t kFullMask = 0xFull;

/// 手推程序（5 条指令 · 落到 I 区 @ `kCoreIBase`）
inline const std::vector<std::uint32_t> &core_program() {
    static const std::vector<std::uint32_t> kProg = {
        ch_cpu_tb::addi(1, 0, 0x2a),   // x1 = 42
        ch_cpu_tb::lui(2, 0x80010),    // x2 = 0x8001_0000
        ch_cpu_tb::sw(1, 0, 2),        // [x2] = x1
        ch_cpu_tb::lw(3, 0, 2),        // x3 = [x2]
        ch_cpu_tb::jal(0, 0),          // 原地自跳
    };
    return kProg;
}

/// 指令字查找（**手推程序** · 未映射地址返回 NOP `addi x0, x0, 0`）
inline std::uint32_t imem_word(std::uint32_t addr) {
    const auto &prog = core_program();
    if (addr < kCoreIBase) {
        return ch_cpu_tb::addi(0, 0, 0);
    }
    const std::uint32_t idx = (addr - kCoreIBase) / 4u;
    if (idx >= prog.size()) {
        return ch_cpu_tb::addi(0, 0, 0);
    }
    return prog[idx];
}

/// 手推 I 腿请求期望（前两条：pc=base 与 base+4 · tag 自 1 递增）
inline std::uint64_t expected_i_a_first() {
    return codec::pack_addr(kCoreIBase, 2u, 0u, kFullMask, 1u, 0u, 0u /*Get*/, true);
}
inline std::uint64_t expected_i_a_second() {
    return codec::pack_addr(kCoreIBase + 4u, 2u, 0u, kFullMask, 2u, 0u, 0u /*Get*/, true);
}
/// 手推 D 腿写 A / DW / 读 A
inline std::uint64_t expected_d_a_write() {
    return codec::pack_addr(kCoreDAddr, 2u, 0u, kFullMask, 1u, 0u, 1u /*PutFull*/, true);
}
inline std::uint64_t expected_d_dw_write() {
    return codec::pack_data(kStoreValue, kFullMask, 1u, 0u, 1u /*PutFull*/, true);
}
inline std::uint64_t expected_d_a_read() {
    return codec::pack_addr(kCoreDAddr, 2u, 0u, kFullMask, 2u, 0u, 0u /*Get*/, true);
}

/// core 运行结果（**纯观测** · 不含期望推断）
struct CoreRun {
    std::vector<std::uint64_t> i_a_obs;
    std::vector<std::uint64_t> d_a_obs;
    std::vector<std::uint64_t> d_dw_obs;
    std::uint32_t dmem_word = 0;
    std::uint64_t instret = 0;
    std::uint64_t fetch_err = 0;
    std::uint64_t data_err = 0;
    std::uint64_t opcode_err = 0;
    bool timed_out = false;
};

/// 带 `max_cycles` 上界的 TB 侧存储模型脚本（A 请求 → 按 tag 回显 R 响应）
template <typename DutT> CoreRun run_core_program(DutT &dut, ch::Simulator &sim,
                                                 unsigned max_cycles = 400) {
    auto &io = dut.io();
    sim.set_input_value(io.rst_n, 1);

    ch_cpu_tb::Ram dmem;

    ChannelToken da_chan;
    ChannelToken ddw_chan;
    ChannelToken ir_chan;
    ChannelToken dr_chan;
    StreamScoreboard sb;

    AOutFace ia_face = ia_face_of(dut);
    RInFace ir_face = ir_face_of(dut);
    AOutFace da_face = da_face_of(dut);
    DwOutFace ddw_face = ddw_face_of(dut);
    RInFace dr_face = dr_face_of(dut);

    StreamConsumer<AOutFace> cons_ia(sim, ia_face);
    StreamProducer<RInFace> prod_ir(sim, ir_face);
    StreamConsumer<AOutFace> cons_da(sim, da_face);
    StreamConsumer<DwOutFace> cons_ddw(sim, ddw_face);
    StreamProducer<RInFace> prod_dr(sim, dr_face);

    cons_da.attach_scoreboard(&sb, &da_chan);
    cons_ddw.attach_scoreboard(&sb, &ddw_chan);
    prod_ir.attach_scoreboard(&sb, &ir_chan);
    prod_dr.attach_scoreboard(&sb, &dr_chan);

    // 期望（手推 · D 腿）：写 A → 写 DW → 读 A
    sb.expect(&da_chan, expected_d_a_write());
    sb.expect(&ddw_chan, expected_d_dw_write());
    sb.expect(&da_chan, expected_d_a_read());

    MemMappedScheduler sched(sim);
    sched.register_bfm(&cons_ia);
    sched.register_bfm(&prod_ir);
    sched.register_bfm(&cons_da);
    sched.register_bfm(&cons_ddw);
    sched.register_bfm(&prod_dr);
    sched.set_reset_source(&io.rst_n);

    sim.set_input_value(io.rst_n, 0);
    sched.step_once();
    sim.set_input_value(io.rst_n, 1);
    sched.step_once();

    std::size_t ia_done = 0;
    std::size_t da_done = 0;
    std::size_t ddw_done = 0;
    bool pending_write = false;
    std::uint32_t pending_write_addr = 0;
    std::uint32_t pending_write_tag = 0;
    bool write_done = false;
    bool read_done = false;

    for (unsigned cycle = 0; cycle < max_cycles; ++cycle) {
        sched.step_once();

        // ── I 腿：新 A 请求 ⇒ 查手推程序 ⇒ 按 tag 回显 R 响应 ──────────
        while (ia_done < cons_ia.observed_count()) {
            const std::uint64_t req = cons_ia.observed()[ia_done++];
            const std::uint32_t addr = static_cast<std::uint32_t>(codec::a_addr(req));
            const std::uint32_t tag = static_cast<std::uint32_t>(codec::a_tag(req));
            prod_ir.submit(codec::pack_rsp(imem_word(addr), kFullMask, 0u, tag, false, 0u, 0u,
                                           true));
        }

        // ── D 腿 A：读 ⇒ 直接回 R；写 ⇒ 等 DW 拍配对 ────────────────────
        while (da_done < cons_da.observed_count()) {
            const std::uint64_t req = cons_da.observed()[da_done++];
            const std::uint32_t addr = static_cast<std::uint32_t>(codec::a_addr(req));
            const std::uint32_t tag = static_cast<std::uint32_t>(codec::a_tag(req));
            const std::uint32_t opcode = static_cast<std::uint32_t>(codec::a_opcode(req));
            if (opcode == 0u) {  // Get ⇒ 读
                prod_dr.submit(codec::pack_rsp(dmem.read_word(addr), kFullMask, 0u, tag, false,
                                               0u, 0u, true));
                read_done = true;
            } else {  // PutFull / PutPartial ⇒ 写（等 DW 拍）
                pending_write = true;
                pending_write_addr = addr;
                pending_write_tag = tag;
            }
        }

        // ── D 腿 DW：与在途写 A 按 tag 配对 ⇒ 落地 ⇒ 回 R ───────────────
        while (ddw_done < cons_ddw.observed_count()) {
            const std::uint64_t beat = cons_ddw.observed()[ddw_done++];
            const std::uint32_t data = static_cast<std::uint32_t>(codec::dw_data(beat));
            const std::uint32_t mask = static_cast<std::uint32_t>(codec::dw_mask(beat));
            const std::uint32_t tag = static_cast<std::uint32_t>(codec::dw_tag(beat));
            if (pending_write && tag == pending_write_tag) {
                dmem.apply_write(pending_write_addr, mask, data);
                prod_dr.submit(codec::pack_rsp(0u, kFullMask, 0u, tag, false, 0u, 0u, true));
                pending_write = false;
                write_done = true;
            }
        }

        if (write_done && read_done) {
            // 再走几拍让 load 的 R 返回并退休（`jal` 自跳占据后续拍）
            for (unsigned k = 0; k < 12; ++k) {
                sched.step_once();
                while (ia_done < cons_ia.observed_count()) {
                    const std::uint64_t req = cons_ia.observed()[ia_done++];
                    const std::uint32_t addr = static_cast<std::uint32_t>(codec::a_addr(req));
                    const std::uint32_t tag = static_cast<std::uint32_t>(codec::a_tag(req));
                    prod_ir.submit(codec::pack_rsp(imem_word(addr), kFullMask, 0u, tag, false, 0u,
                                                   0u, true));
                }
            }
            break;
        }
    }

    CoreRun run;
    run.timed_out = !(write_done && read_done);
    run.i_a_obs = cons_ia.observed();
    run.d_a_obs = cons_da.observed();
    run.d_dw_obs = cons_ddw.observed();
    run.dmem_word = dmem.read_word(kCoreDAddr);
    run.instret = pv(sim, io.obs_instret);
    run.fetch_err = pv(sim, io.fetch_err);
    run.data_err = pv(sim, io.data_err);
    run.opcode_err = pv(sim, io.opcode_err);
    sb.finalize();
    if (run.timed_out) {
        // R-5：max_cycles 到界 ⇒ 具名超时异常（消息含通道名 + max_cycles）
        throw timeout_error(std::string("ch-verif-timeout: core:i_a/d_a/d_dw | expected=done "
                                        "actual=timeout max_cycles=") +
                            std::to_string(max_cycles));
    }
    return run;
}

// ── DUT 侧负向夹具（B2）：`i_r` 的 `tag` 位段回错（tag ^ 1）──────────────
/// 缺陷：R 响应的 `tag` 位段被翻转 1 bit ⇒ fetch 单元 `tag_match` 恒假 ⇒
/// `r_event` 永不触发 ⇒ 取指永远停在 wait_r（无指令退休）。
class CoreIRTagBrokenDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         ch::ch_cpu::StreamOutPorts<CorePA> i_a{"i_a_"};
         ch::ch_cpu::StreamInPorts<CorePR> i_r{"i_r_"};
         ch::ch_cpu::StreamOutPorts<CorePA> d_a{"d_a_"};
         ch::ch_cpu::StreamOutPorts<CorePDW> d_dw{"d_dw_"};
         ch::ch_cpu::StreamInPorts<CorePR> d_r{"d_r_"};
         ch_out<ch_bool> fetch_err{"fetch_err"};
         ch_out<ch_bool> data_err{"data_err"};
         ch_out<ch_bool> opcode_err{"opcode_err"};
         ch_out<ch_uint<32>> obs_pc{"obs_pc"};
         ch_out<ch_uint<32>> obs_instret{"obs_instret"};)

    ch::ch_module<RyCoreDut> inner{"u"};

    explicit CoreIRTagBrokenDut(ch::Component *parent = nullptr,
                                const std::string &name = "core_ir_tag_broken_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        inner.io().rst_n <<= io().rst_n;

        io().i_a.payload <<= inner.io().i_a.payload;
        io().i_a.valid <<= inner.io().i_a.valid;
        inner.io().i_a.ready <<= io().i_a.ready;

        // 缺陷：R payload 的 tag 位段（offset 39 · 4 bit）翻转最低位
        const ch_uint<codec::kRspPayloadW> rp =
            ch_uint<codec::kRspPayloadW>(io().i_r.payload.impl());
        const auto tag = bits<4>(rp, codec::kRspTagOff);
        inner.io().i_r.payload <<= bits_update<4>(rp, tag ^ ch_uint<4>(1_d), codec::kRspTagOff);
        inner.io().i_r.valid <<= io().i_r.valid;
        io().i_r.ready <<= inner.io().i_r.ready;

        io().d_a.payload <<= inner.io().d_a.payload;
        io().d_a.valid <<= inner.io().d_a.valid;
        inner.io().d_a.ready <<= io().d_a.ready;

        io().d_dw.payload <<= inner.io().d_dw.payload;
        io().d_dw.valid <<= inner.io().d_dw.valid;
        inner.io().d_dw.ready <<= io().d_dw.ready;

        inner.io().d_r.payload <<= io().d_r.payload;
        inner.io().d_r.valid <<= io().d_r.valid;
        io().d_r.ready <<= inner.io().d_r.ready;

        io().fetch_err <<= inner.io().fetch_err;
        io().data_err <<= inner.io().data_err;
        io().opcode_err <<= inner.io().opcode_err;
        io().obs_pc <<= inner.io().obs_pc;
        io().obs_instret <<= inner.io().obs_instret;
    }
};

/// 捕获 protocol_error 的 what()（用于断言变异 token）
template <typename Fn> std::string catch_protocol_error(Fn &&fn) {
    try {
        fn();
    } catch (const protocol_error &e) {
        return std::string(e.what());
    }
    return std::string();
}

template <typename DutT> std::string run_core_token(DutT &dut, ch::Simulator &sim) {
    return catch_protocol_error([&]() { (void)run_core_program(dut, sim); });
}

}  // namespace

// ── 表 B 行 2：core I/D 腿（手推程序 + TB 存储模型 + 跨通道关联）─────────
DUAL_BACKEND_TEST_PAIR(
    RyCoreDut,
    "ch-verif stream: core I/D legs fetch and execute a hand-derived store/load program",
    "[ch-verif][stream][core][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: i_a.payload / d_a.payload / d_dw.payload / obs_instret
        const CoreRun r = run_core_program(dev.instance(), sim);
        REQUIRE_FALSE(r.timed_out);
        // I 腿：前两条取指（pc = base / base+4 · tag 自 1 递增）
        REQUIRE(r.i_a_obs.size() >= 2u);
        REQUIRE(r.i_a_obs[0] == expected_i_a_first());
        REQUIRE(r.i_a_obs[1] == expected_i_a_second());
        REQUIRE(codec::a_addr(r.i_a_obs[0]) == kCoreIBase);
        REQUIRE(codec::a_tag(r.i_a_obs[0]) == 1u);
        REQUIRE(codec::a_opcode(r.i_a_obs[0]) == 0u);  // Get
        // D 腿：写 A → DW → 读 A（手推序）
        REQUIRE(r.d_a_obs.size() == 2u);
        REQUIRE(r.d_a_obs[0] == expected_d_a_write());
        REQUIRE(r.d_a_obs[1] == expected_d_a_read());
        REQUIRE(codec::a_addr(r.d_a_obs[0]) == kCoreDAddr);
        REQUIRE(codec::a_opcode(r.d_a_obs[0]) == 1u);  // PutFull
        REQUIRE(codec::a_opcode(r.d_a_obs[1]) == 0u);  // Get
        REQUIRE(r.d_dw_obs.size() == 1u);
        REQUIRE(r.d_dw_obs[0] == expected_d_dw_write());
        REQUIRE(codec::dw_data(r.d_dw_obs[0]) == kStoreValue);
        REQUIRE(codec::dw_mask(r.d_dw_obs[0]) == kFullMask);
        REQUIRE(r.dmem_word == kStoreValue);
        // 指令退休计数（addi / lui / sw / lw 至少 4 条）
        REQUIRE(r.instret >= 4u);
        REQUIRE(r.fetch_err == 0u);
        REQUIRE(r.data_err == 0u);
        REQUIRE(r.opcode_err == 0u);
    });

// ── 负向夹具 B2：`i_r` 的 tag 回错 ⇒ 取指永不完成 ⇒ 期望队列残留（必红）──
DUAL_BACKEND_TEST_PAIR(
    CoreIRTagBrokenDut,
    "ch-verif stream: core negative fixture with wrong i_r tag trips the scoreboard",
    "[ch-verif][stream][core][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: i_a.payload / i_r.ready / d_a.payload / obs_instret
        const std::string msg = run_core_token(dev.instance(), sim);
        REQUIRE_THAT(msg, Catch::Matchers::ContainsSubstring(kStreamTokenCount));
    });
