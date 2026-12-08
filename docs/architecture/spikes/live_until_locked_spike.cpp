// ADR-087 P0 spike —— live-until-locked（命令平面仲裁前进锁存）可执行自检
//
// 验证 D2 的「AW/AR 命令平面」形态：`select = locked ? grant_lat : live_grant`
//   ① 空闲态 0 拍等价   —— 未 locked 时用组合 `live_grant`（不引入 +1 拍）
//   ② stall 期间稳定     —— `valid && !ready` 窗口用 `grant_lat`，另一 master 加入也不改从口可见 payload
//   ③ 判别力（变异必红） —— 「全程 live_grant」形态在 stall 中会随请求集变化而切 payload
//
// **不进构建**（spike，不入 CMake）。复现命令见同目录 README.md。
// 只读依赖：解释器后端（非 Verilator）；链接 build/libcpphdl.a。
//
// 判据写死（哪根端口 / 哪拍 / 期望值），显式 PASS/FAIL + 非 0 退码。

#include "ch.hpp"
#include "chlib/selector_arbiter.h"
#include "component.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

namespace {

using namespace ch::core;
using namespace chlib;

int failures = 0;

void check(bool ok, const char *what) {
    if (!ok) {
        std::printf("  [FAIL] %s\n", what);
        ++failures;
    } else {
        std::printf("  [ok]   %s\n", what);
    }
}

uint64_t read_port(ch::Simulator &sim, ch::core::lnodeimpl *ln) {
    auto it = sim.data_map().find(ln->id());
    if (it == sim.data_map().end()) {
        return UINT64_MAX;
    }
    return static_cast<uint64_t>(it->second);
}

// 合规 DUT：命令平面 live-until-locked（D2 表格 AW/AR 行）
class LiveUntilLockedDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst, s_ready;
         ch_in<ch_bool> m0_valid, m1_valid;
         ch_in<ch_uint<8>> m0_payload, m1_payload;
         ch_out<ch_bool> out_valid, out_fire;
         ch_out<ch_uint<8>> out_payload;)

    LiveUntilLockedDut(ch::Component *parent = nullptr,
                       const std::string &name = "lul_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // 状态：在途锁 / 锁存仲裁结果 / 轮转指针（one-hot）
        ch_reg<ch_bool> locked(0_b);
        ch_reg<ch_uint<2>> grant_lat(0_d);
        ch_reg<ch_uint<2>> last_grant(0_d);

        // 请求 bitset（bit0 = m0, bit1 = m1）+ 组合当拍仲裁
        auto req = select(io().m0_valid, ch_uint<2>(1_d), ch_uint<2>(0_d)) |
                   select(io().m1_valid, ch_uint<2>(2_d), ch_uint<2>(0_d));
        auto live = chlib::round_robin_selector<2>(req, last_grant);

        // 选择信号：空闲用组合 live_grant；一旦 locked 用锁存值
        auto sel = select(locked, grant_lat, live.grant);  // one-hot 2bit
        auto sel_idx = chlib::onehot_to_binary<2>(sel);

        auto out_valid = select(sel_idx == 0_d, io().m0_valid, io().m1_valid);
        auto out_payload = select(sel_idx == 0_d, io().m0_payload, io().m1_payload);
        auto fire = out_valid & io().s_ready;

        io().out_valid = out_valid;
        io().out_payload = ch_uint<8>(out_payload);
        io().out_fire = fire;

        // locked：首拍 out_valid 且未 locked 时置位；fire 后清；复位清
        locked->next = select(io().rst, 0_b,
                              select(fire, 0_b,
                                     select(out_valid, 1_b, locked)));
        // grant_lat：仅首拍（out_valid 且未 locked）锁存 live_grant
        grant_lat->next = select(io().rst, ch_uint<2>(0_d),
                                 select(out_valid & !locked, live.grant, grant_lat));
        // 轮转指针：fire 时推进（= 事务完成；本 spike 只看命令平面单拍）
        last_grant->next = select(io().rst, ch_uint<2>(0_d),
                                  select(fire, live.grant, last_grant));
    }
};

// 变异 DUT：**全程 live_grant**（无 locked / grant_lat）—— 应被 ③ 抓红
class RawLiveGrantDut : public ch::Component {
public:
    __io(ch_in<ch_bool> rst, s_ready;
         ch_in<ch_bool> m0_valid, m1_valid;
         ch_in<ch_uint<8>> m0_payload, m1_payload;
         ch_out<ch_bool> out_valid, out_fire;
         ch_out<ch_uint<8>> out_payload;)

