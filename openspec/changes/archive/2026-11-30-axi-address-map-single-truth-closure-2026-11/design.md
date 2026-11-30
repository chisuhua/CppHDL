# Design: 地址映射的**单一真相**收口（护栏为主 · 不引自动分配 · 不生成窗口表）

> **Change**：`axi-address-map-single-truth-closure-2026-11`
> **架构依据**：**ADR-083**（`docs/adr/ADR-083-axi-address-map-single-truth-closure.md` ·
> **Accepted rev. 2026-11-30** · 决策面 **D1–D6 不变** · 实施形态修订 **L1–L7**）
> **契约源**：`proposal.md` 的 **AC1–AC8** ↔ ADR-083 的 **V1–V10**（映射见 §5）
> **性质**：**纯 tooling**（不改任何产品代码 · 零运行期行为变化 · 零公开符号变化）
>
> ⚠️ **本文件是 ADR-083 的「证据与推导」载体**（ADR §6 第 7 条强制搬家 · **2026-11-30 已执行**）：
> ADR-083 的四处可枚举清单 —— ① §1.1 的 **14 条实测事实表** ② D1-a 的**登记表 schema 表**
> ③ P2′ 的**符号清单表** ④ **变异表** —— **已下沉到本文件**（`§2` / `§1.2` / `§1.3` / `§4`），
> ADR 侧**只留决策摘要 + 指针**（原四张表**已从 ADR 删除**，不再并存）。
> ⇒ ⇒ **本文件的 §1.2 / §1.3 / §2 / §4 是这四处的单一真相**。
> ⚠️ **行数目标已由用户 2026-11-30 裁决放弃**（变体 A：只搬上述四处，不追加「V1–V10 下沉」之刀）
> ⇒ ⇒ ADR-083 定稿 **402 行**（> 250），残余**经裁决接受**；该取舍记录在 ADR §6 第 7 条与
> `.rddf/reviews/ADR-083-axi-address-map-single-truth-closure.md` §7。

---

## 1. 契约：把「表 → 下游」的一致性变成**可机械判**

### 1.1 单一真相（库层表）是什么

- **生产路径的单一真相 = `include/cpu/riscv/rv32i_mem_map.h`**
  ⇒ `kMmioBase` + `kMmioSegmentBytes` ⇒ **8 段顺延派生** + **11 条**编译期断言。
- ⇒ ⇒ **本项不改它**（ADR-083 D2：既有 base/size 是**已登记的公开契约** + 下游期望值是**手推判据**
  ⇒ ⇒ 自动改判据 = 消灭判别力）。
- ⇒ ⇒ **本项要守的是「下游引用了它之后有没有跟上」**，不是「它本身对不对」。

### 1.2 登记表 schema（**从 ADR-083 D1-a 搬来的单一真相**）

- **登记表落点**：`.rddf/checks/address-map-sites.tsv`（⇒ 否则 P2′ 扫到自己的期望值 ⇒ **自指**）。
- **列** = `kind, 文件, 符号/行锚, 期望值, 对应库层表表达式`
  ⇒ ⇒ ⚠️ **第 5 列按 `kind` 条件必填，不是「每行都有」**：

| `kind` | 含义 | 必填 |
|---|---|---|
| `derived` | 站点文本**就是**库层表达式（如 `riscv::kGpio.base`） | 站点 + 期望值（第 5 列可省 —— 与站点同文）|
| `literal` | 站点是**裸字面量**（如 `0x80102004`） | 站点 + 期望值 + **第 5 列 MUST 填** |
| `size_exempt` | 仅尺寸用途的合法引用 | 站点 + **理由**；⚠️ **MUST NOT 是 `.base`** |
| `none` | 无库层表达式可填（如 `ADDR_NULL_BASE` 的 `0x0`，`address_decoder.h:67`） | 站点 + **理由** |
| `definition` | **库层表自身**（P2′ 的派生排除 ①） | 文件（**只此一个**）|
| `guard` | **分析器自身**（P2′ 的派生排除 ②） | 文件 |

- ⚠️ **期望值列 MUST 纯整数字面量**（`0x80102000` 形态）⇒ 出现**标识符 / `+` / `.base` / `.size` ⇒ 红**
  —— 这是「必须手写」的**机械代理**（生成出来的必然是标识符或表达式）；
- ⚠️ **本表 MUST NOT 由 `--render` / 任何生成器产出** ⇒ 表头 MUST 写明这句
  （否则「手推期望值」退化成「抄实现」）；
