# ADR-099 —— ch-riscv SoC 产品形态与片上从端（闭合单芯片 + 对外扩展窗口）

- **Status**: **Accepted**（2026-12-23 用户签批；rev.3 + 两轮复审残留项顺修 · 双审闭合：oracle 1 轮 REJECT → 复审 APPROVE · critic 1 轮 REJECT → 复审 APPROVE）
- **Date**: 2026-12-23
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-098（ch-cache + bridge + ch-riscv SoC 组合 · **本 ADR 修订其 D2 / D3 / D6 / V4 / V5**）· ADR-077 D1/D3/D4′（两级顶层 · `prog_*` 根端口 · SoC 层根登记 · **根自有观测口**）· ADR-092 D1（per-slave 串行）· ADR-094 §6.4（错误应答与分层）· ADR-096/097（ch-cpu 核）· ADR-090（IP 级形态先例）
- **Amends**（**含实质变更者已标注**）:

  | # | 被修订对象 | 变更内容 | 性质 |
  |---|---|---|---|
  | ① | **ADR-098 D3**（落点半句） | 「不建 `include/` 新库目录」→ 限定为「**SoC 组装层**」；片上设备库 `include/ch-dev/**` 为本 ADR 新开的例外 | **无决策变更**（只划边界） |
  | ② | **ADR-098 D3**（拓扑句） | `S=1`/`S=2` + 「每从口各自 adapter/从端」→ 固定 `S=3`（s0 片上 RAM / s1 片上 MMIO / s2 对外扩展窗口） | **含实质变更** |
  | ③ | **ADR-098 D2**（组装顺序） | 「所有路径止于 L2 adapter + 顶层端口」→ **s2 路径**止于 L2 adapter + 顶层端口；**s0/s1 路径**止于 SoC 内的原生设备 | **含实质变更** |
  | ④ | **ADR-098 D3/V4**（顶层观察口） | `obs_pc`/`obs_instret`（核内信号直通）→ ADR-077 D1 合规的**根自有**语义（`obs_retire_count` 根自有计数 + `obs_*_err` SoC 层聚合） | **含实质变更**（解 ADR-098 ↔ ADR-077 D1 的旧冲突） |
  | ⑤ | **ADR-098 V4/V5** | SoC 拓扑 / 装载路径 / tohost 观测口 / 产品面协议；协议交付面的端到端归属（AXI4-Lite+APB → 片上 RAM 路径） | **含实质变更** |
  | ⑥ | **ADR-077 D4′ dated addendum** ⚠️ **首期（mini）口径见文末 `dated addendum（2026-12-28 · G-4）`** | SoC 级根枚举增 `ChRiscvMiniSocTop` / `ChRiscvFullSocTop` | **无决策变更** |
  | ⑦ | **ADR-098 D6**（「允许」清单） | 「允许：新增 `include/ch-cache/**`；`include/ch-cpu/**` 新增 bridge 文件」→ 增列 **`include/ch-dev/**`**（片上设备库）⇒ 否则实施方会把 D6 读成 **standing scope** 而判 `ch-dev` 越界 | **含实质变更** |

  ⚠️ **不修改** ADR-092/093/094/095/096/097 正文；**不修改** ADR-098 D1/D4/D5/D7 与 ADR-077 D1/D2/D3/D4 正文。
- **关联 change**: `openspec/changes/archive/2026-12-24-ch-riscv-soc-product-shape-2026-12/`（**已归档**）· **mini 批回写记录** = `openspec/changes/archive/2026-12-24-ch-riscv-mini-soc-2026-12/`（**已归档**）· **另两份 improvement 承接（approved · 待 builder P0）** = `ch-riscv-full-soc-2026-12` · `ch-riscv-soc-multiprotocol-2026-12`
- **AC 映射**: V1→`2026-12-24-ch-riscv-mini-soc-2026-12`/A1+A3 · V2→`2026-12-24-ch-riscv-soc-product-shape-2026-12`/A1–A4 · V3→`2026-12-24-ch-riscv-mini-soc-2026-12`/A3 · V4→**形态②** `ch-riscv-full-soc-2026-12`（approved · change 未 P0）—— ⚠️ **RFS 仅部分覆盖**：其 A1/A2 覆盖产品形态与注册面；**V4②③⑥（DCache 独立判据 / 上游语义等价 / cache 窗口 ⊂ s0 窗口 `static_assert`）在 RFS 的 A1–A10 中无具名 AC** ⇒ **闭合证据落点 = 待 RFS P0 时由其 change AC 具名承接（编号待 P0 后回填）** ⇒ ⇒ **V4 整体不可勾选**（分期延后）· V5→**形态②** `ch-riscv-soc-multiprotocol-2026-12`（approved · change 未 P0）的 A1–A5（**change 未 P0** · change AC 待 P0 后回填 · **其撤销 AC = 该稿 A9**）+ `2026-12-24-ch-riscv-mini-soc-2026-12`/A2（已归档 · AXI4-Lite + APB 两协议面）⇒ ⇒ **V5 整体不可勾选**（分期延后）· V6→`2026-12-24-ch-riscv-mini-soc-2026-12`/A6 + `2026-12-24-ch-riscv-soc-product-shape-2026-12`/A5 · V7→`2026-12-24-ch-riscv-soc-product-shape-2026-12`/A6 + `2026-12-24-ch-riscv-mini-soc-2026-12`/A8 · V8→**形态③（无承接 change AC · 流程门非机器判据）**· **回填动作已由本治理批 G-1b 执行**（V1–V7 的子项级三态映射 + 「关联 change」指针已落）⇒ ⇒ **不再需要 backlog 延后** ⇒ ⇒ **逐条证据表（V · 承接方 · AC · 复现命令 · 输出摘要 · 结论）见 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7.3「逐条验收收口」· AC 标题与 proposal 行号见同文件 §7.6 索引**
- **审稿指针**: `.rddf/reviews/ADR-099-ch-riscv-soc-product-shape.md`
- **用户裁决记录（2026-12-23）**: ① 产品形态 = **R**（闭合单芯片 + **1 个**对外扩展窗口）② 寄存器读写控制器 = **原生 MemMapped regblock**（协议无关 · 可复用）③ 固件装载 = **`prog_we`/`prog_addr`/`prog_data` 根端口** ④ 片上从端 IP 落点 = **新建 `include/ch-dev/` 库**（接受「修订 ADR-098 D3 半句 + 登记 `verify_example_only_headers.sh` 豁免 + 同步 `EXPECTED` 锚点」这串动作）
- **上游材料**: `.rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md`（builder 的冲突 / 选项清单 · **材料非决策记录**）
- **rev.3 修订说明（critic 第 1 轮 REJECT 吸收）**: ① **V1 ⑤ 重写**（rev.2 残留「mini/full 两份共享 core 头」与 D2 的**单文件**共享 core 矛盾 ⇒ 判据恒绿 ⇒ 改为「**两个产品顶层头**的共享 core 实例化段差异白名单」+「共享 core 头自身零差异」）② **V1 加反向条款**（ch-riscv 目录集内 `MemMappedCore<` 命中总数 == 1 ⇒ 堵 `<2,2>` 绕过）③ **三个错误口改为 SoC 自有粘滞错误态**（置位/清除条件钉死 ⇒ 不再是核内信号直通）④ **`obs_retire_count` 事件源钉死** = 核 `obs_instret` 的**拍间差分**（SoC 自持 prev ⇒ 不新增核输出 ⇒ 不动 ADR-096/097）⑤ **direct 写与总线写并发**在库级定义为「未定义 · 调用方 MUST NOT 依赖」+ SoC 侧不重叠判据 ⑥ **D7 增 ⑱**（3 份 improvement 的 AC 回写逐份清单）与 **⑲**（8 个组件级协议变体的载体与登记面）⑦ **Amends 增 ⑦**（ADR-098 D6「允许」清单补 `include/ch-dev/**`）⑧ **窄读支持登记为后续泛化项** ⑨ **首期 `RegSpec` 明文「SoC 内无 DMA 主端消费者」**（写副作用仅组件级可观测）⑩ **吞吐代价入 §4**（合计单 outstanding 使 I 读 / D 写在设备处串行化）
- **rev.2 修订说明（oracle 第 1 轮 REJECT 吸收）**: ① **V4 判据重写**（DirectPath 与 cache 的下游请求**本就不同** ⇒ 改为「各自独立判据 + 上游语义等价」，**不改 cache 既有契约**）② **修订矩阵重构**（D2/D3/V4/V5 全部入表，标注实质变更；V7 的零 diff 判据给基准 + 正确例外集）③ **根自有观测口改 ADR-077 D1 合规形态**（删 `obs_pc`/`obs_instret` ⇒ 端口面 35 → **34**）④ **`ch-dev` 事务契约补齐**（正常响应反压保持 / 合计单 outstanding / DecErr vs SlaveErr 分层 / 窗口外禁止别名 / `wr_obs` 语义）⑤ **RAM 改 4 字节银行**（1 拍读、**无 RMW**、**删除原子性前提**）⑥ **D7 登记清单补齐**（结构护栏登记 / `ch-cpu` 护栏扩扫 / `CH_TRACKED_EXAMPLE_TARGETS` / `rst_n` 全量盘点 / 主题文档同步）

---

## 1. 背景与问题

### 1.1 触发

用户 2026-12-23 提议「先建 `ch-riscv-ip-common`（core→bridge）再组 mini/full SoC」并要求 architect 裁决。builder 出具冲突矩阵（D-A~D-F）请求裁决。architect 深查仓内事实后发现：**D-A~D-F 并非 6 个独立决策** —— **D-B（片上从端归属）决定「产品是什么」，而产品形态反过来决定 D-D / D-E 与整个多协议交付面** ⇒ ⇒ 必须先裁**产品形态**这一个决策，其余为它的从属条款。

### 1.2 事实基线（深查结论 · 每条带证据）

