// tests/test_ch_verif_stream_fetchdata.cpp
//
// ADR-105 边界流族 · **表 B 行 3 / 4**（`ChFetchUnitT` 的 `a_out`/`r_in` 与
// `ChDataUnitT` 的 `a_out`/`dw_out`/`r_in` 外部访存腿）：
//   · 期望 = **TB 响应计划**（手推字段值）+ 测试侧宿主 codec 的机械打包
//     （`ch_verif_stream_codec.h`）⇒ 与仿真采样无关（禁 training）。
//   · 观测 = DUT 输出端口（`a_out.payload` / `out.valid` / `dw_out.payload` /
//     `rsp_valid` / `fetch_err` / `data_err`）—— 读 DUT `ch_out` 合法。
//   · 内部级间 token 口（`out`）**不**绑流族 BFM（表 C 排除类）⇒ TB 侧手动
//     驱动 `out.ready` 并采样 `out.valid`。
//
// ⚠️ `r_in` 的 `ready` 在既有单元里恒 1 ⇒ 响应**必须**在观察到 A 握手后提交
//    （早交会被 DUT 提前吞掉）。
// ⚠️ 期望全部**手推**（禁抄仿真输出）。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"
#include "ch_verif_stream_codec.h"
#include "ch_verif_stream_faces.h"

#include "ch-verif/ch_verif_stream.h"
#include "ch-cpu/core/data_unit.h"
#include "ch-cpu/core/fetch_unit.h"
#include "ch-cpu/riscv/rv32i_isa.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace ch;
using namespace ch::core;
using namespace ch::ch_verif;
using namespace ch_verif_test;
namespace codec = ch_verif_stream_codec;

