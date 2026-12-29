// tests/test_interconnect_apb.cpp
//
// APB 新层适配器行为判据（ADR-094 D2 · §6.3/§6.4）。
// 期望值手推；APB 归 MemMapped 单拍（共享总线 · SETUP→ACCESS 两相 · 响应保持）。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/apb/apb_adapter.h"
#include "interconnect/proto/apb/apb_ports.h"
#include "interconnect/window_desc.h"
#include "simulator.h"

#include <array>
#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;

namespace {

struct MapOne {
    static constexpr RoutedWindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull, 0u}};
};

using AMP = ApbMasterPorts<32, 32, 4>;
using ASP = ApbSlavePorts<32, 32, 4>;
using AAdapter = ApbAdapter<32, 32, 4>;
using AMSig = MemMappedMasterSignals<32, 1, 32, 4>;
using ASSig = MemMappedSlaveSignals<32, 1, 32, 4>;
using CMasterPorts = MemMappedMasterPorts<32, 1, 32, 4>;

class ApbDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; AMP m0{"m0_"}; ASP s0{"s0_"};
         ch_out<ch_uint<3>> dbg_rd_size{"dbg_rd_size"};
         ch_out<ch_uint<8>> dbg_rd_len{"dbg_rd_len"};
         ch_out<ch_uint<2>> dbg_rd_burst{"dbg_rd_burst"};
         ch_out<ch_uint<1>> dbg_rd_id{"dbg_rd_id"};)
    ApbDut(ch::Component *parent = nullptr, const std::string &name = "apb_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        AMSig ms;
        typename AAdapter::MasterSide mside(rst);
        mside.drive_core_in(ms);
        io().dbg_rd_size <<= ch_uint<3>(ms.rd_req_size.impl());
        io().dbg_rd_len <<= ch_uint<8>(ms.rd_req_len.impl());
        io().dbg_rd_burst <<= ch_uint<2>(ms.rd_req_burst.impl());
        io().dbg_rd_id <<= ch_uint<1>(ms.rd_req_id.impl());

        ASSig sraw, score, sout;
        typename AAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);

        std::array<AMSig *, 1> ma = {&ms};
        std::array<ASSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);

        mside.drive_out(io().m0, ms);
        ch_bool sbad_rd = AAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = AAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().s0, sout);
    }
};

// canonical master 端口 + APB slave 侧（触发共享总线串行化 / len!=0 / 响应保持）
class ApbSlaveDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; CMasterPorts cm{"cm_"}; ASP s0{"s0_"};)
    ApbSlaveDut(ch::Component *parent = nullptr, const std::string &name = "apb_slave_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_bool rst = ch_bool(io().rst_n.impl());
        AMSig ms;
        mem_mapped_master_in(io().cm, ms);
        ASSig sraw, score, sout;
        typename AAdapter::SlaveSide sside(rst);
        sside.drive_core_in(sraw);
        MemMappedSlaveErrGate<32, 1, 32, 4> sgate(rst);
        sgate.prepare(score, sraw);
        std::array<AMSig *, 1> ma = {&ms};
        std::array<ASSig *, 1> sa = {&score};
        MemMappedCore<1, 1, 32, 1, 32, 4, MapOne>::build(ma, sa, MapOne{}, rst);
        mem_mapped_master_out(io().cm, ms);
        ch_bool sbad_rd = AAdapter::slave_bad_rd(score);
        ch_bool sbad_wr = AAdapter::slave_bad_wr(score);
        sgate.wire(score, sbad_rd, sbad_wr);
        sgate.post(score, sout, sbad_rd, sbad_wr);
        sside.drive_out(io().s0, sout);
    }
};

template <typename SimT, typename P>
inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

template <typename SimT>
void clear_apb_master(SimT &sim, AMP &p) {
    sim.set_input_value(p.psel, 0);
    sim.set_input_value(p.penable, 0);
    sim.set_input_value(p.pwrite, 0);
    sim.set_input_value(p.paddr, 0);
    sim.set_input_value(p.pwdata, 0);
    sim.set_input_value(p.pstrb, 0);
}

template <typename SimT>
void clear_apb_slave(SimT &sim, ASP &p) {
    sim.set_input_value(p.prdata, 0);
    sim.set_input_value(p.pready, 0);
    sim.set_input_value(p.pslverr, 0);
}

