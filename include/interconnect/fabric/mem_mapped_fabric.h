#pragma once
// ────────────────────────────────────────────────────────────────
// fabric/mem_mapped_fabric.h —— MemMapped profile 装配组件（ADR-101 D1）
//
// `MemMappedFabric<M,S,AW,IDW,DW,SW,Map,Adapter>`：把
// `WindowTable<Map,S,AW>` 守卫 + `MemMappedCore<...>` + L2 适配器（Lite / Full）
// 装成有具名端口的 `ch::Component`。
//
// 两几何实参（钉死）：
//   Lite 2×2 = <2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>
//   Full 4×4 = <4,4,32,4,32,4,FabricFull4x4Map,Axi4FullAdapter<32,4,32,4>>
//
// 依赖边界：interconnect/{core,proto,canonical} + interconnect/l2_err_gate + chlib；
// MUST NOT 依赖 ch-stream/** · axi4/** · cpu/** · ch-cpu/** · ch-cache/** · ch-dev/** · noc/**。
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/axi4_full/axi4_full_adapter.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/window_desc.h"
#include "interconnect/fabric/fabric_assembly.h"
#include "interconnect/fabric/mem_mapped_ports.h"
#include <array>
#include <string>

namespace ch::interconnect::fabric {

// 窗口表（与 legacy `AxiLiteDefaultMatrixMap` / `AxiDefaultInterconnectMap` 逐位一致）
struct FabricLite2x2Map {
    static constexpr RoutedWindowDesc windows[2] = {
        {0x0000'0000ull, 0x8000'0000ull, 0u},
        {0x8000'0000ull, 0x8000'0000ull, 1u},
    };
};

struct FabricFull4x4Map {
    static constexpr RoutedWindowDesc windows[4] = {
        {0x0000'0000ull, 0x4000'0000ull, 0u},
        {0x4000'0000ull, 0x4000'0000ull, 1u},
        {0x8000'0000ull, 0x4000'0000ull, 2u},
        {0xC000'0000ull, 0x4000'0000ull, 3u},
    };
};

// MemMapped profile 槽位（供 FabricAssembly 骨架消费）
template <unsigned M, unsigned S, unsigned AW, unsigned IDW, unsigned DW,
          unsigned SW, typename MapT, typename AdapterT>
struct MemMappedProfile {
    static constexpr unsigned kM = M;
    static constexpr unsigned kS = S;
    using Ports = FabricMemMappedPorts<M, S, AW, IDW, DW, SW, AdapterT>;
    using Adapter = AdapterT;
    using Map = MapT;
    using MSig = typename AdapterT::MSig;
    using SSig = typename AdapterT::SSig;
    using MasterGate = MemMappedMasterErrGate<AW, IDW, DW, SW>;
    using SlaveGate = MemMappedSlaveErrGate<AW, IDW, DW, SW>;

    static void build_core(std::array<MSig *, kM> &m, std::array<SSig *, kS> &s,
                           ch::core::ch_bool rst) {
        MemMappedCore<M, S, AW, IDW, DW, SW, MapT>::build(m, s, MapT{}, rst);
    }
};

template <unsigned M, unsigned S, unsigned AW, unsigned IDW, unsigned DW,
          unsigned SW, typename Map, typename Adapter>
class MemMappedFabric : public ch::Component {
public:
    using Profile = MemMappedProfile<M, S, AW, IDW, DW, SW, Map, Adapter>;
    using Ports = typename Profile::Ports;

    static_assert(M >= 1 && S >= 1, "fabric-geometry: M >= 1 && S >= 1");

    __io(ch::core::ch_in<ch::core::ch_bool> rst_n{"rst_n"}; Ports ports;)

    explicit MemMappedFabric(ch::Component *parent = nullptr,
                             const std::string &name = "mem_mapped_fabric")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        FabricAssembly<Profile>::assemble(io().ports,
                                          ch::core::ch_bool(io().rst_n.impl()));
    }
};

} // namespace ch::interconnect::fabric