namespace {

// ── DUT 类型别名（命名空间作用域 ⇒ 宏第一个实参不含逗号）──────────────────
using FetchUnitDut = ch::ch_cpu::ChFetchUnitT<ch::ch_cpu::Rv32iIsa, 32, 4, 32, 4>;
using DataUnitDut = ch::ch_cpu::ChDataUnitT<ch::ch_cpu::Rv32iIsa, 32, 4, 32, 4>;
using FetchPA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
using FetchPR = ch::ch_cpu::ChCpuRspPayload<32, 4, 4>;
using FetchIfId = ch::ch_cpu::IfIdPayloadT<ch::ch_cpu::Rv32iIsa>;
using DataPA = ch::ch_cpu::ChCpuAddrPayload<32, 4, 4>;
using DataPDW = ch::ch_cpu::ChCpuDataPayload<32, 4, 4>;
using DataPR = ch::ch_cpu::ChCpuRspPayload<32, 4, 4>;

template <typename DutT> AOutFace a_out_face_of(DutT &dut) {
    return AOutFace{dut.io().a_out.payload, dut.io().a_out.valid, dut.io().a_out.ready};
}
template <typename DutT> DwOutFace dw_out_face_of(DutT &dut) {
    return DwOutFace{dut.io().dw_out.payload, dut.io().dw_out.valid, dut.io().dw_out.ready};
}
template <typename DutT> RInFace r_in_face_of(DutT &dut) {
    return RInFace{dut.io().r_in.payload, dut.io().r_in.valid, dut.io().r_in.ready};
}

/// 通道句柄（测试侧令牌对象 ⇒ 生命周期限于本 TEST_CASE）
struct ChannelToken {
    int id = 0;
};

// ── 手推常量（命名空间作用域 ⇒ 避开宏参数按顶层逗号切分）──────────────────
inline constexpr std::uint64_t kFetchPc = 0x8000'0100ull;
inline constexpr std::uint64_t kFetchInstr = 0x0050'0093ull;
inline constexpr std::uint64_t kDataAddr = 0x8000'0200ull;
inline constexpr std::uint64_t kDataWord = 0xDEAD'BEEFull;
inline constexpr std::uint64_t kDataWriteAddr = 0x8000'0300ull;
inline constexpr std::uint64_t kDataWriteWord = 0xCAFE'F00Dull;
inline constexpr std::uint64_t kFirstTag = 1ull;

/// fetch 单元运行结果（**纯观测** · 不含期望推断）
struct FetchRun {
    std::vector<std::uint64_t> a_observed;
    std::uint64_t r_accepted = 0;
    bool out_seen = false;
    std::uint64_t out_payload = 0;
    std::uint64_t fetch_err = 0;
    std::uint64_t opcode_err = 0;
    std::size_t a_after = 0;
};

/// data 单元运行结果（**纯观测**）
struct DataRun {
    std::vector<std::uint64_t> a_observed;
    std::vector<std::uint64_t> dw_observed;
    std::uint64_t r_accepted = 0;
    bool rsp_seen = false;
    std::uint64_t rsp_rdata = 0;
    std::uint64_t rsp_err = 0;
    std::uint64_t data_err = 0;
    std::uint64_t opcode_err = 0;
};

// ── 路由 / 响应计划（**手推** · 不持 `Simulator&`）──────────────────────
inline std::uint64_t expected_fetch_a() {
    // addr=kFetchPc · size=2 (log2(SW=4)) · len=0 · mask=0xF · tag=1 · dst=0
    // · opcode=Get(0) · last=1
    return codec::pack_addr(kFetchPc, 2u, 0u, 0xFull, kFirstTag, 0u, 0u, true);
}
inline std::uint64_t expected_fetch_rsp() {
    // data=kFetchInstr · mask=0xF · status=0 (Okay) · tag=1 · bad=false · dst=0
    // · opcode=0 · last=1
    return codec::pack_rsp(kFetchInstr, 0xFull, 0u, kFirstTag, false, 0u, 0u, true);
}
inline std::uint64_t expected_data_read_a() {
    // 读：mask = all_mask (0xF) · opcode = Get(0)
    return codec::pack_addr(kDataAddr, 2u, 0u, 0xFull, kFirstTag, 0u, 0u, true);
}
inline std::uint64_t expected_data_write_a() {
    // 写且 mask == all_mask ⇒ PutFull(1) · mask = 请求 mask (0xF)
    return codec::pack_addr(kDataWriteAddr, 2u, 0u, 0xFull, kFirstTag, 0u, 1u, true);
}
inline std::uint64_t expected_data_write_dw() {
    return codec::pack_data(kDataWriteWord, 0xFull, kFirstTag, 0u, 1u, true);
}
inline std::uint64_t expected_data_rsp(std::uint64_t word) {
    return codec::pack_rsp(word, 0xFull, 0u, kFirstTag, false, 0u, 0u, true);
}

// ── fetch 场景（表 B 行 3）──────────────────────────────────────────────
template <typename DutT> FetchRun run_fetch_read(DutT &dut, ch::Simulator &sim) {
    auto &io = dut.io();
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.pc_in, kFetchPc);
    sim.set_input_value(io.redirect, 0);
    sim.set_input_value(io.out.ready, 1);

    ChannelToken a_chan;
    ChannelToken r_chan;
    StreamScoreboard sb;

    AOutFace a_face = a_out_face_of(dut);
    RInFace r_face = r_in_face_of(dut);
    StreamConsumer<AOutFace> cons_a(sim, a_face);
    StreamProducer<RInFace> prod_r(sim, r_face);
    cons_a.attach_scoreboard(&sb, &a_chan);
    prod_r.attach_scoreboard(&sb, &r_chan);

    const std::uint64_t exp_a = expected_fetch_a();
    sb.expect(&a_chan, exp_a);

    MemMappedScheduler sched(sim);
    sched.register_bfm(&cons_a);
    sched.register_bfm(&prod_r);
    sched.set_reset_source(&io.rst_n);

    sim.set_input_value(io.rst_n, 0);
    sched.step_once();
    sim.set_input_value(io.rst_n, 1);
    sched.step_once();

