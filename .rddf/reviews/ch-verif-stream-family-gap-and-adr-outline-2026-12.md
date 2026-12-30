# ch-verif 覆盖面缺口清单 + 候选 ADR 提纲（给 architect 裁决）—— **材料 · 非决策记录**

- **日期**：2026-12-30
- **作者角色**：builder（只读调研；**未修改**任何 ADR / 架构文档 / openspec / 库代码）
- **触发**：用户 2026-12-30 提问「能否用流量发生器构建**所有** ch-* Stream/Flow 接口逻辑模块的测试或示例」⇒ 结论 = **部分可以**（见 §1）⇒ 用户选定路径 **A（先出缺口清单 + 候选 ADR 提纲，决策面定下后再补 ch-cache/ch-dev 完整示例）**
- **状态**：**待 architect 落稿 ADR-105**（本文件不是 ADR，不记录任何已决事项；§2 的每个 D 项都是**待裁决候选**，不是结论 —— §0 记录**用户已裁决的两项范围问题**与**oracle 修正版**，其余仍待 architect 落稿）
- **与 ADR-104 的关系**：ADR-104（Accepted）首版**显式把「协议层驱动器」划入 Out of Scope**（`.rddf/improvements/ch-verif-traffic-library-2026-12.md` 的「不在本稿范围」段）⇒ 本文件是**该 Out of Scope 的兑现路径**，不改 ADR-104 的任何决策（UQ-2 已裁决：**只做** :24 裁决④的**实质修订** + :86-101 角色面 + :136 后续项口径，**不关闭** §6② / §6③）

## 0. 用户裁决记录（2026-12-30）+ oracle 修正版采纳状态

### 0.1 用户裁决（两项范围问题）

| # | 裁决问题 | 用户裁决 | 对本文件的直接影响 |
|---|---|---|---|
| **UQ-1** | 覆盖面是否收窄为「协议/边界流面」（排除 Flow 与级间 stage 流口）？ | ✅ **批准排除** | D-A 取 **A1**（顶层 IO 面）；D-D 取 **D1**（Flow 显式出范围 + 写**重开触发条件**）；ch-cpu 内部 stage 面**不属覆盖面**（§1.2 末段口径不变） |
| **UQ-2** | 是否修订 ADR-104 :24 裁决④「只做 canonical 层」，把**非 canonical 裸 ready/valid 流面** + **CPU-profile 打包流面**纳入 ch-verif 通用流角色；同时确认 §6② / §6③ 仍留后续？ | ✅ **批准扩展 + §6②§6③不关闭** | D-F 取 **F1**（新立 ADR-105 · **Amends** ADR-104 :24 / :86-101 / :136）；§6②（AXI4-Lite 协议驱动器）与 §6③（随机化）**明确不关闭**、仍为后续项 |

### 0.2 oracle 修正版采纳状态（material 审稿 · `判定: REJECT` ⇒ 修正后 APPROVE）

> oracle 已对本文件跑过一轮（审查域：**其他审查**；四节 + 判定行）。结论 = **REJECT**：材料原样落 ADR-105 不可行；按下列修正后转 APPROVE。**D-A…D-G 全部需修正**，逐条处置见 §2 各节末「★ oracle 修正」行与 §3.6 的 V# 修订。

| # | oracle 修正点 | 处置落点 |
|---|---|---|
| **D-A** | 覆盖面须**闭合为四元组清单**（器件 × 面族 × 角色 × 判据载体）⇒ 「所有 ch-*」不可作为判据 | §2 D-A 增四元组清单（含 `ChCpuMemBridge` 的 **CPU 侧 `a_in` / `r_out` / `dw_in`**） |
| **D-B** | 落点 = **泛型单通道 Producer/Consumer + traits 注入**；**白名单不变**；**禁** `ch_stream/**` 与 `bundle/**` 依赖；跨通道配对与 pack/unpack **归测试侧注入** | §2 D-B 修正版 |
| **D-C** | 期望 = **并列流记分板**（不改既有 `Scoreboard` / `Scenario`）；不变量含 **payload 值守恒** + **反压保持**；`@observe:` 形参收 `ch_out` 类型 | §2 D-C 修正版 |
| **D-D** | Flow 排除需**写重开触发条件**（不能只写「不做」） | §2 D-D 修正版 |
| **D-E** | 库**不读** `select`；**stall 脚本禁改 `select`**；路由正确性靠**同拍脚本变量断言**（不靠仿真回读） | §2 D-E 修正版 |
| **D-F** | **Amends 落点须写死**：ADR-104 正文 :24 / :86-101 / :136；**显式不关闭** §6②§6③、**不迁移存量** | §2 D-F 修正版 + §3.3 D5 |
| **D-G** | 扫描面须扩为**并集** + `--self-test` 投毒；**「命名强制」单独无承重件**（命名不合约定 ⇒ 静默漏检） | §2 D-G 修正版（并集方案写死） |

---

## 1. 一句话结论 + 覆盖事实基线

**结论**：现有流量发生器**只覆盖 canonical MemMapped 面**（编译期面类型绑定，非配置项）⇒ ch-* 模块里 **ch-dev / ch-cache / ch-cpu-bridge 已被覆盖**，**ch-cpu 核的 I/D 腿与 ch-stream mux 未被覆盖**；**Flow 族是伪缺口**（无 ready ⇒ 无握手语义，且 ch-* 空间零使用）。

### 1.1 现有流量库的覆盖面（实测）

| 角色 | 绑定的面（编译期写死） | 出处 |
|---|---|---|
| `MemMappedDriver` | `canonical::MemMappedMasterPorts<AW,IDW,DW,SW>` | `include/ch-verif/ch_verif_mem_mapped.h:264` |
| `MemMappedResponder` | `canonical::MemMappedSlavePorts<AW,IDW,DW,SW>` | `include/ch-verif/ch_verif_mem_mapped.h:495` |

误绑走 `static_assert` ⇒ **编译期失败**（`ch_verif_mem_mapped.h:277-281`；负例 `tests/compile_fail/ch_verif_bind_wrong_ports.cpp`）⇒ **非 MemMapped 面无法通过配置接入**，只能新增角色类。

### 1.2 ch-* 组件面族清点（`__io` 全量清点）

