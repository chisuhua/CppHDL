# 审稿记录 —— ADR-103（窗口路由描述符 `RoutedWindowDesc` + `kErr` + `N≠S`）及连带 ADR-094 §8 / ADR-101 §7

> **状态**：三份文档（ADR-103 全文 · ADR-094 §8 G6 addendum · ADR-101 §7 D4 addendum）均已完成 oracle（5 轮至 APPROVE）+ critic（arch 档第 1 轮 `APPROVE_WITH_CONDITIONS` · 0 BLOCKER）并**经用户 2026-12-29 签批 → Status: Accepted**。
> **批次**：`fabric-window-target-2026-12` + `axilite-matrix-removal-2026-12` 的架构裁决（architect 主会话 · 2026-12-29）。
> **审稿顺序**：oracle 先行 → critic 后行（arch 档 7 字段上下文）。

## oracle 第 1 轮（2026-12-29 · 首审）

- **判定**：`REJECT`（R1–R7 / B1–B6 必改）
- **关键 finding**：
  - R1：`RoutedWindowDesc` 若为聚合体，省略 target 会被静默补 0（静默路由到 s0）⇒ 须非聚合三参 ctor + 编译期断言
  - R2：存量路由 map 全量清单（实测 26 文件 / 28 个 map）+ `ch_cache_config.h:123` + `std::array` 重载泛型化
  - R3：`generic-interconnect-contract` spec delta · 公开面登记 · 判别性（非恒等 + `kErr`）测试
  - R4：ADR-092 D3 ⑧ / 主题文档 Draft 生效条件 + ADR-101 D4 第 4 行须真落 §2.4 表体
  - R5：ADR-094 §8 下游窗口须明示用户豁免（不冒称自然届满）+ 移除前公告前置
  - R6：取代句清单 / spec 维护者 MUST / G12 台账 / Δ 锚点 / 探针 / 护栏清单
  - R7：类 3 门径（先另立 ADR 再独立 change）· golden 防漂移 · 片 2 端口差异
- **处置**：逐条修订（ADR-103 重写 218 行；ADR-094 §8 重写；ADR-101 §2.4 落表；ADR-092/主题文档/README 同步）。

## oracle 第 2 轮（2026-12-29 · 增量复审，只验闭合）

- **判定**：`REJECT`（F1–F4）
- **R1 / R2 / R5**：**闭合**（含 `FabricLitePartialMap`、`ChRiscvSocWinMap` 等清单逐一核对无误）
- **F1**：生效时点三方冲突（ADR 签批日 vs 代码/主 spec 落地）· V6 反向要求落地后仍 `N==S` · ADR-101 §2.4 越界改既有句且回滚不完整
- **F2**：ADR-101 V13 端口类型不存在（`Axi4LitePorts`）/ prot 方向写反 / 漏 `soc_product_face.h`（CI ④″）与 full-soc 期望载体
- **F3**：`## Purpose` 段两处（`:15`、`:48-50`）塞进不会合并的 delta；MODIFIED 完整重述缺 Scenario；失效现状句宜删不宜留批注
- **F4**：V12 枚举与取代范围不一致 · golden 防漂移剥注释单侧不对称 · G12 漏残留⑯ · V8/V10 未钉历史时点
- **处置**：逐条修订（生效时点统一为「签批且实施 change 合并落地」；V13 改写；spec delta 拆 A/B 通道；V12/V15/G12 修）。

## oracle 第 3 轮（2026-12-29 · 闭合复审 · 用户明确批准第 3 轮）

- **判定**：`REJECT`（N1–N5；F2 核心已闭合，F1/F4 部分闭合，F3 未闭合）
- **N1（阻断）**：主 spec 第二条 Requirement `规范字段编码、适配器契约与能力不足 MUST 编译期 fail-closed`（`:67-109`）的 Scenario `能力不足的配置编译失败`（`:86-91`）仍要求 `` `N!=S` `` 负例编译失败 ⇒ ADR-103 须增第二条 MODIFIED Requirement（完整重述 4 个 Scenario，`:88` 的 `N!=S` 换为「非法路由窗口 target」）
- **N2**：落地翻转须替换两处正文 `N==S` 句子（主题文档 `:96`、ADR-092 `:141`），不能只删注记；回滚须同批 revert spec delta 与文档翻转
- **N3**：ADR-094 §8.4 回滚漏删 §7.3 V8–V10 时点注记；ADR-101 回滚未点名元数据 5 行
- **N4**：V12 四项枚举错位；V13「移除 change 启动前」与 8.2.3「第 0 批」互斥
- **N5**：残留⑯ `:57-59` 三行/两处「3 组件」；`axi-interconnect-routing:70` 跨 `:70-71`；`见 8.2.3` 指错节
- **处置**：逐条修订（见下「第 3 轮后修订」）。

