// Spike A —— 打包 {last, data} 的多拍载荷能否走既有 stream 组合子（复现 ADR-087 D2）
//
// 假设：把 burst 多拍信息打包进位宽型 payload（ch_uint<9>：bit8=last, bits[7:0]=data），
// 即可让 stream_mux / stream_demux 原样承载多拍语义，无需改任何 chlib 组合子。
//
// 构造：ch_stream<ch_uint<9>> → stream_demux<9,2>(in, sel) → stream_mux<2,9>(…, sel) → 消费端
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

// 打包 payload 的 demux→mux 回环（sel=0 恒走 path0）
class PackedPayloadDut : public ch::Component {
public:
    __io(ch_in<ch_uint<9>> in_payload{"in_payload"};
         ch_in<ch_bool> in_valid{"in_valid"};
         ch_out<ch_bool> in_ready{"in_ready"};
         ch_in<ch_uint<1>> sel{"sel"};
         ch_in<ch_bool> out_ready{"out_ready"};
         ch_out<ch_uint<9>> out_payload{"out_payload"};
         ch_out<ch_bool> out_valid{"out_valid"};)

    PackedPayloadDut(ch::Component *parent = nullptr,
                     const std::string &name = "spike_a")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<9>> in;
        in.as_master();  // 组合子才能把反压钉到 in.ready
        in.payload = ch_uint<9>(io().in_payload.impl());
        in.valid = ch_bool(io().in_valid.impl());

        auto dm = stream_demux<ch_uint<9>, 2>(in, ch_uint<1>(io().sel.impl()));

        std::array<ch_stream<ch_uint<9>>, 2> mux_in;
        mux_in[0] = dm.output_streams[0];
        mux_in[1] = dm.output_streams[1];
        auto mx = stream_mux<2, ch_uint<9>>(mux_in, ch_uint<1>(io().sel.impl()));

        io().in_ready <<= in.ready;
        io().out_payload <<= mx.output_stream.payload;
        io().out_valid <<= mx.output_stream.valid;
        mx.output_stream.ready <<= ch_bool(io().out_ready.impl());
    }
};
}  // namespace

int main() {
    std::ostringstream sink;
    std::streambuf *old = std::cout.rdbuf(sink.rdbuf());
    std::printf("Spike A: packed {last,data} through stream mux/demux\n");
    std::printf("=====================================================\n");
    {
        ch::ch_device<PackedPayloadDut> dev;
        ch::Simulator sim(dev.context());
        auto &io = dev.instance().io();
        auto *in_rdy = io.in_ready.impl();
        auto *out_vld = io.out_valid.impl();
        auto *out_pay = io.out_payload.impl();

        // beat0: last=0, data=0xA5, sel=0, 消费端就绪
        sim.set_input_value(io.in_payload, 0xA5u);
        sim.set_input_value(io.in_valid, 1u);
        sim.set_input_value(io.sel, 0u);
        sim.set_input_value(io.out_ready, 1u);
        sim.tick(1);
        check(rd(sim, in_rdy) == 1u, "A1 beat0 in_ready == 1");
        check(rd(sim, out_vld) == 1u, "A2 beat0 out_valid == 1");
        check(rd(sim, out_pay) == 0xA5u, "A3 beat0 out_payload == 0xA5");

        // 反压：out_ready=0，**上游保持同一 beat0（0xA5）** ⇒ payload 必须稳定
        // ⚠️ 若此拍换上游 payload（如 0x13C），组合直通的 mux 会跟着变 ⇒ 那不是「不稳定」，
        //    而是「上游换了 beat」⇒ 本判据只验证：上游持同一 beat 时，反压不改 payload。
        sim.set_input_value(io.out_ready, 0u);
        sim.set_input_value(io.in_valid, 1u);
        sim.tick(1);
        check(rd(sim, out_vld) == 1u, "A4 反压 out_valid 不依赖 ready == 1");
        check(rd(sim, in_rdy) == 0u, "A5 反压 in_ready == 0");
        check(rd(sim, out_pay) == 0xA5u, "A6 反压 payload 稳定 == 0xA5（上游持同一 beat）");
        // 再加一拍：反压持续、上游仍不变 ⇒ payload 仍 0xA5（逐拍稳定）
        sim.tick(1);
        check(rd(sim, out_pay) == 0xA5u, "A6b 反压续拍 payload 仍 == 0xA5");

        // beat1: last=1, data=0x3C (0x13C), 消费端恢复就绪
        sim.set_input_value(io.out_ready, 1u);
        sim.set_input_value(io.in_valid, 1u);
        sim.set_input_value(io.in_payload, 0x13Cu);
        sim.tick(1);
        check(rd(sim, in_rdy) == 1u, "A7 beat1 in_ready == 1");
        check(rd(sim, out_vld) == 1u, "A8 beat1 out_valid == 1");
        check(rd(sim, out_pay) == 0x13Cu, "A9 beat1 out_payload ⇒ bit8(last) 保住 == 0x13C");

        // in_valid=0 ⇒ out_valid=0
        sim.set_input_value(io.in_valid, 0u);
        sim.tick(1);
        check(rd(sim, out_vld) == 0u, "A10 in_valid=0 ⇒ out_valid == 0");
    }
    std::cout.rdbuf(old);
    std::printf("RESULT: %s (fail=%d)\n", g_fail == 0 ? "PASS" : "FAIL", g_fail);
    return g_fail == 0 ? 0 : 1;
}
