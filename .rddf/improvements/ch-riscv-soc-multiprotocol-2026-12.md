---
name: ch-riscv-soc-multiprotocol-2026-12
priority: P1
source: ADR-098（Accepted · 2026-12-21）D3/D5/V5；ADR-099（Accepted · 2026-12-23）D1/D6/D7 ⑲；用户 2026-12-21 批准 ADR-098 并指示 planner
  据 ADR 立项 （拆分为 ch-cache / bridge / mini-soc / full-soc / 多协议 wrapper）
phase: phase-6
category: interconnect
type: feature
状态: approved（planner 2026-12-21 批准 · **2026-12-23 按 ADR-099 回写产品形态** · metis 第 2 轮批量 4 份已处置 · **2026-12-28 planner 补 A9（撤销 ADR-099 G-4 的 `V5 · 9 协议组件级面` 限定 · 逐项撤销 · 此前本稿全文 0 命中「撤销」⇒ V5 撤销义务空挂）** · 待 builder P0）
状态依据: planner 2026-12-21 起草并批准（ADR-098 Accepted 后立项）；**2026-12-23 按 ADR-099（Accepted · 2026-12-23 用户签批）回写产品形态**（metis 第 2 轮批量 4 份已处置，见
  `## metis 结论`）；**2026-12-28 补 A9（撤销 AC）· 依据 = 治理批 `adr-092-102-governance-alignment-2026-12` 的 G-4（ADR-099 dated addendum 2026-12-28 的 10 行未闭合子项清单）· 本稿只承接其中 1 行（`V5 · 9 协议组件级面`）· 其余 9 行归 `ch-riscv-full-soc-2026-12` 的 A9 ⇒ 两稿撤销范围互斥且并集 = 10 行**
created_at: 2026-12-21
evidence: unmeasured
依赖: ADR-099, ADR-098, ADR-092, ADR-093, ADR-094, ADR-095
上游依赖（硬）: ch-riscv-mini-soc-2026-12（共享 SoC core + 薄 wrapper 框架 + s2 接缝）· ch-cache-stream-native-2026-12（A5 cache×9 兼容 smoke 前置）· **ch-riscv-soc-product-shape-2026-12（`include/ch-dev/**` 片上从端设备库 · 产品形态前提）**
落地责任（本 change 认领 · ADR-099）: 不直接认领 ADR-098 的 Amends ①-⑦（由 product-shape / mini-soc / full-soc 认领）；但 MUST 遵守 ADR-099 D1/D6/D7 ⑲（s2 组件级变体面 · AHB 门仅作用 s2 · 载体/登记面）。
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: `ch-riscv-soc-multiprotocol` —— 其余 7 个 MemMapped 协议薄 wrapper + AHB-Lite 能力门 + 9 协议 smoke

**主题**: stream-native cache 与 ch-riscv SoC 组合（ADR-098）

- **关联 ADR**: `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`（**Accepted** · 2026-12-21）D3 能力矩阵 / D5 / V5 ·
  ADR-092（三族规范）· ADR-093（适配器契约 / 协议矩阵）· ADR-094（真实协议适配器 / §6.4 错误应答）·
  ADR-095（示例形态）
- **关联 change**: `openspec/changes/ch-riscv-soc-multiprotocol-2026-12/`（待 builder P0 由本 improvement 生成）
- **上游依赖（硬）**: `ch-riscv-mini-soc-2026-12`（共享 SoC core 落点 + AXI4-Lite/APB 薄 wrapper 框架）+ 
  `ch-cache-stream-native-2026-12`（A5 cache×9 兼容 smoke 的前置）；与 `ch-riscv-full-soc-2026-12` 无硬依赖
  （共享 common 目录/计数锚点 ⇒ 建议实施顺序 mini → full → multiprotocol，后合入者统一刷新共享登记/锚点）
- **审稿指针**: `.rddf/reviews/ADR-098-ch-cache-and-ch-riscv-soc.md`

## metis 结论

