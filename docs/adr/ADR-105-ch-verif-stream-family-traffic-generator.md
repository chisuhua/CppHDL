# ADR-105 —— ch-verif 第二族：边界流族流量发生器与面语义 traits（顶层协议面通用化）

- **Status**: **Accepted**（2026-12-31 **用户签批** · oracle 2 轮 + critic 第 1 轮 `APPROVE_WITH_CONDITIONS` · **0 BLOCKER** · 4 SHOULD_FIX + 3 NITS 已收编）
- **Date**: 2026-12-30
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-104（Accepted · canonical MemMapped 测试流量库）· ADR-092（canonical 三族）· ADR-097（ch-cpu 分层）· ADR-098（ch-cache / ch-cpu 边界）· ADR-100（ch-stream 视图层）· ADR-101（库族分类表）
- **关联 change**: `openspec/changes/ch-verif-stream-family-2026-12/`（**已立项** 2026-12-31 · planner 起草 · 含 spec delta：新增 capability `ch-verif-stream` + 修改 `ch-verif` 的 `req-roles`/`req-oracle`/`req-dependency`）
- **AC 映射**: V1→AC-1 · V2→AC-2 · V3→AC-3 · V4→AC-4 · V5→AC-5 · V6→AC-6 · V7→AC-7 · V8→AC-8 · V9→AC-9 · V10→AC-10 · V11→AC-11 · V12→AC-12（映射表见 change 的 `proposal.md`「V# ↔ AC# 映射」）
- **审稿指针**: `.rddf/reviews/ADR-105-ch-verif-stream-family-traffic-generator.md`（oracle → critic 的逐条 finding 处置与闭合证据）
- **来源请求单**（材料 · 非决策记录）：`.rddf/reviews/ch-verif-stream-family-gap-and-adr-outline-2026-12.md`
- **用户裁决记录（2026-12-30）**：① 覆盖面**按端口组性质**收窄：纳入「协议/边界流面」，排除「核内部级间 stage token 流口」与 `ch_flow` 族；② **批准**修订 ADR-104 :24 裁决④「只做 canonical 层」，把裸 ready/valid 流面与 CPU-profile 打包流面纳入 ch-verif 通用流角色，**同时**确认 §6②（AXI4-Lite 协议驱动器）与 §6③（随机化）**仍留后续、不关闭**；③ 「级间 stage」的排除单位 = **端口组性质**（外部访存腿属协议边界流面 ⇒ 纳入；仅核内 stage token 传递流口排除）
- **签批记录（2026-12-31）**：用户**签批本 ADR**（Status → **Accepted**）⇒ ⇒ 收口项：① 四要素齐 ② 双审完成（critic **0 BLOCKER** ⇒ 无需 BLOCKER 闭合复审轮）③ Status 已转已决 ④ 关联 change **已立项**（`openspec/changes/ch-verif-stream-family-2026-12/` · 2026-12-31）⇒ `AC 映射` 已回填（V1–V12 ↔ AC-1–AC-12）⑤ 审稿报告已落 `.rddf/reviews/ADR-105-ch-verif-stream-family-traffic-generator.md`（本指针即该载体）
- **Amends**（落点主键 = **章节号 + 原文精确引文**；行号仅为落稿时快照，实施时 MUST 校验引文**唯一匹配**）:

  | # | 被修订对象（引文） | 变更内容 | 性质 |
  |---|---|---|---|
  | ① | ADR-104 `:24` 用户裁决记录 ④「④ **只做 canonical 层**」 | 改为「首版**只做 canonical 层**；**边界流族面由 ADR-105 扩展**」+ 一行 dated 修订注（保留原裁决可追溯） | **含实质变更**（裁决条被修订） |
  | ② | ADR-104 §2.2 标题「### 2.2 **D2** —— 形态与角色绑定：三件套，两角色各绑一套 canonical 端口束」 | **标题本身同步改写**为「首版 canonical 两角色；**流族角色由 ADR-105 扩展（面 traits）**」+ 角色表**增行**：流族角色（`StreamProducer` / `StreamConsumer` + **纯端口叶映射 traits**）；**绑定校验规则①沿用**（**仅校验 BFM 自己要驱动的 `ch_in` 叶**：`num_srcs()==0` + node id 在 `data_map()` + 失败 `throw std::logic_error`）；**规则②空闲初始化**具体化（Producer `payload=0, valid=0`；Consumer 驱动的 `ready` **默认 1**）；规则③（面外输入归场景 harness）沿用；**不产生硬件节点**与**位宽静态拒收**对新角色同样有效 | **含实质变更**（角色面扩容 + 绑定形态 + 标题改写） |
  | ③ | ADR-104 §2.2 内「三件套」条（**双锚点**：起点 `- **三件套**：① \`MemMappedDriver\` ② \`MemMappedResponder\` ③ **场景机制**` ／ 终点 `（**不进 \`.rddf/checks/\`** —— 覆盖台账是后续项，见 §6①）`） | 「三件套」改为「**首版** MemMapped 三件套；**流族单通道角色与流族记分板由 ADR-105 扩展**」；并区分「**器件/流面覆盖清单台账**（纯登记 · ADR-105 §2.6 D6 / V9）」与 §6①「**功能覆盖率闭环机制选型**」（**仍不关闭**）⇒ 括注同步 | **含实质变更**（三件套表述 + 台账归属拆分） |
  | ④ | ADR-104 §2.6 末条「- **协议层驱动器、随机化、覆盖率闭环机制**：见 §6 后续项。」 | **显式写明**：ADR-105 **不关闭** §6②（协议层驱动器）与 §6③（随机化）⇒ 二者仍为后续项 | **含实质变更**（后续项边界写死） |
  | ⑤ | ADR-104 §6② / §6③ 两行 | **零 diff**（保持「后补」状态）⇒ 本 ADR 的 Verification **不得**含「AXI4-Lite 驱动器已实现」或「随机化已实现」类判据 | 无变更（显式不改） |

  > **不在 Amends 范围（显式零 diff）**：ADR-104 §2.3 依赖白名单（`:100-101`）· §5 各 V 条 · §6① · §6④（存量收敛）· 以及 `include/ch-cpu/**` · `include/ch-cache/**` · `include/ch-stream/**` · `include/core/**` · `include/interconnect/**` · `include/chlib/**` · `src/**`（**特别是不得往 `include/ch-cpu/core/payload_codec.h` 塞宿主 pack/unpack helper**）。
  > **存量迁移**：本 ADR **不迁移**存量测试的**用例语义**（`tests/test_ch_verif_*.cpp` 一律不动）⇒ 允许在 `tests/ch_verif_pure_lib_tu.cpp` / `tests/odr/` 的 touch 函数**追加新头触达**（编译/链接触达，非用例语义）。

---

## 1. 背景与问题

### 1.1 触发

用户 2026-12-30 提问：「能否用流量发生器构建**所有** ch-* Stream/Flow 接口逻辑模块的测试或示例」⇒ 调研结论 = **部分可以**（canonical MemMapped 面已覆盖；ch-cpu 核 I/D 腿与 ch-stream mux 未覆盖；Flow 族是伪缺口）⇒ 用户选定路径 A：先出缺口清单 + 候选 ADR 提纲，**决策面定下后**再补 ch-cache / ch-dev 完整示例。

### 1.2 事实基线

