# interconnect-real-protocol-adapters-and-examples · P2.5 架构面 critic 审稿记录（第 1 轮 / 预算 2 轮）

- 日期：2026-12-19
- 审查者：critic（subagent · session `ses_d74b0d5acffexyAFqTpUPqReNw`）
- 审查对象：worktree `.rddf/wt/interconnect-real-protocol-adapters-and-examples` · 基线 `e357156a` → HEAD `0fde92aa`（104 files / +13919 −77）
- `review_profile`: `plan, build, arch`
- 结论：**APPROVE_WITH_CONDITIONS** · `mergeable: yes` · `scope_exceeded: false`
- BLOCKERS：**无**

## 1. 必须修复（BLOCKERS）

无。critic 逐项核对 arch/plan/build 三档：
- G1 opcode 四张表与 `chi_adapter.h:35-46` 逐值一致；表外闭集拒收正反向门控在位；`dst=TgtID`、`DST_W=7/4`、TL-C E tie 0 落位。
- D1 AMBA 端口面（8 位 len / 3 位 prot / 无 wid）、G3 窄传适用域、G4 三条防死锁不变量（`l2_err_gate.h`）逐条可定位；无一致性引擎/路由/credit 越界；保护路径零 diff 已验证。
- spec delta 两个 MODIFIED Requirement 可验收；AC-1..AC-11 与 ADR V1–V7 映射齐全；登记表/CI/guard-reachability 一致。
- `WSkid(MP&, ch_bool)` 必填无默认值；M1–M3 去 flush 变异红；R3/R4/R5 派生与四形态投毒就位。

## 2. 应该修复（SHOULD_FIX）——已记录，按规则不阻断合并（无 BLOCKER ⇒ 不复审）

| # | 档 | 内容 | 处置 |
|---|---|---|---|
| SF-1 | build + plan 交叉 | `.rddf/checks/interconnect-mutation-evidence.md:52` 声明「逐字段变异未穷举」，而 spec delta / ADR-094 D3 写「错 tie 变异 MUST 转红（禁止抽样）」存在二义；M4/M6/M8 三次 GREEN-MUTANT 证明「同族机制恒红」推断不可靠。收口路径三选一：① 补齐剩余 tie 逐字段变异并登记；② R3 增「tie 行 MUST 断言该字段值（dbg 观测口）」机判穷举；③ ADR/spec dated 订正「禁止抽样」确切口径 | **记录（不改本批代码）**；作为归档前/后续治理项挂 backlog，由用户/后续 change 选择路径。当前证据与缺口已如实登记，非静默遗漏 |
| SF-2 | arch | G1 表外 opcode 应答形态钉死「`CHERROR` + 拉低 ready，或丢弃并置 **sticky** 错误观测口」；实现为「丢弃 + **拍级** err 返回 + ready 强拉高消费坏包」，弱于 sticky | **记录（不改本批代码）**；需 architect 做 ADR dated 订正或后续 change 补 sticky 寄存（builder 不单方面改已签批 ADR 决策） |
| SF-3 | plan | `proposal.md:104-105` Capabilities 两行句子截断（以「/」结尾） | **记录**；归档前补全或删除断行残留（建议 planner/architect 侧或后续文档修） |

## 3. NITS（记录）

- `tasks.md` 仅 6 行、无逐 task verify 命令；判据由 AC + 护栏/变异证据承载，可接受。
- AC-3 基线 `68de7fe8` 与本次审稿基线 `e357156a` 混用：**已复核** `git diff --stat 68de7fe8..HEAD -- <保护路径>` 为空（`68de7fe8..e357156a` 在保护路径上无提交，仅 docs/planner 提交）⇒ AC-3 成立。
- CHI 表外 opcode 时 ready 强拉高「坏包被静默吞掉」语义建议在字段表「错处置后果」列补记；已记录，不阻断。
- 验证建议复核：`ctest -R "^test_interconnect"` 44/44 通过（在补齐缺失的 4 个 target 重建后复跑，44 条全绿，含 dual 11 新 pair/wide/compile_fail）；两个护栏 `--self-test` 已 PASS；全量重建受 `verilator` submodule 构建环境阻塞（与本次改动无关），已通过显式构建全部相关 target 复跑。

## 4. 已排除的替代方案

无需要重裁的决策；未发现需新 ADR 的取舍点。

## 5. 下一步

3 条 SF 记入记录后即可进入 verifier 阶段（本 change 的 P2.5 架构面 critic 预算已用 1/2 轮；无 BLOCKER 不复审）。