    // A 握手（DUT 在 send_a 态驱动 a_out）
    sched.run_until([&]() { return cons_a.observed_count() != 0u; }, 16, "fetch:a_out");
    REQUIRE(cons_a.observed_count() == 1u);

    // 提交 R 响应（TB 响应计划 · 手推）
    prod_r.submit(expected_fetch_rsp());

    FetchRun run;
    sched.run_until([&]() { return pv(sim, io.out.valid) == 1u; }, 16, "fetch:out");
    run.out_seen = true;
    run.out_payload = pv(sim, io.out.payload);
    // 空闲窗口（`served_valid=1` ⇒ 不重发）
    for (unsigned i = 0; i < 4; ++i) {
        sched.step_once();
    }

    run.a_observed = cons_a.observed();
    run.a_after = cons_a.observed_count();
    run.r_accepted = prod_r.accepted();
    run.fetch_err = pv(sim, io.fetch_err);
    run.opcode_err = pv(sim, io.opcode_err);
    REQUIRE(sb.pending_total() == 0u);
    sb.finalize();
    return run;
}

// ── data 场景（表 B 行 4 · 读 / 写）─────────────────────────────────────
/// `write == false` ⇒ 读路径（`a_out` → `r_in`）；`write == true` ⇒ 写路径
/// （`a_out` → `dw_out` → `r_in`）
template <typename DutT> DataRun run_data(DutT &dut, ch::Simulator &sim, bool write) {
    auto &io = dut.io();
    const std::uint64_t word = write ? kDataWriteWord : kDataWord;
    const std::uint64_t addr = write ? kDataWriteAddr : kDataAddr;

    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.req_valid, 0);
    sim.set_input_value(io.req_write, write ? 1 : 0);
    sim.set_input_value(io.req_addr, addr);
    sim.set_input_value(io.req_wdata, write ? kDataWriteWord : 0);
    sim.set_input_value(io.req_mask, 0xFull);

    ChannelToken a_chan;
    ChannelToken dw_chan;
    ChannelToken r_chan;
    StreamScoreboard sb;

    AOutFace a_face = a_out_face_of(dut);
    DwOutFace dw_face = dw_out_face_of(dut);
    RInFace r_face = r_in_face_of(dut);
    StreamConsumer<AOutFace> cons_a(sim, a_face);
    StreamConsumer<DwOutFace> cons_dw(sim, dw_face);
    StreamProducer<RInFace> prod_r(sim, r_face);
    cons_a.attach_scoreboard(&sb, &a_chan);
    cons_dw.attach_scoreboard(&sb, &dw_chan);
    prod_r.attach_scoreboard(&sb, &r_chan);

    const std::uint64_t exp_a = write ? expected_data_write_a() : expected_data_read_a();
    sb.expect(&a_chan, exp_a);
    if (write) {
        sb.expect(&dw_chan, expected_data_write_dw());
    }

    MemMappedScheduler sched(sim);
    sched.register_bfm(&cons_a);
    if (write) {
        sched.register_bfm(&cons_dw);
    }
    sched.register_bfm(&prod_r);
    sched.set_reset_source(&io.rst_n);

    sim.set_input_value(io.rst_n, 0);
    sched.step_once();
    sim.set_input_value(io.rst_n, 1);
    sched.step_once();

    // 发起请求（req_valid 一拍）
    sim.set_input_value(io.req_valid, 1);
    sched.step_once();
    sim.set_input_value(io.req_valid, 0);

    sched.run_until([&]() { return cons_a.observed_count() != 0u; }, 16, "data:a_out");
    REQUIRE(cons_a.observed_count() == 1u);

    if (write) {
        sched.run_until([&]() { return cons_dw.observed_count() != 0u; }, 16, "data:dw_out");
        REQUIRE(cons_dw.observed_count() == 1u);
    }

    // 提交 R 响应（写：data 任意 0 · 读：data = kDataWord）
    prod_r.submit(expected_data_rsp(write ? 0u : word));

    DataRun run;
    sched.run_until([&]() { return pv(sim, io.rsp_valid) == 1u; }, 16, "data:rsp");
    run.rsp_seen = true;
    run.rsp_rdata = pv(sim, io.rsp_rdata);
    run.rsp_err = pv(sim, io.rsp_err);
    for (unsigned i = 0; i < 2; ++i) {
        sched.step_once();
    }

    run.a_observed = cons_a.observed();
    run.dw_observed = cons_dw.observed();
    run.r_accepted = prod_r.accepted();
    run.data_err = pv(sim, io.data_err);
    run.opcode_err = pv(sim, io.opcode_err);
    REQUIRE(sb.pending_total() == 0u);
    sb.finalize();
    return run;
}

