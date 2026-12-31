// tests/test_ch_verif_stream_bridge.cpp
//
// ADR-105 边界流族 · **表 B 行 1**（`ChCpuMemBridge` CPU 侧）：CPU-profile 打包流面
// + 夹具前提「**必须同时**绑 `fabric` 侧 `MemMappedResponder`」（否则 `r_out` 永不到来 ⇒ 超时）。
//
// 期望 = **TB 响应计划**（手推字段值）+ 测试侧宿主 codec 的**机械打包**（`ch_verif_stream_codec.h`）
// ⇒ 与仿真采样**无关**（禁 training）。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch_verif_stream_codec.h"

#include "ch-verif/ch_verif_stream.h"

#include "ch-cpu/core/mem_bridge.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace ch;
using namespace ch::core;
using namespace ch::ch_verif;
using namespace ch_verif_test;
namespace codec = ch_verif_stream_codec;

namespace {

using BridgeDut = ch::ch_cpu::ChCpuMemBridge<32, 4, 32, 4, true>;
/// `kWriteCapable=false` 变体（I 腿只读特化）：**无** `dw_in` 口（`ChCpuBridgeDwPort<false>` 为空）
using BridgeRoDut = ch::ch_cpu::ChCpuMemBridge<32, 4, 32, 4, false>;

/// ⚠️ 别名放命名空间作用域：宏参数按**顶层逗号**切分 ⇒ 模板实参列表里的逗号
///    （`MemMappedResponder<32, 4, 32, 4>`）会切裂 `DUAL_BACKEND_TEST_PAIR` 的实参。
using FabricRsp = MemMappedResponder<32, 4, 32, 4>;

/// A 通道面（producer）：`a_in` = `StreamInPorts<PA>` ⇒ payload/valid 是 `ch_in` · ready 是 `ch_out`
struct BridgeInFace {
    ch_in<ch_uint<codec::kAddrPayloadW>> &payload;
    ch_in<ch_bool> &valid;
    ch_out<ch_bool> &ready;
};

/// R 通道面（consumer）：`r_out` = `StreamOutPorts<PR>` ⇒ payload/valid 是 `ch_out` · ready 是 `ch_in`
struct BridgeOutFace {
    ch_out<ch_uint<codec::kRspPayloadW>> &payload;
    ch_out<ch_bool> &valid;
    ch_in<ch_bool> &ready;
};

template <typename DutT> BridgeInFace a_face_of(DutT &dut) {
    return BridgeInFace{dut.io().a_in.payload, dut.io().a_in.valid, dut.io().a_in.ready};
}

template <typename DutT> BridgeOutFace r_face_of(DutT &dut) {
    return BridgeOutFace{dut.io().r_out.payload, dut.io().r_out.valid, dut.io().r_out.ready};
}

struct ChannelToken {
    int id = 0;
};

/// 读事务的地址与数据（**手推**）
inline constexpr std::uint64_t kReadAddr = 0x8000'0100ull;
inline constexpr std::uint64_t kReadWord = 0xC0DE'F00Dull;
inline constexpr std::uint64_t kTag = 3ull;

/// 预装载图案（4 字节 · 小端 ⇒ 整字 = 0xC0DEF00D）
inline const std::vector<std::uint8_t> &read_pattern() {
    static const std::vector<std::uint8_t> kBytes = {0x0D, 0xF0, 0xDE, 0xC0};
    return kBytes;
}

}  // namespace

