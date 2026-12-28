# ADR-097 审稿报告

- ADR: `docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`
- 日期: 2026-12-20
- 角色: architect（build agent 主会话）

## 意图检查点（oracle 调用前）

- 用户请求：分析 `include/ch-cpu` 是否可像 `include/cpu/{pipeline,riscv}` 那样拆分；随后选定 **Option B
  「指令集无关可复用微架构」**，并明确四项边界：① 先出设计契约再实施；② 保持现有 `ChCpu*` 公开头与 API 兼容；
  ③ ISA 接口化 + 仅 RV32I 适配器（不新增第二 ISA）；④ 先落 ADR/openspec change 再实施，且 **不动 ADR-096 正文**。
- 意图陈述（写进 oracle 输入）：要解决的问题（`include/ch-cpu` 14 个根头混放 ISA 语义与微架构结构，需显式
  ISA 契约使 `core/` 可复用）+ 范围边界（仅 `include/ch-cpu` 内部重构 + 旧路径转发兼容；保护面零 diff；
  行为/拍数零变化；无新增 ctest target/锚点；不新增功能/第二 ISA；审查域 `其他审查`）。
- 歧义/隐藏意图：均由用户以选项裁决给定（保持兼容 / 仅 RV32I / 先契约后实施）；无需 metis 推断。

## oracle（第 1 轮）

- **第 1 轮**：**REJECT**（判定原文：`判定: REJECT`；审查域=其他审查）—— 方向（Option B）正确，但草案不可签批，
  5 项 BLOCKER（B1–B5）+ 建议（S1–S4 / N1–N3）：

| ID | 摘要 | 处置 |
|---|---|---|
| B1 | **判据自指**：D2 把 `kPcReset`/`kCauseW` 定义为 core traits，但 D1/V1/V5/spec 又禁 core 出现 `kPcReset`/`kCause*`；`\bkPcReset\b` 同时命中 `Isa::kPcReset`；`static_assert` 文案含 `RV32I` 会被剥注释扫描命中 | **已修**：区分「允许 `Isa` 契约成员（`Isa::kPcReset`/`Isa::kCauseW`/`trap_cause`）与 `ChCpuChannelProfile::kOp*`」vs「禁止 RV32I 专有标识/全局常量定义（`Rv32i*`/`rv32i_*`、`ChCpuDecoder/Alu/Csr`、`kAlu*`、`kCsr*`、`kCauseIllegal/Breakpoint/EcallM`、`kMtvecReset*`、`kToHostAddr`、`kMstatusReset`、全局常量定义 `kPcReset`/`kChCpuOp*`）」+ 正反例；`core/channel_profile.h` 只定义 profile struct 静态成员，旧根头 re-export 全局 `kChCpuOp*`；`core/**` `static_assert` 文案去 `RV32I`（token 保留）；机判载体落 `verify_ch_cpu_no_cpu_dep.sh` 新增 C4（含正反例 `--self-test` 投毒） |
| B2 | **hazard 单 valid 塌缩**：MEM 侧 GPR RAW 靠 `haz_token_pending = v & (phase!=0)`，CSR RAW 靠 `haz_token_valid = v`；契约只留一个 valid ⇒ 接 pending 打断 CSR RAW / 接 valid 多停 1 拍 | **已修**：`ChHazardT` 拆 `mem_pending`（仅门控 GPR RAW）与 `mem_key_valid`（仅门控依赖键 RAW）；Core 接线 `mem_pending ← haz_token_pending`、`mem_key_valid ← haz_token_valid & haz_token_key_valid`；ID/EX 用 valid 门控；`ChCpuHazard` 门面映射 `mem_csr→mem_key_valid`、`mem_pending→mem_pending` |
| B3 | **WB/ExceptionUnit/MEM 响应逐拍方程未钉死**：`busy` 组合依赖 `trap_start` 会成 `in.ready` 组合环；`trap_redirect` 寄存会晚 1 拍；`wb_decode` 无 `valid/ready` 入口易在气泡/忙拍误写回/误增 `minstret`；`mem_rsp_update` 缺 `is_load` 来源 | **已修**：design §2.4 钉死 `ExceptionUnit` 方程（`busy = in_trap_wr_mcause` 纯寄存器、`trap_redirect = trap_start` 0 拍组合、`trap_target = trap_vec`、`tr_we/tr_waddr/tr_wdata` 合成 + next-state）；design §2.5 WB 方程（`in.ready = !busy & !is_freeze`、`consume = in.valid & in.ready`、`normal = consume & !is_trap` 门控 `rf_we/sys_we/commit`；`wb_decode` 纯 payload 解码）；`MemReq` 增 `is_load`，`mem_rsp_update(cur, rdata, err, is_load)` 取寄存值，不改 `MemWbPayload` 字段/位宽 |
| B4 | **批 1/批 2 依赖倒置**：批 1 就要用 `Ch*T<Isa>`/`ChCpu*` 别名，但 `isa_contract.h` 与 `Rv32iIsa` 排在批 2 | **已修**：批 1 前移 `core/isa_contract.h`（traits/契约结构体/`IfIdPayloadT<Isa>`/编译期检查）+ `riscv/rv32i_isa.h` 的 traits、`riscv/rv32i_payloads.h`、`make_if_id`；批 2 补其余 hook/组件；每批独立全量构建 + 跑绿既有回归 |
| B5 | **输入端口登记表冲突**：旧类改模板别名触发 `input_port_registry.py` R1/R2（`header_of` 只认 `class/struct <Name>`）与 R3（新增 `*T` 行在未改测试里不出现实例化） | **已修**：方案 a —— 扩展 `input_port_registry.py` 别名识别覆盖 **R1/R2/R3 三处**（`header_of`/`port_owners` + `instantiation_names`/`instantiates`），配 `check`/`self-test` 正反例投毒；登记表保留 10 个旧名 + 新增新 `*T`/`Rv32iSystemState`/`Rv32iExceptionUnit`；提示 `verify_input_port_additions.sh` PR 列出项 |

