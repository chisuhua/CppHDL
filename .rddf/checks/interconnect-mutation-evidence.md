# interconnect-real-protocol-adapters-and-examples · 变异登记表

scope: 新层 11 协议适配器 tie/映射/复位 flush 的判别性变异证据（ADR-094 V1/V4/V5 · AC-1/AC-4/AC-5）
rule: 每条变异：投毒 → 对应捕获测试转红（rc≠0）→ 还原源码 → 重建 → 复绿（rc=0）；无效变异如实登记
evidence: 本表（逐条实测记录）+ `.rddf/checks/interconnect-adapter-field-contracts.md`

> 执行日期：2026-12-18。执行环境：worktree `interconnect-real-protocol-adapters-and-examples`（基线 `68de7fe8`）。
> 每条变异均按「改源码 → `cmake --build build --target <test>` → 运行捕获测试 → 还原 → 重建 → 复绿」闭环；
> 收尾 grep 确认无 `// MUT` / 变异残留，`git diff` 仅剩本 change 的正常改动。

| M# | 协议/范围 | 变异点（投毒） | 期望转红用例 | 实测 |
|---|---|---|---|---|
| M1 | pilot_mem | `WSkid` 去 flush：`stream_fifo(in, !rst_n)` → `stream_fifo(in, ch_bool(false))` | `pilot_mem - W skid reset flush drops buffered beat`（`test_interconnect_mem_mapped`） | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M2 | axi4_full | `WSkid` 去 flush（同上） | `axi4_full - W-before-AW skid + backpressure + reset flush` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M3 | axi4_lite | `WSkid` 去 flush（同上） | `axi4_lite - W skid reset flush drops buffered beat` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M4 | axi4_full | slave `arprot` tie `0 → 3` | 初测过滤 `slave side narrow size SlaveErr + prot tie 0` | ⚠ **GREEN-MUTANT（无效变异 · 暴露捕获测试缺口）**：该用例只断言 `awprot`；已补强 `single beat read/write + id echo + tie opcode`（断言 `arprot==0`/`awprot==0`）并把字段表该行捕获指针改指向该用例 ⇒ 重跑 **M4b** |
| M4b | axi4_full | slave `arprot` tie `0 → 3`（同 M4） | `axi4_full - single beat read/write + id echo + tie opcode` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M5 | axi4_lite | master `rd_req.len` tie `0 → 1` | `axi4_lite - single beat read/write + tie len/burst/id/last` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M6 | apb | master `rd_req.size` tie `log2SW → 0` | 初测过滤 `apb - setup/access two-phase read/write + pstrb/wstrb` | ⚠ **GREEN-MUTANT（无效变异 · 暴露捕获测试缺口）**：master canonical tie 未暴露给测试；已在 `ApbDut` 增加 `dbg_rd_size/len/burst/id` 观测口并在该用例断言 ⇒ 重跑 **M6b** |
| M6b | apb | master `rd_req.size` tie `log2SW → 0`（同 M6） | `apb - setup/access two-phase read/write + pstrb/wstrb` | **RED**（rc=1）→ 还原重建 **GREEN** ✓（修测试时顺手把 slave `wr_resp_id` 断言改为 1-bit ID 可表示值并前移采样点） |
| M7 | apb | `PSLVERR → SlaveErr` 映射错：`rd_beat_resp` 的 `kRespSlaveErr` → `kRespOkay` | `apb - shared bus serialization + response hold + PSLVERR->SlaveErr` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M8 | wishbone_classic | master `rd_req.size` tie `log2SW → 0` | 初测 `wishbone_classic - read/write ack + sel/wstrb + size/id tie` | ⚠ **GREEN-MUTANT（无效变异 · 暴露捕获测试缺口）**：canonical tie 未暴露；已在 `WbClassicDut` 增加 master/slave debug 观测口并断言 ⇒ 重跑 **M8b** |
| M8b | wishbone_classic | master `rd_req.size` tie `log2SW → 0`（同 M8） | `wishbone_classic - read/write ack + sel/wstrb + size/id tie` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M9 | wishbone_pipelined | master `rd_req.len` tie `0 → 1` | `wishbone_pipelined - read/write ack + stall backpressure` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M10 | ahb_lite | slave `hburst` tie `0 → 1` | `ahb_lite - two-phase read/write + hready wait states + hsize transfer` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M11 | avalon_mm | master `rd_req.len` tie `0 → 1` | `avalon_mm - read/write waitrequest + byteenable -> wstrb + response` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M12 | tilelink_ul | TL opcode 映射错：`TL_OP_GET = 4 → 5` | `tilelink_ul - opcode map Get/Put + a_mask + d_denied + subword` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M13 | tilelink_uh | `len_to_size` 换算错：`len=1` 的 `extra 1 → 2` | `tilelink_uh - multibeat a_size<->size+len + alignment` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M14 | tilelink_c | E 通道 canonical `opcode` tie `0 → 1` | `tilelink_c - opcode map + dst const + last gen + E tie 0` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M15 | tilelink_c | A 通道 `dst` 常量 `kADst 0 → 1` | `tilelink_c - opcode map + dst const + last gen + E tie 0` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M16 | chi | REQ `last` 生成错 `true → false` | `chi - opcode map + dst=TgtID + last gen + req/rsp/dat/snp channels` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |
| M17 | chi | REQ `dst=TgtID` 映射错 → 常量 0 | `chi - opcode map + dst=TgtID + last gen + req/rsp/dat/snp channels` | **RED**（rc=1）→ 还原重建 **GREEN** ✓ |

