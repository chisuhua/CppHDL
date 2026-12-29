// tests/test_interconnect_core.cpp
//
// P0b-1：L1 协议无关 MemMapped Core 判据（仅规范 profile；不 include 任何 protocol 头）。
// 手推期望：
//   - 映射窗口表 MapOne = {0x1000..0x1FFF→s0}；MapTwo = {0x1000→s0, 0x4000→s1}
//   - 读写各自独立状态；写完成=wr_resp 握手；读完成=rd_beat.last 握手
//   - 未映射/运行期不支持 opcode ⇒ DECERR（读 len+1 拍末拍 last；写保持型 wr_resp）
//   - 无在途响应载荷清 0；同窗口复位；per-slave 串行；round-robin 仲裁；stall 保持选择

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/core/mem_mapped_core.h"
#include "simulator.h"

#include <array>
#include <cstdint>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;

namespace {

struct MapOne {
    static constexpr RoutedWindowDesc windows[1] = {{0x0000'1000ull, 0x1000ull, 0u}};
};
struct MapTwo {
    static constexpr RoutedWindowDesc windows[2] = {
        {0x0000'1000ull, 0x1000ull, 0u},
        {0x0000'4000ull, 0x1000ull, 1u},
    };
};

using MP = MemMappedMasterPorts<32, 4, 32, 4>;
using SP = MemMappedSlavePorts<32, 4, 32, 4>;
using MSig = MemMappedMasterSignals<32, 4, 32, 4>;
using SSig = MemMappedSlaveSignals<32, 4, 32, 4>;

class CoreM1S1 : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; MP m0{"m0_"}; SP s0{"s0_"};)
    CoreM1S1(ch::Component *parent = nullptr, const std::string &name = "core_m1s1")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        MSig ms;
        SSig ss;
        mem_mapped_master_in(io().m0, ms);
        mem_mapped_slave_in(io().s0, ss);
        std::array<MSig *, 1> ma = {&ms};
        std::array<SSig *, 1> sa = {&ss};
        MemMappedCore<1, 1, 32, 4, 32, 4, MapOne>::build(
            ma, sa, MapOne{}, ch_bool(io().rst_n.impl()));
        mem_mapped_master_out(io().m0, ms);
        mem_mapped_slave_out(io().s0, ss);
    }
};

class CoreM2S1 : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; MP m0{"m0_"}; MP m1{"m1_"}; SP s0{"s0_"};)
    CoreM2S1(ch::Component *parent = nullptr, const std::string &name = "core_m2s1")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        std::array<MSig, 2> ms;
        SSig ss;
        mem_mapped_master_in(io().m0, ms[0]);
        mem_mapped_master_in(io().m1, ms[1]);
        mem_mapped_slave_in(io().s0, ss);
        std::array<MSig *, 2> ma = {&ms[0], &ms[1]};
        std::array<SSig *, 1> sa = {&ss};
        MemMappedCore<2, 1, 32, 4, 32, 4, MapOne>::build(
            ma, sa, MapOne{}, ch_bool(io().rst_n.impl()));
        mem_mapped_master_out(io().m0, ms[0]);
        mem_mapped_master_out(io().m1, ms[1]);
        mem_mapped_slave_out(io().s0, ss);
    }
};

class CoreM1S2 : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"}; MP m0{"m0_"}; SP s0{"s0_"}; SP s1{"s1_"};)
    CoreM1S2(ch::Component *parent = nullptr, const std::string &name = "core_m1s2")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        MSig ms;
        std::array<SSig, 2> ss;
        mem_mapped_master_in(io().m0, ms);
        mem_mapped_slave_in(io().s0, ss[0]);
        mem_mapped_slave_in(io().s1, ss[1]);
        std::array<MSig *, 1> ma = {&ms};
        std::array<SSig *, 2> sa = {&ss[0], &ss[1]};
        MemMappedCore<1, 2, 32, 4, 32, 4, MapTwo>::build(
            ma, sa, MapTwo{}, ch_bool(io().rst_n.impl()));
        mem_mapped_master_out(io().m0, ms);
        mem_mapped_slave_out(io().s0, ss[0]);
        mem_mapped_slave_out(io().s1, ss[1]);
    }
};

// ── 驱动/清零助手 ───────────────────────────────────────────────────────