建议项（均已吸收）：
- **S1**：登记微架构族前提（顺序单发射 5 级、EX 同拍解析无延迟槽、GPR 同拍写透、单拍 D 腿 `DW==kXlen`/`SW==kDataBytes`、单 `trap_vec` 无中断）+ trait 下界（`kSysAddrW`/`kSysDataW`/`kCauseW`/`kHazardKeyW >=1`）+ null `SystemState`/`ExceptionUnit` tie-off 约定。
- **S2**：兼容符号全清单（4 payload 类型字段序/总宽、`ChCpuDecoderInst`/`ChCpuAluInst`、`chcpu_opcode_supported`、`ChCpu{Addr,Data,Rsp}Fields`、`kChCpuDstWidth`、`ch_cpu_size_log2`、`ChCpu*Guard`、mem_map 全部常量、默认实例名）+ `typeid(*this).name()` / 层次化模块名后果。
- **S3**：V4 拍数基线（官方 40 镜像 `cycles`/`retired` 重构前后逐值相等 + runtime-budget 无回退）；V2 门面单源结构证据；V6 补 `verify_address_map_single_truth.sh`（注明人工改 `address-map-sites.tsv` 防旧转发头假绿）+ `verify_interconnect_field_contracts.sh` + `verify_interconnect_protocol_isolation.sh` + 改动护栏 `--self-test`。
- **S4**：归档后手工写 `ch-cpu-isa-contract` 的 `## Purpose` + 非 strict `openspec validate --specs` + `verify_openspec_purpose.sh`；关闭/改写 `include/ch-cpu/AGENTS.md` 的「`ChCpuException` 未独立成组件」缺口（对应 `Rv32iExceptionUnit` ↔ ADR-096 D3）。
- **N1**：`design.md §3.4` 引用改为 `§2.4`。
- **N2**：`riscv/rv32i_payloads.h` 定稿；契约结构体模板化 `template <typename Isa>`。
- **N3**：`ChCpuPc` 仅 mux+步进、分支/JAL/JALR 目标解析在 `ChExStage` 的注记与批 3 订正（含旧 `AGENTS.md` 表述修正）。

## 修订后增量复核（oracle 第 2 轮）

