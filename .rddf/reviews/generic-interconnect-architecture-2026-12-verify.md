# generic-interconnect-architecture-2026-12 — 手推表与验收记录

> 纪律：本文件的 W-before-AW / DECERR 拍表在实现与仿真**之前**独立推导，禁抄仿真输出。
> 实现完成后把「手推值 == 仿真观测」与变异记录追加在对应小节。

## 1. W-before-AW skid 手推表（`pilot_mem` · `W_SKID_DEPTH=1` · 默认深度 1）

场景：master 先送两个 W beat（W0/W1），写命令 C0 在第 3 拍到达；slave `wr_cmd_ready=1`,
`wr_dat_ready=1`。每拍先 `eval_combinational()` 采样，再 `tick()` 提交沿上握手。

| 拍 | master 驱动 | 组合观测（M=m0 协议端口 / S=s0 协议端口） | 沿上动作 |
|---|---|---|---|
| 1 | `wr_dat_valid=1, W0, eob=1`; `wr_cmd_valid=0` | M.`wr_dat_ready=1`（skid 空）；S.`wr_dat_valid=0`（无在途写） | W0 入 skid（满） |
| 2 | `wr_dat_valid=1, W1`（W0 保持） | M.`wr_dat_ready=0`（满 ⇒ 反压）；S.`wr_dat_valid=0`（C0 未接受） | 无握手（W1 被挡，W0 留缓冲） |
| 3 | `wr_dat_valid=1, W1`; `wr_cmd_valid=1, C0(addr 0x1000, op=1, len=0, tag=3)` | S.`wr_cmd_valid=1` 且字段=C0；M.`wr_cmd_ready=1`；M.`wr_dat_ready=0` | C0 握手 ⇒ core `wr_addr` 接受、act 置位 |
| 4 | `wr_cmd_valid=0`; 保持 `wr_dat_valid=1, W1` | S.`wr_dat_valid=1, data=W0, strobe=0xF, eob=1`（按序释放）；M.`wr_dat_ready=0`（满；同拍 push 不提前） | W0 由 core 接受（`wr_beat` 握手）；skid 空 |
| 5 | `wr_dat_valid=1, W1` | M.`wr_dat_ready=1`（空）；S.`wr_dat_valid=0` | W1 入 skid |
| 6 | `wr_dat_valid=0` | S.`wr_dat_valid=1, data=W1, eob=1` | W1 由 core 接受；skid 空 |
| 7 | slave 回 `wr_rsp_valid=1,status=0,tag=3`；M.`wr_rsp_ready=1` | M.`wr_rsp_valid=1,status=0,tag=3` | 写事务完成 ⇒ act 释放、ptr 推进 |

- 缓冲满条件：`occupancy == W_SKID_DEPTH` ⇒ 协议 `wr_dat_ready = 0`（反压 master）。
- 释放拍点：缓冲拍**仅在 `wr_addr` 被 L1 接受（act 置位）后**由 `wr_beat_ready` 按序拉取；
  释放顺序 FIFO（W0 先于 W1，不重排）。
- 变异自证：① 深度 1→0（删缓冲/恒通）⇒ 拍 2 `wr_dat_ready` 仍 1 ⇒ 表项红；
  ② 缓冲满时仍 `wr_dat_ready=1` ⇒ 拍 2 红；③ 释放提前（不等待 `wr_addr` 接受）⇒ 拍 2/3
  `S.wr_dat_valid` 非 0 红；④ 释放乱序（W1 先出）⇒ 拍 4 data 非 W0 红。

## 2. DECERR 手推表（非默认窗口映射实例 `MapOne = {0x1000..0x1FFF→s0}`）

### 2.1 读 DECERR（`addr=0x4000` 未映射 / `opcode=6` 保留）

| 拍 | master 驱动 | 组合观测 | 沿上动作 |
|---|---|---|---|
| 1 | `rd_req_valid=1, addr=0x4000, len=1, id=7` | M.`rd_req_ready=1`（error accept）；S.`rd_req_valid=0` | error read 入在途（rem=1, id=7） |
| 2 | `rd_req_valid=0`; `rd_beat_ready=1` | M.`rd_beat_valid=1, resp=DecErr(3), id=7, last=0, data=0` | beat 0 握手 ⇒ rem=0 |
| 3 | `rd_beat_ready=1` | M.`rd_beat_valid=1, resp=DecErr, id=7, last=1, data=0` | beat 1（末拍）握手 ⇒ 释放 |
| 4 | `rd_beat_ready=1` | M.`rd_beat_valid=0`；所有响应载荷=0 | —（2 拍 = `len+1`） |