inline void clear_master(ch::Simulator &sim, MP &p) {
    sim.set_input_value(p.rd_req_addr, 0);
    sim.set_input_value(p.rd_req_opcode, 0);
    sim.set_input_value(p.rd_req_size, 2);
    sim.set_input_value(p.rd_req_len, 0);
    sim.set_input_value(p.rd_req_burst, 0);
    sim.set_input_value(p.rd_req_id, 0);
    sim.set_input_value(p.rd_req_valid, 0);
    sim.set_input_value(p.rd_beat_ready, 0);
    sim.set_input_value(p.wr_addr_addr, 0);
    sim.set_input_value(p.wr_addr_opcode, 0);
    sim.set_input_value(p.wr_addr_size, 2);
    sim.set_input_value(p.wr_addr_len, 0);
    sim.set_input_value(p.wr_addr_burst, 0);
    sim.set_input_value(p.wr_addr_id, 0);
    sim.set_input_value(p.wr_addr_valid, 0);
    sim.set_input_value(p.wr_beat_data, 0);
    sim.set_input_value(p.wr_beat_wstrb, 0);
    sim.set_input_value(p.wr_beat_last, 0);
    sim.set_input_value(p.wr_beat_valid, 0);
    sim.set_input_value(p.wr_resp_ready, 0);
}

inline void clear_slave(ch::Simulator &sim, SP &p) {
    sim.set_input_value(p.rd_req_ready, 0);
    sim.set_input_value(p.rd_beat_data, 0);
    sim.set_input_value(p.rd_beat_resp, 0);
    sim.set_input_value(p.rd_beat_corrupt, 0);
    sim.set_input_value(p.rd_beat_id, 0);
    sim.set_input_value(p.rd_beat_last, 0);
    sim.set_input_value(p.rd_beat_valid, 0);
    sim.set_input_value(p.wr_addr_ready, 0);
    sim.set_input_value(p.wr_beat_ready, 0);
    sim.set_input_value(p.wr_resp_resp, 0);
    sim.set_input_value(p.wr_resp_corrupt, 0);
    sim.set_input_value(p.wr_resp_id, 0);
    sim.set_input_value(p.wr_resp_valid, 0);
}

template <typename P> inline void set_rd_req(P &p, ch::Simulator &sim, uint64_t addr,
                                            uint64_t opcode, uint64_t len, uint64_t id,
                                            uint64_t valid) {
    sim.set_input_value(p.rd_req_addr, addr);
    sim.set_input_value(p.rd_req_opcode, opcode);
    sim.set_input_value(p.rd_req_size, 2);
    sim.set_input_value(p.rd_req_len, len);
    sim.set_input_value(p.rd_req_burst, 0);
    sim.set_input_value(p.rd_req_id, id);
    sim.set_input_value(p.rd_req_valid, valid);
}

template <typename P> inline void set_wr_addr(P &p, ch::Simulator &sim, uint64_t addr,
                                             uint64_t opcode, uint64_t len, uint64_t id,
                                             uint64_t valid) {
    sim.set_input_value(p.wr_addr_addr, addr);
    sim.set_input_value(p.wr_addr_opcode, opcode);
    sim.set_input_value(p.wr_addr_size, 2);
    sim.set_input_value(p.wr_addr_len, len);
    sim.set_input_value(p.wr_addr_burst, 0);
    sim.set_input_value(p.wr_addr_id, id);
    sim.set_input_value(p.wr_addr_valid, valid);
}

inline void set_wbeat(ch::Simulator &sim, MP &p, uint64_t data, uint64_t strb,
                      uint64_t last, uint64_t valid) {
    sim.set_input_value(p.wr_beat_data, data);
    sim.set_input_value(p.wr_beat_wstrb, strb);
    sim.set_input_value(p.wr_beat_last, last);
    sim.set_input_value(p.wr_beat_valid, valid);
}

inline void set_rbeat(ch::Simulator &sim, SP &p, uint64_t data, uint64_t resp,
                      uint64_t corrupt, uint64_t id, uint64_t last, uint64_t valid) {
    sim.set_input_value(p.rd_beat_data, data);
    sim.set_input_value(p.rd_beat_resp, resp);
    sim.set_input_value(p.rd_beat_corrupt, corrupt);
    sim.set_input_value(p.rd_beat_id, id);
    sim.set_input_value(p.rd_beat_last, last);
    sim.set_input_value(p.rd_beat_valid, valid);
}

