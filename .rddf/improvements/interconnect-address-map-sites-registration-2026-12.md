---
name: interconnect-address-map-sites-registration-2026-12
priority: P2
source: ADR-092 ~ ADR-102 治理审查（2026-12-28 · build agent 主会话机判 + 2 路 explore + critic arch 档独立审稿）· critic 独立发现 SHOULD_FIX「ADR-099 D7 ⑩ 地址常量登记未履行」；用户 2026-12-28 裁决「拆成 2 份 improvement」；用户 2026-12-28 裁定走 R1 路线
phase: phase-6
category: interconnect
type: chore
状态: "✅ **已完成并归档**（2026-12-28 归档） · 原记录：approved（planner 2026-12-28 批准 · metis 9 条已处置 · oracle 第 1–2 轮 REJECT 的 4 组必修项已落地 · R1-a + R2 两支（裁定真源 = 裁定记录 §5 取代段）· G-8 / G-10 前置已随第一份落盘（提交 34f223ad）· 待 builder P0）"
状态依据: planner 2026-12-28 起草（原始 finding 账本见 .rddf/reviews/adr-092-102-governance-review-2026-12-28.md §2 SF-2）；metis 第 1 轮已处置；oracle 第 2 轮复审判 REJECT 并指出 4 组必修项（BLK-1 A11/A12/A13④ · BLK-3 跨稿归属 + A6 域过滤 · BLK-4 R1 实现路线名实不符 · BLK-5 承接方撤销闭环）⇒ 已逐条落地；R1-b（三个窗口 base）经 architect 裁定移出本稿（见 §分支裁定记录） · planner 2026-12-28 批准（approve）：前置 G-8/G-10 已落盘（第一份 · 提交 34f223ad）；A1/A10 已并入 oracle 第 3 轮修正口径；待 builder P0
created_at: 2026-12-28
evidence: unmeasured
依赖: ADR-099, ADR-098, ADR-083
上游依赖: "**排序依赖（oracle 阻断项 3）**：① **architect 对 ADR-083 的 dated 修订（G-8：P2′ 符号清单 4→5 组 + 探针取值源范围 + 「探针不得成为任意装配层取值源」边界）MUST 先于**本 change 的 P0 ⇒ 该 dated 修订**归 `adr-092-102-governance-alignment-2026-12` 执行**（ADR-083 纳入该稿 **A5（architect 契约扩展）** 落点与 **A6（双审）** 范围）；② 本稿与第一份对 `docs/adr/**` 的修改由**同一 architect 会话串行落笔**；③ 本稿 R1-a 分支**只改** `scripts/lib/address_map_single_truth.py` + `scripts/verify_address_map_single_truth.sh` + `scripts/fixtures/address_map_single_truth/**` + `.rddf/checks/address-map-sites.tsv` ⇒ **不触碰 `docs/adr/**`**（与第一份无写面冲突）"
roadmap_ref:
  project_id: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）
  phase: phase-6
---

# Improvement: 地址映射登记表补账（ADR-099 D7 ⑩）—— **R1-a（tohost · 护栏能力扩展）+ R2（三个窗口 base · 头部台账）**

**主题**: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）