| ch-* 模块 | 顶层接口面 | 面族 | 流量库现状 | 出处 |
|---|---|---|---|---|
| `ch-dev` `ChMemMappedRamSlave` | `up` = `MemMappedMasterPorts` | canonical MemMapped | ✅ Driver 已用 | `include/ch-dev/ch_mem_mapped_ram_slave.h:88` |
| `ch-dev` `ChMemMappedRegBlock` | `up` = `MemMappedMasterPorts` | canonical MemMapped | ✅ Driver 已用 | `include/ch-dev/ch_mem_mapped_reg_block.h:78` |
| `ch-cache` `ChStreamDCache` / `ChStreamICache` | `up` = MasterPorts + `down` = SlavePorts（**双边**） | canonical MemMapped | ✅ 同实例 Driver(up)+Responder(down) | `include/ch-cache/ch_stream_d_cache.h:97,99` |
| `ch-cpu` `ChCpuMemBridge` | `fabric` = `MemMappedSlavePorts` + `a_in`/`r_out`/`dw_in` = CPU-profile 流面 | 混合 | ⚠️ 仅 canonical 侧（Responder 已用） | `include/ch-cpu/core/mem_bridge.h:78` |
| `ch-cpu` `ChCpuCoreT`（I/D 腿） | `i_a`/`i_r`/`d_a`/`d_dw`/`d_r` = 扁平流面（payload `ch_uint<W>` + valid + ready） | **CPU-profile（PacketChannel 打包）** | ❌ | `include/ch-cpu/core/pipeline_core.h:39-44` · `include/ch-cpu/core/stream_ports.h:21-38` |
| `ch-stream` `ChStreamMux<N,T>` | `in{i}_payload/valid/ready` + `select` + `out_*` | **裸 valid/ready** | ❌ | `include/ch-stream/ch_stream_mux.h:55-60,188` |
| `ch-verif`（本库自身） | — | — | 非硬件，无接口面 | `include/ch-verif/AGENTS.md:11-12` |

**其余 ch-cpu 组件**（`core/{fetch_unit,data_unit,hazard_unit,pc_reg,regfile,stages}.h` + `riscv/{rv32i_alu,rv32i_csr,rv32i_decoder,rv32i_exception,rv32i_compat}.h`）= **级间/内部面**（stage payload 传递），不是顶层 IO 面 ⇒ **不属流量发生器覆盖面**（见 §2 D-A 口径）。

### 1.3 缺口清单（每条含判定 + 归类）

| # | 缺口 | 事实 | 判定 | 归类 |
|---|---|---|---|---|
| **G0** | canonical MemMapped 面 | 已覆盖 4 类具名 DUT（RAM / RegBlock / cache / bridge）+ SoC 级场景 | ✅ 已闭合 | — |
| **G1** | **ch-cpu 核 I/D 腿**（CPU-profile 流面） | 面 = 扁平 `(payload ch_uint<W>, valid, ready)`；payload = `canonical::PacketChannelPayload<ChCpuAddrFields,…>`（`include/ch-cpu/core/channel_profile.h:88-96`）；现状靠**手写 pack/unpack 适配**（`examples/ch-riscv-mini/ch_riscv_mini_top.h:71,91,99,105,113`） | ❌ 未覆盖 | **协议族缺口**（唯一真缺口） |
| **G2** | **ch-stream mux**（裸 valid/ready + `select`） | 面 = `in{i}_payload/valid/ready` + `select` + `out_payload/valid/ready`；判据在 `tests/test_ch_stream_mux.cpp`（双后端 · 手推期望） | ❌ 未覆盖 | **协议族缺口 + 控制面语义缺口**（`select` 是业务选路，非流量） |
| **G3** | **Flow 族** | `ch_flow` **无 ready** ⇒ 不承载反压（`include/bundle/flow_bundle.h:19`）；ch-* 空间**零使用**（仅 `include/chlib/stream.h` + `include/bundle/fragment.h`） | ⚠️ **伪缺口** | **建议显式划出范围**（见 D-D） |
| **G4** | **canonical StreamLink / PacketChannel 族本身** | canonical 三族 = MemMapped（D2a）/ StreamLink（D2b）/ PacketChannel（D2c）；StreamLink 目前仅 `interconnect/proto/axi4_stream` 用（`include/interconnect/proto/axi4_stream/axi4_stream_adapter.h:13`）；PacketChannel 被 chi / tilelink_c / pilot_noc / noc 用（`include/interconnect/proto/chi/chi_ports.h:15` 等） | ⚠️ **未决**（做通用族还是做 ch-cpu 专用） | **ADR 核心取舍**（D-B） |
| **G5** | **期望 / 参考模型** | `Scoreboard` **与 MemMapped 强耦合**（用 `MemMappedReadResult` / `MemMappedWrBeatSpec` / `MemMappedResp`，`include/ch-verif/ch_verif_scenario.h:30-120`）；流族期望多为**协议不变量**（不丢/不重/有序/反压保持）而非数据值比对 | ❌ 未覆盖 | **期望模型缺口**（成本大头，ADR-104 增量 2） |
| **G6** | **ch-cache / ch-dev 的完整示例**（交付面，非库缺口） | ch-cache：判据在 `tests/test_ch_verif_responder.cpp:39,467` + `tests/test_ch_cache.cpp`，**无 examples 级完整场景**；ch-dev：SoC 级场景有（`examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp`），**无每器件独立示例** | ⚠️ 交付面缺口 | **与 ADR 解耦 ⇒ 可并行**（§4） |

### 1.4 三条硬约束（决定「不能一条流打通所有」）

