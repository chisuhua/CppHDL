# ADR-092 —— 通用可插拔互连：分层边界与协议无关规范事务模型

- **Status**: **Accepted**（2026-12-17 用户签批 · metis 已吸收 · oracle 复审 APPROVE · critic 第 1 轮 REJECT（1 BLOCKER）→ 修订 → 复审 **APPROVE**（BLOCKER 闭合 · mergeable: yes））
- **Date**: 2026-12-17
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-042 D5 · ADR-008 D2 · ADR-054/056 · ADR-087/088（stream-bus）· ADR-091（chlib stream 与 Bundle 约束）· 主题文档 `docs/architecture/generic-interconnect-architecture.md`
- **关联 change**: `openspec/changes/archive/2026-12-18-generic-interconnect-architecture-2026-12/`（**已归档**）
- **AC 映射**: V1→A1 · V2→A2a/A2b/A2c/A2d · V3→A3 · V4→A4 · V5→A5 · V6→A7/A8
- **审稿指针**: `.rddf/reviews/ADR-092-generic-interconnect-layering-and-canonical-model.md`
- **与既有 ADR 关系**: 不修订 ADR-087/088/091；新增层独立并行；不越出 ADR-091 D3.1 Bundle 支持面。

---

## 1. 背景与问题

- 现有 `stream-bus`（ADR-087/088）的 `EngineMS` 只服务 AXI4 Full / AXI4-Lite，且硬编码 AXI4 字段；
  `LiteAdapter` 只是 Lite→Full 信号归一。
- `chlib` 的 `ch_stream<T>` 与组合子（ADR-091）是协议无关的握手/缓冲/路由/仲裁原语，但缺少
  「协议 ↔ 规范流」适配层与协议无关事务/包模型。
- 用户目标（2026-12-17）：**通用可插拔互连 + 自定义 NoC 协议**；能力清单指**互联协议接口**
  （AXI4-Stream、CHI、TileLink、Wishbone 等），**不含**路由算法等 NoC 能力；架构前期统筹所有协议、
  实施分期；CHI/TileLink-C 只做接口适配但预留将来一致性引擎路径；新层独立并行，`stream-bus` 保存不动。

**难题**：协议差异是结构性的（AXI4-Stream 无地址/响应；Wishbone 单拍；CHI/TileLink 多通道反压）。
统一成「AXI 式大结构体」会静默错映射；每协议各写引擎则无复用。

## 2. 决策

### 2.1 **D1** —— 三层分层；核心协议无关、协议差异收敛到 L2 适配器；新层独立并行

- **L0** = 既有 `ch_stream<T>` 及组合子（不改语义）；
- **L1** = 协议无关 Fabric Core（规范 profile + 通用交换/静态译码/仲裁/缓冲/错误应答）；
  **L1 引擎 = 类模板 helper（非 `Component`，ADR-087 D5 先例）**；
- **L2** = 每协议薄适配器（端口 ↔ 规范流；协议特有通道汇合/拆分/保序/字段映射可放 L2；
  **通用路由/仲裁策略不得放 L2**）。
- **目录落点**：`include/interconnect/canonical/**`（规范 profile 类型）· `include/interconnect/core/**`（L1）·
  `include/interconnect/proto/<proto>/**`（L2）· `include/interconnect/window_desc.h`（中立窗口描述符）·
  公共聚合头 `include/interconnect.h`。