## 缺口收口说明（M4/M6/M8 初测 GREEN-MUTANT 的处置）

- **根因**：初版捕获测试只断言协议侧行为，隐藏的 canonical 侧 tie（slave `arprot` / master `size`/`len`/`burst`/`id` / slave `corrupt`/`last`/`id`）没有直接观测点 ⇒ 错 tie 不改协议可观测行为 ⇒ 变异恒绿。
- **处置**（同批已落，非遗留）：给相关测试 DUT 增加 `dbg_*` 观测口（仅测试侧 `__io`，不改产品 API），并在对应捕获测试断言 tie 值；覆盖：
  - `axi4_full`：slave `arprot/awprot`（M4b）· slave `rd_beat_corrupt/wr_resp_corrupt`
  - `axi4_lite`：master `opcode/size/len/burst/id` · slave `corrupt/last/id`
  - `apb`：master `size/len/burst/id/opcode` · slave `corrupt/last/id`（响应握手段）
  - `wishbone_classic`：master `size/len/burst/id` · slave `corrupt/last/id`
  - `wishbone_pipelined`：master `len/burst/id` · slave `corrupt/last`
  - `ahb_lite`：master `opcode/burst/id` · slave `corrupt/id` · slave_out `hprot`
  - `avalon_mm`：master `len/burst/id` · slave `corrupt/last`
  - `tilelink_c` / `chi`：canonical `dst` / `last` / E `opcode`（新增 debug 观测）
- **字段表同步**：`axi4_full` slave `awprot/arprot` 行的捕获测试名改为实际断言的 `single beat read/write + id echo + tie opcode`；删除 `apb` slave `rd_req.size / wr_addr.size` 的错误 tie 行（该侧 adapter 不驱动该字段，属正常 Core→slave 请求）；`apb` slave id 行改为「转接（L2 记录 canonical 请求 ID 并回显）」以匹配 `id_reg` 实际行为与断言。
- 收口后全部协议测试复跑绿（`axi4_full` 125 / `axi4_lite` 65 / `apb` 42 / `wishbone_classic` 34 / `wishbone_pipelined` 26 / `ahb_lite` 38 / `avalon_mm` 27 / `tilelink_ul` 47 / `tilelink_uh` 38 / `tilelink_c` 27 / `chi` 32 断言）。

## 判据缺口声明

- 本表覆盖「代表性错 tie + 错映射 + 去 flush」每条实测闭环；M4/M6/M8 暴露出的 **3 类隐藏 canonical tie 观测缺口已补强并重跑有效**（M4b/M6b/M8b）。
- 其余 tie 字段由同族 debug 观测口覆盖（非逐字段单独变异，但同协议同类 tie 的观察机制一致）；逐字段单独变异未穷举登记 —— 作为**已知边界**记于此。