- ⚠️ **`kind=literal` 行 MUST 带第 5 列** —— 否则**字面量站点**无法机械导出「对应表值」
  ⇒ ⇒ **P1 + P1-b 两条合起来才是『站点 == 表值』的完整链路」**在**字面量站点**上为空；
- ⚠️ **期望值 MUST 手写**（**MUST NOT** 由表自动生成）—— 这是 D2 理由② 的封堵点：
  若期望值由表生成 ⇒ 表一改，期望值跟着改 ⇒ ⇒ **护栏恒绿** ⇒ ⇒ 手推性消失；
- ⇒ ⇒ **比较基准 = 登记项期望值**（**不是**表值）⇒ ⇒ **表被改而期望值未改 ⇒ 必红**（= M5）。

### 1.3 P2′ 的**符号清单**（**从 ADR-083 D1-a 搬来的单一真相**）

扫描下游对**库层地址符号**的引用。⚠️ **符号集是【显式清单】，MUST NOT 用 glob**
（glob 会命中 `ADDR_NULL_BASE` / `ADDR_ITCM_*` / `ADDR_DTCM_*` 这些**非 MMIO** 名字
⇒ ⇒ 与「零假红」互斥）：

| 组 | 符号 | 说明 |
|---|---|---|
| **段**（8） | `riscv::kClint` / `kUart` / `kGpio` / `kSpi` / `kI2c` / `kPwm` / `kDma` / `kTimer` 的 `.base` / `.size` | MMIO 段 |
| **常量**（3） | `kMmioBase` · `kMmioBytes` · `kMmioSegmentBytes` | 窗口起点 / 总长 / 段长 |
| **谓词**（1） | `riscv::in_mmio` | 范围谓词 |
| **别名**（`ADDR_*`） | `address_decoder.h` 里**由上述段派生**的 `ADDR_*_BASE` / `ADDR_*_SIZE` **显式枚举** | ⚠️ **不是 glob** —— 只列该文件实际 `constexpr` 出来的那几个；`ADDR_NULL_BASE`（`address_decoder.h:67`，RHS 是字面量 `0x0`、**无库层表达式**）/ `ADDR_ITCM_*` / `ADDR_DTCM_*`（TCM，非 MMIO 段）**MUST NOT** 入清单 |

⇒ ⇒ **符号名无歧义 ⇒ 零假红** ⇒ ⇒ **未登记 ⇒ 红** ⇒ ⇒ M1（派生式）与 M4 均可转红。
⚠️ **`ADDR_*` 别名的口径**：它**算**库层符号（否则 `test_riscv_tests_soc.cpp` 那 ≈60 处用 `ADDR_*`
的引用会被**完全看不见** ⇒ M1 有一族漏洞）⇒ ⇒ 清单 MUST 显式枚举**由段派生**的那些别名。
⚠️ **`ADDR_NULL_BASE`（`address_decoder.h:67`，RHS 是字面量 `0x0`、**无库层表达式**）
/ `ADDR_ITCM_*` / `ADDR_DTCM_*`（TCM，非 MMIO 段）MUST NOT 入清单** ⇒ ⇒
它们的登记行用 `kind=none` + 理由。

### 1.4 P3 的**真判据**（V4）—— 按 `kind` 判**站点文本**

| `kind` | 站点文本 MUST 含 | 失败即红 |
|---|---|---|
| `derived` | 第 5 列（对应库层表表达式）的**原文** | 站点写了字面量 ⇒ 违反「登记下游 MUST 用派生表达式」|
| `literal` | 第 4 列（期望值）的**原文** | 站点字面量 ≠ 登记的期望值 |
| `size_exempt` | **只允许尺寸符号**（`kMmioSegmentBytes` / `kMmioBytes` / `ADDR_*_SIZE`）| 出现 `.base` ⇒ **红** |
| `none` / `definition` / `guard` | 第 5 列的**理由** / **文件** | 理由缺失 / 文件不符 |

⚠️ **口径澄清（ADR-083 D1-a schema 表 vs V4 的交互 · 本 change 裁定）**：
schema 表说 `derived` 行的**第 5 列「可省 —— 与站点同文」**（理由：重复写无信息量），
而 V4 说「`kind=derived` ⇒ 站点文本 MUST **含**第 5 列的原文」⇒ ⇒ **若留空，V4 会退化成空判据**
（"含空串"恒真）⇒ ⇒ **本 change 裁定：`derived` 行的第 5 列 MUST 填**
（= 站点文本原文）⇒ ⇒ V4 保持**非空判据**；`kind=literal` 行的第 5 列 MUST 填（ADR 明文）⇒ ⇒
**第 5 列仅 `none` / `definition` / `guard` 三类可省**（填理由 / 文件）。

