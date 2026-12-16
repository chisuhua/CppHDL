# Design — stream-interface-gap-remediation-2026-12

决策权威 = `docs/adr/ADR-091-stream-interface-gap-remediation.md`。本文件只记录实现落点、
手推模型、变异自证与验证链，不重新裁定 ADR 已定事项。

## 1. 落点总览

| 项 | 文件 | 说明 |
|---|---|---|
| payload 表示策略 | `include/chlib/stream.h` (`detail::stream_payload_traits`) | Bundle ⇒ `serialize`→`ch_uint<W>` 存储/选择→`deserialize`；非 Bundle 恒等 |
| FIFO 引擎 | `include/chlib/fifo.h` (`sync_fifo<DATA_WIDTH, ADDR_WIDTH, DEPTH, WrenT, RdenT, FlushT>`) | 任意 DEPTH（wrap = `ptr==DEPTH-1?0:ptr+1`）+ 末尾 flush 入参 |
| FIFO 包装 / 核心接口 | `include/chlib/stream.h`, `include/bundle/stream_bundle*.h` | `stream_fifo`/`stream_queue` flush 转发与接口门控；`isFree()`/`queue<DEPTH>()` 成员 |
| 仲裁单引擎 | `include/chlib/stream.h` (`stream_arbiter_engine`) + `stream_arbiter.h` | 策略 `higher_first`/`lower_first`/`round_robin`/`sequential_order` × 锁；旧三仲裁器薄封装 |
| 异步 fork | `include/chlib/stream.h` (`stream_fork`) | `consumed[i]` 寄存器方程（ADR-091 D3.6） |
| Safe-select | `include/chlib/stream.h` (`stream_mux_with_select` / `stream_demux_with_select`) | joinSel 式全同步握手；越界对称处理 |
| 事务控制 | `include/chlib/stream_transaction.h` | `stream_transaction_extender` / `stream_transaction_counter` |
| 宽度适配 | `include/chlib/stream_width_adapter.h` | `stream_width_order` + `padding`；`shl<WIDE_BITS>` + 编译期常量移位 |
| pipe 族 | `include/chlib/stream_pipeline.h` | Bundle pack/unpack；s2m 1 深度 skid buffer |
| 护栏 | `scripts/lib/stream_ready_ownership.py` | R8 扫描面 = 全部 `include/chlib/stream*.h`；纯转发识别支持模板实参；新投毒 |
| 文档/登记 | `docs/usage_guide/06-spinalhdl-comparison.md`, `.rddf/checks/chlib-naming-honesty-registry.md` | 现行 API + 工具清单 + Dispatcher 替代范式；登记 28 组件 |

## 2. 手推模型与判别性判据

- **V1**：`isFree = !valid | ready` 四组合真值；`queue<3>()` 类型 `StreamFifoResult<T,3>` 且不驱动
  `in.ready`、消费端 ready 由 `stream_queue_connect_ready` 覆盖生效。
- **V2 FIFO**：手推 `count' = flush ? 0 : count + will_write - will_read`；
  `full = (count == DEPTH)`；`will_write/read` 含 `!flush`；`stream_fifo` 接口层
  `push.ready = flush ? 0 : !full` · `pop.valid = flush ? 0 : !empty`。
  覆盖 DEPTH=1（容量 1）· 3（非 2 次幂回绕）· 5 与 flush 拍真值表。
- **V3 Bundle**：`serialize`/`deserialize` 往返逐字段断言（fifo/queue/mux/demux/fork/join/
  join_combine/arbiter/三 pipe）；`ch_reg<Bundle>` 禁止（一律 `ch_reg<storage_t>`）。
- **V4 仲裁**：
  - `lower_first`：从高到低写 `select(valid[i], i, sel)` ⇒ 低索引后写获胜（外层）；
  - `sequential_order`：`expected_reg` 初始 0；`selected_valid = valid[expected]`；
    期望口无 valid ⇒ 全 ready=0（头阻塞）；仅 `out.fire` 推进并回绕；
  - `transaction_lock`：`locked_reg`/`locked_channel_reg` 按 `grant_lock = !locked & has_valid`
    捕获，`out.fire` 释放；`round_robin` 的 `last_grant` 仅 `out.fire` 更新（D3.3）；
  - 合法矩阵：`sequential_order + no_lock` 编译期 `static_assert` 拒绝。
- **V5 异步 fork**：手工逐拍模型
  `valid_i = in.valid & !c_i` · `in.ready = AND_i(c_i | out[i].ready)` ·
  `c_i' = in.fire ? 0 : (c_i | out_fire_i)`；覆盖双输出同拍消费 / 独立消费 /
  `in.fire` 同拍清零 / 上游保持数据。
- **V6 Safe-select**：`mux`: `out.valid = sel.valid & in[sel].valid` ·
  `sel.ready = in[sel].valid & out.ready` · `in[i].ready = (i==sel) & sel.valid & out.ready`；
  `demux`: `out[sel].valid = sel.valid & in.valid` ·
  `in.ready = sel.valid & out[sel].ready` · `sel.ready = sel.valid & in.valid & out[sel].ready`；
  越界（select 不命中任何 i）⇒ valid=0 / input.ready=0 / sel.ready=0。
