#pragma once
// ────────────────────────────────────────────────────────────────
// fabric/fabric_assembly.h —— per-profile 装配骨架（ADR-101 D1）
//
// 可判形态（ADR-101 D6 / ADR-093 D4）：
//   · 装配入口模板按 profile 槽位参数化：Profile 提供 Ports / Adapter / Map /
//     MSig / SSig / MasterGate / SlaveGate / kM / kS / build_core 槽位；
//   · 骨架头对 MemMapped 专属端口字段名 0 直接引用（不出现 m0_* / s0_* /
//     awaddr ... 等字段名）；不造空 Trait / 未使用模板参数 / 占位文件；
//   · 首批实施仅 MemMapped（PacketChannel 接入点只在 design.md 记载）。
//
// 依赖边界：只依赖 interconnect/core、interconnect/canonical、interconnect/proto、
// interconnect/l2_err_gate、chlib —— 不得依赖 ch-stream / axi4 / cpu / noc。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include <array>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

namespace ch::interconnect::fabric {

// Profile 槽位契约（P 由各 profile 提供）：
//   kM / kS                   几何
//   Ports                     具名 __io 端口结构体（master<I>() / slave<J>()）
//   Adapter                   L2 适配器 trait 点
//   MSig / SSig               规范信号视图（Adapter::MSig / Adapter::SSig）
//   MasterGate / SlaveGate    L2 错误拦截门类型
//   build_core(m, s, rst)     调 L1 Core 装配（Profile 私有）
template <typename Profile>
struct FabricAssembly {
    using Ports = typename Profile::Ports;
    using Adapter = typename Profile::Adapter;
    using MSig = typename Profile::MSig;
    using SSig = typename Profile::SSig;
    using MasterGate = typename Profile::MasterGate;
    using SlaveGate = typename Profile::SlaveGate;
    using WSkid = typename Adapter::template WSkid<1>;
    static constexpr unsigned kM = Profile::kM;
    static constexpr unsigned kS = Profile::kS;

    template <typename PortsT>
    static void assemble(PortsT &ports, ch::core::ch_bool rst) {
        std::array<MSig, kM> raw_arr;
        std::array<MSig, kM> core_arr;
        std::array<MSig, kM> out_arr;
        std::array<MSig *, kM> m_ptrs{};
        std::array<SSig, kS> sraw_arr;
        std::array<SSig, kS> score_arr;
        std::array<SSig, kS> sout_arr;
        std::array<SSig *, kS> s_ptrs{};

        std::vector<std::unique_ptr<MasterGate>> mgates;
        std::vector<std::unique_ptr<WSkid>> wskids;
        std::vector<std::unique_ptr<SlaveGate>> sgates;

        // ── build 前：输入侧（master_in / slave_in + W skid + 错误门 prepare）──
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (([&]() {
                 auto &mp = ports.template master<I>();
                 Adapter::master_in(mp, raw_arr[I]);
                 wskids.push_back(std::make_unique<WSkid>(mp, rst));
                 wskids[I]->drive_core_in(raw_arr[I]);
                 mgates.push_back(std::make_unique<MasterGate>(rst));
                 ch::core::ch_bool bad_rd = Adapter::bad_rd(raw_arr[I]);
                 ch::core::ch_bool bad_wr = Adapter::bad_wr(raw_arr[I]);
                 mgates[I]->gate_in(raw_arr[I], core_arr[I], bad_rd, bad_wr);
                 m_ptrs[I] = &core_arr[I];
             }()),
             ...);
        }(std::make_index_sequence<kM>{});

        [&]<std::size_t... J>(std::index_sequence<J...>) {
            (([&]() {
                 auto &sp = ports.template slave<J>();
                 Adapter::slave_in(sp, sraw_arr[J]);
                 sgates.push_back(std::make_unique<SlaveGate>(rst));
                 sgates[J]->prepare(score_arr[J], sraw_arr[J]);
                 s_ptrs[J] = &score_arr[J];
             }()),
             ...);
        }(std::make_index_sequence<kS>{});

        // ── L1 Core 装配（窗口表守卫 + 仲裁 + 框架锁由 profile 的 Core 完成）──
        Profile::build_core(m_ptrs, s_ptrs, rst);

        // ── build 后：输出侧（master_out / slave_out + 错误门收尾）──
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (([&]() {
                 auto &mp = ports.template master<I>();
                 mgates[I]->gate_out(raw_arr[I], core_arr[I], out_arr[I]);
                 Adapter::master_out(mp, out_arr[I]);
                 MSig skid_view;
                 skid_view.wr_beat_ready = mgates[I]->skid_ready(core_arr[I]);
                 wskids[I]->connect_core_ready(mp, skid_view);
             }()),
             ...);
        }(std::make_index_sequence<kM>{});

        [&]<std::size_t... J>(std::index_sequence<J...>) {
            (([&]() {
                 auto &sp = ports.template slave<J>();
                 ch::core::ch_bool sbad_rd = Adapter::slave_bad_rd(score_arr[J]);
                 ch::core::ch_bool sbad_wr = Adapter::slave_bad_wr(score_arr[J]);
                 sgates[J]->wire(score_arr[J], sbad_rd, sbad_wr);
                 sgates[J]->post(score_arr[J], sout_arr[J], sbad_rd, sbad_wr);
                 Adapter::slave_out(sp, sout_arr[J]);
             }()),
             ...);
        }(std::make_index_sequence<kS>{});
    }
};

} // namespace ch::interconnect::fabric
