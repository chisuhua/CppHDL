# Proposal: 地址映射的**单一真相**收口（护栏为主 · 不引自动分配 · 不生成窗口表）

> **Change**：`axi-address-map-single-truth-closure-2026-11`
> **母 improvement**：`.rddf/improvements/axi-address-map-single-truth-closure-2026-11.md`（**状态 approved**）
> **架构依据**：**ADR-083**（`docs/adr/ADR-083-axi-address-map-single-truth-closure.md` ·
> **Accepted rev. 2026-11-30** · 决策面 D1–D6 不变 · 实施形态修订 L1–L7）
> **审稿记录**：`.rddf/reviews/ADR-083-axi-address-map-single-truth-closure.md`
> **前置（V9 顺序门）**：ADR-081 的实现已落地 ⇒ `axi-interconnect-window-overlap-guard-2026-11`
> **已归档（2026-11-30）** ⇒ 顺序门满足 ⇒ 本 change 现在可开工
> **spec 变更**：**零 delta**（主 spec `axi-interconnect-routing` **不改**；`.openspec.yaml`
> **不加** `skip_specs` —— 仓内 **9 个**零 delta 先例同形态）
> **性质**：**纯 tooling · 零产品代码变更 · 零运行期行为变更 · 零公开符号变更 · 零 ctest target 变更**
> ⚠️ **本 change 是 ADR-083 的「证据与推导」载体**（ADR §6.7 强制搬家）⇒ ⇒
> `design.md` 承载 ① 14 条实测事实表 ② 登记表 schema 表 ③ P2′ 符号清单表 ④ 变异表
> ⇒ ⇒ **ADR-083 只留决策摘要 + 指针**。

---

## Why

**地址映射的「单一真相」在生产路径上已经存在**（库层表 `rv32i_mem_map.h` 是基址/容量的唯一字面量来源
+ 核的 `in_mmio()` 分流判据 + SoC 窗口表的派生 + 8 条 base/size 编译期断言）。
⇒ ⇒ **真正的剩余缺口只有两条**，且都不是「缺一个真相」，而是「**覆盖是偶然的**」：

- **(a)「无登记」**：新增一个依赖 MMIO 地址的下游时，**没有任何机制**要求它登记 ⇒ ⇒ 漂移无人拦。
- **(b)「检测偶然」**：既有判据只覆盖**被某条判据观测到的**地址 ⇒ ⇒ 新增依赖点默认无保护。

⇒ ⇒ 本项**不是**「补一个缺失的真相」，而是**把「偶然覆盖」升级为「系统性覆盖」** ——
覆盖面**只到库层符号引用能命中的形态**（裸字面量是**原理性盲区**，如实登记，见 `design.md §6`）。

⚠️ **本项的输入是【两套不同的集合】，MUST NOT 混用**：

| 集合 | 口径 | 规模（实测） | 服务的判据 |
|---|---|---|---|
| **S1 = 字面量依赖集** | 按 `0x8010` 字面量 grep | **7 个文件** | **P1**（逐站点期望值比对）|
| **S2 = 符号引用集** | 按库层地址符号的引用 | **12 个文件 / 148 站点行**（**实测**）| **P2′**（引用扫描 · 主判据）|

⇒ ⇒ 二者**只交 4 个文件** ⇒ ⇒ 工作量**不能**从 S1 推出（metis P0-2 的裁决）。
⇒ ⇒ **完整实测事实（14 条 · 含证据行号）见 `design.md §2`**（单一真相）。

### 范围边界（本 change **不**做的）

| 项 | 理由 | 归属 |
|---|---|---|
| 引入自动空洞分配 / 累积分配 | 既有 base/size 是**已登记的公开契约** + 下游期望值是**手推判据** ⇒ 自动改判据 = 消灭判别力（ADR-083 D2）| **不做** |
| 生成 `SocCrossbarMap` | 会使 8 条 base/size 断言**恒真** ⇒ 静默削弱判别力（ADR-083 D1-b）| **不做** |
| 退役 / 降级 / 收敛 `AddressDecoder` | 用户 2026-11-29 裁决 = **② 保留并登记为 test-only**（ADR-083 D3）| **不做** |
| 改 `link.ld` | 它只约束 TCM，MMIO 不在内 ⇒ 一致性归既有门禁（ADR-083 D4）| **不做** |
| 裸字面量新增下游的**阻断式**判据 | 固件指令字与寄存器内偏移**原理性不可分** ⇒ 只能 advisory（ADR-083 事实 ⑫）| **不做**（如实登记为盲区）|
| 主 spec `axi-interconnect-routing:383-388` 的**不可满足 Scenario** 订正 | 属**既有 spec 缺陷**，不是本项的实现面 ⇒ 走独立立项（路线 C-C2）| **独立** |
| `rv32i_soc_top.h:68-70` 注释口径订正 | 同上（路线 C-C1）| **独立** |

