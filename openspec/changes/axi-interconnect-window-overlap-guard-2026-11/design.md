# Design: AXI 互连窗口表的**两两不重叠**编译期校验

> **判据源**：`proposal.md`（AC 列表）· **本文 = 契约**。
> **架构依据**：ADR-081（**rev.3** · 待 critic 复审 · 最终口径由它裁定，见 §5）。
> **实现落点**：`include/axi4/interconnect_common.h`（helper）+ 三个互连组件（**类作用域**接入）+
> `tests/test_axi_window_overlap_guard.cpp`（AC1）+ `scripts/verify_axi_window_overlap_guard.sh`（AC2/AC3）。

---

## 1. 契约：窗口的重叠判据

### 1.1 窗口语义（**有效覆盖集** —— 不是无界半开区间）

一个窗口 `w = {base, size}` 的**有效覆盖集** = `[base, min(base + size, 2^addr_width))` 的**字节地址**：

- `size` MUST 非 0 且为 2 的幂（既有契约 `axi_window_is_valid`，`interconnect_common.h:42`）。
- `base` MUST 按 `size` 对齐（同一处）。
- ⚠️ **有效覆盖集 ≠ 无界半开区间 `[base, base+size)`**：运行期命中谓词 `window_hit` 用的是
  **掩码比较** `addr & ~(size-1) == base`（`axi_lite_crossbar.h:289-295`）⇒ ⇒
  **`base + size` 越界时命中集被截断到 `2^addr_width`，MUST NOT 回绕到低地址**。
- ⇒ ⇒ **合法窗口**（size 为 2 的幂且 base 对齐）满足 `base + size ≤ 2^addr_width`
  ⇒ ⇒ **仅** `addr_width == 64` 时 `base + size` 可**恰等于** `2^addr_width`（= 掩码命中集触顶截断）。
- ⇒ ⇒ 窗口**要么不相交，要么部分相交，要么完全包含**（半开区间 ⇒ 不存在「只差 1 字节」的相切）。

### 1.2 两窗口相交的判定（**溢出安全**）

```
axi_window_overlap(a, b) ≡
    (a.base < b.base) ? ((b.base - a.base) < a.size)
                       : ((a.base - b.base) < b.size)
```

**为什么不用 `a.base < b.base + b.size && b.base < a.base + a.size`**：

- `base + size` 在 `uint64_t` 上**可能回绕**（`axi_window_fits` 在 `addr_width == 64` 时
  **直接返回 true**，见 `interconnect_common.h:56` ⇒ 不再兜底；合法窗口可让
  `base + size` **恰等于** `2^addr_width` ⇒ 在 64 位运算下回绕成 0）⇒ ⇒
  「回绕成小值」会把**相交**误判为**不相交** ⇒ ⇒ **判据自身不可靠**。
- 「小数减大数」**恒不溢出**（差值 ≤ `UINT64_MAX`）⇒ ⇒ 与 `size` 比较即可。
- `size > 0` 已由既有契约保证 ⇒ ⇒ 差值 `== size` 时**恰好相邻**（前窗末 == 后窗首）⇒
  判为**不**相交（半开区间语义）⇒ ⇒ **相邻窗口 MUST 编译通过**（AC1 ①）。

**等价性（正确性骨架）**：`a.base ≤ b.base` ⇒ 有效覆盖集相交 ⟺ `b.base < a.base + a.size`
⟺ `b.base − a.base < a.size`（差值恒不溢出）⇒ ⇒ 与「有效覆盖集不相交」**完全等价**
⇒ ⇒ **无漏判**（不重叠必判不重叠）· **无误判**（重叠必判重叠）。

⚠️ **等价性仅对合法窗口成立**：base 非 size 对齐时，掩码比较的命中集为**空**
（`addr & ~(size-1) == base` 无解）⇒ ⇒ 该形态由既有的 `axi_window_is_valid` **先行拒收**
⇒ ⇒ 本判据只在**已通过单窗口校验**的窗口表上有意义。

### 1.3 窗口表两两不重叠

```
axi_windows_non_overlapping(windows[]) ≡
    ∀ 0 ≤ i < j < N : ¬overlap(windows[i], windows[j])
```

- `O(N²)`，N ≤ 8（现状 2 / 4 / 7 / 8）⇒ ⇒ **编译期零成本**（constexpr 求值，无运行期开销）。
- **泛型**：模板对 `AxiAddrWindow`（`base`/`size`）与 `AxiLiteMapWindow`
  （`base`/`size`/`target`）**同型可用** ⇒ ⇒ 两张表**同一套判据**（不得写两份）。

