// tests/test_ch_cpu_mem_bridge.cpp
//
// ADR-098 D2 组件级判据：`ChCpuMemBridge`（CPU-profile ↔ canonical MemMapped 单拍桥）
//
// 手推期望（权威 = ADR-098 D2 + V2 + 本 change 的 design.md）：
//   · 读：Get → rd_req（addr/opcode/size/len=0/burst=INCR/id=锁存 tag）→ rd_beat → R
//   · 写：PutFull/PutPartial → wr_addr → wr_beat（data/wstrb/last=1）→ wr_resp → R
//   · `norm(resp, corrupt)`：Okay && corrupt ⇒ SlaveErr；其余原样；恒有 `bad == (status != Okay)`
//   · `R.tag` = 桥锁存的 CPU 请求 tag（**不取**下游 id ⇒ 无 ID 协议恒 0 也安全）
//   · 读/写响应合流为单一 R：同拍均到达 ⇒ 读优先 + 写 1 深保持（读交付后的下一拍）
//   · `rd_beat.last != 1` ⇒ 显式失败应答（SlaveErr · data=0 · bad=1）+ opcode_err
//   · CPU-profile 从端契约：early-DW 1 深槽 · 孤儿 DW 丢弃 + 单拍脉冲 · mask 一致性
//   · 违例（表外 opcode / len!=0 / last!=1 / mask 违例）⇒ 本地消费（不发事务 · 不等 R）
//   · 复位：rst_n=0 ⇒ R valid=0 + 内部暂存清除；空闲拍 opcode_err 不误报
//
// ⚠️ 零 `include/cpu` 纪律（ADR-096 D1）：本文件不 include 任何 `cpu/**` 头。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"
#include "dual_backend_fixture.h"

#include "ch-cpu/core/mem_bridge.h"
#include "interconnect/canonical/mem_mapped.h"

#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::ch_cpu;

namespace {

constexpr unsigned kAW = 32;
constexpr unsigned kIDW = 4;
constexpr unsigned kDW = 32;
constexpr unsigned kSW = 4;

// CPU profile opcode（自有编码 0/1/2 · 不引用 canonical kOp*）
constexpr uint64_t kCpuOpGet = ChCpuChannelProfile::kOpGet;
constexpr uint64_t kCpuOpPutFull = ChCpuChannelProfile::kOpPutFull;
constexpr uint64_t kCpuOpPutPartial = ChCpuChannelProfile::kOpPutPartial;

// canonical resp 编码
constexpr uint64_t kRespOkayV = kRespOkay;
constexpr uint64_t kRespExOkayV = kRespExOkay;
constexpr uint64_t kRespSlaveErrV = kRespSlaveErr;
constexpr uint64_t kRespRetryV = kRespRetry;
constexpr uint64_t kRespDeniedV = kRespDenied;

/// DUT：flat CPU 侧（可注入非法帧）+ fabric 侧 canonical 端口 + 观测口。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW, bool kWriteCapable>
class BridgeDutT : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        // ── CPU 侧（flat）──────────────────────────────────────────
        ch_in<ch_uint<AW>> a_addr{"a_addr"};
        ch_in<ch_uint<3>> a_size{"a_size"};
        ch_in<ch_uint<8>> a_len{"a_len"};
        ch_in<ch_uint<SW>> a_mask{"a_mask"};
        ch_in<ch_uint<IDW>> a_tag{"a_tag"};
        ch_in<ch_uint<4>> a_opcode{"a_opcode"};
        ch_in<ch_uint<4>> a_dst{"a_dst"};
        ch_in<ch_bool> a_last{"a_last"};
        ch_in<ch_bool> a_valid{"a_valid"};
        ch_out<ch_bool> a_ready{"a_ready"};
        ch_in<ch_uint<DW>> dw_data{"dw_data"};
        ch_in<ch_uint<SW>> dw_mask{"dw_mask"};
        ch_in<ch_uint<IDW>> dw_tag{"dw_tag"};
        ch_in<ch_bool> dw_last{"dw_last"};
        ch_in<ch_bool> dw_valid{"dw_valid"};
        ch_out<ch_bool> dw_ready{"dw_ready"};
        ch_out<ch_uint<DW>> r_data{"r_data"};
        ch_out<ch_uint<SW>> r_mask{"r_mask"};
        ch_out<ch_uint<3>> r_status{"r_status"};
        ch_out<ch_uint<IDW>> r_tag{"r_tag"};
        ch_out<ch_bool> r_bad{"r_bad"};
        ch_out<ch_bool> r_valid{"r_valid"};
        ch_in<ch_bool> r_ready{"r_ready"};
        ch_out<ch_uint<4>> r_dst{"r_dst"};
        ch_out<ch_uint<4>> r_opcode{"r_opcode"};
        ch_out<ch_bool> r_last{"r_last"};
        // ── fabric 侧（canonical MemMapped 从端口面）───────────────
        MemMappedSlavePorts<AW, IDW, DW, SW> fabric{"fabric_"};
        // ── 观测 ─────────────────────────────────────────────────
        ch_out<ch_bool> opcode_err{"opcode_err"};
    )

    BridgeDutT(ch::Component *parent = nullptr, const std::string &name = "bridge_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::ch_module<ChCpuMemBridge<AW, IDW, DW, SW, kWriteCapable>> bridge{"bridge"};
        bridge.io().rst_n <<= ch_bool(io().rst_n.impl());

        // CPU 侧 flat → CPU profile payload（bundle 布局为唯一真源）
        ChCpuAddrPayload<AW, IDW, SW> pa;
        pa.fields.addr = ch_uint<AW>(io().a_addr.impl());
        pa.fields.size = ch_uint<3>(io().a_size.impl());
        pa.fields.len = ch_uint<8>(io().a_len.impl());
        pa.fields.mask = ch_uint<SW>(io().a_mask.impl());
        pa.fields.tag = ch_uint<IDW>(io().a_tag.impl());
        pa.dst = ch_uint<4>(io().a_dst.impl());
        pa.opcode = ch_uint<4>(io().a_opcode.impl());
        pa.last = ch_bool(io().a_last.impl());
        bridge.io().a_in.payload <<= ch_cpu_pack(pa);
        bridge.io().a_in.valid <<= ch_bool(io().a_valid.impl());
        io().a_ready <<= ch_bool(bridge.io().a_in.ready.impl());

        if constexpr (kWriteCapable) {
            ChCpuDataPayload<DW, SW, IDW> pdw;
            pdw.fields.data = ch_uint<DW>(io().dw_data.impl());
            pdw.fields.mask = ch_uint<SW>(io().dw_mask.impl());
            pdw.fields.tag = ch_uint<IDW>(io().dw_tag.impl());
            pdw.dst = ch_uint<4>(io().a_dst.impl());
            pdw.opcode = ch_uint<4>(io().a_opcode.impl());
            pdw.last = ch_bool(io().dw_last.impl());
            bridge.io().dw.dw_in.payload <<= ch_cpu_pack(pdw);
            bridge.io().dw.dw_in.valid <<= ch_bool(io().dw_valid.impl());
            io().dw_ready <<= ch_bool(bridge.io().dw.dw_in.ready.impl());
        } else {
            // I 腿只读特化：桥**无 DW 端口** ⇒ DUT 侧恒 0
            io().dw_ready <<= ch_bool(false);
        }

        // R：bridge 流 → flat
        const auto pr = ch_cpu_unpack<ChCpuRspPayload<DW, SW, IDW>>(
            ch_uint<get_bundle_width<ChCpuRspPayload<DW, SW, IDW>>()>(
                bridge.io().r_out.payload.impl()));
        io().r_data <<= ch_uint<DW>(pr.fields.data.impl());
        io().r_mask <<= ch_uint<SW>(pr.fields.mask.impl());
        io().r_status <<= ch_uint<3>(pr.fields.status.impl());
        io().r_tag <<= ch_uint<IDW>(pr.fields.tag.impl());
        io().r_bad <<= ch_bool(pr.fields.bad.impl());
        io().r_valid <<= ch_bool(bridge.io().r_out.valid.impl());
        bridge.io().r_out.ready <<= ch_bool(io().r_ready.impl());
        io().r_dst <<= ch_uint<4>(pr.dst.impl());
        io().r_opcode <<= ch_uint<4>(pr.opcode.impl());
        io().r_last <<= ch_bool(pr.last.impl());

        // fabric 侧逐叶直连（bridge 输出 → DUT 输入）
        io().fabric.rd_req_addr <<= bridge.io().fabric.rd_req_addr;
        io().fabric.rd_req_opcode <<= bridge.io().fabric.rd_req_opcode;
        io().fabric.rd_req_size <<= bridge.io().fabric.rd_req_size;
        io().fabric.rd_req_len <<= bridge.io().fabric.rd_req_len;
        io().fabric.rd_req_burst <<= bridge.io().fabric.rd_req_burst;
        io().fabric.rd_req_id <<= bridge.io().fabric.rd_req_id;
        io().fabric.rd_req_valid <<= bridge.io().fabric.rd_req_valid;
        io().fabric.rd_beat_ready <<= bridge.io().fabric.rd_beat_ready;
        io().fabric.wr_addr_addr <<= bridge.io().fabric.wr_addr_addr;
        io().fabric.wr_addr_opcode <<= bridge.io().fabric.wr_addr_opcode;
        io().fabric.wr_addr_size <<= bridge.io().fabric.wr_addr_size;
        io().fabric.wr_addr_len <<= bridge.io().fabric.wr_addr_len;
        io().fabric.wr_addr_burst <<= bridge.io().fabric.wr_addr_burst;
        io().fabric.wr_addr_id <<= bridge.io().fabric.wr_addr_id;
        io().fabric.wr_addr_valid <<= bridge.io().fabric.wr_addr_valid;
        io().fabric.wr_beat_data <<= bridge.io().fabric.wr_beat_data;
        io().fabric.wr_beat_wstrb <<= bridge.io().fabric.wr_beat_wstrb;
        io().fabric.wr_beat_last <<= bridge.io().fabric.wr_beat_last;
        io().fabric.wr_beat_valid <<= bridge.io().fabric.wr_beat_valid;
        io().fabric.wr_resp_ready <<= bridge.io().fabric.wr_resp_ready;

        // fabric 侧逐叶直连（DUT 输出 → bridge 输入）
        bridge.io().fabric.rd_req_ready <<= io().fabric.rd_req_ready;
        bridge.io().fabric.rd_beat_data <<= io().fabric.rd_beat_data;
        bridge.io().fabric.rd_beat_resp <<= io().fabric.rd_beat_resp;
        bridge.io().fabric.rd_beat_corrupt <<= io().fabric.rd_beat_corrupt;
        bridge.io().fabric.rd_beat_id <<= io().fabric.rd_beat_id;
        bridge.io().fabric.rd_beat_last <<= io().fabric.rd_beat_last;
        bridge.io().fabric.rd_beat_valid <<= io().fabric.rd_beat_valid;
        bridge.io().fabric.wr_addr_ready <<= io().fabric.wr_addr_ready;
        bridge.io().fabric.wr_beat_ready <<= io().fabric.wr_beat_ready;
        bridge.io().fabric.wr_resp_resp <<= io().fabric.wr_resp_resp;
        bridge.io().fabric.wr_resp_corrupt <<= io().fabric.wr_resp_corrupt;
        bridge.io().fabric.wr_resp_id <<= io().fabric.wr_resp_id;
        bridge.io().fabric.wr_resp_valid <<= io().fabric.wr_resp_valid;

        io().opcode_err <<= ch_bool(bridge.io().opcode_err.impl());
    }
};

