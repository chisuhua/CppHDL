# 决策请求 · C-B5 / S4c-3：**full 互连 + L2 / DRAM** 的范围与形态

- **日期**：2026-12-02 · builder 起草（**待用户 / architect 裁决**）
- **母 improvement**：`rv32i-soc-platform-2026-11`（**S4c-3** = ADR-078 D5 的实施范围 · **内容另立**）
- **roadmap**：`soc-bus-changes-2026-11.md` 的 **C-B5** 行（现状「未建」· 前置 **C-B4 已归档** ✓）
- **已闭前置**：ADR-078（Accepted · D5 定「L2 置于 SoC 层」）· C-B4（S4c-2 · DMA boot 闭环 · 已归档）
- **本请求要裁决的**：① **范围**（一次做完 vs 拆批）② **L2 形态** ③ **DRAM 模型** ④ **MMIO 归属**

> ⚠️ **为什么现在才问**：ADR-078 D5 只定了「L2 在 SoC 层 + 依赖 full 互连 + 外部 DRAM 模型」，
> **没有**定 L2 的写策略 / 容量 / 相联度，也**没有**定 DRAM 段的地址与模型形态 ⇒ ⇒ 这些是
> **架构取舍**（ADR-078 自己写了「内容另立」）⇒ ⇒ builder 不自行拍板，先把**事实**与**代价**摆出来。

---

## 1. 现状事实（全部可取证）

### 1.1 核 IP（`examples/riscv-full/src/rv32i_full_core_top.h`）

| 事实 | 证据 |
|---|---|
| 核端口面 **69** = 框架 2 + 核自有 67（**23 IN + 44 OUT**） | `examples/riscv-full/AGENTS.md` 的 69 行契约表（**单一真相源**） |
| 其中 **19 根 `axil_*`**（AXI4-**Lite** MMIO 主口 · C-B4 C4 批）+ **16 根 `dma_*`**（mux m1 面 AW/W/B · C-B4 C5 批） | 同上（端口表第 7–25 / 54–69 行） |
| **核没有 AXI4-full 的 D 侧主口**，也**没有** I 侧取指主口 | 端口表里无 `ar_*` / `r_*` / `aw_*` / `w_*`（非 `axil_` / `dma_`）⇒ 取指在核内走 mux → I-TCM |
| 核内 D 侧 = `DCacheSync` → `TcmAxiSlave` → `DataTCM` | `rv32i_full_core_top.h`（`describe()` 的装配段） |
| D-L1 是 **write-through**（单 beat · 只更新目标 lane · **无 dirty line**） | `include/cpu/cache/d_cache_sync.h:268`（「写通路（write-through · 单 beat · 只更新目标 lane）」） |
| `DCacheSync` **已自带** AXI4-full 主口（读 AR 6 + R 5 · 写 AW 6 + W 5 = **22 根** · **无 ID** · **无 B 通道**） | `include/cpu/cache/d_cache_sync.h:99-126`（端口声明） |
| `ICacheSync` **已自带** AXI4-full 只读主口（AR 6 + R 5 = **11 根**） | `include/cpu/cache/i_cache_sync.h`（同形端口面） |

⇒ ⇒ **缺口是「引成核端口」而不是「造总线」** ⇒ ⇒ 但**核端口 69 → ≈101** ⇒ ⇒ C6 的 per-line 快照 +
`verify_riscv_soc_core_ports.sh` 的期望表 + 契约表**必须同批重算**（该护栏 V1/V2/V3 三方闭环）。

### 1.2 SoC 级（`examples/riscv-full-soc/src/rv32i_full_soc_top.h`）

| 事实 | 证据 |
|---|---|
| 现有件：`lite`（2×7 **Lite** 互联 · m0 = 核的 `axil_*` · m1 tie 0 · s0..s5 tie 0 · **s6 = `dma_regs`**）+ `dma_regs` + `dma`（AXI4-**full** master）+ `srcslave` + 内联 `src_mem` | `rv32i_full_soc_top.h:134-215` |
| **根端口面 9**（框架 2 + 根自有 7）· 层次化产物 **14 module** | `examples/riscv-full/AGENTS.md` · `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc` |
| **没有** `AxiInterconnect4x4` 实例 · **没有** L2 · **没有** DRAM | 仓内 grep：`AxiInterconnect4x4` 只被 `examples/axi4/phase3a_top.h` 使用（ADR-078 事实 ⑪） |