### 1.4 「优先级解码」与「不重叠」的相容性（**承重前提**）

既有解码是「**倒序循环 + `select` 覆盖**」（`axi_lite_crossbar.h:297-309`）⇒ ⇒
**窗口 0 优先**（先写入、后被覆盖）⇒ ⇒ 4×4 的 select 链（`axi_interconnect_4x4.h:282-289`）
与 2×2 的 `select(h0,false,h1)`（`axi4_lite_matrix.h:249-252`）是**同型解码的副产品**。

⇒ ⇒ **前提**：一旦两两不重叠被强制，「优先级」就**永远不会被触发** ⇒ ⇒
「窗口 0 优先」从「已定义语义」降级为「解码顺序的偶然结果」⇒ ⇒
⇒ **本 change MUST NOT 依赖优先级语义**，也 MUST NOT 引入任何依赖它的新逻辑。

⇒ ⇒ **注释订正面 = 仓内 2 处 + 补 1 处**（实测：仓内**只有 2 处**注释声明优先级语义）：
① 2×2 `axi4_lite_matrix.h:252`（`// s0 优先（窗口重叠时）`）—— 改
② crossbar `axi_lite_crossbar.h:298`（`// 窗口越靠前优先级越高`）—— 改
③ 4×4 `axi_interconnect_4x4.h:282-289`（select 链，**无注释**）—— **补** 1 处说明

---

## 2. 实现落点

### 2.1 helper（`include/axi4/interconnect_common.h`）

```cpp
// 两窗口是否相交（**有效覆盖集**语义：溢出部分不回绕到低地址）
// —— **溢出安全**（禁 base+size：addr_width==64 时它可恰等于 2^addr_width ⇒ 64 位回绕）
template <typename W>
constexpr bool axi_window_overlap(const W &a, const W &b) {
    return (a.base < b.base) ? ((b.base - a.base) < a.size)
                              : ((a.base - b.base) < b.size);
}

// 窗口表两两不重叠
template <typename W, unsigned N>
constexpr bool axi_windows_non_overlapping(const W (&windows)[N]) {
    for (unsigned i = 0; i < N; ++i) {
        for (unsigned j = i + 1; j < N; ++j) {
            if (axi_window_overlap(windows[i], windows[j])) return false;
        }
    }
    return true;
}

// 首个相交窗口对的下标（无则 −1）—— `static_assert` 的 message 不能内插
// ⇒ ⇒ 只能靠这个函数给开发者二分线索（ADR-081 D7）
template <typename W, unsigned N>
constexpr int axi_first_overlapping_pair(const W (&windows)[N]) {
    for (unsigned i = 0; i < N; ++i) {
        for (unsigned j = i + 1; j < N; ++j) {
            if (axi_window_overlap(windows[i], windows[j])) {
                return static_cast<int>(i) * 1000 + static_cast<int>(j);
            }
        }
    }
    return -1;
}
```

⚠️ **模板参数推导**：`axi_windows_non_overlapping(Map::windows)` ⇒ `W` 与 `N` 均自动推导
⇒ ⇒ 调用点 MUST NOT 显式写模板实参（写死 `N` 会让「窗口数变了」漏改调用点 ⇒ 漏检）。

⚠️ **`axi_first_overlapping_pair` 的返回形态**：**窗口下标对**（`i * 1000 + j`，−1 = 无重叠）
⇒ ⇒ 编码 MUST 唯一可解 ⇒ **上界取「窗口下标 < 1000」**（**MUST NOT** 写死「N ≤ 8」——
`SocCrossbarMap` 今天就是 8 个窗口，ADR-078 D10 还会再加 ⇒ 「≤ 8」明天就漂）。

⚠️ **已知边界（MUST 写进头注释）**：**C++23 的 `static_assert` message 不可内插**
⇒ ⇒ 该函数的返回值**没有任何通道能送进诊断** ⇒ ⇒ 它**唯一**的可达形态 = 开发者写**临时**
`static_assert(axi_first_overlapping_pair(w) == <猜测>)` 做**二分定位**（失败即「不是这一对」）
⇒ ⇒ **MUST NOT** 宣称「诊断会显示冲突的窗口对」。
⇒ ⇒ 其测试消费者 = AC1 的 ⑦⑧ 两行（⇒ 不构成死代码）。

