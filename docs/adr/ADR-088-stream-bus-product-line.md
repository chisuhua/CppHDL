# ADR-088 —— stream-bus 产品线：legacy full SoC 冻结为 golden，新 stream SoC 独立地址语义（并行轨）

- **Status**: **Accepted**（2026-12-09 起草 · 2026-12-10 双审闭合：oracle ×2（首轮 BLOCK 3B/4SF/1NIT → 复审判定 APPROVE）· critic ×2（首轮 REJECT 1B/8SF → 复审判定 APPROVE_WITH_CONDITIONS · mergeable: yes · 0 BLOCKER，新出 2 SF 与 NIT 已全部吸收进正文并登记）⇒ BLOCKER 全闭，转已决）
- **Date**: 2026-12-09（rev 2026-12-10）
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-086（Accepted · D1 只管 legacy full SoC）· ADR-087（Accepted · stream 引擎 EngineMS）· ADR-081（地址表派生守卫）· ADR-084（共口 mux）
- **关联 change**: `openspec/changes/archive/2026-12-11-stream-interface-hw-and-soc-2026-12/`（2026-12-11 归档）
- **AC 映射**: V1→A1 · V2→A2 · V3→A3 · V4→A4 · V5→A5 · V6→A6 · V7→A7 · V8→A8 · V9→A9（另 A10 = 文档同步 / A11 = 回滚；逐条见归档 change `proposal.md` 的 Acceptance Criteria）
- **审稿指针**: `.rddf/reviews/ADR-088-stream-bus-product-line.md`（oracle/critic 过程记录在此，正文不复制）

---

## 1. 背景与问题

ADR-087 交付的通用 stream 互连引擎 `EngineMS` 已 spec 合规并归档（change A + mapped-fixes + compliance）。价值兑现的本意是「让引擎进产品」。
但**就地替换** legacy full SoC（`rv32i_full_soc_top.h` 用 `AxiInterconnect4x4`）遇到硬冲突：

- **ADR-086 D1（Accepted）明文**：`0xF000_0000`（s2）**保持预留**（tie 0，不接设备）、`w2`/s2 **不得在本 ADR 下改作它用**、既有 **U6 判据逐字不受影响**。
  ⇒ 任何「把 s2 从预留挂死改成 DECERR」或「退役 U6」都属于**改已签批决策**，须另行修订 ADR-086。
- 同时，legacy full SoC 承担 **930 断言 DRAM + 7 L2 组件**等重回归面 —— 就地改它的爆炸半径大、且要同时动 ADR-086 + U6。

⇒ 需要一个**既不违反 ADR-086、又能让引擎进产品**的产品线决策。

## 2. 决策

### 2.1 **D1** = legacy AXI-native full SoC **冻结为 golden reference**（manifest 化）

- `examples/riscv-full-soc/` 的**地址语义 / 互连装配 / U6 判据**三面冻结；**仅接受 bugfix**。
- 冻结以 **golden manifest** 承载（不是「目录 diff 永远为空」——那与「允许 bugfix」自相矛盾）：
  - manifest 内容 = 基线 commit · 程序清单与固件哈希 · 手推期望值（含观测矩阵定义）· 允许变更面（bugfix 类别）；
  - bugfix 若改变**可观测行为** ⇒ MUST 在 manifest **显式登记期望变更并过审** ⇒ **禁止**用新输出反向刷新 golden；
  - D5 差分的通过判据 = 「与 **manifest 基线**一致」，不是「与当前 HEAD 恰好一致」。
- legacy 行为还依赖**共享传递依赖**（core / L1 cache / 库层 AXI 组件 / `rv32i_mem_map.h`）⇒ 这些面的行为变更同样受 manifest 重登记义务约束（仅冻结 examples 目录本身冻不住 oracle）。

### 2.2 **D2** = stream-bus 产品线 = **并行轨**（新装配），不就地替换 legacy