template <typename SimT>
void clear_master_ports(SimT &sim, CMasterPorts &p) {
    sim.set_input_value(p.rd_req_addr, 0);
    sim.set_input_value(p.rd_req_opcode, 0);
    sim.set_input_value(p.rd_req_size, 2);
    sim.set_input_value(p.rd_req_len, 0);
    sim.set_input_value(p.rd_req_burst, 0);
    sim.set_input_value(p.rd_req_id, 0);
    sim.set_input_value(p.rd_req_valid, 0);
    sim.set_input_value(p.rd_beat_ready, 0);
    sim.set_input_value(p.wr_addr_addr, 0);
    sim.set_input_value(p.wr_addr_opcode, 1);
    sim.set_input_value(p.wr_addr_size, 2);
    sim.set_input_value(p.wr_addr_len, 0);
    sim.set_input_value(p.wr_addr_burst, 0);
    sim.set_input_value(p.wr_addr_id, 0);
    sim.set_input_value(p.wr_addr_valid, 0);
    sim.set_input_value(p.wr_beat_data, 0);
    sim.set_input_value(p.wr_beat_wstrb, 0);
    sim.set_input_value(p.wr_beat_last, 1);
    sim.set_input_value(p.wr_beat_valid, 0);
    sim.set_input_value(p.wr_resp_ready, 0);
}

template <typename SimT, typename DutT>
void init_apb_dut(SimT &sim, DutT &dev) {
    auto &io = dev.instance().io();
    clear_apb_master(sim, io.m0);
    clear_apb_slave(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();
}

} // namespace

TEST_CASE("apb - setup/access two-phase read/write + pstrb/wstrb",
          "[interconnect][apb]") {
    ch::ch_device<ApbDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_apb_dut(sim, dev);

    // master 侧 canonical 缺省 tie（APB 无 size/len/burst/ID 端口）
    REQUIRE(pv(sim, io.dbg_rd_size) == 2);   // log2(DW/8)
    REQUIRE(pv(sim, io.dbg_rd_len) == 0);
    REQUIRE(pv(sim, io.dbg_rd_burst) == 0);
    REQUIRE(pv(sim, io.dbg_rd_id) == 0);

    // 外接 APB slave 恒 ready（响应在该拍被捕获）
    sim.set_input_value(io.s0.pready, 1);
    sim.set_input_value(io.s0.pslverr, 0);
    sim.set_input_value(io.s0.prdata, 0xCAFE);

    // ── APB 读：SETUP 一拍 → ACCESS 等 PREADY ──
    bool setup_ok = false, access_ok = false;
    sim.set_input_value(io.m0.psel, 1);
    sim.set_input_value(io.m0.penable, 0);
    sim.set_input_value(io.m0.pwrite, 0);
    sim.set_input_value(io.m0.paddr, 0x1000);
    sim.tick();  // IDLE 采样 SETUP
    sim.set_input_value(io.m0.penable, 1);
    bool got = false;
    for (int i = 0; i < 40 && !got; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.psel) == 1 && pv(sim, io.s0.penable) == 0) {
            setup_ok = true;
        }
        if (pv(sim, io.s0.psel) == 1 && pv(sim, io.s0.penable) == 1) {
            access_ok = true;
        }
        if (pv(sim, io.m0.pready) == 1) {
            got = true;
            REQUIRE(pv(sim, io.m0.prdata) == 0xCAFE);
            REQUIRE(pv(sim, io.m0.pslverr) == 0);
        } else {
            sim.tick();
        }
    }
    REQUIRE(got);
    REQUIRE(setup_ok);
    REQUIRE(access_ok);
    sim.tick();  // 完成（psel & penable）
    sim.set_input_value(io.m0.psel, 0);
    sim.set_input_value(io.m0.penable, 0);
    sim.tick();

    // ── APB 写：pstrb → wstrb 转接 ──
    bool wr_observed = false;
    uint64_t seen_pwdata = 0, seen_pstrb = 0, seen_pwrite = 0;
    sim.set_input_value(io.s0.prdata, 0);
    sim.set_input_value(io.m0.psel, 1);
    sim.set_input_value(io.m0.penable, 0);
    sim.set_input_value(io.m0.pwrite, 1);
    sim.set_input_value(io.m0.paddr, 0x1000);
    sim.set_input_value(io.m0.pwdata, 0x1122'3344ull);
    sim.set_input_value(io.m0.pstrb, 0x5);
    sim.tick();
    sim.set_input_value(io.m0.penable, 1);
    got = false;
    for (int i = 0; i < 40 && !got; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.psel) == 1 && pv(sim, io.s0.penable) == 1) {
            wr_observed = true;
            seen_pwdata = pv(sim, io.s0.pwdata);
            seen_pstrb = pv(sim, io.s0.pstrb);
            seen_pwrite = pv(sim, io.s0.pwrite);
        }
        if (pv(sim, io.m0.pready) == 1) {
            got = true;
        } else {
            sim.tick();
        }
    }
    REQUIRE(wr_observed);
    REQUIRE(seen_pwrite == 1);
    REQUIRE(seen_pwdata == 0x1122'3344ull);
    REQUIRE(seen_pstrb == 0x5);
    REQUIRE(got);
    sim.tick();  // 完成
    sim.set_input_value(io.m0.psel, 0);
    sim.set_input_value(io.m0.penable, 0);
    sim.tick();
}