| # | 事实 | 证据 |
|---|---|---|
| ① | 现有流量库**只覆盖 canonical MemMapped 面**（面类型**编译期绑定**）⇒ 非 MemMapped 面**绑不上**（误绑 ⇒ `static_assert` 编译期失败） | `include/ch-verif/ch_verif_mem_mapped.h:264` · `:495` · `:277-281` |
| ② | **未覆盖**：`ch-cpu` 核 I/D 腿与 bridge CPU 侧（**CPU-profile 打包流面**）· fetch/data 单元的外部访存腿 · `ch-stream` mux（**裸 ready/valid**） | `include/ch-cpu/core/pipeline_core.h:39-44` · `include/ch-cpu/core/stream_ports.h:19-38` · `include/ch-cpu/core/fetch_unit.h:39-44` · `include/ch-cpu/core/data_unit.h:51-53` · `include/ch-stream/ch_stream_mux.h:55-60,73` |
| ③ | `ch-verif` 依赖白名单**禁** `ch-cpu/**` · `ch-cache/**` · `ch-dev/**` · `interconnect/{core,proto,fabric}/**` · `noc/**` | `include/ch-verif/AGENTS.md:31-36` · 护栏 `scripts/verify_ch_verif_no_forbidden_dep.sh` C1 |
| ④ | 既有 `Scoreboard` 的队列元素**强绑** `MemMappedReadResult` / `MemMappedWrBeatSpec` / `MemMappedResp` ⇒ 与单通道握手序列**不是同一语义** | `include/ch-verif/ch_verif_scenario.h:32-41` |
| ⑤ | 期望纪律的真实禁令 = 「禁**从仿真输出采样生成/回填期望**」+「观测点只能取 DUT **输出**侧」；**读 DUT `ch_out` 正是经 `sim.get_port_value` 完成** ⇒ 禁的只是「读 BFM 自驱 `ch_in` 当 DUT 证据」 | ADR-104 `:113-114` · `include/simulator.h:112-139` · `include/ch-verif/ch_verif_mem_mapped.h:788-800` |
| ⑥ | `ch_flow` **无 ready** ⇒ 不承载反压；`ch-*` 空间**零使用** | `include/bundle/flow_bundle.h:19` |
| ⑦ | CPU-profile payload = `canonical::PacketChannelPayload`（**打包**布局）⇒ 默认参数下 `PA=60` / `PDW=49` / `PR=53` bit（**均 ≤ 64**） | `include/ch-cpu/core/channel_profile.h:80-96` · `include/interconnect/canonical/packet_channel.h:37-44` |
| ⑧ | CPU-profile **宿主 C++ pack/unpack**（`ch_cpu_pack` / `ch_cpu_unpack`）是**建 HDL 节点的硬件算子**（`bits_update` / `<<=`）⇒ **不得**在验证库驱动路径调用 | `include/ch-cpu/core/payload_codec.h:48-127` |
| ⑨ | 期望白名单护栏的扫描面 = `tests/test_ch_verif_*.cpp` ∪ `examples/**/tests/test_ch_verif_*.cpp`（**按文件名 glob**）⇒ 命名不合约定 ⇒ **静默漏检**；判据①目前**只查标记非空**（无 C++ 类型信息） | `scripts/verify_ch_verif_oracle_whitelist.sh:134,137,183-207` |
| ⑩ | 普通 mux **非 safe-select**：stall 期改 `select` 会改路由 ⇒ 调用方 MUST 保持 `select` 与被选中源稳定；`N=3` 时 `select=3` 越界有定义行为（`out_valid=0` · 全部 `in{i}_ready=0`）；`ChStreamMux` **无 `rst_n`** | `docs/adr/ADR-100-ch-stream-component-library.md:118-125,136` |
| ⑪ | `add_dual_backend_test` 定义在 `tests/CMakeLists.txt:24-55` ⇒ **examples 侧不可见**（根 `CMakeLists.txt` 先处理 `examples` 后处理 `tests`）⇒ examples 的双后端注册用**手工 `add_executable` + `set_tests_properties` 四件套**范式 | `examples/ch-riscv-soc-common/CMakeLists.txt:4,32-48` |
| ⑫ | CI 的 ch-verif 双后端证据步按 `-R 'test_ch_verif_(driver|responder|scenario|soc_scenario)'` 选目标 + **全局** `-ge 4` marker 门槛 ⇒ 新增目标**既不入选**又被旧 marker 掩盖；且 CTest **默认不把通过用例的 stdout 写进输出** ⇒ 读 marker **必须带 `-V`** | `.github/workflows/ci.yml:2590-2607` |
| ⑬ | `ChCpuCoreT` 与 fetch/data 单元**没有** `r_out` 端口，且 `opcode_err` 在核与单元内**恒 0**（恒接 `false`）⇒ 「非法帧 ⇒ `opcode_err` 脉冲 + 无 `r_out`」这条公式**只对 `ChCpuMemBridge` 成立** | `include/ch-cpu/core/pipeline_core.h:39-50,203` · `include/ch-cpu/core/fetch_unit.h:143` · `include/ch-cpu/core/data_unit.h:170` · `include/ch-cpu/core/mem_bridge.h:74-80` |
| ⑭ | `ChFetchUnitT` **无** `dw_out`（该口只在 `ChDataUnitT` 上）⇒ 一行写「fetch/data + `dw_out`」会绑到不存在的口 | `include/ch-cpu/core/fetch_unit.h:35-44` · `include/ch-cpu/core/data_unit.h:51-53` |

### 1.3 问题（3 条）

| 门 | 问题 | 不裁的后果 |
|---|---|---|
| **G-1** | 覆盖面怎么**闭合且可机判**（不能写「所有 ch-*」）？ | 「覆盖」不可核 ⇒ 台账与护栏无从建立 ⇒ 验收只能靠散文 |
| **G-2** | 流族内核**落在哪、泛到什么程度、依赖谁**？ | 落进 `ch-verif` ⇒ 撞白名单（事实 ③）；落 `ch-cpu` ⇒ ch-stream 用不上；扩白名单 ⇒ 破 ADR-104 依赖纪律 |
| **G-3** | 流族**期望**从哪来、**控制面**归谁？ | 期望来自仿真采样 ⇒ 恒绿；`select` 进库 ⇒ 库内出现业务语义；跨请求-响应通道套「计数相等 / payload 相等」⇒ **必红**（协议本身不等） |

---

## 2. 决策

### 2.1 **D1** —— 覆盖面：**表 A 基线** + **表 B 新增流族（5 行）** + **表 C 显式排除**（按端口组性质划分）

> **计数单位 = 四元组**（具名器件/组件模板特化类别 × 面族 × 具名通道组 × 角色组）。
> **表 B 行数 = ADR-105 的新增交付求和口径**（表 A 是既有能力基线，**不计入**；表 C 是显式排除，**各带理由 + 机判式重开触发谓词**）。

**表 A · 基线（既有 canonical MemMapped 能力 · 不计入本 ADR 新增求和）**：`ch-dev::ChMemMappedRamSlave` · `ch-dev::ChMemMappedRegBlock` · `ch-cache::ChStreamDCache`（`up`+`down` 双边；`ChStreamICache` = `ReadOnly=true` 特化，**类名归一**到 `ChStreamDCache`，沿用同一 Driver/Responder，无新能力）· `ch-cpu::ChCpuMemBridge`（`fabric` 侧）。