- **第 1 轮（2026-12-21 · 批量 5 份合并轮）已逐条处置**：
  1. **依赖收口**：本稿硬依赖 = `ch-riscv-mini-soc-2026-12`（共享 core/wrapper 框架与 AXI4-Lite/APB 参考协议）
     **+ `ch-cache-stream-native-2026-12`**（A5 cache×9 兼容 smoke 的前置；已补进上游依赖）；与 full-soc 无硬依赖，
     但共享 common 目录/计数锚点 ⇒ 建议实施顺序 mini → full → multiprotocol（后合入者统一刷新共享登记/锚点）。
  2. **范围/能力命名诚实化**：本 change 只新增 **7** 个协议薄 wrapper（AXI4-Full、Wishbone classic、Wishbone
     pipelined、AHB-Lite、Avalon-MM、TL-UL、TL-UH）；9 协议能力矩阵的另 2 个（AXI4-Lite/APB）由 mini/full 变更
     交付；capability 名改为 `ch-riscv-soc-multiprotocol`（7 协议 wrapper + AHB-Lite 能力门；9 协议矩阵归属表见本稿）。
     其余 7 协议官方镜像端到端为**显式延后项**，在 improvement 本体（本稿 §显式延后项）承载，不推给未生成的 proposal。
  3. **设计前置（已写入本稿）**：wrapper 文件命名 `examples/ch-riscv-soc-common/ch_riscv_<proto>_wrapper.h`
     （`axi4_full` / `wishbone_classic` / `wishbone_pipelined` / `ahb_lite` / `avalon_mm` / `tilelink_ul` /
     `tilelink_uh`；AHB 能力门在 `ahb_lite` wrapper 头内，位于 canonical slave 输入与 `AhbLiteAdapter` 之间）；
     测试落点：协议 wrapper 级 Catch2 放 `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`
     （examples 侧测试可 include examples 头；注册 CTest 并同步 `EXAMPLES_TEST_SOURCES` 锚点），
     不新增 examples main 程序（`examples 的 main()` 计数不变）；结构判据扩展既有
     `scripts/verify_ch_riscv_soc_structure.sh`（不另造脚本）；AW 能力门拦截发生在 canonical slave 侧（adapter 之前），
     被拒写期间 `wr_addr_ready`/`wr_beat_ready` 仅用于排空（不触发任何 AHB `htrans`/`haddr`/`hwdata` 变化），
     `wr_resp` 保持至上游握手 + id 回显；正常全宽写/读有正向对照。
     **SB/SH 判据层级**：wrapper/canonical 级 `PutPartial`/非全 1 `wstrb` 写请求（非 RV32I 指令级 e2e）；
     6 个 wstrb-capable 协议（AXI4-Full、WB×2、Avalon-MM、TL-UL、TL-UH）验证读回 + 邻字节保持；AHB-Lite 验证
     显式保持型 `SlaveErr` + 零 AHB 总线写；AXI4-Lite/APB 的 SB/SH 判据归 mini/full 变更。
  4. **登记/护栏**：`input-port-required-registry.md`（若 wrapper 为带 `rst_n` 组件）；字段契约 `ahb_lite` 行 10 列
     全非空 + 捕获测试名 + 变异；`interconnect_field_contracts.py` R3 扫描面扩
     `test_ch_riscv_soc*.cpp`（及 examples 测试目录如 R3 支持）前先确认，保持捕获测试落在 `tests/` 内；延后项登记本稿；
     根 `AGENTS.md` 锚点/AUTO/`verify_agents_size.sh`（根文件仅索引，细节写入各 AGENTS/capability）。
  5. **保护面措辞澄清**：保护面 = 源码/既有文档路径；登记/文档面（examples CMake/`.non-product-lines`/`.rddf/checks/*`/
     AGENTS 锚点）允许改动。
  6. **可判性修正**：删去「等价判据 / 如需要」措辞；A5 改为固定对象（cache 单拍 fill 经 9 协议 adapter 的组件级
     组合 smoke，逐协议列举）；构建并发取 `scripts/build-budget.sh` token + `nice -n 10`。
  7. **V 映射**：本稿 = ADR-098 **V5**（其余 7 协议 + 9 协议能力矩阵归属）+ V7（wrapper 相关部分）；
     **V8** 由 architect 跨角色收口。