⚠️ **`axi_window_is_valid` / `axi_window_fits` 不是泛型**（只收 `AxiAddrWindow`）
⇒ ⇒ crossbar 侧只能构造临时量（`axi_lite_crossbar.h:268` / `:271`）⇒ ⇒
**本项 MUST NOT 把这两个既有函数模板化**（那会改公开函数形态 ⇒ 取函数指针的下游会断 ⇒ 属独立 API 变更）。

### 2.2 三个组件的接入点（**类作用域**）

| 组件 | 接入形态 | 精确位置 |
|---|---|---|
| `AxiLiteCrossbar<Map, W, D>` | ⚠️ **另起一条独立的类作用域 `static_assert`**：`static_assert(axi_windows_non_overlapping(Map::windows), "axi-window-overlap-guard: ...")` ⇒ ⇒ **MUST NOT** 折进 `windows_are_valid()`（既有那条 message 是**纯中文**且**同时**覆盖「size 非 2 的幂 / base 未对齐 / 越界 / target 非法」四类 ⇒ 折进去会让 ① 诊断无 ASCII token（G2 必红）② 诊断**无法区分**「非法」与「重叠」（违反 delta 的诊断条款）） | `include/axi4/axi_lite_crossbar.h:265-282` 之后（类作用域） |
| `AxiInterconnect4x4<W, D, ID, Map>` | 既有 8 条逐窗口断言 **收敛成** `static constexpr bool windows_are_valid()` 循环（**不是**原样搬位置）+ 另起 1 条独立的重叠 `static_assert` ⇒ ⇒ 两者都在**类作用域** | `include/axi4/axi_interconnect_4x4.h:266-281` → 类作用域（`:166` 附近）|
| `AxiLiteMatrix2x2<W, D, Map>` | 同上（4 条 → `static constexpr windows_are_valid()` 循环 + 1 条独立重叠断言） | `include/axi4/axi4_lite_matrix.h:239-248` → 类作用域（`:152` 附近）|

⚠️ **`windows_are_valid()` MUST 是 `static constexpr`** ⇒ ⇒ 否则又落回「非 static 成员函数体内不被求值」的坑（事实 ⑩）。

⚠️ **循环上界 MUST 是常量 `4` / `2`**（或等价 `static_assert(std::size(Map::windows) == 4/2)`）
⇒ ⇒ **MUST NOT** 改用 `std::size(Map::windows)` —— 今天 4×4 / 2×2 是**硬下标** `Windows[0..3]` / `[0..1]`
⇒ ⇒ 「窗口数少于 4/2 ⇒ **编译错误**」是**既有契约**；改成 `std::size` 会让它**静默消失**（少给窗口的 map 变「合法」）。
⚠️ crossbar 侧本就是 `kNumWindows = std::size(Map::windows)` ⇒ ⇒ **三个组件的窗口数契约形态不同** ⇒ 收敛时**不能一刀切**。

⚠️ **三组件的诊断形态统一为「1 条单窗口 + 1 条重叠」**（不是「1 条合并」）：这样
① 重叠的诊断能命中 ASCII token；② 单窗口非法的诊断能命中**单窗口** token ⇒ AC3 的 **G7** 才有 catcher。

⚠️ **为什么 MUST 上移**（**实测**，见 proposal 事实 ⑨⑩）：

- **类作用域**的 `static_assert` 在「**仅要求完整类型**」时即被求值（`sizeof(Dut) > 0` 即可触发）
  ⇒ ⇒ 判据 TU 可用**最轻**的强制实例化手段。
- **非 static 成员函数体内**的 `static_assert` 仅在该成员函数被 odr-use 时求值
  ⇒ ⇒ 实测：4×4 / 2×2 + 非法窗口 + `sizeof(Dut) > 0` ⇒ **exit 0**（未触发）；
  改 `template class ...;`（显式实例化整个类）⇒ **exit 1**（触发）⇒ ⇒
  **真实装配路径会触发，但时机不由本仓控制**（**非**虚函数 ⇒ 不涉 [temp.inst]/11）⇒ ⇒ 判据不承重。

⚠️ **`AxiLiteCrossbar` 的 `Map::windows` 是 `AxiLiteMapWindow[]`**（带 `target`）⇒
与另两个的 `AxiAddrWindow[]` **类型不同** ⇒ ⇒ 这正是 §1.3 要求**泛型**的原因
（两套判据 = 两处真相 = 未来必然分叉）。

⚠️ **守卫文本 MUST 含纯 ASCII token**（如 `axi-window-overlap-guard`），中文仅作人读说明
⇒ ⇒ 抗 locale / 非 ASCII 编码漂移（否则 AC3 的「诊断命中」会变成**永红**）。