// ── DUT 侧负向夹具（B3/B4）：`r_in` 反压保持被破坏 ──────────────────────
/// 缺陷：对外 `r_in.ready` 恒 0（反压**永不释放**）⇒ TB 侧 producer 从未握手；
/// 但内部按 `r_in.valid` 消费（内层自身的 ready 恒 1 未接出）⇒
/// 「在 `ready=0`（反压）期间仍消耗了数据」⇒ 握手契约被破坏。
class FetchRInBrokenDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         ch_in<ch_uint<32>> pc_in{"pc_in"};
         ch_in<ch_bool> redirect{"redirect"};
         ch::ch_cpu::StreamOutPorts<FetchPA> a_out{"a_"};
         ch::ch_cpu::StreamInPorts<FetchPR> r_in{"r_"};
         ch::ch_cpu::StreamOutPorts<FetchIfId> out{"out_"};
         ch_out<ch_bool> fetch_err{"fetch_err"};
         ch_out<ch_bool> opcode_err{"opcode_err"};)

    ch::ch_module<FetchUnitDut> inner{"u"};

    explicit FetchRInBrokenDut(ch::Component *parent = nullptr,
                               const std::string &name = "fetch_rin_broken_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        inner.io().rst_n <<= io().rst_n;
        inner.io().pc_in <<= io().pc_in;
        inner.io().redirect <<= io().redirect;

        io().a_out.payload <<= inner.io().a_out.payload;
        io().a_out.valid <<= inner.io().a_out.valid;
        inner.io().a_out.ready <<= io().a_out.ready;

        inner.io().r_in.payload <<= io().r_in.payload;
        inner.io().r_in.valid <<= io().r_in.valid;
        io().r_in.ready <<= ch_bool(false);  // 缺陷：反压恒拉低

        io().out.payload <<= inner.io().out.payload;
        io().out.valid <<= inner.io().out.valid;
        inner.io().out.ready <<= io().out.ready;

        io().fetch_err <<= inner.io().fetch_err;
        io().opcode_err <<= inner.io().opcode_err;
    }
};