- 新建 **stream-native SoC**（新顶层 + 新地址表），与 legacy 并存；legacy 零回归。
- 装配 = 引擎 `EngineMS` + 各 IP 的 **stream 接口适配器**（见 D4）；**不改写 IP 内部**（TCM/cache/core/外设按其既有端口面原样复用）。
- 产品线装配范围：**SoC 级**（stream full SoC）+ **IP 级第二形态**（full 核复合体 `Rv32iFullCoreTop` · 117 端口面的 stream 装配）+ **IP 级第三形态**（**mini stream 变体** `StreamRiscvMini`：既有 cache/TCM/core 件 + 引擎 + 适配器的**新顶层重装配**）⇒ 三者共用同一套适配器契约，均**在本 ADR 范围内**（mini 变体交付次序可后置）。
  mini 线既有 `Rv32iCoreTop`（TCM 直连 · 无对外 full 面 · ADR-078 D1）**零改动**、其 golden 不动 ⇒ 「变体共存」= 线内**新装配形态**而**非第三条产品线**，不触发 ADR-078 修订；若实施中发现该口径承重不住（变体被判为产线扩张）⇒ 按 design_drift 交回，不静默扩面。新顶层端口取舍归设计步。判据 = V9。

### 2.3 **D3** = **stream SoC 的地址语义独立于 ADR-086**

- **派生口径**：stream 表由 `rv32i_mem_map.h` 派生**区域基址/容量**，**不继承**其 `kReserved` 的 legacy 路由语义（tie0/挂死）；两表的「故意差异」逐段显式登记。
  断言分工（ADR-081 D1 判据唯一）：① 派生断言 = stream 表逐段 `static_assert` == 库层表（形态同 `full_soc_interconnect_map.h:47-58`）；② 重叠/合法性守卫 = **复用** `FullWindowDesc` 类作用域 `static_assert`（`stream_interconnect.h:139-142`），**禁写第二份判据**。
  ⚠️ `rv32i_mem_map.h:114-119` 把「`0xF000_0000` ⇒ s2 路由但无响应」写在**共享库层表**注释里 ⇒ 关联 change MUST 携带 dated 订正，把该句显式限定为「**legacy full SoC 装配语义**」（文档义务，不改库层地址数值）。
- **预留段不建死从口**：`0xF000_0000`（及任何「无设备」段）**不进窗口表** ⇒ 由引擎 ERR 档自应答 ⇒ **DECERR**（总线级不挂死）。
- **硬不变量（编译期）**：`FullWindowDesc<Map>::N == EngineMS::S`。
  `decode` 未命中返回 `N`（`stream_interconnect.h:146`）而引擎判 `mapped=(tgt!=S)`（`stream_interconnect_s6.h:98/300`），且现库仅断言 `N>=1` ⇒ 哨兵错位是**静默错路由**：
  - `N<S`：未命中值恰为合法从口下标 ⇒ 未映射访问被该从口按 OKAY 接收（例：删 `kReserved` 后 `N=3` 而 `S=4` ⇒ 落 s3=L2；L2 恒回 OKAY〔`full_soc_l2.h:232,308`〕且地址回绕〔`:192-196`〕⇒ **静默写坏主存**）；
  - `N>S`：未命中不对应 ERR 判据 ⇒ 可能回到挂死；命中下标恰为 `S` 的窗口又会被误判未映射。
  ⇒ stream 装配 TU MUST `static_assert(N==S)` + 配 `N<S`/`N>S` **编译失败反例**（V8）。
  （长期修法 = `decode` 返回 `{target,mapped}` 从类型上解耦哨兵 ⇒ 立为改进 backlog，不占本线范围。）
- **MMIO 裁定（本 ADR 拍板，不留装配阶段二义）**：stream SoC = **单一 EngineMS 统一路由**——
  核 pre-cache MMIO 分流（axil Lite master）经 `LiteAdapter` 作 M 口；Lite 外设（首个 = `AxiDmaLiteRegs`）经 `LiteAdapter` 作 S 口；已实现外设段进 stream 表（4 KiB 二次幂窗 · 基址对齐），未实现 MMIO 段**不进表** ⇒ 与其它未映射段同走 ERR ⇒ DECERR。
  **不继承** legacy「独立 `AxiLiteCrossbar` + Lite 地址表」的双路由真相结构。
  ⚠️ 本条与 oracle 首轮建议（保留 Lite 互联原样）**相左**，采择理由与复审通道：产品线目标 =「单一 stream 装配真相」；Lite-on-engine 语义已由归档判据覆盖（fixtures `l1_lite_1x1`/`l2_lite_2x2`/`l3_lite_2x7`/`b4_lite_prot`）；外设迁移的增量验证面由 V7 单列。若 V7 实施期判据失控 ⇒ 记 design_drift 交回，**不得**静默回退成双互联。
