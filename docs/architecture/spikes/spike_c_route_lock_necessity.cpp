// Spike C —— stream_mux 在 stall 期间随 select 变 payload（route-lock 必需性，复现 ADR-087 D2）
//
// 假设：stream_mux 的 payload 是**组合** mux(payloads, select)（stream.h）⇒ 若 select 在
// valid && !ready 窗口内变化，未完成握手的 payload 会变值 ⇒ burst route-lock 不能靠组合子。
//
// 构造：两个 DUT 同一激励 ——
//   RawMuxDut : select 直连端口（无锁）
//   LockedMuxDut : sel_lat 是寄存器，**仅在 fire（valid && ready）时**取新 select
// 不进构建；复现命令见同目录 README.md。解释器后端。

#include "ch.hpp"
#include "chlib/stream.h"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include <array>
#include <cstdio>
#include <iostream>
#include <sstream>

namespace {
using namespace ch::core;
using namespace chlib;

int g_fail = 0;
void check(bool ok, const char *what) {
    std::printf("  [%s] %s\n", ok ? "ok" : "FAIL", what);
    if (!ok) ++g_fail;
}
uint64_t rd(ch::Simulator &sim, ch::core::lnodeimpl *ln) {
    auto it = sim.data_map().find(ln->id());
    return it == sim.data_map().end() ? UINT64_MAX : static_cast<uint64_t>(it->second);
}

// 公共端口面（两 DUT 相同）
#define SPIKE_C_IO                                                             \
    __io(ch_in<ch_uint<1>> sel{"sel"};                                         \
         ch_in<ch_bool> out_ready{"out_ready"};                                \
         ch_out<ch_uint<9>> out_payload{"out_payload"};                        \
         ch_out<ch_bool> out_valid{"out_valid"};)

// 在 describe 里建两个恒定 valid 的输入流（A=0x0A5, B=0x13C）+ mux
#define SPIKE_C_INPUTS(sel_expr)                                               \
    std::array<ch_stream<ch_uint<9>>, 2> ins;                                  \
    ins[0].as_master();                                                        \
    ins[0].payload = ch_uint<9>(0xA5u);                                      \
    ins[0].valid = ch_bool(true);                                             \
    ins[1].as_master();                                                        \
    ins[1].payload = ch_uint<9>(0x13Cu);                                      \
    ins[1].valid = ch_bool(true);                                             \
    auto mux = stream_mux<2, ch_uint<9>>(ins, (sel_expr));                      \
    io().out_payload <<= mux.output_stream.payload;                            \
    io().out_valid <<= mux.output_stream.valid;                                \
    mux.output_stream.ready <<= ch_bool(io().out_ready.impl());

// 裸 mux：select 直连（缺陷形态）
class RawMuxDut : public ch::Component {
public:
    SPIKE_C_IO
    RawMuxDut(ch::Component *p = nullptr, const std::string &n = "raw")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { SPIKE_C_INPUTS(ch_uint<1>(io().sel.impl())) }
};

// 锁存 mux：sel_lat 仅在 fire 时取新 select（要求形态）
class LockedMuxDut : public ch::Component {
public:
    SPIKE_C_IO
    LockedMuxDut(ch::Component *p = nullptr, const std::string &n = "locked")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch_reg<ch_uint<1>> sel_lat(0_d);
        auto fire = ch_bool(io().out_ready.impl()) &
                    ch_bool(io().out_valid.impl());  // 注意：out_valid 由下方 mux 驱动
        SPIKE_C_INPUTS(sel_lat)
        // fire 时锁存新 select（sel_lat 是寄存器 ⇒ 打断组合环）
        sel_lat->next = select(fire, ch_uint<1>(io().sel.impl()), sel_lat);
    }
};
}  // namespace

int main() {
    std::ostringstream sink;
    std::streambuf *old = std::cout.rdbuf(sink.rdbuf());
    std::printf("Spike C: stream_mux payload under stall (route-lock necessity)\n");
    std::printf("==============================================================\n");

    // ---- RawMuxDut ----
    {
        std::printf("[raw] select 直连\n");
        ch::ch_device<RawMuxDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto *pay = io.out_payload.impl();
        auto *vld = io.out_valid.impl();
        sim.set_input_value(io.sel, 0u);
        sim.set_input_value(io.out_ready, 1u);
        sim.tick(1);
        check(rd(sim, pay) == 0x0A5u, "C1 raw: sel=0 ⇒ payload=A(0x0A5)");
        // stall 后 sel→1
        sim.set_input_value(io.out_ready, 0u);
        sim.set_input_value(io.sel, 1u);
        sim.tick(1);
        check(rd(sim, pay) == 0x13Cu, "C2 raw: stall 后 sel→1 ⇒ payload 变(0x13C)");
        check(rd(sim, vld) == 1u, "C3 raw: stall 期间 out_valid 仍==1");
    }

    // ---- LockedMuxDut ----
    {
        std::printf("[locked] sel_lat 仅 fire 时更新\n");
        ch::ch_device<LockedMuxDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto *pay = io.out_payload.impl();
        sim.set_input_value(io.sel, 0u);
        sim.set_input_value(io.out_ready, 1u);
        sim.tick(1);
        check(rd(sim, pay) == 0x0A5u, "C4 locked: sel=0 ⇒ payload=A(0x0A5)");
        // stall 后 sel→1（未 fire ⇒ sel_lat 仍 0）
        sim.set_input_value(io.out_ready, 0u);
        sim.set_input_value(io.sel, 1u);
        sim.tick(1);
        check(rd(sim, pay) == 0x0A5u, "C5 locked: stall 后 sel→1 ⇒ payload 稳定(0x0A5)");
        // fire（out_ready=1）⇒ sel_lat 取 1 ⇒ 下一拍 payload=B
        sim.set_input_value(io.out_ready, 1u);
        sim.tick(1);  // fire 拍：sel_lat 更新
        sim.tick(1);  // 新 sel 生效
        check(rd(sim, pay) == 0x13Cu, "C6 locked: fire 后 sel=1 ⇒ payload=B(0x13C)");
    }

    std::cout.rdbuf(old);
    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}