**表 B · 本 ADR 新增流族（5 行 · 求和口径）**

| # | 器件（模板特化） | 面族 | 具名通道组 → 角色组 | 夹具前提 |
|---|---|---|---|---|
| B1 | `ChCpuMemBridge<32,4,32,4,kWriteCapable=true>` | CPU-profile | `a_in` → `StreamProducer` · `dw.dw_in` → `StreamProducer` · `r_out` → `StreamConsumer` | 夹具**必须同时**绑 `MemMappedResponder(fabric)`（否则 `r_out` 永不到来 ⇒ 超时）；`kWriteCapable=false` 变体**只**绑 `a_in`/`r_out`（**无 DW 口** ⇒ 不得绑 `dw_in`） |
| B2 | `ChCpuCoreT<Rv32iIsa,32,4,32,4>` | CPU-profile | `i_a` → `StreamConsumer` · `i_r` → `StreamProducer` · `d_a` → `StreamConsumer` · `d_dw` → `StreamConsumer` · `d_r` → `StreamProducer` | I/D 腿的**跨通道 request-response 关联**由**测试侧脚本**承担（带超时上界） |
| B3 | `ChFetchUnitT<...>` | CPU-profile | `a_out` → `StreamConsumer` · `r_in` → `StreamProducer` | 内部 `out` 级间 token 口按 UQ-1 **不入**外部组（⇒ 归表 C C1） |
| B4 | `ChDataUnitT<...>` | CPU-profile | `a_out` → `StreamConsumer` · `dw_out` → `StreamConsumer` · `r_in` → `StreamProducer` | 同上（`dw_out` **只在**本类存在） |
| B5 | `ChStreamMux<N∈{2,3,4,8}, T=ch_uint<W>, W≤64>` | 裸 ready/valid | `in{i}_*`（i=0..N-1）→ `StreamProducer` × N · `out_*` → `StreamConsumer` | 必含 `N=3` 且 `select=3` 的**越界编码**手推用例（事实 ⑩）；`T=ch_bool` 至少一条 smoke |

**表 C · 显式排除（各带理由 + 机判式重开触发谓词；**无 `—` 占位**）**

| # | 排除项（**类 / 端口组**粒度） | 类别 | 理由 | 重开触发谓词（机判） |
|---|---|---|---|---|
| C1 | `ChCpuCoreT` 的**级间 stage token** 端口组 · `ChFetchUnitT` / `ChDataUnitT` 的 `out` 级间端口组 | 内部 stage token | 内部实现细节 ⇒ 覆盖它 = 把验证库绑死在核内部结构上 | 台账登记的**基线快照**（这些 `Stream*Ports` 成员的**名集合**）发生变化 ⇒ 命中即**触发重开评审**（是否纳入由用户新裁决决定） |
| C2 | `ch_flow` 族 | 无握手语义族 | 无 `ready` ⇒ 无握手/反压语义（事实 ⑥） | **扫描域 = `include/**`（除 `include/ch-verif/**`）**剥注释后出现 `ch_flow\s*<` 形式的**端口/成员类型实例化** ⇒ **命中即强制触发重开评审**（⚠️ 域**不是** `include/ch-*/**` —— 定义与现存实例化点在 `include/bundle/flow_bundle.h` 与 `include/chlib/**` ⇒ 域过窄会让「零使用」前提的变化静默绕过触发）；**是否批准纳入**由消费方 ADR/spec 的跨拍顺序/计数契约说明 + **用户新裁决**决定（触发评审 ≠ 自动扩面） |
| C3 | 各类的**非流标量**端口组（观测口如 `fetch_err` / `data_err` / `obs_*` / `opcode_err` 等） | 非流标量 | 非流面（值/脉冲观测，非 `valid/ready` 通道） | 台账登记的**基线快照**（该端口组的**叶签名集合**）发生变化 ⇒ 命中即触发重开评审 |

> **表 B 的载体不得用通配文件名或「同上」** ⇒ 每行须写**具体 `.cpp` 相对路径 + 具名 Catch2 `TEST_CASE` 全名**（见 V9）。
> **清点域**（V10 的口径）：`include/ch-*/**` 中**公开 `Component`** 的 `__io` 端口组（`include/ch-verif` 为非组件库 ⇒ 具名豁免）；**内部实现类**（如 `ChRegfileT` · `ChPcRegT` · `ChHazardT` · `Rv32iExceptionUnit` · `ChCpuAlu` 等无外部流面者）**逐一登记进表 C**（类别 = 非流标量 / 内部实现），**禁止**用「N 个 `__io`」这类模糊计数（事实：`include/ch-cpu` 实测 22 处 `__io`）。

### 2.2 **D2** —— 落点与形态：`ch-verif` 内**单通道 `StreamProducer` / `StreamConsumer`** + **调用点注入的纯端口 traits**

- **traits = 纯端口叶映射**：只把「面」映射为 `{payload, valid, ready}` 三个叶；traits 方法**不接收 `Simulator&`**、**不接收数值 payload**、**不返回任何硬件节点类型** ⇒ 库内**不需要 codec**（事实 ⑧）。
- **角色方向由端口方向决定**：producer 驱动 `payload`/`valid`、采样 `ready`（DUT **输入**侧）；consumer 采样 `payload`/`valid`、驱动 `ready`（DUT **输出**侧）。误绑方向 ⇒ **编译期失败**（固定 token，见 V2）。
- **宿主 C++ pack/unpack 归测试侧**：`tests/` 下的支持头提供**纯 `uint64_t` 位运算/掩码**函数；**禁止**在流 BFM 驱动路径调用 `ch_cpu_pack` / `ch_cpu_unpack`；**禁止**为加宿主 codec 去改 `include/ch-cpu/**`。
- **依赖白名单逐字不变**（事实 ③）⇒ **不新增**任何白名单条目；**收紧**两处护栏漏洞（**收紧 ≠ 扩白名单**）：① C1 对 `<...>` 中**明显属于项目库**的顶层前缀（`ch-stream/` `bundle/` `ch-cpu/` `ch-cache/` `ch-dev/` `cpu/` `axi4/` `noc/` `interconnect/` `core/` …）**不再无条件豁免**，按白名单判定 ② C3 禁表**增加** `/include/ch-stream/` 与 `/include/bundle/`。
- **编译期叶检查**（`static_assert`，固定 token）：producer 的 `payload`/`valid` 为输入方向、`ready` 为输出方向（consumer 反之）· `valid`/`ready` 位宽 == 1 · `payload` 位宽 == traits 声明宽度且 **≤ 64**（事实 ⑦）⇒ 超宽**编译期拒收**，不得静默截断。
- **调度载体写死**：流族角色**实现现有 `MemMappedBfm` 相位接口**并 `register_bfm` 进**同一个** `MemMappedScheduler` ⇒ **不新建第二套 `tick()` 循环**；桥的 `fabric` `MemMappedResponder` 与 CPU 侧 Producer/Consumer 因此可在同一调度器并发；`notify_reset()` / `set_reset_state()` 沿用既有复位钩子；**无 `rst_n` 的夹具**（如 `ChStreamMux`）不调 `set_reset_source`。
- **公开名固定**（防实施漂移）：`ch::ch_verif::StreamProducer` · `ch::ch_verif::StreamConsumer` · `ch::ch_verif::StreamScoreboard`，头文件 `include/ch-verif/ch_verif_stream.h`（**刻意避开 `ch_stream` 子串** ⇒ 词法护栏不自撞）。
- **traits 泛化上限** = 覆盖表 A/B 既定流面所需的**最小抽象**（不得为表外假设面预建抽象）；第三个消费者出现前**不得**再泛化。
- **明确否决**「扩 `ch-verif` 白名单」路线 —— 破 ADR-104 依赖纪律（验证库不得依赖硬件子系统）。