### 1.3 库层件（**已存在**，不需新写）

| 件 | 形态 | 证据 |
|---|---|---|
| `axi4::AxiInterconnect4x4` | 4 master × 4 slave · AXI4 full 5 通道 · 轮转仲裁 · **默认 map = 4 × 1 GiB（按 `[31:30]`）** | `include/axi4/axi_interconnect_4x4.h`（1104 行）· `include/axi4/interconnect_common.h:61-68` |
| `axi4::AxiToAxiLiteConverter` | full master → Lite slave（强制 `len=0` · 丢 ID · 丢 prot） | `include/axi4/axi_to_axilite.h`（341 行） |
| `axi4::AxiLiteCrossbar` | 2×7 Lite 互联（C-B4 C2 批扩的） | `include/axi4/axi_lite_crossbar.h` |

⚠️ **`AxiInterconnect4x4` 的默认 map 不可直接用**：TCM 在 `0x8000_0000` / `0x8001_0000`
（`include/cpu/riscv/rv32i_mem_map.h:62-65`）⇒ 落在默认窗口 2（`0x8000_0000`–`0xBFFF_FFFF`）⇒ ⇒
DRAM 若也在 `0x8xxx_xxxx` 就会**同窗口** ⇒ ⇒ 必须像 `FullSocCrossbarMap`（C-B4 C5 批）那样**自绘窗口表**
+ `static_assert` 逐段派生。

### 1.4 地址表（`include/cpu/riscv/rv32i_mem_map.h`）

`kItcm` `0x8000_0000`（16 KB）· `kDtcm` `0x8001_0000`（16 KB）· MMIO **8 段** `0x8010_0000` + 4 KB
（clint/uart/gpio/spi/i2c/pwm/dma/timer）⇒ ⇒ **DRAM 段不存在**（库层要新增一段）。

### 1.5 ⚠️ **硬约束事实（2026-12-02 补测 · 决定了 a 批的形态）**：**TCM 在核内**

| 事实 | 证据 |
|---|---|
| full 线核的 **I-TCM / D-TCM 都在核复合体内部**（`itcm` / `dtcm` = `ch_module<DataTCM>` + `islave` / `dslave` = `ch_module<TcmAxiSlave>`） | `examples/riscv-full/src/rv32i_full_core_top.h:196-206` |
| **mini 线同形**（核复合体 `Rv32iCoreTop` 里也有 `InstrTCM` + `DataTCM` + `TcmAxiSlave`） | `examples/riscv-mini/src/rv32i_core_top.h:176-186` |
| ⇒ 核的 D 侧 / I 侧的 AXI4-full 主口**终点在核内**（D-L1 → 核内 `dslave` → 核内 D-TCM） | 同上（装配段） |

⇒ ⇒ **推论（不可绕）**：若要让 SoC 级真的有一张 **full 互连**，它必须有**SoC 级的从口**；
而核的 D/I 侧主口一旦**引出成核端口**，其**落点**只能是 SoC 级的从口 ⇒ ⇒
**「TCM 留在核内」与「核引出 D/I 侧主口」二者不可兼得**（引出后核内 TCM 就成了**无人可达**的死件）⇒ ⇒
**a 批若要落地互连，必须先裁决「TCM 归属」**（核内 vs SoC 级）。

⚠️ **不得**用「先引出主口、SoC 侧 tie 0」绕过：未接线的输入端口读到**未定义值**
（根 `AGENTS.md` 的红线）⇒ ⇒ 核的 D/I 侧会**立刻失效**（D-L1 miss 后拿不到数据）⇒ ⇒
**零行为变化**的判据不成立 ⇒ ⇒ 那是**行为破坏**，不是「预留」。

⚠️ **不得**用「引出主口 + SoC 侧回接核内 TCM」绕过：跨层次（SoC → 核的内部子件）接线**不可行**
（`ch_module` 子件的端口不可由父层驱动 —— C-B4 C5 批已在 `rv32i_full_soc_top.h:153-159` 记过这个坑）。