### 2.3 零运行期开销

helper 是 `constexpr` 且只在 `static_assert` / `constexpr` 上下文被求值 ⇒ ⇒
**不产生任何运行期代码**、不增加任何节点 ⇒ ⇒ **产物逐字节不变**（AC4/AC5 的前提）。

---

## 3. 判据面

### 3.1 AC1 —— helper 语义（`tests/test_axi_window_overlap_guard.cpp`）

`STATIC_REQUIRE` 覆盖 **6 行**（期望值**手推**，按**有效覆盖集（截断）语义**）：

| # | 关系 | `a` | `b` | 期望 |
|---|---|---|---|---|
| ① | 相邻 | `{0x0000, 0x1000}` | `{0x1000, 0x1000}` | **不**重叠 |
| ② | 分离 | `{0x0000, 0x1000}` | `{0x8000, 0x1000}` | **不**重叠 |
| ③ | 部分重叠 | `{0x0000, 0x1000}` | `{0x0800, 0x1000}` | **重叠** |
| ④ | 完全包含 | `{0x0000, 0x1000}` | `{0x0800, 0x0100}` | **重叠** |
| ⑤ | 同 base 不同 size | `{0x0000, 0x1000}` | `{0x0000, 0x0800}` | **重叠** |
| ⑥ | **溢出声判别行** | `{0xFFFF_FFFF_FFFF_FFE0, 0x20}` | `{0xFFFF_FFFF_FFFF_FFC0, 0x40}` | **重叠** |

⚠️ **第 ⑥ 行 MUST 是「两个窗口**均合法**（`base % size == 0`）**且均恰止于** `2^addr_width`，
且其中一个被另一个**完全包含**」** ⇒ ⇒ 它是 M2（`base + size` 版）的**唯一**判别行。

⚠️ **第 ⑥ 行的窗口 MUST 合法**，并 MUST 在测试里断言
`STATIC_REQUIRE(axi_window_is_valid(a) && axi_window_is_valid(b))`
⇒ ⇒ 否则会与 delta「非法窗口 MUST 由单窗口校验先行拒收」**正面冲突**，且 M2 的判别力会建立在
**非法输入**上（**实测踩中过**：`{0xFFFF_FFFF_FFFF_FFF0, 0x20}` 的 `0xF0 & 0x1F = 0x10 ≠ 0`
⇒ **非法**，且 `base + size = 2^64 + 0x10 ≠ 2^64` ⇒ 形态描述本身也自相矛盾）。

⚠️ **第 ⑥ 行的判别原理**（**实测**）：两窗口的 `base + size` **均恰为 `2^64`**（64 位回绕为 0）
⇒ 正确实现（小数减大数）判「**重叠**」· `base + size` 版判「**不重叠**」⇒ ⇒ **异答 ⇒ 有判别力**。

⚠️ 「高窗口 vs 低地址窗口」**不是**判别行 ⇒ ⇒ 两实现**同答** ⇒ ⇒ 该形态**无判别力**
⇒ ⇒ 不得用它替代第 ⑥ 行。

⚠️ **期望值禁从实现反推** ⇒ ⇒ 6 行 MUST **先由有效覆盖集语义手推**再写进测试。
⚠️ 测试注释 MUST **并列写出**「按无界半开区间语义会得到什么」⇒ ⇒ 防再次翻车
（第 ⑥ 行按无界语义会判成「相交」⇒ 与截断语义**同答** ⇒ ⇒ 差异只在**回绕实现**上暴露）。

### 3.2 AC2/AC3 —— 接线判据（`scripts/verify_axi_window_overlap_guard.sh`）

**为什么必须真编译**：helper 存在但**没接上** ⇒ 所有 TU 照旧编译 ⇒ 任何「测 helper」的用例都**恒绿**
⇒ ⇒ **判别力只能落在「接线」上** ⇒ ⇒ 必须**真调编译器**。

脚本判据：