TEST_CASE("apb - shared bus serialization + response hold + PSLVERR->SlaveErr",
          "[interconnect][apb]") {
    ch::ch_device<ApbSlaveDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_master_ports(sim, io.cm);
    clear_apb_slave(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 外接 APB slave：ready 恒 1；读返回 PSLVERR=1（⇒ canonical SlaveErr）
    sim.set_input_value(io.s0.pready, 1);
    sim.set_input_value(io.s0.pslverr, 1);
    sim.set_input_value(io.s0.prdata, 0x0BAD);
    sim.set_input_value(io.cm.rd_beat_ready, 0);  // 先不接读响应（测保持）
    sim.set_input_value(io.cm.wr_resp_ready, 1);

    // 同拍同时发起读和写（canonical 读/写独立）⇒ 共享总线必须串行化
    sim.set_input_value(io.cm.rd_req_addr, 0x1000);
    sim.set_input_value(io.cm.rd_req_opcode, 0);
    sim.set_input_value(io.cm.rd_req_size, 2);
    sim.set_input_value(io.cm.rd_req_len, 0);
    sim.set_input_value(io.cm.rd_req_burst, 0);
    sim.set_input_value(io.cm.rd_req_id, 1);
    sim.set_input_value(io.cm.rd_req_valid, 1);
    sim.set_input_value(io.cm.wr_addr_addr, 0x1000);
    sim.set_input_value(io.cm.wr_addr_opcode, 1);
    sim.set_input_value(io.cm.wr_addr_size, 2);
    sim.set_input_value(io.cm.wr_addr_len, 0);
    sim.set_input_value(io.cm.wr_addr_burst, 0);
    sim.set_input_value(io.cm.wr_addr_id, 1);
    sim.set_input_value(io.cm.wr_addr_valid, 1);
    sim.set_input_value(io.cm.wr_beat_data, 0x5566);
    sim.set_input_value(io.cm.wr_beat_wstrb, 0xF);
    sim.set_input_value(io.cm.wr_beat_last, 1);
    sim.set_input_value(io.cm.wr_beat_valid, 1);

    int setups = 0;
    int first_pw = -1;
    bool rd_seen = false;
    bool bus_ok = true;
    for (int i = 0; i < 60 && !rd_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.psel) == 1 && pv(sim, io.s0.penable) == 0) {
            ++setups;
            if (setups == 1) first_pw = static_cast<int>(pv(sim, io.s0.pwrite));
        }
        if (pv(sim, io.s0.psel) != 0 && pv(sim, io.s0.pwrite) != 0 && setups == 0) {
            bus_ok = false;  // 写先于读不应发生（读优先）
        }
        if (pv(sim, io.cm.rd_beat_valid) == 1) {
            rd_seen = true;
            break;
        }
        sim.tick();
    }
    REQUIRE(rd_seen);
    REQUIRE(first_pw == 0);  // 读先被接受
    REQUIRE(setups == 1);    // 写被串行化在后面（未开始）
    REQUIRE(pv(sim, io.cm.rd_beat_resp) == 2);   // PSLVERR → SlaveErr
    REQUIRE(pv(sim, io.cm.rd_beat_id) == 1);
    REQUIRE(pv(sim, io.cm.rd_beat_data) == 0x0BAD);
    REQUIRE(pv(sim, io.cm.rd_beat_last) == 1);      // 单拍 tie last=1
    REQUIRE(pv(sim, io.cm.rd_beat_corrupt) == 0);   // APB 无 corrupt ⇒ tie 0

    // 响应保持（rd_beat_ready=0 时 valid/data 不变）
    const uint64_t held = pv(sim, io.cm.rd_beat_data);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.cm.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.cm.rd_beat_data) == held);
    REQUIRE(pv(sim, io.cm.rd_beat_resp) == 2);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.cm.rd_beat_valid) == 1);

    // 放行读响应握手（同时撤读请求，避免重复读）
    sim.set_input_value(io.cm.rd_req_valid, 0);
    sim.set_input_value(io.cm.rd_beat_ready, 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.cm.rd_beat_valid) == 0);

    // 写事务随后启动（第二个 SETUP 的 pwrite=1）
    int second_pw = -1;
    bool wr_done = false;
    for (int i = 0; i < 80 && !wr_done; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.psel) == 1 && pv(sim, io.s0.penable) == 0) {
            ++setups;
            if (setups == 2) second_pw = static_cast<int>(pv(sim, io.s0.pwrite));
        }
        const bool wa_rdy = pv(sim, io.cm.wr_addr_ready) == 1;
        const bool wb_rdy = pv(sim, io.cm.wr_beat_ready) == 1;
        const bool wr_rsp = pv(sim, io.cm.wr_resp_valid) == 1;
        const uint64_t wr_corrupt = pv(sim, io.cm.wr_resp_corrupt);
        const uint64_t wr_id = pv(sim, io.cm.wr_resp_id);
        sim.tick();
        // 握手已在该 tick 发生 ⇒ 之后再撤 valid（避免同拍把 valid 清零而漏握手）
        if (wa_rdy) sim.set_input_value(io.cm.wr_addr_valid, 0);
        if (wb_rdy) sim.set_input_value(io.cm.wr_beat_valid, 0);
        if (wr_rsp) {
            wr_done = true;
            REQUIRE(wr_corrupt == 0);
            REQUIRE(wr_id == 1);
        }
    }
    REQUIRE(wr_done);
    REQUIRE(second_pw == 1);
    REQUIRE(setups == 2);
}