inline void set_wresp(ch::Simulator &sim, SP &p, uint64_t resp, uint64_t corrupt,
                      uint64_t id, uint64_t valid) {
    sim.set_input_value(p.wr_resp_resp, resp);
    sim.set_input_value(p.wr_resp_corrupt, corrupt);
    sim.set_input_value(p.wr_resp_id, id);
    sim.set_input_value(p.wr_resp_valid, valid);
}

template <typename SimT, typename P>
inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

template <typename SimT>
inline void init_m1s1(SimT &sim, CoreM1S1::io_type &io) {
    clear_master(sim, io.m0);
    clear_slave(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();
}

} // namespace

TEST_CASE("MemMappedCore - mapped read single beat + idle payload clear",
          "[interconnect][core][mem_mapped]") {
    ch::ch_device<CoreM1S1> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_m1s1(sim, io);

    // 请求：addr 0x1000 命中 s0，opcode=Get(0)，len=0，id=0xA
    set_rd_req(io.m0, sim, 0x1000, 0, 0, 0xA, 1);
    sim.set_input_value(io.s0.rd_req_ready, 1);
    sim.set_input_value(io.m0.rd_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.s0.rd_req_addr) == 0x1000);
    REQUIRE(pv(sim, io.s0.rd_req_id) == 0xA);
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
    sim.tick();

    // 命令已接受；无 slave 响应 ⇒ master 无响应且载荷清 0
    set_rd_req(io.m0, sim, 0x1000, 0, 0, 0xA, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 0);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0);
    REQUIRE(pv(sim, io.m0.rd_beat_id) == 0);

    // slave 回单拍响应
    set_rbeat(sim, io.s0, 0xDEADBEEF, 0, 0, 0xA, 1, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0xDEADBEEF);
    REQUIRE(pv(sim, io.m0.rd_beat_id) == 0xA);
    REQUIRE(pv(sim, io.m0.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_resp) == 0);
    sim.tick();

    // 完成后无在途 ⇒ 载荷清 0
    set_rbeat(sim, io.s0, 0, 0, 0, 0, 0, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 0);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0);
    REQUIRE(pv(sim, io.m0.rd_beat_id) == 0);
}

TEST_CASE("MemMappedCore - multi-beat read releases only on last",
          "[interconnect][core][mem_mapped]") {
    ch::ch_device<CoreM1S1> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_m1s1(sim, io);

    // len=2 ⇒ 3 拍
    set_rd_req(io.m0, sim, 0x1000, 0, 2, 0x5, 1);
    sim.set_input_value(io.s0.rd_req_ready, 1);
    sim.set_input_value(io.m0.rd_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
    sim.tick();
    set_rd_req(io.m0, sim, 0x1000, 0, 2, 0x5, 0);
    sim.set_input_value(io.s0.rd_req_ready, 0);

    // beat 0（last=0）
    set_rbeat(sim, io.s0, 0x11, 0, 0, 0x5, 0, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0x11);
    REQUIRE(pv(sim, io.s0.rd_beat_ready) == 1);
    sim.tick();
    set_rbeat(sim, io.s0, 0, 0, 0, 0, 0, 0);
    sim.eval_combinational();
    // 未到 last ⇒ 仍在途（slave rd_beat_ready 保持 1）
    REQUIRE(pv(sim, io.s0.rd_beat_ready) == 1);

    // beat 1（last=0）
    set_rbeat(sim, io.s0, 0x22, 0, 0, 0x5, 0, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0x22);
    sim.tick();

    // beat 2（last=1）⇒ 完成
    set_rbeat(sim, io.s0, 0x33, 0, 0, 0x5, 1, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0x33);
    sim.tick();
    set_rbeat(sim, io.s0, 0, 0, 0, 0, 0, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_beat_ready) == 0);
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 0);
}