| # | 事实 | 证据 |
|---|---|---|
| ① | **仓内不存在任何 canonical MemMapped 家族的从端设备**。`MemMappedSlavePorts` 全仓仅 3 处命中：类型定义、cache 的 `down`（cache 作主端）、bridge 的 `fabric`（bridge 作主端）⇒ **无任何组件实现「MemMapped 从端应答」** | `include/interconnect/canonical/mem_mapped.h:229` · `include/ch-cache/ch_stream_d_cache.h:99` · `include/ch-cpu/core/mem_bridge.h:78` |
| ② | **L2 适配器一律「canonical 主端 ↔ 协议主端」（朝外）**；无「canonical 主端 ↔ 协议从端」方向 ⇒ `AxiDmaLiteRegs`（AXI4-Lite 从端）**不可**被 MemMapped fabric 直接复用 | `include/interconnect/proto/axi4_lite/axi4_lite_adapter.h:32` 等 14 个 adapter · `include/axi4/peripherals/axi_dma_lite_regs.h:43` |
| ③ | **`ch_mem::write` 无字节掩码参数**（`write(addr, data, enable, name)`）；但 `ch_mem` **支持多个独立读写端口**，且 `ch_mem<ch_uint<8>, N>` 可作字节存储 ⇒ **4 字节银行方案可行**（并行 `sread` 仍 1 拍，无需 RMW） | `include/core/mem.h:87-125`（构造 / `make_rom`）· `:145-198`（`aread`/`sread` 独立端口）· `:224-233`（写端口） |
| ④ | **仓内两个 SoC 先例都是闭合形态**：mini SoC = 核 + Lite 互联 + **6 个 MMIO 外设在 SoC 内**（无 DMA）；full SoC = 核 + Lite 互联 + **`AxiDmaLiteRegs` + `AxiDma` 在 SoC 内** + 3×`TcmAxiSlave` + 4×内联 `ch_mem`；两者根端口都含 `prog_we/prog_addr/prog_data`，且**根自有观测口是根自有计数器**（`store_count`/`writeback_count`），**不是**核内 `dbg_*`/`obs_*` 直通 | `examples/riscv-soc/src/rv32i_soc_top.h:153-168`（根端口 10）· `examples/riscv-full-soc/src/rv32i_full_soc_top.h:148-194`（根端口 9）· ADR-077 D1（**不得**把核的 `dbg_*`/`obs_*` 上抬为根端口） |
| ⑤ | **`verify_example_only_headers.sh` 的违规判据** = `include/**` 下的头「库侧消费者 == 0（库侧 = `include/**` 或 `src/**` 里的 `#include`）+ 有 example/test 消费者」⇒ **必红**，除非**按实际叶子头路径**登记豁免；锚点 `EXPECTED=44`（`scripts/verify_example_only_headers.sh:42`）与登记表条目数（44）双向绑定 | `scripts/verify_example_only_headers.sh:12-19,42` · `.rddf/checks/example-only-headers.tsv`（44 条） |
| ⑥ | **ADR-098 D3 自己引用了 ⑤ 作理由**（落点「**不建 `include/` 新库目录**（避免落进 `verify_example_only_headers.sh` 的公开面语义）」）⇒ 该半句**约束 SoC 组装层**，是否也约束「可复用的片上设备库」= 未决 | `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md:79` |
| ⑦ | **ADR-077 D4′ 有 3 份 improvement 全部漏掉的同步义务**：每个 SoC 级根 MUST 在覆盖表 `soc` 桶**恰好一行**，且「新增 SoC 级根时 MUST 同批更新本枚举」；当前 `REGISTERED_SOC: 2` | `docs/adr/ADR-077-two-level-tops-and-soc-composition.md:300-315` · `.rddf/checks/examples-rtl-sim-targets.tsv:50` |
| ⑧ | **`CachePolicy` 在代码里不存在**；cache 模板 = `<WindowT, AW, IDW, DW, SW, Capacity, Assoc, LineSize, ReadOnly>`，`ChStreamICache` = `ChStreamDCache<..., true>` 的别名 ⇒ improvement 里的「`CachePolicy` 模板参数」是**净新增**，且受 ADR-098 D3「全仓仅一个共享 SoC core 定义」硬约束 | `include/ch-cache/ch_stream_d_cache.h:64-67` · `include/ch-cache/ch_stream_i_cache.h:18-21` · `include/` 内 `CachePolicy` grep = 0 |
| ⑨ | **`tohost` 观测口径依赖「片外 RAM 从端」**（外部模型对 `0x8001_0000` 的 store 事件）⇒ RAM 移进 SoC 后观测点必须换成 SoC 根端口 | ADR-098 D3 · 三份 improvement 的「窗口/镜像几何」段 |
| ⑩ | **canonical `MemMappedCore` 的读写按方向分别仲裁与在途** ⇒ I 读与 D 写**可同时**到达同一从口 ⇒ 从端内部**必须**定义并发纪律 | `include/interconnect/core/mem_mapped_core.h:45-47,288-343`（per-direction `act`/`route`） |

### 1.3 问题（3 条）

| 门 | 问题 | 不裁的后果 |
|---|---|---|
| **G-1** | **ch-riscv mini/full SoC 的产品形态**（RAM 片外 / 闭合 / 闭合 + 扩展窗口）？ | 三份 improvement 全部按「RAM 在片外」写死 ⇒ 与用户诉求冲突 ⇒「按旧 ADR 立项、按新想法实现」 |
| **G-2** | **片上从端设备放哪**（`examples/` 侧 vs 新建 `include/ch-dev/`）？ | 事实 ⑤⑥ ⇒ 受护栏与已签批条款**双向约束**，不是自由选项 |
| **G-3** | **R 形态的直接后果**：官方 riscv-tests 端到端改跑**片上 RAM 路径**（协议无关）⇒ ADR-098 V5 的「端到端固定 AXI4-Lite + APB」失效；且 3 份 improvement 的 AC 全部要重写 | 「ADR 说 A、improvement 说 B、builder 按 C 实现」三层漂移 |

### 1.4 用户「可复用 IP 块」诉求的显式回应

| 用户的哪一部分 | 本 ADR 的处置 | 理由 |
|---|---|---|
| 「**片上从端设备要可复用**」 | ✅ **新建 `include/ch-dev/` 库**（D4）⇒ 真正可复用、协议无关、SoC 无关 | 复用诉求的主要载体在设备层 |
| 「**core→bridge 要能单独复用**」 | ⚠️ **降级为内部 helper 头，不是产品**（D2）⇒ 将来若要成为 IP 级产品 ⇒ **另立 ADR** | 若 `ip_block` 带自己的顶层端口面 + 发射产物 + 期望源 + 覆盖表行，它就是 ADR-077 D1 意义上的「IP 级核复合体」⇒ 须走 ADR-077 级决策，不该藏在 SoC 形态 ADR 的子条里 |

---

## 2. 决策

### 2.1 **D1 —— 产品形态 = R（闭合单芯片 + 1 个对外扩展窗口）**

- **拓扑（钉死）**：`MemMappedCore<M=2, S=3>`：

  | 从口 | 窗口（base / size） | 下游 | 归属 |
  |---|---|---|---|
  | **s0** | `0x8000_0000` / `0x0002_0000`（128 KiB） | **片上 RAM 从端**（`ChMemMappedRamSlave`） | SoC 内部（代码 + 数据 + 镜像） |
  | **s1** | `0x1000_0000` / `0x0000_1000`（4 KiB） | **片上 MMIO 寄存器块**（`ChMemMappedRegBlock`） | SoC 内部（寄存器配置通路） |
  | **s2** | `0x4000_0000` / `0x1000_0000`（256 MiB） | **对外扩展窗口** ⇒ canonical MemMapped 主端侧接口**出共享 core** ⇒ 由**协议薄 wrapper** 接 L2 adapter + 顶层 `XxxSlavePorts` | SoC 外部（SoC 作**主端**） |

  - **组装路径**（对 ADR-098 D2 的适用范围修订见 Amends ③）：`core → bridge → (cache) → fabric → 从口`；cache 接缝仍在 bridge 与 fabric 之间；**s0/s1 止于 SoC 内**，**s2 止于 L2 adapter + 顶层端口**。
  - **mini 与 full 的差异 = 仅 cache 接缝**（mini = 直通，full = I/D cache）+ 窗口几何 + 片上从端集合；**不分叉 core 代码**（ADR-098 D3 不变量）。
  - **对外扩展窗口的产品语义** = 「SoC 对外的扩展 / 主端总线」⇒ **不是**「系统内存总线」。
  - **与仓内先例对齐**（事实 ④）；**明确否决**：**P**（RAM 片外）= 与两个先例都不一致且「SoC」名不副实；**Q**（无对外窗口）= 作废 ADR-098 V5 的 9 协议 SoC 交付面。
- **产品面协议（钉死）**：**mini-soc 与 full-soc 两个产品的对外扩展协议均固定为 AXI4-Lite**（无 ID 路径 · 与老 SoC 同族）。
- **协议变体矩阵（钉死）**：**产品面** = AXI4-Lite（产品级：装配 + emit + RTL 产品面 + 端到端）；**组件级变体** = APB · AXI4-Full · Wishbone classic · Wishbone pipelined · AHB-Lite · Avalon-MM · TL-UL · TL-UH（组件级装配 / emit smoke + 单读写 smoke + SB/SH 判据；**官方镜像端到端 = 显式延后项**）⇒ **9 协议 = 1 产品面 + 8 组件级**。
- **两个 SoC 级根（钉死 · 命名映射）** ⚠️ **首期（mini）口径见文末 `dated addendum（2026-12-28 · G-4）`**：`ChRiscvMiniSocTop`（`examples/ch-riscv-mini-soc/ch_riscv_mini_soc_top.h`）· `ChRiscvFullSocTop`（`examples/ch-riscv-full-soc/ch_riscv_full_soc_top.h`）⇒ 期望源节 = `.rddf/checks/soc-rtl-expectations.md#ch-riscv-mini-soc` / `#ch-riscv-full-soc`。
- **产品端口面 = 框架 2（`default_clock`/`default_reset`）+ 根自有 11（D5）+ AXI4-Lite `Axi4LiteSlavePorts` 21 = **34 根**。

### 2.2 **D2 —— 共享层切分与命名**