| 判据 | 动作 | 期望 |
|---|---|---|
| **G1 接线** | 对**窗口表消费者集合**（见下）逐个断言其源码含 `axi_windows_non_overlapping(` 调用 **且** 位于**类作用域** | 命中 3 个组件 |
| **G2 拒收** | 编译一个**重叠窗口**的 TU（**含 `static_assert(sizeof(Dut) > 0, "")`**） | **编译失败**且诊断含 **ASCII token** |
| **G3 放行** | 编译一个**非重叠窗口**的 TU（同样含 `sizeof(Dut) > 0`） | **编译成功**（exit 0） |
| **G4 覆盖面** | 对消费者集合中**每个**组件各编译一条重叠 TU | 均**编译失败**且诊断含 token |
| **G5 反向面** | **新增消费者 ⇒ MUST 出现在接入清单中** ⇒ 否则红 | 见下 |
| **G7 断言生效** | 编译一个**单窗口非法**的 TU（如 `size` 非 2 的幂）⇒ ⇒ 断言**单窗口** token | **编译失败**且诊断含**单窗口** token ⇒ ⇒ 这是「断言真的在类作用域生效」的**机械化 catcher**（取代不可判的文本位置分析；M8 的唯一 catcher）|
| **G8 fixture 属性** | 检查每个 TU fixture 源码**含** `static_assert(sizeof(Dut) > 0, "")` | 全部含 ⇒ 否则红（M9 的 catcher）|
| **G6 自检** | `--self-test`：投毒（去掉任一组件的接入）⇒ 重跑 G2/G4 | MUST 转红；还原 ⇒ MUST 复绿 |

**窗口表消费者集合的识别口径**（**G1/G4/G5 的共同基础**）：

- **不能**只按字面 `Map::windows` 匹配 ⇒ ⇒ 经别名 / 转发读取窗口表的消费者会**扫不到** ⇒ ⇒ 漏接恒绿。
- ⇒ MUST 按**「该组件的窗口表来源」**识别：本仓的形态 = 组件模板参数 `Map` ⇒
  ⇒ 消费者集合 = 「**在 `include/axi4/**` 内、以 `Map::windows` 为数据源的互连组件**」
  ⇒ ⇒ 判据实现 MUST 扫描「读 `Map::windows` 的组件」**并**断言它们都在接入清单里
  （**反向面**：新增组件 ⇒ 清单 MUST 同步 ⇒ 否则红）。
- ⇒ 当前实测集合 = **3 个**（`axi_lite_crossbar.h` · `axi_interconnect_4x4.h` · `axi4_lite_matrix.h`）
  ⇒ ⇒ 风险仅在**未来新增组件** ⇒ ⇒ G5 就是为该风险设的。

⚠️ **本节的扫描与 §3.3 的扫描是两套、各管一面、互不替代**：
**本节**扫的是**窗口表的「消费者」**（读 `Map::windows` 的互连组件 ⇒ 保证「每个组件都接了守卫」）；
**§3.3** 扫的是**窗口表的「声明处」**（`windows[...] = {` ⇒ 保证「每一张表都两两不重叠」）。
⇒ ⇒ **MUST NOT** 用一条正则同时承担两个目的（两者扫的对象不同 ⇒ 会各自漏）。

**编译器调用形态**（**已实测可用**）：

```bash
"${CXX:-g++}" -std=c++23 -fsyntax-only -w \
    -I"$REPO_ROOT/include" -I"$REPO_ROOT/include/core" \
    -I"$REPO_ROOT/include/ast" -I"$REPO_ROOT/include/utils" \
    "$TU"
```

- `-fsyntax-only` ⇒ **不链接** ⇒ ⇒ **且 `include/**` 内不含 `gmp.h` / `mpfr.h`**
  （这两点是两件事：不链接只免了 `-lgmp -lmpfr`；不带头是因为互连头不依赖 `bv/`）⇒ ⇒ 护栏**快**（秒级）。
- `-w` ⇒ 抑制仓内既有告警（`printf_format` 的 `-Wformat-security`）⇒ ⇒ 判据只看**成败**。
- ⚠️ 编译器缺失 ⇒ **fail-closed**（红 + 明确消息），**不得**静默跳过
  （否则「护栏从未真正跑过」会伪装成绿）。

⚠️ **TU 的构造 MUST 与被测组件无关地保持合法**（除窗口表本身）⇒ ⇒
TU 只 include 被测头 + 定义一张 `Map` + `using Dut = ...` + **`static_assert(sizeof(Dut) > 0, "")`**
⇒ ⇒ 「编译失败」只可能来自窗口表 ⇒ ⇒ G2/G4 的失败原因唯一。

### 3.3 AC4/AC5 —— 零行为变化