- **L1 MUST NOT 出现具体协议字段名或协议分支**（按 `include/interconnect/canonical/**` 字段表派生词表扫描）；
  L1 不提供**路由算法**（路径计算/自适应/VC 分配）；L1 只做**单跳静态译码交换**，不是多跳 NoC fabric；
  自定义 NoC 路由策略由使用方在 L1 之上的独立组合实现。
  **⚠️ 2026-12-25 dated 修订（architect · 无其他决策变更 · 依 [ADR-101](ADR-101-interconnect-fabric-and-noc-layers.md)）**：
  ① D1 上文 L1 形态句「L1 引擎 = 类模板 helper（非 `Component`）」**保持有效**，另**新增一档**「**装配层（`include/interconnect/fabric/**`）= `Component`**」
  （`core/**` 仍 helper-only、不得出现 `__io`；`fabric/**` 属装配档而非 L1，只组装 L1+L2、不自实现协议语义/多跳路由）；② 「目录落点」**新增第 4 个子目录档**
  `include/interconnect/fabric/**`（装配层），并说明 `include/noc/**`（多跳路由层）是 **L1 之上**的独立目录（不属 interconnect 的三层）；
  ③ 「单跳静态译码交换」的**「静态」仅指路由映射静态**（MemMapped 即地址窗口表）—— 实测 L1 的 **MemMapped 引擎**含 **per-slave 动态 grant +
  轮转指针防饿死**（`include/interconnect/core/mem_mapped_core.h:57-75,137,278-284,347,512-518`；ADR-092 D3 ②/⑨），**仲裁是动态的**；其余句不变。
- 现有 `EngineMS`/`FullAdapter`/`LiteAdapter`/`StreamFull*Top` **保存不动**，不包装旧引擎；既有 AXI4/Lite
  接入新层非既定承诺（若做另立 ADR/change）。
  **⚠️ 2026-12-18 dated 修订（architect · 无其他决策变更）**：上句「既有 AXI4/Lite 接入新层非既定承诺」
  已由 [ADR-094](ADR-094-real-protocol-adapters-and-axi4-family.md) **部分取代**（新层独立重实现 AXI4 Full/Lite，
  与旧 `include/axi4/**` 并行不包装；其余句不变）。
- **ADR-082 触发裁定**：ADR-082 的「新增互连组件触发修订」限定于 AXI4 互连组件（`include/axi4/**`）；
  本层协议无关、不改 AXI4 从口面 ⇒ **不适用**（若将来新增 AXI4 组件仍按原规则触发）。
- 边界：单时钟域（ADR-008 D2）；顶层端口平铺（ADR-042 D5）；接口级适配不声称协议合规认证。

### 2.2 **D2** —— 规范模型 = **三类 profile 家族**，具体拓扑与字段语义钉死

> **字段表载体**（唯一真相，owner = 关联 change 首批实现交付）：
> `canonical-field-registry` = `.rddf/checks/interconnect-canonical-fields.md`
> （schema：profile | stream | field | width | 是否必填 | 编码/保留位 | 说明），定义规范字段集、枚举编码与保留位宽；
> 适配器 tie/转接契约表（`.rddf/checks/interconnect-adapter-field-contracts.md`）引用它但不重复其内容。

#### (a) **MemMapped**（读写方向与命令/数据通道分离）

规范流（每 master/slave 端口一组，**读/写各自独立仲裁与在途**，单 outstanding **按方向**计、按序）：

| 流 | 字段（Bundle，叶子为 `ch_uint<N>`/`ch_bool`） |
|---|---|
| `rd_req` | `addr`, `opcode`, `size`, `len`(beat 数-1), `burst`(INCR/FIXED；WRAP 首期不支持), `id` |
| `rd_beat` | `data`, `resp`, `corrupt`, `id`, **`last`**（必填） |
| `wr_addr` | `addr`, `opcode`, `size`, `len`, `burst`, `id` |
| `wr_beat` | `data`, `wstrb`, **`last`**（必填） |
| `wr_resp` | `resp`, `corrupt`, `id` |

- **`opcode`** 为规范字段（固定宽度 `ch_uint<N>`，编码/保留位登记 `interconnect-canonical-fields.md`）：
  语义值如 `Get/PutFull/PutPartial/Hint/Arithmetic…`；无 opcode 概念的协议（AXI/Wishbone/AHB）按通道语义
  tie 对应固定值（`rd_req`→Get、`wr_addr`→Put；PutFull/PutPartial 由 `wstrb` 区分）并登记；TL-UH 的 Hint/Arithmetic/Logical
  经 opcode 字段承载（首期仅 Get/Put 实现，其余延后）；受支持 opcode 集合为编译期配置；**运行期不支持的 opcode** 不得静默当 Get/Put ⇒ 走显式失败应答：
  读回 `len+1` 拍 `Resp::DecErr`（末拍 `last`）；写收完 `wr_beat` 末拍后置保持型 `wr_resp` `Resp::DecErr` 至握手。