- **唯一共享定义仍在 `examples/ch-riscv-soc-common/`**（ADR-098 D3 落点不变；非产品线目录；**不建 `src/`**）。
- 目录内两层（**同一目录树 · 不复制 · 不新增产品**）：`ch_riscv_soc_ip_block.h` = **ip_block**（`ChCpuCoreT` + 每腿 1 个 `ChCpuMemBridge` + `opcode_err` 汇总）；`ch_riscv_soc_core.h` = **共享 SoC core**（ip_block + cache 接缝 + `MemMappedCore<M=2,S=3>` + `WindowTable` + **片上从端实例（s0/s1）** + s2 的 canonical 主端侧接口 + 根自有观测聚合）。
- **归属钉死**：**L2 adapter 与顶层 `XxxSlavePorts` 只存在于协议薄 wrapper**；共享 core **只暴露 s2 的 canonical MemMapped 主端侧接口**，**不得**在共享 core 内实例化任何 L2 adapter ⇒ ⇒ 「唯一共享 core」范围可判（V1 结构判据据此断言）。
- ⚠️ **ip_block 是内部 helper 头，不是产品** ⇒ 不进 ADR-077 D4′ 枚举；将来若要成为可独立交付的「IP 级核复合体」⇒ **另立 ADR**。**命名纪律**：`ip_block` **不得**用来指「IP 级产品」。

### 2.3 **D3 —— cache 接缝 = 每腿一个组件实例的模板参数**

- ADR-098 D3 的「全仓仅一个共享 SoC core 定义」⇒ 两个变体**必须暴露同一组 canonical 端口** ⇒ 接缝 = **组件类型**的模板参数，不是行为策略对象。
- **接缝最小接口契约（钉死）**：上游（接 bridge 的 `fabric` 侧）= `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>`（**收请求 / 发响应**）；下游（接 `MemMappedCore` 从口）= `canonical::MemMappedSlavePorts<AW,IDW,DW,SW>`（**发请求 / 收响应**）；复位 = 根级 `ch_in<ch_bool> rst_n`。⇒ 与 `ChStream*Cache` 的 `up`/`down` **逐字同型**（`include/ch-cache/ch_stream_d_cache.h:94-100`）。
  - ⚠️ **方向命名易反接**（代码事实）：`MemMappedMasterPorts` 的 `rd_req_*` 是 `ch_in` / `rd_beat_*` 是 `ch_out`（`include/interconnect/canonical/mem_mapped.h:173-206`）⇒ 它是**从端侧**接口；`MemMappedSlavePorts` 方向相反（`:229-262`）⇒ **主端侧**接口。cache / bridge 作主端时持有 `MemMappedSlavePorts`（`ch_stream_d_cache.h:99`、`mem_bridge.h:78`）。
- **模板签名（钉死 · 草图）**：共享 SoC core 取 **两个**接缝类型参数 `ILegSeam` / `DLegSeam`（各一个组件实例）⇒ mini = `ChSocDirectPath` × 2；full = `ChStreamICache`（`ReadOnly=true`）× 1 + `ChStreamDCache` × 1。
- **NoCache 变体 = 字段逐字直通**组件（不改写任何 canonical 字段）⇒ 名 `ChSocDirectPath` ⇒ ⚠️ **不得**命名为 `shim` / `passthrough_stub`（ADR-098 D4 禁止「直通壳冒充缓冲」）。
- **cache 窗口 ⊂ fabric RAM 窗口（s0）的 `static_assert`** 落在**共享 SoC core 的装配处**（ADR-098 D1 不变）；NoCache 变体无窗口概念。

### 2.4 **D4 —— 片上从端 = 新库 `include/ch-dev/`（namespace `ch::ch_dev`）**

- **落点（钉死）**：新建**顶层库** `include/ch-dev/`（与 `include/ch-cpu/`、`include/ch-cache/` 同构的 `ch-<域>` 库）⇒ ⇒ **修订 ADR-098 D3 的半句**（Amends ①）。**命名纪律**：`ch-dev` = ch-**device** ⇒ 零命名撞名（`ch_mem` 原语在 `ch::core`）。
- **通用性原则（钉死）**：`ch-dev` **不得**含任何 SoC 专属语义 ⇒ 「tohost 命中判定」「装载窗口」等 SoC 语义**落在 `examples/ch-riscv-soc-common/` 装配层**；`ch-dev` 只提供**通用机制**。
- **首期交付 2 个组件**：

  | 组件 | canonical 侧接口 | 附加通用口 | 存储组织 |
  |---|---|---|---|
  | `ChMemMappedRamSlave<AW,IDW,DW,SW,Words,WindowBase,WindowSize>` | **从端侧** = `canonical::MemMappedMasterPorts`（同 `ChStream*Cache::up`）+ 根级 `rst_n` | **直接写口** `direct_we`/`direct_addr`/`direct_data`（**不经 canonical 总线**的直写通道；装载是它的一个用法）· **写观测口** `wr_obs_valid`/`wr_obs_addr`/`wr_obs_data` | **4 字节银行**（4 × `ch_mem<ch_uint<8>, Words>`，bank *i* 存每字的第 *i* 字节）+ 拼接 ⇒ **读 1 拍**（4 银行并行 `sread`）· 写按 `wstrb[i]` 选银行 ⇒ **无需 RMW** |
  | `ChMemMappedRegBlock<AW,IDW,DW,SW,RegSpec>` | 同上 | 无 | 寄存器语义表由 `RegSpec` 策略类型提供（offset / width / reset / access(RO,RW,W1C) / **读副作用** / **写副作用** / 保留位）；首期 `RegSpec` = 可读写 + 可观测的寄存器组（`src_addr`/`dst_addr`/`length`/`status` 等）⇒ 组件本身**不绑定 DMA 语义**；⚠️ **SoC 内首期无 DMA 主端消费者** ⇒ 写副作用**仅在组件级可观测**（如 `status` 的写副作用 = 组件内可观测计数），SoC 级无行为落点 |

- **事务契约（钉死 · 补 oracle 高危 ④）**：
  - **正常响应必须保持**：`rd_beat` / `wr_resp` 在 `ready` 低时**保持 `valid` + payload**（不得单拍脉冲）⇒ 反压下不死锁（bridge 在 `kWaitR` 不拉 `wr_resp_ready` ⇒ 脉冲会永久死等）。
  - **合计单 outstanding**（与 `ChStream*Cache` 同口径，ADR-098 D1）：读 / 写**合计**至多一笔在途；任一在途时另一方向与新请求 `ready = 0` ⇒ ⇒ 消解事实 ⑩ 的「I 读 + D 写同达」与共享地址/ID 锁存竞争。
  - **错误分层（钉死 · 对齐 ADR-094 §6.4）**：**未映射地址**与**不支持的 `opcode`** ⇒ 由 **Core 回 `DecErr`，请求不到设备**；**设备窗口内**的 `size`/`len`/`burst` 不合法、**非法寄存器偏移**、**窗口外的直接请求** ⇒ 由**设备回 `SlaveErr`**（读 = `len+1` 拍、末拍 `last=1`、id 回显；写 = 排空 `wr_beat` 至 `last` 后保持型 `wr_resp` `SlaveErr`、id 回显）⇒ **不得静默丢弃 / 截断**；**禁止低位截断别名**（窗口外地址 MUST 显式失败）。
  - **首期只支持单拍 + 全字**：`opcode ∈ {Get, PutFull, PutPartial}` · `size == log2(DW/8)`（全字；窄读 ⇒ `SlaveErr`）· `len == 0` · `burst == INCR` · `last == 1`。
  - **`wr_obs_*` 语义（钉死）**：`wr_obs_addr` = **绝对字节地址**；脉冲时点 = **写提交拍**；**仅「已接受且已提交」的写**产生观测 ⇒ 非法写 / 错误应答的写 **不**产生；`wstrb == 0` 的写算「已接受的写」⇒ **产生**观测。
  - **复位边界（钉死 · 区分控制状态与存储内容）**：`rst_n = 0` ⇒ 清空**控制状态**（请求 FSM / 地址锁存 / id 锁存 / 待应答寄存器 / `rd_beat_valid` / `wr_resp_valid` = 0）；**4 个字节银行的内容保持**（`ch_mem` 无复位）⇒ 且**直接写口的写不受 `rst_n` 影响**。
  - **direct 写口 × 总线写的并发（钉死 · 库级）**：**同一拍写同一地址 ⇒ 行为未定义，调用方 MUST NOT 依赖**（`ch_mem` 每次 `write()` 新建独立写端口 ⇒ 结构上可同拍双写 ⇒ 本库**不**承诺其结果）⇒ ⇒ **SoC 装配层 MUST 保证二者不重叠**（由 D5 的「装载仅在 `rst_n == 0`」+「`rst_n == 1` 时 `prog_we` 无效果」保证）⇒ ⇒ 该约束 MUST 写进 `ch-dev` 的 AGENTS.md 且在 V2 有对应判据。
  - **后续泛化项（登记 · 不在本期）**：4 字节银行隐含「读恒为全字」（`size == log2(DW/8)`，ADR-098 D2 首期口径）⇒ **将来若支持窄读**，须补按 `size` 的字节掩码/移位逻辑（同型于 ADR-098 D1 的宽度泛化登记）⇒ 首期窄读一律 `SlaveErr`。
- **编译期守卫（钉死 · 固定 token）**：容量-窗口一致 `Words * (DW/8) == WindowSize`；`WindowBase` 按 `WindowSize` 对齐；`WindowSize` 为 2 的幂且 ≤ 2^AW；`DW == 32 && SW == 4`；`RegSpec` 的寄存器偏移 4B 对齐且不重叠。⇒ token 建议 `ch_dev_width_violation` / `ch_dev_window_violation` / `ch_dev_capacity_violation` / `ch_dev_regspec_violation`（**负例 TU + 正例对照**）。
- **依赖方向（钉死）**：只可依赖 `include/interconnect/canonical/**` · `include/interconnect/window_desc.h` · `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**` ⇒ **MUST NOT** include `include/cpu/**` · `include/ch-cpu/**` · `include/ch-cache/**` · `include/axi4/**`（冻结面 + 家族耦合 ⇒ 字节道 helper **独立实现**，语义同型于 `include/axi4/byte_lane.h` 但不依赖它）· `include/interconnect/proto/**` · `include/interconnect.h` 聚合头。**反向**：`include/ch-cpu/**` MUST NOT include `include/ch-dev/**`。