- 仓内**全部**窗口表（**发现式扫描**产出，当前 **6 张**）全部两两不重叠 ⇒ ⇒ **零处需改动**
  ⇒ ⇒ 「照旧编译」本身就是判据（**编译失败 ⇒ 红**）。
  ⚠️ 清单 MUST 由**发现式扫描**产出（`git grep "windows\[.*\] *="` over `include/ src/ examples/ tests/`）
  ⇒ ⇒ **不得硬编码计数**（ADR-078 D10 落地后 `CrossTestMap` 会增第 8 个**窗口** ⇒ **表数仍 6**
  ⇒ ⇒ 硬编码「第 8 张表」之类的计数必漂移）。
  ⚠️ **本节的扫描与 §3.2 的扫描是两套、各管一面、互不替代**：
  本节扫的是**窗口表的「声明处」**（`windows[...] = {` ⇒ 用来保证「每一张表都两两不重叠」）；
  §3.2 扫的是**窗口表的「消费者」**（读 `Map::windows` 的互连组件 ⇒ 用来保证「每个组件都接了守卫」）。
  ⇒ ⇒ **MUST NOT** 用一条正则同时承担两个目的（两者扫的对象不同 ⇒ 会各自漏）。
- 运行期行为**逐位不变**：helper 不进运行期 ⇒ ⇒ 端口面 / 路由 / 仲裁 / DECERR 全部不受影响。
- mini 线零影响：`ctest -LE perf` 全绿 + `scripts/verify_examples_rtl_sim.sh` 绿
  + 顶层端口表逐字相等。

---

## 4. 变异清单（**判别力自证** —— 每条 MUST 转红；无效变异 MUST 如实登记）

| # | 变异 | MUST 转红的判据 | 备注 |
|---|---|---|---|
| **M1** | helper 的「相邻」判定写成 `<=`（`b.base - a.base <= a.size`） | AC1 ① | 最易错的一格 |
| **M2** | helper 改成 `a.base + a.size > b.base`（64 位回绕版） | **AC1 ⑥**（**唯一**判别行） | ⚠️ **实测**：①「高窗口 vs 低地址」**同答** ⇒ **无判别力** ⇒ 不得用作判别行；②「两个都靠近上界、较小者恰止于 `2^addr_width`」**异答** ⇒ **有判别力** ⇒ ⇒ 第 ⑥ 行 MUST 是② |
| **M3** | 去掉 `AxiLiteCrossbar` 的接入 | G2 | 只接一半 ⇒ 必红 |
| **M4** | 去掉 `AxiInterconnect4x4` 的接入 | G4（4×4 那条） | 同上 |
| **M5** | 去掉 `AxiLiteMatrix2x2` 的接入 | G4（2×2 那条） | 同上 |
| **M6** | helper 从 `constexpr` 改成普通函数 | **编译失败**（`static_assert` 上下文不可用）⇒ ⇒ G2/G4 的失败原因变样 ⇒ ⇒ **MUST 显式检查诊断命中 token**，否则 M6 会被误判为「G2 通过」 | ⇒ ⇒ G2/G4 MUST 断言**诊断文本命中 token**，不只看「编译失败」 |
| **M7** | **守卫留在非 static 成员函数体内**（4×4 / 2×2 不收敛上移），而 TU **按 T3.2 已强制实例化**（含 `sizeof(Dut) > 0`） | ⚠️ **TU 会编译成功**（成员函数体未被 odr-use ⇒ 断言不求值）⇒ ⇒ **G2 的「MUST 编译失败」即转红 ⇒ 有判别力** | ⚠️ **实测**：4×4 / 2×2 + 非法窗口 + `sizeof(Dut) > 0` ⇒ exit 0 ⇒ ⇒ 正是「G2 期望失败却成功」的形态 |
| **M8** | 把 2×2 / 4×4 的既有逐窗口断言**留在**成员函数体内（收敛上移被回退） | **G7（单窗口非法 TU）恒绿** ⇒ ⇒ G7 是它的**机械化 catcher** | ⇒ ⇒ **G7 取代**不可判的「文本位置分析」 |
| **M9** | **TU 去掉 `static_assert(sizeof(Dut) > 0, "")`**（退回「仅类型别名」） | ⚠️ **全部 G2/G4/G7 恒绿**（类作用域断言不求值）⇒ ⇒ 登记为**「无判别力」⇒ MUST 由 G8（fixture 必含该断言）堵住** | **实测**：crossbar + 非法窗口 + 仅 `using Dut=...` ⇒ exit 0 |

⚠️ **M6 的教训**：「编译失败」这个信号**不唯一** ⇒ ⇒ 所有「期望编译失败」的判据 MUST 同时断言
**失败原因**（诊断文本命中 ASCII token）⇒ ⇒ 否则任何编译错误都会伪装成「守卫生效」。