- 命令（`wr_addr`）与写数据（`wr_beat`）**分离**（对齐 AXI AW/W 解耦）；**W 先于 AW 契约**：
  L2 持有 ≥1 拍 skid 缓冲（默认 1，模板参数可配，上限策略写入字段 contract 表）：W 先到 ⇒ 入 L2 缓冲；
  缓冲满 ⇒ 拉低写数据输入 ready（反压 master）；缓冲拍仅在 `wr_addr` 被 L1 接受后按序释放给 L1；
  缓冲深度/满时反压拍/释放拍点须在 pilot 前**手推成表**（不得从仿真反推）。
- **写平面完成判据分两处**：① W 数据平面解复用路由锁保持至 `wr_beat.last` 握手；
  ② 写事务 `active`/路由保持与 per-slave 仲裁指针轮转 MUST 至 `wr_resp`（B 类响应）握手完成
  （与 ADR-087 D2/D4 一致；按通道语义，不依赖上游已知长度）。
  `wr_resp.corrupt`：无 corrupt 概念的协议（AXI/Wishbone/AHB）由 L2 tie 0 并登记字段表。
- `resp` 封闭枚举（编码见 `interconnect-canonical-fields.md`）：`Okay / ExOkay / SlaveErr / DecErr / Retry / Denied`；
  `corrupt` 为独立 1 位；`opcode`/`resp`/`burst` 在 Bundle 内 MUST 用 `ch_uint<N>` 承载（`opcode` 为不透明规范值，语义映射只在 L2/字段表）
  （C++ `enum class` 不能作 ADR-091 D3.1 叶子），预留编码位在字段表登记。
- 固定字段在协议中不存在的（如 Wishbone/AHB/Avalon 无 `id`、无字节道协议缺 `wstrb`）⇒ 在适配器字段契约表
  **逐项登记 tie**（如 `id=0`）并配反例测试；不得因「字段固定」而漏登记。
- 窄传输：`size` = log2(每拍字节数)；字节道由 `addr` 低位与 `wstrb` 对齐（规则写入字段表）。
- **首期范围**：单拍或 INCR/FIXED；**WRAP**、**AHB-Lite / Wishbone classic 的突发重建**（依赖逐拍 `HTRANS`/`cti-bte`）
  显式**延后**；单拍协议请求 burst ⇒ 编译期拒收。
- **宽 payload**：规范流内部可 >64 位；顶层端口 >64 位受 Verilator 后端约束 ⇒ 需拆分并配产物面测试；
  `stream_width_adapter` **仅用于无内联头的纯数据 beat**（先 pack 会碎头/丢 framing）。

#### (b) **StreamLink**（纯流）

- `ch_stream<LinkBeat>`：`payload` + 模板参数选择的可选 sideband（`last/keep/strb/user`）；`TLAST` 是显式 sideband。
- **多拍/分帧（AXI4-Stream profile）MUST 带 `TLAST`**；无 `TLAST` 的连续流列入**显式排除项**（仅单拍语义可用）。

#### (c) **PacketChannel**（**按通道角色参数化的独立通道集**，不是单一万能 `Packet`）

- 每通道独立 `ch_stream<Payload_c>`；`Payload_c` 只含该通道真实字段（例：TL-C Channel E 仅 `sink`；
  CHI RSP/SNP 无 `data/size`）**+ 强制规范字段：路由键 `dst`（L2 按通道/方向映射填充）+ `opcode`（固定宽度
  `ch_uint<N>`，编码/保留位登记 `interconnect-canonical-fields.md`，为 CHI/TL-C 操作码与将来一致性 opcode
  命名空间预留）+ 强制 `last`**。
- **各通道独立仲裁/缓冲；禁止跨通道共享单 outstanding 锁**；反向通道（B/C/D/E、SNP/RSP/DAT）在正向阻塞时
  MUST 能独立推进（死锁自由为契约）。