⇒ ⚠️ **「格式校验」不是判据**（格式绿 ≠ P3 被遵守）⇒ 本条 MUST 判**站点文本与登记列的一致性**。

### 1.5 扫描路径集 + 两条**派生**排除

- **扫描路径集（必须声明）**：`include/**` + `src/**` + `examples/**` + `tests/**`
  ⇒ ⇒ **不含** `.rddf/checks/**`（理由 = **自指**：P1 的登记表自身就在那里）。
- ⚠️ **两条【派生】排除（不是脚本参数）** —— 否则**首跑必假红**：
  ① **`kind=definition`** = **库层表自身**（`include/cpu/riscv/rv32i_mem_map.h`）
  ② **`kind=guard`** = **分析器自身**
  ⇒ ⇒ 二者 MUST 落在**登记表**里（`kind` 列），**MUST NOT** 用 `--exclude` 之类的手写参数。
- ⚠️ **`.sv` 不在 P2′ 的扫描面内**（无 C++ 符号可引用）⇒ ⇒ `.sv` 的漂移由 **AC5 的行为判据**看守。

### 1.6 反向判据（仓内纪律：判别性护栏 MUST 同时有正反两面）

- **R-a（双向 1:1）**：**登记集 == P2′ 命中集** ⇒ ⇒ **两个方向都红**：
  ① **命中但未登记**（= M1）② **已登记但不再命中**（= M8 / 陈旧行 / 白名单残留）；
- **R-b（站点存活）**：每条登记行**指向的站点 MUST 存在**（文件在 + 行锚能对上）
  ⇒ 否则**陈旧行 ⇒ 红** ⇒ ⇒ 没有它，登记表会**单调膨胀**，「可审计台账」的意图当场失效。
- ⇒ ⇒ **M4（删登记项 ⇒ 红）是 R-a 的推论**，不再另立变异。

---

## 2. 实测事实（**从 ADR-083 §1.1 搬来的单一真相** · 可复算）

