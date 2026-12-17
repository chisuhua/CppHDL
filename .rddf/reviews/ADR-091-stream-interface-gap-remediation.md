# 审稿报告 · ADR-091（stream 接口组件库补全）

- **ADR**: `docs/adr/ADR-091-stream-interface-gap-remediation.md`
- **Date**: 2026-12-16
- **审稿链**: oracle 第 1 轮 REJECT → 修订 → oracle 窄复审 APPROVE → critic 第 1 轮 REJECT → 修订 → critic 窄复审 APPROVE_WITH_CONDITIONS（mergeable: yes，0 BLOCKER）
- **最终状态**: **Accepted**（2026-12-16）

## 意图检查点（oracle 前）

- **结论**: 意图明确（问题：`chlib ch_stream<T>` 对标 SpinalHDL Stream 缺少统一缺口范围决策；范围边界：仅 chlib stream 接口组件库，不改 `stream-bus` 产品线，遵守 ADR-008/087/057/064/065），不存在 ≥2 种合理解读 ⇒ 直接进入 oracle（未触发 `question` / metis）。
- 意图陈述已随 oracle/critic 调用传入。

## oracle 第 1 轮（REJECT · 6 BLOCKER + 6 SHOULD_FIX）

| # | finding | 处置 |
|---|---|---|
| B1 | Bundle payload 未裁定表示机制且低估 `core/` 牵连（`select()` 返 `ch_uint`、`ch_reg<Bundle>` 无字段 proxy） | **已修** → D3.1：payload 概念 = `bundle_base`+`CH_BUNDLE_FIELDS_T`；chlib 局部 pack/unpack（`serialize`→`ch_uint<W>`→反序列化回填），禁 `ch_reg<Bundle>`；封闭支持清单；D2#3/V3 同步 |
| B2 | 任意深度 FIFO+flush 与 `sync_fifo`/ADR-045/R2/R4 冲突，flush 同拍语义未定义 | **已修** → D3.2：扩 `sync_fifo` 显式 DEPTH（单引擎、DEPTH=1 容量 1）；flush 落点钉死 `sync_fifo` 内；flush 真值表；R2/R4 canonical 实参保持；取代 ADR-045 §2.3（dated 记录已落 ADR-045） |
| B3 | sequentialOrder 与「无饿死」矛盾；round_robin stall 振荡 / join ready 未门控 / s2m_pipe 无 skid 被冻结 | **已修** → D3.3/D3.4：dated 缺陷订正；sequentialOrder 严格顺序（无饿死表述删除）、锁矩阵收敛；D2#19/#23/V4/V9/V10 |
| B4 | 异步 fork 正文自相矛盾 + 漏列旧拒绝测试/spec Scenario 退役 | **已修** → D3.6 方程（`consumed[i]` 复位 0、`in.fire` 清零分支）+ 旧用例/ Scenario 迁移义务；D3.2/D3.9 矛盾消除 |
| B5 | WidthAdapter 非整数倍静默截断/8 位移位溢出/默认行为表述失实 | **已修** → D3.5：默认 `padding=false` 编译期 `static_assert` 拒收（dated 安全收紧）；`padding=true` 双向位放置；编译期常量移位；单一 `order` 参数；V8 |
| B6 | safe-select 与 Extender 判据含未决项 | **已修** → D3.7 `joinSel` 全同步握手（显式排除 regSel）+ Mux/Demux 越界对称；D3.8 Idle/Working/done 状态表 + Counter 采样/`available`；V6/V7 |
| SF-1..6 | Dispatcher 上游 deprecated / `queue` 返回类型与定义位置 / R8 扫描面 / 共享回归面 / spec MODIFIED+Purpose / 仲裁单引擎 | **已处置** → D2#17 不做+文档组合范式；D2#2/D3.9/V1；D3.9 R8 扩面；范围边界/V12（AxiLiteCrossbar/EngineMS）；D3.9 spec delta+Purpose；D3.4 单引擎 |

## oracle 窄复审（只验闭合）