- CHI 适配边界 = **协议层包接口**（链路层 credit/retry/CRC 不在本期；若接 credit 链路层需另做 shim）。
- 扩展头通过唯一模板参数 bundle `ExtraHeader` 注入（固定宽度、受 ADR-091 D3.1 约束）；Core 只透传。
- L2 可把自定义/扩展头字段**纯字段映射**到规范 `dst`/`opcode`（路由算法仍在 L1 之上）；L1 不解释其余扩展字段。

#### (d) 通用约束

- **物理表示**：所有规范 bundle MUST 满足 ADR-091 D3.1（`bundle_base` + `CH_BUNDLE_FIELDS_T`，叶子限
  `ch_bool/ch_uint<N>/嵌套 Bundle`）；固定宽度，不支持变长头。
- **未用字段**：由 profile 类型决定（不存在而非 tie）；允许的 tie 只在适配器字段契约表登记。
- **首期能力**：单 outstanding（MemMapped 按方向；PacketChannel 按通道）、按序、无乱序重排；
  协议需要多 outstanding/乱序时编译期拒收或显式不支持标记。
- **被丢弃/延后字段**：AXI `prot/cache/qos/region/excl/lock`、Wishbone `cti/bte`、TL `a_param/user`
  等逐项在字段表标注「tie / 扩展头 / 拒收 / 后续分期」；`a_mask` 为 TL PutPartialData/窄传输**必转接字段**；
  TL `d_denied`/`d_corrupt` 在矩阵与枚举映射中显式列出（`d_corrupt` ↔ `rd_beat.corrupt`/`wr_resp.corrupt`）；
  A 通道 `a_corrupt` 由 TL 字段契约表显式登记（`wr_beat` 无对应位；slave 侧 L2 tie 0；master 侧 L2 拒收或显式有损登记）。
- **跨族转换**：仅显式桥接适配器可完成；首期无桥接消费者 ⇒ 只保留「禁止隐式跨族连接」类型约束，桥接实现延后另立 ADR。

### 2.3 **D3** —— 多拍 framing 锁不变量与 L0/L1 接线纪律

- **多拍规范流 MUST 带显式 `last`**；L1 = **chlib 组合子 + 锁存 select（命令面 live-until-locked）+
  锁至 `last` 的包装**；**禁止裸用 `stream_mux`/`stream_demux` 的组合 `select`（stall 期会变）或首拍即释放的
  `transaction_lock`** 承载多拍事务（ADR-087 D2 Spike C 已实测）。
- L1 继承 ADR-087 D2/D4 的**穷举**互连不变量：
  ① 命令平面 live-until-locked（`rd_req`/`wr_addr` 单拍命令流）；
  ② **per-slave 串行门控**（同一 slave 有在途事务时不接新事务；MUST NOT 用全局 `any_act`）；
  ③ 完成才转指针（写 = `wr_resp` 握手；读 = `rd_beat.last` 握手后释放 `active`/route，不得任一 `r_fire` 即清）；
  ④ W 数据平面路由锁至 `wr_beat.last` 握手；
  ⑤ 错误应答：写收完末拍 `wr_beat` 后置**保持型**错误 `wr_resp` 至握手；读回 `len+1` 拍逐拍 DECERR 末拍 `last`；
  ⑥ 无在途响应载荷清 0；⑦ 同窗口复位；⑧ 窗口类作用域不重叠 + `N==S` 守卫
  （⚠️ **2026-12-29 dated 修订（architect · 依 [ADR-103](ADR-103-window-routing-target-and-kerr.md) · Accepted 2026-12-29）**：
  「`N==S` 守卫」一句**由 ADR-103 取代，自其 2026-12-29 签批且实施 change 合并落地之日起生效**；
  **落地前**现行代码与主 spec 仍为 `N==S`（不得据本注记提前实例化 `N≠S` map）；**ADR-103 未落地则本注记不生效** ——
  取代后路由窗口表改用带 `target` 的 `RoutedWindowDesc` + `kErr`，`N` 与 `S` 解耦；
  「窗口两两不重叠」不变式**保持**；其余句不变；若 ADR-103 被拒/撤回，回滚 = 删除本注记）；
  ⑨ 仲裁指针指向无请求 master 时让位（防饿死）。