- **总线语义与 ISA 可见后果分离**（防口径混淆）：
  - **总线层**：未映射 ⇒ DECERR 响应完整（逐拍响应码 + 末拍 + ID 回显 + B 保持）⇒ 可探针判（V3）；
  - **ISA 层（按 ADR-071 v1.3（Accepted）钉口径，总线/ISA 后果分离）**：
    - **数据侧**：core 的 `r_resp` 无消费者（D-L1 填充只取 `r_data`，完成无条件置 valid，`d_cache_sync.h:217-228`）⇒ 数据侧 DECERR **不进 ISA**（静默脏数据，不 trap）= 已知边界；
    - **取指侧**：引擎 ERR 读 `rdata=0`（`stream_interconnect_s6.h:286,411`）⇒ I-L1 填 `0x0000_0000` 且填通路不消费 `r_resp`（`i_cache_sync.h:213-222`）⇒ opcode `0x00` = 未知 ⇒ `illegal_reason=2`（`rv32i_decoder.h:279-284`）⇒ **按 ADR-071 v1.3 陷入**（写 `mepc`/`mcause=2` + PC→`mtvec`，`ExceptionUnit` 已接线于 `rv32i_full_pipeline.h:188,631`，**零 core 改动**）⇒ 终态随 `mtvec`：指向有效 handler ⇒ handler 执行；否则**反复陷入 = trap loop**（总线仍活性，非挂死、**非冻结**）。
    - ⇒ 本 ADR 的「不挂死」主张**限定于总线协议活性**；取指侧的 ISA 后果以 ADR-071 v1.3 为准（本 ADR 不新设、不豁免），数据侧 DECERR 的 ISA 可见性仍登记为已知边界（trap 通路对数据侧无覆盖，补它属 core 内部改动 ⇒ 另立决策）。

### 2.4 **D4** = 装配形态 = **薄 wrapper / 适配器** + **逐字段判别义务**

- 符合 **ADR-087 D3.1 + D5**：产品面每 (M,S) 一个薄 wrapper，**端口结构体（`FullMasterPorts`/`FullSlavePorts`）MUST 在宿主 `__io` 内**（文本护栏可见）；⚠️ 被禁的是「端口结构体**脱离 `__io`** 的局部装配」　⚠️ **2026-12-12 dated 术语澄清（architect · 无决策变更）**：本条的「端口结构体」= 成员**本身即** `ch_in`/`ch_out` 节点
　⇒ ⇒ **不**属 ADR-062 §2.6 所禁的「bundle / `ch_stream`」（成员**不是**端口）⇒ ⇒ **两条 ADR 不冲突**；
　**判定口径 =「全部递归叶子均为 `ch_in`/`ch_out` 节点」；混合叶子聚合不在本次澄清范围。本段仅区分既有端口结构体与非端口 bundle，不新增任意嵌套聚合的发射能力承诺。**
　⇒ ⇒ **方向参照**：`ch_in`/`ch_out` 的方向以**持有该 `__io` 的 wrapper** 为参照；`FullSlavePorts` 是 `FullMasterPorts` 的**镜像**（成员方向相反 · 各自相对其 holder 成立）。
　⇒ ⇒ 跨 ADR 指针（**四载体互相引用**）：**ADR-062 §2.6** · **ADR-087 §2.3 D3** · 用户指南 **D1**。
——引擎本身按 ADR-087 D5 就是宿主 `describe()` 内被内联组合的 helper，二者不矛盾。
- `FullAdapter` 照 `LiteAdapter` 对称构造：signals/ports 的 `=` 是**节点 rebind**（引擎 build 内 `m[i]->awready = …` 同款性质）⇒ **输入侧在 build 前、输出侧在 build 后**；`FullMasterPorts` 无 prot 字段而引擎对 prot 用 `if constexpr(requires)` 守卫 ⇒ Full-Ports 直喂合法，Lite 腿的 prot 由 `LiteAdapter`（signals 面）承载。
- **逐字段契约表**（适配器交付物的一部分）：每个被适配 IP 的每字段标「**转接 / tie / 生成**」三态 + 每个 tie 与 len 类转接字段配**行为反例**：
  - D-L1 腿（22 根 · 无 ID · 无 B）：`bready` MUST tie **1**（引擎 `b_fire = act & bv & m[i]->bready.impl()`，`stream_interconnect_s6.h:197` ⇒ tie 0 ⇒ `act` 永不清 ⇒ 写侧永久锁死）；`awid/arid/wid` tie 0；**`ar_len=3`（4 beat）/`aw_len=0`/size/burst 是 IP 驱动的输出 ⇒ MUST 转接**（误 tie `ar_len=0` ⇒ 行填充退化 ⇒ 挂死级）；
  - I 腿（29 根 · 4 位 ID · 无 `w_id`）：`wid` tie 0，其余含 `bid/rid` 回显全转接；
  - 外设（Lite 19 根）：既有 `LiteAdapter` 零改动复用；
  - **DMA 数据面腿（裁定 = 不上引擎）**：`AxiDma` 写通道 → 核 `dma_*` 口 → 核内共口 mux（ADR-084 D1=B 串行化 fetch/DMA）、读通道 → `srcslave` 直连，与 legacy 装配同型 ⇒ **ADR-084 决策不变**。「DMA 腿上引擎」= 本线**非目标**（那会把共口仲裁主体从 mux 换成引擎 per-slave ⇒ 需 ADR-084 dated 订正 ⇒ 另立决策）。