TEST_CASE("MemMappedCore - write completes on wr_resp handshake",
          "[interconnect][core][mem_mapped]") {
    ch::ch_device<CoreM1S1> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_m1s1(sim, io);

    set_wr_addr(io.m0, sim, 0x1000, 1, 0, 0x3, 1);
    sim.set_input_value(io.s0.wr_addr_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_addr_addr) == 0x1000);
    REQUIRE(pv(sim, io.m0.wr_addr_ready) == 1);
    sim.tick();
    set_wr_addr(io.m0, sim, 0x1000, 1, 0, 0x3, 0);

    set_wbeat(sim, io.m0, 0xCAFEBABE, 0xF, 1, 1);
    sim.set_input_value(io.s0.wr_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_beat_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_beat_data) == 0xCAFEBABE);
    REQUIRE(pv(sim, io.s0.wr_beat_wstrb) == 0xF);
    REQUIRE(pv(sim, io.s0.wr_beat_last) == 1);
    REQUIRE(pv(sim, io.m0.wr_beat_ready) == 1);
    sim.tick();
    set_wbeat(sim, io.m0, 0, 0, 0, 0);

    // 写完成 ≠ wr_beat.last：wr_resp 未到前同一 slave 不得接收新 wr_addr
    set_wr_addr(io.m0, sim, 0x1000, 1, 0, 0x4, 1);
    sim.set_input_value(io.s0.wr_addr_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.wr_addr_valid) == 0);
    REQUIRE(pv(sim, io.m0.wr_addr_ready) == 0);
    set_wr_addr(io.m0, sim, 0x1000, 1, 0, 0x3, 0);

    // wr_resp 保持：master ready=0 时仍 valid
    set_wresp(sim, io.s0, 0, 0, 0x3, 1);
    sim.set_input_value(io.m0.wr_resp_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.m0.wr_resp_id) == 0x3);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_resp_valid) == 1);

    sim.set_input_value(io.m0.wr_resp_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_resp_valid) == 1);
    sim.tick();
    set_wresp(sim, io.s0, 0, 0, 0, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_resp_valid) == 0);
    REQUIRE(pv(sim, io.m0.wr_resp_resp) == 0);
    REQUIRE(pv(sim, io.m0.wr_resp_id) == 0);
}

TEST_CASE("MemMappedCore - DECERR read len+1 beats and unsupported opcode",
          "[interconnect][core][mem_mapped]") {
    ch::ch_device<CoreM1S1> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_m1s1(sim, io);

    // 未映射地址 0x4000，len=1 ⇒ 2 拍 DECERR（非默认窗口实例）
    set_rd_req(io.m0, sim, 0x4000, 0, 1, 0x7, 1);
    sim.set_input_value(io.s0.rd_req_ready, 1);
    sim.set_input_value(io.m0.rd_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 0);
    sim.tick();
    set_rd_req(io.m0, sim, 0x4000, 0, 1, 0x7, 0);

    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_resp) == static_cast<uint64_t>(kRespDecErr));
    REQUIRE(pv(sim, io.m0.rd_beat_id) == 0x7);
    REQUIRE(pv(sim, io.m0.rd_beat_last) == 0);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_last) == 1);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 0);

    // 运行期不支持的 opcode（6=保留）⇒ 同样 DECERR 路径
    set_rd_req(io.m0, sim, 0x1000, 6, 0, 0x8, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 0);
    sim.tick();
    set_rd_req(io.m0, sim, 0x1000, 6, 0, 0x8, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_resp) == static_cast<uint64_t>(kRespDecErr));
    REQUIRE(pv(sim, io.m0.rd_beat_last) == 1);
    sim.tick();
}

TEST_CASE("MemMappedCore - DECERR write collects W then holds wr_resp",
          "[interconnect][core][mem_mapped]") {
    ch::ch_device<CoreM1S1> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_m1s1(sim, io);

    set_wr_addr(io.m0, sim, 0x2000, 1, 0, 0x9, 1);
    sim.set_input_value(io.s0.wr_addr_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_addr_ready) == 1);
    REQUIRE(pv(sim, io.s0.wr_addr_valid) == 0);
    sim.tick();
    set_wr_addr(io.m0, sim, 0x2000, 1, 0, 0x9, 0);

    set_wbeat(sim, io.m0, 0x1234, 0xF, 1, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_beat_ready) == 1);
    REQUIRE(pv(sim, io.s0.wr_beat_valid) == 0);
    sim.tick();
    set_wbeat(sim, io.m0, 0, 0, 0, 0);
    sim.set_input_value(io.m0.wr_resp_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.m0.wr_resp_resp) == static_cast<uint64_t>(kRespDecErr));
    REQUIRE(pv(sim, io.m0.wr_resp_id) == 0x9);
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_resp_valid) == 1);

    sim.set_input_value(io.m0.wr_resp_ready, 1);
    sim.eval_combinational();
    sim.tick();
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.wr_resp_valid) == 0);
}