- **窗口描述符中立化**：窗口描述符与不重叠守卫抽到中立 `include/interconnect/window_desc.h`（旧
  `include/axi4/**` 保持冻结不动）；两侧以**共享一致性测试向量夹具**（同一组窗口表/非法表双跑）保证语义不分叉，
  不在 `interconnect` 内另写一套 ad-hoc 守卫逻辑。
- **护栏覆盖**（机制对齐现状）：`scripts/lib/stream_ready_ownership.py` 的 R8 为 `include/chlib/stream*.h`
  文件级穷举 ⇒ 需把 `include/interconnect/**` 加入其扫描清单/分析器扫描根并配新目录投毒自证；窗口重叠守卫
  `scripts/verify_axi_window_overlap_guard.sh` 的 G5 发现根需扩至 `include/interconnect/**`；~~新组件登记
  `.rddf/checks/chlib-naming-honesty-registry.md`~~ **⚠️ 2026-12-17 dated 澄清（architect · 无核心决策变更）：
  该句作废** —— `scripts/lib/chlib_naming_honesty.py` 的 R1 仅认 `include/chlib/*.h`，登记 `include/interconnect/**`
  组件必使 `verify_chlib_naming_honesty.sh` 转红。**改为**：`include/interconnect/**` **不登记** chlib 命名诚实性登记表；
  本层命名诚实性由 ADR-093 D1 适配器契约 + `verify_port_naming` / `verify_component_naming` / 评审承担；
  若将来需要 interconnect 专用命名诚实性登记表，须新建 `.rddf/checks/interconnect-naming-honesty-registry.md` +
  独立护栏（含 `--self-test`，挂 `ci.yml` + `guard-reachability.md`），不在本期默认。
  新增护栏 = `scripts/verify_interconnect_*.sh` + Python 解析器（含 `--self-test`），登记 `ci.yml` 与
  `.rddf/checks/guard-reachability.md`。
- 适配器接线纪律（补）：`ch_stream` 遵循 **ADR-054 形态 E ready 所有权**（消费端 `<<=` 覆盖，默认恒就绪会静默丢拍）；
  `as_master()` 前置；改边须在 `Simulator` 构造前完成；`rst_n` 留在 wrapper 根级 `__io`，**不进 `XxxPorts`**。

### 2.4 **D4** —— 一致性引擎预留（唯一 owner = ADR-093 D4；本 ADR 仅声明不阻断）

- 规范模型不阻断 L3 扩展：`PacketChannel` 的 **`opcode` 是显式规范字段**（固定宽度 + 保留位宽登记），
  将来一致性 opcode/通道由未来 ADR 定义映射；不预置无消费者空模板参数/空 Trait。本期不做一致性协议引擎。

## 3. 选项对比表