using DutRw = BridgeDutT<kAW, kIDW, kDW, kSW, true>;
using DutRo = BridgeDutT<kAW, kIDW, kDW, kSW, false>;
using BridgeDutOne = BridgeDutT<kAW, 1, kDW, kSW, true>;

/// 两腿装配（ADR-098 D2「每腿 1 实例 · 共 2」）：I 腿只读 + D 腿读写，各 1 个桥实例。
/// ⚠️ 走 `ch_module` 嵌套 ⇒ **产物面（Verilog 发射）也覆盖 I 腿的只读变体**。
class BridgePairDut : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        // ── I 腿（只读特化）───────────────────────────────────────
        ch_in<ch_uint<kAW>> i_a_addr{"i_a_addr"};
        ch_in<ch_uint<kIDW>> i_a_tag{"i_a_tag"};
        ch_in<ch_bool> i_a_valid{"i_a_valid"};
        ch_out<ch_bool> i_a_ready{"i_a_ready"};
        ch_out<ch_uint<kAW>> i_rd_req_addr{"i_rd_req_addr"};
        ch_out<ch_bool> i_rd_req_valid{"i_rd_req_valid"};
        ch_out<ch_bool> i_opcode_err{"i_opcode_err"};
        // ── D 腿（读写）───────────────────────────────────────────
        ch_in<ch_uint<kAW>> d_a_addr{"d_a_addr"};
        ch_in<ch_uint<kIDW>> d_a_tag{"d_a_tag"};
        ch_in<ch_bool> d_a_valid{"d_a_valid"};
        ch_out<ch_bool> d_a_ready{"d_a_ready"};
        ch_out<ch_uint<kAW>> d_rd_req_addr{"d_rd_req_addr"};
        ch_out<ch_bool> d_rd_req_valid{"d_rd_req_valid"};
        ch_out<ch_bool> d_opcode_err{"d_opcode_err"};
    )
    BridgePairDut(ch::Component *parent = nullptr, const std::string &name = "bridge_pair_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::ch_module<BridgeDutT<kAW, kIDW, kDW, kSW, false>> ileg{"ileg"};
        ch::ch_module<BridgeDutT<kAW, kIDW, kDW, kSW, true>> dleg{"dleg"};

        // ── I 腿：A 驱动 + 其余输入 tie（未驱动输入会读回未定义值）──
        ileg.io().rst_n <<= ch_bool(io().rst_n.impl());
        ileg.io().a_addr <<= ch_uint<kAW>(io().i_a_addr.impl());
        ileg.io().a_tag <<= ch_uint<kIDW>(io().i_a_tag.impl());
        ileg.io().a_opcode <<= ch_uint<4>(kCpuOpGet);
        ileg.io().a_valid <<= ch_bool(io().i_a_valid.impl());
        ileg.io().a_size <<= ch_uint<3>(2_d);
        ileg.io().a_len <<= ch_uint<8>(0_d);
        ileg.io().a_mask <<= ch_uint<kSW>(0xF);
        ileg.io().a_dst <<= ch_uint<4>(0_d);
        ileg.io().a_last <<= ch_bool(true);
        ileg.io().dw_data <<= ch_uint<kDW>(0_d);
        ileg.io().dw_mask <<= ch_uint<kSW>(0_d);
        ileg.io().dw_tag <<= ch_uint<kIDW>(0_d);
        ileg.io().dw_last <<= ch_bool(true);
        ileg.io().dw_valid <<= ch_bool(false);
        ileg.io().r_ready <<= ch_bool(true);
        ileg.io().fabric.rd_req_ready <<= ch_bool(true);
        ileg.io().fabric.rd_beat_data <<= ch_uint<kDW>(0_d);
        ileg.io().fabric.rd_beat_resp <<= ch_uint<3>(0_d);
        ileg.io().fabric.rd_beat_corrupt <<= ch_bool(false);
        ileg.io().fabric.rd_beat_id <<= ch_uint<kIDW>(0_d);
        ileg.io().fabric.rd_beat_last <<= ch_bool(true);
        ileg.io().fabric.rd_beat_valid <<= ch_bool(false);
        ileg.io().fabric.wr_addr_ready <<= ch_bool(true);
        ileg.io().fabric.wr_beat_ready <<= ch_bool(true);
        ileg.io().fabric.wr_resp_resp <<= ch_uint<3>(0_d);
        ileg.io().fabric.wr_resp_corrupt <<= ch_bool(false);
        ileg.io().fabric.wr_resp_id <<= ch_uint<kIDW>(0_d);
        ileg.io().fabric.wr_resp_valid <<= ch_bool(false);
        io().i_a_ready <<= ch_bool(ileg.io().a_ready.impl());
        io().i_rd_req_addr <<= ch_uint<kAW>(ileg.io().fabric.rd_req_addr.impl());
        io().i_rd_req_valid <<= ch_bool(ileg.io().fabric.rd_req_valid.impl());
        io().i_opcode_err <<= ch_bool(ileg.io().opcode_err.impl());

        // ── D 腿：同上 ────────────────────────────────────────────
        dleg.io().rst_n <<= ch_bool(io().rst_n.impl());
        dleg.io().a_addr <<= ch_uint<kAW>(io().d_a_addr.impl());
        dleg.io().a_tag <<= ch_uint<kIDW>(io().d_a_tag.impl());
        dleg.io().a_opcode <<= ch_uint<4>(kCpuOpGet);
        dleg.io().a_valid <<= ch_bool(io().d_a_valid.impl());
        dleg.io().a_size <<= ch_uint<3>(2_d);
        dleg.io().a_len <<= ch_uint<8>(0_d);
        dleg.io().a_mask <<= ch_uint<kSW>(0xF);
        dleg.io().a_dst <<= ch_uint<4>(0_d);
        dleg.io().a_last <<= ch_bool(true);
        dleg.io().dw_data <<= ch_uint<kDW>(0_d);
        dleg.io().dw_mask <<= ch_uint<kSW>(0_d);
        dleg.io().dw_tag <<= ch_uint<kIDW>(0_d);
        dleg.io().dw_last <<= ch_bool(true);
        dleg.io().dw_valid <<= ch_bool(false);
        dleg.io().r_ready <<= ch_bool(true);
        dleg.io().fabric.rd_req_ready <<= ch_bool(true);
        dleg.io().fabric.rd_beat_data <<= ch_uint<kDW>(0_d);
        dleg.io().fabric.rd_beat_resp <<= ch_uint<3>(0_d);
        dleg.io().fabric.rd_beat_corrupt <<= ch_bool(false);
        dleg.io().fabric.rd_beat_id <<= ch_uint<kIDW>(0_d);
        dleg.io().fabric.rd_beat_last <<= ch_bool(true);
        dleg.io().fabric.rd_beat_valid <<= ch_bool(false);
        dleg.io().fabric.wr_addr_ready <<= ch_bool(true);
        dleg.io().fabric.wr_beat_ready <<= ch_bool(true);
        dleg.io().fabric.wr_resp_resp <<= ch_uint<3>(0_d);
        dleg.io().fabric.wr_resp_corrupt <<= ch_bool(false);
        dleg.io().fabric.wr_resp_id <<= ch_uint<kIDW>(0_d);
        dleg.io().fabric.wr_resp_valid <<= ch_bool(false);
        io().d_a_ready <<= ch_bool(dleg.io().a_ready.impl());
        io().d_rd_req_addr <<= ch_uint<kAW>(dleg.io().fabric.rd_req_addr.impl());
        io().d_rd_req_valid <<= ch_bool(dleg.io().fabric.rd_req_valid.impl());
        io().d_opcode_err <<= ch_bool(dleg.io().opcode_err.impl());
    }
};