- **⚠️ 第 2 轮（2026-12-23 · metis 批量 4 份，按 ADR-099 回写）= 材料（不构成判定）**：

  | # | metis 建议 | 处置（落在本稿哪一段） |
  |---|---|---|
  | **P0-1** | 3 份回写稿必须按 **ADR-099 D7 ⑱ 的 7 项 AC 面**逐条替换（观察口/拓扑/端到端路径/cache 接缝/装载+tohost/登记面/Out-of-Scope 措辞） | ✅ 本稿不拥有观察口/端到端/装载+tohost（归 mini/full）；本稿受影响面已回写：**拓扑（S=3，变体只作用 s2）**、**端到端归属（协议无关，官方镜像端到端 = 显式延后项）**、**登记面（D7 ⑲ 载体/CTEST/EXAMPLES_TEST_SOURCES；不进 soc 桶/不进 D4′）**、**Out-of-Scope 措辞（片上 regblock/设备库归 product-shape）** |
  | **P0-2** | 补 ⑱ 未展开但会致错的 5 项规格（产品面仅 AXI4-Lite / 9=1+8 且只作用 s2 / AHB 门只作用 s2 / 系统复位含 s2 外部从端 / obs 语义 / `prog_*` 细则） | ✅ 本稿展开与自身相关的 3 项：**产品面仅 AXI4-Lite**；**9 协议 = 1 产品面 + 8 组件级变体，组件级变体只作用 s2**；**AHB-Lite 能力门只作用 s2**（canonical 从端输入与 adapter 之间）⇒ 不触及 s0/s1；obs/prog_* 语义归 mini/full（本稿不触） |
  | **P0-3** | ADR-098 Amends ②③④⑤⑥ 的落地责任无人认领 | ✅ **不认领** ①-⑦（归 product-shape / mini-soc / full-soc）；本稿 frontmatter 明示 |
  | **P1-5** | multiprotocol 的「官方镜像端到端延后」与 ADR-099 D6「改跑片上 RAM 路径（协议无关）」存在语义冲突 | ✅ **已消解**：9 协议 = **1 产品面（AXI4-Lite）+ 8 组件级变体**（仅作用 s2）；官方 riscv-tests 端到端**只跑片上 RAM 路径（协议无关）**（归 mini/full）⇒ **不存在**「按协议分叉的官方镜像端到端」；本稿的 8 个组件级变体 = 组件级 smoke（装配/emit + 单读写 + SB/SH）+ cache×9 兼容 smoke，**不承载官方镜像端到端**（这是 ADR-099 D6 的必然结果，不是延后项） |
  | **P2-4** | AHB-Lite 能力门位置判据需写明「只作用 s2」 | ✅ 已写入 §架构依据 / A4（位置 = wrapper 内、canonical 从端输入与 adapter 之间；**只作用 s2，不触及 s0/s1**） |

## 架构依据

- **ADR-098 D3 首期协议能力矩阵（9 个 MemMapped 协议；本 change 交付其余 7 个薄 wrapper）**：

  | 协议 | canonical IDW | 字节写选通（wstrb） | 首期 SoC 能力 / 限制 |
  |---|---|---|---|
  | AXI4-Full | 4 | wstrb 转接 | adapter 上限 = 单拍 + INCR/FIXED burst；**首期 SoC 只发单拍（`len=0`）**；SB/SH 支持 |
  | Wishbone classic | 1 | sel↔wstrb | 单拍；SB/SH 支持 |
  | Wishbone pipelined | 1 | sel↔wstrb | 单拍按序；SB/SH 支持 |
  | **AHB-Lite** | 1 | **无（适配器丢弃 wstrb）** | **受限：仅全宽写**；`PutPartial` / 非全 1 `wstrb` 在协议薄 wrapper 能力门拦截 ⇒ 保持型 `SlaveErr`（排空 `wr_beat` 至 `last`、id 回显）且**零 AHB 总线写**；**RV32I SB/SH 显式失败（不得整字覆盖）** |
  | Avalon-MM | 1 | byteenable↔wstrb | 单拍；SB/SH 支持 |
  | TL-UL | 4 | a_mask↔wstrb | 单拍；SB/SH 支持 |
  | TL-UH | 4 | a_mask↔wstrb | adapter 上限 = 多拍 Get/Put；**首期 SoC 仅发单拍（`len=0`）**；SB/SH 支持 |

  （AXI4-Lite 与 APB 两个参考协议薄 wrapper 已由 `ch-riscv-mini-soc-2026-12` 交付。）