### 2.3 **D3** —— 期望模型：**并列** `StreamScoreboard` + **两层**不变量（不改既有 `Scoreboard` / `Scenario`）

> 既有 `Scoreboard` 队列元素强绑 MemMapped 事务类型（事实 ④）⇒ 模板化会把它变成「假 `id`/`resp` 的伪事务」⇒ 故**并列新建**；两者语义不同 ⇒ **不构成** ADR-104 否决过的「同一语义两载体」。

**L1 · 通道局部协议不变量（全通道适用）**

| # | 不变量 | 采样方式 | 证据归属 |
|---|---|---|---|
| L1-1 | **DUT 输出反压保持**（consumer 侧）：若上拍沿前快照 `valid_prev && !ready_prev` 且当前**非复位期**，则本拍 `(valid, payload) == (valid_prev, payload_prev)` | 调度器相位② `eval_combinational()` 之后、相位④ `tick()` 之前的**沿前快照** | **DUT 行为证据**（观测 `ch_out`） |
| L1-2 | **源端自检保持**（producer 侧）：同上式，比较 producer **自己驱动**的输出 | 同上 | **BFM 自检** ⇒ **不得**计入 DUT `@observe` 功能证据 |

**L2 · 拓扑匹配的期望值模型（按面拓扑分四类，写入 traits/用例契约）**

| 拓扑 | 期望来源 | 比对方式 | 禁止 |
|---|---|---|---|
| **1:1 直通 / loopback 夹具** | 期望 FIFO **只在测试调用 `submit(payload)` 时**压入 **TB 纯 C++ 激励值**（`hand-derived` / `preloaded-pattern`） | consumer 在 `valid && ready` **沿前握手**时取 DUT `ch_out` 值，与期望队首**按位置逐笔**比对（**序 + 值 + 笔数**一起判） | 禁「payload 值互不相同」（合法重复数据必红）；禁「任意时刻两端 payload 逐拍相等」 |
| **bridge CPU 侧（B1）** | 手推映射真值表 + 预装载 `fabric` 图案；**非法请求**的期望 = `opcode_err` **单拍脉冲** + **无 `r_out` 响应** + **下游请求计数不增**（**仅 bridge 成立** —— 事实 ⑬） | 与 DUT 观测口逐项比对 | 禁把「发出数 == 收到数」套在请求-响应通道上 |
| **core / fetch / data（B2–B4）** | **TB 响应计划**（`status` / `tag` / `data` 的手推映射）+ 器件**真实观测口**（`fetch_err` / `data_err` / `obs_*`，按各单元既有契约） | 同上 | **禁**套用 bridge 的 `opcode_err` / `r_out` 公式（核与单元的 `opcode_err` **恒 0** —— 事实 ⑬ ⇒ 套用即必红） |
| **多路选择面（B5 mux）** | 期望由**producer 的 C++ 模型值**（本拍选定要驱动的 C++ 状态，**非** `get_port_value(in{k}_payload)` 回读自有 `ch_in`）+ **select 计划值**算出 | 与 DUT `out_payload` / `out_valid`（`ch_out`）同拍比对 | 禁回读自有 `ch_in` 当期望 |

- **`StreamScoreboard` 的通道身份**：`expect(ch, payload)` / `on_complete(expected_ch, observed_src_ch, value)` —— **携带通道句柄** ⇒ 记分板能识别「观测源通道 ≠ 期望通道」（变异 M3 的判据面）。
- **笔数判定**在 **drain + quiescence 窗口**（所有源队列空且连续 K 拍无新握手）之后判；所有等待循环带 `max_cycles` ⇒ 超时抛 `timeout_error`（沿用 ADR-104 D5）。
- **复位行为**沿用 `MemMappedBfm` 钩子：`notify_reset()`（由 `MemMappedScheduler` 在 `in_reset && !reset_active_` 沿**调一次**；夹具 MUST `set_reset_source`）清 **BFM 在途状态** —— `StreamProducer` 清 `queue_`（已 `submit` 未出队的**激励**）+ 握手游标；`StreamConsumer` 清 `observed_` / `observed_count_` + 握手游标；`StreamScoreboard` 持有**期望**、**无** reset 钩子 ⇒ 期望**不**由复位清（跨复位期望登记是合法场景 · **初始/空闲复位**可跨复位正常交付）；**中段在途复位**（激励被清）⇒ 对应期望残留 ⇒ `finalize()` 照常**抛 `protocol_error`（token `stream-count`）**（无特殊豁免 · 测试须自行断言/捕获或重建 scoreboard）；`set_reset_state(true)` 期间**豁免**保持类判据。（2026-12-31 dated 措辞修订 · 仅对齐实现 · 决策方向不变）
- **期望来源白名单**沿用三类；**训练禁令的对象是「从仿真输出采样回填期望」**，**不是**「基于 TB `submit` 队列的值比对」⇒ 后者**允许**。

### 2.4 **D4** —— 控制面（`select`）归**测试侧业务脚本**；期望与观测**分通道**

- **期望只能由不接 `Simulator&` 的纯 C++ 函数**从脚本状态 / 预装载计划算出（接口签名上让期望函数**拿不到** `Simulator&` / `data_map`）⇒ 不依赖变量名正则防 training。
- **观测必须读 DUT `ch_out`**（经 `sim.get_port_value(ch_out_port)`，在调度器相位③读取）⇒ 断言 `observed_ch_out == expected_from_pure_model`。**禁**的是「读 BFM 自驱 `ch_in` 生成期望」，**不是**「读 DUT 输出」（事实 ⑤）。
- **脚本改为纯值回调**（替代「脚本体只允许 `set_input_value`」这类 grep 规则）：
  - `StallScript`：签名 `(uint64_t cycle) -> bool`，**只返回 `ready` 位**；**不持 `sim`**、**禁改 `valid`**（否则 V5 的 M2 违规被合法化）⇒ 由 consumer 在 `drive_phase()` 内对自己的 `ready` `ch_in` 写一次 ⇒ **结构上不可能**碰 `select` / payload / `valid`。
  - `SelectScript`：签名 `(uint64_t cycle, const PrevScriptState&) -> uint32_t`，**只返回 `select` 整数值**；由 harness 在 drive 相写入 `select` 端口；**库内核不接触它**。
- **ADR-100 调用方义务**（事实 ⑩）写入前置条件：stall 期若上拍沿前 `out_valid && !out_ready`，则本拍 `select` **计划值**必须等于上拍计划值，且被选中源的激励计划未变 ⇒ **测试侧断言**（计划值比较，**非**仿真回读）。
- **`N=3` 越界编码**（`select=3`）⇒ 期望 `out_valid=0` 且全部 `in{i}_ready=0` ⇒ 必含手推用例。
- **库内核不读 `select`** ⇒ 判据 = 剥注释与字符串后库源码**无 `.select` 成员访问表达式**（不靠裸词 `select`）。

