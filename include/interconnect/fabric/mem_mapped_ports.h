#pragma once
// ────────────────────────────────────────────────────────────────
// fabric/mem_mapped_ports.h —— MemMapped fabric 端口结构体
//
// `FabricMemMappedPorts<M,S,AW,IDW,DW,SW,Adapter>`：
//   · master 侧 `m{i}_*`（i ∈ [0,M)）· slave 侧 `s{j}_*`（j ∈ [0,S)）
//   · 端口字段集来自 `Adapter::MP` / `Adapter::SP`（由 L2 协议适配器提供）
//   · 纯 `__io` 成员：无逻辑、无状态；根级 `rst_n` 由宿主 `__io` 声明
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "core/bool.h"
#include "core/io.h"
#include <cstddef>
#include <string>
#include <tuple>
#include <utility>

namespace ch::interconnect::fabric {

template <unsigned I, typename MP>
struct FabricMasterPortSlot {
    MP p;
    FabricMasterPortSlot() : p("m" + std::to_string(I) + "_") {}
};

template <unsigned J, typename SP>
struct FabricSlavePortSlot {
    SP p;
    FabricSlavePortSlot() : p("s" + std::to_string(J) + "_") {}
};

template <typename MP, typename Seq>
struct FabricMasterPortsPack;

template <typename MP, std::size_t... Is>
struct FabricMasterPortsPack<MP, std::index_sequence<Is...>> {
    std::tuple<FabricMasterPortSlot<static_cast<unsigned>(Is), MP>...> masters;
};

template <typename SP, typename Seq>
struct FabricSlavePortsPack;

template <typename SP, std::size_t... Js>
struct FabricSlavePortsPack<SP, std::index_sequence<Js...>> {
    std::tuple<FabricSlavePortSlot<static_cast<unsigned>(Js), SP>...> slaves;
};

// 端口结构体：成员端口在构造时按 `m{i}_` / `s{j}_` 前缀注册为平铺具名端口。
template <unsigned M, unsigned S, unsigned AW, unsigned IDW, unsigned DW,
          unsigned SW, typename Adapter>
struct FabricMemMappedPorts
    : FabricMasterPortsPack<typename Adapter::MP, std::make_index_sequence<M>>,
      FabricSlavePortsPack<typename Adapter::SP, std::make_index_sequence<S>> {
    using MasterPack =
        FabricMasterPortsPack<typename Adapter::MP, std::make_index_sequence<M>>;
    using SlavePack =
        FabricSlavePortsPack<typename Adapter::SP, std::make_index_sequence<S>>;
    using MP = typename Adapter::MP;
    using SP = typename Adapter::SP;

    template <unsigned I>
    MP &master() {
        return std::get<I>(static_cast<MasterPack &>(*this).masters).p;
    }
    template <unsigned J>
    SP &slave() {
        return std::get<J>(static_cast<SlavePack &>(*this).slaves).p;
    }
};

} // namespace ch::interconnect::fabric
