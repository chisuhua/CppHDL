# stream-interface-gap-remediation-2026-12

<!-- touched-components: stream_fifo, sync_fifo, stream_arbiter_priority, stream_arbiter_round_robin, stream_arbiter_lock, stream_arbiter_engine, stream_arbiter_lower_first, stream_arbiter_sequential_order, stream_m2s_pipe, stream_s2m_pipe, stream_half_pipe, stream_narrow_to_wide, stream_wide_to_narrow, stream_width_adapter, stream_mux, stream_demux, stream_mux_with_select, stream_demux_with_select, stream_fork, stream_join, stream_join_combine, stream_transaction_extender, stream_transaction_counter -->

**ac_sharing**: full
**source_improvement**: stream-interface-gap-remediation-2026-12
**siblings**: []
**decision_authority**: ADR-091（Accepted · 2026-12-16）
**decision_ref**: `docs/adr/ADR-091-stream-interface-gap-remediation.md`

## Why

`chlib` 的 `ch_stream<T>` 与 SpinalHDL `Stream[T]` 仍存在统一范围未钉死的能力缺口
（任意深度 FIFO + flush、Bundle payload、仲裁策略 × 锁、异步 fork、safe-select 路由、
事务展长/计数、width adapter order/padding、N 路异型 join），且既有实现有若干**缺陷边缘**
（`round_robin` stall 振荡、`stream_join` ready 未门控、`s2m_pipe` 无 skid、`sync_fifo` 深度
约束/`DEPTH=1` 容量为 2、width adapter 非整数倍静默截断与 8 位移位溢出）。ADR-091 已签批
唯一缺口清单与验收判据（V1–V12），本 change 负责全量实施并收口。

## What Changes

- **V1 核心接口**：`ch_stream::isFree()` + `ch_stream::queue<DEPTH>()` 成员（委托
  `stream_fifo`，定义于 `stream_bundle_member_inlines.h`）。
- **V2 FIFO**：`sync_fifo` 显式 `DEPTH` 任意 `>=1` + 末尾可选 `flush`；`stream_fifo` /
  `stream_queue` 支持任意深度（`DEPTH=1` 容量=1）与 flush 转发/接口门控；取代 ADR-045 §2.3
  2 的幂约束。
- **V3 Bundle payload**：`chlib` 局部 pack/unpack（`serialize`→`ch_uint<W>`→`deserialize`）
  支持封清单：`stream_fifo`/`stream_queue`/`m2s`/`s2m`/`half`/`mux`/`demux`/`fork`/`join`/
  `join_combine`/`stream_arbiter_*`；禁 `ch_reg<Bundle>` 直接存储；普通 C++ struct 不支持。
- **V4 仲裁**：单一参数化引擎 `stream_arbiter_engine`（策略×锁）；`lower_first` /
  `sequential_order` 新增；`higher_first` 保留 `stream_arbiter_priority`/`lock` 逐位行为；
  `round_robin` 仅 `output.fire` 推进 `last_grant`（D3.3 dated 订正）。
- **V5 异步 fork**：`stream_fork(..., false)` 按 D3.6 方程实现（`consumed[i]` + `in.fire` 清 0）；
  dated 订正 ADR-057 D2；旧「必须抛异常」用例迁移。
- **V6 Safe-select Mux/Demux**：`stream_mux_with_select` / `stream_demux_with_select`
  （joinSel 式全同步握手；越界对称 valid=0/input.ready=0/sel.ready=0）。
- **V7 事务控制**：`stream_transaction_extender` / `stream_transaction_counter`（noDelay=false）。
- **V8 WidthAdapter**：`stream_width_order`（LOWER_FIRST/HIGHER_FIRST）+ `padding`（默认
  false 非整数倍编译期拒收）；移位用编译期常量/足够位宽；输出寄存形态不变。
- **V9 Join**：`stream_join` ready 门控订正（`output.ready & AND_{j≠i} valid[j]`）；新增
  `stream_join_combine`（N 路异构 → Bundle）。
- **V10 s2m_pipe**：补 1 深度 skid buffer（`input.ready` 含 skid 占用项）；无冲突拍 0 拍直通；
  冲突拍数据由 skid 承接；旧「无缓冲」预期迁移。
- **V11 文档/登记/护栏**：`docs/usage_guide/06-spinalhdl-comparison.md` 同步；命名诚实性登记；
  `stream_ready_ownership.py` R8 扫描面扩至全部公开 `include/chlib/stream*.h` + 新投毒自检；
  capability spec MODIFIED/ADDED delta；Purpose 走配套 skip_specs 载体；
  测试锚点同步。
- **V12 边界**：无 CDC / 无 fragment 组合子族 / 无 `stream_arbiter_sequence` 复活 /
  不改 `stream-bus` 产品线与 `include/axi4/stream_interconnect*` / 保留
  `chlib::selector_arbiter.h` 原语。

## 目标 / 非目标

**目标**：ADR-091 V1–V12 全量落地（AC A1–A12 映射见下）。
**非目标**：CDC（ADR-008 D2）· fragment lock（ADR-087 残留④⑦）· StreamDispatcher
（上游 deprecated；文档给 `stream_demux` + counter 组合范式）· `withAsyncRead`/`withBypass`/
`forFMax`/`useVec`/`initPayload`/`StreamFifoLowLatency`（暂缓/另案）· Flow 工具 ·
仿真辅助（暂缓）· `noDelay=true`。