---

## 2. 差距清单（S4c-3 的**全部**工作面）

| # | 差距 | 归属 | 代价量级 |
|---|---|---|---|
| ① | 核引出 **D 侧 AXI4-full 主口**（22 根）+ **I 侧取指主口**（29 根 · mux s 面）⇒ 端口 **69 → 117** | **核 IP**（`examples/riscv-full/`） | 中（端口面重算 + 快照/期望表/契约表同批） |
| ② | SoC 实例化 `AxiInterconnect4x4` + **自绘窗口 map** + `static_assert` 逐段 | **SoC**（`examples/riscv-full-soc/`） | 中（4×4 互连的路由判据 16 对） |
| ③ | **L2 缓存**（ADR-078 D5：置于 **SoC 层**）⇒ 形态待定 | **新件**（`include/cpu/cache/`？或 `include/axi4/`？） | **大**（写策略 / 替换 / 一致性） |
| ④ | **DRAM 模型**（AXI4 从口 + 存储数组）⇒ 仓内零存在 | **新件** | 中 |
| ⑤ | 库层地址表新增 **DRAM 段**（+ `in_mmio` 之外的判据函数） | **库层**（`include/cpu/riscv/`） | 小（派生 + `static_assert`） |
| ⑥ | **MMIO 外设的归属**：继续挂 Lite 互联（现状）还是改挂 full 互连经 `AxiToAxiLite` | **裁决项** | 中（改挂 ⇒ C-B4 的判据要重跑） |
| ⑦ | 端到端判据：固件**从 DRAM 取指** / **读写 DRAM** ⇒ 手推期望值 | 测试 | 中 |

---

## 3. 需裁决的四个问题

| # | 问题 | 选项 |
|---|---|---|
| **Q1 范围** | S4c-3 一次做完还是拆批？ | **A**：拆两批（**C-B5a = 互连落地** · **C-B5b = L2 + DRAM**）· **B**：一次做完（6–8 批）· **C**：只做互连 + DRAM（**L2 不做**） |
| **Q2 L2 形态** | L2 的写策略 / 容量 / 相联度？ | **write-through**（只合并 / 缓冲 · 无 dirty · 判据最简）· **write-back**（dirty + 回写 DRAM · 一致性负担重）· **不做 L2**（= Q1=C） |
| **Q3 DRAM 模型** | DRAM 段的模型形态？ | **可编程数组**（AXI4 从口 · 无刷写 · 单拍）· **带时序**（burst + 固定延迟）· **只做从口不留存储**（不推荐） |
| **Q4 MMIO 归属** | MMIO 外设继续挂 Lite 互联？ | **继续挂 Lite**（C-B4 判据不动 · 代价 = 核要同时有 Lite 主口与 full 主口）· **改挂 full**（经 `AxiToAxiLite` · 代价 = C-B4 的 MMIO 判据要重跑 + 核的 Lite 主口可退役） |

---

## 4. builder 的建议（**仅供参考 · 裁决权在用户 / architect**）

### 4.1 已裁决部分（2026-12-02 · 用户）

> **Q1 = A（拆两批）**：**C-B5a = 互连落地** · **C-B5b = L2 + DRAM**
> ⇒ ⇒ 配套默认：**Q2 = L2 write-through** · **Q3 = DRAM = 可编程数组** · **Q4 = MMIO 继续挂 Lite 互联**
> （b 批启动前仍需一次 architect 裁决承载 Q2/Q3 ⇒ **拆批不等于绕过架构门**）

### 4.2 ⚠️ **a 批的形态需要再裁一刀（2026-12-02 补测 §1.5 后的发现）**

