---
name: ch-riscv-full-soc-2026-12
priority: P1
source: ADR-098（Accepted · 2026-12-21）D1/D3/D7/V4；用户 2026-12-21 批准 ADR-098 并指示 planner
  据 ADR 立项 （拆分为 ch-cache / bridge / mini-soc / full-soc / 多协议 wrapper）
phase: phase-6
category: cpu
type: feature
状态: approved（planner 2026-12-21 批准 · **2026-12-23 按 ADR-099 回写产品形态** · metis 第 2 轮批量 4 份已处置 · 待 builder P0）
状态依据: planner 2026-12-21 起草并批准（ADR-098 Accepted 后立项）；**2026-12-23 按 ADR-099（Accepted · 2026-12-23 用户签批）回写产品形态**（metis 第 2 轮批量 4 份已处置，见 `## metis 结论`）；**2026-12-28 planner 实质修订**：`REGISTERED_SOC` 2→4 改为 **3→4**（起点 3 = mini 批已落地的现值）· **Amends ⑥ 的 front-matter 与 A6/A8 的矛盾已消**（`ChRiscvMiniSocTop` 已随 mini 批落地 / `ChRiscvFullSocTop` 由本 change 落地）· **A8 改为「只追加 full 档位的增补性 dated 段，mini 侧 `ADR-098:205-213` 不回改不重写」** · **A6 补 ADR-099 D7 ⑫ 的两项 RTL 产品面产物**（`tb_ch_riscv_full_soc.sv` + `soc-rtl-expectations.md#ch-riscv-full-soc`）· **新增 A9（同批撤销 ADR-099 G-4 限定 · 逐项撤销语义）** 与 **A10（撤销动作的审稿）** · **Out of Scope 的「ADR 正文修改」一刀切改为「例外：A8/A9 显式具名的 dated 段」** ⇒ **本稿状态仍为 `approved`（2026-12-21 planner 批准）· 上述为对已批准稿的实质修订 ⇒ 已重新核对与 ADR-099 Amends ⑥ / A6 / A8 的一致性** · **2026-12-28 planner 二次修订（oracle 第 6 轮 B5）**：A9 的 G-4 子项明细表补入 **V4②③⑥ 行的「闭合证据落点」**（原写「本 change 的 cache 接缝判据」= **悬空引用** ⇒ 改为「待本 change P0 时由 change AC 具名承接 · 编号待 P0 后回填」）· A9 的**撤销触发条件措辞**与 ADR-099 侧 G-4 清单逐行拉齐 · 文档卫生（frontmatter 括号断裂 / 加粗嵌套 / 缺分号 / 过期句）修正
created_at: 2026-12-21
evidence: unmeasured
依赖: ADR-099, ADR-098, ADR-096, ADR-097, ADR-092, ADR-093, ADR-094, ADR-095
上游依赖（硬）: ch-riscv-mini-soc-2026-12（共享 SoC core + 协议 wrapper 框架）· ch-cache-stream-native-2026-12（I/D cache）· ch-cpu-mem-bridge-2026-12 · **ch-riscv-soc-product-shape-2026-12（`include/ch-dev/**` 片上从端设备库 · 硬前置）**
落地责任（本 change 认领 · ADR-099 Amends）: '**Amends ②③④⑤**（ADR-098 的 D3 拓扑句 / D2 组装顺序 / D3·V4 观察口 / V4·V5 端到端面）—— **Amends ① 与 ⑦ 归 `ch-riscv-soc-product-shape-2026-12`**；**Amends ⑥**（ADR-077 D4′ SoC 级根枚举 + 覆盖表 `soc` 桶）**分两部分**：`ChRiscvMiniSocTop` 部分已随 mini-soc 批落地（不重复落）；**`ChRiscvFullSocTop` 部分由本 change 落地**（同 A6/A8）'
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: `ch-riscv-full-soc` —— 带 I/D stream cache 的 full SoC（多从口窗口 + RAM/MMIO 旁路）

**主题**: stream-native cache 与 ch-riscv SoC 组合（ADR-098）

- **关联 ADR**: `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`（**Accepted** · 2026-12-21）·
  ADR-096（ch-cpu 核 / D5 L5）· ADR-097 · ADR-092/093/094（互连 L1/L2/适配器）· ADR-095 D1（示例形态）
- **关联 change**: `openspec/changes/ch-riscv-full-soc-2026-12/`（待 builder P0 由本 improvement 生成）
- **上游依赖（硬）**: `ch-riscv-mini-soc-2026-12`（共享 SoC core + 协议 wrapper 框架 + 参考协议）+
  `ch-cache-stream-native-2026-12`（`ChStreamICache` / `ChStreamDCache`）+ `ch-cpu-mem-bridge-2026-12`
- **审稿指针**: `.rddf/reviews/ADR-098-ch-cache-and-ch-riscv-soc.md`

## metis 结论