/// 缺陷（同 B4 · data 单元）：对外 `r_in.ready` 恒 0 而内部仍消费
class DataRInBrokenDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         ch_in<ch_bool> req_valid{"req_valid"};
         ch_out<ch_bool> req_ready{"req_ready"};
         ch_in<ch_bool> req_write{"req_write"};
         ch_in<ch_uint<32>> req_addr{"req_addr"};
         ch_in<ch_uint<32>> req_wdata{"req_wdata"};
         ch_in<ch_uint<4>> req_mask{"req_mask"};
         ch_out<ch_bool> rsp_valid{"rsp_valid"};
         ch_out<ch_uint<32>> rsp_rdata{"rsp_rdata"};
         ch_out<ch_bool> rsp_err{"rsp_err"};
         ch::ch_cpu::StreamOutPorts<DataPA> a_out{"a_"};
         ch::ch_cpu::StreamOutPorts<DataPDW> dw_out{"dw_"};
         ch::ch_cpu::StreamInPorts<DataPR> r_in{"r_"};
         ch_out<ch_bool> data_err{"data_err"};
         ch_out<ch_bool> opcode_err{"opcode_err"};)

    ch::ch_module<DataUnitDut> inner{"u"};

    explicit DataRInBrokenDut(ch::Component *parent = nullptr,
                              const std::string &name = "data_rin_broken_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        inner.io().rst_n <<= io().rst_n;
        inner.io().req_valid <<= io().req_valid;
        io().req_ready <<= inner.io().req_ready;
        inner.io().req_write <<= io().req_write;
        inner.io().req_addr <<= io().req_addr;
        inner.io().req_wdata <<= io().req_wdata;
        inner.io().req_mask <<= io().req_mask;
        io().rsp_valid <<= inner.io().rsp_valid;
        io().rsp_rdata <<= inner.io().rsp_rdata;
        io().rsp_err <<= inner.io().rsp_err;

        io().a_out.payload <<= inner.io().a_out.payload;
        io().a_out.valid <<= inner.io().a_out.valid;
        inner.io().a_out.ready <<= io().a_out.ready;
        io().dw_out.payload <<= inner.io().dw_out.payload;
        io().dw_out.valid <<= inner.io().dw_out.valid;
        inner.io().dw_out.ready <<= io().dw_out.ready;

        inner.io().r_in.payload <<= io().r_in.payload;
        inner.io().r_in.valid <<= io().r_in.valid;
        io().r_in.ready <<= ch_bool(false);  // 缺陷：反压恒拉低

        io().data_err <<= inner.io().data_err;
        io().opcode_err <<= inner.io().opcode_err;
    }
};

}  // namespace

// ── 表 B 行 3：fetch 外部访存腿（a_out / r_in）──────────────────────────
DUAL_BACKEND_TEST_PAIR(
    FetchUnitDut,
    "ch-verif stream: fetch unit A/R legs carry the hand-derived instruction word",
    "[ch-verif][stream][fetch][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: a_out.payload / a_out.valid / out.valid / fetch_err / opcode_err
        const FetchRun r = run_fetch_read(dev.instance(), sim);
        REQUIRE(r.a_observed.size() == 1u);
        REQUIRE(r.a_observed[0] == expected_fetch_a());
        REQUIRE(codec::a_addr(r.a_observed[0]) == kFetchPc);
        REQUIRE(codec::a_size(r.a_observed[0]) == 2u);
        REQUIRE(codec::a_mask(r.a_observed[0]) == 0xFull);
        REQUIRE(codec::a_tag(r.a_observed[0]) == kFirstTag);
        REQUIRE(codec::a_opcode(r.a_observed[0]) == 0u);  // Get
        REQUIRE(codec::a_last(r.a_observed[0]));
        REQUIRE(r.r_accepted == 1u);
        REQUIRE(r.out_seen);
        REQUIRE(r.out_payload == codec::pack_if_id(kFetchPc, kFetchInstr));
        REQUIRE(r.fetch_err == 0u);
        REQUIRE(r.opcode_err == 0u);
        REQUIRE(r.a_after == 1u);  // 无重发
    });

// ── 表 B 行 4：data 外部访存腿（读路径 a_out / r_in）─────────────────────
DUAL_BACKEND_TEST_PAIR(
    DataUnitDut,
    "ch-verif stream: data unit read leg carries the hand-derived request and returns data",
    "[ch-verif][stream][data][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: a_out.payload / a_out.valid / rsp_valid / rsp_rdata / data_err
        const DataRun r = run_data(dev.instance(), sim, /*write=*/false);
        REQUIRE(r.a_observed.size() == 1u);
        REQUIRE(r.a_observed[0] == expected_data_read_a());
        REQUIRE(codec::a_addr(r.a_observed[0]) == kDataAddr);
        REQUIRE(codec::a_opcode(r.a_observed[0]) == 0u);  // Get
        REQUIRE(r.dw_observed.empty());
        REQUIRE(r.r_accepted == 1u);
        REQUIRE(r.rsp_seen);
        REQUIRE(r.rsp_rdata == kDataWord);
        REQUIRE(r.rsp_err == 0u);
        REQUIRE(r.data_err == 0u);
        REQUIRE(r.opcode_err == 0u);
    });