template <typename PortT> uint64_t pv(ch::Simulator &sim, PortT &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

} // namespace

// 复位助手（file-scope helper ⇒ rst_n 护栏的 per-TEST-CASE 判据认可）
template <typename IoT> void bridge_reset(ch::Simulator &sim, IoT &io) {
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
}

// 空闲态驱动助手（把所有输入口拉到确定值 · 未驱动输入会读回未定义值）
template <typename IoT> void bridge_idle(ch::Simulator &sim, IoT &io) {
    sim.set_input_value(io.a_addr, 0);
    sim.set_input_value(io.a_size, 2);
    sim.set_input_value(io.a_len, 0);
    sim.set_input_value(io.a_mask, 0xF);
    sim.set_input_value(io.a_tag, 0);
    sim.set_input_value(io.a_opcode, kCpuOpGet);
    sim.set_input_value(io.a_dst, 0);
    sim.set_input_value(io.a_last, 1);
    sim.set_input_value(io.a_valid, 0);
    sim.set_input_value(io.dw_data, 0);
    sim.set_input_value(io.dw_mask, 0);
    sim.set_input_value(io.dw_tag, 0);
    sim.set_input_value(io.dw_last, 1);
    sim.set_input_value(io.dw_valid, 0);
    sim.set_input_value(io.r_ready, 1);
    sim.set_input_value(io.fabric.rd_req_ready, 1);
    sim.set_input_value(io.fabric.rd_beat_data, 0);
    sim.set_input_value(io.fabric.rd_beat_resp, kRespOkayV);
    sim.set_input_value(io.fabric.rd_beat_corrupt, 0);
    sim.set_input_value(io.fabric.rd_beat_id, 0);
    sim.set_input_value(io.fabric.rd_beat_last, 1);
    sim.set_input_value(io.fabric.rd_beat_valid, 0);
    sim.set_input_value(io.fabric.wr_addr_ready, 1);
    sim.set_input_value(io.fabric.wr_beat_ready, 1);
    sim.set_input_value(io.fabric.wr_resp_resp, kRespOkayV);
    sim.set_input_value(io.fabric.wr_resp_corrupt, 0);
    sim.set_input_value(io.fabric.wr_resp_id, 0);
    sim.set_input_value(io.fabric.wr_resp_valid, 0);
}

// ════════════════════════════════════════════════════════════════════════
// 双后端判据（interpreter + verilator）
// ════════════════════════════════════════════════════════════════════════

DUAL_BACKEND_TEST_PAIR(
    DutRw,
    "ch-cpu mem bridge: read path Get -> rd_req -> rd_beat -> R (field-wise mapping)",
    "[ch-cpu][bridge][dual]", [&]() {
        auto &io = dev.instance().io();
        bridge_idle(sim, io);
        bridge_reset(sim, io);

        // ── A：Get · addr=0x1000 · size=log2(SW)=2 · tag=5 ────────
        sim.set_input_value(io.a_addr, 0x1000);
        sim.set_input_value(io.a_size, 2);
        sim.set_input_value(io.a_mask, 0xF);
        sim.set_input_value(io.a_tag, 5);
        sim.set_input_value(io.a_opcode, kCpuOpGet);
        sim.set_input_value(io.a_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.a_ready) == 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);

        // ── fabric 侧：读请求字段逐条 ─────────────────────────────
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.rd_req_valid) == 1);
        REQUIRE(pv(sim, io.fabric.rd_req_addr) == 0x1000u);
        REQUIRE(pv(sim, io.fabric.rd_req_opcode) == kOpGet);
        REQUIRE(pv(sim, io.fabric.rd_req_size) == 2u);
        REQUIRE(pv(sim, io.fabric.rd_req_len) == 0u);
        REQUIRE(pv(sim, io.fabric.rd_req_burst) == kBurstIncr);
        REQUIRE(pv(sim, io.fabric.rd_req_id) == 5u);
        // 读事务不得发写通道
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);
        REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 0);
        sim.tick(); // rd_req_ready ⇒ 进入等待响应

        // ── fabric 回读响应 ───────────────────────────────────────
        sim.set_input_value(io.fabric.rd_beat_data, 0xdeadbeef);
        sim.set_input_value(io.fabric.rd_beat_resp, kRespOkayV);
        sim.set_input_value(io.fabric.rd_beat_last, 1);
        sim.set_input_value(io.fabric.rd_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.rd_beat_ready) == 1);
        sim.tick();
        sim.set_input_value(io.fabric.rd_beat_valid, 0);

        // ── R：映射真值表 ─────────────────────────────────────────
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 1);
        REQUIRE(pv(sim, io.r_data) == 0xdeadbeefu);
        REQUIRE(pv(sim, io.r_mask) == 0xFu);
        REQUIRE(pv(sim, io.r_status) == kRespOkayV);
        REQUIRE(pv(sim, io.r_bad) == 0);
        REQUIRE(pv(sim, io.r_tag) == 5u);
        REQUIRE(pv(sim, io.opcode_err) == 0);
    });

DUAL_BACKEND_TEST_PAIR(
    DutRw,
    "ch-cpu mem bridge: write path PutFull -> wr_addr -> wr_beat -> wr_resp -> R",
    "[ch-cpu][bridge][dual]", [&]() {
        auto &io = dev.instance().io();
        bridge_idle(sim, io);
        bridge_reset(sim, io);

        // ── A + DW 同拍（PutFull · tag=7 · data=0x12345678）────────
        sim.set_input_value(io.a_addr, 0x2000);
        sim.set_input_value(io.a_size, 2);
        sim.set_input_value(io.a_mask, 0xF);
        sim.set_input_value(io.a_tag, 7);
        sim.set_input_value(io.a_opcode, kCpuOpPutFull);
        sim.set_input_value(io.a_valid, 1);
        sim.set_input_value(io.dw_data, 0x12345678);
        sim.set_input_value(io.dw_mask, 0xF);
        sim.set_input_value(io.dw_tag, 7);
        sim.set_input_value(io.dw_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.a_ready) == 1);
        REQUIRE(pv(sim, io.dw_ready) == 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.set_input_value(io.dw_valid, 0);

        // ── fabric 侧：先地址后数据（canonical 硬约束）────────────
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 1);
        REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 0);
        REQUIRE(pv(sim, io.fabric.wr_addr_addr) == 0x2000u);
        REQUIRE(pv(sim, io.fabric.wr_addr_opcode) == kOpPutFull);
        REQUIRE(pv(sim, io.fabric.wr_addr_size) == 2u);
        REQUIRE(pv(sim, io.fabric.wr_addr_len) == 0u);
        REQUIRE(pv(sim, io.fabric.wr_addr_burst) == kBurstIncr);
        REQUIRE(pv(sim, io.fabric.wr_addr_id) == 7u);
        sim.tick(); // wr_addr_ready ⇒ 进入发数据

        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);
        REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 1);
        REQUIRE(pv(sim, io.fabric.wr_beat_data) == 0x12345678u);
        REQUIRE(pv(sim, io.fabric.wr_beat_wstrb) == 0xFu);
        REQUIRE(pv(sim, io.fabric.wr_beat_last) == 1);
        sim.tick(); // wr_beat_ready ⇒ 进入等待响应

        // ── fabric 回写响应 ───────────────────────────────────────
        sim.set_input_value(io.fabric.wr_resp_resp, kRespOkayV);
        sim.set_input_value(io.fabric.wr_resp_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_resp_ready) == 1);
        sim.tick();
        sim.set_input_value(io.fabric.wr_resp_valid, 0);

        // ── R：写响应映射（data=0 · mask=0 · tag 回填）─────────────
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 1);
        REQUIRE(pv(sim, io.r_data) == 0u);
        REQUIRE(pv(sim, io.r_mask) == 0u);
        REQUIRE(pv(sim, io.r_status) == kRespOkayV);
        REQUIRE(pv(sim, io.r_bad) == 0);
        REQUIRE(pv(sim, io.r_tag) == 7u);
    });