- **判定**: **APPROVE**
- 6 项 BLOCKER 全部 **CLOSED**；6 项 SHOULD_FIX 全部 **CLOSED**。
- 非阻断编辑性备注：`clib::` 笔误已修正为 `chlib::`；提醒 change 的 design.md 写明 `sync_fifo` 接收 flush 入参及 Stream-Mux 越界同口径（已在 D3.2/D3.7 钉死）。

## critic 第 1 轮（REJECT · 1 BLOCKER + 9 SHOULD_FIX）

| # | finding | 处置 |
|---|---|---|
| B1 | D3.2 flush 落点二义（落 `stream_fifo` 层需改 R4 且撞主 spec 写使能 Requirement，或落 `sync_fifo` 内则 R4 不用改）；spec delta 清单漏 Requirement 级 | **已修** → D3.2 钉死落点 = `sync_fifo` 内部（新增入参追加末尾，R2/R4 实参不变，写使能 Requirement 不需 MODIFIED）；接口层/内部 flush 真值表拆分 |
| SF | s2m_pipe 「0 拍直通」与 skid 冲突；sequentialOrder end-of-frame 与锁矩阵；命名诚实性登记 + arbitration Purpose；ADR-087 依据②失效；ADR-045 §2.3 取代记录；R8 发现规则；Mux 越界；width adapter wide→narrow order + 寄存输出；§3 缺备选行 | **全部已修** → D3.3 限定无冲突拍 0 拍 + ready 含 skid 占用项；D3.4 删 end-of-frame、合法矩阵 = `{lowerFirst, roundRobin}×{noLock, transactionLock}` + sequentialOrder；D3.9 命名诚实性登记 + `touched-components` + arbitration Purpose `skip_specs`；ADR-087/045 dated 记录已落两文；D3.8/3.9 `stream_` 前缀自由函数 + R8 扩面；D3.7 Mux 越界对称；D3.5 双方向 order + 寄存输出不变；§3 增仲裁实现形态/safe-select 行；行号/引用 NITS 已改 |
| NITS | 行号引用（stream.h:631-638 / :715 / literal_ext.h:19-26）、ADR-008 D2、queue 包含顺序/名字遮蔽、selector 原语不删、V12 回归面补全、spec Scenario + 护栏 R12 分列 | **已修** |

## critic 窄复审（只验闭合）

- **判定**: **APPROVE_WITH_CONDITIONS · mergeable: yes · scope_exceeded: false**
- 上一轮 1 BLOCKER + 9 SF + NITS 全部 **CLOSED**（无新 BLOCKER）。
- **残留 1 项 SHOULD_FIX（已并入正文）**：flush 语义需 capability 载体（`chlib-stream-semantics` 新增 ADDED Scenario 承载 flush 语义，限定既有 Scenario 适用范围）+ `sync_fifo` flush 实参 MUST 追加在参数列表末尾（不改变 R2/R4 位置判据）⇒ 已写入 D3.2/D3.9。

## 收口状态

- **Status**: Accepted（2026-12-16）。
- **关联 change**: `openspec/changes/archive/2026-12-16-stream-interface-gap-remediation-2026-12/`（2026-12-16 归档；+ Purpose 载体 `openspec/changes/archive/2026-12-16-stream-interface-gap-remediation-purpose-2026-12/`）。
- **AC 映射**: V1→A1 · V2→A2 · V3→A3 · V4→A4 · V5→A5 · V6→A6 · V7→A7 · V8→A8 · V9→A9 · V10→A10 · V11→A11 · V12→A12（逐条见归档 change `proposal.md` 的 Acceptance Criteria）。
- **ADR 修订联动**: `docs/adr/ADR-045-chlib-stream-semantics.md` §2.3 后追加 dated 修订记录（2 次幂约束被 ADR-091 D3.2 取代）；`docs/adr/ADR-087-stream-bus-composition.md` §3 方案 D 后追加 dated 订正（事实依据②失效，结论不变）。
- **遗留**: 无未闭 BLOCKER；1 项残留 SF 已并入 ADR 正文。