### 2.5 **D5** —— 法律关系：**新立本 ADR + Amends ADR-104**（落点见元数据表）· **不关闭** §6②§6③ · **不迁移存量用例语义** · **生产面零 diff**

见元数据 Amends ①–⑤ + 「不在 Amends 范围（显式零 diff）」段。**术语**：ADR-104 §6② 的「协议层驱动器」= **内置事务/通道状态机与协议握手序列**（如 AXI4-Lite 的 `awvalid`/`arvalid` 等五通道状态机与 burst 语义）；本 ADR 的 `StreamProducer` / `StreamConsumer` 是**单通道 `valid/ready` 传输角色**（payload 为不透明 `uint64_t`，**不理解** CPU-profile 字段或事务配对）⇒ **不构成** §6② 驱动器。

### 2.6 **D6** —— 护栏与登记面：**扫描面收紧 + 依赖触发的逃逸防线** + **可机判的覆盖台账**

| 面 | 处置 | 判据 |
|---|---|---|
| 期望白名单护栏的**扫描面** | ① **递归**为 `tests/**/test_ch_verif_*.cpp`（**收紧** ⇒ 把此前落在扫描面外的 ODR 双 TU 链接判据纳入登记检查）∪ ② `examples/**/tests/test_ch_verif_*.cpp`；**不**引入 `test_*_scenario.cpp` 新命名族、**不**按文件名全量判红（那会把无关存量 examples 测试整批误红） | 新 examples 场景统一命名 `test_ch_verif_<...>_scenario.cpp`（**已在 ② 内**） |
| **逃逸防线（反向判据）** | 含 Catch2 用例宏但**不在 ①② 之内**的 `.cpp`（**精确豁免**：`tests/compile_fail/**` · `tests/ch_verif_pure_lib_tu.cpp`），若其代码（**只剥注释、保留字符串** —— 引号 include 的路径是字符串字面量）出现 ch-verif 依赖 ⇒ **报红**；**豁免 ≠ 免检**：豁免文件**必须含 0 个** Catch2 用例宏；**不含** ch-verif 依赖的普通测试 ⇒ **一律绿** | 候选域 = **全仓 `.cpp`**（含 `samples/` 与其它顶层目录；排除 `build/`）⇒ 逃进 `samples/` 的 ch-verif 测试也可见；`--self-test` 六例：① ①∪② 内缺标记 → 红 ② examples 内 ch-verif 测试命名不合 ①② → 红 ③ 普通测试（无 ch-verif 依赖）→ **绿（正例对照，防误杀）** ④ 纯库闭包 TU（豁免 · 含 ch-verif include · 无测试宏）→ **绿** ⑤ 豁免文件混入 `TEST_CASE` → 红 ⑥ `samples/` 逃逸负例 → 红 + 还原复绿 |
| 依赖白名单护栏 | **正向白名单配置逐字不变**；**收紧** C1 尖括号洞 + C3 禁表（加 `ch-stream` / `bundle`） | `--self-test` 增投毒负例（`<ch-stream/...>` / `<bundle/...>`） |
| **库内词法禁项**（V3① / V3② / V8③ / V12①） | **落进既有脚本** `scripts/verify_ch_verif_oracle_whitelist.sh`（该脚本已在 CI 跑主判据 + `--self-test` ⇒ **零新增 CI 调用点成本**）：① **include 类**用「**只剥注释、保留字符串**」匹配 `ch-stream/` `bundle/` `ch-cpu/`（引号 include 的路径是字符串字面量 ⇒ 剥字符串即**判据自毁**）② **符号类**（剥注释与字符串后）：`.select` 成员访问 · 器件/面专属符号（`ChCpu` `PacketChannelPayload` `ChStreamMux` `ChCpuMemBridge` `RamSlave` …）③ **RNG / AXI-Lite 类**（`<random>` `mt19937` `uniform_int_distribution` `std::rand` / 词边界 `awvalid|arvalid|bvalid|wvalid|…`） | 每条禁项在 `--self-test` **各配一条投毒负例** ⇒ 缺宿主 = 判据空转（恒绿）⇒ 禁 |
| **覆盖台账**（新） | `.rddf/checks/ch-verif-coverage.tsv` 登记**表 B 五行**（器件 × 面族 × 通道组 × 角色组 × **具体载体 `.cpp` + 具名 `TEST_CASE`**）+ 表 A 基线行 + **表 C per-class 行**（`类名 \| 端口组名 \| 类别 \| 理由 \| 重开谓词 \| 基线快照`；类别继承 C1/C3 或「内部实现」⇒ 内部实现类**逐一展开**） | 新护栏 `scripts/verify_ch_verif_coverage.sh`：**台账行集 == 表 B 行集（精确集合相等，非行数求和）** + 每行载体文件存在 + 具名 `TEST_CASE` 真实存在 + **禁通配 / 禁「同上」/ 禁 `—` 触发占位** + **`(__io` 类, 端口组) 清点集 == 表 A ∪ B ∪ C 登记集（精确相等）**（类名归一：`ChStreamICache` → `ChStreamDCache`）⇒ `--self-test`（合成未登记类 / 新增 `include/ch-*` 目录 / 台账多行或少一行 / 载体路径不存在 / 具名用例不存在 / 含通配 / 含「同上」/ 触发字段为 `—` / C2 谓词投毒（**投毒点放 `include/bundle/` 下** ⇒ 验扫描域覆盖）⇒ 各必红）+ `ci.yml` 两处调用 + `guard-reachability.md` 登记。**静态检查与实跑分离**：脚本只做静态集合核对，**实跑**（`ctest --test-dir build --output-on-failure --no-tests=error -R "^<target>$"`）放 `ci.yml` 的 **build 之后** |
| 头登记 | 新流族公共头经 `ch_verif.h` include ⇒ 库侧有消费者 ⇒ **不登记** `example-only-headers.tsv`（`EXPECTED` 不变）；若某新叶头只被 `tests/` include ⇒ **必须**登记（2 列 TAB）+ `EXPECTED` +1 | 判定顺序：先跑护栏看**三态**结果再登记 |
| 描述同步 | `include/AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md` §10 · `include/ch-verif/AGENTS.md` · `include/ch-verif/ch_verif.h` 的「canonical MemMapped 流量库」表述 ⇒ 扩为含边界流族（**规则句不动**，只改描述） | 契约详文 `docs/architecture/ch-verif-traffic-library-contract.md` 增 dated 流族节（细则全落此处 ⇒ ADR 只留决策） |
| 计数锚点 | **按实际变动同步受影响锚点**（未变动者保持原值）：新 examples 测试源 ⇒ `EXAMPLES_TEST_SOURCES`；新 target ⇒ `CTEST_TOTAL`；带 `verilator_e2e` 标签 ⇒ `VERILATOR_E2E_TOTAL`；含 `DUAL_BACKEND_TEST_PAIR(` 调用 ⇒ `DUAL_BACKEND_PARITY_*` | 根 `AGENTS.md` 的**非锚点快照表**（`tests/test_*.cpp` 数 · `non-perf` 数）**同步原地改数字**；`verify_agents_size.sh` 实测 ≤ 73,728 B |

---

## 3. 选项对比表