DUAL_BACKEND_TEST_PAIR(
    DutRw,
    "ch-cpu mem bridge: norm/bad identity + tag backfill with id=0 downstream",
    "[ch-cpu][bridge][dual]", [&]() {
        auto &io = dev.instance().io();
        bridge_idle(sim, io);
        bridge_reset(sim, io);

        // ── resp=Okay & corrupt=1 ⇒ SlaveErr · bad=1 ──────────────
        sim.set_input_value(io.a_addr, 0x3000);
        sim.set_input_value(io.a_tag, 3);
        sim.set_input_value(io.a_opcode, kCpuOpGet);
        sim.set_input_value(io.a_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.tick(); // rd_req_ready

        sim.set_input_value(io.fabric.rd_beat_resp, kRespOkayV);
        sim.set_input_value(io.fabric.rd_beat_corrupt, 1);
        sim.set_input_value(io.fabric.rd_beat_id, 0); // 无 ID 协议路径
        sim.set_input_value(io.fabric.rd_beat_last, 1);
        sim.set_input_value(io.fabric.rd_beat_valid, 1);
        sim.tick();
        sim.set_input_value(io.fabric.rd_beat_valid, 0);
        sim.set_input_value(io.fabric.rd_beat_corrupt, 0);

        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 1);
        REQUIRE(pv(sim, io.r_status) == kRespSlaveErrV);
        REQUIRE(pv(sim, io.r_bad) == 1);
        // tag 由桥锁存回填（**不取**下游 id=0）
        REQUIRE(pv(sim, io.r_tag) == 3u);
    });

DUAL_BACKEND_TEST_PAIR(
    DutRw,
    "ch-cpu mem bridge: response merge rd_beat priority + wr_resp 1-deep hold",
    "[ch-cpu][bridge][dual]", [&]() {
        auto &io = dev.instance().io();
        bridge_idle(sim, io);
        bridge_reset(sim, io);

        // 读在途 ⇒ 等响应
        sim.set_input_value(io.a_addr, 0x4000);
        sim.set_input_value(io.a_tag, 4);
        sim.set_input_value(io.a_opcode, kCpuOpGet);
        sim.set_input_value(io.a_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.tick(); // rd_req_ready

        // 同拍 rd_beat + wr_resp ⇒ 两者都捕获 ⇒ 读优先 + 写延后一拍
        sim.set_input_value(io.fabric.rd_beat_data, 0xaaaa0000);
        sim.set_input_value(io.fabric.rd_beat_resp, kRespOkayV);
        sim.set_input_value(io.fabric.rd_beat_last, 1);
        sim.set_input_value(io.fabric.rd_beat_valid, 1);
        sim.set_input_value(io.fabric.wr_resp_resp, kRespOkayV);
        sim.set_input_value(io.fabric.wr_resp_valid, 1);
        sim.tick();
        sim.set_input_value(io.fabric.rd_beat_valid, 0);
        sim.set_input_value(io.fabric.wr_resp_valid, 0);

        // 读响应先交付
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 1);
        REQUIRE(pv(sim, io.r_data) == 0xaaaa0000u);
        REQUIRE(pv(sim, io.r_tag) == 4u);
        sim.tick(); // 读响应被 CPU 接收

        // 写响应在读交付后的下一拍交付（data=0 · mask=0）
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 1);
        REQUIRE(pv(sim, io.r_data) == 0u);
        REQUIRE(pv(sim, io.r_mask) == 0u);
        REQUIRE(pv(sim, io.r_status) == kRespOkayV);
        REQUIRE(pv(sim, io.r_bad) == 0);
    });

DUAL_BACKEND_TEST_PAIR(
    BridgePairDut,
    "ch-cpu mem bridge: two-leg assembly (I-leg read-only + D-leg) one instance each",
    "[ch-cpu][bridge][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.rst_n, 0);
        sim.set_input_value(io.i_a_addr, 0);
        sim.set_input_value(io.i_a_tag, 0);
        sim.set_input_value(io.i_a_valid, 0);
        sim.set_input_value(io.d_a_addr, 0);
        sim.set_input_value(io.d_a_tag, 0);
        sim.set_input_value(io.d_a_valid, 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.tick();

        // ── I 腿：1 个只读桥实例 ⇒ 读请求落在 I 腿自己的 fabric 面 ──
        sim.set_input_value(io.i_a_addr, 0x1000);
        sim.set_input_value(io.i_a_tag, 1);
        sim.set_input_value(io.i_a_valid, 1);
        sim.tick();
        sim.set_input_value(io.i_a_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.i_rd_req_valid) == 1);
        REQUIRE(pv(sim, io.i_rd_req_addr) == 0x1000u);
        REQUIRE(pv(sim, io.d_rd_req_valid) == 0); // 两腿互不串扰

        // ── D 腿：1 个读写桥实例 ⇒ 读请求落在 D 腿自己的 fabric 面 ──
        sim.set_input_value(io.d_a_addr, 0x2000);
        sim.set_input_value(io.d_a_tag, 2);
        sim.set_input_value(io.d_a_valid, 1);
        sim.tick();
        sim.set_input_value(io.d_a_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.d_rd_req_valid) == 1);
        REQUIRE(pv(sim, io.d_rd_req_addr) == 0x2000u);
        REQUIRE(pv(sim, io.i_opcode_err) == 0);
        REQUIRE(pv(sim, io.d_opcode_err) == 0);
    });

DUAL_BACKEND_TEST_PAIR(
    DutRw,
    "ch-cpu mem bridge: response backpressure holds r_valid and payload",
    "[ch-cpu][bridge][dual]", [&]() {
        auto &io = dev.instance().io();
        bridge_idle(sim, io);
        bridge_reset(sim, io);

        // ── 读响应反压：r_ready=0 ⇒ r_valid/payload 跨拍保持；a_ready=0 ──
        sim.set_input_value(io.r_ready, 0);
        sim.set_input_value(io.a_addr, 0x1000);
        sim.set_input_value(io.a_tag, 5);
        sim.set_input_value(io.a_opcode, kCpuOpGet);
        sim.set_input_value(io.a_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.rd_req_valid) == 1);
        sim.tick(); // rd_req_ready=1 ⇒ 等待响应

        sim.set_input_value(io.fabric.rd_beat_data, 0x11223344);
        sim.set_input_value(io.fabric.rd_beat_resp, kRespOkayV);
        sim.set_input_value(io.fabric.rd_beat_last, 1);
        sim.set_input_value(io.fabric.rd_beat_valid, 1);
        sim.tick();
        sim.set_input_value(io.fabric.rd_beat_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 1);
        REQUIRE(pv(sim, io.r_data) == 0x11223344u);
        REQUIRE(pv(sim, io.r_mask) == 0xFu);
        REQUIRE(pv(sim, io.r_status) == kRespOkayV);
        REQUIRE(pv(sim, io.r_tag) == 5u);
        REQUIRE(pv(sim, io.r_bad) == 0);
        REQUIRE(pv(sim, io.a_ready) == 0); // 单 outstanding：响应待交付不接新 A
        for (int i = 0; i < 3; ++i) {
            sim.tick();
            sim.eval_combinational();
            REQUIRE(pv(sim, io.r_valid) == 1);
            REQUIRE(pv(sim, io.r_data) == 0x11223344u);
            REQUIRE(pv(sim, io.r_mask) == 0xFu);
            REQUIRE(pv(sim, io.r_status) == kRespOkayV);
            REQUIRE(pv(sim, io.r_tag) == 5u);
            REQUIRE(pv(sim, io.r_bad) == 0);
            REQUIRE(pv(sim, io.a_ready) == 0);
        }
        sim.set_input_value(io.r_ready, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 0);
        REQUIRE(pv(sim, io.a_ready) == 1);

        // ── 写响应反压：r_ready=0 ⇒ r_valid/payload 跨拍保持 ──
        sim.set_input_value(io.r_ready, 0);
        sim.set_input_value(io.a_addr, 0x2000);
        sim.set_input_value(io.a_opcode, kCpuOpPutFull);
        sim.set_input_value(io.a_mask, 0xF);
        sim.set_input_value(io.a_tag, 6);
        sim.set_input_value(io.a_valid, 1);
        sim.set_input_value(io.dw_data, 0xaabbccdd);
        sim.set_input_value(io.dw_mask, 0xF);
        sim.set_input_value(io.dw_tag, 6);
        sim.set_input_value(io.dw_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.set_input_value(io.dw_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 1);
        sim.tick(); // wr_addr_ready=1 ⇒ 发 wr_beat
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 1);
        sim.tick(); // wr_beat_ready=1 ⇒ waitR
        sim.set_input_value(io.fabric.wr_resp_resp, kRespOkayV);
        sim.set_input_value(io.fabric.wr_resp_valid, 1);
        sim.tick();
        sim.set_input_value(io.fabric.wr_resp_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 1);
        REQUIRE(pv(sim, io.r_data) == 0u);
        REQUIRE(pv(sim, io.r_mask) == 0u);
        REQUIRE(pv(sim, io.r_status) == kRespOkayV);
        REQUIRE(pv(sim, io.r_tag) == 6u);
        REQUIRE(pv(sim, io.r_bad) == 0);
        REQUIRE(pv(sim, io.a_ready) == 0);
        for (int i = 0; i < 3; ++i) {
            sim.tick();
            sim.eval_combinational();
            REQUIRE(pv(sim, io.r_valid) == 1);
            REQUIRE(pv(sim, io.r_data) == 0u);
            REQUIRE(pv(sim, io.r_mask) == 0u);
            REQUIRE(pv(sim, io.r_status) == kRespOkayV);
            REQUIRE(pv(sim, io.r_tag) == 6u);
            REQUIRE(pv(sim, io.r_bad) == 0);
            REQUIRE(pv(sim, io.a_ready) == 0);
        }
        sim.set_input_value(io.r_ready, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 0);
        REQUIRE(pv(sim, io.a_ready) == 1);
    });