| # | 事实 | 证据 |
|---|---|---|
| ① | **生产路径的「单一真相」已存在**：`rv32i_mem_map.h` 是基址/容量的唯一字面量来源（`kMmioBase` + `kMmioSegmentBytes` ⇒ 8 段**顺延派生** + **11 条**编译期断言） | `include/cpu/riscv/rv32i_mem_map.h:90-130` |
| ② | 核的 **MMIO 分流判据**也是派生的（`kMmioLo`/`kMmioHi` 由表常量构造出硬件比较器，注释明写「边界仍派生自库层表 ⇒ 没有第二份口径」） | `examples/riscv-mini/src/rv32i_core_top.h:225-241` |
| ③ | **`SocCrossbarMap` 的 8 个窗口是手写的 8 行**（值派生自库层表）**+ 16 条 `static_assert`**（**8 条 base/size 相等 + 8 条 target 意图**（含 2 条 `kErr`））⇒ ⇒ 那 8 条 base/size 断言的**实际判别力** = 「**窗口值 ≠ 表值 ⇒ 编译失败**」（⚠️ **不是**「防换成同值字面量」—— 换成**同值**字面量时断言仍成立）⇒ ⇒ ⚠️ **主 spec `axi-interconnect-routing:383-388` 的 Scenario 字面（WHEN = 「只改了 `rv32i_mem_map.h` 的某段 base/size」AND「没有同步 SoC 窗口表」）在派生形态下第二合取不可达 ⇒ 属「不可满足 Scenario」⇒ ⇒ 本篇 MUST NOT 声称「口径 = 该 Scenario」**（该 spec 侧的不精确**另登记为独立项**，见 **ADR-083 §6 第 6 条**） | `examples/riscv-soc/src/rv32i_soc_top.h:55-106`（8+8 条）· 主 spec `:383-388` |
| ④ | **`address_decoder.h` 有 11 个片选类输出**（其中 **5 个具名** `spi_cs`/`i2c_cs`/`pwm_cs`/`dma_cs`/`timer_cs`，其余 6 个在 `port-naming-exempt.tsv` **基线豁免**里未具名）+ 10 个 `in_*` 比较 + 手写嵌套 `select` 链 + **`local_addr`（段内偏移）** | `include/cpu/riscv/address_decoder.h:105-218` · `port-naming-exempt.tsv:1314-1321` |
| ⑤ | ⚠️ **`AddressDecoder` 的生产消费者 = 0**：全仓只在 **1 个测试文件**里实例化（7 处） | `examples/riscv-mini/tests/test_riscv_tests_soc.cpp:22,38,51,64,77,118,301` |
| ⑥ | ⚠️ **「无护栏 ⇒ 漂移不可见」是错的**：**复算口径** = `git ls-files "*.cpp" "*.h" "*.sv"` + grep `0x8010` ⇒ 命中 **12 个文件** ⇒ **3 个仅注释** ⇒ **9 个含代码** ⇒ 减**库层表自身** + 减**假阳性**（`tests/test_rv32i_stage_dual.cpp:467` 的 `0x80102023` 是 **S 型指令编码**）⇒ ⇒ **真实地址依赖 = 7 个文件**：`tb_riscv_soc.sv` · `tb_riscv_soc.cpp` · `test_rv32i_soc_dual_parity.cpp` · `test_rv32i_hier_rtl.cpp` · `test_rv32i_core_mmio.cpp` · `test_riscv_tests_soc.cpp` · `test_axil_mmio_master.cpp`。<br>**且它们已被既有判据部分覆盖**（6 处）：`test_riscv_tests_soc.cpp:141-149,235-236,220` · `test_rv32i_core_mmio.cpp:143-145,453` · `tb_riscv_soc.cpp:424` · `test_rv32i_soc_dual_parity.cpp:3100` · `test_axil_mmio_master.cpp:127-128` · `test_rv32i_hier_rtl.cpp:654-655` ⇒ ⇒ **真实缺口只有两条**：**(a)「无登记」**（新增下游无人拦）** (b)「检测偶然」**（只有被某条判据观测到的地址才有保护） | 同左 |
| ⑦ | **「既有 N 段零移动」是已确立实践**：TIMER 段**追加在末尾**（`0x8010_7000`）以保既有 7 段地址不变 | `rv32i_mem_map.h:86,103` |
| ⑧ | **`link.ld` 只约束 TCM**（`. = 0x80000000`）⇒ ⇒ **MMIO 完全不在 `link.ld` 内** ⇒ ⇒ 「riscv-tests 镜像布局」**不是** MMIO 约束 | `examples/riscv-mini/tests/riscv-tests/env/link.ld:27` |
| ⑨ | ⚠️ **既有段的 base/size 是已登记的公开契约**：`public-api-surface.md` 明写 `ADDR_*_BASE` / `kXxx` 的「**取值逐项不变**」⇒ ⇒ 移动 = **公开行为变更** | `.rddf/checks/public-api-surface.md:124,127,155` |
| ⑩ | ⚠️ **下游的 MMIO 期望值是「手推」判据**（仓内最高频纪律）⇒ ⇒ **自动改判据 = 把手推期望变成抄实现 = 消灭判别力** | 事实 ⑥ 的六处引用 · 根 `AGENTS.md`「期望值 MUST 手推」 |
| ⑪ | LiteX 的 `alloc_region` 是**构建期 Python 动态找空洞**；`CSRBankArray` 按 `paging` 自动分配 location | `litex/soc/integration/soc.py:412` · `litex/soc/interconnect/csr_bus.py:237` —— ⚠️ **外部仓库，非仓内可复算** |
| ⑫ | ⚠️ **裸字面量的「地址 vs 指令字」在原理上不可分**：`0x80102004`（= `kGpio.base + 4`，**寄存器内偏移**）与 `0x80102237`（**固件指令字**）**都落在 MMIO 窗口内** ⇒ ⇒ 任何「按字面量形状分类」的判据**同时产生假红与漏判** | 实测：7 个下游文件里出现的 `0x8010xxxx` 字面量含 `0x80102004`（寄存器偏移）· `0x80106fff`/`0x80107fff`（段末字节）· `0x80108000`（窗口首外字节）· `0x80102237`/`0x80102023`/`32'h8010…'`（指令字）|
| ⑬ | ⚠️ **`.sv` 侧的 MMIO 地址以【整条指令字】形式存在**（**不是**独立的地址字面量）：手写 `examples/riscv-soc/tb_riscv_soc.sv` 有 **15 处** `32'h8010xxxx`，它们是 **LUI 的整条 32 位编码**（如 `32'h80102237` = `lui x4, 0x80102`；LUI 的立即数只有 20 位 `0x80102`，**`.sv` 里并不存在** `0x80102000` 这样的地址字面量）⇒ ⇒ 因此 `.sv` 里**没有**可被 P1「按符号取值」解析的 C++ 符号 ⇒ ⇒ **P1/P2′ 对 `.sv` 都无对象** ⇒ ⇒ ⚠️ 实现者 **MUST NOT** 去写「解析 LUI 立即数」的代码（本 ADR 不要求那样做） | `examples/riscv-soc/tb_riscv_soc.sv:74,85,96,119,123,129,133,139,143,149,153,159,163,189,191`（实测 15 处）|
| ⑭ | ⚠️ **既有的「地址映射期望表」属【另一产品】**：`.rddf/checks/soc-rtl-expectations.md` §3「地址映射表（spec-derived）」位于 **`## axi_soc_example`** 段（`:30`），登记的是 **`AxiLiteDefaultMatrixMap`（2×2 矩阵的默认窗口）** ⇒ ⇒ 该段的产品 `examples/axi4/axi_soc_example_top.h:196` **仍是** `AxiLiteMatrix2x2<32,32>` ⇒ ⇒ **§3 对其自身产品准确且在用**；而 **riscv SoC 段（`## riscv_soc {#riscv-soc}`，`:252`）没有地址映射表**（其 §3 = 「判据 16 条」，`:315`）⇒ ⇒ 本篇的 P1 登记表**MUST NOT** 与它混同（二者对象不同；否则「收口单一真相」反而造出**两份**地址映射登记表） | `.rddf/checks/soc-rtl-expectations.md:30,74-97,252,315` · `examples/axi4/axi_soc_example_top.h:196` · `interconnect_common.h:74-79` |