| # | 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|---|
| 1 | D1 覆盖面 | **A1** 按端口组性质划分（表 A/B/C + 四元组计数单位 + (类,端口组) 清点） | ✅ **采纳** | 用户裁决 ①③；可点数 + 可机判；排除项**各带机判式重开谓词** |
| 2 | D1 覆盖面 | A2 仅 canonical 三族 | ❌ 否决 | ch-cpu 核与 ch-stream mux 出局 ⇒ 与用户诉求直接冲突 |
| 3 | D1 覆盖面 | A3 含 `ch_flow` 族 | ❌ 否决 | 无 ready ⇒ 无握手语义；**零使用** ⇒ 无需求证据（重开条件已机判化） |
| 4 | D1 覆盖面 | A4 排除单位 = 核内部子组件**全部** `__io` | ❌ 否决 | 会静默排除 `fetch_unit` / `data_unit` 的**外部访存腿**（协议边界流面）⇒ 超出用户裁决 ③ |
| 5 | D2 落点 | **B1** `ch-verif` 内单通道角色 + **纯端口 traits**（调用点注入） | ✅ **采纳** | 唯一既覆盖表 B 全域、又不改 ADR-104 依赖纪律的形态；traits 不吃 codec ⇒ 白名单逐字不变 |
| 6 | D2 落点 | B2 CPU-profile 角色类落 `include/ch-cpu/` 或 `tests/` | ❌ 否决 | 不可跨库复用（ch-stream 用不上） |
| 7 | D2 落点 | B3 把 `ch-cpu/**` 加进 ch-verif 白名单 | ❌ 否决 | 破 ADR-104 依赖纪律（验证库不得依赖硬件子系统） |
| 8 | D2 依赖 | B1-泛化 `ch_stream` / `bundle` 类型入签名 | ❌ 否决 | 把硬件节点类型漏进验证库公开面 ⇒ 判据 = 剥注释后无项目 include 命中 |
| 9 | D2 codec | B1-库内 traits 带 payload 编解码回调 | ❌ 否决 | `ch_cpu_pack` 是**建 HDL 节点**的硬件算子 ⇒ 破「不产生硬件节点」；且可绕词法护栏 ⇒ 语义偷渡 |
| 10 | D3 期望 | **C1** **并列** `StreamScoreboard`（携带通道句柄）+ L1/L2 两层不变量 | ✅ **采纳** | 既有 `Scoreboard` 强绑 MemMapped 事务类型 ⇒ 并列不回归存量；L2 按拓扑分四类 ⇒ 不在请求-响应通道上套「计数相等」 |
| 11 | D3 期望 | C2 模板化泛化既有 `Scoreboard` | ❌ 否决 | 会把裸流 beat 伪装成 MemMapped 事务（填假 `id`/`resp`）⇒ 语义扭曲 |
| 12 | D3 期望 | C3 只做激励不做判据 | ❌ 否决 | 违背 ADR-104 增量 2（「缺的不是打进去而是读回来有人判」） |
| 13 | D3 期望 | C4 禁一切基于 TB 队列的值比对 | ❌ 否决 | **禁的是仿真回读训练**，非 TB `submit` 队列对 DUT 输出的值比对 ⇒ 该比对**允许**且是 1:1 夹具的最强判据 |
| 14 | D4 控制面 | **E1** `select` 归测试侧；纯值脚本回调；期望纯函数 / 观测读 `ch_out` | ✅ **采纳** | 与 ADR-104 D4 的**真实禁令**一致（禁自驱 `ch_in` 当证据，不禁读 DUT 输出）；结构上排除「脚本改 `select`/payload」 |
| 15 | D4 控制面 | E2 流量库生成 `select` | ❌ 否决 | 引入选路策略 ⇒ 库内出现业务语义 |
| 16 | D5 法律关系 | **F1** 新立 ADR + Amends ADR-104（引文定位） | ✅ **采纳** | ADR 正文不塞流水；引文唯一匹配 ⇒ 实施期不会改错行 |
| 17 | D5 法律关系 | F2 在 ADR-104 里加 dated addendum | ❌ 否决 | ADR-104 正文体量与「决策文档不塞流水」相冲 |
| 18 | D5 法律关系 | F3 独立 change 直接改库（无 ADR） | ❌ 否决 | 破「库族扩展需先立决策」的既有流程 |
| 19 | D6 护栏 | **G1** 扫描面**收紧**（① 递归）+ 依赖触发的逃逸防线 | ✅ **采纳** | 「全量按文件名判红」一开即误红 41 个存量文件；依赖触发 ⇒ 零误伤且堵住真逃逸面 |
| 20 | D6 护栏 | G2 全 examples 按文件名硬判 + 批量改名清场 | ❌ 否决 | 波及十余处 CMake / MAP / 引用面，且把无关测试卷入 |
| 21 | 交付解耦 | **H1** canonical examples 场景交付**移出**本 ADR（归独立 change） | ✅ **采纳** | 该批示例**不依赖**本 ADR 的新库能力 ⇒ 混进验收四元组会把流族扩展验收绑在无关目录建设上 |

---

## 4. 后果 / 代价

### 4.1 正面

- ch-cpu 核 I/D 腿、bridge CPU 侧、fetch/data 单元外部访存腿、ch-stream mux 从**「无激励能力」**变为**可由业务场景驱动**（表 B 五行）。
- 覆盖面从形容词变成**可机判的台账**（精确集合相等 + 载体存在性 + 具名用例实跑 + (类,端口组) 划分守恒）。
- 期望侧**不恒绿**：L1 的 DUT 保持判据 + L2 的拓扑匹配期望 + 每族 DUT 侧负向夹具 ⇒ 能抓**硬件**缺陷，而非只自证测试设施。

### 4.2 负面

- **新增公开面** ⇒ 连带义务：流族公共头（**不登记** `example-only-headers.tsv`）· 新判据用例（负例 TU + 正例对照）· **新护栏脚本** `verify_ch_verif_coverage.sh`（+ `--self-test` + `ci.yml` + `guard-reachability.md`）· 护栏**收紧**（C1 尖括号洞 + C3 禁表 + 库内词法禁项）⇒ 收紧面**可能**误红既有写法 ⇒ 投毒自证必需。
- **traits 抽象 = 调试成本上升**（错误信息跨两层：traits → 内核 ⇒ 报错须同时带**面名**与**通道名**）。
- **CI 证据步改造**（逐 target + 手钉下界 + 清单完整性）⇒ CI 墙钟上升。
- 根 `AGENTS.md` **size 预算紧张** ⇒ 锚点变更**只原地改数字**，变更史落 `.rddf/checks/`。

### 4.3 风险

| 风险 | 触发形态 | 缓解 |
|---|---|---|
| **traits 过度设计** | 只服务 2 个消费者却做成通用框架 | D2 的泛化上限 = 覆盖表 A/B 既定流面所需的最小抽象；不得为表外假设面预建抽象 |
| **白名单被绕过** | 实现者图省事把 `ch-cpu` 头或 codec 拷进 `ch-verif` | 白名单命中集**逐字不变**（V1）+ C1 尖括号洞收紧 + C3 禁表 + **节点集合/扁平 Verilog 逐字节不变**（V8） |
| **恒绿（最危险）** | 期望由仿真输出回填 ⇒ DUT 没收到激励也绿 | 期望函数**拿不到 `Simulator&`** + L1/L2 分层 + 期望来源白名单 + 每族 DUT 侧负向夹具必红对照（V5） |
| **请求-响应通道套错不变量** | 跨 `A`/`DW` ↔ `R` 套「笔数相等」⇒ 必红 | L2 拓扑**四类**（bridge 与 core/fetch/data 分开，事实 ⑬） |
| **词法护栏被回调绕过 / 自毁** | traits 回调里读 `select`；或剥字符串后 include 路径消失 | traits **不持 `Simulator&`** + 禁 `.select` 成员访问 + include 检查**保留字符串**（V3） |
| **覆盖面静默扩大** | 新增 `ch-*` 组件带顶层 IO 面而台账未增行 | 覆盖台账**双向精确相等**（V9 / V10） |