DUAL_BACKEND_TEST_PAIR(
    DutRw,
    "ch-cpu mem bridge: fabric request backpressure holds valid and payload",
    "[ch-cpu][bridge][dual]", [&]() {
        auto &io = dev.instance().io();
        bridge_idle(sim, io);
        bridge_reset(sim, io);

        // ── 读请求：rd_req_ready=0 保持 valid + 全字段稳定 ──
        sim.set_input_value(io.fabric.rd_req_ready, 0);
        sim.set_input_value(io.a_addr, 0x3000);
        sim.set_input_value(io.a_tag, 7);
        sim.set_input_value(io.a_opcode, kCpuOpGet);
        sim.set_input_value(io.a_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.rd_req_valid) == 1);
        REQUIRE(pv(sim, io.fabric.rd_req_addr) == 0x3000u);
        REQUIRE(pv(sim, io.fabric.rd_req_opcode) == kOpGet);
        REQUIRE(pv(sim, io.fabric.rd_req_size) == 2u);
        REQUIRE(pv(sim, io.fabric.rd_req_len) == 0u);
        REQUIRE(pv(sim, io.fabric.rd_req_burst) == kBurstIncr);
        REQUIRE(pv(sim, io.fabric.rd_req_id) == 7u);
        REQUIRE(pv(sim, io.a_ready) == 0); // 请求在途 ⇒ 不接新 A
        for (int i = 0; i < 3; ++i) {
            sim.tick();
            sim.eval_combinational();
            REQUIRE(pv(sim, io.fabric.rd_req_valid) == 1);
            REQUIRE(pv(sim, io.fabric.rd_req_addr) == 0x3000u);
            REQUIRE(pv(sim, io.fabric.rd_req_opcode) == kOpGet);
            REQUIRE(pv(sim, io.fabric.rd_req_size) == 2u);
            REQUIRE(pv(sim, io.fabric.rd_req_len) == 0u);
            REQUIRE(pv(sim, io.fabric.rd_req_burst) == kBurstIncr);
            REQUIRE(pv(sim, io.fabric.rd_req_id) == 7u);
            REQUIRE(pv(sim, io.a_ready) == 0);
        }
        sim.set_input_value(io.fabric.rd_req_ready, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.rd_req_valid) == 0);
        // 完成读响应（释放单 outstanding）
        sim.set_input_value(io.fabric.rd_beat_data, 0x0);
        sim.set_input_value(io.fabric.rd_beat_resp, kRespOkayV);
        sim.set_input_value(io.fabric.rd_beat_last, 1);
        sim.set_input_value(io.fabric.rd_beat_valid, 1);
        sim.tick();
        sim.set_input_value(io.fabric.rd_beat_valid, 0);
        sim.tick(); // r_ready=1 ⇒ 交付

        // ── 写地址：wr_addr_ready=0 保持 valid + 全字段稳定 ──
        sim.set_input_value(io.fabric.wr_addr_ready, 0);
        sim.set_input_value(io.a_addr, 0x4000);
        sim.set_input_value(io.a_opcode, kCpuOpPutFull);
        sim.set_input_value(io.a_mask, 0xF);
        sim.set_input_value(io.a_tag, 8);
        sim.set_input_value(io.a_valid, 1);
        sim.set_input_value(io.dw_data, 0x12345678);
        sim.set_input_value(io.dw_mask, 0xF);
        sim.set_input_value(io.dw_tag, 8);
        sim.set_input_value(io.dw_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.set_input_value(io.dw_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 1);
        REQUIRE(pv(sim, io.fabric.wr_addr_addr) == 0x4000u);
        REQUIRE(pv(sim, io.fabric.wr_addr_opcode) == kOpPutFull);
        REQUIRE(pv(sim, io.fabric.wr_addr_size) == 2u);
        REQUIRE(pv(sim, io.fabric.wr_addr_len) == 0u);
        REQUIRE(pv(sim, io.fabric.wr_addr_burst) == kBurstIncr);
        REQUIRE(pv(sim, io.fabric.wr_addr_id) == 8u);
        REQUIRE(pv(sim, io.a_ready) == 0);
        for (int i = 0; i < 3; ++i) {
            sim.tick();
            sim.eval_combinational();
            REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 1);
            REQUIRE(pv(sim, io.fabric.wr_addr_addr) == 0x4000u);
            REQUIRE(pv(sim, io.fabric.wr_addr_opcode) == kOpPutFull);
            REQUIRE(pv(sim, io.fabric.wr_addr_size) == 2u);
            REQUIRE(pv(sim, io.fabric.wr_addr_len) == 0u);
            REQUIRE(pv(sim, io.fabric.wr_addr_burst) == kBurstIncr);
            REQUIRE(pv(sim, io.fabric.wr_addr_id) == 8u);
            REQUIRE(pv(sim, io.a_ready) == 0);
        }
        sim.set_input_value(io.fabric.wr_addr_ready, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);
        REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 1);

        // ── 写数据：wr_beat_ready=0 保持 valid + data/wstrb/last 稳定 ──
        sim.set_input_value(io.fabric.wr_beat_ready, 0);
        for (int i = 0; i < 3; ++i) {
            sim.tick();
            sim.eval_combinational();
            REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 1);
            REQUIRE(pv(sim, io.fabric.wr_beat_data) == 0x12345678u);
            REQUIRE(pv(sim, io.fabric.wr_beat_wstrb) == 0xFu);
            REQUIRE(pv(sim, io.fabric.wr_beat_last) == 1);
            REQUIRE(pv(sim, io.a_ready) == 0);
        }
        sim.set_input_value(io.fabric.wr_beat_ready, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 0);
        // 完成写响应
        sim.set_input_value(io.fabric.wr_resp_resp, kRespOkayV);
        sim.set_input_value(io.fabric.wr_resp_valid, 1);
        sim.tick();
        sim.set_input_value(io.fabric.wr_resp_valid, 0);
        sim.tick(); // r_ready=1 ⇒ 交付
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 0);
        REQUIRE(pv(sim, io.a_ready) == 1);
    });