### 2.2 写 DECERR（`addr=0x2000` 未映射）

| 拍 | master 驱动 | 组合观测 | 沿上动作 |
|---|---|---|---|
| 1 | `wr_addr_valid=1, addr=0x2000, len=0, id=9` | M.`wr_addr_ready=1`；S.`wr_addr_valid=0` | error write 开始收集 W（id=9） |
| 2 | `wr_addr_valid=0`; `wr_beat_valid=1, data=0x1234, last=1` | M.`wr_beat_ready=1`；S.`wr_beat_valid=0` | 收末拍 ⇒ 置保持型 `wr_resp` |
| 3 | `wr_resp_ready=0` | M.`wr_resp_valid=1, resp=DecErr, id=9` | 未握手 ⇒ 保持 |
| 4 | `wr_resp_ready=1` | M.`wr_resp_valid=1, resp=DecErr, id=9` | 握手 ⇒ 释放 |
| 5 | `wr_resp_ready=1` | M.`wr_resp_valid=0`；载荷=0 | — |

## 3. 实施后回填（实测记录）

### 3.1 手推表 vs 仿真观测

- **W-before-AW skid（§1）**：`tests/test_interconnect_mem_mapped.cpp`
  `pilot_mem - W-before-AW skid depth 1 table` 逐拍断言与 §1 表一致（拍 2 `wr_dat_ready=0` 反压、
  拍 4 `W0` 按序先出、拍 6 `W1` 后出、ID 回显）。**判定：手推 == 观测**。
- **DECERR 读（§2.1）**：`pilot_mem - DECERR read/write (unmapped + unsupported opcode)` 与
  `MemMappedCore - DECERR read len+1 beats and unsupported opcode` 观测一致（2 拍 `len+1`、
  末拍 `last=1`、`resp=DecErr`、ID/tag 回显）。
- **DECERR 写（§2.2）**：⚠️ 修正 1 拍延迟 —— `pilot_mem` 的 W beat 经 L2 skid（深度 1）后
  在**下一拍**才由 core 的 `wr_beat_ready` 取走（原表按 core 直收拍数写；实测在
  「W 入 skid」与「core 收末拍」之间多 1 拍，`tests/test_interconnect_mem_mapped.cpp` 已按
  真实 2 拍记录：入 skid → core 收 → 下一拍 `wr_rsp_valid=1`）。语义不变：写收完末拍后置
  **保持型** `wr_resp=DecErr` 至握手，ID=9 回显。

### 3.2 变异自证（实测：改坏 → 必红 → 还原 + 重建 → 复绿）

| # | 变异 | 期望转红判据 | 实测 |
|---|---|---|---|
| M1 | Core 读释放改为任一 `r_fire` 即释放（`norm_done = norm_fire & s_last` → `norm_fire`） | `MemMappedCore - multi-beat read releases only on last` | **RED**（rc=1）→ 还原重建 GREEN ✓ |
| M2 | `pilot_mem` 缺失字段 tie 改错：`rd_req.burst` tie INCR(0) → WRAP(2) | `pilot_mem - read path mapped ... + tie burst`（`s0.rd_cmd_kind == 0`） | **RED**（rc=1）→ 还原重建 GREEN ✓ |
| M3 | `pilot_noc` 丢弃 `ExtraHeader` 透传（`ch0_extra` 恒 0） | `pilot_noc - ExtraHeader sentinel under backpressure/multibeat` | **RED**（rc=2）→ 还原重建 GREEN ✓ |
| M4 | `axi4_stream` 缺省 sideband `keep` tie all-ones → 0 | `axi4_stream - pass-through ... + sideband defaults`（`dbg_keep == 0xF`） | **RED**（rc=1）→ 还原重建 GREEN ✓ |
| P1 | R8b ready 误用：`WSkid::connect_core_ready` 的 `stream_fifo_connect_ready` → `fifo.pop_stream.ready = ...`（operator=） | 静态 `stream_ready_ownership.py check`（R8b）+ 行为 `test_interconnect_mem_mapped` | 静态 **RED**（rc=1，点名 `connect_core_ready`）；行为 **RED**（rc=1）→ restore + 重建后静态/行为均 GREEN ✓ |