> **✅ 已裁决（2026-12-02 · 用户）= 形态 1（核纯化 + TCM 外移）**
> · mini 线**不跟着动**（保留零回归面 · ADR-078 P1）
> · `prog_*` 落点 = **SoC 根**（根端口面仍 **9** · ADR-077 D3）⇒ 核**失去** `prog_*` 三根端口
> · 核端口面 **69 → 98**（69 − 3 + 32）
> ⇒ ⇒ 落地载体 = change **`rv32i-full-interconnect-2026-12`**（S4c-3a · **a1–a4**）
> ⇒ ⇒ ⚠️ **待 architect**：ADR-077 D1 的 **dated addendum**（核复合体不再含 TCM · 两线形态分叉的理由）
> —— builder **不单方面改 ADR** ⇒ 登记为该 change 的 residual（先例 = C-B3 的「口径偏差如实登记」）。

初稿（§5 的旧版）假设「核引出 D/I 侧主口 ⇒ SoC 侧互连绕一圈回到 TCM」⇒ ⇒ **该假设不成立**：
**TCM 在核内**（§1.5）⇒ ⇒ 引出主口后核内 TCM **无人可达** ⇒ ⇒ 要让互连有 SoC 级从口，
**必须先定 TCM 归属**。⇒ ⇒ 三个可行形态：

| 形态 | 内容 | 代价 | 判据形态 |
|---|---|---|---|
| **形态 1（推荐）**「**核纯化**」 | **TCM 外移到 SoC 级**（成为 SoC 的从口件）⇒ 核 = 流水线 + I-L1 + D-L1 + MMIO master ⇒ 核引出 D/I 侧 AXI4-full 主口（32 根）⇒ SoC 实例化 `AxiInterconnect4x4`（m0 = 核 D 侧 · m1 = 核 I 侧 · s0 = I-TCM · s1 = D-TCM）⇒ `prog_*` 改由 SoC 根直接写 SoC 级 I-TCM（**SoC 根端口面仍 9** · ADR-077 D3） | **核的产品定义变更**（核复合体 = 核 + TCM → **纯核**）⇒ ⇒ 与 **mini 线形态不再一致**（mini 的 TCM 仍在核内）⇒ ⇒ **需 architect 裁决**（ADR-078 的「核复合体」定义）；行为面：互连是**组合路由** ⇒ 绕路**应**不改行为 ⇒ 判据 = **等价性**（零猜测空间） | 等价性（逐拍对比「改路径前 / 后」）+ 端口面三方闭环 + 16 对路由判据 |
| **形态 2**「**互连 + SRAM 从口**」 | TCM **留核内**；a 批改为：SoC 新建一个 **SRAM 从口件**（AXI4 full 从口 + 可编程数组）+ 互连（m0 = 核 D 侧 · s0 = SRAM）⇒ ⇒ **DRAM 模型提前做**（= Q3 的那件）⇒ ⇒ b 批只剩 L2 | TCM 留核内 ⇒ 核的 D/I 侧**要么**继续走核内 TCM（则主口不必引出 ⇒ a 批无货）**要么** D 侧改走 SRAM（则**核内 D-TCM 成死件** ⇒ 同样是「外移」但换了名字）⇒ ⇒ 实际等价于形态 1 + 提前做 DRAM | 同形态 1 + SRAM 从口判据 |
| **形态 3**「**a 批只做接口规格**」 | a 批**不引出**主口 ⇒ 只做「核的对外内存总线契约」的**规格 + 护栏 + 端口表设计**（capability delta），**零代码** | 无代码交付物 ⇒ **不值得立项** ⇒ ⇒ 等价于「a 批不存在」 | — |

⇒ ⇒ **builder 建议 = 形态 1**，理由：
- 形态 1 的**判据是等价性**（改路径不改行为）⇒ ⇒ **零猜测空间**（这是 a 批最重要的一条）；
- 形态 1 让 **b 批只剩「加从口」**（DRAM / L2 挂到互连的 slave 面）⇒ ⇒ 批次边界干净；
- 形态 1 与 **ADR-078 的产品线哲学一致**：mini = 「TCM 直连的 spike」· full = 「AXI4-full 总线 + SoC 级内存」⇒ ⇒
  两线**形态不同正是 ADR-078 D1 的立意**（不是「不一致」而是「按线裁剪」）；
- 形态 1 的风险集中在**一处**（核的组成变了）⇒ ⇒ 裁决面小 ⇒ ⇒ 建议**先出 ADR**（architect）再动手。