---

## What Changes

### A. 新增 1 张**站点级**登记表（`.rddf/checks/address-map-sites.tsv`）

- **列** = `kind, 文件, 符号/行锚, 期望值, 对应库层表表达式` ⇒ **第 5 列按 `kind` 条件必填**
  （**不是**「每行都有」—— 6 个 `kind` 的必填矩阵见 `design.md §1.2`）。
- **粒度 = 站点级**：**每处引用一行** ⇒ ⇒ **MUST NOT** 退化到「每文件一行」
  （那会让 P1 退化成「文件里出现过这个值」）。
- **首建行数预算** = **≈120+ 行**（= S2 的站点数下界 · **实测 148 站点行** ⇒ 扣 `kind=definition`
  / `kind=guard` 两行排除后仍 >120）。
- ⚠️ **期望值列 MUST 纯整数字面量**（`0x80102000` 形态）⇒ 出现标识符 / `+` / `.base` / `.size` ⇒ 红
  —— 这是「期望值 MUST 手写」的**机械代理**（生成出来的必然是标识符或表达式）。
- ⚠️ **本表 MUST NOT 由 `--render` / 任何生成器产出** ⇒ 表头 MUST 写明这句。
- ⚠️ **MUST NOT** 与既有的 `.rddf/checks/soc-rtl-expectations.md` §3 混同（那张表属**另一产品**
  `axi_soc_example`）⇒ ⇒ 二者**分工**（ADR-083 事实 ⑭ + D1-a）。

### B. 新增 1 条护栏（`scripts/verify_address_map_single_truth.sh` + `scripts/lib/address_map_single_truth.py`）

- **P1**（登记项逐值比对 · 基准 = **登记项期望值**，**不是**表值）· **P1-b**（期望值 ↔ 表值一致性）
  ⇒ 两条合起来才是「站点 == 表值」的完整链路。
- **P2′**（库层地址符号的**引用扫描** · 主判据 · **符号集是显式清单，MUST NOT 用 glob**）
  ⇒ **未登记 ⇒ 红**。
- **P3**（真判据：**按 `kind` 判站点文本** ⇒ 「格式校验」不是判据）。
- **R-a（双向 1:1）** + **R-b（站点存活）** ⇒ ⇒ **反向判据**：
  「命中但未登记」与「已登记但不再命中」**两个方向都必红**；登记行指向的站点必须存活。
- **fail-closed**：表缺失 / 为空 / `kind` 列缺失 ⇒ 红；编译器 / 工具缺失 ⇒ 红。
- ⚠️ **排除 MUST 是【派生】的**（`kind=definition` / `kind=guard` 两行）⇒ ⇒
  **MUST NOT** 提供 `--exclude` 之类的手写参数（与 ADR-083 D5 纪律 4 冲突）。
- **不新建 ctest target** ⇒ ⇒ **`CTEST_TOTAL` 不变**（ADR-083 L0 裁决：P1 的「按符号解析取值」
  在 C++ 侧拿不到 —— 站点是**别的 TU 的局部量** ⇒ ctest 分支只多一个锚点而不多判别力）。

### C. 登记面（**零用户可见变更** ⇒ `docs/CHANGELOG.md` **不新增条目**）

- `public-api-surface.md`：「新增公开符号」章 **+1 行**「`AddressDecoder` 仅测试使用」
  ⇒ ⚠️ **MUST NOT** 写进「已移除 / 已改名」章（护栏 R5 会校验其确实不存在 ⇒ 必红）
  ⇒ ⚠️ 且该行 **MUST NOT** 含粗体 `**移除**` / `**改名**` / `**物理删除**` 三个 token。
- `.github/workflows/ci.yml`：引用新护栏 + 与 `.rddf/checks/guard-reachability.md` **双向 1:1**
  ⇒ ⇒ 登记表**由 `scripts/verify_guard_reachability.sh --render` 派生 ⇒ 禁手改**。

---

## 验收标准

> **权威 = ADR-083 §5 的 V1–V10**（本列表是**交付面**映射，**不复制**判据细节）。

- [ ] **AC1（登记表 + P1 + P1-b）**：`.rddf/checks/address-map-sites.tsv` 存在且 **schema 合规**
      （`kind` 列取值 ⊆ 6 值枚举 · 期望值列**纯整数字面量** · 第 5 列**按 `kind` 条件必填**
      · 表头写明「MUST NOT 由 `--render` 生成」）
      ⇒ 护栏的 **P1**（站点取值 == 期望值）与 **P1-b**（期望值 == 表值）**两条独立检查**全绿。
