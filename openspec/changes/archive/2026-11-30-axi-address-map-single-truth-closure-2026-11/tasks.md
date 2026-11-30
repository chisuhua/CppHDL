# tasks · `axi-address-map-single-truth-closure-2026-11`

> **顺序**：T0（登记表）→ T1（分析器 + 护栏）→ T2（`AddressDecoder` 状态标注）→ T3（CI 接线 + `--self-test`）
> → T4（变异实测 · **不改代码**：只在提交基线上做变异、还原、重跑，结论落 `design.md §4.1`）→ T5（收口）。
> **判据源**：`design.md`（契约）· `proposal.md`（AC 列表）· **权威 = ADR-083 §5 的 V1–V10**。
> **口径基线 = ADR-083 rev. 2026-11-30**（D1–D6 不变 · 实施形态修订 L1–L7）。
> ⚠️ **前置已满足**：ADR-081 的实现已落地（`axi-interconnect-window-overlap-guard-2026-11` 已归档
> 2026-11-30）⇒ ⇒ **V9 顺序门满足** ⇒ 本 change 可开工。

## 0. 基线

```
BASELINE = f25b622                                  # change 起点的父（创建 change 时的 HEAD）
```

⚠️ **优先序**：本 change 声明的 `BASELINE` 优先于验证方缺省的 `origin/main`。
⚠️ **不得**把基线改成 `origin/main`，也不得「随 HEAD 漂移」。

## 1. 提交计划（每批必须是**可在该提交上站住的绿**）

| 批 | 内容 | **同批必带**（否则该提交 CI 红） |
|---|---|---|
| **C0** | T0（登记表 `.rddf/checks/address-map-sites.tsv`）+ T1（分析器 + 护栏骨架）| 无（**不新增 ctest target** ⇒ `CTEST_TOTAL` 不变）· 但**护栏本身必须能跑绿**（首建即绿）|
| **C1** | T2（`AddressDecoder` 的状态标注）| **R2 行数锚点必须同批同步**（登记表落在 R2 的计数区间内 ⇒ 加 1 行 ⇒ 锚点 +1）|
| **C2** | T3（`ci.yml` 接线 + `guard-reachability.md --render` + `--self-test` 两张表）| `guard-reachability.md`（**由 `--render` 生成，禁手改**）+ `.github/workflows/ci.yml`（**双向 1:1**）|
| **C3** | T4（变异实测结论落 `design.md §4.1`）· T5（收口）| 全部锚点 + `verify_test_counts.sh` 绿 |

⚠️ **禁止**「先红后补锚点」（把测试与锚点拆成两个提交）—— 中间态 CI 红。
⚠️ **T4 不改代码**（变异只在工作树上临时做 ⇒ 还原后重跑 ⇒ 结论落文档）。

## 2. T0 —— 登记表（`.rddf/checks/address-map-sites.tsv`）

- [x] T0.1 **表头 + schema**：列 = `kind, 文件, 符号/行锚, 期望值, 对应库层表表达式`
      ⇒ ⇒ 表头 MUST 写明「MUST NOT 由 `--render` / 任何生成器产出」
      ⇒ ⇒ `kind` 取值 ⊆ {`derived`, `literal`, `size_exempt`, `none`, `definition`, `guard`}
- [x] T0.2 **首建内容 = 站点级**（**每处引用一行**）⇒ ⇒ **MUST NOT** 退化到「每文件一行」
      ⇒ ⇒ 规模 ≈120+ 行（**实测 = 195 行**：175 符号行 + 18 字面量行 + 2 条派生排除行）
      ⇒ ⇒ ⚠️ **粒度裁决（实测 · 见 `design.md §4.1` 的 M8）**：同一 `(文件, 站点锚)` 在表里**可有多行**
      ⇒ ⇒ 它们与该文件的**多处 occurrence 按顺序一一对位** ⇒ ⇒ 「登记行数」MUST == 「occurrence 数」