1. **编译期面绑定**（§1.1）⇒ 非 MemMapped 面绑不上，**不是加参数**能解决的。
2. **依赖白名单**：`include/ch-verif/**` 只准依赖 `interconnect/canonical/**` · `interconnect/window_desc.h` · `core/**` · `utils/**` · `ch-verif/**` · `simulator.h`；**禁** `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `interconnect/{core,proto,fabric}/**` · `noc/**`（`include/ch-verif/AGENTS.md:31-36`；机判：`scripts/verify_ch_verif_no_forbidden_dep.sh` 判据 C1）⇒ **CPU-profile 角色类不能直接放进 ch-verif**。
3. **期望纪律**（不可违反）：期望来源限 `hand-derived` / `preloaded-pattern` / `protocol-invariant`；每个测试块 MUST 含 `// @expect-source:` + `// @observe:`；期望变量右值 MUST NOT 含 `get_port_value(`（`include/ch-verif/AGENTS.md:50-53`；机判：`scripts/verify_ch_verif_oracle_whitelist.sh:134,137`）⇒ **流族的"期望"只能是协议不变量或预装载图案，不能是抄回来的仿真值**。

---

## 2. 决策面（**待裁决** · 每项 ≥3 候选 + 建议 + 可点数判据）

### D-A · 覆盖面口径：哪些组件算「流量发生器该覆盖的接口模块」？

| 选项 | 口径 | 后果 | 判据（可点数） |
|---|---|---|---|
| **A1（建议）** | **顶层 IO 面**（有 `ch_in/ch_out` 端口面的 ch-* 组件）：canonical MemMapped + CPU-profile 流面 + 裸 valid/ready 流面 | 覆盖 ch-dev / ch-cache / ch-cpu 核 / ch-stream mux；**排除** ch-cpu 内部 stage 面 | 覆盖面 = §1.2 表的 6 行（ch-verif 自身除外） |
| A2 | 仅 **canonical 三族**（MemMapped / StreamLink / PacketChannel） | 覆盖面收窄到 ch-dev / ch-cache / bridge；**ch-cpu 核与 ch-stream mux 出局**（但它们是 ch-* 主力模块 ⇒ 与用户诉求冲突） | 覆盖面 = §1.2 中面族 ∈ canonical 的 3 行 |
| A3 | 全部 ch-* 组件（含级间 stage 面） | 覆盖最广但**成本失控**（stage 面 payload 是内部实现细节，非协议） | 覆盖面 = §1.2 + ch-cpu 内部 11 个 `__io` |

**建议 A1**（与用户诉求「所有 ch-* 接口模块」最贴近，且把"内部 stage 面"这一无意义的边界切掉）。

**★ oracle 修正（D-A）**：覆盖面**不可**用「所有 ch-*」表述 ⇒ 必须**闭合为四元组清单**（器件 × 面族 × 角色 × 判据载体），否则「覆盖」不可点数。**本 ADR 的覆盖面 = 下表逐行**（不多不少）：

| # | 器件 | 面族 | 流族角色 | 判据载体 |
|---|---|---|---|---|
| 1 | `ch-dev::ChMemMappedRamSlave` | canonical MemMapped | `MemMappedDriver`（`up`） | `examples/ch-dev/tests/test_ch_verif_dev_scenario.cpp` |
| 2 | `ch-dev::ChMemMappedRegBlock` | canonical MemMapped | `MemMappedDriver`（`up`） | 同上 |
| 3 | `ch-cache::ChStreamDCache` | canonical MemMapped（双边） | `MemMappedDriver`（`up`）+ `MemMappedResponder`（`down`）**同实例** | `examples/ch-cache/tests/test_ch_verif_cache_scenario.cpp` |
| 4 | `ch-cpu::ChCpuMemBridge` | canonical MemMapped | `MemMappedResponder`（`fabric`） | `tests/test_ch_verif_responder.cpp`（存量） |
| 5 | `ch-cpu::ChCpuMemBridge` | **CPU-profile 流面** | 流族 `Consumer`（`a_in`）+ `Producer`（`r_out`）+ `Consumer`（`dw_in`） | `examples/ch-cache/tests/...` 之外的**流族判据用例**（`tests/test_ch_verif_stream_*.cpp`） |
| 6 | `ch-cpu::ChCpuCoreT`（I/D 腿） | **CPU-profile 流面**（打包 payload） | 流族 `Consumer`（`i_a` / `d_a` / `d_dw`）+ `Producer`（`i_r` / `d_r`） | 同上 |
| 7 | `ch-stream::ChStreamMux` | **裸 ready/valid** | 流族 `Producer`（`in{i}_*`）+ `Consumer`（`out_*`） | 同上 |
| 8 | `ch-cpu` 内部 stage 面（`fetch_unit` / `data_unit` / `hazard_unit` / … 共 11 个 `__io`） | — | **不覆盖**（内部实现面，非协议面） | — |
| 9 | `ch-flow` 族（`include/bundle/flow_bundle.h`） | — | **不覆盖**（无 ready ⇒ 无握手语义；ch-* 空间零使用） | — |

> 判据可点数 = **覆盖面 = 7 行**（行 1–7）；行 8/9 是**显式排除**（排除项也须计数，否则「排除」不可核）。

### D-B · 落点与通用性：流族角色类做在哪儿、泛到什么程度？

| 选项 | 形态 | 满足 D-A1 覆盖 | 违反的约束 | 判据 |
|---|---|---|---|---|
| **B1（建议）** | ch-verif 内**泛型流族内核** + **面语义 traits 由调用点注入**（traits 不引用 ch-cpu ⇒ 不碰白名单） | ✅ ch-cpu 核 + ch-stream mux | 无（traits 由调用点提供 ⇒ ch-verif 依赖面不变） | ch-verif 的 `#include` 白名单命中集 **逐字不变**（护栏 C1 仍绿） |
| B2 | CPU-profile 角色类放 `include/ch-cpu/`（库侧）或 `tests/`（测试侧） | ✅ 但**不可跨库复用**（ch-stream 用不上） | 不违反白名单（不是 ch-verif） | 复用性判据 = 至少 2 个不同库消费同一角色类 |
| B3 | 把 `ch-cpu/**` 加进 ch-verif 白名单 | ✅ 最省事 | **违反 ADR-104 依赖纪律**（验证库不得依赖硬件子系统） ⇒ 需改 ADR-104 | 护栏 C1 白名单**扩容** = 判据变更 ⇒ 须重审 ADR-104 |

**建议 B1**（唯一既覆盖 D-A1 全域、又不改 ADR-104 依赖纪律的形态）。**B3 需明确否决**（否则会有人走捷径）。

**★ oracle 修正（D-B）**：B1 的「泛型流族内核」形态须**写死**到可实现级别，否则落 ADR 时会在「泛到什么程度」上二次扯皮：

- **单通道 Producer / Consumer**：内核只处理**一个方向的一个通道**（payload 宽度 `W` + `valid` + `ready`）⇒ **不做**多通道聚合、不做总线仲裁、不做乱序重排。
- **traits 由调用点注入**：payload 的**编解码**（CPU-profile 的 pack/unpack）与**面语义**（`ch-cpu` 的 `PacketChannelPayload` 字段布局）**不在库内** ⇒ 由调用点提供 traits（静态函数或函子）⇒ **库内不出现 `ch-cpu` / `ch-cpu` 的任何符号**。
- **白名单逐字不变**：`include/ch-verif/**` 的依赖白名单**不得新增**任何条目（含 `ch-cpu/**` / `ch-cache/**` / `ch-dev/**`）⇒ 护栏 C1 命中集**逐字不变**。
- **禁 `ch_stream/**` 与 `bundle/**`**：流族内核**不得** include `include/ch-stream/**` 或 `include/bundle/**`（`ch_stream` 模板类把 `ch_stream<T>` 绑进签名 ⇒ 会把「硬件节点类型」漏进验证库公开面；`bundle/**` 同理）⇒ 判据 = **grep 判据**：`include/ch-verif/**` 剥注释后无 `ch_stream` / `bundle/` 字样（新增判据 ④）。
- **跨通道配对与 pack/unpack 归测试侧**：多通道场景（如 CPU 核的 `i_a`/`d_a` 并存）、以及 payload 的 pack/unpack **接线**（`examples/ch-riscv-mini/ch_riscv_mini_top.h:71,91,99,105,113` 的手写适配）**仍留在测试侧 / 设计头** ⇒ 流族内核**不替代**它（见 §3.5 修订）。

### D-C · 期望模型：流族怎么判「对」？

| 选项 | 形态 | 判据来源 | 成本 | 与既有纪律的关系 |
|---|---|---|---|---|
| **C1（建议）** | **协议不变量记分板**（不复用数据比对）：按 (BFM × 方向) FIFO，逐笔断言「不丢 / 不重 / 有序 / 反压下保持」；`Scoreboard` 结构泛化（把 MemMapped 专用类型抽成模板参数） | `protocol-invariant` | 中（需泛化 `Scoreboard`） | ✅ 合规（不变量是既有白名单三类之一） |
| C2 | 数据值比对（流族也存影子缓冲，逐拍比对 payload） | `preloaded-pattern` | 高（宽度/打包差异 ⇒ 逐字段对齐易错） | ⚠️ 易滑向「抄仿真输出」⇒ 须严守 `@expect-source` 标注 |
| C3 | 只做**激励**不做**判据**（流族仅当"能打进去"的工具，期望仍手写） | 混合 | 低 | ⚠️ 违背 ADR-104 增量 2（「缺的不是打进去而是读回来有人判」） |

**建议 C1**；**C2 需在 ADR 里显式标注"期望值必须来自预装载/手推，不得由仿真采样回填"**。

**★ oracle 修正（D-C）**：C1 的「泛化 `Scoreboard`」是**错误方向** ⇒ 改为**并列的流族记分板**（**不改**既有 `Scoreboard` / `Scenario` 的结构与语义）：

| 项 | 修正后口径 |
|---|---|
| 结构关系 | **并列**：`ch_verif_scenario.h` 的 `Scoreboard`（MemMapped 专用类型）**不动**；新增**独立**的流族记分板（`StreamScoreboard` 形态），**不**把 MemMapped 专用类型抽成模板参数 |
| 不变量集（**可点数**） | ① **不丢**（发出数 == 收到数，按方向）② **不重**（payload 序列无重复项，按通道指纹）③ **有序**（FIFO 出队序 == 入队序）④ **反压保持**（`ready==0` 期间 `valid` 与 payload **保持不变**，逐拍比对）⑤ **payload 值守恒**（流族内核只在**注入点**改 payload ⇒ 记分板两端的 payload **逐拍相等**） |
| `@observe:` 形参 | **收 `ch_out` 类型**（观测点必须是 DUT **输出**侧 ⇒ 与 ADR-104 D4 观测点白名单一致）⇒ 护栏判据 ① 的标记解析须校验观测名可解析为 `ch_out` 端口（否则标注形同虚设） |
| 期望来源 | 限 `protocol-invariant`（不变量）/ `preloaded-pattern`（CPU-profile 打包图案）/ `hand-derived`（手推期望）—— 三者皆在既有白名单内 |

### D-D · Flow 族处置（G3）

| 选项 | 处置 | 判据 |
|---|---|---|
| **D1（建议）** | **显式划出范围**：Flow 无 ready ⇒ 无握手/反压语义 ⇒ 不做 Flow 角色类；若将来需要"顺序推流 + 计数"，属**协议不变量断言**，不是 BFM | ADR 范围段写明"Flow 不在覆盖面内 + 理由" |
| D2 | 定义"无 ready 流"角色类（推 + 计数） | 需先有消费方（ch-* 空间当前零使用 ⇒ **无需求证据**） |
| D3 | 保持沉默（不写进 ADR） | ⚠️ 用户明确问到 Flow ⇒ 沉默 = 决策面留白 |

**建议 D1**（显式写"不做什么 + 为什么"，避免下次又被问同一问题）。

**★ oracle 修正（D-D）**：排除必须**写重开触发条件**（否则 = 决策面留白，等于 D3）⇒ ADR 须含：「**Flow 重开触发条件** = ① `ch-*` 空间出现**至少 1 个**消费方（`ch_flow` 出现在 `include/ch-*/**`）**且** ② 该消费方需要**跨拍计数/顺序断言** ⇒ 二者同时成立才重开本项」。

### D-E · ch-stream mux 的 `select` 控制面（G2）

| 选项 | 处置 | 判据 |
|---|---|---|
| **E1（建议）** | 流量库只覆盖 `in{i}_*` / `out_*` 的**数据面**；`select` 由**测试侧业务脚本**给定（与 ADR-104 把业务真值表放测试侧一致） | ADR 写明"控制面归测试侧" |
| E2 | 流量库也生成 `select`（需要选路策略 ⇒ 引入业务语义 ⇒ 违反"库内无业务语义"） | ❌ 与 `include/ch-verif/AGENTS.md:38-40` 冲突 |
| E3 | ch-stream mux 完全不纳入（退回 D-A2 口径） | 与 D-A1 冲突 |

**建议 E1**。

**★ oracle 修正（D-E）**：E1 只说「`select` 由测试侧给定」不够 —— 须钉死三件事，否则实现期会出现「库读了 `select`」或「stall 脚本顺手改了 `select`」的偷懒实现：

| 项 | 修正后口径 |
|---|---|
| 库**不读** `select` | 流族内核**不得**读 `ChStreamMux::select`（`include/ch-stream/ch_stream_mux.h:188`）⇒ 判据 = **grep 判据**：`include/ch-verif/**` 剥注释后无 `select` 标识符绑定（只允许作为**传给脚本的变量名**出现，不入内核签名） |
| **stall 脚本禁改 `select`** | 反压脚本（`ready` 每 N 拍拉 1）**只能改 `ready` / `valid`** ⇒ **禁**改 `select` 与 `payload`（改 payload 即破坏 payload 值守恒）⇒ 判据 = **可 grep 的脚本形态**：脚本体**只允许**出现 `set_input_value(<ready/valid 端口>, …)` |
| 路由正确性靠**同拍脚本变量断言** | 「哪一路被选中」= **测试侧脚本变量**（脚本按业务真值表算出期望的 `out_payload` / 期望的路由），**断言在同拍内比对脚本变量与 DUT 输出端口** ⇒ 期望值**不得**由仿真采样回填（禁 training）⇒ **禁**的是「用 `get_port_value` 读**BFM 自驱的 `ch_in`** 生成期望」；**读 DUT `ch_out` 观测正是经 `get_port_value` 完成**（ADR-104 D4 的真实禁令）⇒ 这里期望来自**业务真值表**（纯 C++ 函数，不持 `Simulator&`），观测来自 DUT 输出 ⇒ 合 ADR-104 D4 |

### D-F · 与 ADR-104 的法律关系

| 选项 | 处置 |
|---|---|
| **F1（建议）** | **新立 ADR**（如 ADR-105「流族流量发生器与面语义 traits」），**Amends** ADR-104 的 Out of Scope 段（把"协议层驱动器后补"改为兑现路径），**不动** ADR-104 已签批的决策内容 |
| F2 | 在 ADR-104 里加 dated addendum（可省一个 ADR，但 ADR-104 正文体量与「决策文档不塞流水」原则相冲） |
| F3 | 独立 change 直接改库（无 ADR）⇒ ❌ 违反"库族扩展需先立决策"的既有流程（ADR-104 增量 3） |

**建议 F1**。

**★ oracle 修正（D-F）**：Amends 落点必须**写死到行**（否则实施方会找不到该改哪里），且须写明**不关闭**哪些后续项：

| Amends # | 落点（ADR-104 正文） | 修订内容 |
|---|---|---|
| ① | `:24`（**用户裁决记录** ④「**只做 canonical 层**」） | 该条改为「首版**只做 canonical 层**；**流族面（裸 ready/valid + CPU-profile 打包）由 ADR-105 扩展**」⇒ **实质修订**（裁决④的字面结论被改） |
| ② | `:86-101`（§2.2 **D2 形态与角色绑定**：角色↔端口束表 + 三件套 + 绑定三硬规则） | 表**增行**：流族角色（泛型单通道 `Producer` / `Consumer` + **调用点注入 traits**）⇒ 绑定的**不是** canonical 端口束而是**面 traits**；**绑定三硬规则沿用**（`num_srcs()==0` + node id 在 `data_map()` + `throw std::logic_error`）；**面外输入**（`rst_n`）仍归场景 harness |
| ③ | `:136`（§2.6 末条「协议层驱动器、随机化、覆盖率闭环机制 ⇒ 见 §6 后续项」） | **显式写明**：本 ADR-105 **不关闭** §6②（协议层驱动器 / AXI4-Lite）与 §6③（随机化）⇒ 二者仍为后续项 |
| ④ | §6② / §6③ 本身 | **不修改**（保持「后补」状态）⇒ ADR-105 的 Verification **不得**含「AXI4-Lite 驱动器已实现」类判据 |

> **存量迁移**：ADR-105 **不迁移**存量测试（`tests/test_ch_dev.cpp` / `test_ch_cache.cpp` / `tests/test_ch_verif_*.cpp` 一律不动）⇒ 与 ADR-104 §6④ 同口径（迁移会动 parity 锚点，须单独全量重建验证）。

### D-G · 护栏 / 登记面成本（必须一并裁决，否则实施期会踩）

| 面 | 现状 | 扩展后是否需要改 | 备注 |
|---|---|---|---|
| 依赖白名单护栏 `verify_ch_verif_no_forbidden_dep.sh` | C1 正向白名单 | **B1 下：不变**（traits 在调用点） | 变更则需重审 |
| 期望白名单护栏 `verify_ch_verif_oracle_whitelist.sh` | 扫 `tests/test_ch_verif_*.cpp` + `examples/**/tests/test_ch_verif_*.cpp`（`:134,137`） | **需扩面**：若新增的 examples 文件**不叫** `test_ch_verif_*.cpp` ⇒ 逃出护栏扫描面 | 裁决：**命名强制** or **扩正则**（二选一，防"新增即漏"） |
| `example-only-headers.tsv` | `ch_verif.h` 已登记 1 条 | 若新增流族聚合头 ⇒ **再登记 1 条** | `EXPECTED` 数 +1 |
| `include/AGENTS.md` 库族分类表 | `ch-verif/**` 已在表内 | 行内补"新增流族角色类"描述（**不改分类**） | 属治理面 ⇒ 需 architect 写 |
| 根 `AGENTS.md` 五个计数锚点 | `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*`（2 个）/ `EXAMPLES_TEST_SOURCES` | 新增测试 ⇒ **逐个刷新**（5 个锚点全在同一文件 ⇒ **只原地改数字**，受 `verify_agents_size.sh` 上限约束） | 合并顺序（两 change 并行时） |

**★ oracle 修正（D-G）**：「命名强制」**单独没有承重件** —— 新文件命名不合约定 ⇒ **静默逃出扫描面** ⇒ 护栏恒绿 ⇒ 必须把扫描面**扩为并集**并让护栏**自证**覆盖：

| 项 | 修正后口径 |
|---|---|
| 扫描面并集（**护栏实际扫描的集合**） | ① `tests/test_ch_verif_*.cpp`（存量）② `examples/**/tests/test_ch_verif_*.cpp`（存量 + 新增场景测试）③ **`examples/**/tests/test_*_scenario.cpp`**（新命名族 ⇒ 新 examples 场景测试**统一** `test_<lib>_scenario.cpp`） |
| 命名强制（**约定层**） | examples 下的场景测试**必须**落在 ② ∪ ③ ⇒ 命名 `test_ch_verif_dev_scenario.cpp`（含 `ch_verif`）或 `test_dev_scenario.cpp`（`_scenario` 族）**二者皆可** |
| **反向判据（机器判，防"新增即漏"）** | 护栏扫 `examples/**/tests/*.cpp`（**全量**）⇒ 若某文件含 Catch2 用例宏（`TEST_CASE(` / `TEST_CASE_METHOD(` / `DUAL_BACKEND_TEST_PAIR(` / `DUAL_BACKEND_TEST(`）**且**不在 ②∪③ 之内 ⇒ **报红**（"命名逃逸"）⇒ 「命名不合约定」从**静默漏检**变为**必红** |
| `--self-test` 投毒 | 至少 3 条：① 缺 `@expect-source:`（存量）② 缺 `@observe:`（存量）③ **新增命名逃逸负例**（`examples/x/tests/test_foo.cpp` 含用例宏但命名不在 ②∪③ ⇒ 必红）④ 还原复绿 |
| 依赖白名单护栏 | B1 下**不变**（traits 在调用点）⇒ C1 命中集**逐字不变** |
| `example-only-headers.tsv` | 若新增流族聚合头 ⇒ **再登记 1 条** + `EXPECTED` 数 +1（**按三态判定结果**登记：被聚合头引用的子头**不登记**） |
| `include/AGENTS.md` 库族分类表 | 行内补"新增流族角色类"描述（**不改分类**）⇒ 属治理面 ⇒ 需 architect 写 |
| 根 `AGENTS.md` 五个计数锚点 | `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / `EXAMPLES_TEST_SOURCES`（**5 个**）⇒ 逐个刷新，只原地改数字（`verify_agents_size.sh` 上限 **73,728 B**） |

---

## 3. 候选 ADR 提纲（骨架 · 供 architect 落稿）

> 标题候选：**ADR-105 · 流族测试流量发生器与面语义 traits（ch-verif 第二族）**
> 状态候选：Draft → Proposed（审完转）

### 3.1 元数据

| 字段 | 值（候选） |
|---|---|
| Status | Draft |
| Date | 2026-12-30 |
| Parent | ADR-104（**Amends** 其 Out of Scope「协议层驱动器后补」段） |
| 关联 change | 待 planner 立项（候选名 `ch-verif-stream-family-2026-12`） |
| 依赖 ADR | ADR-092（canonical 三族）· ADR-094（协议适配器）· ADR-097（ch-cpu 分层）· ADR-100（ch-stream）· ADR-104 |
| AC 映射 | 由 planner 立项后回填（change AC 编号 ↔ 本 ADR Verification 勾选项） |

### 3.2 背景与问题（要点）

1. 用户诉求：用一个流量发生器覆盖**所有** ch-* Stream/Flow 接口模块的测试/示例。
2. 事实：现有 `ch-verif` 覆盖面 = canonical MemMapped 面（编译期面绑定）⇒ ch-dev / ch-cache / ch-cpu-bridge 已覆盖；**ch-cpu 核 I/D 腿**与 **ch-stream mux** 未覆盖（G1/G2）。
3. 硬约束三条（§1.4）：编译期面绑定 · ch-verif 依赖白名单 · 期望纪律。
4. 问题陈述：**如何让同一套"流量发生器"内核复用到 canonical MemMapped 之外的面族，同时不把业务语义与硬件依赖带进验证库？**

### 3.3 决策（待裁决后写入 · 每条带 D 项映射）

- **D1**：覆盖面口径 = **顶层 IO 面**（D-A1 + oracle 修正的**四元组闭合清单** 7 行）⇒ 含 canonical MemMapped / CPU-profile 流面 / 裸 valid/ready 流面；排除级间 stage 面（11 个 `__io`）；Flow 显式出范围 + **写重开触发条件**（D-D1）。
- **D2**：落点 = ch-verif 内**泛型单通道 Producer/Consumer + 调用点注入 traits**（D-B1）⇒ 依赖白名单逐字不变、**禁** `ch_stream/**` 与 `bundle/**` 依赖；**显式否决**"扩白名单"路线（D-B3）。
- **D3**：期望模型 = **并列的流族记分板**（D-C1 修正版）⇒ **不改**既有 `Scoreboard` / `Scenario`；不变量 = 不丢 / 不重 / 有序 / 反压保持 / **payload 值守恒**（5 条，可点数）。
- **D4**：控制面（ch-stream `select`）= **测试侧业务脚本**（D-E1 修正版）⇒ 库内**不读** `select`；stall 脚本**禁**改 `select` / payload；路由正确性靠**同拍脚本变量断言**。
- **D5**：法律关系 = **新立 ADR + Amends ADR-104**（D-F1 修正版）⇒ 落点写死为 **:24 / :86-101 / :136**；**不关闭** §6②（AXI4-Lite 协议驱动器）与 §6③（随机化）；**不迁移存量测试**。
- **D6**：护栏扩面 = **扫描面并集 + 反向命名逃逸判据**（D-G 修正版）⇒ 命名强制仅作约定层，不作承重件。

### 3.4 选项对比表（候选 · ≥3 行）

| 方案 | 覆盖 D-A1 | 依赖纪律 | 复用性 | 成本 | 结论 |
|---|---|---|---|---|---|
| **S1 = D-B1（泛型核 + traits）** | ✅ 全域 | ✅ 白名单不变 | ✅ 跨库 | 中高 | **建议采纳** |
| S2 = D-B2（ch-cpu 侧专用） | ✅ 但 ch-stream 不可用 | ✅ | ❌ 单库 | 中 | 备选（若 traits 抽象成本过高） |
| S3 = D-B3（扩 ch-verif 白名单） | ✅ | ❌ 破 ADR-104 | ✅ | 低 | **否决**（破验证库纪律） |
| S4 = D-A2（只做 canonical 三族） | ❌ 出局 ch-cpu 核/ch-stream | ✅ | ✅ | 低 | 备选（若诉求收窄） |

### 3.5 后果 / 代价（要点）

**正面**：ch-cpu 核与 ch-stream mux 获得"业务场景级"激励能力（⚠️ **不替代**设计头里的 pack/unpack **接线** —— 那是 HDL 侧的连线，仍留在 `examples/ch-riscv-mini/ch_riscv_mini_top.h:71,91,99,105,113`；流族只提供 **C++ 侧的激励/记分板内核**）；ch-verif 成为**跨族**流量内核；interconnect proto 适配器（axi4_stream / chi / tilelink_c）未来可复用同一内核。
**负面**：~~`Scoreboard` 泛化 = 既有 MemMapped 判据用例需回归~~（**已作废** —— 修正版改为**并列**的流族记分板 `StreamScoreboard`，**不改**既有 `Scoreboard` / `Scenario` ⇒ 存量零回归）；traits 抽象 = **调试成本上升**（错误信息跨两层）；新增护栏扩面成本。
**风险**：traits 抽象过度 ⇒ 只服务 2 个消费者却做成通用框架（**过度设计风险**，缓解：D-B1 的 traits MUST 以"恰好覆盖 ch-cpu 核 + ch-stream mux 两个消费者"为验收下限，第三个消费者出现前不得再泛化）。

### 3.6 Verification（可勾选验收判据 · 前瞻方法）

> ★ = 本轮据 oracle 修正改写（可点数 / 可 grep / 有变异清单）。判据为**前瞻方法**，非实测日志。

| # | 判据 | 判别力来源 |
|---|---|---|
| V1 | ch-verif 依赖白名单命中集**逐字不变**（护栏 C1 绿） | `scripts/verify_ch_verif_no_forbidden_dep.sh` + `--self-test` 投毒 |
| V2 | 流族角色类**误绑**⇒ 编译期失败；**★ 负例 token 固定三件套**：三类误绑各 ≥1 个 compile-fail TU —— ① 绑到 MemMapped 端口束 ② 绑到 CPU-profile 面（traits 不匹配）③ 绑到裸 ready/valid 面 —— **每类的编译失败 token 固定**（走 `static_assert` 的**固定 message**，不得靠硬错误/UB ⇒ 否则 token 不可核），每类另配**正例对照 TU**（编译通过） | 负例 TU（`tests/compile_fail/ch_verif_stream_*.cpp`）+ 正例对照 TU |
| V3 | ch-cpu 核 I/D 腿可由流族角色类驱动，且**期望来自协议不变量**（非仿真回填）；**★ 可 grep 不变量**：① 库内**不出现** `ch_stream` / `bundle/` 字样（禁依赖）② 库内**不读** `select` ③ 期望变量赋值右值**不含** `get_port_value(` | 判据用例 + `@expect-source:` 标注 + 护栏 `verify_ch_verif_oracle_whitelist.sh`（判据 ① / ② / **③**）+ **新增 grep 判据 ④**（禁 `ch_stream`/`bundle`） |
| V4 | ch-stream mux 数据面可驱动；`select` 由测试侧给定；**★ 可 grep 不变量**：脚本体内**只允许** `set_input_value(<ready/valid 端口>, …)`（**禁**改 `select` / payload）⇒ 路由正确性靠**同拍脚本变量断言**（期望来自业务真值表，观测来自 DUT 输出） | 同上 + 脚本形态 grep 判据 |
| V5 | 反压（`ready` 每 N 拍拉 1）下不丢/不重/有序/反压保持/**payload 值守恒** ⇒ 记分板转红；**★ 可点数变异清单 M1–M6**（每条 = 注入形态 → 期望失败信号 → 载体） | 见下方 M1–M6 |
| V6 | examples 新测试源**落在**期望白名单护栏扫描面**并集**内 ⇒ 命名逃逸**必红**（反向判据）；`--self-test` 含命名逃逸负例 | 护栏扫描面并集 + 反向命名逃逸判据 + `--self-test` 负例 |
| V7 | 双后端（interpreter + verilator）判定一致，且**期望值手推**（禁抄仿真） | `verilator_e2e` 标签 + `@expect-source:` 标注 |
| V8 | 库内仍**无业务语义**（无器件真值表 / 无 SoC 地址魔数）⇒ **★ 判据编号修正**：护栏 `verify_ch_verif_oracle_whitelist.sh` **判据 ③**（业务魔数 / 硬件形态符号），**不是**判据 ② | 护栏 `verify_ch_verif_oracle_whitelist.sh` 判据 ③ |
| V9 | 覆盖面**闭合为四元组清单**（§2 D-A）⇒ 清单 **7 行**（行 1–7 覆盖 + 行 8/9 显式排除）逐行有判据载体；覆盖台账 `.rddf/checks/ch-verif-coverage.tsv` 逐行登记 | 台账 + 清单求和守恒（机判） |
| V10 | 覆盖面**不被静默扩大**：新增 `ch-*` 组件带顶层 IO 面 ⇒ 台账须增行，否则台账守恒判据红 | 台账双向校验（登记表 ↔ 组件清点） |

#### ★ V5 变异清单 M1–M6（每条 = 注入形态 → 期望失败信号）

| # | 注入形态（变异） | 期望失败信号 | 载体 |
|---|---|---|---|
| **M1** | Producer 在 `ready==0` 期间**改写 payload** | 反压保持不变量红（payload 值守恒 + 保持不变） | 流族记分板断言 |
| **M2** | Producer 在 `ready==0` 期间**撤 `valid`** | 反压保持不变量红 | 同上 |
| **M3** | 记分板**跨通道**配对（把 A 通道的笔配到 B 通道） | 不丢 / 有序 / payload 守恒红（计数差） | 记分板 |
| **M4** | 记分板**按完成顺序**配对（而非 FIFO 出队序） | 有序不变量红 | 记分板 |
| **M5** | Consumer **吞掉**一笔（`valid` 提前撤） | 不丢 / 计数相等红 | 记分板 |
| **M6** | 流族内核**读 `select`** 并据此改 payload | payload 值守恒红 + **grep 判据**（库内 `select` 字样）红 | grep 判据 + 记分板 |

> 变异纪律：**每条 MUST 先确认仍能编译**（编译失败 ⇒ 跑的是旧二进制 ⇒ 假绿）；还原后 MUST **重建**（二进制也是状态）。

---

## 4. ch-cache / ch-dev 的完整示例（**与 ADR 解耦** · 可并行推进）

> 用户要求：**决策面定下后**也要补 ch-cache/ch-dev 的完整示例。事实：**这批示例不依赖任何新库能力** ⇒ ADR 未决不影响其设计；两者可并行，但**落地顺序**建议：ADR 先决（决定示例是否需要"流族"能力），示例后落。

### 4.1 现状清点

| 器件 | 已有判据 | 位置 | 缺什么 |
|---|---|---|---|
| `ch-dev` RAM | 组件级双后端 | `tests/test_ch_dev.cpp` | **examples 级完整场景**（独立夹具 + 业务语义，如"写后读回 + 字节道选择 + 窗口外错误路径"） |
| `ch-dev` RegBlock | 组件级双后端 | `tests/test_ch_dev.cpp` | 同上（RO/WO 语义 + 写副作用链） |
| `ch-dev` RAM+RegBlock 组合 | SoC 级场景 | `examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp` | — （可作模板） |
| `ch-cache` D-cache | 库级 BFM 用例 + 组件级双后端 | `tests/test_ch_verif_responder.cpp:39,467` · `tests/test_ch_cache.cpp` | **examples 级完整场景**（命中/未命中/写穿/窗口外旁路的业务序列） |

### 4.2 建议的示例形态（候选 · 供裁决）

> ★ **文件名修正（硬错）**：原候选写作 `test_ch_dev_scenario.cpp` / `test_ch_cache_scenario.cpp` ⇒ **逃出护栏扫描面**（`scripts/verify_ch_verif_oracle_whitelist.sh:134,137` 只扫 `test_ch_verif_*.cpp`）⇒ **静默漏检** ⇒ 统一改为 `test_ch_verif_*_scenario.cpp`（与 §5 一致）。

| 候选 | 落点 | 内容 | 成本 | 备注 |
|---|---|---|---|---|
| **X1（建议）** | 新增 `examples/ch-dev/tests/test_ch_verif_dev_scenario.cpp` + `examples/ch-cache/tests/test_ch_verif_cache_scenario.cpp`（各 1 个 target） | 每器件一个**业务场景**：用 `MemMappedDriver`/`Responder` 打真值表驱动的序列，期望与激励**同源表**（沿用 `examples/ch-riscv-soc-common/tests/ch_verif_dev_truth_table.h` 模式） | 低-中 | 需新增 2 个 examples 子目录 + CMake 注册 + 锚点刷新 |
| X2 | 扩到 `examples/ch-riscv-soc-common/tests/` 下（同一子目录再各加 1 个 target） | 同上，但归到现有 SoC 装配层目录 | 低（少 2 处 `add_subdirectory`） | ⚠️ 器件与 SoC 混放 ⇒ 与 ADR-099 的落点纪律有张力 |
| X3 | 只补 **ch-cache** 一个（RAM/RegBlock 已有 SoC 场景覆盖） | 1 个 target | 最低 | 用户明确要 ch-cache **与** ch-dev ⇒ 不满足诉求 |

**建议 X1**（器件示例归器件目录 ⇒ 与 `include/ch-dev` / `include/ch-cache` 的库族边界一致）。

### 4.3 X1 的实施前置清单（供后续 change 逐项核对）

| # | 前置 | 依据 |
|---|---|---|
| 1 | 命名 `test_ch_verif_*.cpp` ⇒ 自动落在期望白名单护栏扫描面（★ 并集面另含 `examples/**/tests/test_*_scenario.cpp`） | `scripts/verify_ch_verif_oracle_whitelist.sh:134,137` + D-G 修正版并集 |
| 2 | 每个 `TEST_CASE` 含 `// @expect-source:` + `// @observe:` | `include/ch-verif/AGENTS.md:50-53` |
| 3 | 期望值**不得**来自 `get_port_value(` 回填 | 同上 + 护栏判据 ② |
| 4 | examples 内测试 target 用 `set_tests_properties` 带 `LABELS "base;verilator_e2e"` + `RESOURCE_LOCK "verilator_backend"` + `ENVIRONMENT`（verilator PATH）+ `TIMEOUT 600` | `examples/ch-riscv-soc-common/CMakeLists.txt`（同款范式） |
| 4b | ★ **`add_executable` 与测试源同行**（target 名 + 源文件同一行）⇒ 护栏 MAP 解析得出来 | `examples/ch-riscv-soc-common/CMakeLists.txt:4`（注释明写「target 名与测试源 MUST 同行」） |
| 5 | 根 `AGENTS.md` 锚点 `EXAMPLES_TEST_SOURCES` 刷新（+2） | `scripts/verify_example_test_wiring.sh:550-562`（C2 求和守恒） |
| 5b | ★ 根 `AGENTS.md` **五个计数锚点**逐个刷新（只原地改数字）：`CTEST_TOTAL`（lib +2 target）· `VERILATOR_E2E_TOTAL`（lib +2，因带 `verilator_e2e` 标签）· `DUAL_BACKEND_PARITY_TOTAL`（按文件数）· `DUAL_BACKEND_PARITY_PAIRS`（按 macro 调用数）· `EXAMPLES_TEST_SOURCES`（+2，且 **bucket 名须显式**：`ch-dev=1` / `ch-cache=1`） | 根 `AGENTS.md` §NOTES CI 锚点块 · `scripts/verify_test_counts.sh` |
| 5c | ★ 根 `AGENTS.md` **size 上限**：实测 ≤ **73,728 B**（FAIL 线）⇒ **只原地改数字**，禁新增注释段/护栏索引行；改动后 MUST 实测 `wc -c AGENTS.md` + 跑 `scripts/verify_agents_size.sh` | `scripts/verify_agents_size.sh:33,44` |
| 5d | ★ **运行预算登记**：新 target 须登记 `.rddf/checks/runtime-budget-registry.tsv`（TIMEOUT / 预期墙钟 / 后端） | `.rddf/checks/runtime-budget-registry.tsv`（+ `runtime-budget-registry.md` 口径） |
| 6 | `examples/CMakeLists.txt` 增 `add_subdirectory(ch-dev)` / `add_subdirectory(ch-cache)` | `examples/CMakeLists.txt:125-187` |
| 7 | `verify_example_test_wiring.sh`（归属守恒）+ `verify_example_assertion_quality.sh`（断言质量）双绿 | 根 `AGENTS.md` 护栏索引 |
| 8 | 期望值**手推**（禁抄仿真输出）⇒ 两后端一致 ≠ 正确 | 根 `AGENTS.md` ANTI-PATTERNS |