---

## 5. Verification（可勾选验收判据 · 前瞻方法）

> 判据为**前瞻方法**（面向后续 implementation 的验收口径），非实测日志。编号 `V#` 待 change 立项后由 planner 回填为 change AC 序号。**判据细则以契约详文的 dated 流族节为准**。

- [ ] **V1（依赖白名单逐字不变 + 收紧到位）**：正向白名单配置与 ADR-104 §2.3 **逐字相同**；C1 对 `<ch-stream/...>` / `<bundle/...>` **判红**（尖括号洞已收紧）；C3 禁表含 `/include/ch-stream/` 与 `/include/bundle/`；C1/C2/C3 全绿 + `--self-test` 投毒必红 / 还原复绿。
- [ ] **V2（误绑编译期失败 · 三物理维度 + 固定 token）**：三类负例各 ≥1 个 compile-fail TU —— ① **面形状不符**（把整束端口结构当单通道三叶面）token `ch-verif-stream-face-shape` ② **角色方向不符**（把 DUT 输出侧绑 producer / 输入侧绑 consumer）token `ch-verif-stream-role-dir` ③ **叶位宽不符**（payload 宽度 ≠ traits 宽度或 > 64 / `valid`/`ready` 宽度 ≠ 1）token `ch-verif-stream-leaf-width`；每类用 `if constexpr (valid)` 包住成员访问 ⇒ **除该 `static_assert` 外零级联硬错误**；每类配**正例对照 TU**（**显式实例化被测方法** ⇒ 成员体真被编译）；token 检查 = **静态断言诊断行匹配**（**不含** `no member named` / `no matching constructor` 等形状硬错误诊断）。
- [ ] **V3（表 B 行 1–4 可驱动 + 可 grep 不变量）**：bridge CPU 侧（含 `fabric` 侧 `MemMappedResponder` 夹具）、核 I/D 腿、fetch/data 外部访存腿均可由流族角色驱动，期望来自**协议不变量或预装载/手推图案**（非仿真回填）；**grep 不变量**（**由既有护栏 `verify_ch_verif_oracle_whitelist.sh` 承载**，见 D6）：① **include 类**（**只剥注释、保留字符串** ⇒ 引号 include 的路径可见）库内**无** `ch-stream/` `bundle/` `ch-cpu/` ② **符号类**（剥注释与字符串后）库内**无** `.select` 成员访问 ③ 期望变量赋值右值**不含** `get_port_value(`（= 既有判据 ② `scan_expected_rhs`，扫描域 ①∪②）。
- [ ] **V4（B5 mux 可驱动 + 控制面归测试侧 + 越界语义）**：mux 数据面可驱动；`select` 由 `SelectScript` 给出；**脚本结构约束**：`StallScript` 只返回 ready 位且**不持 `sim`**、**禁改 `valid`**（⇒ 结构上不可能改 `select`/payload）；**ADR-100 调用方义务**有断言（stall 期 `select` 计划值不变）；**`N=3` + `select=3`** 期望 `out_valid=0` 且全部 `in{i}_ready=0`；**路由期望**用 producer 的 C++ 模型值算出并与 DUT `out_*`（`ch_out`）同拍比对。
- [ ] **V5（两层不变量 + 变异清单 + DUT 侧负向夹具）**：**基线先绿且握手计数 > 0**（未变异基线必须全绿 ⇒ 否则一个永远抛异常的坏记分板也能「转红」通过）；**每族 DUT ≥1 个 DUT 侧错误接线/行为夹具**（小 `Component` wrapper）：B1 = bridge 响应 `tag` 错一位；B2 = core `i_r` 的 `tag` 回错；B3/B4 = fetch/data 的 `r_in` 反压保持被破坏；B5 = mux `select` 偏置 +1 与 `in0/in1` 进线交换 ⇒ 同一套场景与手推期望在 **interpreter + Verilator 双后端**上**必红**；**变异清单 M1–M6**（每条 = 注入形态 → **指定异常 token** ⇒ **匹配方式 MUST 为子串匹配**（`REQUIRE_THAT(e.what(), Catch::Matchers::ContainsSubstring(token))` 或 `REQUIRE_THROWS_MATCHES` + `ContainsSubstring`）—— **禁**裸用 `REQUIRE_THROWS_WITH(expr, "token")`（本仓 Catch2 v3.7 该重载走 `Matchers::Equals` **全串相等** ⇒ 与带前缀的异常消息冲突）：**M1** producer 在 `ready==0` 期间改 payload ⇒ `stream-hold` · **M2** producer 在 `ready==0` 期间撤 `valid` ⇒ `stream-hold` · **M3** 双通道 scoreboard：非对称数据（A 通道 `[0x11,0x12]`、B 通道 `[0x21]`）+ 观测源通道错配（`observed_src_ch` = B 而 `expected_ch` = A）⇒ `stream-xchan`（**要求 scoreboard 携带通道句柄**，见 D3）· **M4** scoreboard 合成单测：提交序 `[a,b]` + 观测完成序 `[b,a]` + 按到达序出队 ⇒ `stream-reorder` · **M5** 已发生真实握手但记分板**漏记第 K 笔** ⇒ `stream-count` · **M6** 测试 hook 在 `submit(P)` **之后**篡改发往 DUT 的 payload（期望 FIFO 保留 `submit(P)` 原值）⇒ `stream-value`。**五个 token 两两互不包含**（`stream-hold` / `stream-xchan` / `stream-reorder` / `stream-count` / `stream-value`）⇒ 匹配器互不污染。**每条 MUST 先确认仍能编译；还原后 MUST 重建**（二进制也是状态）。
- [ ] **V6（扫描面 + 逃逸防线 + 正例对照）**：① 递归为 `tests/**/test_ch_verif_*.cpp` ∪ ② `examples/**/tests/test_ch_verif_*.cpp`；ch-verif 测试逃出扫描面 ⇒ **必红**（依赖触发，**只剥注释、保留字符串**）；**豁免 ≠ 免检**（豁免文件 MUST 含 0 个测试宏）；**不含** ch-verif 依赖的普通 examples 测试 ⇒ **绿**（正例对照，防误杀存量）；`--self-test` 六例齐备 + 还原复绿。
- [ ] **V7（双后端真实执行 + 手推锚点 + CI 逐 target 核验）**：新用例**按域分别注册**（根 `tests/` 用 `add_dual_backend_test(... TIMEOUT 600)`；examples 用**手工** `add_executable` + `set_tests_properties` 四件套（`LABELS "base;verilator_e2e"` + `RESOURCE_LOCK "verilator_backend"` + PATH env + `TIMEOUT 600`）⇒ **禁**在 examples 调 `add_dual_backend_test`）；verilator 半在**全部断言之后**调 `mark_verilator_ran()`；**CI 证据步逐 target 核验**：命令 MUST 含 `-V`（CTest 默认不输出通过用例的 stdout ⇒ 无 `-V` 则 marker 恒 0）；断言该目标日志内 marker 数 **≥ 手钉下界**（下界为 **CI 内写死的常数表**，**禁**由源码/二进制列表动态推导）；WARN-skip 检查 **大小写不敏感**且覆盖 `dual_backend_fixture.h` 的**全部 5 个分支**文案；CI 步同时校验「带 `verilator_e2e` 标签的 ch-verif target **均已登记**下界」⇒ 防新 target 漏挂；每个目标至少一组**手推固定字面量锚点断言** + 非零握手计数断言；**禁**以 `current_kind()` 改变激励序列或期望值。
- [ ] **V8（不恒绿 + 不产生硬件节点 · 双防线）**：① **正向**：接入流族角色后确有握手发生（计数非零）② **不变量**：绑定流族角色**前后**的 context 节点集合与扁平 Verilog 产物**逐字节相同**（sha256），并配 **1 次故意加 `ch_reg` 的投毒**证明该比对必红 ③ **静态负向**（由既有护栏承载，见 D6）：库内**无**业务魔数（≥16-bit hex 字面量）/ 器件与面专属符号（`ChCpu` `PacketChannelPayload` `ChStreamMux` `ChCpuMemBridge` `RamSlave` …）/ 硬件形态符号（`ch_reg<` `__io(` `ch_mem<` `ch_module<` `public ch::Component`）。
- [ ] **V9（覆盖面闭合 + 台账精确相等 + 载体真实）**：台账 `.rddf/checks/ch-verif-coverage.tsv` 的**表 B 行集**与 D1 表 B **精确集合相等**（非行数求和）；每行**载体列为具体 `.cpp` 相对路径 + 具名 `TEST_CASE` 全名**（**禁通配 / 禁「同上」/ 禁空**）⇒ 校验脚本核实载体文件存在 + 具名用例真实存在；表 C 排除项逐条带**类别 + 理由 + 机判式重开触发谓词 + 基线快照**（**禁 `—` 占位**）；**实跑**（`ctest --test-dir build --output-on-failure --no-tests=error -R "^<target>$"`）放 `ci.yml` 的 **build 之后**。
- [ ] **V10（覆盖面不被静默扩大 · (类,端口组) 划分守恒）**：清点域 = `include/ch-*/**` 中公开 `Component` 的 `__io` **端口组**（`include/ch-verif` 具名豁免）；判据 = 清点集 **(`__io` 所属类, 具名端口组)** 与「表 A ∪ 表 B ∪ 表 C 登记集」**精确相等**（类名归一：`ChStreamICache` → `ChStreamDCache`）⇒ 新增 ch-* 目录、缺失登记的类/端口组、别名未归一 ⇒ **必红**；**禁止**「N 个 `__io`」这类模糊计数（内部实现类**逐一登记**进表 C）；护栏 `scripts/verify_ch_verif_coverage.sh` + `--self-test`（未登记类 / 新增目录 / 台账多行或少一行 / 载体不存在 / 具名用例不存在 / 含通配 / 含「同上」/ 触发字段为 `—` / C2 谓词投毒 ⇒ 各必红）+ `ci.yml` 两处调用 + `guard-reachability.md` 登记。
- [ ] **V11（既有护栏不回归 + 文档/台账同步 + 按实变同步锚点）**：`verify_guard_reachability` · `verify_ch_verif_no_forbidden_dep` · `verify_ch_verif_oracle_whitelist` · `verify_product_lines` · `verify_example_test_wiring` · `verify_example_assertion_quality` · `verify_example_only_headers` · `verify_test_counts` · `verify_dual_backend_parity` · `verify_docs_links` · `verify_header_self_contained` · `verify_public_api_visibility` · `verify_rst_n_wiring` · `verify_input_port_required_registry` · `verify_interconnect_fabric_boundary` · `verify_interconnect_field_contracts` · `verify_no_duplicate_rv32i_headers` 全绿；**描述同步**（`include/AGENTS.md` · `docs/architecture/generic-interconnect-architecture.md` §10 · `include/ch-verif/AGENTS.md` · `ch_verif.h` · 契约详文 dated 流族节）完成；**按实际变动**同步受影响锚点 + 根 `AGENTS.md` 非锚点快照表（`tests/test_*.cpp` 数 · `non-perf` 数）**原地改数字**；`verify_agents_size.sh` 实测 ≤ 73,728 B。
- [ ] **V12（不关闭 ADR-104 §6② / §6③ · 机判三条）**：① 库内（剥注释与字符串后）**无** RNG token（`<random>` `mt19937` `uniform_int_distribution` `std::rand` / 词边界 `rand\s*\(`）、**无** AXI-Lite 通道信号词边界 token（`\b(awvalid|awready|wvalid|wready|bvalid|bready|arvalid|arready)\b` / `axi4_lite`）、**无** `PacketChannelPayload` 字样、**无** 测试侧 codec 支持头的**具名导出符号/文件名**（点名符号）—— 每条各有 `--self-test` 投毒负例（**由既有脚本承载**，见 D6）② ADR-104 §6② / §6③ 两行的**行文本内容**与当前版本**逐字相同**（**按文本比、不按行号** —— Amends ① 追加 dated 注行会使后续行号下移）③ change `proposal.md` 的范围段显式列出「不做 AXI4-Lite 协议驱动器 · 不做库内随机化发生器 · 不做功能覆盖率闭环选型」。