DUAL_BACKEND_TEST_PAIR(
    DutRw,
    "ch-cpu mem bridge: reset across read/write phases clears state and drains stray",
    "[ch-cpu][bridge][dual]", [&]() {
        auto &io = dev.instance().io();
        bridge_idle(sim, io);
        bridge_reset(sim, io);

        // ── ① 读等待阶段复位 ⇒ R valid=0、无 fabric 事务泄漏 ──
        sim.set_input_value(io.a_addr, 0x5000);
        sim.set_input_value(io.a_tag, 1);
        sim.set_input_value(io.a_opcode, kCpuOpGet);
        sim.set_input_value(io.a_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.tick(); // rd_req accepted ⇒ waitR
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 0);
        REQUIRE(pv(sim, io.fabric.rd_req_valid) == 0);
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);
        REQUIRE(pv(sim, io.opcode_err) == 0);
        sim.set_input_value(io.rst_n, 1);
        sim.tick();
        // 空闲 stray 响应：ready 排空但不上送
        sim.set_input_value(io.fabric.rd_beat_data, 0xdead);
        sim.set_input_value(io.fabric.rd_beat_resp, kRespOkayV);
        sim.set_input_value(io.fabric.rd_beat_last, 1);
        sim.set_input_value(io.fabric.rd_beat_valid, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.rd_beat_ready) == 1);
        REQUIRE(pv(sim, io.r_valid) == 0);
        sim.tick();
        sim.set_input_value(io.fabric.rd_beat_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 0);
        REQUIRE(pv(sim, io.opcode_err) == 0);

        // ── ② early-DW 槽复位清空：复位后同 tag 写 A 不得复用旧槽 ──
        bridge_reset(sim, io);
        sim.set_input_value(io.dw_data, 0xfeed);
        sim.set_input_value(io.dw_mask, 0xF);
        sim.set_input_value(io.dw_tag, 9);
        sim.set_input_value(io.dw_valid, 1);
        sim.tick();
        sim.set_input_value(io.dw_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);
        REQUIRE(pv(sim, io.opcode_err) == 0);
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.tick();
        sim.set_input_value(io.a_addr, 0x6000);
        sim.set_input_value(io.a_opcode, kCpuOpPutFull);
        sim.set_input_value(io.a_mask, 0xF);
        sim.set_input_value(io.a_tag, 9);
        sim.set_input_value(io.a_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0); // 旧槽已被复位清掉 ⇒ 等新 DW
        REQUIRE(pv(sim, io.opcode_err) == 0);

        // ── ③ 写地址等待阶段复位 ⇒ fabric valid 清零 ──
        bridge_reset(sim, io);
        sim.set_input_value(io.fabric.wr_addr_ready, 0);
        sim.set_input_value(io.a_addr, 0x7000);
        sim.set_input_value(io.a_opcode, kCpuOpPutFull);
        sim.set_input_value(io.a_mask, 0xF);
        sim.set_input_value(io.a_tag, 10);
        sim.set_input_value(io.a_valid, 1);
        sim.set_input_value(io.dw_data, 0x11112222);
        sim.set_input_value(io.dw_mask, 0xF);
        sim.set_input_value(io.dw_tag, 10);
        sim.set_input_value(io.dw_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.set_input_value(io.dw_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 1);
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);
        REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 0);
        REQUIRE(pv(sim, io.r_valid) == 0);
        sim.set_input_value(io.rst_n, 1);
        sim.tick();
        sim.set_input_value(io.fabric.wr_addr_ready, 1);

        // ── ④ 响应待交付复位 ⇒ R valid=0 且释放后不复活 ──
        bridge_reset(sim, io);
        sim.set_input_value(io.r_ready, 0);
        sim.set_input_value(io.a_addr, 0x8000);
        sim.set_input_value(io.a_tag, 11);
        sim.set_input_value(io.a_opcode, kCpuOpGet);
        sim.set_input_value(io.a_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.tick(); // rd_req accepted
        sim.set_input_value(io.fabric.rd_beat_data, 0x1234);
        sim.set_input_value(io.fabric.rd_beat_resp, kRespOkayV);
        sim.set_input_value(io.fabric.rd_beat_last, 1);
        sim.set_input_value(io.fabric.rd_beat_valid, 1);
        sim.tick();
        sim.set_input_value(io.fabric.rd_beat_valid, 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 1);
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 0);
        REQUIRE(pv(sim, io.opcode_err) == 0);
        sim.set_input_value(io.rst_n, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 0);
        sim.set_input_value(io.r_ready, 1);
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 0);
        REQUIRE(pv(sim, io.a_ready) == 1);
    });

// ════════════════════════════════════════════════════════════════════════
// 单后端判据（interpreter · 违例 / 边界 / 契约）
// ════════════════════════════════════════════════════════════════════════

TEST_CASE("ch-cpu mem bridge: mapping table field-wise (request fields + R constants)",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // ── 读：请求侧逐字段 ─────────────────────────────────────────
    sim.set_input_value(io.a_addr, 0x1000);
    sim.set_input_value(io.a_size, 2);
    sim.set_input_value(io.a_mask, 0xF);
    sim.set_input_value(io.a_tag, 5);
    sim.set_input_value(io.a_opcode, kCpuOpGet);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.rd_req_addr) == 0x1000u);
    REQUIRE(pv(sim, io.fabric.rd_req_opcode) == kOpGet);
    REQUIRE(pv(sim, io.fabric.rd_req_size) == 2u);
    REQUIRE(pv(sim, io.fabric.rd_req_len) == 0u);
    REQUIRE(pv(sim, io.fabric.rd_req_burst) == kBurstIncr);
    REQUIRE(pv(sim, io.fabric.rd_req_id) == 5u);
    sim.tick(); // rd_req_ready

    // ── 读：响应侧逐字段（R.dst=0 · opcode=0 · last=1 · mask=全 1）──
    sim.set_input_value(io.fabric.rd_beat_data, 0x12345678);
    sim.set_input_value(io.fabric.rd_beat_resp, kRespOkayV);
    sim.set_input_value(io.fabric.rd_beat_last, 1);
    sim.set_input_value(io.fabric.rd_beat_valid, 1);
    sim.tick();
    sim.set_input_value(io.fabric.rd_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.r_data) == 0x12345678u);
    REQUIRE(pv(sim, io.r_mask) == 0xFu);
    REQUIRE(pv(sim, io.r_status) == kRespOkayV);
    REQUIRE(pv(sim, io.r_bad) == 0);
    REQUIRE(pv(sim, io.r_tag) == 5u);
    REQUIRE(pv(sim, io.r_dst) == 0u);
    REQUIRE(pv(sim, io.r_opcode) == 0u);
    REQUIRE(pv(sim, io.r_last) == 1);
    sim.tick(); // 交付

    // ── 写：请求侧逐字段 ─────────────────────────────────────────
    sim.set_input_value(io.a_addr, 0x2000);
    sim.set_input_value(io.a_opcode, kCpuOpPutFull);
    sim.set_input_value(io.a_mask, 0xF);
    sim.set_input_value(io.a_tag, 6);
    sim.set_input_value(io.a_valid, 1);
    sim.set_input_value(io.dw_data, 0xaabbccdd);
    sim.set_input_value(io.dw_mask, 0xF);
    sim.set_input_value(io.dw_tag, 6);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.set_input_value(io.dw_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_addr_addr) == 0x2000u);
    REQUIRE(pv(sim, io.fabric.wr_addr_opcode) == kOpPutFull);
    REQUIRE(pv(sim, io.fabric.wr_addr_size) == 2u);
    REQUIRE(pv(sim, io.fabric.wr_addr_len) == 0u);
    REQUIRE(pv(sim, io.fabric.wr_addr_burst) == kBurstIncr);
    REQUIRE(pv(sim, io.fabric.wr_addr_id) == 6u);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_beat_data) == 0xaabbccddu);
    REQUIRE(pv(sim, io.fabric.wr_beat_wstrb) == 0xFu);
    REQUIRE(pv(sim, io.fabric.wr_beat_last) == 1);
    sim.tick(); // wr_beat_ready

    // ── 写：响应侧逐字段（data=0 · mask=0 · dst/opcode/last 常量）──
    sim.set_input_value(io.fabric.wr_resp_resp, kRespOkayV);
    sim.set_input_value(io.fabric.wr_resp_valid, 1);
    sim.tick();
    sim.set_input_value(io.fabric.wr_resp_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.r_data) == 0u);
    REQUIRE(pv(sim, io.r_mask) == 0u);
    REQUIRE(pv(sim, io.r_status) == kRespOkayV);
    REQUIRE(pv(sim, io.r_bad) == 0);
    REQUIRE(pv(sim, io.r_tag) == 6u);
    REQUIRE(pv(sim, io.r_dst) == 0u);
    REQUIRE(pv(sim, io.r_opcode) == 0u);
    REQUIRE(pv(sim, io.r_last) == 1);
}