- [x] T0.3 **两条派生排除行**：`kind=definition`（`include/cpu/riscv/rv32i_mem_map.h`）
      + `kind=guard`（分析器自身）⇒ ⇒ **MUST NOT** 用脚本参数排除
- [x] T0.4 **期望值列 MUST 纯整数字面量**（`0x80102000` 形态）⇒ 禁标识符 / `+` / `.base` / `.size`
- [x] T0.5 **第 5 列按 `kind` 条件必填**：仅 `none` / `definition` / `guard` 可省
      （`derived` MUST 填 —— 见 `design.md §1.4` 的口径澄清）
- [x] T0.6 **`ADDR_*` 别名口径**：只登记**由 MMIO 段派生**的那些；
      `ADDR_NULL_BASE` / `ADDR_ITCM_*` / `ADDR_DTCM_*` **MUST NOT** 入符号清单
      ⇒ ⇒ `ADDR_NULL_BASE` 的登记行用 `kind=none` + 理由

## 3. T1 —— 分析器 + 护栏（`scripts/lib/address_map_single_truth.py` + `scripts/verify_address_map_single_truth.sh`）

- [x] T1.1 **分析器骨架**：读登记表（TSV）⇒ **fail-closed**（缺失 / 为空 / `kind` 列缺失 ⇒ 红 + 明确消息）
- [x] T1.2 **P1**（站点取值 == 登记的期望值）· **P1-b**（期望值 == 对应库层表值）
      ⇒ ⇒ **两条独立检查**（不是一条）
- [x] T1.3 **P2′**（库层地址符号引用扫描）⇒ **符号集是显式清单**（MUST NOT 用 glob）
      ⇒ ⇒ 扫描路径集 = `include/**` + `src/**` + `examples/**` + `tests/**`（不含 `.rddf/checks/**`）
- [x] T1.4 **P3 真判据**：按 `kind` 判**站点文本**（`derived` 含第 5 列原文 / `literal` 含第 4 列原文 /
      `size_exempt` 只允许尺寸符号）⇒ ⚠️ **「格式校验」不算判据**
- [x] T1.5 **R-a 双向 1:1**（命中但未登记 ⇒ 红 / 已登记但不再命中 ⇒ 红）
      + **R-b 站点存活**（登记行指向的站点 MUST 存在）
- [x] T1.6 **排除只经 `kind` 列** ⇒ 分析器 **MUST NOT** 暴露 `--exclude` 类参数
- [x] T1.7 **护栏脚本（bash 壳）**：前置检查（工具存在）+ 派发 + 汇总 + **`--self-test` 入口**
      ⇒ ⇒ 首建即**真跑绿**（否则 C0 提交站不住）
- [x] T1.8 ⚠️ **不新增 ctest target** ⇒ ⇒ **`CTEST_TOTAL` 不变**（ADR-083 L0 裁决）

## 4. T2 —— `AddressDecoder` 的状态标注（`public-api-surface.md`）

- [x] T2.1 「新增公开符号」章 **+1 行**：`AddressDecoder` 仅测试使用
- [x] T2.2 ⚠️ **MUST NOT** 写进「已移除 / 已改名的公开符号」章（护栏 R5 会校验其确实不存在 ⇒ 必红）
- [x] T2.3 ⚠️ 该行 **MUST NOT** 含粗体 `**移除**` / `**改名**` / `**物理删除**` 三个 token
      ⇒ ⇒ **实测**：R2 的计数表达式只数**含那三个 token 的行** ⇒ ⇒ 本行不含 ⇒ ⇒ **计数不变**
      ⇒ ⇒ （故**不需要**动锚点）⇒ ⇒ 落点选「新开『状态标注』章」而非「新增公开符号」章
- [x] T2.4 ⚠️ `docs/CHANGELOG.md` **不新增条目**（本 change 零用户可见变更）

## 5. T3 —— CI 接线 + `--self-test`（两张表）