⚠️ **M7 / M8 / M9 的教训**：**「接线存在」不等于「接线承重」**，也**不等于「断言被求值」** ⇒ ⇒
⇒ G1 断言**调用点存在**；**G7** 断言**断言真的生效**（用「单窗口非法 ⇒ 必须编译失败」机械化证明，
取代不可判的文本位置分析）；**G8** 断言 **TU fixture 必含 `static_assert(sizeof(Dut) > 0, "")`**
（否则 M9 恒绿）。

⚠️ **变异纪律**（仓内 AGENTS.md）：① MUST 用**原始写法**还原 ② 每条变异 MUST 先确认**仍能编译**
（编译失败 ⇒ 跑的是旧状态 ⇒ 假绿）③ 「还原源码」≠「复原」⇒ ⇒ 还原后 MUST **重建**并重跑
④ 无效变异 MUST 如实登记。

### 4.1 实测结论（2026-11-30 · C3 批 · 基线 `89f6e34`+`7dbc339`+`552ee93`）

每条变异 = 改源码 → 确认改动生效 → 跑指定判据 → **原始写法还原** → 重建 → 复跑绿。

| # | 实际改法 | 实测结果 | 结论 |
|---|---|---|---|
| **M1** | `axi_window_overlap` 的两处比较 `<` → `<=` | `test_axi_window_overlap_guard` 编译失败，诊断 `!axi_window_overlap(kAdjacent[0], kAdjacent[1])`（AC1 ①）；还原后重建 + 3 用例全过 | **有判别力** |
| **M2** | helper 改为 `(a.base + a.size > b.base) && (b.base + b.size > a.base)` | 编译失败**且仅**一行：`axi_window_overlap(hi_a, hi_b)`（AC1 ⑥）⇒ ①–⑤ 全部仍通过 | **有判别力，且 ⑥ 是唯一判别行**（与 §3.1 声明一致） |
| **M3** | `axi_lite_crossbar.h` 的接入换 `true` | guard exit 1：G1（无调用点）+ G4 `bad_crossbar.cpp 本应编译失败却成功` | **有判别力** |
| **M4** | `axi_interconnect_4x4.h` 同上 | guard exit 1：G1 + G4 `bad_interconnect_4x4.cpp … 却成功` | **有判别力** |
| **M5** | `axi4_lite_matrix.h` 同上 | guard exit 1：G1 + G4 `bad_matrix_2x2.cpp … 却成功` | **有判别力** |
| **M6** | helper 去 `constexpr` | guard exit 1：G2/G4 **全部**报 `编译失败但诊断未命中 token ⇒ 失败原因不符`；G3 三条放行 TU 亦转红 | **有判别力**（且证明「只查 exit code」会被骗过） |
| **M7** | 4×4 的两条守卫移回 `decode_addr` 体内（`windows_are_valid()` 保留在类作用域但无调用者） | guard exit 1：G4 `bad_interconnect_4x4.cpp 本应编译失败却成功`（TU 已含 `sizeof(Dut) > 0`，成员函数体未 odr-use ⇒ 断言不求值） | **有判别力**（G2/G4 抓到） |
| **M8** | 只把**单窗口**断言移回成员函数体（重叠守卫仍在类作用域） | guard exit 1：**仅** G7 `single_bad_interconnect_4x4.cpp 本应编译失败却成功`；G2/G4 保持绿 | **有判别力，且与 M7 可区分**（G7 是该形态的唯一 catcher） |
| **M9** | 去掉 `bad_crossbar.cpp` 的 `static_assert(sizeof(Dut) > 0, "")` | 手工 `-fsyntax-only` 编译 **exit 0**（重叠表通过）⇒ G2/G4/G7 该形态下**恒绿**；guard 同时报 G8 `缺少强制实例化断言` | **无判别力**（如实登记）⇒ 由 **G8** 堵住（fixture 属性可判） |

⚠️ **M9 的边界**：G8 只保证**仓内夹具**含强制实例化；仓外审计者若按「仅类型别名」写 TU，
仍会得到假绿 ⇒ 该形态**不可**在仓内机械化（只能靠夹具属性约束 + 文档说明，见 §3.2 的 TU 构造条款）。

⚠️ **M7 的第一次尝试（如实登记）**：先误把 `windows_are_valid()` 函数体一并删掉 ⇒ 非重叠 TU 亦编译失败
（缺陷形态是「函数不存在」而非「断言未求值」）⇒ 判据信号**不唯一**。按纪律重做（只移断言、保留函数）
后得到上表结论 ⇒ ⇒ 「变异 MUST 先确认改动**含义**生效，而不只是编译失败」是 M6 教训的同族。

