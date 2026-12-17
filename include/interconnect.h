#pragma once
// ────────────────────────────────────────────────────────────────
// interconnect.h —— 通用可插拔互连层公共聚合头
//
// 三层分层（ADR-092 D1）：L0 ch_stream → L1 协议无关 Fabric Core → L2 协议适配器。
// 既有 `include/axi4/**` / `include/chlib/**` / `stream-bus` 保存不动。
// ────────────────────────────────────────────────────────────────
#include "interconnect/window_desc.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/proto/pilot_mem/pilot_mem_ports.h"
#include "interconnect/proto/pilot_mem/pilot_mem_adapter.h"
#include "interconnect/canonical/stream_link.h"
#include "interconnect/proto/axi4_stream/axi4_stream_ports.h"
#include "interconnect/proto/axi4_stream/axi4_stream_adapter.h"
#include "interconnect/canonical/packet_channel.h"
#include "interconnect/core/packet_channel_core.h"
#include "interconnect/proto/pilot_noc/pilot_noc_ports.h"
#include "interconnect/proto/pilot_noc/pilot_noc_adapter.h"