TEST_CASE("ch-cpu mem bridge: norm() truth table (ExOkay / Retry / Denied stay non-Okay)",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    const uint64_t cases[] = {kRespExOkayV, kRespRetryV, kRespDeniedV, kRespSlaveErrV};
    for (uint64_t resp : cases) {
        sim.set_input_value(io.a_addr, 0x5000);
        sim.set_input_value(io.a_tag, 2);
        sim.set_input_value(io.a_opcode, kCpuOpGet);
        sim.set_input_value(io.a_valid, 1);
        sim.tick();
        sim.set_input_value(io.a_valid, 0);
        sim.tick(); // rd_req_ready

        sim.set_input_value(io.fabric.rd_beat_resp, resp);
        sim.set_input_value(io.fabric.rd_beat_last, 1);
        sim.set_input_value(io.fabric.rd_beat_valid, 1);
        sim.tick();
        sim.set_input_value(io.fabric.rd_beat_valid, 0);

        sim.eval_combinational();
        REQUIRE(pv(sim, io.r_valid) == 1);
        REQUIRE(pv(sim, io.r_status) == resp); // 原样
        REQUIRE(pv(sim, io.r_bad) == 1);        // bad == (status != Okay)
        sim.tick();                            // 交付
    }
}

TEST_CASE("ch-cpu mem bridge: rd_beat.last!=1 ⇒ explicit SlaveErr + opcode_err pulse",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    sim.set_input_value(io.a_addr, 0x6000);
    sim.set_input_value(io.a_tag, 6);
    sim.set_input_value(io.a_opcode, kCpuOpGet);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.tick();

    sim.set_input_value(io.fabric.rd_beat_data, 0x5555aaaa);
    sim.set_input_value(io.fabric.rd_beat_resp, kRespOkayV);
    sim.set_input_value(io.fabric.rd_beat_last, 0); // 违例：last != 1
    sim.set_input_value(io.fabric.rd_beat_valid, 1);
    sim.tick();
    sim.set_input_value(io.fabric.rd_beat_valid, 0);

    // 显式失败应答：SlaveErr · data=0 · bad=1 · tag=锁存 tag
    sim.eval_combinational();
    REQUIRE(pv(sim, io.r_valid) == 1);
    REQUIRE(pv(sim, io.r_status) == kRespSlaveErrV);
    REQUIRE(pv(sim, io.r_data) == 0u);
    REQUIRE(pv(sim, io.r_bad) == 1);
    REQUIRE(pv(sim, io.r_tag) == 6u);
    // opcode_err：寄存单拍脉冲
    REQUIRE(pv(sim, io.opcode_err) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0); // 单拍 ⇒ 下一拍归零
}

TEST_CASE("ch-cpu mem bridge: illegal opcode / len!=0 / last!=1 ⇒ local consumption",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // ① 表外 opcode（3）
    sim.set_input_value(io.a_addr, 0x7000);
    sim.set_input_value(io.a_opcode, 3);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.rd_req_valid) == 0); // 不发起事务
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.r_valid) == 0);             // 不等 R
    REQUIRE(pv(sim, io.opcode_err) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // ② len != 0
    sim.set_input_value(io.a_len, 1);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.set_input_value(io.a_len, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.opcode_err) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // ③ last != 1
    sim.set_input_value(io.a_last, 0);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.set_input_value(io.a_last, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.opcode_err) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);
}

TEST_CASE("ch-cpu mem bridge: mask consistency (read mask / A.mask vs DW.mask / PutFull)",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // ① 读事务 A.mask != 全 1 ⇒ 本地消费
    sim.set_input_value(io.a_addr, 0x8000);
    sim.set_input_value(io.a_mask, 0x3);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.set_input_value(io.a_mask, 0xF);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.opcode_err) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // ② 写事务 A.mask != DW.mask ⇒ 本地消费（丢弃配对 DW · 不等 R）
    sim.set_input_value(io.a_addr, 0x9000);
    sim.set_input_value(io.a_opcode, kCpuOpPutFull);
    sim.set_input_value(io.a_mask, 0xF);
    sim.set_input_value(io.a_tag, 9);
    sim.set_input_value(io.a_valid, 1);
    sim.set_input_value(io.dw_data, 0x1);
    sim.set_input_value(io.dw_mask, 0x3); // 与 A.mask 不一致
    sim.set_input_value(io.dw_tag, 9);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.set_input_value(io.dw_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0); // 不发起写事务
    REQUIRE(pv(sim, io.r_valid) == 0);             // 不等 R
    REQUIRE(pv(sim, io.opcode_err) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // ③ PutFull 且 DW.mask != 全 1 ⇒ 本地消费
    sim.set_input_value(io.a_mask, 0x3);
    sim.set_input_value(io.a_valid, 1);
    sim.set_input_value(io.dw_mask, 0x3);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.set_input_value(io.dw_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.opcode_err) == 1);
}

TEST_CASE("ch-cpu mem bridge: DW last!=1 is rejected (no silent truncation)",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // A（写 · tag=14）+ DW（last=0 ⇒ 非法帧）⇒ 本地消费 + 脉冲，不发写事务
    sim.set_input_value(io.a_addr, 0x14000);
    sim.set_input_value(io.a_opcode, kCpuOpPutFull);
    sim.set_input_value(io.a_mask, 0xF);
    sim.set_input_value(io.a_tag, 14);
    sim.set_input_value(io.a_valid, 1);
    sim.set_input_value(io.dw_data, 0x1);
    sim.set_input_value(io.dw_mask, 0xF);
    sim.set_input_value(io.dw_tag, 14);
    sim.set_input_value(io.dw_last, 0); // 违例：DW last != 1
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.set_input_value(io.dw_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 0);
    REQUIRE(pv(sim, io.r_valid) == 0);
    REQUIRE(pv(sim, io.opcode_err) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);
}

TEST_CASE("ch-cpu mem bridge: write response in the last wr_beat handshake cycle is not lost",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // A + DW 同拍 ⇒ 写地址 ⇒ 写数据
    sim.set_input_value(io.a_addr, 0x18000);
    sim.set_input_value(io.a_opcode, kCpuOpPutFull);
    sim.set_input_value(io.a_mask, 0xF);
    sim.set_input_value(io.a_tag, 13); // IDW=4 ⇒ tag 必须落在 4 bit 内
    sim.set_input_value(io.a_valid, 1);
    sim.set_input_value(io.dw_data, 0x5a5a5a5a);
    sim.set_input_value(io.dw_mask, 0xF);
    sim.set_input_value(io.dw_tag, 13);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.set_input_value(io.dw_valid, 0);
    sim.tick(); // wr_addr_ready ⇒ 进入发写数据

    // 组合应答：写响应与**末拍 wr_beat 握手同拍**到达（canonical 模型允许）
    sim.set_input_value(io.fabric.wr_resp_resp, kRespOkayV);
    sim.set_input_value(io.fabric.wr_resp_valid, 1);
    sim.eval_combinational();
    // 此刻桥仍在 kSendWrBeat ⇒ **不得**拉高 ready（否则响应被销毁）
    REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 1);
    REQUIRE(pv(sim, io.fabric.wr_resp_ready) == 0);
    sim.tick(); // wr_beat_ready ⇒ 进入 kWaitR（响应仍被 fabric 保持）

    // 进入 kWaitR ⇒ ready 拉高 ⇒ 响应被接收 ⇒ 不丢
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_resp_ready) == 1);
    sim.tick();
    sim.set_input_value(io.fabric.wr_resp_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.r_valid) == 1);
    REQUIRE(pv(sim, io.r_status) == kRespOkayV);
    REQUIRE(pv(sim, io.r_bad) == 0);
    REQUIRE(pv(sim, io.r_tag) == 13u);
    REQUIRE(pv(sim, io.r_data) == 0u);
}

TEST_CASE("ch-cpu mem bridge: PutPartial keeps partial wstrb", "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // PutPartial · mask=0b0011（A.mask == DW.mask ⇒ 合法）
    sim.set_input_value(io.a_addr, 0xA000);
    sim.set_input_value(io.a_opcode, kCpuOpPutPartial);
    sim.set_input_value(io.a_mask, 0x3);
    sim.set_input_value(io.a_tag, 10);
    sim.set_input_value(io.a_valid, 1);
    sim.set_input_value(io.dw_data, 0xdeadbeef);
    sim.set_input_value(io.dw_mask, 0x3);
    sim.set_input_value(io.dw_tag, 10);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.set_input_value(io.dw_valid, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.fabric.wr_addr_opcode) == kOpPutPartial);
    REQUIRE(pv(sim, io.opcode_err) == 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 1);
    REQUIRE(pv(sim, io.fabric.wr_beat_wstrb) == 0x3u);
    REQUIRE(pv(sim, io.fabric.wr_beat_data) == 0xdeadbeefu);
}