⚠️ **形态 1 的两个必须显式定的子问题**：
① **mini 线要不要跟着外移**？⇒ 建议 **不动**（mini 的零回归面是 ADR-078 P1 的承重承诺）⇒ ⇒ 两线形态分叉需在 ADR 里写明理由；
② **`prog_*` 的落点**：SoC 根端口面 **9 不变**（ADR-077 D3）⇒ ⇒ 由 **SoC 根**驱动 SoC 级 I-TCM 的装载口（不再经核）⇒ ⇒
   核**失去** `prog_we` / `prog_addr` / `prog_data` 三根端口 ⇒ ⇒ 核端口面 69 → **98**（69 − 3 + 32）。

---

## 5. 形态 1 的批次草案（**已立项** · change `rv32i-full-interconnect-2026-12` · a1–a4）

> ⚠️ **批次结构在立项后修正过**（2026-12-02）：原草案的 a1/a2/a3（核纯化 / 互连 / 装载迁移）
> **互为依赖** ⇒ ⇒ 拆开则**工作树不可能绿**（核一旦移出 TCM ⇒ SoC 必须同批提供 TCM + 互连；
> `prog_*` 一旦从核移除 ⇒ 装载必须同批接管；核级判据依赖核内 TCM ⇒ 必须同批迁移）⇒ ⇒
> **合并为一个原子「接线批」**。

| 批 | 内容 | 判据 |
|---|---|---|
| **a1** | **接线批（原子）**：核纯化（TCM 移出）+ 核引出 `d_*` 22 根 / `i_*` 29 根（端口 **69 → 117**）+ SoC 实例化 `AxiInterconnect4x4`（m0 = 核 D 侧 · m1 = 核 I 侧 · s0 = I-TCM · s1 = D-TCM）+ **自绘窗口表**（下标 == 从口下标 · 逐段 `static_assert`）+ SoC 级 I-TCM / D-TCM + 装载路径迁移（`prog_*` → SoC 级 I-TCM · **根端口面仍 9**）+ **核级判据迁移**（三条核级判据的被测对象从「核」改成「SoC 级装配」· **期望值逐字不变**） | 端口面三方闭环（契约表 / C6 快照 / 护栏期望表）+ C-B4 的 `test_dma_boot` 11 断言 + `tb_riscv_full_soc` checks=8 **逐字仍绿** + 迁移后的三条核级判据逐字仍绿 |
| **a2** | **判据批**：等价性（改路径前后**逐拍**比对六项）+ 未映射地址 DECERR + 变异自证 ≥ 2 条 | AC4 的承重判据 |
| **a3** | **产物面批**：层次化 module 集 + 根端口面 9 + 期望源 + 独立 TB 两形态共用 | `verify_examples_rtl_sim` ⑧ / ⑧' + 层级等价 |
| **a4** | **收口批**：全量 ctest + mini 零回归四条 + 验收报告 + 归档 + 回填 | — |

⇒ ⇒ **a 批不含**：L2 · DRAM 模型 · MMIO 改挂 full（= b 批）。

## 6. C-B5a 收口状态（2026-12-03 · ✅ 已归档）

- **归档**：change `rv32i-full-interconnect-2026-12` → `openspec/changes/archive/
  2026-12-03-rv32i-full-interconnect-2026-12/`（4 批 a1–a4 · 验收 **1/3 轮 PASS** · critic 2 轮
  ⇒ 第 2 轮 APPROVE）
- **用户裁决①②③④⑤ 全部落地**：核纯化（I/D-TCM 外移到 SoC 级 · 核端口面 **69 → 117** ·
  `prog_*` 归 SoC 根 · 根端口面仍 **9**）· SoC 级 `AxiInterconnect4x4` + 窗口表
  `FullSocInterconnectMap`（下标 == 从口下标 · MMIO 不进表 ⇒ **DECERR**）· DMA 数据面经互连
  （目标仍是 I-TCM）· mini 线零回归（八条全绿）· MMIO 继续挂 Lite 互联