---

## 5. 建议的推进顺序

| 序 | 谁 | 做什么 | 产出 |
|---|---|---|---|
| 1 | **architect** | 裁决 §2 的 D-A..D-G（★ 含 oracle 修正版），落 ADR-105（建议标题/骨架见 §3） | `docs/adr/ADR-105-*.md` |
| 2 | **planner** | 立 change + 出 proposal（AC 映射回填 ADR Verification） | `.rddf/improvements/ch-verif-stream-family-2026-12.md` + `openspec/changes/...` |
| 3 | **builder**（可与 1-2 并行） | 按 §4.3 落 **ch-cache / ch-dev 完整示例**（不依赖新库能力） | `examples/ch-{cache,dev}/tests/test_ch_verif_*_scenario.cpp` + CMake + 锚点刷新 |
| 4 | **builder** | 按 change 实施流族角色类（traits 化）+ 判据用例 + 护栏扩面（★ D-G 并集扫描面 + 反向命名逃逸判据 + `--self-test` 投毒） | `include/ch-verif/**` + `tests/**` + 护栏 |
| 5 | **builder** | ★ 覆盖面台账 `.rddf/checks/ch-verif-coverage.tsv`（四元组 7 行 + 2 排除行）+ 双向校验 | 台账 + 校验判据 |