DUAL_BACKEND_TEST_PAIR(
    BridgeDut,
    "ch-verif stream: bridge CPU-profile read maps to a fabric request and returns an R packet",
    "[ch-verif][stream][bridge][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);

        ChannelToken chan;
        StreamScoreboard sb;

        BridgeInFace a_face = a_face_of(dev.instance());
        BridgeOutFace r_face = r_face_of(dev.instance());
        StreamProducer<BridgeInFace> prod(sim, a_face);
        StreamConsumer<BridgeOutFace> cons(sim, r_face);
        prod.attach_scoreboard(&sb, &chan);
        cons.attach_scoreboard(&sb, &chan);

        // 夹具前提：`fabric` 侧从端（TB 侧应答模型）⇒ bridge 的请求才会被应答
        FabricRsp rsp(sim, io.fabric);

        MemMappedScheduler sched(sim);
        sched.register_bfm(&prod);
        sched.register_bfm(&cons);
        sched.register_bfm(&rsp);
        sched.set_reset_source(&io.rst_n);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: hand-derived
        // @observe: r_out.payload / r_out.valid / opcode_err
        rsp.preload(kReadAddr, read_pattern());

        // 期望：TB 响应计划（读数据 + 状态 + tag）⇒ 与观测同源
        const std::uint64_t exp_rsp =
            codec::pack_rsp(kReadWord, /*mask=*/0xFull, /*status=*/0 /*Okay*/,
                            /*tag=*/kTag, /*bad=*/false, /*dst=*/0, /*opcode=*/0, /*last=*/true);
        sb.expect(&chan, exp_rsp);
        prod.submit(codec::pack_addr(kReadAddr, /*size=*/2, /*len=*/0, /*mask=*/0xFull,
                                     /*tag=*/kTag, /*dst=*/0, /*opcode=*/0 /*Get*/, /*last=*/true));

        run_until_quiescent(
            sched, [&]() { return cons.observed_count() == 1u; },
            [&]() { return cons.observed_count(); }, /*max_cycles=*/400, "bridge:r_out");

        REQUIRE(cons.observed_count() == 1u);
        REQUIRE(cons.observed().size() == 1u);
        REQUIRE(cons.observed()[0] == exp_rsp);
        // 字段级断言（手推的语义内容）
        REQUIRE(codec::rsp_data(cons.observed()[0]) == kReadWord);
        REQUIRE(codec::rsp_status(cons.observed()[0]) == 0u);  // Okay
        REQUIRE(codec::rsp_tag(cons.observed()[0]) == kTag);
        REQUIRE(codec::rsp_bad(cons.observed()[0]) == false);
        // 非法帧的观测出口本场景**不**应出现
        REQUIRE(pv(sim, io.opcode_err) == 0u);
        REQUIRE(sb.pending_total() == 0u);
        sb.finalize();

        // ── R-1 / R-3（真实复位钩子）：复位期驱动值 + 在途清空 ─────────────
        prod.submit(codec::pack_addr(0x1000u, 2u, 0u, 0xFull, kTag, 0u, 0u, true));
        REQUIRE(prod.queued() == 1u);
        sim.set_input_value(io.rst_n, 0);
        sched.step_once();  // reset 进入 ⇒ notify_reset ⇒ 在途清空 + 复位期驱动值
        REQUIRE(prod.queued() == 0u);
        REQUIRE(prod.idle());
        REQUIRE(cons.observed().empty());
        REQUIRE(pv(sim, io.a_in.valid) == 0u);
        REQUIRE(pv(sim, io.a_in.payload) == 0u);
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();  // 复位释放首拍：保持判据豁免 ⇒ 不误报
        REQUIRE(cons.observed().empty());
    });

// ── 表 B 行 1 · 只读变体（`kWriteCapable=false`）：只绑 `a_in` / `r_out`（**无** `dw_in`）──
DUAL_BACKEND_TEST_PAIR(
    BridgeRoDut,
    "ch-verif stream: readonly bridge maps a CPU-profile read and returns an R packet",
    "[ch-verif][stream][bridge][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 1);

        ChannelToken chan;
        StreamScoreboard sb;

        BridgeInFace a_face = a_face_of(dev.instance());
        BridgeOutFace r_face = r_face_of(dev.instance());
        StreamProducer<BridgeInFace> prod(sim, a_face);
        StreamConsumer<BridgeOutFace> cons(sim, r_face);
        prod.attach_scoreboard(&sb, &chan);
        cons.attach_scoreboard(&sb, &chan);

        // 夹具前提：`fabric` 侧从端（读变体只绑 a_in / r_out + fabric 应答）
        FabricRsp rsp(sim, io.fabric);

        MemMappedScheduler sched(sim);
        sched.register_bfm(&prod);
        sched.register_bfm(&cons);
        sched.register_bfm(&rsp);
        sched.set_reset_source(&io.rst_n);

        sim.set_input_value(io.rst_n, 0);
        sched.step_once();
        sim.set_input_value(io.rst_n, 1);
        sched.step_once();

        // @expect-source: hand-derived
        // @observe: r_out.payload / r_out.valid / opcode_err
        rsp.preload(kReadAddr, read_pattern());

        const std::uint64_t exp_rsp =
            codec::pack_rsp(kReadWord, /*mask=*/0xFull, /*status=*/0 /*Okay*/,
                            /*tag=*/kTag, /*bad=*/false, /*dst=*/0, /*opcode=*/0, /*last=*/true);
        sb.expect(&chan, exp_rsp);
        prod.submit(codec::pack_addr(kReadAddr, /*size=*/2, /*len=*/0, /*mask=*/0xFull,
                                     /*tag=*/kTag, /*dst=*/0, /*opcode=*/0 /*Get*/, /*last=*/true));

        run_until_quiescent(
            sched, [&]() { return cons.observed_count() == 1u; },
            [&]() { return cons.observed_count(); }, /*max_cycles=*/400, "bridge:r_out");

        REQUIRE(cons.observed_count() == 1u);
        REQUIRE(cons.observed()[0] == exp_rsp);
        REQUIRE(codec::rsp_data(cons.observed()[0]) == kReadWord);
        REQUIRE(pv(sim, io.opcode_err) == 0u);
        REQUIRE(sb.pending_total() == 0u);
        sb.finalize();
    });