⚠️ **本表不在 `proposal.md` 重复**（避免第二份真相）。

---

## 3. 实现落点

### 3.1 护栏（2 个文件）

| 文件 | 职责 |
|---|---|
| `scripts/verify_address_map_single_truth.sh` | bash 壳：**前置检查 + 派发 + 汇总 + `--self-test` 入口**（与 `scripts/verify_axi_window_overlap_guard.sh` 同形态）|
| `scripts/lib/address_map_single_truth.py` | 分析器：读登记表 + 扫描 + **P1 / P1-b / P2′ / P3 / R-a / R-b / fail-closed** 的**全部判定** |

- **纯脚本形态 ⇒ 不新建 ctest target** ⇒ ⇒ **`CTEST_TOTAL` 不变**（ADR-083 L0 裁决）。
- **fail-closed**：登记表缺失 / 为空 / `kind` 列缺失 / 工具缺失 ⇒ **红 + 明确消息**（**不得**静默跳过）。
- ⚠️ **排除只经登记表的 `kind` 列** ⇒ 分析器**MUST NOT** 暴露 `--exclude` 类参数。

### 3.2 登记表（1 个文件）

- `.rddf/checks/address-map-sites.tsv`（**站点级** · 首建 ≈120+ 行 · **手写期望值** · 表头写明禁 `--render`）。
- **粒度判据**：**每处引用一行** ⇒ ⇒ MUST NOT 退化到「每文件一行」。

### 3.3 登记面（3 处）

| 文件 | 动作 | 约束 |
|---|---|---|
| `.rddf/checks/public-api-surface.md` | 「新增公开符号」章 **+1 行**（`AddressDecoder` 仅测试使用）| ⚠️ **MUST NOT** 进「已移除/已改名」章（护栏 R5）· ⚠️ **MUST NOT** 含 `**移除**`/`**改名**`/`**物理删除**` 三个粗体 token（R2 行数锚点）|
| `.github/workflows/ci.yml` | 引用新护栏 | 与登记表**双向 1:1** |
| `.rddf/checks/guard-reachability.md` | **由 `scripts/verify_guard_reachability.sh --render` 派生** | ⚠️ **禁手改** |

---

## 4. 变异清单（**判别力自证** —— 每条 MUST 转红；无效变异 MUST 如实登记）