| 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|
| 抽象形态 | **A 通用 AXI 式大结构体** | ❌ 拒 | 压平 CHI/TileLink/AXIS 语义 ⇒ 静默错映射；AXIS 无地址/响应 |
| 抽象形态 | **B 每协议各自独立引擎** | ❌ 拒 | 无复用；协议增长维护/验证面线性膨胀 |
| 抽象形态 | **C 三层分层 + 三族规范 profile（本 ADR D1/D2）** | ✅ 采纳 | 协议差异限于 L2；L1 复用通用原语；三家族覆盖流/内存映射/包通道 |
| 抽象形态 | **D 就地重构 `EngineMS` 为通用引擎** | ❌ 拒 | 触碰 ADR-087/088 已签批决策与产品线回归面；违反「独立并行」裁决 |
| MemMapped 拓扑 | **A 单流混装读写 + 命令数据同 beat** | ❌ 拒 | 读写退化互斥；无显式 `last`/按 `op` 分支破坏协议无关；AW/W 解耦死锁 |
| MemMapped 拓扑 | **B 读写独立、命令/数据/响应分离 + 显式 `last` + `opcode` 字段（本 ADR D2a）** | ✅ 采纳 | 对齐 AXI 通道结构；Wishbone/单拍可退化映射；TL-UH opcode 有载体 |
| opcode 字段 | **A 不设 opcode 字段（仅靠通道方向区分）** | ❌ 拒 | TL-UH 操作码/未来一致性 opcode 无载体；一致性预留不可实现 |
| opcode 字段 | **B 规范字段显式 `opcode` + 编码/保留位登记表（本 ADR D2a/D2c）** | ✅ 采纳 | 可扩展固定宽度；无 opcode 协议 tie 固定值并登记 |
| PacketChannel 形态 | **A 单一万能 `Packet` 字段表** | ❌ 拒 | 与「每通道异构」（TL-C E、CHI RSP/SNP）冲突；填哑字段/tie |
| PacketChannel 形态 | **B 每通道独立 payload_c + 强制 `dst`/`opcode`/`last`（本 ADR D2c）** | ✅ 采纳 | 只含真实字段；反向通道独立；路由键/opcode 规范统一 |
| 多拍锁 | **A 直接复用 chlib `stream_mux/demux` 组合 select + transaction_lock** | ❌ 拒 | stall 期 select 变化/首拍释放 ⇒ 多拍交织；需 L1 framing 锁包装 |
| 多拍锁 | **B L1 提供锁至 `last` 的包装 + 禁止裸用（本 ADR D3）** | ✅ 采纳 | 复用原语但补齐 framing 不变量 |
| 窗口守卫 | **A L1 依赖 `axi4::FullWindowDesc`** | ❌ 拒 | L1 反向依赖 axi4 命名空间，破协议无关 |
| 窗口守卫 | **B 抽到中立 `include/interconnect/window_desc.h` + 共享一致性夹具（本 ADR D3）** | ✅ 采纳 | 旧 axi4 冻结不动；语义由共享夹具防分叉 |
| 物理表示 | **A 可变长/可选字段 Bundle** | ❌ 拒 | 与 ADR-091 D3.1 冲突；C++ bundle 固定字段 |
| 物理表示 | **B 固定 Bundle + 模板参数 + 需要时先 pack（本 ADR D2d）** | ✅ 采纳 | 符合封闭支持面；语义清晰 |

## 4. 后果 / 代价

**正面**：协议可插拔（新增协议只加 L2）；MemMapped 拓扑对齐多通道现实；opcode/字段语义/一致性载体闭合；PacketChannel 支持异构通道与反向通道；与 stream-bus 并行零回归；framing 锁与护栏扫面补齐。

**负面 / 风险**：
- 规范流多组（MemMapped 5 类 / PacketChannel 每通道）+ 两张登记表维护成本；
- 首期不支持 WRAP/多 outstanding/乱序/突发重建 → 复杂协议直用受限，需显式声明；
- 需新增护栏脚本并扩既有扫描面；冗余共享夹具防窗口守卫分叉；
- 宽 payload 顶层拆分与产物面验证另需设计（后端 ≤64 位限制）。

**回滚路径**：因新层独立并行（D1），回滚 = 删除 `include/interconnect/**` + 撤回护栏扫描扩展（R8/G5 恢复原清单）+
撤回两张登记表条目与矩阵行；既有 `include/chlib/**`/`include/axi4/**` 零改动 ⇒ 无数据/行为回滚风险。

## 5. Verification（前瞻验收判据 · 目标态；均须在关联 change AC 落具体命令/基线）

- [x] **V1**（未来，可机判）**L1 协议无关性**：精确词边界 banned-token 扫描 `include/interconnect/core/**` 与
  `canonical/**`（黑名单 = 协议专属字段名，来源 `interconnect-adapter-field-contracts.md` + 显式清单；
  **MUST 排除** `interconnect-canonical-fields.md` 的规范字段名（否则自噬）；L2 `proto/**` 豁免）+ **mock 协议实例化测试**（仅用规范 profile 实例化 Core 不引用具体协议字段）；
  脚本 `--self-test`（L1 注入协议 token 必红、注入规范字段名必须绿）。
