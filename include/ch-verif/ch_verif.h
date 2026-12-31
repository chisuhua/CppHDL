// include/ch-verif/ch_verif.h
//
// ch-verif 聚合头 —— canonical MemMapped 家族 + 边界流族（ADR-105）的测试侧激励设施
// （ADR-104 · Accepted 2026-12-30 · ADR-105 · Accepted 2026-12-31 · capability `ch-verif` / `ch-verif-stream`）。
//
// ⚠️ **本头是「example-only 头」**：库侧消费者为 0（消费者 = tests / examples）
//   ⇒ 按 `scripts/verify_example_only_headers.sh` 的三态判定，它**属违规头**
//   ⇒ **必须**登记进 `.rddf/checks/example-only-headers.tsv`（⇒ `EXPECTED` 70 → 71）。
//   ⚠️ 反之，两个子头被本聚合头 include ⇒ **有库侧消费者** ⇒ **MUST NOT 登记**
//   （登记即触发 R5「可移出登记表」必红）。
//
// ⚠️ **本库不是 synthesizable IP**：不产生硬件节点、不进 RTL 产物面。
#pragma once

#include "ch-verif/ch_verif_mem_mapped.h"
#include "ch-verif/ch_verif_scenario.h"
#include "ch-verif/ch_verif_stream.h"