| # | 变异 | 期望 | catcher |
|---|---|---|---|
| **M1** | 新增一个**未登记**的下游文件，引用 `kGpio.base`（**派生式**） | **必红** | P2′ |
| **M1′** | 新增一个**未登记**的下游文件，写**裸字面量** `0x80102004` | ⚠️ **不保证红**（事实 ⑫：指令字不可分）⇒ ⇒ **如实登记为盲区** ⇒ ⇒ 靠 **P3 的纪律**（登记下游 MUST 用派生表达式）兜 | —（**盲区，如实登记**）|
| **M2** | 把某个**已登记**下游的**期望值**改成**另一个段的基址**（且该地址不被现有判据观测） | **必红** | P1 |
| **M3（反向面）** | 把某条登记项改成**放行一切**（通配） | **必红** | 登记项格式校验 |
| **M4（反向面）** | 删掉一条登记项 | **必红** | P2′ |
| **M5** | 把表里的 `kMmioBase` 改掉 | **必红**（既有判据 + **P1**：派生式站点值随表变而期望值手写未变）⇒ ⚠️ 但**既有** `test_riscv_tests_soc.cpp:235` 也已红 ⇒ ⇒ 本护栏**无独有增量**；⇒ 如实登记：**既有判据已覆盖「表被改」这一类** | P1 + 既有判据 |
| **M6** | 把某个**字面量站点**的字面量改成**另一个段的地址**（如 `test_rv32i_core_mmio.cpp:143` 的 `0x80102004u` → `0x80103004u`） | **必红** | **P1（字面量站点独有）** |
| **M7（V5 的载体）** | 把 `SocCrossbarMap` 的**窗口值改成 ≠ 库层表值**（如 `rv32i_soc_top.h:57` 的 `riscv::kClint.base` → `riscv::kClint.base + 1`） | **编译必红**（8 条 base/size 断言）⇒ **实测结论见 §4.1** | 8 条 `static_assert` |
| **M8（反向面 · R-a 的正面）** | 让某条**已登记**的站点**不再命中** P2′（如把该行引用的库层符号换成字面量） | **必红**（双向 1:1 的「已登记但不再命中」）| R-a |

### 4.1 实测结论（2026-11-30 · C0 批 · 基线 `1815fee` + C0 工作树）

> **纪律**：① 先确认改动生效（且**含义**生效）② 跑判据 ③ **原始写法**还原 ④ 复跑绿
> ⇒ ⇒ 每条都实测过，**还原后复跑 = 绿**（见最后一行）。

| # | 变异（改什么） | 期望 | 实测 | catcher |
|---|---|---|---|---|
| **M1** | 新增一个**未登记**的下游（`examples/riscv-soc/src/tmp_unregistered_probe.h` 引用 `riscv::kGpio.base`）| **必红** | ✅ **红 1 项** | **R-a①**（命中但未登记）|
| **M1′** | 新增一个**未登记**的下游，写裸字面量 `0x80102004` | ⚠️ **不保证红** | ⚠️ **如实登记为盲区**（事实 ⑫：指令字不可分）⇒ ⇒ 靠 **P3 纪律**兜 | —（盲区）|
| **M2** | 把某条 `derived` 行的**期望值**改成另一段的基址（`rv32i_soc_top.h` / `kGpio.base`：`0x80102000` → `0x80103000`）| **必红** | ✅ **红 2 项**（P1 + P1-b）| **P1 + P1-b** |
| **M3** | 把某条登记项改成**放行一切**（锚 = `*`）| **必红** | ✅ **红 3 项**（schema + P1 + R-a①）| **schema**（锚不在地址符号集）|
| **M4** | 删掉一条登记项 | **必红** | ✅ **红 1 项** | **R-a①** |
| **M5** | 把库层表的 `kMmioBase` 改掉（`0x80100000` → `0x80200000`）| **必红** | ✅ **红 242 项**（P1 + P1-b 批量）| **P1**（派生式站点取值随表变、期望值手写未变）|
| **M6** | 改一个字面量站点（`test_rv32i_core_mmio.cpp` 的 `0x80102004u` → `0x80103004u`）| **必红** | ✅ **红 4 项**（P1 + P3 + R-b×2）| **P1**（字面量站点独有）|
| **M8** | 让某条**已登记**的站点**不再命中** P2′（`rv32i_soc_top.h` 的一处 `riscv::kGpio.base` → 字面量）| **必红** | ✅ **红 1 项**（R-a②）| **R-a②** |
| **M7** | 把 `SocCrossbarMap` 的**窗口值改成 ≠ 库层表值** | **编译必红** | ✅ **红**（`cmake --build build --target tb_riscv_soc` ⇒ exit 2）⇒ 诊断：`rv32i_soc_top.h:71:47: error: static assertion failed: 窗口 0 MUST 等于库层表 kClint` ⇒ ⇒ **连带**命中 ADR-081 的两个守卫（`axi-window-single-guard` + `axi-window-overlap-guard` —— 因为 `base + 1` 同时破坏了 4 KiB 对齐与「两两不重叠」）| 8 条 `static_assert` |