TEST_CASE("MemMappedCore - read/write same slave independent + reset mid-flight",
          "[interconnect][core][mem_mapped]") {
    ch::ch_device<CoreM1S1> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    init_m1s1(sim, io);

    // 同拍发起读写（同 slave）
    set_rd_req(io.m0, sim, 0x1000, 0, 0, 0xA, 1);
    set_wr_addr(io.m0, sim, 0x1000, 1, 0, 0xB, 1);
    sim.set_input_value(io.s0.rd_req_ready, 1);
    sim.set_input_value(io.s0.wr_addr_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.s0.wr_addr_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.m0.wr_addr_ready) == 1);
    sim.tick();
    set_rd_req(io.m0, sim, 0x1000, 0, 0, 0xA, 0);
    set_wr_addr(io.m0, sim, 0x1000, 1, 0, 0xB, 0);

    // 同拍回读响应与写响应 ⇒ 两者都到达 master
    set_rbeat(sim, io.s0, 0x55, 0, 0, 0xA, 1, 1);
    set_wresp(sim, io.s0, 0, 0, 0xB, 1);
    sim.set_input_value(io.m0.rd_beat_ready, 1);
    sim.set_input_value(io.m0.wr_resp_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0x55);
    REQUIRE(pv(sim, io.m0.wr_resp_valid) == 1);
    REQUIRE(pv(sim, io.m0.wr_resp_id) == 0xB);
    sim.tick();
    set_rbeat(sim, io.s0, 0, 0, 0, 0, 0, 0);
    set_wresp(sim, io.s0, 0, 0, 0, 0);

    // 复位中途：发起读命令后 rst_n=0 ⇒ 清空在途，不产生幻响应
    set_rd_req(io.m0, sim, 0x1000, 0, 1, 0xC, 1);
    sim.set_input_value(io.s0.rd_req_ready, 1);
    sim.eval_combinational();
    sim.tick();
    set_rd_req(io.m0, sim, 0x1000, 0, 1, 0xC, 0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 0);
    REQUIRE(pv(sim, io.s0.rd_beat_ready) == 0);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0);
    // 复位后可重新接收新读请求
    set_rd_req(io.m0, sim, 0x1000, 0, 0, 0xD, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
    sim.tick();
}

TEST_CASE("MemMappedCore - two masters: per-slave serial + round-robin + stall lock",
          "[interconnect][core][mem_mapped]") {
    ch::ch_device<CoreM2S1> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_master(sim, io.m0);
    clear_master(sim, io.m1);
    clear_slave(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 两 master 同时请求不同地址（同一 slave）；slave 未就绪 ⇒ stall
    set_rd_req(io.m0, sim, 0x1000, 0, 0, 0x1, 1);
    set_rd_req(io.m1, sim, 0x1000, 0, 0, 0x2, 1);
    sim.set_input_value(io.s0.rd_req_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 1);
    // 初始 ptr=0 ⇒ 选 m0；stall 期选择/载荷不变
    REQUIRE(pv(sim, io.s0.rd_req_id) == 0x1);
    sim.tick();
    // 改变 m1 字段但锁定 m0 选择
    sim.set_input_value(io.m1.rd_req_id, 0x7);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.s0.rd_req_id) == 0x1);
    // slave 就绪 ⇒ 只接受 m0
    sim.set_input_value(io.s0.rd_req_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.m1.rd_req_ready) == 0);
    sim.tick();
    set_rd_req(io.m0, sim, 0x1000, 0, 0, 0x1, 0);

    // m0 在途期间，m1 对同一 slave 不得获授权（per-slave 串行 gate，非 any_act 全局锁）
    sim.set_input_value(io.s0.rd_req_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.m1.rd_req_ready) == 0);

    // m0 回一读响应并完成（rd_beat.last）
    set_rbeat(sim, io.s0, 0xAA, 0, 0, 0x1, 1, 1);
    sim.set_input_value(io.m0.rd_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    sim.tick();
    set_rbeat(sim, io.s0, 0, 0, 0, 0, 0, 0);
    sim.set_input_value(io.m0.rd_beat_ready, 0);

    // 指针推进到 m1 ⇒ m1 获授权
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.s0.rd_req_id) == 0x7);
    REQUIRE(pv(sim, io.m1.rd_req_ready) == 1);
    sim.tick();
    set_rd_req(io.m1, sim, 0x1000, 0, 0, 0x7, 0);
    set_rbeat(sim, io.s0, 0xBB, 0, 0, 0x7, 1, 1);
    sim.set_input_value(io.m1.rd_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m1.rd_beat_valid) == 1);
    sim.tick();
    set_rbeat(sim, io.s0, 0, 0, 0, 0, 0, 0);
    set_rd_req(io.m0, sim, 0x1000, 0, 0, 0x8, 1);
    sim.eval_combinational();
    // 下一轮应回到 m0（round-robin）
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.s0.rd_req_id) == 0x8);
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
}