TEST_CASE("apb - slave side len!=0 SlaveErr",
          "[interconnect][apb][error]") {
    ch::ch_device<ApbSlaveDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_master_ports(sim, io.cm);
    clear_apb_slave(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 读 len=1（单拍协议非法）⇒ SlaveErr、不发 APB 事务
    sim.set_input_value(io.cm.rd_req_addr, 0x1000);
    sim.set_input_value(io.cm.rd_req_opcode, 0);
    sim.set_input_value(io.cm.rd_req_size, 2);
    sim.set_input_value(io.cm.rd_req_len, 1);
    sim.set_input_value(io.cm.rd_req_burst, 0);
    sim.set_input_value(io.cm.rd_req_id, 1);
    sim.set_input_value(io.cm.rd_req_valid, 1);
    sim.set_input_value(io.cm.rd_beat_ready, 1);
    bool rsp_seen = false;
    bool bus_clean = true;
    uint64_t beat_count = 0;
    for (int i = 0; i < 24 && !rsp_seen; ++i) {
        sim.eval_combinational();
        if (pv(sim, io.s0.psel) != 0) bus_clean = false;
        if (pv(sim, io.cm.rd_beat_valid) == 1) {
            ++beat_count;
            REQUIRE(pv(sim, io.cm.rd_beat_resp) == 2);
            REQUIRE(pv(sim, io.cm.rd_beat_id) == 1);
            if (pv(sim, io.cm.rd_beat_last) == 1) {
                rsp_seen = true;
            } else {
                sim.tick();
            }
        } else {
            sim.tick();
        }
    }
    REQUIRE(rsp_seen);
    REQUIRE(bus_clean);
    REQUIRE(beat_count == 2);  // len+1 拍
}

TEST_CASE("apb - reset clears FSM mid flight",
          "[interconnect][apb][reset]") {
    ch::ch_device<ApbDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_apb_dut(sim, dev);
    sim.set_input_value(io.s0.pready, 1);
    sim.set_input_value(io.s0.prdata, 0x1);

    // 发起读事务（进入 REQ 后复位）
    sim.set_input_value(io.m0.psel, 1);
    sim.set_input_value(io.m0.penable, 0);
    sim.set_input_value(io.m0.paddr, 0x1000);
    sim.tick();
    sim.set_input_value(io.m0.penable, 1);
    sim.tick();
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.m0.psel, 0);
    sim.set_input_value(io.m0.penable, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.pready) == 0);
    REQUIRE(pv(sim, io.s0.psel) == 0);
    REQUIRE(pv(sim, io.s0.penable) == 0);
}