- [x] T3.1 `.github/workflows/ci.yml` 引用新护栏（**真 executed** ⇒ skipped 不算）
- [x] T3.2 `.rddf/checks/guard-reachability.md` **由 `scripts/verify_guard_reachability.sh --render` 生成**
      ⇒ ⇒ **禁手改** ⇒ ⇒ 跑 `--render` 后 `verify_guard_reachability.sh` 双向 1:1 绿
- [x] T3.3 **`--self-test` 表 A（夹具投毒 · `/tmp/opencode/` 合成夹具树 · 不动真仓）**：
      M1（未登记派生式引用 ⇒ 红）· M3（登记项改成通配 ⇒ 红）· M4（删登记项 ⇒ 红）
      + **schema 正反例**（缺列 / 第 5 列按 `kind` 缺失 ⇒ 红）
- [x] T3.4 **表 B（一次性真仓变异 · **不进** `--self-test`）**：**M2 / M5 / M6 / M8 已在 C0 批实测**
      （结论落 `design.md §4.1`）⇒ ⇒ **M7（编译期断言）留 C3 批** ⇒ ⇒ 生产路径 `REPO_ROOT` **硬编码**
- [x] T3.5 **`--self-test` MUST NOT** 依赖网络 / `HEAD~1` / verilator

## 6. T4 —— 变异实测（**不改代码** · 结论落 `design.md §4.1`）

- [x] T4.1 逐条跑 ADR-083 D5 的 **M1 / M1′ / M2 / M3 / M4 / M5 / M6 / M7 / M8**
      ⇒ ⇒ **M1 / M2 / M3 / M4 / M5 / M6 / M8 在 C0 批实测**（结论落 `design.md §4.1`）⇒ ⇒ **M7 在 C3 批实测**
      ⇒ ⇒ 每条给「变异操作 → 红/绿 → catcher」
- [x] T4.2 ⚠️ **无效变异 MUST 如实登记**（恒绿 ⇒ 不改变可观测行为 ⇒ 不是判别力缺口）
- [x] T4.3 ⚠️ **变异纪律**：① 先确认改动生效（且**含义**生效）② 跑判据 ③ **原始写法**还原
      ④ **重建** ⑤ 复跑绿 ⇒ ⇒ 「还原源码」≠「复原」（二进制也是状态）
- [x] T4.4 结论落 `design.md §4.1`（形态照 ADR-081 change 的同节）

## 7. T5 —— 收口

- [x] T5.1 `bash scripts/verify_test_counts.sh` 绿（**零锚点变动**：不新增 ctest target）
- [x] T5.2 `git diff --stat` 的允许集 = 「`public-api-surface.md` / 登记表 / 脚本 / `ci.yml` /
      `guard-reachability.md` / 本 change 目录」**+ T-A 批的**「`docs/adr/ADR-083-…md` /
      `.rddf/reviews/ADR-083-…md` / `.rddf/reviews/<本 change>-verify.md`」
      ⇒ ⇒ **零产品代码变更**
      ⇒ ⇒ **实测**：`git diff --name-only f25b622..HEAD`（含 T-A 批）的**全部**文件
      **均**落在上述允许集内 ⇒ ⇒ `include/ src/ examples/ tests/` 下**零改动**
      （T-A 批只改 ADR 正文形态 + 审稿报告 ⇒ 归 architect，见 §8）
- [x] T5.3 `bash scripts/verify_openspec_delta.sh` 绿 · `openspec validate --specs` 绿
- [x] T5.4 全量构建（`cmake --build build -j$(nproc)` ⇒ **exit 0 · 0 error**）+ `ctest -LE perf` 全绿
      （**276/276 passed** · 2148.37 s · 含 `verilator_e2e` 82 项）+ `bash scripts/verify_examples_rtl_sim.sh` ⑥
      + A7/A8/A9 绿（`PASS（18 项）` · `tb_riscv_soc: RESULT: checks=16 fails=0`）
      ⇒ ⇒ 证据流水见 `.rddf/reviews/axi-address-map-single-truth-closure-2026-11-verify.md` §2