- **薄 wrapper 形状（ADR-098 D3，文件钉死）**：每协议一个薄 wrapper 头
  `examples/ch-riscv-soc-common/ch_riscv_<proto>_wrapper.h`（`axi4_full` / `wishbone_classic` /
  `wishbone_pipelined` / `ahb_lite` / `avalon_mm` / `tilelink_ul` / `tilelink_uh`），只实例化对应 L2 adapter
  （`slave_in`/`slave_out` + `MemMappedSlaveErrGate`）+ 顶层 `XxxSlavePorts` 平铺引脚（宿主驱动外部从端）+
  必要协议专属能力门；**不含** `ChCpuCore` / `MemMappedCore` / cache 实例化；共享 SoC core 与薄 wrapper 内 adapter
  同参 `AW/IDW/DW/SW`（per-protocol IDW 见矩阵；`static_assert` 类型一致）；`rst_n` 根级；L1/Core 零协议分支。
- **AXI4-Lite / APB 两个参考协议**已由 `ch-riscv-mini-soc-2026-12` 交付（含其 SB/SH 判据）；本 change 交付其余 **7**
  个 wrapper。**9 协议 = 1 产品面（AXI4-Lite）+ 8 组件级变体**（ADR-099 D1）；**组件级变体只作用于 s2（对外扩展窗口）**（ADR-099 D6）。归属：1 产品面（mini/full）+ 8 组件级变体（APB 在 mini-soc + 本 change 7 个）= 9。
- **AHB-Lite 能力门位置（钉死，ADR-099 D6）**：在 `ch_riscv_ahb_lite_wrapper.h` 内、canonical slave 输入与 `AhbLiteAdapter`
  **之间**（adapter 之前）⇒ **只作用于 s2（对外扩展窗口）**，**不得触及 s0/s1 的片上设备**；被拒写期间仅用 `wr_addr_ready`/`wr_beat_ready` 排空 `wr_addr`/`wr_beat` 至 `last`，
  **不驱动任何 AHB `htrans`/`haddr`/`hwdata` 变化**；`wr_resp` 保持至上游握手 + id 回显；全宽读/写正向对照。
- **测试落点（钉死）**：协议 wrapper 级 Catch2 放
  `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`（examples 侧可 include examples 头；注册
  CTest 并同步 `EXAMPLES_TEST_SOURCES` / `CTEST_TOTAL` 锚点）；**不新增 examples main 程序**（`examples 的 main()`
  计数不变）；结构判据扩展既有 `scripts/verify_ch_riscv_soc_structure.sh`（mini 新建，不另造脚本）；
  **SB/SH 判据层级** = wrapper/canonical 级 `PutPartial` / 非全 1 `wstrb` 写请求（不做 RV32I 指令级 e2e）：
  6 个 wstrb-capable 协议（AXI4-Full、WB classic、WB pipelined、Avalon-MM、TL-UL、TL-UH）验证读回 + 邻字节保持；
  AHB-Lite 验证显式保持型 `SlaveErr` + 零 AHB 总线写；参考协议 AXI4-Lite/APB 的 SB/SH 判据归 mini/full。
- **AHB-Lite 能力门（D3/D6 · ADR-099 D6）**：落在 AHB-Lite 协议薄 wrapper（**不改 `include/interconnect/**`**，不进共享 SoC core）；
  拦截 `PutPartial` / 非全 1 `wstrb` 写请求，按 ADR-094 §6.4 形态回保持型 `SlaveErr`（排空 `wr_beat` 至 `last`、
  id 回显）且不驱动 AHB 总线事务；**只作用于 s2，不触及 s0/s1**；能力门处置行登记 `.rddf/checks/interconnect-adapter-field-contracts.md`
  （协议列 `ahb_lite`）+ 捕获测试；若需完整 RV32I 字节/半字写 ⇒ 另立 AHB 窄写/RMW 方案（非目标）。
- **D5 单拍通用**：首期 cache line-fill 单拍（`len=0`）对 9 个 MemMapped 协议接口通用 ⇒ 单拍协议不收到
  `len!=0`；burst 不属本 change；ADR-094 D3 的单拍协议拒收不变。