---

## 6. 已知残留 / 后续项

| # | 残留 | 触发条件 / 归属 |
|---|---|---|
| ① | **Flow 族**（表 C 行 C2） | 机判式重开谓词见 D1 表 C ⇒ 命中即**强制触发重开评审**；是否纳入由用户新裁决决定（**触发 ≠ 自动扩面**） |
| ② | **ch-cache / ch-dev 器件级完整示例**（X1） | **不依赖**本 ADR 的新库能力 ⇒ 归**独立 change**（ADR-104 语料侧；change `ch-verif-dev-cache-scenarios-2026-12`）交付 ⇒ **不计入**本 ADR 的表 B 求和口径 |
| ③ | **未来跨族复用** | 前提 = 目标边界已把 payload 打包为**单个 ≤ 64 bit** 的 `ch_uint`/`ch_bool` 叶端口；bundle 多叶 `ch_stream<T>`（`include/bundle/stream_bundle.h:21`）须由**调用方 HDL 打包夹具**转接；跨族桥接仍受 ADR-098 D2 与 `InterconnectCrossFamilyGuard` 约束 ⇒ **本 ADR 不放开跨族桥接** |
| ④ | **跨通道配对**（同一 DUT 的多通道 request-response 关联） | 归**测试侧** harness（带超时上界）⇒ 库内核保持**单通道、无事务语义** |
| ⑤ | **pack/unpack 接线** | 仍在设计头 / 调用点 ⇒ 本 ADR **不替代** |
| ⑥ | **协议层驱动器 / 随机化** | ADR-104 §6② / §6③ ⇒ **不关闭**、仍为后续项（V12） |
| ⑦ | **功能覆盖率闭环机制选型** | ADR-104 §6① ⇒ 不入本 ADR（属工具化决策）；与 D6 的**覆盖清单台账**（纯登记）**不是同一物** |
| ⑧ | **存量测试迁移** | 本批**不迁移**用例语义（同 ADR-104 §6④） |