### 3.3 护栏自检（均已实测）

- `verify_interconnect_field_contracts.sh --self-test`：合法 fixture 过；缺 evidence / 缺必填规范字段 /
  捕获测试不存在 / 非法处置 ⇒ 各自转红 ✓。
- `verify_interconnect_protocol_isolation.sh --self-test`：注释/字符串/规范字段不误报；协议 token ⇒ 转红 ✓。
- `verify_interconnect_window_guard.sh --self-test`：共享向量双跑一致；中立侧 `window_overlap` `< → <=`
  单侧语义变异 ⇒ 必红；还原复绿 ✓。
- `verify_axi_window_overlap_guard.sh`：G5 发现根扩至 `include/axi4` + `include/interconnect`（仅计
  `axi_windows_non_overlapping(` 调用点且读 `Map::windows` 的消费者）⇒ 与接入清单一致；全绿 ✓。

### 3.4 测试与锚点（实测）

- 新 ctest：`test_interconnect_*` 共 19 个（7 单测/双后端 + 11 编译负例 + 1 正例对照）；
  其中 `test_interconnect_dual`（3 pair）与 `test_interconnect_wide`（1 pair + emit/lint）带 `verilator_e2e`。
- 锚点复算：`CTEST_TOTAL` lib 297→316 · `VERILATOR_E2E_TOTAL` lib 89→91 ·
  `DUAL_BACKEND_PARITY_TOTAL` 77→79 · `PAIRS` 357→361 · `tests/test_*.cpp` 176→183 · non-perf 302→321。

## 4. 补缺与基线记录（2026-12-18 · builder 复核）

- **A4 基线 SHA 补记**：change 开工时 `main` HEAD = `2fbc73e63e272deb27b404a8eaa3ed5f9a30f971`
  （立项 commit `791c362f` 的父提交）。复核命令：
  `git diff --stat 2fbc73e6..HEAD -- include/chlib include/core include/bundle include/axi4 src examples/stream-*`
  ⇒ 空（既有回归零变化；归档 change 文档保持历史原样，基线记录落本验收记录）。
- **A2a 补测**（`tests/test_interconnect_mem_mapped.cpp`）：
  1. `pilot_mem - narrow transfer size + non-default wstrb pass-through`：读 `size=1`、写 `size=0` +
   非默认 `strobe=0x3` 经 W skid 逐字段透传；
  2. `pilot_mem - W-before-AW skid depth 2 (configurable) full backpressure + order`：
   `WSkid<2>` 满前 `wr_dat_ready=1`、满时反压、AW 接受后 W0→W1 按序释放、strobe 保持；
  3. `MemMappedCore - mid-stream backpressure holds payload and blocks other master`：
   两 master 争用同 slave 时多拍读中途反压（beat0/末拍各停一拍）——payload/select 保持、
   握手不提前、m1 全程被 per-slave 串行门挡、完成后指针推进到 m1。
- **A2d 补测**（`tests/test_interconnect_wide.cpp`）：内部恰 64 位 bundle
  `MemMappedRdBeat<55, 4>`（55+3+1+4+1=64）静态宽度断言（补齐 `<64 / =64 / >64` 三档）。
- **A5/A8 机械判据**（`scripts/lib/interconnect_protocol_isolation.py`）：
  增 `R2b` L1 禁止项词表（`state_machine` / `coherence` / `routing` / `path_calc` / `adaptive` /
  `vc_alloc` / `credit` / `qos` / `multihop` / `flit` …）与 `R3`（L1 源文件白名单 +
  未实施协议占位目录拒收）；`--self-test` 增投毒（禁止项必红、占位目录必红）与还原复绿。
- **台账修正**：`.rddf/improvements/generic-interconnect-architecture.md` 的 `evidence: measured`
  （非法值）→ `evidence: test:tests/test_interconnect_core.cpp`，`状态: approved` → `implemented`；
  `verify_ledger_evidence.sh` 相关失败项消除（剩余 1 项为无关的 `stream-interface-gap-remediation-2026-12`）。
- **实测（2026-12-18）**：`verify_interconnect_protocol_isolation.sh --self-test` PASS（5 项）；
  `--check` PASS；`ctest -R 'test_interconnect_(core|mem_mapped|wide)'` 3/3 PASS。