⚠️ **M8 是本批的粒度裁决依据**：在 **(文件, 表达式)** 粒度下，M8 **恒绿**（同一文件里该表达式
还有第二处引用 ⇒ 命中集不变 ⇒ R-a② 不触发）⇒ ⇒ **粒度 MUST 是「逐处引用」**
⇒ ⇒ 同一 `(文件, 站点锚)` 在登记表里**可以有多行** ⇒ ⇒ 它们与该文件里的**多处 occurrence
按顺序一一对位** ⇒ ⇒ 「登记行数」MUST == 「occurrence 数」（少 ⇒ R-a① · 多 ⇒ R-a②）。
⇒ ⇒ 这一条**实测**改写了 ADR-083 D1-a「每处引用一行」的**实现形态**（**决策面不变**）。

✅ **还原后复跑 = 绿**（`PASS · 登记 195 行 · P2′ 命中 109 个 (文件, 表达式) 对`）。

---

## 5. 判据 ↔ 决策面 ↔ 交付面 映射

| ADR-083 判据 | 决策面 | 本 change 的 AC | 载体 |
|---|---|---|---|
| **V1**（P1 + P1-b）| D1-a | **AC1** | 登记表 + 护栏 |
| **V2**（P2′ 零假红 · M1 必红）| D1-a | **AC2** | 护栏 |
| **V3**（`.sv` 走行为判据）| D1-a / P2″ 的边界 | **AC5** | `verify_examples_rtl_sim.sh` ⑥ + A7/A8/A9 |
| **V4**（P3 真判据）| D1-a / **P3** | **AC3** | 护栏（按 `kind` 判站点文本）|
| **V5**（8 条断言非恒真）| **D1-b** | **AC6** | 8 条 `static_assert`（变异 M7）|
| **V6**（D3 处置）| **D3** | **AC7** | `public-api-surface.md` + 锚点快照 |
| **V7**（D5 交付义务）| **D5** | **AC8** | `guard-reachability.md` + `ci.yml` + `--self-test` |
| **V8**（零运行期行为变化）| （零行为变化）| **AC7③ / AC5** | 全量构建 + `ctest` + ⑥ |
| **V9**（顺序）| **D6** | —（**已满足** · 前置）| ADR-081 已归档（2026-11-30）|
| **V10**（R-a + R-b）| D1-a / **反向判据** | **AC2** | 护栏（双向 1:1 + 站点存活）|
| **AC4**（fail-closed + 排除派生）| D5 纪律 4 | **AC4** | 护栏 |
| **无判据** | **P2″**（裸字面量 advisory）| — | **明确为 advisory ⇒ MUST NOT 作阻断判据**（事实 ⑫ 的盲区）|
| **无判据** | **D2**（分配策略禁令）| — | **禁止类决策**（不引入即满足）|
| **无判据** | **D4**（link.ld 不生成）| — | **禁止类决策**（其一致性归既有门禁）|

---

## 6. 实施口径（本 change 对 ADR-083 D1-a 的**实施化** —— 决策面 D1–D6 **不变**）

> ⚠️ 本节记录**实现时实测出来的口径细则**。ADR-083 的**决策面（D1–D6）一字未改**；
> 下列四条是 D1-a 的**schema 表 / 判据文本**在真实代码上的**落地形态**（ADR 的 schema 表
> 是摘要，未覆盖到这些形态）⇒ ⇒ 如实登记在此，**并**在 §4.1 给出实测依据。

| # | 口径 | 缘由（实测） |
|---|---|---|
| **E1** | **P2′ 扫的是「代码」不是「文本」** ⇒ ⇒ 必须剥离 `//` 行注释、`/* */` 块注释**与字符串字面量** | ① 注释里的 `kGpio.base` 是**文档性引用**（`rv32i_asm_encode.h:163`）⇒ 不剥离 ⇒ 假红；② `static_assert(..., "窗口 0 MUST 等于库层表 kClint")` 的**断言消息**含符号名 ⇒ 不剥离 ⇒ 假红 |
| **E2** | **表达式按「符号相对形式」归一化**（`riscv::kClint.base` ≡ `kClint.base`）⇒ ⇒ 同一符号的**限定 / 非限定**写法**只算一处** | 不归一 ⇒ 同一站点被登记两次（实测 153 对 vs 109 对）⇒ ⇒ 表膨胀一倍且 R-a 双向 1:1 失真 |
| **E3** | **`kind` 的实施归属**：`derived` = **地址符号**（`kX.base` / `kMmioBase` / `ADDR_*_BASE` 别名）· `size_exempt` = **尺寸符号**（`kX.size` / `kMmioBytes` / `kMmioSegmentBytes` / `ADDR_*_SIZE`）· `none` = **谓词**（`in_mmio`）或**无库层表达式**（`ADDR_NULL_BASE`） | ADR 的 schema 表把 `none` 写成「无库层表达式**可填**」⇒ 实测发现**别名站点**（`ADDR_*_BASE`）与**谓词站点**（`in_mmio`）两类在表里**无对应 kind** ⇒ ⇒ 本 change 用 `derived` 承载别名（其第 5 列填**追溯到的**库层表达式 ⇒ P1-b 仍能判）、用 `none` 承载谓词（放宽 `none` 的语义为「该站点**无可比较的常量取值**」）⇒ ⇒ **决策面不变**（D1-a 的「逐站点期望值 + 显式豁免」语义完整保留） |
| **E4** | **第 5 列允许「库层表表达式 + 显式偏移」**（`riscv::kGpio.base + 0x4`） | 实测存在**寄存器内偏移**字面量（`0x80102004` = `kGpio.base + 4`）与**段末字节**（`0x80107FFF` = `kTimer.base + 0xFFF`）⇒ ⇒ 它们**不��于任何表值**⇒ ⇒ 若不允许偏移 ⇒ 这些站点**无法登记** ⇒ ⇒ M6 也就无从判别 ⇒ ⇒ 偏移 MUST **显式写出**（不是自动推的）⇒ ⇒ P1-b 仍是非空判据 |