---

## 5. ADR-081 的口径与退路

| 口径 | 内容 | 代价 |
|---|---|---|
| **A（推荐 · ADR rev.3 采纳）** | **三个组件统一**拒收重叠窗口表（**类作用域**） | 移除 2×2 的**未定义行为**（重叠的解未被任何规范性契约定义）⇒ 公开面登记 + 迁移指引 |
| **B** | 只管 crossbar + 4×4，2×2 保留「s0 优先」 | 「窗口表」一个概念**两套口径**；2×2 仍可静默错路由 ⇒ **MUST 显式登记为已知边界** |

⇒ ⇒ **默认按 A 实现**；若 ADR-081 最终裁 B ⇒ ⇒ **只去掉 §2.2 表中 2×2 那一行接入**
+ §1.4 的注释订正只剩 2 处 + AC6 改为「登记『2×2 保留 s0 优先语义』的说明」⇒ ⇒ 其余不变。

---

## 6. 公开面变更

| 项 | 变化 | 登记 |
|---|---|---|
| `axi4::axi_window_overlap` / `axi4::axi_windows_non_overlapping` / `axi4::axi_first_overlapping_pair` | **新增**公开符号（纯 constexpr） | `public-api-surface.md`「新增公开符号」节 |
| `AxiLiteMatrix2x2` | **收窄**一个从未被使用的合法配置（口径 A 时） | `public-api-surface.md`「行为变更」节 + `docs/CHANGELOG.md` |
| 三个互连组件的**端口面 / 运行期行为** | **零变化** | — |
| `include/axi4/AGENTS.md`「互连层」**适用对象** | 补 `AxiLiteCrossbar`（**既有遗漏**，见 proposal 事实 ⑬） | 同文件 |
| 主 spec `axi-interconnect-routing` 的**适用对象** | 同上（按 `## Purpose` 修改通道处理） | `openspec/specs/...` |

⚠️ **主 spec 适用对象的落点（T5.4② · 实测后订正）**：`## Purpose` **只能归档后**由
`skip_specs: true` 的载体型 change 修改 ⇒ 本 change（4 条 ADDED delta）**不可**改它。
follow-up 已登记为 **`.rddf/checks/openspec-spec-debt.tsv` 的 `kind=obs` 行 O8**
（capability = `axi-interconnect-routing` · owner = planner · trigger = 本 change 归档后）。
⚠️ **为什么不是 `arch-residual-registry.md`**：该表的键 = `(台账, section, id)`，其护栏
`verify_arch_ledger_residuals.sh` 的台账路径**硬编码**为
`docs/architecture/2026-11-02-hierarchical-rtl-output.md` §7 ⇒ ⇒ 主 spec 的 Purpose 修正
在那张表里**没有台账行可锚**（登记成无主行 = 不可双向核对）。同类先例
（`openspec-purpose-placeholders-2026-11`）实际落的也是**既有残留登记表** = 本 tsv ⇒ ⇒
两处判据口径在本批统一到 tsv（**机器判**：capability 存在 + owner/trigger 非空）。

---

## 7. 已知边界与盲区（如实登记）

1. **编译期拒收是唯一防线**：运行期解码在重叠形态下**仍**按窗口顺序选一个 ⇒ ⇒
   本 change **不**改变运行期行为 ⇒ ⇒ 该形态在**编译期已被拒收** ⇒ ⇒ **不可达**
   ⇒ ⇒ 「MUST NOT 静默按窗口顺序选中」**不是**本 change 的条款（那是**不可满足**的条款 ⇒ 不得进 spec）。
2. **只管重叠，不管覆盖度**：哪些地址段**没被任何窗口覆盖**（⇒ 访问落到 DECERR）**不在本项**。
3. **不校验跨组件的窗口语义一致性**：mini SoC / full SoC / full 互连三张表之间的**语义**关系
   属 SoC 装配层。
4. **`addr_width == 64` 的边界**：既有 `axi_window_fits` 在该宽度下**恒真**（fact ②）⇒ ⇒
   本判据按**有效覆盖集（截断）**语义判定 ⇒ ⇒ 两者**互补**，**不重复也不冲突**。
5. **判据的编译判据是秒级的** ⇒ ⇒ 它**不能**替代完整构建的 ctest ⇒ ⇒ AC5 仍需全量构建 + `ctest`。
6. **等价性仅对合法窗口成立**（base 非对齐 ⇒ 掩码命中集为空）⇒ ⇒ 该形态由既有单窗口校验先行拒收。