// ── 表 B 行 4：data 写路径（a_out / dw_out / r_in）───────────────────────
DUAL_BACKEND_TEST_PAIR(
    DataUnitDut,
    "ch-verif stream: data unit write leg emits A and DW payloads before the response",
    "[ch-verif][stream][data][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: a_out.payload / a_out.valid / dw_out.payload / dw_out.valid / rsp_valid
        const DataRun r = run_data(dev.instance(), sim, /*write=*/true);
        REQUIRE(r.a_observed.size() == 1u);
        REQUIRE(r.a_observed[0] == expected_data_write_a());
        REQUIRE(codec::a_addr(r.a_observed[0]) == kDataWriteAddr);
        REQUIRE(codec::a_opcode(r.a_observed[0]) == 1u);  // PutFull
        REQUIRE(r.dw_observed.size() == 1u);
        REQUIRE(r.dw_observed[0] == expected_data_write_dw());
        REQUIRE(codec::dw_data(r.dw_observed[0]) == kDataWriteWord);
        REQUIRE(codec::dw_mask(r.dw_observed[0]) == 0xFull);
        REQUIRE(codec::dw_tag(r.dw_observed[0]) == kFirstTag);
        REQUIRE(codec::dw_opcode(r.dw_observed[0]) == 1u);  // PutFull
        REQUIRE(codec::dw_last(r.dw_observed[0]));
        REQUIRE(r.r_accepted == 1u);
        REQUIRE(r.rsp_seen);
        REQUIRE(r.rsp_err == 0u);
        REQUIRE(r.data_err == 0u);
        REQUIRE(r.opcode_err == 0u);
    });

// ── 负向夹具 B3：fetch 的 `r_in` 反压保持被破坏 ⇒ 手推期望「R 握手一次」不成立
DUAL_BACKEND_TEST_PAIR(
    FetchRInBrokenDut,
    "ch-verif stream: fetch negative fixture breaks r_in backpressure hold",
    "[ch-verif][stream][fetch][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: r_in.ready / a_out.payload / out.valid
        const FetchRun r = run_fetch_read(dev.instance(), sim);
        // 手推期望：R 响应被 DUT 握手一次 ⇒ 变异 DUT 上**不成立**（双后端必红）
        REQUIRE(r.r_accepted == 0u);
        // 缺陷形态：DUT 在 `ready=0`（反压）期间仍消费了响应并产出指令
        REQUIRE(r.out_seen);
        REQUIRE(r.out_payload == codec::pack_if_id(kFetchPc, kFetchInstr));
    });

// ── 负向夹具 B4：data 的 `r_in` 反压保持被破坏 ⇒ 手推期望「R 握手一次」不成立
DUAL_BACKEND_TEST_PAIR(
    DataRInBrokenDut,
    "ch-verif stream: data negative fixture breaks r_in backpressure hold",
    "[ch-verif][stream][data][dual]", [&]() {
        mark_verilator_ran();
        // @expect-source: hand-derived
        // @observe: r_in.ready / rsp_valid / rsp_rdata
        const DataRun r = run_data(dev.instance(), sim, /*write=*/false);
        // 手推期望：R 响应被 DUT 握手一次 ⇒ 变异 DUT 上**不成立**（双后端必红）
        REQUIRE(r.r_accepted == 0u);
        // 缺陷形态：DUT 在 `ready=0`（反压）期间仍消费了响应并产出 rsp
        REQUIRE(r.rsp_seen);
        REQUIRE(r.rsp_rdata == kDataWord);
    });