- **第 1 轮（2026-12-21 · 批量 5 份合并轮）已逐条处置**：
  1. **设计前置（已写入本稿，按 ADR-099 回写）**：cache 接缝 = **每腿一个组件实例的模板参数** `ILegSeam`/`DLegSeam`（full = `ChStreamICache`(`ReadOnly=true`)/`ChStreamDCache`；mini = `ChSocDirectPath` 直通；两变体同型 canonical 端口）⇒ **不再使用** `CachePolicy`/`NoCachePolicy` 策略对象命名；全仓仍只有一个共享 SoC core 定义。
     窗口几何（**固定 S=3**）：s0 `{0x8000_0000, 0x0002_0000}`（RAM，含 I 与 D/tohost）+ s1 `{0x1000_0000, 0x0000_1000}`（片上 MMIO 寄存器块）+ s2 `{0x4000_0000, 0x1000_0000}`（对外扩展窗口）；**cache 可缓存窗口只与 s0（RAM）**做子集/相等 `static_assert`（装配处 + 负例）⇒ 不覆盖 s1/s2。
     `tohost` = **写穿后 s0 RAM slave 的 `wr_obs_*` 在装配层判定**（地址 `0x8001_0000`，字对齐；读/未对齐不触发，部分写触发）；负向对照 tohost=3；**镜像装载走 SoC 根端口 `prog_*`**（绝对字节地址 · 4B 对齐 · 仅 `rst_n == 0` 有效）⇒ TB 不自建 RAM 从端模型。
     官方镜像子集同 mini（固定 12 个）；结构 Catch2 放根 `tests/test_ch_riscv_full_soc*.cpp`（不 include examples）；SoC 端到端 `examples/ch-riscv-full-soc/tb_ch_riscv_full_soc.cpp` 为 main（`CH_TRACKED_EXAMPLE_TARGETS`，不进 CTest）；结构护栏扩展 `scripts/verify_ch_riscv_soc_structure.sh`；emit 护栏控 `scripts/verify_examples_ch_cpu_emit.sh`。
  2. **与多协议 change 协调**：两者均触 `examples/ch-riscv-soc-common/**` 与共享登记/锚点；**建议实施顺序
     mini → full → multiprotocol**（后合入者统一刷新共享登记/锚点与计数；若并行则文件级互斥并声明 merge order）。
  3. **登记/护栏**：`.non-product-lines` 增 `examples/ch-riscv-full-soc`（full change 负责）；`input-port-required-registry.md`
     增 full SoC 顶层行 + 用例指针；`verify_ch_cpu_no_cpu_dep.sh` C1/C2 扩展覆盖 `examples/ch-riscv-full-soc/**` +
     新 `.d` 目标；`runtime-budget-registry.tsv` 增 guard-example 实测行；`examples-rtl-sim-exclusions.tsv` 行；
     根 `AGENTS.md` 手工 Test counts 表同步；带 cache SB/SH（AXI4-Lite/APB）读回 + 邻字节保持判据纳入 A2。
  4. **保护面措辞澄清**：保护面 = 源码/既有文档路径；登记/文档面（examples CMake/`.non-product-lines`/
     `.rddf/checks/*`/AGENTS 锚点）允许改动；不把 `include/ch-cache/**` 纳入「可按需修补」的开口（若发现 cache 缺陷
     按 blocker 退回/新开修复项，不在本 change 静默扩面）。
  5. **可判性修正**：删去「按 change 设计定 / 若需缺陷修复」措辞；**端到端跑片上 RAM 路径（协议无关）**，官方镜像子集固定枚举（12 个）；构建并发取 `scripts/build-budget.sh` token + `nice -n 10`。
  6. **V 映射**：本稿 = ADR-098 **V4（full 部分）+ V6 + V7（full 相关部分）**（按 **ADR-099** 回写后的口径：S=3 闭合形态 / 根自有观测口 / 片上 RAM 端到端 / `prog_*` / cache 接缝 = 每腿组件实例）；
     **V8** 由 architect 跨角色收口。

## 架构依据

- **ADR-099 D1（权威 · 取代 ADR-098 D3 的拓扑与落点描述）**：`ch-riscv-full-soc` = mini 档 + I/D `ChStream*Cache`（位于 bridge 之后、fabric 之前，
  每腿一套）+ `MemMappedCore<M=2,S=3>`（**s0 片上 RAM 从端 / s1 片上 MMIO 寄存器块 / s2 对外扩展窗口**）+ s2 的协议适配器。
  两档共享**同一** SoC core 定义（`examples/ch-riscv-soc-common/`；mini/full 仅模板参数/配置区分 cache 有无），
  不分叉核、不复制 SoC core、不建 `examples/ch-riscv-full`（ADR-096 D3 取消的核线）。
- **ADR-099 展开规格（回写面 · 5 项 · 硬条目）**：① **产品面协议仅 AXI4-Lite**；9 协议 = **1 产品面 + 8 组件级变体**，**组件级变体只作用于 s2** ② **AHB-Lite 能力门只作用于 s2**（在变体 wrapper 内、canonical 从端输入与 adapter 之间）⇒ **不得触及 s0/s1** ③ **系统级复位含 s2 外部从端**（共享 `rst_n`；复位后外部从端不得补送旧响应；CPU-only 复位不在契约内）④ **根自有观测口语义**（`obs_retire_count` = 核 `obs_instret` 拍间差分累计；3 个 `obs_*_err` = **粘滞**、清除**仅由 `rst_n`**；`obs_tohost_valid` = **单拍脉冲**）⑤ **`prog_*` 细则**（绝对字节地址 · 4B 对齐 · 仅全字写 · **仅 `rst_n == 0` 有效** · 未对齐/不落 s0/`rst_n == 1` ⇒ 无效果）。
- **cache 连接（D1/D2/D3）**：`ch-cpu core → ChCpuMemBridge → ChStreamICache/DCache → MemMappedCore → L2 adapter`；
  cache 端口为 canonical MemMapped（上游 `MemMappedMasterPorts` / 下游 `MemMappedSlavePorts`）；首期单拍 fill；
  write-through、窗口旁路。