## 第 3 轮后修订（2026-12-29）

- **ADR-103**：D3 spec delta 改为**两条** MODIFIED Requirement（共 7 个 Scenario 标题；`N==S`/`N!=S` 旧义务与 `interconnect-window-n-ne-s` token 归档后 0 命中）；D3/V6 落地翻转三步写实（主题文档 `:96` 正文句替换 + 删预告块；ADR-092 `:141` 正文句替换 + 删 dated 注记）；回滚补 revert spec delta；V1/V4 点名 `test_interconnect_scaffold` 与全量构建 + `ctest -LE perf`。
- **ADR-094**：§8 取代范围注明仅 V8–V10 上方加 Draft 注记；8.2.1 第 4 项改指 G6-D2b；§8.4 回滚补删 V8–V10 时点注记；`:70-71` 整句删；G12/V14 残留⑯ 扩为 `:57-59` 三行 + 两处「3 组件」→「2 组件」；V12 改 4 内容项 + 单列指针核；V13 与 8.2.3 同口径（任何物理移除改动开始前）。
- **ADR-101**：回滚补「还原 5 行元数据至 HEAD 原文」；V13 写全两侧动作（常量 tie 0 · `MemMappedFabric<2,6/2,7,...>`）、`examples-rtl-sim-targets.tsv:80-82`、`soc-rtl-expectations.md:279`、判据扩为 `verify_examples_rtl_sim.sh` 全表绿 + module 名集核对；`examples/*/AGENTS.md` 改为注明 `examples/riscv-soc/AGENTS.md:60` 为历史叙事保留不改。
- 本地自检：`bash scripts/verify_docs_links.sh` PASS；`git diff --numstat -- openspec include tests src examples scripts` 为空（零实现改动）。

## oracle 第 4 轮（2026-12-29 · 闭合复审 · 用户明确批准第 4 轮）

- **判定**：`REJECT`（唯一阻断 = 1 行回滚坐标）
- **已闭合**：N1（两条 MODIFIED Requirement / 7 Scenario / `:88` 换「非法路由窗口 target」）· N2（落地三步 + 回滚 revert）· N3（§7.3 V8–V10 注记纳入回滚；ADR-101 5 行元数据还原）· N5（`:57-59` 三行 · `:70-71` 整句 · G6-D2b 指节）。
- **N4 剩余阻断**：§8.4 第 ④ 处回滚坐标写「末段清单上方」，实际注记在末段清单**下方** `:341-343` ⇒ 按字面回滚会遗留指向已删 §8 的注记。
- **非阻断精度**：ADR-103 主题文档正文坐标 `:96` 实为 `:97`；「按 D3 ③ 步」易误读；`§7.1 其余条款（… V8–V11）` 归类措辞；V13 括号列 4 指针漏 G6-D2b；两份 ADR 文件尾多余空行（`git diff --check` 报 2 处）。
- **处置（第 4 轮后）**：§8.4 第 ④ 坐标改为 `:341-343`；ADR-103 `:96`→`:97`、「按 D3 的三步」；ADR-094 归类措辞修正 + V13 补 G6-D2b 指针；删两份 ADR 文件尾空行；`git diff --check` 清、`verify_docs_links.sh` PASS、实现代码零改动。
- **约束复核**：ADR-094 §7.1 四行就绪矩阵表体 · ADR-101 D4 既有 3 行 · `:122-123` 原句逐字未动；`openspec/**`/`include/**`/`tests/**`/`src/**`/`examples/**`/`scripts/**` 零 diff。

## critic（arch 档）

待执行（7 字段上下文 · `review_profile: arch, plan`）。