### 2.5 **D5** = 验证 = **golden differential**（manifest + 观测矩阵 + 读回签名）

- **结论收窄**：差分是「**互连 + 适配器层**」的回归证据。两线共享 core/L1/TCM/固件语料 ⇒ **共同缺陷被继承**（parity 结构性失明）⇒ 差分**不是**端到端正确性证明；手推期望 + 变异自证义务独立于差分、继续有效。
- **激励 = 共享语料单一真相**：两线 TB MUST 复用同一份固件 + 同一份手推期望 + 同一参数化 harness（禁复制 930 断言各自演化）；语料 **MUST NOT 访问 `kReserved` 段**（在激励层排除——不能先让 legacy 挂死再从比较中掩掉）；其它故意差异逐段登记 manifest，排除面**不得自动扩大**。
- **按程序的观测矩阵**（取代统一「逐值」表述）：`程序 | 固件哈希 | 观测量 | 关系（精确/下界/集合） | 完成条件 | 超时上限 | 配套变异`。
  - 每条写路径 MUST 有**落点证据**：`store_count` 是核提交事件、对路由盲（D-L1 write-through 在 AW 握手即报 ready），**不是写成功证据**；既有语料最后一条 store（字 11）后直接自环无读回 ⇒ 新语料 MUST 补「最后 store 读回哨兵」或 test-only 总线事务监视，并配变异「**删除末次 store 的 W 拍 ⇒ 该判据必红**」；
  - 时序敏感程序（如 DMA boot 轮询）只断言**下界/集合关系**；完成条件 = 「到达手推终值 **且** 连续 K 拍稳定」；`kCycles` 定义为**超时上限**（防「跑大到通过」的自我调节判据）。
- **并发差异**：legacy 全局 grant-hold 串行化 I/D；引擎 per-slave ⇒ 取指与 D 访问可并发 ⇒ 停顿拍数变 ⇒ 差分不用逐拍等价（已由完成条件 + 超时语义承接）。

### 2.6 **D6** = 验证边界与登记义务

- 交付 wrapper 的 `rst_n` 进 `.rddf/checks/input-port-required-registry.md` + `COMPONENTS_W_RST_N`（派生清单，不能手加）；SoC 侧 `rst_n <<= !ext_rst` **单次取反**，wrapper 内禁再取反。
- ⚠️ 已知发现缺口：登记表 R2 只扫 `include/**` ⇒ 交付 wrapper 若落 `examples/**` 则登记/护栏覆盖面 MUST 在设计步裁定（扩扫描面或指定落点），不留「注册了但扫不到」形态。
- DECERR→ISA 数据侧不可见、取指侧 = 陷入/trap loop（ADR-071 v1.3 既有语义）、L2 固定 OKAY（已映射段行为，`full_soc_l2.h:232,308`）= **已知边界**，本线不修；取指侧判据**落在 V3 联动判据**（本线不新增 ISA 判据，复用 P6-3 框架）。