- **D3 拓扑与窗口（ADR-099 D1 · 固定 `S=3`）**：`WindowTable` 要求窗口数 == 从口数（S）⇒ **full SoC 固定 `S=3`**：

  | 从口 | 窗口（base / size） | 下游 |
  |---|---|---|
  | **s0** | `0x8000_0000` / `0x0002_0000` | **片上 RAM 从端**（`ChMemMappedRamSlave`） |
  | **s1** | `0x1000_0000` / `0x0000_1000` | **片上 MMIO 寄存器块**（`ChMemMappedRegBlock`） |
  | **s2** | `0x4000_0000` / `0x1000_0000` | **对外扩展窗口** → 协议薄 wrapper 的 L2 adapter + 顶层 `XxxSlavePorts` |

  ⇒ **L2 adapter 只在协议薄 wrapper**（共享 core 只暴露 s2 的 canonical 主端侧接口）；**cache 可缓存窗口只与 s0（RAM）窗口**做子集/相等 `static_assert`（装配处 + 负例编译目标）⇒ **不覆盖 s1 / s2**。
- **顶层端口/参数面**：`XxxSlavePorts` 平铺协议引脚 + adapter slave 侧 + `MemMappedSlaveErrGate` + `rst_n` 根级；
  共享 SoC core（ch-cpu 核 + 同参 bridge/cache/`MemMappedCore`）与薄 wrapper 内 adapter 同参
  `AW/IDW/DW/SW`（per-protocol IDW；`static_assert` 类型一致）；`IDW=1` 变体 tag 回绕用例。
- **D7 系统复位契约**：SoC 顶层 `rst_n` = 系统级同步复位（SoC 内组件 + 外部协议从端共接/同复位；
  复位时全部端点放弃在途事务、从端不得复位后补送旧响应）；full SoC 须验证带 cache 的途中复位后首笔事务正确、
  cache 状态被 `rst_n` 清空（不复活旧行）；CPU-only 复位不在契约内。
- **D4 无额外缓冲**：路径固定 `core → bridge → cache → fabric`；不新增 InstructionBuffer / StoreBuffer /
  直通 shim。