## 用户签批

**2026-12-29 用户签批** —— 三份文档均转 **Status: Accepted**（ADR-103 · ADR-094 §8 · ADR-101 §7）；签批内容含 ADR-094 §8 两个子决策（逐符号就绪 + 仅 #4 下游窗口等待期明示豁免）。
生效条件不变：ADR-103 对 `N==S` 的取代自其实施 change 合并落地之日起生效（落地前现行代码 / 主 spec / 正文仍为 `N==S`）；ADR-094 §8 与 ADR-101 §7 自签批日生效。
签批后收口：三份 Status 行更新；ADR-094 §7.1/§7.3 行内指针的「Draft — 未签批则不生效」改为「已签批生效 · 2026-12-29」；ADR-092 D3 ⑧ 与主题文档 §6 预告措辞改为「已签批·未实施」（落地前仍 N==S）；README 索引更新。

## oracle 第 5 轮（2026-12-29 · 极窄闭合复核 · 用户明确批准第 5 轮）

- **判定**：`APPROVE`（第 4 轮唯一阻断闭合；本轮数行 diff 自洽；无新增阻断或精度回归）
- **核验**：4 个回滚坐标 `:306-307` / `:312` / `:333-335` / `:341-343` 与 V12 ①–④ 逐一对应且均命中实际注记；`:311` 句尾冒号还原正确；§7.3 V8–V10 时点注记（`:395-396`）单独列入闭包；`git diff --check` 退出 0；实现面零 diff。
- **下一步**：记入审稿记录 → 调 critic（arch 档 · 7 字段上下文）→ BLOCKER 闭合后请示用户签批（签批须明示批准 ADR-094 §8 两个子决策：逐符号就绪 + 仅 #4 下游窗口等待期明示豁免）。

## critic 第 1 轮（2026-12-29 · arch 档 · 7 字段上下文契约 · review_profile: arch）

- **判定**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**
- **核验要点**：ADR-103 事实基底逐条对到代码/spec（`WindowDesc` / `WindowTable` / `decode` / `MemMappedCore` 错误档 / legacy crossbar / 两处 SoC 窗口表）；全仓 `WindowDesc windows[` grep 33 命中剔除 compile_fail + 注释后恰为 **26 文件 / 28 map**，与 §2.3 逐一吻合；「多窗口→同一 target」有 `public-api-surface.md:131` 既有契约明文；ADR-094 §8 四处置换指针与回滚坐标吻合、§7.1 4 行表体与 #1–#3 未动；ADR-101 §2.4 既有 3 行与 `:119-123` 原句未动；生效时点三处同步口径一致；spec delta 计划两条 Requirement（3 + 4 Scenario · `:47`/`:88` 替换）可执行；负例对齐修正与 `ch_cache_config.h:123` 改法必要。
- **SHOULD_FIX（1 条 · 已同批收编）**：SF-1 `include/ch-cache/ch_cache_config.h:115` 契约注释（`FabricMapT MUST 提供 static constexpr WindowDesc windows[N]`）会在 D2/D3 落地同批变假 ⇒ 已补进 ADR-103 D3 与 V4（`:123` 改 `const auto &fw` + `:115` 注释同批泛化）。
- **NIT（2 条 · 记录/已处理）**：① ADR-094 §8 V12「①–④ 与 4 处指针一一对应」措辞略松（指针 #1 覆盖 ①+②）—— 记录不改，回滚坐标无歧义；② ADR-103 关联 change 与 ADR-101 §7 的片 2 change 非同一 ⇒ 已在 ADR-103 头部加注区分。
- **验证建议（转交后续实施 change）**：实施 ADR-103 change 时全量构建 + `ctest -LE perf`，重点 `test_interconnect_scaffold` / `test_interconnect_fabric`（kErr 窗口双后端）/ 新负例 token 与 CMake 4 处 / `verify_interconnect_window_guard.sh` 新向量组；适配 ADR-094 §8 的移除 change 开工时须按当时 HEAD 重算锚点（§8 已写 Δ + 基线重算，不写死终值）；V15 golden 防漂移在 verify 报告归档「同一规则处理」的具体命令。
- **本轮预算**：critic 第 1 轮 / 上限 2 轮。