## 3. 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A 就地 cutover legacy**（改 `AxiInterconnect4x4` 装配 + 退役 U6 + s2→DECERR）| ❌ **拒**（以 D1 前提成立为条件，见下行）| 踩 **ADR-086 D1**（须走已签批 ADR 修订流程）；爆炸半径覆盖 930 断言重回归面。**B 成立的显式前提**：① legacy 需长期保留为独立 golden/产品线；② 双份维护成本已被接受。若前提塌（例：预留挂死确认无外部兼容义务且可正式修 ADR-086），「单产品线」（= 受控修订后的 A）会被重开——那是独立修订决策，不在本并行轨内。 |
| **B 并行轨**（本 ADR：legacy 冻结 golden + 新 stream SoC 独立语义）| ✅ **采纳** | 无 ADR-086 冲突（新 SoC = 新决策）· legacy 零回归 · manifest 差分 · 增量推进 |
| **C 缩 legacy 窗口表**（4→3 窗口，让 w2 未映射→DECERR）| ❌ **拒** | `AxiInterconnect4x4` 硬编码 4 窗（`static_assert`）⇒ 缩表破可编译性；本质仍改 legacy 语义（踩 ADR-086 精神）；参数化后即「成本更高的 A」 |
| **D2 形态范围：纳入 mini stream 变体 vs 不纳入（另立）** | ✅ **纳入**（本 ADR IP 级第三形态）| 用户交付计划已列 `StreamRiscvMini`；mini 既有 golden 零改动 + 「变体≠产线」口径由 D2 钉死（承重不住 ⇒ design_drift 交回）；判据单列 V9，不并入 full 线差分 |

## 4. 后果 / 代价

**正面**：
- 引擎进产品且**不触碰** ADR-086 / legacy 重回归面 ⇒ 风险可控。
- legacy golden（manifest 化）⇒ stream SoC 有独立判别力，且 golden 可复现（基线钉死）。
- stream 线内部单一表 + 单引擎 ⇒ 消灭本线自身的「两份路由真相」。

**负面（必须正视）**：
- **重复维护**：两套 SoC 装配 + 两套地址表 + 两线 TB，另加 IP 级两个 stream 形态（full 核复合体 / mini 变体）⇒ 前提是 D1 冻结生效 + D5 共享语料单一真相（否则重复吃掉收益）；
- **每 IP 一个 stream 适配器**：`FullAdapter` 为新增代码面，tie/转接错误是主要缺陷族（D4 逐字段契约 + 反例是对冲手段，不是消除）；
- **MMIO 迁移到引擎**（D3 裁定）= 相对 oracle 建议的增量验证面（V7），且构成两线又一处「故意差异」；
- **两份路由真相（跨线）**：stream 表与 legacy 表的派生关系靠编译期断言钉，差异登记进 manifest，否则漂移。

**风险**：
- 适配器 tie 漏 / 转接漏（`ar_len`、`bready`、ID 回显）⇒ 由 V4 逐字段反例覆盖；
- 并发度变化（per-slave vs 全局 grant-hold）改变停顿拍数 ⇒ 由 D5 完成条件 + 超时语义承接，不用逐拍等价；
- golden 漂移（legacy 共享依赖变更使 manifest 基线失效）⇒ 由 D1 重登记义务覆盖；
- **取指未映射 ⇒ 重复陷入（trap loop）**成为本线新增可观测形态（相对 legacy 的挂死）⇒ 由 V3 联动判据钉死，禁误读为挂死或冻结；
- 「stream 接口版 IP」被误解为「重写 IP 内部」⇒ D2 已钉死 = 仅适配器/装配。

**回滚路径**（并行轨核心卖点 = stream 线可独立退场）：
- stream 线全部新资产（新 SoC/IP 顶层、`FullAdapter`、stream 表头、判据/TB/台账条目）删除即回滚 ⇒ **legacy 与主 spec 零变化**（装配未触碰 legacy 文件）；
- 引擎族既有资产（`EngineMS`/`FullWindowDesc`/`LiteAdapter`）为归档交付物，回滚时**保留**（fixtures 消费者仍在）；
- 唯一不可逆面 = 库层文档订正（`rv32i_mem_map.h` dated 注释、AGENTS 段）⇒ 均为纯注释/文档，语义上不依赖 stream 线存续。

## 5. Verification（前瞻验收判据 —— 可勾选；实施后逐条回填 · AC 映射见元数据）

> **2026-12-17 回填**：V1–V8 已满足并勾选（关联 change 已归档；验收报告轮 2 见
> `.rddf/reviews/stream-interface-hw-and-soc-2026-12-verify.md`）。**V9 保持不勾选**：
> 行为面 PASS，但层次化产物面经用户裁决 2026-12-11 分期（A9 记 PARTIAL，扁平产物已落）；
> A11 回滚机械判据亦为显式缓办登记。