- **关联 ADR**: ADR-099 D7 ⑩（**地址常量登记**的承重清单：`0x8000_0000` / `0x8001_0000` / `0x1000_0000` / `0x4000_0000`）· ADR-098 D7（登记义务 + `address-map-sites.tsv` 同步）· ADR-083 D1-a / D3 / D5（`kind` schema、**P2′ 符号清单**、P1/P1-b 链路、**P3「登记下游 MUST 用派生表达式」**）
- **原始 finding 账本**: `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §2（SF-2）
- **关联 change**: `openspec/changes/interconnect-address-map-sites-registration-2026-12/`（待 builder P0 由本 improvement 生成）
- **分支裁定**: **R1-a + R2 两支**（architect 2026-12-28 裁定；R1 的原始范围经 oracle 第 2 轮复审修正）⇒ **两支条款同批适用，非二选一**⇒ 本稿 AC **按支分别无条件化**
- **裁定真源（唯一）**: `.rddf/reviews/adr-099-address-map-r1-adjudication-2026-12-28.md` 的 **§5 取代段**（该文件 §1–§4 为过程记录，**凡冲突以 §5 为准**）⇒ ⚠️ `.rddf/reviews/interconnect-address-map-sites-registration-2026-12.md`（若创建）= **审稿报告**，**不当裁定真源**
- **载体**: `.rddf/checks/address-map-sites.tsv` · `scripts/lib/address_map_single_truth.py` · `scripts/verify_address_map_single_truth.sh` · `scripts/fixtures/address_map_single_truth/**`
- **审稿指针**: `.rddf/reviews/interconnect-address-map-sites-registration-2026-12.md`
- **不在本稿范围**: `docs/adr/**` 的 5 SF + 4 NIT ⇒ 归 `adr-092-102-governance-alignment-2026-12`（architect 侧）

## 分支裁定记录

### R1-a（tohost）—— 保留，但**范围经第 2 轮复审修正为「护栏能力扩展」**

- **目的**：让 `0x8001_0000`（tohost 槽）**既消除双份真相**（装配层裸字面量 ↔ 库层 `ch::ch_cpu::kToHostAddr`）**又进入机器登记表**并受 P1 + P1-b 保护。
- **库层常量已存在**：`include/ch-cpu/riscv/rv32i_mem_map.h:12` = `inline constexpr uint32_t kToHostAddr = 0x80010000u;` ⇒ 装配层 `examples/ch-riscv-soc-common/ch_riscv_soc_core.h:138` 改为引用它 ⇒ **数值零变化**。
- ⚠️ **第 2 轮复审指出的名实不符（本稿已修正）**：「只扩 `ADDRESS_SYMBOLS` 就能复用 `kind=derived` 全链」**不成立** —— 实测 `scripts/lib/address_map_single_truth.py`：
  - `ADDRESS_SYMBOLS`（`:45-47` 构造）与 **P2′ 的扫描正则 `_RX`（`:82-89`）互不派生** —— `_RX` 由 `_SEG_ALT` / `_CONST_ALT` / `_PRED_ALT` / `_ALIAS_ALT` 编译，**不读 `ADDRESS_SYMBOLS`** ⇒ 只扩 `ADDRESS_SYMBOLS` ⇒ `scan()` 对新符号命中 = **0** ⇒ `check_counts` 判「已登记但不再命中」⇒ **R-a 必红**；
  - `normalize()`（`:142-144`）**只剥 `riscv::` 前缀** ⇒ `ch::ch_cpu::kToHostAddr` 这类**带命名空间限定**的符号既不被归一、也不被 `_RX` 的 `(?<!:)` 约定匹配 ⇒ ⇒ **必须同时改 `_RX` 与 `normalize()`**；
  - `self-test` 的 `reset_tree()`（`verify_address_map_single_truth.sh:125-132`）只铺 `synthetic/.` + `mkdir include/cpu/riscv` + 拷**一个**头 ⇒ 合成 `$repo/include` 下**没有** `ch-cpu/riscv/rv32i_mem_map.h` ⇒ 探针 include 它 ⇒ **编译失败**（`.sh:82-84` fail-closed）⇒ ⇒ **必须扩 `reset_tree()` 铺底**。
  ⇒ ⇒ **R1-a 的真实范围 = 护栏能力扩展**（`.py` 的 `_RX` + `normalize()` + `ADDRESS_SYMBOLS` + `kind=definition` 处理 + `.sh` 的 `reset_tree()` 铺底与 `reset_tree()` 铺底 + 探针 print + `scripts/fixtures/**` 夹具）⇒ **不是「登记 4 行」** ⇒ ⇒ 必须先有 **ADR-083 的 dated 修订**（G-8）承认「P2′ 符号清单从 4 组扩到 5 组」。

### R2（三个窗口 base）—— **原 R1-b 移出本稿**（architect 裁定）

- **为什么移出**：三个窗口 base（`0x8000'0000` / `0x1000'0000` / `0x4000'0000`）**只存在于装配层**（`examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h:14-16`；`include/ch-dev/**` 与 `include/ch-cache/**` 内 0 命中）⇒ **没有库层表** ⇒ `kind=derived` 的第 5 列填不出来 ⇒ P1-b 必红。
- **三条出路的排除**：
  1. **建 `ch-dev` 窗口常量表** ⇒ 被 **ADR-099 D4** 明确排除（「`ch-dev` **不得**含任何 SoC 专属语义 ⇒ 窗口/装载语义落在 `examples/ch-riscv-soc-common/` 装配层」）⇒ 且会制造**第二套地址常量来源**（与 `kToHostAddr` 并立）⇒ ❌
  2. **探针扩为「库层 + 装配层」双源** ⇒ 属 **ADR-083 探针定位的扩张**（从「库层表」到「库层 + SoC 装配层」）+ **self-test 合成树须铺 `window_desc.h` → `ch.hpp` 依赖链**（`window_desc.h:8-11`）⇒ 成本与风险显著高于 R1-a ⇒ ❌（**架构扩张，不属「登记面补账」边界**）
  3. **退 `kind=literal`** ⇒ ADR-083:84-86 明写「P1-b 对字面量站点**不闭合**」⇒ ❌
- ⇒ ⇒ **本稿对三个窗口 base 采 R2**：**tsv 头部盲区台账段**逐条具名登记（文件:行号 + 期望值 + 「P2′ 不覆盖裸字面量」+ 「取值由既有 SoC 端到端 / 窗口几何判据守护」）⇒ **零护栏改动、零源码改动**；**ADR-099 D7 ⑩ 的「登记」口径**需由 architect 出 dated 修订明确为「**头部台账具名登记亦算登记**」⇒ **该 dated 修订归第一份执行**（G-10）。

### 已排除的分支

| 分支 | 为何排除 |
|---|---|
| **(a′) 扩 `kind`（`literal_no_source`）+ 修 `strip_code`** | ① 第 5 列填「理由」⇒ **放弃 ADR-083 明文要求的 P1-b 完整链路**；② 不进 `P2_KINDS` ⇒ **R-a 不保护**；③ `0x1000'0000` 一文两处 ⇒ 字符串匹配**消不了歧义**；④ `check_p1` 对未识别 kind 走 `else: continue` ⇒ **「P1 命中」可空转**；⑤ 改**五处共用**的 `strip_code`（`:97-139` 被 P1/P2′/P3/R-b/counts 共用）；⑥ ADR-083 D1-a 明文「`kind` 的 **6 值枚举**」⇒ 新增第 7 值触及已签批契约。 |
| **(d) 为 ch-riscv 窗口建全新库层地址表** | 会与既有 `ch::ch_cpu::kToHostAddr` **并立第二套地址常量来源** ⇒ **制造「第二份地址真相」** ⇒ 架构扩张 ⇒ 延后登记。 |

## metis 结论

> metis 输出 = **材料**，不构成判定（判定权归 oracle）。第 1 轮 9 条 + 主会话 6 条已逐条处置（详见 `## metis 结论` 之下各条）；**第 2 轮 oracle 复审的 4 组必修项已按其逐条落地**（见 §分支裁定记录与 §Acceptance 的注释）。

## 架构依据

ADR-099 D7 ⑩ 明文要求本轮新增的地址常量**逐条登记**到 `.rddf/checks/address-map-sites.tsv`（清单 = `0x8000_0000` / `0x8001_0000` / `0x1000_0000` / `0x4000_0000`）。治理审查实测：该表**全文 0 命中**本批 4 个常量 ⇒ **该判据未履行**。

**为什么它不会自己变红**：

1. **护栏只扫符号引用**：`ADDRESS_SYMBOLS` 是**显式清单**（ADR-083 D1-a §1.3「MUST NOT 用 glob」）⇒ **不含** ch-riscv 窗口基址 ⇒ P2′ 命中集不含这批站点。
2. **ch-riscv 侧用的是裸字面量，不是符号** ⇒ **没有库层符号可指向**（⚠️ 例外：库层 `include/ch-cpu/riscv/rv32i_mem_map.h:12` 已有 `kToHostAddr = 0x80010000u` ⇒ tohost **有**库层表达式，只是装配层写成了裸字面量 ⇒ **R1-a 的切入点**）。
3. ⇒ **结构性失明**：护栏扫不到 + 表里没登记 ⇒ **既不红、也不可追** ⇒ ADR-099 的判据只能靠**人工核对**。

⚠️ **该盲区本身是 ADR-083 已知并明写的**（tsv 头部：「⚠️ **字面量站点的完整性不由本表保证**（P2″ 仅 advisory）⇒ 裸字面量依赖仍是**已知盲区**」）⇒ ⇒ **本稿不是「补 4 行」，而是「把一批已知盲区上的站点补进登记表，并让其中可做的一半获得护栏的真保护」**。

## 范围

- **In Scope（按支）**：

  | # | 改动 | 载体 | 支 |
  |---|---|---|---|
  | **A-1** | tohost 判定改为引用 `ch::ch_cpu::kToHostAddr`（**值不变**） | `examples/ch-riscv-soc-common/ch_riscv_soc_core.h:138` | **R1-a** |
  | **A-2** | P2′ 扫描能力扩展：`_RX` 显式枚举新增 `ch::ch_cpu::kToHostAddr`（**含命名空间限定形式**，禁 glob · 不吞非限定子串）· `normalize()` 支持该限定名的归一（`ch::ch_cpu::X` → `X`）· `ADDRESS_SYMBOLS` 显式新增 **`kToHostAddr`（归一后键 · 不带 `ch::ch_cpu::` 前缀）** —— ⚠️ **不得**加 `ch::ch_cpu::kToHostAddr`：`.py:299` 的 schema 判定是 `r["anchor"] not in ADDRESS_SYMBOLS`（`anchor` = tsv 第 3 列 = **归一后**符号名）⇒ 加限定名则 tsv 的 `kToHostAddr` 行**必然假红** | `scripts/lib/address_map_single_truth.py` | **R1-a** |
  | **A-3** | 探针打印 **`kToHostAddr`（归一后键）**（`CH_PRINT("kToHostAddr", ch::ch_cpu::kToHostAddr)`；`resolve()` 会先 `normalize()` ⇒ 表值键 MUST 是**不带 `ch::ch_cpu::` 前缀**的 `kToHostAddr`）+ `reset_tree()` 铺底 `include/ch-cpu/riscv/rv32i_mem_map.h`（⚠️ **探针编译的 `-I"$inc"`（`.sh:81`，self-test 下传 `$repo/include`）已覆盖 `include/`** ⇒ **不需要**扩 `build_probe` 的 include 参数）· **合成夹具补齐（NB-4）**：合成 `synthetic/examples/soc/src/top.h` 增 1 处 `ch::ch_cpu::kToHostAddr` 引用（该头只依赖 `<cstdint>` ⇒ `-I"$inc"` 即可编译，无额外依赖链）+ 合成 `synthetic/.rddf/checks/address-map-sites.tsv` 增 1 条 `derived` 行（第 3 列 `kToHostAddr` · 第 4 列 `0x80010000` · 第 5 列 `ch::ch_cpu::kToHostAddr`） | `scripts/fixtures/address_map_single_truth/table_values.cpp` · `scripts/verify_address_map_single_truth.sh`（`reset_tree()`）· `scripts/fixtures/address_map_single_truth/synthetic/**` | **R1-a** |
  | **A-4** | **保留** `.rddf/checks/address-map-sites.tsv:24` **既有的** `definition include/ch-cpu/riscv/rv32i_mem_map.h` 行（**不新增 / 不删改 / 不重复**）⇒ ⚠️ 该行**已存在**（实测 `tsv:24`）⇒ 且 ADR-083:112-116 的机制**正是**把该类文件从命中集**派生排除**（**不是**「不排除文件、而是登记它」⇒ 前稿把机制说反）⇒ ⇒ **本稿的 tsv 改动 = 「新增 1 条 `kind=derived` 行」+「头部台账段」** ⇒ **不触碰 `kind=definition` 行** | `.rddf/checks/address-map-sites.tsv` | **R1-a** |
  | **A-5** | 按 `kind=derived` 登记 tohost 1 条（第 5 列 = `ch::ch_cpu::kToHostAddr`） | `.rddf/checks/address-map-sites.tsv` | **R1-a** |
  | **A-6** | 头部盲区台账段逐条具名登记**三个窗口 base**（文件:行号 + 期望值 + 「P2′ 不覆盖裸字面量」+ 「取值由既有 SoC 端到端 / 窗口几何判据守护」） | `.rddf/checks/address-map-sites.tsv`（**仅头部**） | **R2** |

  ⚠️ **R1-a 的扩散面**：`_RX` 与 `normalize()` 扩展后，P2′ 命中集可能包含 `kToHostAddr` 的**全部引用点** ⇒ ⇒ **A1 的落表判据必须写成守恒判据**（「被 P2′ 命中的每一处都有且仅有一条对应登记行」），**不得**写死行数 ⇒ 实际行数由执行时实测填入验收报告。
  ⚠️ **`kToHostAddr` 的实际引用面（修正前稿的错误陈述）**：实测 `grep -rn 'kToHostAddr' include/ src/ examples/ tests/` = **仅 1 处定义**（`include/ch-cpu/riscv/rv32i_mem_map.h:12`）+ 2 处 AGENTS.md 文本提及 ⇒ **当前零下游代码引用** ⇒ A-1 引入的**首个引用点**在 `examples/ch-riscv-soc-common/ch_riscv_soc_core.h:138` ⇒ ⇒ 命中集扩散面**很小**（前稿「会扩散进 `include/ch-cpu/**` 引用」的陈述**不实**，已改正）。
- **Out of Scope**:
  - **`docs/adr/**` 的任何改动** ⇒ 两处 architect dated 修订归第一份：**G-8**（ADR-083：P2′ 符号清单 4→5 组 + 探针取值源范围 + 「探针不得成为任意装配层取值源」边界）· **G-10**（ADR-099 D7 ⑩：「头部台账具名登记亦算登记」口径）。
  - **三个窗口 base 的护栏化**（探针双源 / 装配层取值源 / `ch-dev` 窗口表）⇒ 架构扩张 ⇒ 延后登记（`另案（backlog：ch-riscv-window-library-table-2026-12）`）。
  - **任何 `kind` 值域扩展 / `strip_code` 改动 / 扩 P2′ 命中面到裸字面量** ⇒ 已排除 (a′) ⇒ 延后登记（`另案（backlog：address-map-bare-literal-scan-2026-12）`）。
  - **既有 backlog `ch-cpu-wide-payload-protected-surface-2026-12`** ⇒ **不认领、不改其状态**。
  - **`include/ch-cpu/**` 的定义改动**（`kToHostAddr` 的**值**不动，只被**引用**）· `src/**` · `tests/**`（除护栏夹具）。

## Why

地址映射的「单一真相」是**已建成且被 CI 门控的纪律**（`verify_address_map_single_truth.sh` + `address-map-sites.tsv` + ADR-083 D1-a），核心 = **表里手写期望值 + 护栏双向 1:1 校验「命中集 ⇔ 登记集」** ⇒ 表与护栏**互为对方的锚**。

本批 4 个常量**恰好落在该机制的盲区里** ⇒ 该机制对它们**完全不生效**。

为什么现在做：

1. **ADR-099 D7 ⑩ 是已签批的承重清单** ⇒ 不履行 = 一条已决判据未达成且**无机器信号**。
2. **`0x8001_0000`（tohost 槽）承载官方 riscv-tests 的 PASS/FAIL 判定** ⇒ 若被误改，ISA 端到端验收会失真（⚠️ 修正论据：官方 riscv-tests 往该地址写 `tohost=1` 的用例在地址错改时会超时失败 ⇒ **行为测试本有保护**，真正缺的是**登记义务**与**表内可检索性** ⇒ 不夸大风险）。
3. **R1-a 顺带消除双份真相**（装配层裸字面量 ↔ 库层 `kToHostAddr`）⇒ **数值零变化**。
4. **R1-a 的成本是「护栏能力扩展」而非「补 4 行」** ⇒ 这已由第 2 轮复审实测确认 ⇒ ⇒ 把它**如实登记为独立工作项**（G-8 + 本稿 A-2/A-3），而不是藏在「登记面补账」名下 ⇒ **这是本轮最重要的诚实化**。

## What Changes

- **R1-a 支**：
  1. `ch_riscv_soc_core.h:138` 的 tohost 判定改为 `ch::ch_cpu::kToHostAddr`（**值不变**）；
  2. `.py`：**①** `normalize()` 支持 `ch::ch_cpu::` 命名空间限定名的归一（**显式枚举 · 禁 glob**）· **②** `_RX` 新增匹配 `ch::ch_cpu::kToHostAddr` 的**限定名形式**（**保留 `(?<!:)` 约定以免吞非限定子串**）· **③** `ADDRESS_SYMBOLS` 显式新增 **`kToHostAddr`（归一后键 · 不带 `ch::ch_cpu::` 前缀）** —— ⚠️ **不得**加限定名形式：`.py:299` 的 schema 判定是 `r["anchor"] not in ADDRESS_SYMBOLS`，而 `anchor` = tsv 第 3 列 = **归一后**符号名 ⇒ 加限定名会让 tsv 的 `kToHostAddr` 行**假红**；
  3. `.sh`：**①** `reset_tree()` 铺底 `include/ch-cpu/riscv/rv32i_mem_map.h`（⇒ self-test 的合成树能编译探针；⚠️ 探针编译的 `-I"$inc"` 已覆盖 `include/` ⇒ **不扩** `build_probe` 参数）· **②** 新符号的投毒夹具（见 A4②）；
  4. 探针 `table_values.cpp` 增加 `#include "ch-cpu/riscv/rv32i_mem_map.h"` + `CH_PRINT("kToHostAddr", ch::ch_cpu::kToHostAddr);`；
  5. tsv：**保留**既有 `tsv:24` 的 `kind=definition` 行（不新增不重复）+ **新增 1 条 `kind=derived`** 登记 tohost（第 3 列归一锚 = `kToHostAddr`（**不带** `ch::ch_cpu::` 前缀 —— `.py:234/:437` 的键对是**归一后**的符号名 ⇒ 带前缀会键对不上而 R-a 假红）· 第 4 列 = `0x80010000` · 第 5 列 = `ch::ch_cpu::kToHostAddr`）。
- **R2 支**：tsv **头部盲区台账段**逐条具名登记三个窗口 base ⇒ **不动**任何护栏/源码。
- **两支共同**：tsv 头部「已知盲区」段补 1 条具体点名（哪些常量受护栏自动校验 + 依据行号）。
- **不动**：`include/ch-cpu/**` 的定义 · `src/**` · `tests/**`（除护栏夹具）· `scripts/verify_address_map_single_truth.sh` 的**判据逻辑**（仅探针构建参数 + 合成树铺底 + 夹具）。

## 关键场景

- **GIVEN** ADR-099 D7 ⑩ 要求 4 个地址常量**逐条登记**进 `.rddf/checks/address-map-sites.tsv` · **WHEN** 查该表 · **THEN** 实测 **0 命中** ⇒ ⇒ 该判据**未满足** ⇒ 本稿的落地（**R1-a** 落表 + **R2** 头部台账）是**履行**而非**改判据**。
- **GIVEN** tohost 常量 `0x8001_0000` 在装配层写成裸字面量、而库层已有 `ch::ch_cpu::kToHostAddr` · **WHEN** 执行 R1-a · **THEN** 装配层改为引用该常量（**数值零变化**）且该常量进入登记表并受 P1 保护 ⇒ ⇒ **同一处不再有两份真相**。
- **GIVEN** 某地址常量**只存在于装配层**（三个 SoC 窗口 base） · **WHEN** 评估能否进机器登记表 · **THEN** 缺库层表 ⇒ `kind=derived` 的第 5 列填不出 ⇒ **不硬凑** ⇒ 走 **R2**（头部盲区台账具名登记）+ 由 **G-10** 修订 D7 ⑩ 口径 ⇒ ⇒ **登记 ≠ 受护栏保护**（如实写明）。
- **GIVEN** 护栏的 P2′ 扫描面要覆盖**新命名空间**的符号 · **WHEN** 扩 `ADDRESS_SYMBOLS` · **THEN** 发现 `_RX` 与它**互不派生** ⇒ 必须同时扩 `_RX` 与 `normalize()` ⇒ ⇒ 否则「已登记但不再命中」⇒ R-a 必红。

## Acceptance

> **执行前置**：architect 的 **G-8**（ADR-083 dated：符号清单 4→5 组 + 探针取值源范围 + 边界）与 **G-10**（ADR-099 D7 ⑩ 口径）MUST 先于本 change 的 P0（**均归第一份执行**）。**基线 SHA 由执行前记录**（`<BASE>` / `<END>` 双端点，避免工作区未提交噪声）。

- [ ] **A1（落表 · 守恒判据 · 按 tab 切分校验 · oracle 第 3 轮修正）** **R1-a 与 R2 同批执行**（非二选一）：R1-a 条款约束护栏改动与数据行，R2 条款仅追加 tsv **头部台账段** ⇒ **tsv 的改动 = 「新增 1 条 `kind=derived` 行（tohost）」+「头部台账段（三个窗口 base）」** ⇒ **R1-a**：① **新增** tohost 的 `kind=derived` 行（第 3 列归一锚 = `kToHostAddr`（**不带** `ch::ch_cpu::` 前缀 ⇒ 与 `.py:234/:437` 的归一后键一致）· 第 4 列 = `0x80010000` · 第 5 列 = `ch::ch_cpu::kToHostAddr`）② **保留** `tsv:24` 既有的 `kind=definition include/ch-cpu/riscv/rv32i_mem_map.h` 行（**不新增 / 不重复**）⇒ 断言**全表**该文件的 `kind=definition` 行**恰为 1 条** ⇒ **守恒判据**：**凡被 P2′ 命中集命中的每一处，都有且仅有一条对应登记行** ⇒ **不写死行数**（`_RX` 扩展后命中集可能扩散 ⇒ 实际行数由执行时实测填入**验收报告**）⇒ 每条登记行的**第 4 列** = 纯整数字面量（按 **tab 切分**校验 `cells[3]` 匹配 `^0x[0-9a-f]+$` ⇒ **不得用 `$` 行尾锚**）。**R2**：**不进数据行** ⇒ 仅追加头部盲区台账段（3 个窗口 base）⇒ **不触碰任何数据行**。
- [ ] **A2（裁定落盘 + 两处 dated 前置）** ① architect 的 R1-a / R2 裁定记录**已落盘于** `.rddf/reviews/adr-099-address-map-r1-adjudication-2026-12-28.md` 的 **§5 取代段**（**唯一裁定真源** ⇒ 核对**该段**即可；⚠️ `.rddf/reviews/interconnect-address-map-sites-registration-2026-12.md` 若创建 = **审稿报告**，**不当裁定真源**）；② **G-8**（ADR-083 dated）**已落**（证据 = 第一份的 ADR diff）；③ **G-10**（ADR-099 D7 ⑩ dated，**R2 支的闭合前提**）**已落**（同上）。
- [ ] **A3（护栏自证 · 允许改动集含三处 · 如实化 P1 语义）** **R1-a 条款**：① `bash scripts/verify_address_map_single_truth.sh` **绿** **且** `--self-test` **绿**（**含新符号的投毒夹具**）；② 既有 `literal` 行未漂移（改 `_RX` / `normalize` 后逐条复核既有行的 P1 与 R-b occurrence 计数仍绿）；③ **tohost 能被 P1 命中**（`kind=derived` 的 P1 = `resolve(anchor)` 查探针表值 ⇒ 探针 MUST 打印 `kToHostAddr`）；④ **P1 语义的如实声明（不得夸大）**：`kind=derived` 的 P1 验的是「**站点引用的符号表值 == 登记期望值**」，**不是**「任意站点算式的求值」⇒ 故「站点写成 `kToHostAddr + 0x1000`」这类算式**不被现有机制抓红** ⇒ **该算式盲区 MUST 在 tsv 头部台账显式登记**（不得以「P1 源码 token 解析」这种不存在的机制冒充判别力）；⑤ **禁止**表内 `int(anchor)` 自比充当「命中」（`kind=literal` 才有该问题 ⇒ 本支不涉及）。**R2 条款**：**不涉及护栏**（仅追加 tsv 头部台账段）⇒ 本条与 R2 无交互。
- [ ] **A4（判别力 · 可真抓红的变异 · 无放行分支）** ① **格式可解析** = 护栏主检查绿；② **内容正确** = 至少 1 条**能被现有机制真抓红**的变异探针（**在合成夹具里改 `kToHostAddr` 的定义值 / 删除其引用 / 换成未登记符号** ⇒ 护栏**必红** ⇒ 还原复绿）⇒ **禁止**用「改 tsv 列」代替（那只测表内自比）⇒ **禁止**断言「`kToHostAddr + 0x1000` 会被抓红」（**该算式盲区由 A3④ 登记**）⇒ **三个变异各自命中的检查（须先确认编译成功再认红）**：① 改 `kToHostAddr` 定义值 ⇒ **P1 + P1-b 双红** ② 删除其引用 ⇒ **R-a②「已登记但不再命中」红** ③ 换成未登记符号 ⇒ **R-a② 红**；③ **禁止**「若不参与取值校验即可声明登记型」的放行分支 ⇒ **落数据行 MUST 具备 P1 取值校验**。
- [ ] **A5（护栏绿 + 簿记）** `bash scripts/verify_address_map_single_truth.sh` 绿（退出码 0）⇒ **仅表示「既有检查未回归」**（**不**表示「新增行维持了 1:1」—— 1:1 由 A1 的守恒判据承担）；`bash scripts/verify_guard_reachability.sh` 绿 · `bash scripts/verify_agents_size.sh` 绿；**本稿不新增护栏** ⇒ `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md` 护栏索引**零 diff**（**相对 `<BASE>`**）。
- [ ] **A6（允许改动集 · 带路径域的 diff 判据 · 两支允许集**并集**）** `git diff --name-only <BASE> <END> --` 的输出 ⊆ **两支允许集的并集**（**R1-a 与 R2 同批执行**，非二选一）：`.rddf/checks/address-map-sites.tsv` · `scripts/lib/address_map_single_truth.py` · `scripts/verify_address_map_single_truth.sh` · `scripts/fixtures/address_map_single_truth/**` · `examples/ch-riscv-soc-common/ch_riscv_soc_core.h`（**仅** tohost 引用化，**不动**窗口 base/size）· **+ 本 change 的簿记路径** `openspec/changes/interconnect-address-map-sites-registration-2026-12/**` · **+ 验收记录路径** `.rddf/reviews/interconnect-address-map-sites-registration-2026-12.md` ⇒ ⇒ **零** `docs/adr/**` · `include/ch-cpu/**`（**只读引用** `kToHostAddr`，**不改其定义**；引用位置在 `examples/` 内）· `include/ch-cache/**` · `include/ch-dev/**` · **零** `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`（**R2 支不碰窗口常量**，其登记只在 tsv 头部台账）· `src/**` · `tests/**`（除护栏夹具）改动。
- [ ] **A7（延后登记完备）** 本稿 §Impact 中**凡标为 `另案（backlog：…）` 的条目**均具名 slug 且非空（**按实际条数核对**）⇒ 且 `rddf doctor --category deferral-registration` 的命中数**相对本 change 实施前在当前 HEAD 实测的基线不增**（**实施前 MUST 实测并记录命中数与命令输出**；该类别是**已知警告类别**，基线登记 57 条历史命中且已被接受 ⇒ 判据是「不新增」）。
- [ ] **A8（期望值的手推依据）** R1-a 的 tohost 登记行第 4 列 MUST 注明手推依据 = **ADR-099 D5 的 tohost 判定**（`ADR-099:144` 的 `0x8001_0000`）；R2 的三个窗口 base 台账条目 MUST 注明依据 = **ADR-099 D1 的三窗口表**（`ADR-099:76-78`）⇒ 由**审稿人对照 ADR 数值**核对，**不得**从源码反抄 ⇒ **「从 `git diff` 看手写而非生成器」不是判据**（已删除）。
- [ ] **A9（排序依赖可见）** 本稿 §上游依赖 的三条排序依赖在验收报告中**逐条核对**：① G-8 / G-10 两处 dated 修订在 P0 之前完成（证据 = 第一份的 ADR diff）② 本稿与第一份对 `docs/adr/**` 的修改由同一 architect 会话串行落笔（**本稿实际零 `docs/adr/**` 改动 ⇒ 无写面冲突**）③ 延后登记不新增 doctor 计数（A7）。
- [ ] **A10（数值零变化 · 双份真相消除 · 与 A6 相容 · oracle 第 3 轮修正）** ① `ch_riscv_soc_core.h` 的 tohost 判定**语义**与 ADR-099 D5 逐字一致（写且地址 == `0x8001_0000`）② **`examples/ch-riscv-soc-common/ch_riscv_soc_core.h` 内的 tohost 槽命中判定改为引用 `ch::ch_cpu::kToHostAddr`**（该处**不再出现**同值裸字面量，且 `kToHostAddr` 的**定义值未改** = `0x80010000`）⇒ ⇒ **该目录内**的 tohost 裸字面量双份真相已消除 ⚠️ **「全仓定义点唯一」不成立且不作断言**：实测同值 `0x8001_0000` 另见于 `include/cpu/riscv/rv32i_mem_map.h:65`（`riscv::kDtcm.base` —— **旧线 D-TCM 语义域**，与 ch-riscv SoC 的 tohost 槽**语义不同**）· `examples/riscv-mini/tests/riscv-tests/env/link.ld:32`（链接脚本）· `examples/riscv-mini/tests/test_riscv_tests_soc.cpp:61`（旧线 TB 常量）⇒ ⇒ 这些**属不同语义层 / 保护面**，**不在**本条断言内（若要收敛 ⇒ 延后登记）③ **结论限定**：**tohost 槽判定的**裸字面量双份真相已消除；**三个窗口 base 的登记仍按 R2 头部台账**（其双份真相**仍在** ⇒ 由 A8 台账登记 + 延后项承接）

## Capabilities

- **不改任何 capability spec**：本稿是登记面补账 + 护栏能力扩展，**零决策内容变更**（数值零变化）⇒ `openspec/specs/**` **零 delta** ⇒ **不写** `**delta**` / `**语义要求**` 头行。
- ⚠️ **例外**：A-2 的 `_RX` / `normalize` 扩展与 ADR-083 D1-a 的「P2′ 符号清单 4 组」口径相关 ⇒ 须 architect dated 修订（**G-8，归第一份执行**）。
- **既有 capability 的可执行性提升**（**间接**）：`ch-memmapped-device` · `ch-riscv-soc-mini` · `generic-interconnect-contract` 的上游 ADR 判据（ADR-099 D7 ⑩）恢复为「已履行」⇒ **spec 内容不变**。
- **新增 capability**：**无**。

## Impact

- **正面**：
  - ADR-099 D7 ⑩ 的承重清单**逐条闭合**（R1-a 受真保护 + R2 受台账登记 + G-10 口径闭合）。
  - tohost 常量**首次进入登记表并受 P1 保护** + **双份真相消除**（数值零变化）。
  - **护栏的 P2′ 能力被真实扩展**（`_RX` / `normalize` 支持命名空间限定符号）⇒ 不只服务本批 ⇒ 后续任何「库层常量位于非 `riscv::` 命名空间」的场景都能进登记表 ⇒ **一次性投入、长期收益**。
  - 零 spec delta；改动集中在 1 个装配层头 + 1 个护栏解析器 + 1 个护栏脚本 + 1 个夹具目录 + 1 张登记表。
- **负面 / 风险**：
  - **R1-a 改的是护栏判据逻辑**（`_RX` / `normalize`）⇒ 影响**所有**既有 `literal` / `derived` 行的扫描 ⇒ **必须跑全量 `--self-test` 回归 + 复核既有 18 条 `literal` 行的 P1 与 R-b occurrence 计数**（A3②）⇒ **风险面显著大于「补 4 行」** ⇒ 这已由第 2 轮复审实测确认并如实登记。
  - **`normalize()` 的命名空间归一是全局行为** ⇒ 新增支持任何命名空间前缀 ⇒ **必须限制为显式枚举的少数几个**（禁 glob）⇒ 否则会把「任意限定名」都当地址符号 ⇒ **误命中风险** ⇒ G-8 必须写死该边界。
  - **R2 支的三个窗口 base 仍不受护栏自动校验** ⇒ 其守护依赖既有 SoC 端到端 / 窗口几何判据 + 人工 review ⇒ **须在头部台账如实写明**（A8）⇒ 不得让读者误以为「已登记 = 已被机器守住」。
  - **`kToHostAddr` 的首个引用点引入 examples → ch-cpu 的依赖** ⇒ 方向**不违反** ADR-096 D1（examples → ch-cpu，非 ch-cpu → cpu）⇒ 但该依赖须登记（防未来误判为「新耦合」）。
- **延后项登记**（deferral 登记约定 · 无目标的延后不算立项）：
  - **护栏的裸字面量命中能力扩展** ⇒ `另案（backlog：address-map-bare-literal-scan-2026-12）`。
  - **三个窗口 base 的护栏化**（探针双源 / `ch-dev` 窗口表 / 装配层取值源）⇒ `另案（backlog：ch-riscv-window-library-table-2026-12）`。
  - **既有 backlog `ch-cpu-wide-payload-protected-surface-2026-12`** ⇒ 本稿**不认领、不改其状态**。
  - ⚠️ **延后目标的判据口径**：「具名」= **文本具名**（`另案（backlog：<slug>）` 形态可 grep）⇒ **不要求**同名 improvement 文件已存在；doctor 判据 = 「**不新增**计数」。
  - ⚠️ **`另案（已登记：…）` 只表示 improvement 文件存在，**不代表已 approved**。