- **V7 事务控制**：Extender 状态表（Idle→Working(id=0..count)→done→Idle，允许 1 拍气泡）；
  Counter（trigger 捕获 count，target 递增，`last=(counter>=captured)&working`，
  `done=last&target`，`available=!working|done`，覆盖 count=0）。
- **V8 WidthAdapter**：`RATIO=ceil(Wide/Narrow)`；narrow→wide 第 k 字放
  `LOWER_FIRST: k*NB` / `HIGHER_FIRST: (RATIO-1-k)*NB`（`shl<WIDE_BITS>` 截断高位）；
  wide→narrow 切片同方向；padding=false 非整数倍 `static_assert`；
  大位宽（512/8，最大移位 504>255）用 `compute_bit_width` 移位宽无溢出。
- **V9 Join**：`input[i].ready = output.ready & AND_{j≠i} valid[j]`；
  `join_combine` 打包拼接（输入顺序 = 低位到高位）后 `deserialize<OutBundle>`。
- **V10 s2m skid**：状态 `(ready_reg, skid_valid, skid_payload)`：
  `in_ready = ready_reg & !skid_valid`；`capture = in.valid & in_ready & !out.ready`；
  `out.valid = skid_valid | (in.valid & in_ready)`；skid 被 `out.ready` 消费后释放。
  `tests/chlib/test_stream_pipeline_dual.cpp` 的 kS2M 表按此模型迁移（c5 输出保持 0xB2）。

## 3. 变异自证（已实测 · 还原后全量重建再判绿）

| # | 变异 | 期望转红判据 | 实测 |
|---|---|---|---|
| M1 | s2m skid `capture = false`（禁 skid） | `test_stream_pipeline_dual`（s2m tag） | 2 failed / 22 assertions（两半各红）✓ 还原复绿 |
| M2 | join `ready` 去掉 `AND_{j≠i} valid` | `test_stream_gap`（v9 join） | 1 failed ✓ 还原复绿 |
| M3 | round_robin `last_grant` 改回按 `selected_valid` 更新（旧 stall 振荡） | `test_stream_arbiter_dual`（round_robin tag） | 2 failed / 86 assertions ✓ 还原复绿 |
| M4 | Bundle `unpack` 返回全 0 位串（字段读 0，类 `ch_reg<Bundle>` 失效） | `test_stream_gap`（v3 bundle） | 4 failed ✓ 还原复绿 |
| M5 | 关闭 width adapter padding=false `static_assert` | `ctest -R non_integer_n2w`（编译拒收负例） | compile unexpectedly succeeded ⇒ Failed ✓ 还原复绿 |
| M6 | async fork 去掉 `in.fire` 清 `consumed` 分支 | `test_stream_gap`（v5 fork） | 1 failed ✓ 还原复绿 |

（每次还原后均 `cmake --build` 重建对应 target 再跑一次绿。）

## 4. 护栏与 spec 联动

- `verify_stream_ready_ownership.sh --self-test`：投毒清单 15 → 16，新增
  `transaction-drive-operator-assign`（`stream_transaction.h` 上游驱动改 `operator=`），
  自检发现面覆盖扩面后的 `stream*.h`（含 `stream_width_adapter.h` / `stream_transaction.h`）。
  R13 增补 join_combine 驱动链断言（`join_combine_drive_ready` → `join_combine_ready_one`
  → `drive_master_ready`）。
- 命名诚实性登记：+10 新组件登记 + 5 行语义订正（s2m/round_robin/3 个 width adapter）。
- spec delta：`chlib-stream-semantics` MODIFIED ×2（门控公式 + DEPTH/输出时序）+
  ADDED flush Requirement；`chlib-stream-ready-ownership` MODIFIED ×1（fork 异步语义 Scenario）；
  `chlib-stream-arbitration` ADDED 参数化引擎/策略矩阵 Requirement。
- Purpose（`chlib-stream-semantics` 的 2 的幂表述 / `chlib-stream-arbitration` 的 3 仲裁器清单）：
  openspec delta 不含 Purpose ⇒ 配套 skip_specs 载体
  `stream-interface-gap-remediation-purpose-2026-12`，归档后手工写入主 spec。

## 5. 锚点与边界

- 测试锚点：CTEST_TOTAL lib 291→295（+4）· VERILATOR_E2E lib 87→88 ·
  DUAL_BACKEND_PARITY_TOTAL 75→76 · PAIRS 341→347；`product-lines.md` 同步重生成。
- 边界（V12）：无 CDC / 无 fragment 组合子 / `stream_arbiter_sequence` 仍不存在 /
  `include/axi4/stream_interconnect*` 与 stream-bus 产品线零改动 /
  `include/chlib/selector_arbiter.h` 原语保留。