- [x] **V2**（未来，可机判）**三家族强制 pilot**：MemMapped（单拍 + INCR 多拍，≥2 master 争用同一 slave +
  中途反压：不交织、stall 期 payload 不变、W 先于 AW 缓冲语义（深度/满时反压/释放拍点手推成表）、
  仲裁不得饿死、未映射地址 DECERR 路径（必须用非默认窗口映射实例化：写保持型 `wr_resp`/读 `len+1` 拍末拍 `last`/ID 回显））、
  StreamLink（AXIS 握手/反压/TLAST）、PacketChannel（≥2 通道独立：正向阻塞时反向通道推进）；每条有逐拍手推期望、
  双后端 parity、映射变异必红；**>64 位内部 payload 及顶层拆分**产物面用例（双后端观测口拆法）。不得推迟豁免。
- [x] **V3**（未来，可机判）**编译期拒收**：负例 TU（单拍协议请求 burst、首期未实现 opcode、超能力配置）编译失败且
  diagnostic 含固定 `static_assert` 子串；正例 TU 编译通过对照。
- [x] **V4**（未来，可机判）**既有回归零变化**：以签批基线 commit 为 `merge-base`，`include/chlib/**`、
  `include/core/**`、`include/bundle/**`、`include/axi4/**`、`examples/stream-*` 路径 diff 为空 + 相关回归测试清单通过。
- [x] **V5**（未来，可机判）**规范字段/表示**：所有规范 bundle 满足 ADR-091 D3.1（静态检查）；
  `opcode`/`resp`/`burst` 等枚举字段以 `ch_uint<N>` 承载且编码/保留位登记 `interconnect-canonical-fields.md`
  （含 `rd_req`/`wr_addr`/PacketChannel 的 `opcode`）；`ExtraHeader` 固定宽度哨兵跨 Core 透传逐位不变（含反压/多拍）。
- [x] **V6**（未来，可机判）**边界**：Core（`include/interconnect/core/**`）无路由算法（按 change AC 允许的静态译码
  白名单 + 禁止项清单）；单时钟域、顶层平铺端口结构检查通过；新护栏已登记 `ci.yml` + `guard-reachability.md`。
- [x] **跨族桥接 / WRAP / 多 outstanding**：明确**不在首期验收**（首期仅保留「禁止隐式跨族连接」类型约束）；
  待有真实消费者另立 ADR/change 再补验收项。


---

## dated addendum（2026-12-28 · **状态标注**（非判据修订）· architect）

> **来源**：`.rddf/improvements/adr-092-102-governance-alignment-2026-12.md`（R-3 · 状态标注类）·
> 关联 `.rddf/improvements/interconnect-address-map-sites-registration-2026-12.md`。
> ⚠️ **本段不是判据修订** —— D2「跨族转换」条（`:128`）**原文保留**（照本篇既有 dated 体例 `:42/:50`）⇒ 本段只**更正其时效状态**。

- **状态更正**：D2「跨族转换：仅显式桥接适配器可完成；首期无桥接消费者 ⇒ 只保留『禁止隐式跨族连接』类型约束，**桥接实现延后另立 ADR**」——
  ⇒ ⇒ **该『延后』已被 ADR-098 承接并落地**：`ChCpuMemBridge`（`include/ch-cpu/core/mem_bridge.h`）· 字段契约表 `core:ch_cpu` 类别 29 行 · 组件级双后端判据 `test_ch_cpu_mem_bridge`（**2026-12-28 实测**：`tests/test_ch_cpu_mem_bridge.cpp` 内 `DUAL_BACKEND_TEST_PAIR(` **宏调用 8 处**（= 16 个 dual `TEST_CASE`，另含 16 个普通 `TEST_CASE`））已通过。
- ⚠️ **本段不改变任何决策条款**：跨族桥接**仍只开放**「CPU-profile(PacketChannel) ↔ canonical MemMapped **单拍**」这一条显式桥（**其余跨族桥接仍不承诺**，`InterconnectCrossFamilyGuard` 的禁止隐式跨族连接约束**继续生效**）；D2 其余部分（**首期 = ch-cpu 首期不做跨族桥接**）亦仍成立 —— `ChCpuMemBridge` 属 ADR-098 的后续批次。
- ⚠️ **本段不冒称 `ADR-098:12` 反向引用了本篇 D2**（该行的反向引用对象是 **ADR-093 V8**）⇒ 本注记由 **ADR-092 自行**追加。