---

## 附录 A · 证据索引（本次实测的 file:line）

- 流量库面绑定：`include/ch-verif/ch_verif_mem_mapped.h:264`（Driver Face）· `:495`（Responder Face）· `:277-281`（误绑 `static_assert`）
- 期望/记分板：`include/ch-verif/ch_verif_scenario.h:30-120`（`Scoreboard` 强耦合 MemMapped 类型）
- 依赖纪律：`include/ch-verif/AGENTS.md:31-36`（白名单）· `:38-40`（库内无业务语义）· `:50-53`（期望来源白名单 + 标记）
- 护栏：`scripts/verify_ch_verif_no_forbidden_dep.sh`（C1/C2/C3）· `scripts/verify_ch_verif_oracle_whitelist.sh:134,137`（扫描面）
- ch-dev 面：`include/ch-dev/ch_mem_mapped_ram_slave.h:88` · `include/ch-dev/ch_mem_mapped_reg_block.h:78`
- ch-cache 面：`include/ch-cache/ch_stream_d_cache.h:97,99`
- ch-cpu 面：`include/ch-cpu/core/mem_bridge.h:78`（fabric）· `include/ch-cpu/core/pipeline_core.h:39-44`（I/D 腿）· `include/ch-cpu/core/stream_ports.h:21-38`（扁平流面）· `include/ch-cpu/core/channel_profile.h:88-96`（payload = PacketChannel）
- 手写 pack/unpack 适配：`examples/ch-riscv-mini/ch_riscv_mini_top.h:71,91,99,105,113`
- ch-stream 面：`include/ch-stream/ch_stream_mux.h:55-60,188`
- Flow 无 ready：`include/bundle/flow_bundle.h:19`；ch-* 空间零使用（仅 `include/chlib/stream.h` · `include/bundle/fragment.h`）
- canonical 三族：`include/interconnect/canonical/{mem_mapped,stream_link,packet_channel}.h:3`
- canonical 族消费者：`include/interconnect/proto/axi4_stream/axi4_stream_adapter.h:13`（StreamLink）· `include/interconnect/proto/chi/chi_ports.h:15` / `tilelink_c/tilelink_c_ports.h:15` / `pilot_noc/pilot_noc_ports.h:14` / `include/noc/mesh_2d_xy.h:12`（PacketChannel）
- 已有判据载体：`tests/test_ch_verif_driver.cpp:36,47`（RAM/RegBlock）· `tests/test_ch_verif_responder.cpp:39,467`（cache）· `:42,558`（bridge）· `examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp`（SoC 场景）
- examples 接入范式：`examples/CMakeLists.txt:125-187` · `examples/ch-riscv-soc-common/CMakeLists.txt` · `scripts/verify_example_test_wiring.sh:550-562`