TEST_CASE("ch-cpu mem bridge: DW after A ⇒ write waits for DW", "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // A 先到（写）⇒ 等 DW（此时不得发写事务）
    sim.set_input_value(io.a_addr, 0xB000);
    sim.set_input_value(io.a_opcode, kCpuOpPutFull);
    sim.set_input_value(io.a_tag, 11);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);

    // DW 后到（tag 匹配）⇒ 发起写事务
    sim.set_input_value(io.dw_data, 0x0f0f0f0f);
    sim.set_input_value(io.dw_mask, 0xF);
    sim.set_input_value(io.dw_tag, 11);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.dw_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.fabric.wr_addr_addr) == 0xB000u);
    REQUIRE(pv(sim, io.fabric.wr_addr_id) == 11u);
}

TEST_CASE("ch-cpu mem bridge: early-DW slot (DW before A) ⇒ same-cycle write issue",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // DW 先到 ⇒ 入 1 深槽（无脉冲）
    sim.set_input_value(io.dw_data, 0x0badf00d);
    sim.set_input_value(io.dw_mask, 0xF);
    sim.set_input_value(io.dw_tag, 12);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.dw_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // A 后到（写 · tag 匹配）⇒ 用槽内 DW 同拍发起写事务
    sim.set_input_value(io.a_addr, 0xC000);
    sim.set_input_value(io.a_opcode, kCpuOpPutFull);
    sim.set_input_value(io.a_tag, 12);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.fabric.wr_addr_addr) == 0xC000u);
    REQUIRE(pv(sim, io.opcode_err) == 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 1);
    REQUIRE(pv(sim, io.fabric.wr_beat_data) == 0x0badf00du);
}

TEST_CASE("ch-cpu mem bridge: orphan DW cases (mismatched tag / slot occupied / read in flight)",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // ① 槽已占 · 又来 DW ⇒ 丢新 + 单拍脉冲
    sim.set_input_value(io.dw_data, 0x1);
    sim.set_input_value(io.dw_mask, 0xF);
    sim.set_input_value(io.dw_tag, 20);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.dw_valid, 0);
    sim.set_input_value(io.dw_data, 0x2);
    sim.set_input_value(io.dw_tag, 21);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.dw_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // ② 读在途时来 DW ⇒ 孤儿（丢弃 + 脉冲）
    sim.set_input_value(io.a_addr, 0xD000);
    sim.set_input_value(io.a_tag, 22);
    sim.set_input_value(io.a_opcode, kCpuOpGet);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.tick(); // rd_req_ready ⇒ 在途
    sim.set_input_value(io.dw_data, 0x3);
    sim.set_input_value(io.dw_tag, 23);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.dw_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 1);
}

TEST_CASE("ch-cpu mem bridge: reset clears state and R valid", "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // 读在途（响应未回）
    sim.set_input_value(io.a_addr, 0xE000);
    sim.set_input_value(io.a_tag, 30);
    sim.set_input_value(io.a_opcode, kCpuOpGet);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.tick();

    // 复位 ⇒ R valid=0 + 内部暂存清除
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.r_valid) == 0);
    REQUIRE(pv(sim, io.opcode_err) == 0);
    sim.set_input_value(io.rst_n, 1);
    sim.tick();
    // 复位后无陈旧响应上送
    sim.eval_combinational();
    REQUIRE(pv(sim, io.r_valid) == 0);
}

TEST_CASE("ch-cpu mem bridge: idle cycles never false-alarm opcode_err", "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);
    for (int i = 0; i < 8; ++i) {
        sim.tick();
        sim.eval_combinational();
        REQUIRE(pv(sim, io.opcode_err) == 0);
        REQUIRE(pv(sim, io.r_valid) == 0);
    }

    // 空闲期 stray 响应：ready 排空（可观测）但**不上送**（不误上送）
    sim.set_input_value(io.fabric.rd_beat_data, 0xdead);
    sim.set_input_value(io.fabric.rd_beat_valid, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.rd_beat_ready) == 1); // 排空
    REQUIRE(pv(sim, io.r_valid) == 0);              // 不误上送
    sim.tick();
    sim.set_input_value(io.fabric.rd_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.r_valid) == 0);
    REQUIRE(pv(sim, io.opcode_err) == 0);
}

TEST_CASE("ch-cpu mem bridge: slot orphan (non-write A / mismatched-tag A discards the slot)",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRw> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // ① DW 先到（tag=50）⇒ 入 early-DW 槽
    sim.set_input_value(io.dw_data, 0xfeed);
    sim.set_input_value(io.dw_mask, 0xF);
    sim.set_input_value(io.dw_tag, 50);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.dw_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // ② 非写 A（读 · tag=51）到达 ⇒ 槽内 DW 成孤儿 ⇒ 丢弃 + 单拍脉冲
    sim.set_input_value(io.a_addr, 0x15000);
    sim.set_input_value(io.a_tag, 51);
    sim.set_input_value(io.a_opcode, kCpuOpGet);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 1);
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0); // 槽内 DW 不得与读 A 配对成写
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // ③ 复位（清状态与槽）⇒ 重新入槽
    bridge_reset(sim, io);
    sim.set_input_value(io.dw_data, 0xfeed);
    sim.set_input_value(io.dw_mask, 0xF);
    sim.set_input_value(io.dw_tag, 50);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.dw_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // ④ 异 tag 的写 A（tag=52）⇒ 槽内 DW（tag=50）成孤儿 ⇒ 丢弃 + 脉冲
    sim.set_input_value(io.a_addr, 0x16000);
    sim.set_input_value(io.a_tag, 52);
    sim.set_input_value(io.a_opcode, kCpuOpPutFull);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 1);
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0); // 不得用槽内 DW 发起写
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // ⑤ 复位（清状态与槽）⇒ 重新入槽 ⇒ 随后同 tag 的写 A 必须**等新的 DW**
    bridge_reset(sim, io);
    sim.set_input_value(io.dw_data, 0xfeed);
    sim.set_input_value(io.dw_mask, 0xF);
    sim.set_input_value(io.dw_tag, 50);
    sim.set_input_value(io.dw_valid, 1);
    sim.tick();
    sim.set_input_value(io.dw_valid, 0);

    sim.set_input_value(io.a_addr, 0x17000);
    sim.set_input_value(io.a_tag, 51); // 异 tag ⇒ 槽成孤儿 ⇒ 丢弃
    sim.set_input_value(io.a_opcode, kCpuOpPutFull);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 1);
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0); // 槽已弃 ⇒ 等新 DW
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // ⑥ 槽已被丢弃 ⇒ 后续同 tag=50 的写 A 必须**等新的 DW**（不得复用已弃槽）
    sim.set_input_value(io.a_addr, 0x18000);
    sim.set_input_value(io.a_tag, 50);
    sim.set_input_value(io.a_opcode, kCpuOpPutFull);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0); // 槽已弃 ⇒ 等 DW
    REQUIRE(pv(sim, io.opcode_err) == 0);
}

TEST_CASE("ch-cpu mem bridge: read-only leg (kWriteCapable=false) rejects writes",
          "[ch-cpu][bridge]") {
    ch::ch_device<DutRo> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    // 写 opcode ⇒ 表外（本地消费 + 脉冲）
    sim.set_input_value(io.a_addr, 0xF000);
    sim.set_input_value(io.a_opcode, kCpuOpPutFull);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.fabric.wr_beat_valid) == 0);
    REQUIRE(pv(sim, io.r_valid) == 0);
    REQUIRE(pv(sim, io.opcode_err) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.opcode_err) == 0);

    // 读 opcode ⇒ 正常（只读腿可发读请求）
    sim.set_input_value(io.a_addr, 0x11000);
    sim.set_input_value(io.a_tag, 40);
    sim.set_input_value(io.a_opcode, kCpuOpGet);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.fabric.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.fabric.rd_req_addr) == 0x11000u);
    REQUIRE(pv(sim, io.opcode_err) == 0);
}

TEST_CASE("ch-cpu mem bridge: IDW=1 tag wrap variant keeps tag backfill", "[ch-cpu][bridge]") {
    // IDW=1 ⇒ tag 只有 1 位（0/1 循环）⇒ 锁存回填仍须正确
    ch::ch_device<BridgeDutOne> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    bridge_idle(sim, io);
    bridge_reset(sim, io);

    sim.set_input_value(io.a_addr, 0x12000);
    sim.set_input_value(io.a_tag, 1);
    sim.set_input_value(io.a_opcode, kCpuOpGet);
    sim.set_input_value(io.a_valid, 1);
    sim.tick();
    sim.set_input_value(io.a_valid, 0);
    sim.tick();

    sim.set_input_value(io.fabric.rd_beat_data, 0x99);
    sim.set_input_value(io.fabric.rd_beat_last, 1);
    sim.set_input_value(io.fabric.rd_beat_valid, 1);
    sim.tick();
    sim.set_input_value(io.fabric.rd_beat_valid, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.r_valid) == 1);
    REQUIRE(pv(sim, io.r_tag) == 1u);
    REQUIRE(pv(sim, io.r_data) == 0x99u);
}