- **本次新增的两条待拾取项**（本文件此前只点名了 ADR-077 D1 的 addendum ⇒ ⇒ 现补齐）：
  ① ✅ **已闭（2026-12-03）**：ADR-078 **D11** 的 dated addendum ⇒ ⇒ 载体 =
  `docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md` **§7.5**（+ §2.11 与 ADR-084 头部的
  dated 指针）⇒ ⇒ 「DMA 目标 = I-TCM」**锁死** ⇒ ⇒ 「DMA 数据面**不经** full 互连」只作
  **S4c-2 批内**的历史限定 ⇒ ⇒ 与 §4.2 的「ADR-077 D1 的 dated addendum」**两条均已闭**
  （A2 载体 = `docs/adr/ADR-077-...md` §5 末尾 dated addendum）⇒ ⇒ 审稿 = oracle 2 轮 + critic 2 轮全闭
  ⇒ ⇒ 记录 = `.rddf/reviews/ADR-085-runtime-guard-budget-and-timeout-semantics.md`
  ⇒ ⇒ **副作用** = C-B6 的 Q1 候选收窄（「DMA 写 DRAM」被决策面排除）· C-B7 的 Q1 代价明确
  ⇒ ⇒ **派生残余** = full 线 SoC 根的 `kind` 归属待裁决 ⇒ ⇒ roadmap **C-D3**
  ② ⚠️ **已知判据缺口**：**互连路由在 Verilog 侧是否等价 = 目前无判据**（U1–U6 只在解释器 +
  test-only 探针 · full 线 `VERILATOR_E2E_TOTAL=0` / dual parity = 0 ⇒ 产物级只覆盖 store/writeback
  事件，**不覆盖**「哪一路被选中」）⇒ ⇒ 归 **b 批**（互连必然进产品面）或独立 parity 扩展
- **b 批残余**：**C-B5b = L2 + DRAM**（互连已就位 · s2/s3 预留 tie 0 · 用户裁决 = L2 write-through
  + DRAM 可编程数组）⇒ ⇒ **已立项** = `rv32i-full-l2-dram-2026-12`（roadmap **C-B6** · 批次 b1–b4
  · **未开工** ⇒ ⚠️ 其 **Q1**（DRAM 初值装载通道）若触碰**根端口面（ADR-077 D3）**或 **DMA 目标
  （ADR-084 Q0）** ⇒ ⇒ **交 architect**）
- **残余③ 已立项** = `rv32i-full-interconnect-parity-2026-12`（roadmap **C-B7** · 批次 p1–p3
  · **未开工** ⇒ ⚠️ 其 **Q1**（可观测手段）若需改**根端口面 9** ⇒ ⇒ **交 architect**）
- **库层 R1 / R2 / R3 已立项** = `rv32i-tcm-slave-cache-port-cleanup-2026-12`（roadmap **C-B8**
  · 批次 c1–c3 · **未开工** ⇒ ⚠️ R2 / R3 属**公开 API 变更** ⇒ ⇒ 走「移除 / 改名登记」+ 机械探针）
- **预存红与 CI 面已立项** = `guard-ci-red-debt-2026-12`（roadmap **C-D2** · 批次 g1–g5 · **未开工**
  ⇒ ⚠️ 其 **Q3**（运行时预算口径）**待用户裁决** ⇒ ⇒ 未裁决不得改预算默认值）
- **立项产物已落地（2026-12-03）**：四个 change 各带一份 **improvement 草稿**
  （`.rddf/improvements/{rv32i-full-l2-dram-2026-12, rv32i-full-interconnect-parity-2026-12,
  rv32i-tcm-slave-cache-port-cleanup-2026-12, guard-ci-red-debt-2026-12}.md` · 5 段 · front-matter 合法）
  ⇒ ⇒ 那是 rdd-builder P0 的**输入工件**；⚠️ `.rddf/state/.planner-handoff.json` 属 **rdd-planner 的
  owns** ⇒ ⇒ **builder 不得手写** ⇒ ⇒ 若走增强层路径，须由 rdd-planner 更新 handoff
- **母 improvement 已回填**：`.rddf/improvements/rv32i-soc-platform-2026-11.md` 的 `残余` 段
  （五项）与 `进度` 段已同步；roadmap `.rddf/roadmap/soc-bus-changes-2026-11.md` 的 C-B5 行 + §3.7 已更新