- [x] **V1** golden manifest 生效：基线 commit + 程序/固件哈希 + 期望矩阵 + 允许变更面齐备；legacy 三面（地址语义 / 互连装配 / U6）对基线 diff 为空。**基线 = manifest 登记态**；登记态随**已过审**的行为变更型 bugfix 推进（逐条登记 + 禁反向刷新），⇒ V1 恒对「最近一次登记态」判定，不随 HEAD 漂移、也不因已登记变更而恒红。**diff 机械对象 = manifest 记录的基线 commit**（字段定义 MUST 含「基线 commit + 已登记偏差清单」两列，已登记偏差单列比对，不得由护栏实现者自选 diff 对象）。
- [x] **V2** stream SoC 差分 = 共享语料（同固件同期望同 harness）在 manifest 基线上的观测矩阵逐程序成立：写路径全部带落点证据（读回哨兵或总线监视）；「末次 store W 拍被删 ⇒ 红」变异通过；语料不含 `kReserved` 访问。
- [x] **V3** 未映射 DECERR **穿透实际交付 wrapper / FullAdapter 路径**（非仅引擎 fixture）：4-beat 读（`arlen=3` ⇒ `arlen+1` 拍、每拍 DECERR、末拍 `rlast=1`、ID 回显）；写（末 W 拍被收后才产生**保持型** B）；`0xF000_0000` 段 + 未实现 MMIO 段同形态；总线面无挂死。
  **联动判据（ISA 侧既有语义 · 复用 P6-3 判据框架）**：取指落未映射段 ⇒ `dbg_illegal_reason=2` + `mepc`/`mcause=2` 写入 + PC→`mtvec` 重定向可观测（终态 = handler 执行或 trap loop，**非冻结非挂死**，ADR-071 v1.3）。
- [x] **V4** 装配形态：薄 wrapper、端口结构体在 `__io` 内（护栏可见）、非「脱离 `__io`」内联；D4 逐字段契约表交付（**基线根数：D-L1 腿 22 / I 腿 29 / Lite 外设 19**，`rv32i_full_core_top.h:157-234`）+ 每个 tie / len 类转接字段带行为反例（`ar_len` 误 tie ⇒ 红；`bready` 误 tie ⇒ 红）。
- [x] **V5** rst_n：交付 wrapper 完成登记（落点覆盖 D6 缺口裁定）+ **对交付 wrapper 本身**做在途复位测试（非 fixture 代验）+ R3 判别变异自证。
- [x] **V6** 产物面：扁平与层次化两种产物（`--emit-rtl` / `--emit-rtl --hierarchical`）经**同一独立 SV TB** + 固定判据集（显式 checks/fails）+ 顶层端口表 == 手推期望集 + 层次化非退化判据（≥2 module 含根）；台账同步。
- [x] **V7** MMIO 迁移面：`AxiDmaLiteRegs` 经引擎访问语义不变（boot 程序轮询量按**下界**断言）；未实现 MMIO 段 DECERR；D 访问与取指跨从口并发（per-slave 仲裁行为证据）。
  **「失控」可判定定义**：① 需要修改本判据口径（程序清单 / 观测量 / 期望关系）⇒ 即刻 `design_drift` 交回 architect；② 同一判据修复重试 >3 轮仍红（与 verifier 预算对齐）⇒ 同上。**禁止**在实现侧静默回退成双互联。
- [x] **V8** 编译期守卫：stream 装配 TU 的 `static_assert(N==S)` 生效；`N<S` / `N>S` 两个反例文件编译必红（投毒即判别力自证）。
- [ ] **V9** mini stream 变体（`StreamRiscvMini`）：① 复用同一 `FullAdapter`/`LiteAdapter` 契约（零新增适配形态）；② 差分 = mini 线既有 golden 程序在共享语料 + 读回签名上按 D5 观测矩阵成立（不并入 full 线差分）；③ `Rv32iCoreTop` 既有文件与 golden 判据 diff 为空；④ 产物面同 V6 结构（两形态 + lint + 固定判据集）。

## 6. 已排除的替代方案

- **改 ADR-086 统一预留行为 / 单产品线收口**：不采纳为本线前提；§3-A 已写明重开条件（B 的两个前提任一不成立 ⇒ 独立修订决策），不在本并行轨顺手做。
- **就地 cutover + 缩表 / s2 接 DECERR 从件 / 内联装配**：见 §3 A/C 与 D4，均拒。
- **保留 Lite 互联原样（oracle 首轮建议）**：未采纳——裁定与理由见 D3 MMIO 段；复审通道 = V7 失控时 design_drift 交回。
- **数据侧 DECERR→trap（ISA 可见化）**：取指侧已按 ADR-071 v1.3 陷入（既有通路，零改动）；**数据侧**可见化需改 core 内部（`r_resp` 消费者 + 行 valid 门控），超 D2 边界 ⇒ 登记为已知边界，另立决策。