TEST_CASE("MemMappedCore - mid-stream backpressure holds payload and blocks other master",
          "[interconnect][core][mem_mapped][backpressure]") {
    ch::ch_device<CoreM2S1> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_master(sim, io.m0);
    clear_master(sim, io.m1);
    clear_slave(sim, io.s0);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    // 两 master 同时请求同一 slave：ptr=0 选 m0；m1 不得获授权
    set_rd_req(io.m0, sim, 0x1000, 0, 1, 0x1, 1);  // 2-beat read
    set_rd_req(io.m1, sim, 0x1000, 0, 0, 0x2, 1);
    sim.set_input_value(io.s0.rd_req_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.s0.rd_req_id) == 0x1);
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
    REQUIRE(pv(sim, io.m1.rd_req_ready) == 0);
    sim.tick();
    set_rd_req(io.m0, sim, 0x1000, 0, 1, 0x1, 0);

    // m0 在途 ⇒ m1 仍被 per-slave 串行门挡（非 any_act）
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.m1.rd_req_ready) == 0);

    // 中途反压 ①：slave 送 beat0，master rd_beat_ready=0 ⇒ 不得握手、payload 保持
    set_rbeat(sim, io.s0, 0x11, 0, 0, 0x1, 0, 1);
    sim.set_input_value(io.m0.rd_beat_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_beat_ready) == 0);
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0x11);
    REQUIRE(pv(sim, io.m0.rd_beat_last) == 0);
    REQUIRE(pv(sim, io.m1.rd_req_ready) == 0);
    sim.tick();
    // stall 期间 slave 侧 payload / 选择不变，且 m1 不得获授权
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0x11);
    REQUIRE(pv(sim, io.s0.rd_beat_ready) == 0);
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.m1.rd_req_ready) == 0);

    // 释放 beat0（握手）
    sim.set_input_value(io.m0.rd_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_beat_ready) == 1);
    sim.tick();

    // 中途反压 ②：末拍 beat1 再停一拍（data/last 保持）
    set_rbeat(sim, io.s0, 0x22, 0, 0, 0x1, 1, 1);
    sim.set_input_value(io.m0.rd_beat_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.m0.rd_beat_valid) == 1);
    REQUIRE(pv(sim, io.m0.rd_beat_data) == 0x22);
    REQUIRE(pv(sim, io.m0.rd_beat_last) == 1);
    REQUIRE(pv(sim, io.m1.rd_req_ready) == 0);
    sim.tick();
    sim.set_input_value(io.m0.rd_beat_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_beat_ready) == 1);
    sim.tick();

    // m0 完成（rd_beat.last 握手）⇒ 指针推进到 m1 ⇒ m1 获授权
    set_rbeat(sim, io.s0, 0, 0, 0, 0, 0, 0);
    sim.set_input_value(io.m0.rd_beat_ready, 0);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.s0.rd_req_id) == 0x2);
    REQUIRE(pv(sim, io.m1.rd_req_ready) == 1);
}

TEST_CASE("MemMappedCore - window table routes to two slaves",
          "[interconnect][core][mem_mapped]") {
    ch::ch_device<CoreM1S2> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    clear_master(sim, io.m0);
    clear_slave(sim, io.s0);
    clear_slave(sim, io.s1);
    sim.set_input_value(io.rst_n, 0);
    sim.tick();
    sim.set_input_value(io.rst_n, 1);
    sim.eval_combinational();

    set_rd_req(io.m0, sim, 0x4000, 0, 0, 0x2, 1);
    sim.set_input_value(io.s0.rd_req_ready, 1);
    sim.set_input_value(io.s1.rd_req_ready, 1);
    sim.eval_combinational();
    REQUIRE(pv(sim, io.s0.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.s1.rd_req_valid) == 1);
    REQUIRE(pv(sim, io.s1.rd_req_addr) == 0x4000);
    REQUIRE(pv(sim, io.m0.rd_req_ready) == 1);
    sim.tick();
}