### 2.5 **D5 —— 固件装载路径与根自有观测口**

- **装载口 = SoC 根端口**（ADR-077 D3 先例 + 事实 ④）：`prog_we` / `prog_addr`（`ch_uint<AW>`）/ `prog_data`（`ch_uint<DW>`）。
- **寻址口径（钉死）**：`prog_addr` = **绝对字节地址**（与 fabric / canonical 同一地址域，基准 `0x8000_0000`）⇒ **MUST 4 字节对齐**；**仅全字写**（无 `prog_wstrb` ⇒ 首期不支持字节装载）。理由：老 mini SoC 的 `prog_addr` 是**核侧字地址**（`examples/riscv-soc/src/rv32i_soc_top.h:116,401-402`）⇒ 那是**核的装载口**；老 full SoC 是**绝对字节地址**（`examples/riscv-full-soc/src/rv32i_full_soc_top.h:360-407`）⇒ 那是**内存装载口**。本 ADR 的 `prog_*` 是**内存装载口**。
- **语义（钉死）**：`prog_we` = **单拍脉冲**；**未对齐 / 不落 s0 窗口 / `rst_n == 1` 时** ⇒ **一律无效果**（不写、不报错、不产生副作用、不产生 tohost 事件）⇒ ⇒ **天然排除「装载与 fabric 并发访问同一 RAM」**。
- **装载窗口（钉死 · boot 序列）**：**装载 MUST 在 `rst_n == 0` 期间完成**；`rst_n` 释放前 **cache 无有效行**（cache 有效位由 `rst_n` 同步清零 ⇒ full 档天然满足）⇒ ⇒ **装载后首个访问必为 miss** ⇒ 装载与 cache 的一致性成立。**推荐序列**：`rst_n = 0` → `prog_*` 逐笔装载 → `rst_n = 1` → CPU 运行。
- **根自有观测口（钉死 · ADR-077 D1 合规）** ⇒ **不得**把核的 `dbg_*`/`obs_*` 上抬为根端口 ⇒ **删除** `obs_pc` / `obs_instret`（核内信号直通）⇒ 改用：

  | 根端口 | 语义（**根自有**，非内部信号直通） | 随激励变化 |
  |---|---|---|
  | `obs_retire_count`（`ch_uint<32>`） | **SoC 层**的退休指令计数；**事件源 = 核 `obs_instret` 的拍间差分**（SoC 自持 `prev_instret` 寄存器，SoC 层累加差分）⇒ **不新增核输出、不改 ADR-096/097 契约面**；与 ADR-077 先例「计数事件取自核 io 信号」同型 | ✔ 单调递增 |
  | `obs_fetch_err` / `obs_data_err` / `obs_opcode_err`（`ch_bool`） | **SoC 自有的粘滞错误态**：由 SoC 层把核 / bridge 的错误信号**锁存**为 SoC 级状态（**置位** = 对应源在本拍报错；**清除** = 仅 `rst_n` 同步清零）⇒ **非核内信号的组合直通** ⇒ 合 ADR-077 D1 | ✔ 置位后保持 |
  | `obs_tohost_valid` / `obs_tohost_addr` / `obs_tohost_data` | SoC 级 tohost 事件（**装配层**判定，见下）；`obs_tohost_valid` = **单拍脉冲** ⇒ **非粘滞**完成标志 ⇒ 计入「≥2 个随激励变化的根自有观测量」 | ✔ |

  ⇒ **根自有端口面 = 11 根** = `rst_n`(1) + `prog_*`(3) + 上表 7 根 ⇒ **产品端口面 = 框架 2 + 11 + AXI4-Lite 21 = 34 根**（D1）。
  ⇒ ⇒ 满足 ADR-077 D1 / `rtl-soc-output` 的「≥2 个随激励变化的根自有观测量」（`obs_retire_count` + `obs_tohost_valid`）。
- **tohost 判定（钉死 · 落在装配层）**：命中 = **写**且地址 **== `0x8001_0000`**（绝对字节地址 · **字对齐**）⇒ 数据取该次写的 `wr_obs_data`（整字）⇒ **读不触发**；**部分写（`wstrb` 非全 1）也触发**；**未对齐地址不触发**；**非法写 / `wstrb == 0` 的写按 D4 的 `wr_obs` 语义处理**（`wstrb == 0` 触发，未对齐 / 非法写不触发）。

### 2.6 **D6 —— 协议表面与端到端归属重划**

- **fabric 固定** = `MemMappedCore`；**对外扩展窗口**经 per-protocol L2 adapter ⇒ **MemMapped 家族 9 协议**。
- **明确不宣称**：CHI / TL-C（PacketChannel 族）/ AXI4-Stream（StreamLink）—— ADR-098 D3 不变；`InterconnectCrossFamilyGuard` 不变。
- **端到端归属重划**：**官方 riscv-tests 端到端改跑「片上 RAM 路径」**（协议无关）⇒ mini/full 端到端**不再依赖** AXI4-Lite / APB；**9 协议降为组件级交付面**（D1 矩阵）⇒ **ADR-098 V5 的「端到端固定为 AXI4-Lite + APB」被本 ADR 改写**（Amends ⑤）。
- **AHB-Lite 能力门**：位置 = **AHB-Lite 变体的协议薄 wrapper 内**、canonical 从端输入与 `AhbLiteAdapter` 之间（不改 `include/interconnect/**`）⇒ **只作用于 s2**，**不触及** s0 / s1 的片上设备。
- **系统级复位契约（钉死 · 明文继承 ADR-098 D7）**：SoC 顶层 `rst_n` = **系统级同步复位** ⇒ SoC 内全部组件**与 s2 的外部从端**共享同一 `rst_n`；复位时全部端点放弃在途事务；**外部从端不得在复位后补送旧响应**；**CPU-only 复位不在契约内**。

### 2.7 **D7 —— 登记、同步与护栏义务（承重清单）**