## Capabilities

- 修改 `chlib-stream-semantics`（MODIFIED ×2 + ADDED flush Requirement）
- 修改 `chlib-stream-ready-ownership`（MODIFIED ×1：fork `synchronous=false` Scenario 替换）
- 修改 `chlib-stream-arbitration`（ADDED 参数化仲裁引擎与策略×锁矩阵 Requirement）

## Acceptance Criteria

- [ ] **A1=V1** `ch_stream::isFree()` 真值手推正确；`queue<DEPTH>()` 返回
  `StreamFifoResult<T,DEPTH>` 且与 `stream_queue<DEPTH>` 行为等价、不自动改写调用方 ready；
  `fire()`/`isStall()` 回归不变。
- [ ] **A2=V2** `sync_fifo` 显式 DEPTH 任意 `>=1`（DEPTH=1 容量=1；3/5/6 非 2 次幂）；
  flush 真值表（接口无握手/内部抑制读写/沿后清空/恢复）；R2/R4 canonical 实参保持；
  既有 2 次幂与 `StreamBuilder::queue` 回归全绿；`stream_ready_ownership` 自测绿。
- [ ] **A3=V3** D3.1 封闭清单每个组合子支持 Bundle（多字段/嵌套/ch_uint 字段）逐字段往返；
  禁止 `ch_reg<Bundle>` 直接存储；普通 C++ struct 明确不在支持面；位向量路径逐位不变。
- [ ] **A4=V4** `lowerFirst` 低索引优先；`sequentialOrder` 严格顺序/头阻塞/回绕/无
  end-of-frame；`roundRobin+transactionLock` stall 期不换人；合法矩阵
  `{lowerFirst, roundRobin}×{noLock, transactionLock}` + `sequentialOrder`；
  `stream_arbiter_sequence` 不出现；R8 扫描面扩面 + 自测投毒绿。
- [ ] **A5=V5** 异步 fork 方程逐拍手推（独立消费/全部消费后才 ready/in.fire 清零/N>=2/
  stall/reset）；旧拒绝用例迁移；同步回归不变；ADR-057 D2 dated 订正 + spec MODIFIED 落地。
- [ ] **A6=V6** Safe-select `joinSel`：select token 恰好随一笔输出 fire 消费一次；
  `out.ready=0` 不消费；`sel.valid=0` out.valid=0 且 input.ready=0；Mux/Demux 越界对称；
  普通 `ch_uint` select 既有行为不变。
- [ ] **A7=V7** Extender/Counter Idle→Working→done→Idle 状态表逐拍判据；count=0/反压/
  连续事务边界；`noDelay=true` 未引入。
- [ ] **A8=V8** `order` 双方向位放置/输出顺序手推；padding=false 非整数倍编译期拒收反例
  （CTest 负例）；padding=true 非整数倍双向规则；大位宽移位不溢出；输出寄存 +1 拍不变；
  整数倍默认路径逐位不变。
- [ ] **A9=V9** `stream_join` 错拍先到输入 ready=0、全有效逐位不变；`stream_join_combine`
  2 路异型/N 路 bundle 字段逐项；既有 `stream_combine_with` 回归不变。
- [ ] **A10=V10** s2m_pipe 无冲突拍 0 拍直通；冲突拍 skid 承接不丢；`input.ready` 含
  skid 占用项；旧「无缓冲」期望迁移；`chlib-naming-honesty-registry` s2m_pipe 行订正；
  m2s/half 回归不变。
- [ ] **A11=V11** usage guide 现行 API + 工具清单 + Dispatcher 替代范式；spec deltas 落地
  （Purpose 走 skip_specs 载体）；命名诚实性登记 + proposal `touched-components`；测试锚点同步；
  无静默 TODO/半截实现/被 skip 测试。
- [ ] **A12=V12** 不做项未被越界引入（无 CDC / fragment / `stream_arbiter_sequence`；
  未改 `stream-bus`/`include/axi4/stream_interconnect*`）；selector 原语保留；
  共享回归面（`ctest -L base` + `./run_all_ported_tests.sh` + `scripts/run_all_samples.sh`）通过。

## 验证

`tests/chlib/test_stream_gap.cpp`（裸 context · V1~V10 行为判据）·
`tests/test_stream_gap_dual.cpp`（双后端 · 6 对 DUT）·
`tests/chlib/compile_fail/` 负例 ×2（padding=false 非整数倍拒收）·
既有 `test_stream*` 迁移后全绿；护栏 `verify_stream_ready_ownership.sh --self-test` 绿；
`verify_chlib_naming_honesty.sh` 绿；全量 `ctest -L base` + 回归面绿。

## 用户可见变更

- 新增公开 API：`ch_stream::isFree()` / `queue<DEPTH>()`、arbiter 参数化引擎 +
  `lower_first`/`sequential_order`、`stream_mux_with_select` / `stream_demux_with_select`、
  `stream_join_combine`、`stream_transaction_extender` / `stream_transaction_counter`、
  width adapter `order`/`padding` 模板参、`stream_fifo`/`stream_queue` 的 flush 入参。
- 行为订正（dated）：`stream_arbiter_round_robin` stall 稳定、`stream_join` ready 门控、
  `stream_s2m_pipe` skid、`stream_fifo` 任意深度、width adapter 非整数倍编译期拒收、
  `stream_fork(false)` 真异步。
