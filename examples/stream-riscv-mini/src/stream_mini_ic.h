#pragma once
// examples/stream-riscv-mini/src/stream_mini_ic.h
//
// **StreamMiniIc** —— mini 线 stream 变体的互连薄 wrapper（ADR-088 D2「IP 级第三形态」·
// change `stream-interface-hw-and-soc-2026-12` b6 批 · 设计 §5）。
//
// 拓扑（最小可信形态）：M=1 {m0 = DCacheSync 总线腿（22 根）} · S=1 {s0 = D-TCM 从腿（29+rst）}
//   表 = {kDtcm} ⇒ N == EngineMS::kS == 1（**kDtcm 之外全部地址 ⇒ 引擎 ERR ⇒ DECERR** ——
//   A9 判据的总线探针面）。
//   I 侧 = InstrTCM 直连（mini 线 1 拍 sread 契约 · ADR-078 D1）⇒ **不进引擎**；
//   axil MMIO 通道保持根口（IP 级无 MMIO 从设备）⇒ 不进引擎。
//
// ⚠️ 纪律同 StreamFullIc（T0 实证）：`create_ports()` override + 结构体腿全 tie +
//   inputs build 前 / outputs build 后 + 显式 rst_n。

#include "axi4/stream_interconnect.h"
#include "axi4/stream_interconnect_full.h"
#include "axi4/stream_interconnect_s6.h"
#include "ch.hpp"
#include "component.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <array>

namespace stream_riscv_mini {

/// 1 窗表：{kDtcm}（逐段派生断言 + N==kS 编译门）
struct StreamMiniMap {
    static constexpr axi4::AxiAddrWindow windows[1] = {
        {riscv::kDtcm.base, riscv::kDtcm.size},
    };
};
using StreamMiniDesc = axi4::FullWindowDesc<StreamMiniMap>;
using StreamMiniEngine = axi4::EngineMS<1, 1, 32, 4, 32, 4, StreamMiniDesc>;
static_assert(StreamMiniDesc::N == StreamMiniEngine::kS,
              "stream-ic-n-ne-s guard: mini 表 N MUST == EngineMS::kS");
static_assert(StreamMiniMap::windows[0].base == riscv::kDtcm.base &&
                  StreamMiniMap::windows[0].size == riscv::kDtcm.size,
              "窗口 0 MUST 等于库层表 kDtcm（→ s0）");
// kItcm/kReserved/kDram/kMmio 段 MUST NOT 命中本表（全部走 ERR ⇒ DECERR 判据面）
static_assert((riscv::kReserved.base & ~(riscv::kDtcm.size - 1)) != riscv::kDtcm.base,
              "stream-ic-reserved-in-table: kReserved MUST NOT 命中 kDtcm 窗");

struct StreamMiniIc : public ch::Component {
    using MP = axi4::FullMasterPorts<32, 4, 32, 4>;
    using SP = axi4::FullSlavePorts<32, 4, 32, 4>;

    __io(ch::core::ch_in<ch::core::ch_bool> rst_n{"rst_n"};
         MP m0{"m0_"}; SP s0{"dtcm_"};)

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        axi4::FullMasterSignals<32, 4, 32, 4> m;
        axi4::FullSlaveSignals<32, 4, 32, 4> s;
        axi4::FullAdapter<32, 4, 32, 4>::master_in(io().m0, m);
        axi4::FullAdapter<32, 4, 32, 4>::slave_in(io().s0, s);
        std::array<axi4::FullMasterSignals<32, 4, 32, 4> *, 1> ma = {&m};
        std::array<axi4::FullSlaveSignals<32, 4, 32, 4> *, 1> sa = {&s};
        StreamMiniDesc desc{};
        StreamMiniEngine::build(ma, sa, desc, ch::core::ch_bool(io().rst_n.impl()));
        axi4::FullAdapter<32, 4, 32, 4>::master_out(io().m0, m);
        axi4::FullAdapter<32, 4, 32, 4>::slave_out(io().s0, s);
    }

    StreamMiniIc(ch::Component *parent = nullptr, const std::string &name = "stream_mini_ic")
        : ch::Component(parent, name) {}
};

}  // namespace stream_riscv_mini