- **D6 边界（ADR-099 D6 细化）**：TL-C / CHI（PacketChannel 家族通道视图/一致性；CPU profile 明文不可混接）与 AXI4-Stream
  （StreamLink 非内存总线）**不宣称支持**；同族跨协议突发/窄传转换非目标；`InterconnectCrossFamilyGuard` 仍拒
  隐式跨族连接；**官方 riscv-tests 端到端只跑片上 RAM 路径（协议无关，归 mini/full）** ⇒ **不存在**「按协议分叉的官方镜像端到端」；本 change 的 8 个组件级变体**不承载**官方镜像端到端（这是 ADR-099 D6 的必然结果）。
- **保护面**：不改 `include/interconnect/**`（适配器复用既有）、`include/cpu/**`、`include/axi4/**`、
  `include/chlib/**`、`include/core/**`、`src/**`、`include/ch-cache/**`、`include/ch-cpu/**`、既有 examples、
  ADR-092..098 正文。

## 范围

- **In Scope**：
  - `examples/ch-riscv-soc-common/` 新增其余 7 个协议薄 wrapper（AXI4-Full、Wishbone classic、Wishbone pipelined、
    AHB-Lite、Avalon-MM、TL-UL、TL-UH）+ AHB-Lite 协议专属能力门；
  - 每协议 smoke 入口/测试（装配/emit smoke + 单读写 smoke；可放 tests 或 common 侧测试 helper）+ 登记；
  - **每协议 SB/SH 判据**：wstrb-capable 6 协议验证读回 + 邻字节保持；AHB-Lite 验证显式保持型 `SlaveErr` +
    零 AHB 总线写（不得整字覆盖）；单拍协议不收到 `len!=0`；
  - 字段契约表 `.rddf/checks/interconnect-adapter-field-contracts.md` 增 AHB 能力门行（协议列 `ahb_lite` +
    捕获测试名 + 改错必红变异）；必要处扩展扫描面（`interconnect_field_contracts.py` 捕获测试扫描面覆盖新增测试
    文件 + `--self-test`）；
  - cache 单拍 fill 对 9 协议兼容（至少组件级组合 smoke：cache 单拍 fill 经各协议 adapter 组合，非官方镜像端到端）；
  - 结构判据（覆盖 examples）：共享 core 唯一、薄 wrapper 不含 core/fabric/cache、L1/Core 零协议分支；
  - 示例/测试登记：`examples/.non-product-lines`（如新增目录）· `examples/CMakeLists.txt`（若新增 TB/目标）·
    `examples-rtl-sim-exclusions.tsv` · emit smoke 护栏 · 计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` /
    `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` / `examples 的 main() 程序`）按实增同步；
  - 其余 7 协议官方镜像端到端延后项显式登记（change notes/proposal Out of Scope）。
- **Out of Scope**：
  - `ch-riscv-mini-soc-2026-12` / `ch-riscv-full-soc-2026-12` / `ch-cache-stream-native-2026-12` /
    `ch-cpu-mem-bridge-2026-12` / **`ch-riscv-soc-product-shape-2026-12`（`include/ch-dev/**` 片上从端设备库）** 的主体交付（本 change 仅扩展 common wrapper 集与相关 smoke）；
  - **产品面协议**（AXI4-Lite，归 mini/full）· **官方 riscv-tests 端到端**（跑片上 RAM 路径、协议无关，归 mini/full）·
    AHB 窄写/RMW 支持 · TL-C / CHI / AXI4-Stream · 多 outstanding/乱序/WRAP/突发转换 · InstructionBuffer/StoreBuffer ·
    `include/interconnect/**` 等保护面改动 · ADR 正文修改；
  - **片上从端设备库 / s0/s1 拓扑 / `prog_*` / tohost 根自有观测口语义**（归 product-shape / mini-soc / full-soc）。

## 显式延后项（在本 improvement 本体登记，不推给未生成的 proposal）

- **ADR-099 D6 后不存在「按协议分叉的官方 riscv-tests 镜像端到端」**：官方端到端只跑片上 RAM 路径（协议无关，归 mini/full）。本 change 的 8 个组件级变体（APB + 本 change 7 个）= 组件级 smoke（装配/emit + 单读写 + SB/SH）+ cache×9 兼容 smoke，**不承载官方镜像端到端**（非延后，而是分工）。
- AHB-Lite 完整 RV32I `SB`/`SH` 语义（窄写/RMW）不实现：显式 `SlaveErr` + 零总线写；如需另立 AHB 窄写方案与 ADR。
- TL-C / CHI / AXI4-Stream 接入不在本架构范围（ADR-098 D3 明文不宣称）。

## Why

- ADR-098 D3 要求首期 9 个 MemMapped 协议薄 wrapper 都可用；mini/full 只先交付 AXI4-Lite + APB 两个参考协议
  端到端。其余 7 个 wrapper 独立成 change，避免把「9 协议装配/smoke + AHB 限制」塞进 mini/full 的端到端范围。
- AHB-Lite 丢弃 `wstrb` 是既有适配器已知事实（字段契约表），必须由协议能力门显式失败并对 SB/SH 做判别性测试，
  否则整字覆盖会静默破坏内存/缓存一致性。
- 其余 6 协议均有字节写选通，应验证「读回 + 邻字节保持」以证明 wstrb 通路真通。

## What Changes

- 在 `examples/ch-riscv-soc-common/` 增 7 个薄 wrapper（每个只含对应 adapter + `XxxSlavePorts` 顶层引脚 + err gate；
  AHB-Lite 另含能力门）；per-protocol IDW static_assert；不创建协议分支于 L1/Core。
- 新增每协议 smoke（装配/emit smoke + 单读写 smoke）+ SB/SH 判据 + AHB 能力门测试（显式 `SlaveErr` + 零总线写）；
  cache↔9 协议兼容组件级组合 smoke；登记到 `tests/CMakeLists.txt` / examples 登记表 / 护栏 / 锚点。
- 字段契约表增 AHB 能力门行（`ahb_lite`）+ 捕获测试名 + 变异；结构判据更新；延后项显式登记。
- 保护面零改动；mini/full SoC 零回归。

## Acceptance

> 单一权威 = ADR-098 D3/D5/V5 + 本节；每条须有工具证据（命令 + 输出摘要），禁止凭 AC 文本推断。

- [ ] **A1 7 个薄 wrapper + per-protocol IDW**：`examples/ch-riscv-soc-common/ch_riscv_<proto>_wrapper.h` 7 个
  （`axi4_full` / `wishbone_classic` / `wishbone_pipelined` / `ahb_lite` / `avalon_mm` / `tilelink_ul` / `tilelink_uh`；
  各含对应 adapter slave 侧 + `XxxSlavePorts` 顶层平铺引脚 + err gate；IDW 依能力矩阵）；装配处 `static_assert`
  canonical 类型一致；共享 SoC core 唯一、wrapper 内无 core/fabric/cache 实例化、L1/Core 零协议分支
  （扩展 `scripts/verify_ch_riscv_soc_structure.sh` 规则 + 投毒）。
- [ ] **A2 每协议装配/emit smoke + 单读写 smoke（ADR-099 D7 ⑲）**：7 协议各自装配/emit smoke 与单读写 smoke 通过（手推期望断言、
  显式 PASS/FAIL；落 `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`，注册 CTest + 同步
  `EXAMPLES_TEST_SOURCES`/`CTEST_TOTAL` 锚点）；**载体钉死**：examples 侧测试源（可 include examples 头；根 `tests/` **不得** include examples）⇒ **不是** SoC 级根（不进 ADR-077 D4′ 枚举 / 不进覆盖表 `soc` 桶 / 不进期望源）；emit smoke 为**组件级 emit 断言**（在该 ctest 内跑 codegen 并检查产物，**不**进 `verify_examples_ch_cpu_emit.sh` 的 TB 清单）；单拍协议不收到 `len!=0`；不新增 examples main 程序（计数不变）。
- [ ] **A3 每协议 SB/SH 判据（wrapper/canonical 级）**：6 个 wstrb-capable 协议（AXI4-Full、WB classic、WB pipelined、
  Avalon-MM、TL-UL、TL-UH）验证 `PutPartial`/非全 1 `wstrb` 读回 + 邻字节保持；AHB-Lite 验证 `PutPartial`/非全 1
  `wstrb` ⇒ 显式保持型 `SlaveErr`（排空 `wr_beat` 至 `last`、id 回显）+ **零 AHB 总线写**（不得整字覆盖）；
  正向对照（全宽写/读）；AXI4-Lite/APB 的 SB/SH 判据归 mini/full 变更。
- [ ] **A4 AHB-Lite 能力门登记**：能力门位于 `ch_riscv_ahb_lite_wrapper.h` 内、canonical slave 输入与
  `AhbLiteAdapter` 之间（不改 `include/interconnect/**`、不进共享 SoC core）⇒ **只作用于 s2（对外扩展窗口），不得触及 s0/s1**；被拒写期间不驱动任何 AHB
  `htrans`/`haddr`/`hwdata` 变化，仅用 `wr_addr_ready`/`wr_beat_ready` 排空；`.rddf/checks/interconnect-adapter-field-contracts.md`
  增 `ahb_lite` 处置行（10 列全非空）+ 捕获测试名 + 改错必红变异；`interconnect_field_contracts.py` R3 扫描面扩展
  `test_ch_riscv_soc*.cpp`（或确认捕获测试落 `tests/` 内）+ `--self-test`。
- [ ] **A5 cache 单拍 fill × 9 协议兼容**：固定对象 = cache 单拍 fill 经 9 协议 adapter（AXI4-Lite/APB + 新增 7）的
  **组件级组合 smoke**（`test_ch_riscv_soc_protocols.cpp` 或同 change 固定测试文件，逐协议一例）；
  前置 = `ch-cache-stream-native-2026-12` 已交付；`InterconnectCrossFamilyGuard` 仍拒隐式跨族连接。
- [ ] **A6 边界与分工（ADR-099 D6）**：**官方 riscv-tests 端到端只跑片上 RAM 路径（协议无关，归 mini/full）**；本 change 的 8 个组件级变体**不承载**官方镜像端到端（分工，非延后）；TL-C / CHI / AXI4-Stream 无支持宣称（文档/示例检查）；AHB 窄写/RMW 非目标登记；**AHB-Lite 能力门只作用 s2**。
- [ ] **A7 登记/锚点/护栏**：`examples/.non-product-lines` / `examples/CMakeLists.txt` / `examples-rtl-sim-exclusions.tsv` /
  扩展既有 `scripts/verify_examples_ch_cpu_emit.sh` / `runtime-budget-registry.tsv` / 根 `AGENTS.md` 计数锚点/AUTO 块 /
  `verify_agents_size.sh` 同步且绿（按实增）；`verify_examples_ch_cpu_emit.sh` / `verify_example_test_wiring.sh` /
  `verify_examples_rtl_sim_coverage.sh` / `verify_runtime_budget_registry.sh` / `verify_product_lines.sh` /
  `verify_test_counts.sh` / `verify_interconnect_field_contracts.sh` / `verify_interconnect_protocol_isolation.sh` /
  `verify_docs_links.sh` / `verify_input_port_required_registry.sh`（主 + `--self-test`）/ `verify_rst_n_wiring.sh`
  全绿；改动护栏 `--self-test`；`input-port-required-registry.md` 若 wrapper 含 `rst_n` 则登记行 + 驱动用例指针
  （`sim.set_input_value`；测试注释不写带 `rst_n` 类名）。
- [ ] **A8 保护面/回归/构建**：保护面（**源码/既有文档路径**，ADR-098 D6 清单）零 diff（examples CMake/`.non-product-lines`/
  `.rddf/checks/*`/AGENTS 锚点属允许的登记/文档面）；ADR-092..098 正文零 diff；mini/full SoC 与
  `examples/ch-riscv-mini` 零回归；全量构建 0 error（并发度取 `scripts/build-budget.sh` token，不写死 `-jN`；
  重构建 `nice -n 10`）；测试计数锚点按实增显式同步。
- [ ] **A9 撤销 ADR-099 G-4 的「首期仅 mini」限定中属本 change 的那 1 行（逐项撤销 · 2026-12-28 补 · 此前本稿全文 0 命中「撤销」⇒ V5 的撤销义务空挂）**：本 change 归档**同批**，以 **dated addendum** 撤销 `docs/adr/ADR-099`（dated addendum 2026-12-28 · G-4）引入的「**首期仅 mini 档**」限定中**属本 change 的那 1 行**：

  | V · 子项 | 当前缺口 | 承接方 | 撤销触发条件 | 本 change 的闭合证据落点 |
  |---|---|---|---|---|
  | **V5 · 9 协议组件级面** | 8 个变体未实施（AXI4-Lite 已由 mini 批承接） | **本 change**（`ch-riscv-soc-multiprotocol-2026-12`） | 本 change 落地后**逐项**撤销 | A1（7 个薄 wrapper + per-protocol IDW）· A2（每协议装配/emit smoke + 单读写 smoke）· A3（每协议 SB/SH 判据）⇒ 逐协议给出「已闭合」+ 证据 |

  ⇒ ⇒ **只撤本表这 1 行** ⇒ **不得**越权撤销其余 9 行（那 9 行由 `ch-riscv-full-soc-2026-12` 的 **A9** 承接 ⇒ 两稿的撤销范围**互斥且并集 = ADR-099 的 10 行清单**）⇒ ⇒ **逐项撤销**（8 个组件级协议变体逐个给「已闭合」+ 证据）⇒ **不得**整条「V5 一并撤销」而留下未核销子项 ⇒ ⇒ 撤销后 ADR-099 的 V5 判据恢复为**目标态**（「9 协议各有组件级装配 / emit smoke + 单读写 smoke + SB/SH 判据」）⇒ ⇒ **本 A9 与本 change 的归档是同一原子动作**（同批提交）⇒ 撤销动作含**验收范围收窄的反向**（恢复原范围）⇒ 按 architect 的「实质变更 ⇒ oracle → critic 双审」路径复核 ⇒ 结论落 `.rddf/reviews/ADR-099-ch-riscv-soc-product-shape.md`（**追加**，不回改既有行）。

## Capabilities

- **新增**：`ch-riscv-soc-multiprotocol` —— **8 个组件级协议变体**的薄 wrapper（APB + AXI4-Full / WB×2 / AHB-Lite / Avalon-MM / TL-UL / TL-UH；**产品面 = AXI4-Lite 归 mini/full**）+ AHB-Lite 能力门契约（**只作用 s2** · IDW/字节选通 · 单拍通用 · AHB 显式失败零总线写 · 薄 wrapper 结构判据；官方镜像端到端跑片上 RAM 路径、组件级变体不承载）。经 change spec delta（ADDED）新增。
- **复用/不改**：`generic-interconnect-contract`（L1/L2 与 12 协议适配器，不改）· `ch-riscv-soc-mini` /
  `ch-riscv-soc-full`（共享 core/wrapper 框架）· `ch-cache-stream-semantics`（单拍 fill 语义）·
  `examples-rtl-sim-coverage`。

## Impact

- **改动面**：`examples/ch-riscv-soc-common/**`（增 7 wrapper + AHB 能力门）· 每协议 smoke 测试文件 +
  `tests/CMakeLists.txt` · `.rddf/checks/interconnect-adapter-field-contracts.md` ·
  `scripts/lib/interconnect_field_contracts.py`（如扫描面扩展 + `--self-test`）· 示例/护栏登记与计数锚点 ·
  结构判据 · change 文档。
- **保护面零改动**（源码/既有文档路径）：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、
  `include/chlib/**`、`include/core/**`、`src/**`、`include/ch-cache/**`、`include/ch-cpu/**`、既有 examples、
  ADR-092..098 正文；登记/文档面（`examples/CMakeLists.txt`、`.non-product-lines`、`.rddf/checks/*`、根 `AGENTS.md`
  锚点）允许改动。
- **风险**：① AHB 若漏拦截 ⇒ 整字覆盖（A3 零总线写判据兜底）；② 薄 wrapper 复制 SoC core 的诱惑 ⇒ 结构判据 + 投毒；
  ③ per-protocol IDW 类型不匹配 ⇒ 装配 `static_assert`；④ 单拍协议收到 `len!=0` ⇒ 适配器显式报错/测试；
  ⑤ 官方镜像端到端跑片上 RAM 路径（协议无关）⇒ 组件级变体不承载端到端，边界由 A6/A2 明示；⑥ 新增示例/测试 target 影响计数锚点 ⇒ 同步；⑦ AHB 能力门误作用于 s0/s1 ⇒ A4 位置+作用域断言。
- **依赖**：上游硬依赖 = `ch-riscv-mini-soc-2026-12`（共享 core/wrapper 框架 + s2 接缝）+ `ch-cache-stream-native-2026-12`（A5）+ **`ch-riscv-soc-product-shape-2026-12`（`include/ch-dev/**` 片上从端设备库 · 产品形态前提）**；ADR-094 的 7 个协议适配器为既有
  实现（不改）；ADR-099（Accepted）D1/D6/D7 ⑲ + ADR-098 D3/D5 为设计权威。