- [ ] **AC2（P2′ 发现式 + R-a + R-b）**：新增一个引用库层地址符号但**未登记**的下游 ⇒ **必红**（M1）；
      让某条已登记的站点**不再命中** ⇒ **必红**（M8 / R-a②）；
      登记行指向的**站点不存在**（文件不在 / 行锚对不上）⇒ **必红**（R-b）。
      ⇒ ⚠️ **非地址用途的合法引用**（仅尺寸用途）⇒ **MUST NOT 假红**（豁免须已登记为 `kind=size_exempt`）。
- [ ] **AC3（P3 真判据 · 按 `kind` 判站点文本）**：`kind=derived` ⇒ 站点文本 MUST **含**第 5 列的**原文**；
      `kind=literal` ⇒ 站点文本 MUST **含**第 4 列（期望值）的**原文**；
      `kind=size_exempt` ⇒ 只允许**尺寸符号**，出现 `.base` ⇒ **红**。
      ⇒ ⚠️ **「格式校验绿」不算判据**（格式绿 ≠ P3 被遵守）。
- [ ] **AC4（fail-closed + 排除派生）**：表**缺失** / **为空** / `kind` **列缺失** ⇒ **红**；
      分析器**MUST NOT** 接受任何手写排除参数 ⇒ 排除只经登记表的 `kind` 列。
- [ ] **AC5（`.sv` 走行为判据 · V3）**：`.sv` 里的 MMIO 地址以**整条指令字**形式存在 ⇒ ⇒
      P1/P2′ 对 `.sv` **零对象** ⇒ ⇒ 其漂移由**行为判据**看守：
      `bash scripts/verify_examples_rtl_sim.sh` 的 **⑥**（`.sv` 侧 `RESULT: checks=16 fails=0`）
      **+** `tb_riscv_soc` 的 **A7/A8/A9** ⇒ ⇒ ⚠️ **MUST 完整跑 ⑥，不是「只看 ⑥ 绿」**。
- [ ] **AC6（V5 · 8 条 base/size 断言仍非恒真）**：把窗口值改成 **≠** 表值 ⇒ ⇒ **编译必红**
      （M7）⇒ ⇒ 结论 MUST 落 `design.md §4` ⇒ ⇒ ⚠️ **不是**「换成同值字面量」。
- [ ] **AC7（D3 处置完成 + 零锚点变动）**：① `include/cpu/riscv/address_decoder.h` **仍在**（未退役）；
      ② `public-api-surface.md` 的「新增公开符号」章**存在**该行（⚠️ **MUST NOT** 在「已移除/已改名」章
      —— 护栏 R5 会校验其确实不存在 ⇒ 必红；且 **MUST NOT** 含三个粗体 token ⇒ R2 行数锚点破 ⇒ 同样必红）；
      ③ **零锚点变动**：`CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` / `examples/riscv-mini/AGENTS.md:159` **不变**
      ⇒ ⚠️ **MUST NOT** 手抄数字 ⇒ 判据 = `bash scripts/verify_test_counts.sh` 绿 + `git diff --stat` 的允许集；
      ④ `docs/CHANGELOG.md` **无**退役条目。
- [ ] **AC8（护栏可达性 + 自检 · V7）**：`ci.yml` 与 `.rddf/checks/guard-reachability.md` **双向 1:1**
      （登记表 **由 `--render` 派生**）；`--self-test` 投毒 ⇒ **转红**、还原 ⇒ **复绿**
      ⇒ ⇒ **不依赖**网络 / `HEAD~1` / verilator；**CI 里真 executed 且绿过**（skipped 不算）。

---

## 用户可见变更

**无。**

- **零公开符号变化**（`AddressDecoder` 保留，只加一行状态标注）。
- **零运行期行为变化 / 零端口面变化 / 零产物变化 / 零地址布局变化**（本项**不改任何产品代码**）。
- **零 ctest 锚点变化**（不新增 ctest target ⇒ `CTEST_TOTAL` 不变）。
- **零主 spec 变化**（**零 delta**；⚠️ **不加** `skip_specs`）。
- ⚠️ 本段**必须存在且非空**（否则**归档时** `scripts/verify_public_api_visibility.sh` 的 **R1 必红**）。

---

## Out of Scope

见 §「范围边界」的 7 项（自动分配 / 生成窗口表 / `AddressDecoder` 退役·降级·收敛 / `link.ld` /
裸字面量阻断式判据 / 主 spec Scenario 订正 / `rv32i_soc_top.h` 注释订正）。
