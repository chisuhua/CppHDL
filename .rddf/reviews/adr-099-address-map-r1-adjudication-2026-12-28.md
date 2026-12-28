# architect 裁定记录：ADR-099 D7 ⑩ 地址常量登记的落地路径（R1 分支的细化）

> **角色**：architect（用户 2026-12-28 授权「自主裁决」）
> **关联**：`docs/adr/ADR-099` D7 ⑩ · `docs/adr/ADR-083` D1-a/D3/P3 · `.rddf/improvements/interconnect-address-map-sites-registration-2026-12.md`（R1 分支）· `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §2 SF-2
> **结论**：**采纳 R1，但拆为 R1-a / R1-b 两档**（R1-a = tohost，R1-b = 三个窗口 base）—— 二者的**可实施性不同**，原 R1 的「统一用既有 `kind=derived`」表述对 R1-b **不成立**。

---

## 1. 触发：R1 分支的内部裂口

用户 2026-12-28 裁定第二份走 **R1**（源码引用具名常量 + 既有 `kind=derived`）。architect 复核时发现：**R1 对 4 个目标站点中的 3 个不成立**。

### 1.1 实测事实

| # | 事实 | 证据 |
|---|---|---|
| ① | **tohost 有现成的库层常量** | `include/ch-cpu/riscv/rv32i_mem_map.h:12` = `inline constexpr uint32_t kToHostAddr = 0x80010000u;` ⇒ 装配层 `ch_riscv_soc_core.h:138` 只是**没引用它**而写了裸字面量 ⇒ **R1-a 成立**（改引用即可，探针 `-I"$inc"` 已覆盖 `include/`） |
| ② | **三个窗口 base 没有库层表** | `include/ch-dev/**` 与 `include/ch-cache/**` 内 **0 命中** `0x8000'0000` / `0x1000'0000` / `0x4000'0000` ⇒ 窗口几何**只存在于装配层** `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h:14-16` ⇒ **不存在可被 `resolve()` 解析的库层表表达式** ⇒ `kind=derived` 的第 5 列**填不出来** ⇒ **P1-b 必红** |
| ③ | **探针的取值源是「库层表」** | `scripts/fixtures/address_map_single_truth/table_values.cpp` 只 `#include "cpu/riscv/rv32i_mem_map.h"` 并 print `riscv::k*`；`resolve()`（`address_map_single_truth.py:200-217`）从**探针编译结果**取库层表值 ⇒ 未被探针 print 的常量 ⇒ `resolve()` 返回 `None` ⇒ **P1-b 判定 `table_value is None` ⇒ 红** |
| ④ | **探针编译只带 `-I"$inc"`** | `scripts/verify_address_map_single_truth.sh:81` = `"$CXX" $CXXFLAGS -I"$inc" "$PROBE_SRC"` ⇒ **不覆盖 `examples/`** ⇒ 探针 include 装配层头**还需扩编译 include 路径** ⇒ 这是**探针定位的扩张**，不是「顺手加一行」 |
| ⑤ | **窗口几何不得进 `ch-dev`** | ADR-099 D4「通用性原则」：「`ch-dev` **不得**含任何 SoC 专属语义 ⇒「tohost 命中判定」「装载窗口」等 SoC 语义**落在 `examples/ch-riscv-soc-common/` 装配层**」⇒ ⇒ 把窗口 base 放进 `ch-dev` **被 ADR-099 D4 明确排除** ⇒ 「建 ch-dev 窗口常量表」这条路**不成立** |
| ⑥ | **ADR-083 的相关纪律** | `:97` 「符号集是【显式清单】，**MUST NOT 用 glob**」· `:100` 符号清单（4 组）外置在**已归档 change 的 `design.md` §1.3**（历史记录不回改）· `:77` 「`kind` 的 **6 值枚举**与逐值必填项 = 本项 change 的 `design.md` §1.2 schema 表」· `:135` 「**P3（登记下游 MUST 用派生表达式或登记为 P1 的字面量）** —— 保留（治『同值字面量』的登记形态）」 |

### 1.2 结论

- **R1-a（tohost `0x8001_0000`）**：**成立且成本最低** ⇒ 引用 `ch::ch_cpu::kToHostAddr` + 探针加 `#include "ch-cpu/riscv/rv32i_mem_map.h"` + 一行 print ⇒ 既有 `kind=derived` 的 **P1 + P1-b** 完整闭合 ⇒ **且顺带消除「裸字面量 ↔ 库层常量」的双份真相**（数值零变化）。
- **R1-b（三个窗口 base）**：**原 R1 表述不成立**。要让它们受 P1 + P1-b 保护，**必须**给探针一个**装配层取值源** ⇒ 即**扩张 ADR-083 的探针定位**（从「库层表」到「库层表 + SoC 装配层窗口几何」）⇒ **需 ADR-083 的 dated 修订**（新决策，不可由实施方默认）。
- ⇒ ⇒ **原 R1 的「4 个站点统一走 `kind=derived`」必须拆档**；否则实施方会在 R1-b 上撞 P1-b 红，且**无合法出路**（建 `ch-dev` 窗口表被 ADR-099 D4 排除；退 `kind=literal` 则 P1-b 按 ADR-083:84-86 对字面量站点**不闭合**）。

---

## 2. 裁定

### 2.1 R1-a（tohost）—— 直接采纳

- **做法**：`examples/ch-riscv-soc-common/ch_riscv_soc_core.h:138` 的 tohost 判定改为引用 `ch::ch_cpu::kToHostAddr`（**值不变** = `0x8001_0000`）。
- **护栏**：`scripts/fixtures/address_map_single_truth/table_values.cpp` 增加 `#include "ch-cpu/riscv/rv32i_mem_map.h"` + `CH_PRINT("kToHostAddr", ch::ch_cpu::kToHostAddr);` ⇒ `resolve("ch::ch_cpu::kToHostAddr")` 可解析 ⇒ **P1-b 闭合**。
- **登记表**：`.rddf/checks/address-map-sites.tsv` 按 `kind=derived` 登记 1 条（第 5 列 = `ch::ch_cpu::kToHostAddr`）。
- **数值零变化**：ADR-099 D5 的 tohost 判定语义逐字不变。

### 2.2 R1-b（三个窗口 base）—— **须 ADR-083 dated 修订方可实施**

- **做法（待裁定后执行）**：三个窗口 base 提为**装配层 `inline constexpr`**（`examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`）+ 探针**扩为双源**（增加对**该单一装配层头**的 include + 相应 `-I` 路径 + 三行 print）。
- ⚠️ **探针扩展的边界（硬约束 · 防止探针变成「第二份地址真相」）**：
  - 扩展**只允许**「**SoC 窗口几何常量**」这一组，**且必须显式枚举**（与 ADR-083 D1-a §1.3「MUST NOT 用 glob」一致）⇒ **禁止**让探针 include 任意装配层头或扫描任意符号；
  - 探针的 include 路径扩展**只允许**指向 `examples/ch-riscv-soc-common`（**不得**扩到 `examples/` 整体）；
  - 探针**仍是「编译期常量取值打印器」**（非产品代码 · 不参与构建）⇒ 定位不变，只是**取值源集合**显式扩展。
- **ADR-083 dated 修订的必备内容**（architect 落笔）：
  1. 探针取值源 = **库层地址表** ∪ **SoC 窗口几何常量（显式枚举，1 组）**；
  2. 探针编译 include 路径追加 `examples/ch-riscv-soc-common`（**明确列举，不扩到 `examples/` 整体**）；
  3. 原 `design.md` §1.2（`kind` 6 值枚举）与 §1.3（符号清单 4 组）**外置于已归档 change ⇒ 不回改** ⇒ 本 dated 修订**声明**其被本 addendum **扩展/取代**的部分（`kind` 值域**不变**；符号清单新增第 5 组）；
  4. **明写「探针不得成为任意装配层取值源」**（防止该扩展被后续当作先例无限扩张）。
- **若该 dated 修订不落** ⇒ R1-b **无合法出路** ⇒ 此时 **R1-b 的 3 个窗口 base MUST 退化为 R2 式处理**（tsv 头部盲区台账具名登记 + 显式声明「P1-b 对这 3 条不闭合」+ 由 ADR-099 D1 的窗口几何判据与既有 SoC 端到端判据守护）⇒ **不得**用 `kind=literal` 冒充完整链路（ADR-083:84-86 明写字面量站点的 P1-b **不闭合**）。

### 2.3 归属澄清（并入 ADR-099 的 dated 修订）

- 三个 SoC 窗口 base/size 是 **ADR-099 D1 的 SoC 产品形态载体** ⇒ 归属**装配层**（`examples/ch-riscv-soc-common/`）⇒ **不是库层表** ⇒ ⇒ ADR-099 D1 须补一句归属说明（防止下游误以为窗口几何应下沉到库层、或误放进 `ch-dev` ⇒ 后者被 D4 明确排除）。

---

## 3. 本裁定对两份 improvement 的影响（**执行方须知**）

| 对象 | 影响 | 归属 |
|---|---|---|
| `interconnect-address-map-sites-registration-2026-12.md`（R1 分支） | **R1 必须拆为 R1-a / R1-b**；A1 的「4 个站点全部落表」改为「**R1-a 1 条必落** + **R1-b 3 条在 dated 修订落后方可落**（否则走 R2 式头部台账）」；A3 的「4 个站点每个都能被 P1 命中」同此拆分；A6 允许改动集**新增** `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`（已在）与探针编译命令（`.sh`）的 `-I` 扩展 | **planner**（`.rddf/improvements/**` 属 planner 写集 ⇒ architect 不代改） |
| `adr-092-102-governance-alignment-2026-12.md` | 新增 **G-8** = 「ADR-083 探针取值源扩展的 dated 修订（显式枚举 + 边界约束）」+ 新增 **G-9** = 「ADR-099 D1 的窗口几何归属澄清」⇒ 两者**均属 architect 落笔** ⇒ 纳入 A11 白名单与 A13 审稿范围 | **planner** 登记 → **architect** 落笔 |
| ADR-083 / ADR-099 正文 | G-8 / G-9 的 dated 修订 | **architect**（本角色 · `docs/adr/**` 在写集内） |

⇒ ⇒ **执行顺序**：① planner 修订两份 improvement（登记 G-8/G-9 + 拆 R1-a/R1-b）→ ② architect 落 G-8/G-9 的 ADR dated 修订并双审 → ③ builder 执行 R1-a（+ R1-b，视 ② 结果）。

---

## 4. 本裁定的证据（可复核）

```
grep -n "kToHostAddr" include/ch-cpu/riscv/rv32i_mem_map.h
grep -rn "0x8000'0000\|0x1000'0000\|0x4000'0000" include/ch-dev/ include/ch-cache/        # 0 命中
grep -n "table_values\|CXXFLAGS\|-I" scripts/verify_address_map_single_truth.sh             # :21/:81
sed -n '200,217p' scripts/lib/address_map_single_truth.py                                   # resolve()
grep -n "显式清单\|MUST NOT 用 glob\|P3（登记下游" docs/adr/ADR-083-axi-address-map-single-truth-closure.md   # :97/:135
grep -n "通用性原则" docs/adr/ADR-099-ch-riscv-soc-product-shape-and-onchip-devices.md      # :108
```

---

## 5. 取代段（2026-12-28 · architect · **本段取代上文 §1–§4 的 R1-b 主路结论**）

> **本段是本文件的最终真源**（§1–§4 保留为**过程记录**，凡与本段冲突之处**以本段为准**）。

### 5.1 被取代的内容

| 上文位置 | 原结论 | **终裁** |
|---|---|---|
| §1 结论行（`:5`） | 「拆为 **R1-a / R1-b** 两档」（R1-b = 三个窗口 base） | **拆为 R1-a / R2 两支** —— **R1-b 这一档被撤销** |
| §2.2「分支 R1-b」（`:43-53`） | R1-b 主路 = 装配层提常量 + **探针扩双源**（include `examples/ch-riscv-soc-common`） | **撤销** ⇒ 三个窗口 base 走 **R2**（tsv 头部盲区台账具名登记，零护栏改动、零源码改动） |
| §2.2 末尾「若该 dated 修订不落 ⇒ R1-b 退化为 R2」 | 以 dated 修订为前提 | **前提取消** ⇒ R1-b **无条件**走 R2（不因 dated 修订是否落而变） |
| §3 表「A6 允许改动集新增 `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`」（`:65`） | R1 允许改 `win_map.h` | **撤销** ⇒ `ch_riscv_soc_win_map.h` **不在**任何允许改动集内（R2 不碰窗口常量） |
| §4 执行顺序（`:69`）「builder 执行 R1-a（**+ R1-b，视 ② 结果**）」 | R1-b 视裁定结果执行 | **撤销** ⇒ builder 执行 **R1-a + R2 两支同批** |

### 5.2 终裁（两支同批交付）

- **R1-a（tohost `0x8001_0000`）** = **护栏能力扩展**：
  1. `examples/ch-riscv-soc-common/ch_riscv_soc_core.h:138` 的 tohost 命中判定改为引用**已存在**的 `ch::ch_cpu::kToHostAddr`（`include/ch-cpu/riscv/rv32i_mem_map.h:12` = `0x80010000u`）⇒ **数值零变化**；
  2. `scripts/lib/address_map_single_truth.py`：**P2′ 符号清单新增第 5 组**（`ch::ch_cpu::kToHostAddr`）· **`normalize()` 支持命名空间限定名归一** · `_RX` 增该符号的**限定名**匹配（保留 `(?<!:)` 约定）⇒ ⚠️ **仅扩 `ADDRESS_SYMBOLS` 不足**（`_RX` 与它互不派生）；
  3. `scripts/verify_address_map_single_truth.sh`：`reset_tree()` 铺底 `include/ch-cpu/riscv/rv32i_mem_map.h`（探针编译的 `-I"$inc"` 已覆盖 `include/` ⇒ **不扩** `build_probe` 参数）+ 新符号的投毒夹具；
  4. `scripts/fixtures/address_map_single_truth/table_values.cpp`：打印 `ch::ch_cpu::kToHostAddr`；
  5. `.rddf/checks/address-map-sites.tsv`：**新增 1 条 `kind=derived`**（第 3 列归一锚 = `kToHostAddr`，**不带** `ch::ch_cpu::` 前缀 ⇒ 与 `.py:234/:437` 的归一后键一致；第 4 列 = `0x80010000`；第 5 列 = `ch::ch_cpu::kToHostAddr`）· **保留**既有 `tsv:24` 的 `kind=definition` 行（**不新增 / 不重复**）。
- **R2（三个窗口 base）** = **tsv 头部盲区台账段**逐条具名登记（文件:行号 + 期望值 + 「P2′ 不覆盖裸字面量」+ 「取值由既有 SoC 端到端 / 窗口几何判据守护」）⇒ **零护栏改动、零源码改动**；**其闭合前提 = ADR-099 D7 ⑩ 的口径 dated 修订（G-10，归 `adr-092-102-governance-alignment-2026-12` 执行）**。

### 5.3 R1-b 被撤销的理由（保留记录）

窗口几何**只存在于装配层**（`examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h:14-16`；`include/ch-dev/**` 与 `include/ch-cache/**` 内 0 命中）⇒ **无库层表** ⇒ `kind=derived` 第 5 列填不出 ⇒ **P1-b 必红**。三条补救路均劣于 R2：① 建 `ch-dev` 窗口常量表 ⇒ 违反 **ADR-099 D4**（「`ch-dev` **不得**含任何 SoC 专属语义」）+ 制造**第二套地址常量来源**；② 探针扩为「库层 + 装配层」双源 ⇒ 属 **ADR-083 探针定位的扩张**（从「库层表」到「库层 + SoC 装配层」）+ self-test 合成树须铺 `window_desc.h → ch.hpp` 依赖链（`window_desc.h:8-11`）⇒ 属架构扩张，不属「登记面补账」边界；③ 退 `kind=literal` ⇒ **ADR-083:84-86** 明写「P1-b 对字面量站点**不闭合**」。

### 5.4 裁定真源与引用

- **本文件（§5 取代段）= R1-a / R2 裁定的唯一真源**。
- 两份 improvement **须显式引用本文件**为裁定依据（`.rddf/improvements/interconnect-address-map-sites-registration-2026-12.md` 的 A2① / `.rddf/improvements/adr-092-102-governance-alignment-2026-12.md` 的 G-8 / G-10 落点）。
- ⚠️ **`.rddf/reviews/interconnect-address-map-sites-registration-2026-12.md`（若创建）= 审稿报告**，**不当裁定真源** ⇒ 裁定记录一律指本文件。
- **G-8 的探针边界口径（写准）**：探针取值源扩展**仅限「库层内」**（新增 `include/ch-cpu/riscv/rv32i_mem_map.h` 的 `kToHostAddr`）⇒ **硬禁止**：探针 include 扩到 `examples/` 整体、探针成为**任意装配层取值源**、或以 glob 扩展符号集。