- **第 2 轮**（只验 B1–B5 闭合 + S/N 吸收）：**判定: APPROVE**（审查域=其他审查；继承第 1 轮）。
  - B1–B5 全部闭合；S1–S4 / N1–N3 已吸收；未引入新范围 finding；可进入 critic 审稿。
  - 核对：`git status --short` 仍只有 ADR-097 + change 目录两处文档新增，零代码改动、ADR-096 正文零改动。

## critic（arch · plan 档 · 第 1 轮）

- **第 1 轮**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes`、`scope_exceeded: false`；无 BLOCKER；
  profile: mixed —— arch: `docs/adr/ADR-097-*.md`；plan: `openspec/changes/ch-cpu-isa-independent-core-2026-12/{proposal,design,tasks,specs}`）。
  - 核对通过：与 ADR-096 D1/D2/D4/D5/D7 等无冲突；`ch-cpu-isa-contract` 用 ADDED delta 合适
    （`rv32i-canonical-home` 现有 ch-cpu 条款仍被 `include/ch-cpu/**` 子目录满足，无需 MODIFIED）；
    `verify_ch_cpu_no_cpu_dep.sh` 递归扫描与文件名定稿无冲突；兼容符号清单经全量消费符号核对完整；
    选项表/后果章/回滚/微架构族前提/Draft 门控完整，无伪决策。
  - SHOULD_FIX（2 条，已修入草案）：
    1. **SF-1**：`input_port_registry.py` 别名识别范围不足 —— 新增 `*T` 登记行会撞 R3（受保护测试只实例化旧名，
       测试不可改/不新增用例）⇒ 已扩为覆盖 **R1/R2/R3 三处**（`header_of`/`port_owners` +
       `instantiation_names`/`instantiates` 按仓内 `using` 别名索引解析），并统一 design/tasks/proposal 措辞；
       批 3 先跑 `python3 scripts/lib/input_port_registry.py check`/`self-test` 再跑两个输入端口护栏。
    2. **SF-2**：`design.md` `in_trap_wr_mcause.next` 方程形式与 `trap_cause_r.next` 不一致（写成 `select(rst_n ? ...)`
       二义）⇒ 已统一为 `select(!rst_n, ch_bool(false), select(trap_start, ch_bool(true), ...))` 形式。
  - NIT（1 条，已修入草案）：
    1. **NIT-1**：全局 `kChCpuOp*` 迁移后唯一定义点未钉 ⇒ 已钉为旧根头 `include/ch-cpu/ch_cpu_mem_map.h`
       （`inline constexpr ... = ChCpuChannelProfile::kOp*`），其余转发头 include 它、不得各自定义。
  - 验证建议（已并入 tasks/design/proposal/spec）：`core/` 无 RV32I 判据作为独立 `--self-test` 投毒落
    `verify_ch_cpu_no_cpu_dep.sh` C4；批 3 先单跑 `input_port_registry.py check`；批 1 前留存 40 镜像
    `cycles`/`retired`、`test_ch_cpu`、`tb_ch_riscv_mini` 的 `RESULT: checks=N` 基线。
  - 无 BLOCKER ⇒ 按评审规则不触发第 2 轮 critic 复审（预算 critic 1/2 轮已用）；SHOULD_FIX/NIT 已修入草案。

## 收口

- 四要素：元数据 / 选项对比表（≥3 行）/ 独立「后果 / 代价」章 / Verification（前瞻可勾选 V1–V6）齐。
- 双审完成：oracle（第 1 轮 REJECT → 修订 → 第 2 轮增量 APPROVE）+ critic（第 1 轮 APPROVE_WITH_CONDITIONS，
  无 BLOCKER；2 SHOULD_FIX + 1 NIT 已逐条修入草案）。
- Status：Draft → **Accepted**（2026-12-20 用户签批）。
- 关联 change：`openspec/changes/ch-cpu-isa-independent-core-2026-12/`（草稿；A1–A6 ↔ V1–V6 映射已回填；
  待批 1–3 实施、verifier 验收与归档）。
- 与既有 ADR：不修改 ADR-096 正文；不改 `include/cpu/**` 等保护面。
- 后续实施门禁：批 1 前按 `tasks.md` Task 0 留存当前 HEAD 拍数基线；实施按 Task 1 → 2 → 3，行为零变化。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：6 条 checkbox 收口 + AC 映射字段行。