- **D6 保护面**：不改 `include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、
  `include/core/**`、`src/**`、既有 examples（含 `examples/ch-riscv-mini`）、ADR-092..097 正文；
  本 change **消费** `ch-cache-stream-native` 已交付的 `include/ch-cache/**`（不修改；若发现 cache 缺陷按 blocker
  退回 cache change 或另立修复项，不静默扩面）。
- **设计前置（已钉死，builder 不再重开）**：
  - **cache 接缝（ADR-099 D3 · 取代「`CachePolicy` 策略对象」）**：接缝 = **每腿一个组件实例的模板参数**（共享 core 取 `ILegSeam` / `DLegSeam` 两个类型参数）⇒ full = `ChStreamICache`（I 腿 · `ReadOnly=true`）/ `ChStreamDCache`（D 腿）；mini = `ChSocDirectPath`（**字段逐字直通** · **不得**命名为 `shim`/`passthrough_stub`）⇒ 两个变体**必须暴露同一组 canonical 端口**（上游 `MemMappedMasterPorts` / 下游 `MemMappedSlavePorts` / 根级 `rst_n`）⇒ 满足 ADR-098 D3「全仓仅一个共享 SoC core 定义」。
  - **窗口几何（ADR-099 D1）**：三窗口 = s0 `{0x8000_0000, 0x0002_0000}`（RAM，含 I `0x8000_0000` 与 D/tohost `0x8001_0000`）· s1 `{0x1000_0000, 0x0000_1000}`（片上 MMIO 寄存器块）· s2 `{0x4000_0000, 0x1000_0000}`（对外扩展窗口）；**cache 可缓存窗口只与 s0（RAM）窗口**做子集/相等 `static_assert`（装配处 + 负例编译目标）⇒ **不覆盖 s1 / s2**。
  - **test/guard 落点**：结构判据扩展既有 `scripts/verify_ch_riscv_soc_structure.sh`（mini 新建；不另造脚本）；
    emit 护栏控既有 `scripts/verify_examples_ch_cpu_emit.sh`（扩展登记 TB 列表 + `--self-test`）；
    SoC 端到端 = `examples/ch-riscv-full-soc/tb_ch_riscv_full_soc.cpp` main 程序（`CH_TRACKED_EXAMPLE_TARGETS`，
    不进 CTest）；结构/组件 Catch2 放根 `tests/test_ch_riscv_full_soc*.cpp`（不 include examples，遵 C3）。
  - **官方镜像子集（固定枚举 12 个）**：`rv32ui-p-simple / add / beq / jal / lb / lh / lw / sb / sh / sw / ld_st / st_ld`
    （复用既有 images）；运行预算实测写入 `runtime-budget-registry.tsv`；负向对照 tohost=3。
  - **带 cache SB/SH**：AXI4-Lite / APB 参考协议带 cache 的 `SB`/`SH` 读回 + 邻字节保持判据纳入本 change。
  - **实施顺序**：建议 mini → full → multiprotocol（full 与 multiprotocol 均触 common/共享登记，后合入者统一
    刷新共享登记/锚点与计数；若并行则文件级互斥并声明 merge order）。
- **根自有观测口与镜像（ADR-099 D5 · 取代 ADR-098 D3 的 `obs_pc`/`obs_instret` 直通）**：**不得**把核的 `dbg_*`/`obs_*` 上抬为根端口（ADR-077 D1）⇒ 顶层根自有观测口 = `obs_retire_count`（**SoC 层计数** = 核 `obs_instret` 的**拍间差分**累计）+ `obs_fetch_err`/`obs_data_err`/`obs_opcode_err`（**SoC 自有粘滞错误态** · 清除**仅由 `rst_n`**）+ `obs_tohost_valid`/`obs_tohost_addr`/`obs_tohost_data`（**单拍脉冲**）；**tohost 观测** = **写穿后由 s0 片上 RAM slave 的 `wr_obs_*` 在装配层判定**（地址 == `0x8001_0000` · 字对齐；读不触发 / 未对齐不触发 / 部分写触发）⇒ **不再由「外部 RAM 从端」观测**；官方镜像复用既有 images（`examples/riscv-mini/tests/riscv-tests/images/`）；手推期望；负向对照（如 tohost=3）。
- **首期无额外缓冲 / 无一致性 / 无写回**（ADR-098 D4/D6 非承诺）；full SoC 不恢复 ADR-096 D3 取消的 full 核微架构。

## 范围

- **In Scope**：
  - `examples/ch-riscv-soc-common/`：按 ADR-099 D3 将 mini 变更的「cache 接缝」**落地为每腿组件实例的模板参数**（full = `ChStreamICache`/`ChStreamDCache`；mini = `ChSocDirectPath` 直通；同型 canonical 端口；**不**用 `CachePolicy` 策略对象命名）；`WindowTable`/窗口关系 `static_assert`（cache 可缓存窗口只与 s0（RAM）做子集/相等；s1/s2 不可缓存）。
  - `examples/ch-riscv-full-soc/**`：设计头（无 main）+ `tb_ch_riscv_full_soc.cpp`（main；手推期望断言、
    `RESULT: checks=N fails=0`、`--emit-rtl --out <dir>` 复用 `rtl_emit/cli.h`）+ `CMakeLists.txt`；**固定 `S=3`**（s0 片上 RAM / s1 片上 MMIO 寄存器块 / s2 对外扩展窗口）。
  - full SoC 端到端（**走片上 RAM 路径 · 协议无关**）：官方 riscv-tests 子集（固定 12 个）+ 手推微程序 + `SB`/`SH` 邻字节保持判据；**镜像装载走 SoC 根端口 `prog_*`**（绝对字节地址 · 4B 对齐 · 仅 `rst_n == 0` 有效）⇒ TB 不自建 RAM 从端模型；I/D 并发功能不变量（固定拍数期望禁用）。
  - s1（MMIO 寄存器块）访问用例 + s2（对外扩展窗口）行为用例（DecErr 原样回 CPU）；AXI4-Lite（产品面）/APB（组件级变体）薄 wrapper 接 s2（smoke/组件级判据；官方镜像端到端不按协议分叉）。
  - 根自有观测口（`obs_retire_count` + 粘滞错误口 + tohost 事件口）/ D7 系统复位（含 s2 外部从端；途中复位/首笔事务正确/cache+错误粘滞清空）；
  - 示例登记：`CH_TRACKED_EXAMPLE_TARGETS`（`ChRiscvFullSocTop`）· `.non-product-lines`（增
    `examples/ch-riscv-full-soc` 行）· **覆盖表 `soc` 桶增 `ChRiscvFullSocTop` 一行（`REGISTERED_SOC` 3→4 · 起点 3 = mini 批已落地的现值 · 2026-12-28 实测 `examples-rtl-sim-targets.tsv` 锚点为 3）** ·
    ADR-077 D4′ SoC 级根枚举同步增 `ChRiscvFullSocTop`（与覆盖表逐字一致）· 扩展既有
    `scripts/verify_examples_ch_cpu_emit.sh` · `.rddf/checks/runtime-budget-registry.tsv` · 根 `AGENTS.md` 计数锚点与 AUTO 块；
  - 结构判据扩展既有 `scripts/verify_ch_riscv_soc_structure.sh`（覆盖 full 示例/规则 + ADR-099 V1 6 条 + 正反例投毒）；`verify_ch_cpu_no_cpu_dep.sh`
    扫描面扩至 `examples/ch-riscv-full-soc/**` + `.d`；`input-port-required-registry.md` 增 full SoC 顶层行 +
    驱动用例指针；`verify_no_duplicate_rv32i_headers.sh` examples 目录形态（无 `src/`）；`include/AGENTS.md` /
    `address-map-sites.tsv`（若增地址常量）同步。
- **Out of Scope**：
  - 其余 8 个组件级协议变体（`ch-riscv-soc-multiprotocol-2026-12`）· AHB-Lite 能力门（归 multiprotocol · 且**只作用于 s2**）·
    `include/ch-cache/**` 主体实现（`ch-cache-stream-native-2026-12`）· bridge 实现（`ch-cpu-mem-bridge-2026-12`）·
    **片上从端设备库本身**（`ChMemMappedRamSlave` / `ChMemMappedRegBlock` / `include/ch-dev/**`）⇒ 归 `ch-riscv-soc-product-shape-2026-12`（硬前置，本 change 只消费）·
    **官方镜像的「按协议分叉的端到端」**（ADR-099 D6 改为片上 RAM 路径）⇒ 协议的官方镜像端到端为**显式延后项** ·
    InstructionBuffer / StoreBuffer / 预取 / burst · 写回/一致性/多 outstanding ·
    TL-C / CHI / AXI4-Stream · 中断/MRET/CLINT · 保护面修改 · **ADR 正文修改（例外：本稿 Acceptance 中显式具名的 dated 段 —— 见 A8 的增补性 dated 段与 A9 的撤销条）**。

## Why

- ADR-098 D3 定义 full 档为「mini 档 + I/D stream cache + 多从口窗口 + 多协议适配器」；它是 ADR-098 的核心
  产品形态之一（cache 是 performance 件，mini 不依赖它）。
- cache 的正确性不仅在组件级（`ch-cache-stream-native` 的 A3/A4），还必须在 SoC 集成面验证：cache 窗口与
  fabric 窗口关系、MMIO 旁路、I/D 并发、系统复位清空、带 cache 的端到端程序。
- 复用 `ch-riscv-soc-common/` 共享 core 与 mini 的协议 wrapper 框架，避免复制 SoC。

## What Changes

- 扩展 `examples/ch-riscv-soc-common/` 的共享 SoC core：按 ADR-099 D3 将 cache 接缝落为**每腿组件实例模板参数**（full = `ChStreamICache`/`ChStreamDCache`，mini = `ChSocDirectPath`；同型 canonical 端口；**不**用 `CachePolicy` 策略对象）+ `S=3` 三窗口（s0 RAM / s1 MMIO regblock / s2 外部扩展）；保持无 cache 路径（mini）零回归；新增窗口关系 `static_assert`（cache 可缓存窗口 ⊂/== s0 RAM 窗口；s1/s2 不可缓存）。
- 新建 `examples/ch-riscv-full-soc/`：设计头 + TB（**S=3 闭合形态**：s0 片上 RAM / s1 片上 MMIO 寄存器块 / s2 对外扩展窗口；官方镜像子集 + 手推微程序跑**片上 RAM 路径**；`prog_*` 装载；tohost 事件由 s0 `wr_obs_*` 在装配层判定；s1 访问用例；s2 外部从端行为用例；D7 系统复位用例含 s2 外部从端；I/D 并发功能不变量；`--emit-rtl --out` 轻量形态）。
- 登记：`CH_TRACKED_EXAMPLE_TARGETS`（`ChRiscvFullSocTop`）/ `.non-product-lines` / **覆盖表 `soc` 桶增 `ChRiscvFullSocTop`（`REGISTERED_SOC` 3→4 · 起点 3 = mini 批已落地）** / **ADR-077 D4′ 枚举同步增 `ChRiscvFullSocTop`** / emit smoke 护栏 / `runtime-budget-registry.tsv` / 根 `AGENTS.md` 计数锚点与 AUTO 块；结构判据覆盖 full（ADR-099 V1 6 条）。
- 保护面零改动；`examples/ch-riscv-mini` 与 mini SoC 零回归。

## Acceptance

> 单一权威 = ADR-098 D3/D7 + V4 + 本节；每条须有工具证据（命令 + 输出摘要），禁止凭 AC 文本推断。

- [ ] **A1 共享 SoC core 扩展（同一核心定义 · ADR-099 D2/D3 + V1）**：**cache 接缝**在 `examples/ch-riscv-soc-common/` 内（**每腿一个组件实例的模板参数** `ILegSeam`/`DLegSeam`；full = `ChStreamICache`(`ReadOnly=true`)/`ChStreamDCache`；**I/D cache 位于 bridge 之后、fabric 之前每腿一套**；两变体**同型 canonical 端口**）；全仓仍**仅一个**共享 SoC core 定义；扩展既有 `scripts/verify_ch_riscv_soc_structure.sh` 覆盖 full（**含 ADR-099 V1 的 6 条判据 + 正反例投毒**）绿；无 cache 路径（mini）零回归；`examples/ch-riscv-full-soc/` 设计头 + TB 存在、**无 `src/`**。
- [ ] **A2 带 cache 端到端（ADR-099 D6 · 走片上 RAM 路径）**：**官方 riscv-tests 子集（固定 12 个：`rv32ui-p-simple/add/beq/jal/lb/lh/lw/sb/sh/sw/ld_st/st_ld`）跑「片上 RAM 路径」（协议无关）** + 手推微程序 + `SB`/`SH` 读回 + 邻字节保持（复用既有 images；手推期望、禁抄仿真输出；负向对照 tohost=3）；**镜像装载走 SoC 根端口 `prog_we`/`prog_addr`/`prog_data`**（绝对字节地址 · 4B 对齐 · 仅全字写 · **仅 `rst_n == 0` 有效** ⇒ **TB 不自建 RAM 从端模型**）；**根自有观测口** `obs_retire_count`（instret 拍间差分累计）+ 3 个**粘滞** `obs_*_err` + `obs_tohost_valid/addr/data`（由 s0 的 `wr_obs_*` 在装配层判定）可观测；输出 `RESULT: checks=N fails=0`（N>0）；I/D 并发功能不变量（不写固定拍数期望）。
- [ ] **A3 S=3 拓扑下的 s0/s1/s2 用例（ADR-099 D1 · 取代「S=1 / S=2 两装配」）**：三窗口 = s0 `{0x8000_0000, 0x20000}` · s1 `{0x1000_0000, 0x1000}` · s2 `{0x4000_0000, 0x1000_0000}`；`MemMappedCore<M=2,S=3>` + `WindowTable`（`N==S` 断言 + 两两不重叠）；**s1（片上 MMIO 寄存器块）访问用例**（寄存器读写 + 非法偏移 ⇒ `SlaveErr`）；**s2（对外扩展窗口）行为用例**（外部从端应答 / 未映射 ⇒ `DecErr` 原样回 CPU）；**cache 可缓存窗口只与 s0（RAM）窗口**的子集/相等 `static_assert`（含可编译正例/负例目标）⇒ **不覆盖 s1 / s2**；s0/s1/s2 三路各自的下游正确性用例均通过。
- [ ] **A4 D7 系统复位（带 cache · ADR-098 D7 + ADR-099 D6）**：**s2 的外部从端与 SoC 共接 `rst_n`**；途中在途事务/缓存 fill 被复位放弃后首笔事务正确、无旧响应误配；**外部从端复位后不得补送旧响应**（负例）；`rst_n` 清空 cache 有效位/tag/在途状态（不复活旧行）**且清空 3 个粘滞错误口**；`rst_n=0` 期间行为稳定；CPU-only 复位不在契约内（文档/测试一致）。
- [ ] **A5 无额外缓冲**：路径只有 `core → bridge → cache → fabric`；无 InstructionBuffer/StoreBuffer/直通 shim；
  无旧 `ICachePrefetch`/`DCacheWriteBuffer` 名号冒充。
- [ ] **A6 示例登记与守恒（ADR-099 D7 ②③⑤⑫⑬⑭⑯）**：**覆盖表 `.rddf/checks/examples-rtl-sim-targets.tsv` 的 `kind=soc` 桶增 `ChRiscvFullSocTop` 一行（每产品恰好一行）⇒ `REGISTERED_SOC` **3 → 4**（起点 3 = mini 批已落地的现值）⇒ ⇒ **不进** `examples-rtl-sim-exclusions.tsv`（落选表）⇒ 守恒 `tracked == 覆盖 ∪ 落选` 仍绿（`scripts/verify_examples_rtl_sim_coverage.sh`）；**ADR-077 D4′ 的 SoC 级根枚举同步增 `ChRiscvFullSocTop`**（与覆盖表**逐字一致** ⇒ 同一断言内比对）；**`ChRiscvFullSocTop` 进 `CH_TRACKED_EXAMPLE_TARGETS`**（不可依赖 emit 脚本的「二进制缺失即警告后 exit 0」兜底）；`.non-product-lines`（`examples/ch-riscv-full-soc`）/ emit smoke 护栏 / `runtime-budget-registry.tsv` / 根 `AGENTS.md` 计数锚点与 AUTO 块 / `verify_agents_size.sh` 同步且绿；`examples/ch-riscv-mini` / mini-soc 零回归；`verify_no_duplicate_rv32i_headers.sh` 通过；**ADR-099 D7 ⑫ 的两项 RTL 产品面产物**：`examples/ch-riscv-full-soc/tb_ch_riscv_full_soc.sv`（**独立 `.sv` TB** · 手写 · 与 C++ 侧期望**各自手推**）+ `.rddf/checks/soc-rtl-expectations.md` 增 `{#ch-riscv-full-soc}` 节（顶层端口表 / 冻结的产物 module 期望集 / 地址映射表 / 事务序列 / 判别力自证）；**该两项是 `kind=soc` 覆盖行强制的产物** ⇒ 缺任一项 ⇒ 覆盖表登记即失实 ⇒ **本 A6 判红**。
- [ ] **A7 双后端/残余风险**：SoC 端到端首期单后端（继承 ADR-096 D5 L5）并在 change 显式登记残余风险；
  根 `tests/test_ch_riscv_full_soc*.cpp` 结构/组件测试双后端 parity（如该测试为纯组件判据；interpreter + verilator，
  `verilator_e2e` 标签）；计数锚点按实增同步。
- [ ] **A8 文档/护栏/保护面**：`include/AGENTS.md` 不改（本 change 不新增 include 目录）；`address-map-sites.tsv`（若增
  地址常量）同步；扩展
  `scripts/verify_ch_riscv_soc_structure.sh` / `verify_examples_ch_cpu_emit.sh` / `verify_ch_cpu_no_cpu_dep.sh`
  （均含 `--self-test` 投毒）；`verify_examples_ch_cpu_emit.sh` / `verify_example_test_wiring.sh` /
  `verify_examples_rtl_sim_coverage.sh` / `verify_runtime_budget_registry.sh` / `verify_product_lines.sh` /
  `verify_port_naming.sh` / `verify_component_naming.sh` / `verify_test_counts.sh` / `verify_docs_links.sh` /
  `verify_input_port_required_registry.sh`（主 + `--self-test`）/ `verify_rst_n_wiring.sh` 全绿；保护面
  （**源码/既有文档路径**，ADR-098 D6 清单）零 diff（`examples/CMakeLists.txt`、`.non-product-lines`、`.rddf/checks/*`、
  `include/AGENTS.md`、根 `AGENTS.md` 锚点属允许的登记/文档面）；
  **本 change 只追加 full 档位的增补性 dated 段**（mini 侧的 Amends ②③④⑤ dated 段**已存在于 `ADR-098:205-213`** ⇒ **不回改、不重写** mini 已有段落；本 change 只在其后**追加**说明 full 档位适用性）；**Amends ① 与 ⑦ 归 `ch-riscv-soc-product-shape-2026-12`**；Amends ⑥ 的 `ChRiscvFullSocTop` 部分由**本 change** 落地（`ChRiscvMiniSocTop` 部分已随 mini 批落地 ⇒ 不重复落）；含实质变更者**不得**标「无决策变更」；
  ADR-092..097 正文零 diff；全量构建 0 error
  （并发度取 `scripts/build-budget.sh` token，不写死 `-jN`；重构建 `nice -n 10`）。
- [ ] **A9 撤销 ADR-099 的「首期仅 mini」限定（同批 · ADR-099 G-4 的撤销触发点）**：本 change 归档**同批**，
  以 **dated addendum** 撤销 `docs/adr/ADR-099` 中由治理批 `adr-092-102-governance-alignment-2026-12` 引入的
  「**首期仅 mini 档**」限定语 ⇒ **撤销不是「整条限定语无条件撤销」，而是逐项**：
  ① **对本 change 内已闭合、且原触发条件已成就的清单项** ⇒ 逐项撤销该项的「首期仅 mini」限定并核销（每项给出「已闭合」+ 证据）；
  ② **对本 change 归档后仍延后的子项** ⇒ **保留或重写**其「按子项具名」的延期限定（含承接方 + 触发条件）⇒
  **不得一并撤销后裸奔成恒红判据**（否则等于把 SF-5 要消除的形态重新引入）；
  ③ D7 ② / V6 的 `REGISTERED_SOC` 表述在本 change 落地后更新为**终态 `4`**（与届时 tsv `# REGISTERED_SOC: 4`
  及 `kind=soc` 4 行一致）—— ⚠️ **不得**把增量记号 `3→4` 当终态表述。
  ④ **本 A9 承接的 G-4 未闭合子项明细表（与 ADR-099 dated addendum（2026-12-28 · G-4）的清单**逐项 1:1 对齐** · 2026-12-28 补）**：

  | V · 子项 | 当前缺口 | 承接方 | 撤销触发条件 | 本 change 的闭合证据落点 |
  |---|---|---|---|---|
  | **V1 · ⑤** 双产品顶层头比对 | `ChRiscvFullSocTop` 未落地 ⇒ 双顶层比对无对象 | **本 change**（`ch-riscv-full-soc-2026-12`） | 本 change 归档**同批**撤销 | A6（覆盖表 `kind=soc` 增 `ChRiscvFullSocTop` 一行）+ A8（ADR-099 dated 段的限定撤销）⇒ 届时 `scripts/verify_ch_riscv_soc_structure.sh` 的双顶层比对分支生效 |
  | **V4 · ②③⑥** cache 接缝判据 | mini 档接缝为 `ChSocDirectPath` 直通 ⇒ cache 侧判据无对象 | **本 change** | full 档落地后**同批**撤销本限定 | **待本 change P0 时由 change AC 具名承接**（AC 编号待 P0 后回填）—— 本稿 A1–A10 **无现成 AC 覆盖 V4②③⑥** ⇒ **不得**在 G4-2 的「逐项一致」上宣称已具名 |
  | **V6** 覆盖表 `soc` 桶 4 行 | 现 3 行 | **本 change** | full 档落地后**同批**撤销本限定 | A6（`REGISTERED_SOC` 3 → 4 · 终态） |
  | **V6** `.non-product-lines` 增 3 行 | 实测仅 common + mini-soc 两行 ⇒ **full-soc 行尚缺** | **本 change** | full 档落地后**同批**撤销本限定 | A6（登记面） |
  | **V6** `CH_TRACKED_EXAMPLE_TARGETS` 增 2 个 TB | 现仅 mini-soc 一个 | **本 change** | full 档落地后**同批**撤销本限定 | A6（登记面） |
  | **V6** ADR-077 D4′ 枚举增 2 项 | 现仅 mini 一项 | **本 change** | full 档落地后**同批**撤销本限定 | A6（ADR-077 D4′ 枚举同步增 `ChRiscvFullSocTop`） |
  | **D7 ②** 本体（覆盖表 `soc` 桶增 2 行 ⇒ `REGISTERED_SOC` 2 → 4） | 首期断言 `== 3` | **本 change** | full 档落地后**同批**撤销本限定 | A6（终态 4） |
  | **D7 ⑫ / ⑬ / ⑯** | full 侧的期望源节 / 独立 `.sv` TB / emit smoke 登记未落地 | **本 change** | full 档落地后**同批**撤销本限定 | A6（两项 RTL 产品面产物 + emit smoke 护栏） |
  | **Amends ⑥** · `ChRiscvFullSocTop` 枚举项 | ADR-077 D4′ 枚举只增了 mini | **本 change** | full 档落地后**同批**撤销本限定 | A6 + A8（dated 段同批增补） |

  ⚠️ **本表 = ADR-099 dated addendum 的 10 行清单中属本 change 的 9 行**；**第 10 行（`V5 · 9 协议组件级面` · 承接方 = `ch-riscv-soc-multiprotocol-2026-12`）由 multiprotocol 稿承接**（其撤销 AC 见该稿 A9）⇒ ⇒ **撤销 owner 不是「唯一一家」**（full-soc 9 行 + multiprotocol 1 行）⇒ ⇒ **ADR-099 侧已于 2026-12-28 改为「撤销触发点（按行分账 · 非『唯一 owner』）」**（本批治理批 architect 已落 ⇒ 本稿**无需**再要求修正）。
  ⇒ ⇒ **撤销触发条件的措辞与 ADR-099 侧逐行拉齐**：本表的「撤销触发条件」列 = ADR-099 G-4 清单同名列的**同一措辞**（`full 档落地后**同批**撤销本限定` / `full 档落地后` / `full 档落地后**同批**增补`）⇒ ⇒ **逐项语义一致**（G4-2 的口径 = 「逐项语义一致」+ 「未闭合子项的闭合证据落点**允许**写『待 P0 后回填』」⇒ **不要求逐字逐列相同**）。
  ⇒ ⇒ **本 A9 是治理批 G-4 的撤销触发器落点** ⇒ 若本 change 归档时未同步撤销
  ⇒ ⇒ ADR-099 将留下「限定期已过期但未撤销」的悬空 ⇒ ⇒ **A9 与本 change 的归档是同一原子动作**（同批提交）。
- [ ] **A10 撤销动作的审稿**：A9 的 dated addendum 含**验收范围收窄的反向**（恢复原范围）⇒ 按
  architect 的「实质变更 ⇒ oracle → critic 双审」路径复核 ⇒ 结论落 `.rddf/reviews/ADR-099-ch-riscv-soc-product-shape.md`
  （**追加**，不回改既有行）。

## Capabilities

- **新增**：`ch-riscv-soc-full` —— full SoC 组合契约（**S=3 闭合形态**（s0 片上 RAM / s1 片上 MMIO 寄存器块 / s2 对外扩展窗口）· **cache 接缝 = 每腿组件实例**（`ChStreamICache`/`ChStreamDCache`）· cache 可缓存窗口 ⊂/== s0 RAM · s1 访问 / s2 外部扩展 · 根自有观测口 + `prog_*` 装载 + tohost 事件口 · D7 系统复位（含 s2）· 片上 RAM 路径端到端口径）。经 change spec delta（ADDED）新增。
- **复用/不改**：`ch-cache-stream-semantics`（上游 change）· `ch-riscv-soc-mini`（上游 change）·
  `ch-cpu-mem-bridge`（上游 change）· **`ch-memmapped-device`（上游 change `ch-riscv-soc-product-shape-2026-12` · 只消费不改）**· `generic-interconnect-contract` · `examples-rtl-sim-coverage`。

## Impact

- **改动面**：`examples/ch-riscv-soc-common/**`（扩展 cache 配置与窗口断言）· `examples/ch-riscv-full-soc/**`（新）·
  `examples/CMakeLists.txt` · `examples/.non-product-lines` · `.rddf/checks/examples-rtl-sim-exclusions.tsv` ·
  `.rddf/checks/runtime-budget-registry.tsv` · 结构判据护栏/测试（扩展）· 根 `AGENTS.md` 计数锚点/AUTO 块 ·
  change 文档。
- **保护面零改动**（源码/既有文档路径）：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、
  `include/ch-cpu/**`、`include/ch-cache/**`（仅消费，不修改；cache 缺陷按 blocker 退回）·
  `include/{chlib,core,bundle,utils}/**`、`src/**`、既有 examples（含 `examples/ch-riscv-mini`、mini SoC）、
  ADR-092..097 正文；登记/文档面（`examples/CMakeLists.txt`、`.non-product-lines`、`.rddf/checks/*`、`include/AGENTS.md`、
  根 `AGENTS.md` 锚点）允许改动。
- **风险**：① 窗口子集关系未装配期校验 ⇒ 设备被缓存/越界 ⇒ A3 负例；② cache 与 fabric 复位语义不一致 ⇒
  A4；③ 共享 core 改 cache 路径导致 mini 回归 ⇒ 无 cache 路径回归用例；④ 窗口几何/从口不匹配 ⇒ `WindowTable`
  N==S 静态断言 + A3 覆盖；⑤ 官方镜像带 cache 的行为期望需手推；⑥ 单后端残余风险显式登记；⑦ 新 `main()`/target 计数锚点同步；⑧ `prog_*` / tohost / s2 外部从端的语义由 A2-A4 的显式用例覆盖。
- **依赖**：上游硬依赖 = `ch-riscv-mini-soc-2026-12` + `ch-cache-stream-native-2026-12` +
  `ch-cpu-mem-bridge-2026-12` + **`ch-riscv-soc-product-shape-2026-12`（`include/ch-dev/**` 片上从端设备库）**；ADR-099（Accepted）D1-D7 / ADR-098 D6/D7 为设计权威。