    RawLiveGrantDut(ch::Component *parent = nullptr,
                    const std::string &name = "raw_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_reg<ch_uint<2>> last_grant(0_d);

        auto req = select(io().m0_valid, ch_uint<2>(1_d), ch_uint<2>(0_d)) |
                   select(io().m1_valid, ch_uint<2>(2_d), ch_uint<2>(0_d));
        auto live = chlib::round_robin_selector<2>(req, last_grant);

        // 变异点：select 直连组合 live_grant（无锁存）
        auto sel = live.grant;
        auto sel_idx = chlib::onehot_to_binary<2>(sel);

        auto out_valid = select(sel_idx == 0_d, io().m0_valid, io().m1_valid);
        auto out_payload = select(sel_idx == 0_d, io().m0_payload, io().m1_payload);
        auto fire = out_valid & io().s_ready;

        io().out_valid = out_valid;
        io().out_payload = ch_uint<8>(out_payload);
        io().out_fire = fire;

        last_grant->next = select(io().rst, ch_uint<2>(0_d),
                                  select(fire, live.grant, last_grant));
    }
};

// 公共激励：复位 → m0 单独请求（空闲）→ 仍 stall 时 m1 加入
template <typename Dev>
std::pair<uint64_t, uint64_t> run_stall_scenario(ch::Simulator &sim, Dev &dev) {
    sim.set_input_value(dev.instance().io().rst, 0u);
    sim.set_input_value(dev.instance().io().s_ready, 0u);   // 始终 stall
    sim.set_input_value(dev.instance().io().m0_valid, 1u);
    sim.set_input_value(dev.instance().io().m0_payload, 0xA5u);
    sim.set_input_value(dev.instance().io().m1_valid, 0u);
    sim.set_input_value(dev.instance().io().m1_payload, 0x13u);
    sim.tick(1);  // 首拍：m0 请求
    uint64_t v1 = read_port(sim, dev.instance().io().out_valid.impl());
    uint64_t p1 = read_port(sim, dev.instance().io().out_payload.impl());

    // m1 在 stall 窗口内加入请求
    sim.set_input_value(dev.instance().io().m1_valid, 1u);
    sim.tick(1);  // 第二拍：仍 stall（s_ready=0）
    uint64_t p2 = read_port(sim, dev.instance().io().out_payload.impl());
    return {p1, p2};
}

}  // namespace

int main() {
    // 抑制 CppHDL 建图期的 INFO 日志：它写 std::cout；判据用 std::printf（C stdio，不受影响）。
    std::ostringstream sink;
    std::streambuf *old_cout = std::cout.rdbuf(sink.rdbuf());

    std::printf("ADR-087 P0 spike: live-until-locked\n");
    std::printf("===================================\n");

    // ---- 合规 DUT：live-until-locked ----
    {
        std::printf("[合规 DUT] locked ? grant_lat : live_grant\n");
        ch::ch_device<LiveUntilLockedDut> dev;
        ch::Simulator sim(dev.context());
        auto *ov = dev.instance().io().out_valid.impl();

        sim.set_input_value(dev.instance().io().rst, 0u);
        sim.set_input_value(dev.instance().io().s_ready, 0u);
        sim.set_input_value(dev.instance().io().m0_valid, 1u);
        sim.set_input_value(dev.instance().io().m0_payload, 0xA5u);
        sim.set_input_value(dev.instance().io().m1_valid, 0u);
        sim.set_input_value(dev.instance().io().m1_payload, 0x13u);
        sim.tick(1);

        // ① 空闲态 0 拍等价：m0_valid 抬起后 1 个 tick 内 out_valid 即可见（若实现 +1 拍则此处为 0）
        check(read_port(sim, ov) == 1u, "C1 空闲0拍: tick(1) 后 out_valid==1（无 +1 拍）");
        check(read_port(sim, dev.instance().io().out_payload.impl()) == 0xA5u,
              "C1 空闲0拍: out_payload==m0_payload(0xA5)");

        // ② stall 期间另一 master 加入：从口 payload 逐拍不变（保持 m0）
        sim.set_input_value(dev.instance().io().m1_valid, 1u);
        sim.tick(1);  // 仍 stall
        check(read_port(sim, dev.instance().io().out_payload.impl()) == 0xA5u,
              "C2 stall稳定: m1 加入后 out_payload 仍==0xA5（用 grant_lat）");
        check(read_port(sim, ov) == 1u, "C2 stall稳定: out_valid 仍==1");
    }

    // ---- 变异 DUT：全程 live_grant ----
    {
        std::printf("[变异 DUT] 全程 live_grant（无锁）\n");
        ch::ch_device<RawLiveGrantDut> dev;
        ch::Simulator sim(dev.context());
        auto [p1, p2] = run_stall_scenario(sim, dev);

        // ③ 判别力：同样的 m0 首拍 payload 应 == 0xA5（空闲态两形态一致）
        check(p1 == 0xA5u, "C3 变异: 首拍 out_payload==0xA5（空闲态与合规一致）");
        // 但 stall 期间 m1 加入 ⇒ live_grant 切换 ⇒ payload 跳到 m1（缺陷形态）
        check(p2 == 0x13u,
              "C3 判别力: 变异(全程live_grant) 在 stall 中跳到 m1(0x13) ⇒ 必红");
    }

    std::printf("-----------------------------------\n");
    std::cout.rdbuf(old_cout);  // 恢复（INFO 已全被 sink 吞掉）
    if (failures == 0) {
        std::printf("RESULT: PASS\n");
        return 0;
    }
    std::printf("RESULT: FAIL (%d)\n", failures);
    return 1;
}