⚠️ **另有一条「粒度」裁决**（**逐处引用** vs 每 (文件,表达式) 一行）⇒ ⇒ 见 **§4.1 的 M8**
⇒ ⇒ 结论：**逐处引用**（同 `(文件, 站点锚)` 可多行 ⇒ 与 occurrence 逐一对位）。

---

## 7. 已知边界与盲区（如实登记）

1. ⚠️ **裸字面量依赖 = 原理性盲区**（事实 ⑫）⇒ ⇒ 段内偏移地址（`0x80102004`）**可能**不被 P2′ 抓到
   ⇒ ⇒ 只能靠 **P3 的纪律**兜 ⇒ ⇒ **如实登记**，不得宣称「结构上不可能漏」。
2. ⚠️ **P1 的「期望值 MUST 手写」不可机械强制** —— 手写与由表生成在**登记表产物上不可区分**
   ⇒ ⇒ 靠 **code review** + **schema 代理**（期望值列 MUST 纯整数字面量 + 禁 `--render`）。
3. ⚠️ **`link.ld` 与地址表的一致性是【人工】耦合**（D4）—— P2′ 扫不到（无 C++ 符号）·
   P2″ 不会报（TCM 基址不在 MMIO 窗口内）⇒ ⇒ 归既有门禁 / 独立立项。
4. ⚠️ **持续成本（必须排期）**：**未来每次地址布局变更都要改登记表**（期望值 MUST 手写 + P1-b 要求
   `期望值 == 表值`）⇒ ⇒ 例如 S4c 加第 9 段时 `kMmioBytes` 的登记行必红，必须人工改
   ⇒ ⇒ 这是 D2 想要的**显式化**，但它是**持续成本**，不是一次性。
5. ⚠️ **P2″（advisory）没人会读** —— 保留其「暴露盲区」价值，但**不**当交付面
   （是否接进 PR 模板 = 后续项，不在本 change）。
6. ⚠️ **`openspec validate --strict` 对本 change 报 ERROR**（「Change must have at least one delta」）
   ⇒ ⇒ 这是**零 delta 的预期形态**（CLI 1.14.3 的提示语本身说「纯 refactor / tooling / docs 就设
   `skip_specs: true`」）⇒ ⇒ **本 change 按 improvement 已裁的形态：`.openspec.yaml` 不加 `skip_specs`**
   ⇒ ⇒ 先例（**实测 9 个**「既无 `specs/` 也无 `skip_specs`」的零 delta 归档）：
   `2026-10-12-fix-pre-existing-failures-and-warnings` · `2026-11-23-riscv-core-rename-2026-11` ·
   `2026-11-27-rv32i-obs-vector-axil-2026-11` · `2026-11-27-rv32i-trap-csr-crossbackend-2026-11`
   ⇒ ⇒ ⚠️ **CI 不跑 `openspec validate`**（`ci.yml:456` 明注）⇒ ⇒ **实际门 = `scripts/verify_openspec_delta.sh`**。
   ⚠️ **顺带订正 improvement 的一处数字**：improvement 写「仓内有 **93 个**零 delta 归档先例」
   ⇒ ⇒ **实测 = 61 个**（51 个 `skip_specs: true` + 9 个两者皆无 + 1 个 `specs/` 里无 Requirement 块）
   ⇒ ⇒ **93 是高估**（不影响本 change 的形态选择 —— 先例存在性成立）。