- [x] T5.5 本 change 的某个文件带**非空**的 `## 用户可见变更` 段（否则归档时护栏 R1 必红）

## 8. T-A —— ⚠️ **跨角色任务**（ADR-083 收口 · 归 **architect**）

> ADR-083 §6 第 7 条强制：其 **change 建立时** MUST 把 ① §1.1 的 14 条事实表 ② D1-a 的登记表 schema 表
> ③ P2′ 的符号清单表 ④ 变异表 下沉到**本 change 的 `design.md`** ⇒ ⇒ **ADR-083 只留决策摘要 + 指针**
> ⇒ ⇒ ⚠️ 「≤250 行」目标**已由用户 2026-11-30 裁决放弃**（变体 A）⇒ ⇒ ADR 定稿 **402 行**，残余登记为已接受。
> ⚠️ **本任务归 architect**（已签批 ADR 的正文修订 ⇒ 走 §审查配对 的 **oracle → critic**）；
> ⚠️ **必须在本 change 归档前完成** ⇒ ⇒ builder 在 T5 之后**停下并交回 architect**。

- [x] T-A.1 把 ADR-083 的四处可枚举清单替换为**指向本 `design.md` 的指针**
      （`design.md §2` / `§1.2` / `§1.3` / `§4`）⇒ ⇒ **已完成**（commit `e6e4ac7`；
      四张表行内容按行比对一致：facts 15/15 · schema 8/8 · symbols 6/6 · mutation 11/11）
- [x] T-A.2 **决策面 D1–D6 不变**（只搬证据与推导，不改结论）⇒ ⇒ **已达成**（diff 的 12 个 hunk
      全落在「表格下沉 / 指针 / 陈旧引用 / 元数据 / §6 第 7 条」）。
      ⚠️ 「ADR ≤250 行」**已由用户 2026-11-30 裁决放弃**（变体 A：不追加 V1–V10 下沉之刀）
      ⇒ ⇒ 定稿 **402 行**，残余见 ADR §6 第 7 条（**已接受的当前态**，非未消解违规）
- [x] T-A.3 顺带订正 ADR-083 的**三处**陈旧引用（**不改决策**）：
      ① 主 spec 行号 `:382-387` ⇒ **`:383-388`**（C-A1 归档合并 4 条 ADDED ⇒ 行号 +1；ADR 内 3 处）
      ② **V6③** 的「`CTEST_TOTAL` 仍 **283**」⇒ **284**（C-A1 已加 1 个 ctest target）
      ③ **D3 退役代价**的 `lib 283→282` ⇒ **284→283**（同一事实的锚点脱同步）
      ⚠️ **本文件的 §2 第 ③ 行**亦为同一陈旧引用 ⇒ **已同步**为 `:383-388`（+ 作用域引用加 `ADR-083` 前缀）

## 9. 验收与归档（**不在 builder 批次内** —— 走独立流程）

- [x] **验收**：verifier 角色 · 逐条核 **ADR-083 的 V1–V10**（⚠️ **V10 = R-a / R-b** 别漏）
      ⇒ ⇒ 报告落 `.rddf/reviews/axi-address-map-single-truth-closure-2026-11-verify.md`
      ⇒ ⇒ **已完成**：**PASS（AC1–AC8 + V1–V10 全过 · 轮次 1/3）**（commit `eb7797e`）
- [x] **归档**：`openspec archive`（**零 delta** ⇒ 主 spec **逐字不变**）+ `rddf archive-sync`
      ⇒ ⇒ **已完成**：归档为 `openspec/changes/archive/2026-11-30-axi-address-map-single-truth-closure-2026-11`（`--yes`，因「归档」自身为最后一个 checkbox）；主 spec `axi-interconnect-routing` **逐字未变**（`git status` 无 spec 改动）