| # | 事项 | 载体 | 可核对细节 |
|---|---|---|---|
| ① | **Amends ①–⑦ 的 dated 同步**（ADR-098 的 6 处 + ADR-077 D4′ 1 处） | `docs/adr/ADR-098-...md` · `docs/adr/ADR-077-...md` | ②③④⑤⑦ 含实质变更 ⇒ **不得**标注「无决策变更」；每处 dated 段落 MUST 写明「本 ADR 编号 + 变更点 + 日期」；**Amends ⑦ 必须同批补**（否则 D6 的「允许」清单被读成 standing scope ⇒ `ch-dev` 被判越界） |
| ② | **覆盖表 `soc` 桶增 2 行** ⇒ `REGISTERED_SOC` 2 → 4 ⚠️ **首期（mini）口径见文末 `dated addendum（2026-12-28 · G-4）`** | `.rddf/checks/examples-rtl-sim-targets.tsv` | ⇒ **不**进落选表 ⇒ 守恒 `tracked == 覆盖 ∪ 落选` 仍成立；消费方 = `scripts/verify_examples_rtl_sim_coverage.sh` ① |
| ③ | **片上设备库的护栏豁免登记** + 锚点同步 | `.rddf/checks/example-only-headers.tsv` · `scripts/verify_example_only_headers.sh:42` | 登记**实际叶子头路径**（**不得**写成通配行）；库内互 include 的头不算违规 ⇒ 只登记库侧零消费者者；`EXPECTED` = 登记表**实际条目数**（当前 44） |
| ④ | **`examples/.non-product-lines` 增 3 行** | `examples/.non-product-lines` | 格式 = `<目录>\tTAB\t<理由>` |
| ⑤ | **不建 `src/`** | `examples/ch-riscv-*/` | `verify_no_duplicate_rv32i_headers.sh` C1b 扫描面 = marker 成员 `src/` ∪ 实际存在的 `examples/**/src/`（深度 ≤3） |
| ⑥ | **`ch-dev` 零依赖护栏**（**正反向**） | 新脚本 `scripts/verify_ch_dev_no_forbidden_dep.sh` | 扫描根 = `include/ch-dev/**`；禁止 include = `cpu/`·`ch-cpu/`·`ch-cache/`·`axi4/`·`interconnect/proto/`·`interconnect.h`；**反向** = `include/ch-cpu/**` 不得 include `ch-dev/`；**扫描面** = 库头 + `tests/**` + `tests/compile_fail/**` + `.d` 闭包；**必带 `--self-test` 正反例投毒**；登记 `ci.yml` / `.rddf/checks/guard-reachability.md` / 根 `AGENTS.md §护栏索引` |
| ⑦ | **SoC 结构护栏**（新建 · 唯一 owner） | 新脚本 `scripts/verify_ch_riscv_soc_structure.sh` | 断言见 V1；**必带 `--self-test`**；登记 `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md §护栏索引`（**新增项，rev.1 遗漏**） |
| ⑧ | **既有 `ch-cpu` 零依赖护栏扩扫** | `scripts/verify_ch_cpu_no_cpu_dep.sh` | 扫描面扩到 `examples/ch-riscv-soc-common/**` + `examples/ch-riscv-{mini,full}-soc/**` + 新 `.d` 目标；含 `--self-test`（**既有 improvement 已要求，rev.1 遗漏**） |
| ⑨ | **`rst_n` 必需端口登记**（**全量盘点，不预设行数**） | `.rddf/checks/input-port-required-registry.md` · `scripts/verify_rst_n_wiring.sh` 的组件清单 | 盘点对象 = 本次新增的**全部**带 `rst_n` 组件（2 设备 + `ChSocDirectPath` + 共享 core + ip_block + 2 SoC 顶层 + 各协议 wrapper）；`ChStreamICache`/`ChStreamDCache` 已登记 ⇒ 不重复；用 `sim.set_input_value` 驱动；测试注释不写带 `rst_n` 组件类名 |
| ⑩ | **地址常量登记** | `.rddf/checks/address-map-sites.tsv` | `0x8000_0000` / `0x8001_0000` / `0x1000_0000` / `0x4000_0000` |
| ⑪ | **字段契约登记** | `.rddf/checks/interconnect-adapter-field-contracts.md` | 协议列 = `core:ch_dev`；必填列 = 10 列全非空 + **捕获测试名** + **改错必红变异**；`scripts/lib/interconnect_field_contracts.py` 扫描面扩到 `tests/test_ch_dev*.cpp` + `--self-test` |
| ⑫ | **期望源 + 独立 `.sv` TB**（RTL 产品面） ⚠️ **首期（mini）口径见文末 `dated addendum（2026-12-28 · G-4）`** | `.rddf/checks/soc-rtl-expectations.md` 增两节 + `examples/ch-riscv-{mini,full}-soc/*.sv` | 由 ② 的 `kind=soc` 行强制 |
| ⑬ | **两个 TB 进 `CH_TRACKED_EXAMPLE_TARGETS`** ⚠️ **首期（mini）口径见文末 `dated addendum（2026-12-28 · G-4）`** | `examples/CMakeLists.txt` | 该列表驱动 `all-examples` 与运行护栏 ⇒ **不可**依赖 `verify_examples_ch_cpu_emit.sh` 的「二进制缺失即警告后 exit 0」兜底（**rev.1 遗漏**） |
| ⑭ | **计数锚点同步** | 根 `AGENTS.md`（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` / `examples 的 main() 程序`） | 机制同型 |
| ⑮ | **运行预算实测登记** | `.rddf/checks/runtime-budget-registry.tsv` | 官方镜像子集 guard-example 实测行 |
| ⑯ | **emit smoke 护栏扩展** ⚠️ **首期（mini）口径见文末 `dated addendum（2026-12-28 · G-4）`** | 扩展既有 `scripts/verify_examples_ch_cpu_emit.sh`（唯一 owner） | 登记两个 TB + `--self-test` |
| ⑰ | **主题文档同步** | `docs/architecture/generic-interconnect-architecture.md` | §2 分层图补「设备层（`include/ch-dev/**`）」+ Primary ADRs 列表加 ADR-099；**不**新建 ch-riscv 专属主题文档（登记为后续项） |
| ⑱ | **3 份既有 improvement 的 AC 回写（承重 · 逐份清单）** | `.rddf/improvements/ch-riscv-{mini-soc,full-soc,soc-multiprotocol}-2026-12.md` | 每份 MUST 改的 AC 面：**① 观察口**（`obs_pc`/`obs_instret` → `obs_retire_count` + 3 个粘滞错误口 + tohost 3 口）· **② 拓扑**（`MemMappedCore<M=2,S=1>` / `S=2` → `<2,3>` + 三窗口几何）· **③ 端到端路径**（AXI4-Lite/APB → 片上 RAM）· **④ cache 接缝**（`CachePolicy` 策略对象 → 每腿一个组件实例的模板参数）· **⑤ 装载路径与 tohost 观测口径**（`prog_*` + 根端口）· **⑥ 登记面**（覆盖表 `soc` 桶 + `.non-product-lines` + `CH_TRACKED_EXAMPLE_TARGETS` + `example-only-headers.tsv` + `EXPECTED` 锚点）· **⑦「无 DMA / 无寄存器块」的 Out-of-Scope 措辞**（片上 regblock 存在 ⇒ 措辞 MUST 改） |
| ⑲ | **8 个组件级协议变体的载体与登记面（钉死）** | `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp` | **载体 = examples 侧测试源**（可 include examples 头；根 `tests/` **不得** include examples ⇒ `verify_no_duplicate_rv32i_headers.sh` C3）⇒ 注册 CTest ⇒ 登记面 = `CTEST_TOTAL` +1 target（9 协议同一文件）· `EXAMPLES_TEST_SOURCES` +1；**不是** example TB（无 `main`）· **不是** SoC 级根（不进 ADR-077 D4′ 枚举 / 不进覆盖表 / 不进期望源）⇒ emit smoke 降为**组件级 emit 断言**（在该 ctest 内跑 codegen 并检查产物，不进 `verify_examples_ch_cpu_emit.sh` 的 TB 清单） |

---

## 3. 选项对比表

| # | 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|---|
| 1 | **产品形态** | **P** = RAM 在片外，SoC = 系统总线主端 | ❌ 拒 | 与仓内两个 SoC 先例（事实 ④）都不一致 ⇒「SoC」名不副实；用户诉求未达成 |
| | | **Q** = 闭合单芯片，无对外窗口 | ❌ 拒 | 作废 ADR-098 **V5** 的 9 协议 SoC 交付面（已签批）⇒ 须砍掉一个已签批交付物 |
| | | **R** = 闭合单芯片 + 1 个对外扩展窗口 | ✅ **采纳** | 同时满足「真实 SoC 产品」与「9 协议交付面」；新增成本如实登记 |
| 2 | **片上从端落点** | (a) 住 `examples/ch-riscv-soc-common/` | ❌ 拒 | 护栏天然绿、零债，但**放弃可复用库**定位 ⇒ 与用户「可复用」诉求相悖 |
| | | (b) 新建 `include/ch-dev/` + 登记豁免 + 改锚点 + 修 ADR-098 半句 | ✅ **采纳** | 唯一得到真正可复用、协议无关、SoC 无关的设备库；登记债显式承担（先例 ADR-079 D1 理由②） |
| 3 | **寄存器块实现** | (a) 原生 MemMapped regblock | ✅ **采纳** | 协议无关 · 与 `ch-dev` 同库 · 与 RAM slave 同一端口型 ⇒ 装配对称 |
| | | (b) canonical→AXI4-Lite **从端反向适配器** + 复用 `AxiDmaLiteRegs` | ❌ 拒 | 引入 AXI 家族依赖（与「协议无关」冲突）· 需新写仓内不存在的反向方向 |
| 4 | **固件装载** | (a) `prog_*` 根端口 | ✅ **采纳** | ADR-077 D3 明文 + 两个先例一致；代价 = 3 根根端口 + RAM slave 的直接写口 |
| | | (b) `ch_mem` init vector | ❌ 拒 | 装载路径不可测、产物不自带镜像 ⇒ 与两个先例不一致 |
| 5 | **装载寻址口径** | (a) 绝对字节地址 | ✅ **采纳** | 与 canonical / fabric / tohost 同一地址域 ⇒ 装载器可复用；与老 full SoC 一致 |
| | | (b) 字地址（老 mini SoC 口径） | ❌ 拒 | 那是**核的装载口**语义 ⇒ 两个新 SoC 之间会复制出不兼容的装载器 |
| 6 | **cache 接缝形态** | (a) 行为策略对象 | ❌ 拒 | 端口面不同 ⇒ mini/full 接线分叉 ⇒ 违反「仅一个共享 SoC core 定义」 |
| | | (b) 每腿一个组件实例的模板参数 | ✅ **采纳** | 唯一同时满足「无 cache 也可编译」与「同一 core 定义」的形态 |
| 7 | **端到端归属** | (a) 官方镜像跑**片上 RAM 路径** | ✅ **采纳** | 与协议解耦 ⇒ ISA 验证不被总线协议污染 |
| | | (b) 官方镜像跑对外扩展窗口 | ❌ 拒 | ISA 端到端依赖总线协议 ⇒ 协议 bug 与 ISA bug 混淆 |
| 8 | **SoC 层根登记** | (a) 登记为 SoC 级根（覆盖表 `soc` 桶 + RTL 产品面） | ✅ **采纳** | ADR-077 D4′ 明文义务；代价 = RTL 产品面如实登记 |
| | | (b) 首期不登记（留落选表） | ❌ 拒 | 与 ADR-077 D4′「新增 SoC 级根 MUST 同批更新枚举」冲突 |
| 9 | **对外扩展窗口** | (a) 保留 1 个（s2） | ✅ **采纳** | 保 9 协议交付面 + SoC 可扩展 |
| | | (b) 砍掉（= Q） | ❌ 拒 | 见第 1 行 Q |
| 10 | **字节道实现** | (a) **4 字节银行**（4 × `ch_mem<ch_uint<8>, Words>`）+ 拼接 | ✅ **采纳** | 读仍 1 拍（4 银行并行 `sread`）· 写按 `wstrb[i]` 选银行 ⇒ **无 RMW** ⇒ **不需要上游写串行化前提** · 邻字节保持天然成立 · 存储总量不变 |
| | | (b) 单字 `ch_mem` + 从端侧读-改-写（RMW） | ❌ 拒 | 需 RMW ⇒ 依赖「上游对同一从口写串行化」这一**跨组件前提**才能保证原子性；字节银行方案在同等读延迟下消除该前提 ⇒ 更简单 |
| 11 | **根自有观测口形态** | (a) 沿用核内 `obs_pc`/`obs_instret` 直通（ADR-098 D3/V4 原文） | ❌ 拒 | **违反 ADR-077 D1**（不得把核的 `dbg_*`/`obs_*` 上抬为根端口）⇒ 该冲突由 ADR-098 引入且从未裁决 ⇒ 本 ADR 解之 |
| | | (b) 根自有计数 + SoC 层聚合错误态 | ✅ **采纳** | 与 ADR-077 D1 / 两个先例 SoC（`store_count`/`writeback_count`）同形；满足「≥2 个随激励变化的根自有观测量」 |

---

## 4. 后果 / 代价

**正面**

- ch-riscv mini/full SoC 终于成为**闭合单芯片产品**（存储 + 寄存器在片内 + `prog_*` 装载口）⇒ 与仓内两个 SoC 先例同形 ⇒ 用户诉求达成。
- 9 协议交付面**存活**（重划为对外扩展窗口的组件级 smoke）⇒ ADR-098 V5 不作废。
- 端到端 ISA 验证与总线协议**解耦**（跑片上 RAM）⇒ 期望值可手推、协议 bug 不污染 ISA 判据。
- 片上设备走**原生 MemMapped** + **SoC 语义外置**（tohost 判定在装配层）⇒ `ch-dev` 协议无关且 SoC 无关 ⇒ 真可复用。
- **4 字节银行**让 RAM slave 无需 RMW ⇒ 无跨组件原子性前提 ⇒ 契约面更小、更可测。
- 唯一共享 core 不变量保住；s2 adapter 只在薄 wrapper ⇒ 「唯一共享 core」范围可判。

**负面 / 风险**

- **新增 2 个新 IP** + 直接写口 + 写观测口 ⇒ 工作量显著高于 ADR-098 D3 的原计划（那版零新 IP）。
- **端到端面重划** ⇒ ADR-098 V5 与 3 份 improvement 的 AC 全部要回写。
- **修订面扩大到 7 条（按 Amends 条目计）** = ADR-098 的 D2 组装顺序 / D3 落点半句 / D3 拓扑句 / D6「允许」清单 / V4 观察口 / V4·V5 端到端面（6 条）+ ADR-077 D4′ 枚举（1 条）⇒ 同步义务显著变大，且其中 **5 条含实质变更**（Amends 表已标注）⇒ ⇒ **需要 planner 逐条回写，不得只改 D3 半句**。
- **吞吐代价**：片上设备的「合计单 outstanding」把 canonical core 的**按方向并发**在设备处串行化（I 读流与 D 写失去重叠）⇒ **在「下游最终会响应」且仲裁公平的前提下**无死锁 / 无饥饿（core 是 live-until-locked 会保持请求 · 单笔粒度有界，fill ≤ `BEATS_PER_LINE` 笔）· 但**吞吐下降**（首期性能非目标，ADR-098 D6 已声明）。
- **窄读不支持**：4 字节银行隐含「读恒为全字」⇒ 首期窄读一律 `SlaveErr` ⇒ 将来支持窄读须补掩码/移位逻辑（已登记为后续泛化项，D4）。
- **RTL 产品面成本**（D7 ⑫）：两个 SoC 级根各需期望源 + 独立 `.sv` TB + lint 干净 + 逐拍等价 ⇒ **本 ADR 最重的一项**。
- **根自有观测口变更**（35 → 34 根，且 `obs_pc`/`obs_instret` 消失）⇒ 与 ADR-098 V4 的观察口条款冲突 ⇒ 已在 Amends ④ 登记 ⇒ 需同步改 3 份 improvement 的观察口 AC。
- **装载只在复位态可用** ⇒ 运行期改写 RAM 不可（首期非目标）⇒ 改镜像须复位重装。
- **外部从端复位前提**（D6）：s2 的外部从端必须与 SoC 共用 `rst_n` 且复位后不补送旧响应 ⇒ SoC 不能单独复位。
- **`ch-dev` 是仓内第三个 `ch-<域>` 库** ⇒ 边界 / 护栏 / 文档 / 登记面成本按库计。
- **AHB-Lite 仍受限**（仅全宽写）· **CHI / TL-C / AXI4-Stream 仍不宣称**（不变）。

**回滚路径**：本 ADR 的全部产物 = 1 份 ADR + 1 份审稿报告（尚未写代码）⇒ 回滚 = 删除该 ADR（+ 撤销 Amends ①–⑦ 的 dated 段落）⇒ **对实现零影响**。实现后的回滚 = 删除 `include/ch-dev/**` + 撤销 3 份 improvement 回写 + 撤销 D7 各项登记。

---

## 5. Verification（前瞻可勾选验收判据 · 目标态）

> 每条判据 MUST 给出**可执行命令或 ctest target 名** + **可观测信号** + **负向对照**；逐字段展开落 change `design.md`。

- [x] **V1 产品形态与拓扑**：共享 core 头（`examples/ch-riscv-soc-common/ch_riscv_soc_core.h`，**唯一一份**）存在且实例化 `MemMappedCore<2,3,...>`；三窗口两两不重叠（token `interconnect-window-overlap` 绿）+ `N == S == 3`（token `interconnect-window-n-ne-s` 绿）；**结构护栏 `scripts/verify_ch_riscv_soc_structure.sh`**（含 `--self-test`）断言：① **反向条款** —— `examples/ch-riscv-*/**` 内 **`MemMappedCore<` 命中总数 == 1**（堵住 `<2,2>` 之类绕过）且该唯一处实参为 `<2,3,...>`（**判定式 = 模板实参文本匹配**；`MemMappedCore` 是非 Component helper ⇒ **不得**用 `ch_module<...>` 判定）② **协议薄 wrapper 内**不出现 `ChCpuCore` / `MemMappedCore` / cache 的**直接实例化**（经共享 core 间接持有**允许**）③ **共享 core 内不出现任何 L2 adapter 类型名** ④ 共享 core 头**不** include `include/ch-cache/**` ⑤ **两个产品顶层头**（`ch_riscv_mini_soc_top.h` / `ch_riscv_full_soc_top.h`）中**共享 core 的实例化段**（接缝类型实参 + 窗口几何实参 + 片上从端类型实参）的**差异归类**只落在三项白名单内（**逐项 diff 归类** ⇒ 落在白名单外的差异即违规）⇒ ⚠️ **白名单只放宽「差异的允许范围」，不放宽「值的唯一性」**：三窗口的 base/size 在两个产品之间**必须逐字相同**（由 D1 的钉死表 + `interconnect-window-overlap` 承担）⇒ **窗口几何实参出现差异即为违规**，不得以「白名单内」为由放过；判别力自证 = 投毒：在 full 顶层实例化段加一个白名单外实参 ⇒ 必红。⑥ `examples/ch-riscv-soc-common/` 无 `src/`。 ⇒ ⚠️ **首期（mini）判据只核 mini 顶层 + `MemMappedCore<` 唯一性**（full 产品顶层头存在时再比对双顶层）⇒ 详见文末 dated addendum（2026-12-28 · G-4）
- [x] **V2 `ch-dev` 库边界与新 IP 契约**：只 include `interconnect/canonical/**`·`interconnect/window_desc.h`·`core/**`·`chlib/**`·`bundle/**`·`utils/**`（**无** `cpu/`·`ch-cpu/`·`ch-cache/`·`axi4/`·`interconnect/proto/`·`interconnect.h`）；`scripts/verify_ch_dev_no_forbidden_dep.sh`（主 + `--self-test`：**投毒 `ch-dev` include `ch-cache/` ⇒ 红**；**投毒 `ch-cpu` include `ch-dev/` ⇒ 红**；**投毒 `ch-dev` include `axi4/` ⇒ 红**）绿且登记 `ci.yml` / 护栏索引 / 根 `AGENTS.md`；**ctest target `test_ch_dev`**（双后端 `verilator_e2e`）覆盖 `ChMemMappedRamSlave`：读 1 拍（4 银行并行）/ 写沿上提交 / **`wstrb` 部分写后邻字节保持**（4 银行选择的判别力用例）/ `wstrb == 0` ⇒ 值不变且响应 `Okay` / 直接写口写入可被总线读到 / **写观测口**（绝对地址 + 提交拍脉冲；`wstrb == 0` **产生**、非法写 / 错误应答的写 **不产生**）/ **正常响应反压保持**（`rd_beat`/`wr_resp` 在 `ready = 0` 时保持 `valid` + payload ⇒ 用例须显式拉低 `ready` ≥2 拍）/ **合计单 outstanding**（I 读在途时 D 写 `ready = 0`）/ 错误分层（不支持 `opcode` ⇒ Core `DecErr` **不到设备**；`size`/`len`/`burst` 非法 ⇒ 设备 `SlaveErr`；窗口外地址 ⇒ **显式失败、禁止低位截断别名**）/ `rst_n = 0` ⇒ 控制状态清空且 `rd_beat_valid`/`wr_resp_valid` = 0 **且 4 个字节银行内容保持**；**direct 写 × 总线写并发** = 库级**未定义**（调用方 MUST NOT 依赖）⇒ 判据 = ① `ch-dev` 的 AGENTS.md **明文写出该禁止**（文档判据）② **SoC 侧不重叠** = 装载期（`rst_n == 0`）总线侧请求计数恒 0 ⇒ 两者不重叠有可观测证据；`ChMemMappedRegBlock`：寄存器偏移映射 / 复位值 / RO·RW·W1C 属性 / **读副作用**与**写副作用**各自有例 / 保留位读 0 / 非法偏移 ⇒ `SlaveErr` / DMA `start`·`stop`·`src_addr`·`dst_addr`·`length` 可读写；编译期守卫 4 个固定 token 各有**负例 TU + 正例对照**。
- [x] **V3 装载路径与 tohost 观测**：`prog_we`/`prog_addr`/`prog_data` 三根 `ch_in`（`sim.set_input_value` 驱动）；**装载不经 fabric**（判据 = 装载期间 RAM slave 的**总线侧请求计数 = 0**）；`rst_n == 1` 时 `prog_we` ⇒ **无效果**（负例）；`prog_addr` 未对齐（`+1`）⇒ **无效果且无副作用**；`prog_addr` 不落 s0 ⇒ **无效果**；**装载后首个 store 落到预期地址且数据 == 装载值**（证明取指确实来自 `prog_data`；**不以 `obs_pc` 首值作判据**）；`obs_tohost_valid` 在写 `0x8001_0000` 时给**单拍脉冲** + `obs_tohost_addr` == `0x8001_0000` + `obs_tohost_data` == 写入整字（**负例**：写 `0x8000_0000` 不脉冲；**读** `0x8001_0000` 不脉冲；**未对齐** `0x8001_0002` 不脉冲；**部分写** `0x8001_0000` 脉冲）；`obs_fetch_err`/`obs_data_err`/`obs_opcode_err` = **SoC 自有粘滞错误态**（置位 = 对应源本拍报错；**清除仅由 `rst_n`** ⇒ 判据：报错后不 `rst_n` 仍保持 1，`rst_n = 0` 后清 0）；`obs_retire_count` = 核 `obs_instret` 的**拍间差分累计**（单调不减且随激励变化；**负向**：SoC 未运行时 `obs_retire_count` 恒 0 ⇒ 不悬空）。
- [ ] **V4 cache 接缝（判据重写 · 不得要求 cache 改变既有行为）**：① **DirectPath 独立判据** = 全字段（含 `valid`/`ready`）逐字透传，用例自带字段清单 ② **DCache 独立判据** = 手推序列：窗口内 miss 恰好 `BEATS_PER_LINE` 笔读、地址 = `line_base + 4k`、`len = 0`、`burst = INCR`、`size = 2`、**下游 `id = 0`** ③ **等价性只在上游语义层**（最终数据 / 最终响应 / 错误传播），**明确不比较拍数** ④ **窗口外旁路** = 字段逐字透传的独立用例 ⑤ mini 与 full 共用同一份共享 core 定义（V1 ①）⑥ cache 可缓存窗口 ⊂ s0 窗口的 `static_assert` 在装配处成立（**含编译负例目标**）⑦ **无 cache 路径零回归** = `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc` 输出 `RESULT: checks=N fails=0` 且其判据集是 full 的**子集**（命令 + 观测量 + 负向 = 故意改坏 mini 的一条判据 ⇒ 转红）。 ⇒ 分期延后：ch-riscv-full-soc-2026-12
- [ ] **V5 协议表面与端到端归属**：9 协议各有**组件级**装配 / emit smoke + 单读写 smoke + SB/SH 判据（8 个 wstrb-capable 验证读回 + 邻字节保持；AHB-Lite 显式保持型 `SlaveErr` + **零 AHB 总线写** ⇒ **可观测点 = wrapper 内的协议侧事务计数**）；单拍协议不收到 `len != 0`；**官方 riscv-tests 端到端跑片上 RAM 路径**（协议无关 · 手推期望 · 负向对照 tohost = 3）；对外扩展窗口的官方镜像端到端 = **显式登记的延后项**；**「无支持宣称」判据** = 结构护栏内追加一条**词表扫描**（`examples/ch-riscv-*/**` 下 MUST 0 命中 `{tilelink_c, chi, axi4_stream}` 的 wrapper 文件名）⇒ 投毒 ⇒ 必红。 ⇒ 分期延后：ch-riscv-soc-multiprotocol-2026-12
- [ ] **V6 登记与护栏同步**：`.non-product-lines` 增 3 行；覆盖表 `kind=soc` 桶**每个 SoC 级根恰好一行** + **首期（mini）判据断言 `REGISTERED_SOC == 3`**（当前锚点实测 = 3；「3 → 4」仅为 full 批次的增量描述，**终态为 4**）+ **不**进落选表 + 守恒仍绿（`scripts/verify_examples_rtl_sim_coverage.sh`）；ADR-077 D4′ 枚举增 2 项（与覆盖表**逐字一致** ⇒ 同一断言内比对）；`example-only-headers.tsv` 增 `include/ch-dev/**` **实际叶子头** + `EXPECTED` = 实际条目数（主 + `--self-test`）；`rst_n` 登记 = **全量盘点**（D7 ⑨ 的全部新组件）+ `verify_rst_n_wiring.sh` 清单同步；`address-map-sites.tsv` 增 4 个地址常量；`interconnect-adapter-field-contracts.md` 增 `core:ch_dev` 行（10 列全非空 + 捕获测试名 + 改错必红变异）+ 扫描面扩展 + `--self-test`；`runtime-budget-registry.tsv` 增实测行；`CH_TRACKED_EXAMPLE_TARGETS` 增 2 个 TB（`examples/CMakeLists.txt`）；`verify_no_duplicate_rv32i_headers.sh` 绿；`verify_examples_ch_cpu_emit.sh` 扩展两个 TB + `--self-test`；`verify_ch_cpu_no_cpu_dep.sh` 扩扫 + `--self-test`；**全部改动护栏跑 `--self-test`**。 ⇒ 详见文末 dated addendum（2026-12-28 · G-4） ⇒ 分期延后：ch-riscv-full-soc-2026-12（V6 的「首期（mini）」口径只解决 `REGISTERED_SOC == 3` 一项；其余子项 —— 覆盖表 `soc` 桶 4 行 · `.non-product-lines` 增 3 行 · `CH_TRACKED_EXAMPLE_TARGETS` 增 2 个 TB · ADR-077 D4′ 枚举增 2 项 —— 均待 full 档落地） · ⚠️ V6 内的「`address-map-sites.tsv` 增 4 个地址常量」**另由** `interconnect-address-map-sites-registration-2026-12` 承接（R2 支 · 头部台账）
- [x] **V7 文档与已签批 ADR 的同步**：**Amends ①–⑦ 的 dated 段落全部落地**（含实质变更者**不得**标「无决策变更」）且每处指向 ADR-099；**零 diff 判据** = ① `git diff <base> -- docs/adr/ADR-09[2-7]*.md`（base 由 planner 在 brief 声明）**为空** ② ADR-077 / ADR-098 的 diff **只落在** Amends 表列出的 dated 段落（逐行核对并记入验收报告）；`include/ch-dev/AGENTS.md` 存在（边界 / 端口方向表 / 请求支持集 / 复位边界 / **`wr_obs` 语义** / **direct 写并发禁止** / 4 字节银行说明 / 字段契约表指针）；`include/AGENTS.md` 目录说明同步；`docs/architecture/generic-interconnect-architecture.md` 的 §2 分层图 + Primary ADRs 列表同步；根 `AGENTS.md` 计数锚点 + 护栏索引同步且 `verify_agents_size.sh` 绿。
- [x] **V8 回填**（**流程门 · 非机器功能判据**）：planner 立项后回填 AC 映射（V1–V7 ↔ change AC 编号）与「关联 change」指针（3 份既有 improvement 的回写记录）；ADR 完成标志 5 条齐备（四要素 / 双审闭合 / Status 转已决 / 关联 change 已落库或 backlog 登记 / 审稿指针落 `.rddf/reviews/`）。


---

## dated addendum（2026-12-28 · G-4 / G-9 / G-10 · architect）

> **来源**：`.rddf/improvements/adr-092-102-governance-alignment-2026-12.md`（G-4 / G-9 / G-10）·
> 裁定真源 `.rddf/reviews/adr-099-address-map-r1-adjudication-2026-12-28.md` §5 取代段 ·
> 关联 `.rddf/improvements/interconnect-address-map-sites-registration-2026-12.md`。
> ⚠️ **本段性质**：G-4 = **验收范围收窄（实质变更）**；G-9 = **归属澄清**；G-10 = **口径澄清** ⇒ ⇒ **均不标「无决策变更」**。
> ⚠️ **本段不改本 ADR 的决策条款**（D1 的「两个 SoC 级根」仍是**目标态**）⇒ 只限定**首期验收范围**并给出**未闭合子项清单**与**撤销触发点**。

### G-4 —— 首期（mini 档）验收范围限定

- **首期判据断言**：`REGISTERED_SOC == 3`（当前锚点实测 = 3）· **mini 顶层**恰一行 · `MemMappedCore<` 唯一性。
  ⚠️ **「3 → 4」是 full 批次的增量描述，不是首期判据的右端**（首期写 `3→4` ⇒ 右端 4 在首期不成立）。
- **未闭合子项清单（逐项：V 编号 + 子项号 → 当前缺口 → 承接方 → 撤销触发条件）**：

  | V · 子项 | 当前缺口 | 承接方 | 撤销触发条件 |
  |---|---|---|---|
  | V1 · ⑤ 双产品顶层头比对 | `ChRiscvFullSocTop` 未落地 ⇒ 双顶层比对无对象 | `ch-riscv-full-soc-2026-12`（approved · 待 builder P0） | full 档落地后**同批**撤销本限定 |
  | V4 · ②③⑥ cache 接缝判据 | mini 档接缝为 `ChSocDirectPath` 直通 ⇒ cache 侧判据无对象 | `ch-riscv-full-soc-2026-12` | 同上 |
  | V5 · 9 协议组件级面 | 8 个变体未实施（AXI4-Lite 已由 mini 批承接） | `ch-riscv-soc-multiprotocol-2026-12`（approved · 待 builder P0） | multiprotocol 落地后**逐项**撤销 |
  | V6 · 覆盖表 soc 桶 4 行 | 现 3 行（**首期断言 == 3** ✓ 已成立）⇒ 终态 4 行待 full 档 | `ch-riscv-full-soc-2026-12` | full 档落地后（终态 4） |
  | V6 · `.non-product-lines` 增 3 行 | 实测仅 common + mini-soc 两行（`examples/.non-product-lines:18-19`）⇒ **full-soc 行尚缺** | `ch-riscv-full-soc-2026-12`（其 A6 含登记面） | full 档落地后 |
  | V6 · `CH_TRACKED_EXAMPLE_TARGETS` 增 2 个 TB | 现仅 mini-soc 一个 | `ch-riscv-full-soc-2026-12`（其 A6） | full 档落地后 |
  | V6 · ADR-077 D4′ 枚举增 2 项 | 现仅 mini 一项 | `ch-riscv-full-soc-2026-12` | full 档落地后**同批**增补 |
  | D7 ② 本体（覆盖表 `soc` 桶增 2 行 ⇒ `REGISTERED_SOC` 2 → 4） | 首期断言 `== 3`（见 V6 行） | `ch-riscv-full-soc-2026-12` | full 档落地后（终态 4） |
  | D7 ⑫ / ⑬ / ⑯ | full 侧的期望源节 / 独立 `.sv` TB / emit smoke 登记未落地 | `ch-riscv-full-soc-2026-12`（其 A6 已含 D7 ⑫⑬⑯） | full 档落地后 |
  | Amends ⑥ · `ChRiscvFullSocTop` 枚举项 | ADR-077 D4′ 枚举只增了 mini | `ch-riscv-full-soc-2026-12` | full 档落地后**同批**增补 |

- **撤销触发点（按行分账 · 非「唯一 owner」）**：本限定**按上表 10 行逐行**绑定撤销触发点 ⇒ ⇒ **撤销 owner 是两家，不是唯一一家**：

  | 清单行 | 撤销 owner | 撤销动作 |
  |---|---|---|
  | 上表 **9 行**（V1⑤ · V4②③⑥ · V6 ×4 · D7② · D7⑫⑬⑯ · Amends⑥） | `.rddf/improvements/ch-riscv-full-soc-2026-12.md` 的 **A9**（2026-12-28 已补 9 行明细表） | **同批**以 dated addendum 撤销**该行**限定 + 恢复 `REGISTERED_SOC` **终态 4** 的表述 + 逐项核销 |
  | 上表 **1 行**（**V5 · 9 协议组件级面**） | `.rddf/improvements/ch-riscv-soc-multiprotocol-2026-12.md` 的 **A9**（2026-12-28 已补 1 行明细表） | **同批**以 dated addendum 撤销**该行**限定 + 逐协议核销（**不得**整条 V5 一并撤销） |

  ⇒ ⇒ **两家 A9 的撤销范围互斥且并集 = 上表 10 行** ⇒ ⇒ **撤销不再空挂**，且**不再**自相矛盾（此前本段写「唯一 owner = full-soc」而表内 V5 行的承接方是 multiprotocol ⇒ 已按行分账修正）。
  ⚠️ **逐项语义**：A9 只撤销**已闭合且触发条件已成就**的清单行；**仍延后的子项保留按子项具名的延期限定** ⇒ **不得一并撤销后裸奔成恒红判据**。

### G-9 —— SoC 窗口几何的归属澄清

- 三个 SoC 窗口 base/size（s0 `0x8000_0000`/`0x0002_0000` · s1 `0x1000_0000`/`0x0000_1000` · s2 `0x4000_0000`/`0x1000_0000`）是 **SoC 产品形态的载体** ⇒ 归属**装配层**（`examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`）⇒ ⇒ **不是库层表**（`include/cpu/riscv/rv32i_mem_map.h` 与 `include/ch-dev/**` 内均无这三个窗口）。
- ⇒ **不得**下沉到 `include/ch-dev/`（D4「通用性原则」：ch-dev **不得**含任何 SoC 专属语义 ⇒ 窗口 / 装载语义落在装配层）⇒ ⇒ 也**不得**在 `ch-dev` 内另立第二套窗口常量来源。
- ⇒ 三个窗口 base 的**机器登记**按 `.rddf/improvements/interconnect-address-map-sites-registration-2026-12.md` 的 **R2 支**处理（tsv 头部盲区台账具名登记；**不进数据行** ⇒ 因其无库层表 ⇒ `kind=derived` 第 5 列无可解析表达式）。

### G-10 —— D7 ⑩「登记」的口径澄清

- D7 ⑩ 的「逐条登记到 `.rddf/checks/address-map-sites.tsv`」⇒ **口径明确为**：**在 `address-map-sites.tsv` 头部盲区台账具名登记亦算「登记」**（须含：文件:行号 + 期望值 + 「P2′ 不覆盖裸字面量」+ 「取值由既有 SoC 端到端 / 窗口几何判据守护」）。
- ⇒ 与之配套：tohost 槽地址（`0x8001_0000`）走 **R1-a** ⇒ **进数据行**（`kind=derived`）并受 P1 + P1-b 保护（依赖 ADR-083 的 G-8 dated：符号清单新增 `ch::ch_cpu::kToHostAddr` + 探针取值源库层内扩展）。
- ⇒ **三个窗口 base 的登记 ≠ 受护栏自动保护**（无库层表 ⇒ 不进数据行）⇒ 该事实须在 tsv 头部台账**如实写明**。

### Verification（前瞻判据 · 目标态）

- [x] **G4-1** 首期（mini）判据断言 `REGISTERED_SOC == 3` 且 `kind=soc` 实际行数 = 3 ⇒ `bash scripts/verify_examples_rtl_sim_coverage.sh` 绿。
- [x] **G4-2** 上表 **10** 行未闭合子项**逐行**在 ADR-099 与**对应承接方**的 improvement 中**逐项语义一致**登记（V 编号 + 子项号 + 当前缺口 + 承接方 + 撤销触发条件）⇒ **无悬空项**；⇒ **9 行**对应 `ch-riscv-full-soc-2026-12` 的 **A9** 明细表（2026-12-28 补）· **1 行**（**V5 · 9 协议组件级面**）对应 `ch-riscv-soc-multiprotocol-2026-12` 的 **A9** 明细表（2026-12-28 补）⇒ ⇒ **两边明细表的行集互斥且并集 = 本表 10 行**（**V · 子项 / 当前缺口 / 承接方 / 撤销触发条件** 四项**逐项语义一致**）⇒ ⚠️ **口径（2026-12-28 修正）**：明细表的**「闭合证据落点」列允许**写「**待该承接方 P0 时由 change AC 具名承接（编号待 P0 后回填）**」⇒ ⇒ **不要求逐字逐列相同**；但**不得**出现「指向承接方某个并不存在的 AC」的**悬空引用** ⇒ 本表 `V4 · ②③⑥` 行的落点已按此改为「待 P0 后回填」。
- [ ] **G4-3** **本表每一行**在其**对应承接方**的 **A9** 落地时**同批**撤销**该行**限定（**9 行** → `ch-riscv-full-soc-2026-12` A9 · **1 行**（V5）→ `ch-riscv-soc-multiprotocol-2026-12` A9）⇒ ADR-099 不留「限定期已过期但未撤销」的悬空 ⇒ ⇒ **撤销是按行的 · 不得由一家代另一家撤销**。 ⇒ 分期延后：ch-riscv-full-soc-2026-12 / ch-riscv-soc-multiprotocol-2026-12（两家的 A9 落地时同批逐行撤销本限定）
- [x] **G9-1** **SoC s0/s1/s2 窗口三元组**（base+size 组）在 `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h` 内**唯一定义**；`include/ch-dev/**` 与 `include/cpu/**` 内**不得新增/定义**指向该三元组或引用 `ChRiscvSocWinMap` 的同名映射表。
      ⚠️ **口径澄清**：**语义域不同的既有 TCM 常量不在此列** —— 如 `include/cpu/riscv/rv32i_mem_map.h` 的 `kItcm{0x80000000ull, …}`（旧线 I-TCM · base 与 s0 **同值**但语义域不同）与 `kDtcm`（旧线 D-TCM）⇒ ⇒ 本条**不**断言「`include/cpu/**` 内无同值常量」。
- [x] **G10-1** `address-map-sites.tsv` 头部盲区台账含 3 个窗口 base 的具名条目（文件:行号 + 期望值 + 守护来源）；tohost 以 `kind=derived` **进数据行**且 P1 + P1-b 闭合。 ⇒ **已满足（2026-12-28 实测 · 承接方 `interconnect-address-map-sites-registration-2026-12` 已归档 · AC-1..AC-10 全 pass）**：① **头部台账 3 条具名条目** = `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h:14` = `0x8000_0000`（s0 片上 RAM）/ `:15` = `0x1000_0000`（s1 片上 MMIO）/ `:16` = `0x4000_0000`（s2 对外扩展窗口）⇒ 含**取值依据**（ADR-099 D1 三窗口表）与**守护来源**（既有 SoC 端到端 / 窗口几何判据）⇒ ⚠️ 如实登记「**已登记 ≠ 已被机器守住**」（P2′ 不覆盖裸字面量）；② **tohost 数据行** = `derived | examples/ch-riscv-soc-common/ch_riscv_soc_core.h | kToHostAddr | 0x80010000 | ch::ch_cpu::kToHostAddr`（按 tab 切分逐列核对）⇒ **P1 + P1-b 闭合**（`verify_address_map_single_truth.sh --self-test` 的 M5「改定义值 ⇒ P1/P1-b 双红」投毒夹具为证）。

---

## dated addendum（2027-01-01 · ADR-106 · ch-dev 组件范围扩展至 6 个外设 IP）

> **来源**：ADR-106（`docs/adr/ADR-106-ch-dev-peripheral-ip.md`）· **Amends ①（含实质变更：范围扩展）**
> **生效状态**：已生效（2027-01-01 · 用户签批 ADR-106 转 Accepted）。

- **D4 的 `ch-dev` 库组件范围**在后续 ADR-106 批次扩展：增 **6 个外设 IP**（`ChGpio` / `ChUart` / `ChTimer` / `ChPwm` / `ChI2c` / `ChSpi`，落 `include/ch-dev/peripherals/`）+ **1 个共享 canonical 从端骨架**（库内共享头，**非 Component**）。
- **D4「首期交付 2 个组件」作为首期历史交付事实不改写**；既有 2 组件（`ChMemMappedRamSlave` + `ChMemMappedRegBlock`）**公开契约不变**（`ChMemMappedRegBlock` 内部委托共享骨架按 ADR-106 D4 口径，公开模板签名/端口/观测行为不变）。
- **D4 的其余条款逐字不变**：通用性原则（不含 SoC 专属语义）· 依赖方向（禁 `cpu/` `ch-cpu/` `ch-cache/` `axi4/` `interconnect/proto/` `interconnect.h`，反向同守）· 事务契约（单 outstanding / 反压保持 / 错误分层 / 禁低位截断别名）· 编译期守卫 token · 只支持单拍全字与 `DW==32 && SW==4` · `RegSpec` 策略模型。
- **D7 中适用于新组件的条款继续有效**（ADR-106 V7 清单为其增量展开，非豁免清单）。
- **不含**对 D1/D2/D3/D5/D6/D7 的其他改动。


---

## dated addendum（2027-01-01 · ADR-107 · ch-dev 增双面设备 DMA 并扩展库定位）

> **来源**：ADR-107（`docs/adr/ADR-107-dma-successor-ip.md`）· **Amends ①（含实质变更：范围 + 定位）**
> **生效状态**：已生效（2027-01-01 · 用户签批 ADR-107 转 Accepted）。

- **D4 的 `ch-dev` 范围**经 ADR-107 再扩展：增 **1 个双面设备 IP** `ChDma`（`include/ch-dev/peripherals/ch_dma.h`：MMIO 从口 `up` + 主端数据面 `down` + 寄存器归本体）。
- **D4 的库定位措辞**由「片上**从端**设备库」扩为「**片上设备库**（从端设备 + 双面设备）」。
- **事务契约按端口侧分述**：`up` 作为从端继续受 D4 从端事务契约约束（读写合计单 outstanding / 反压保持 / 错误分层 / 禁低位截断别名 / 单拍全字与 `DW==32 && SW==4`）；`down` 为主端数据面，其契约由 ADR-107 D4 规定（不受从端 `wr_obs_*`/`direct_*` 等条款约束）。
- **`RegSpec` 策略模型**在 `ChMemMappedRegBlock` 不变；外设（含 `ChDma`）寄存器语义手写接入共享骨架、**不扩 `RegSpec` DSL**。
- **其余条款逐字不变**：通用性原则（不含 SoC 专属语义）· 依赖方向（禁 `cpu/` `ch-cpu/` `ch-cache/` `axi4/` `interconnect/proto/` `interconnect.h`，反向同守）· 编译期守卫 token。
- **D7 中适用于新组件的条款继续有效**（ADR-106 / ADR-107 的 V 清单为其增量展开，非豁免清单）。
- **不含**对 D1/D2/D3/D5/D6/D7 的其他改动。
