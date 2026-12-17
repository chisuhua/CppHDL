# ADR-091 —— stream 接口组件库补全：对标 SpinalHDL Stream 的缺口清单与实施边界

- **Status**: **Accepted**（2026-12-16 起草；oracle 第 1 轮 REJECT → 窄复审 APPROVE；critic 第 1 轮 REJECT（1 BLOCKER + 8 SHOULD_FIX）→ 修订后窄复审 APPROVE_WITH_CONDITIONS（mergeable: yes · BLOCKER 闭合 · 0 新 BLOCKER；1 项残留 SHOULD_FIX 已并入 §D3.2/§D3.9）；审稿流水见指针文件）
- **Date**: 2026-12-16
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-045（chlib stream 语义；本篇 D3.2 **取代其 §2.3 的 DEPTH 2 的幂约束**）· ADR-054/055/056/057（ready 所有权 / 链内闭包 / demux ready / fork 同步语义）· ADR-064（width adapter）· ADR-065（arbiter 建图期缺陷）· ADR-008（单时钟域约束 D2）· ADR-087（stream-bus composition；残留④⑦；D2 选项 D 事实依据②被本篇 D3.1 失效，见 D3.9）· ADR-088/090（stream-bus 产品线；与本篇正交）
- **关联 change**: `openspec/changes/archive/2026-12-16-stream-interface-gap-remediation-2026-12/`（2026-12-16 归档；+ Purpose 载体 `openspec/changes/archive/2026-12-16-stream-interface-gap-remediation-purpose-2026-12/`）
- **AC 映射**: V1→A1 · V2→A2 · V3→A3 · V4→A4 · V5→A5 · V6→A6 · V7→A7 · V8→A8 · V9→A9 · V10→A10 · V11→A11 · V12→A12（逐条见归档 change `proposal.md` 的 Acceptance Criteria）
- **审稿指针**: `.rddf/reviews/ADR-091-stream-interface-gap-remediation.md`（oracle/critic 过程记录在此，正文只留指针）

---

## 1. 背景与问题

`chlib` 的 `ch_stream<T>` 已有局部组件（`stream_fifo` / `stream_fork` / `stream_join` / `stream_arbiter_*` / `stream_mux` / `stream_demux` / pipe 族 / width adapter / `StreamBuilder`），并按 ADR-045/054/055/056/057/064 建立了 ready 所有权与同步语义契约。

对照 **SpinalHDL `Stream[T]`**（master stream 文档的 Functions 表与 Utils：StreamFifo、StreamWidthAdapter、StreamArbiter、StreamJoin、StreamFork、StreamMux、StreamDemux、StreamTransactionExtender/Counter；以及 dev API 的 StreamFifoLowLatency 等），本项目仍有能力缺口，且**没有一份统一的范围决策**（哪些要补、哪些因既有 ADR 不做、补后的验收判据是什么）。若不钉死，会出现：① 零散补丁、命名/语义各写各的（`stream_arbiter_sequence` 命名不诚实被删的先例）；② 默认把 SpinalHDL 全量 API 当目标，与 ADR-008（单时钟域）、ADR-087 残留④⑦（fragment 不进 stream）冲突。

同时，**既有实现存在若干缺陷边缘**（本轮审阅确认，非新增需求）：`stream_arbiter_round_robin` 在 stall 期仍更新 `last_grant`（`stream.h:797`）导致选中项/payload 逐拍振荡；`stream_join` 的 ready 未与其余输入 valid 合取（`stream.h:711`）导致错拍先到输入被消费而下游未收到；`stream_s2m_pipe` 的 ready 寄存 1 拍而 valid/payload 0 拍直通且无 skid buffer（`stream_pipeline.h:186-193`）导致下游在沿上拉低 ready 时丢拍；`stream_fifo<T,1>` 经 `compute_idx_width(1)==1` 实际容量为 2（`include/lnode/literal_ext.h:19-26`）；width adapter 非整数倍宽度静默截断且 `count/shift` 为 8 位（`stream_width_adapter.h:45-49,82,87,140,144`），大位宽移位溢出。这些不是「可冻结的契约」，须按 ADR-065 先例做 **dated 缺陷订正**（标称路径行为不变，仅修缺陷边缘）。

本 ADR 只裁定 **chlib `ch_stream<T>` 接口组件库**（下称「stream 接口」）的补全范围与缺口清单；**不改 `stream-bus` 产品线**（`EngineMS`/`FullAdapter`/`StreamFull*Top` 是 AXI4 信号结构体装配，不 include `chlib/stream.h`；其后续事项由 ADR-088/090 轨道承接）。注意共享层：`chlib::selector_arbiter.h` 的 `round_robin_selector` 等原语有生产消费者（`EngineMS`，`stream_interconnect_s6.h:127,324`），**不在改造面且 MUST NOT 因 Zero-Debt 被删**。

## 2. 决策

### 2.1 **D1** —— 对标基线 = SpinalHDL Stream **能力**，不复刻语法与全量 API

- 以 SpinalHDL `Stream[T]` 的**能力语义**为对照清单（握手、缓冲、位宽转换、仲裁/锁、分叉/汇合、路由、事务展长）；CppHDL 保持自己的 C++ 形态（自由函数 + 返回 Result struct + 成员别名 / `StreamBuilder`）。**不**要求逐项操作符语法糖同名；`isFree()` 等语义查询按需补齐。
- 既有 `ch_stream`/组合子的**标称路径**行为保持逐位不变；新增能力以新函数/新组件或默认值不变的可选参数提供。唯一例外是 D3.3/D3.4/D3.5/D3.6 明确列出的 **dated 缺陷订正 / 兼容收紧**（不改变正常握手路径的语义，只消除静默错误或未定义行为）。

### 2.2 **D2** —— 缺口清单与实施判定（本表为唯一范围内清单）

> 判定：**实施** = 纳入本 ADR 的补全范围；**暂缓** = 记为已知未对齐、另案/按需再议；**不做** = 被既有 ADR 明确排除或有充分理由不做。
> 优先级：P0 = 核心高频/影响 IP 组合能力；P1 = 常用但可后置；— = 不做/暂缓。

| # | 类别 | 条目（SpinalHDL 对应） | 起草时缺口 / 现状 | 判定 | 优先 |
|---|---|---|---|---|---:|
| 1 | 核心接口 | `Stream.isFree` | `ch_stream` 只有 `fire()`/`isStall()`（`stream_bundle.h:44,47`） | **实施** | P1 |
| 2 | 核心接口 | `stream.queue(size)` 成员 | 仅 `stream_queue` 自由函数 / `StreamBuilder::queue<DEPTH>()`；`ch_stream` 无成员方法 | **实施**（返回 `StreamFifoResult<T,DEPTH>`；不自动接管上游/消费端 ready） | P1 |
| 3 | payload 泛化 | 任意 `Data`/Bundle payload | `stream_fifo` 用 `ch_uint<W>` 回写 ⇒ Bundle 不可用；`select()` 返回 `ch_uint<W>`（`operators.h:131-138`）；`ch_reg<Bundle>` 不生成字段 proxy（`reg.tpp:69-87`）；mux/demux/arbiter 对 Bundle 编译失败 | **实施**（按 D3.1 的封闭清单与 pack/unpack 策略；普通 C++ struct 不在支持面） | P0 |
| 4 | FIFO | 任意 `depth` | **仅支持 2 的幂**（`stream.h:398`）；`DEPTH=1` 实际容量为 2（`compute_idx_width(1)==1`） | **实施**（≥1 任意深度；含 DEPTH=1 容量=1；须扩 `sync_fifo` 而非在 `stream.h` 重抄指针引擎；取代 ADR-045 §2.3） | P0 |
| 5 | FIFO | `flush` 端口 | `StreamFifoResult` 无 `flush` | **实施**（语义按 D3.2：同步清空、flush 优先、flush 期不握手；门控落 `sync_fifo` 内） | P0 |
| 6 | FIFO | `withAsyncRead` / `withBypass` / `forFMax` / `useVec` / `initPayload` | 无任何可选项，仅一种固定实现 | **暂缓**（功能语义先对齐；配置项另案） | — |
| 7 | FIFO | `StreamFifoLowLatency`（dev API） | 无 | **不做**（另案） | — |
| 8 | CDC | `StreamFifoCC` / `StreamCCByToggle` / `FlowCCByToggle` | 无 | **不做**（ADR-008 **D2**：Async FIFO 保持注释状态、不提供伪 CDC；恢复条件见 ADR-008） | — |
| 9 | WidthAdapter | `order`（`LOWER_FIRST` / `HIGHER_FIRST`） | 固定低位先（`stream_width_adapter.h:44+`） | **实施**（单一 `order` 参数，不引入 `endianness` 双别名；默认低位先；输出仍寄存 +1 拍，ADR-064 D3 不变） | P0 |
| 10 | WidthAdapter | `padding`（非整数倍）+ 移位宽度 | 无 `padding`；`compute_transfer_ratio` 向上取整，非整数倍静默截断；`count/shift` 为 `ch_uint<8>` ⇒ `k*NB>255` 溢出 | **实施**（默认 `padding=false` 编译期拒收非整数倍；`padding=true` 显式规则；移位用编译期常量/足够位宽；见 D3.5） | P1 |
| 11 | 仲裁 | `lowerFirst`（低索引优先） | `stream_arbiter_priority` 为**高索引优先**（`tests/chlib/test_stream.cpp:1023-1038`）⇒ 无 lowerFirst 等价 | **实施**（新增独立策略名；**不改**既有 priority 行为） | P0 |
| 12 | 仲裁 | `sequentialOrder` | 无（旧 `stream_arbiter_sequence` 已物理删除，spec Scenario + 护栏 R12 禁复活） | **实施**（新符号如 `stream_arbiter_sequential_order`；**严格顺序语义**：只看当前期望口，当前口无 valid 则阻塞后续口；仅 `out.fire` 推进，**无 end-of-frame 概念**（`ch_stream` 无 last）；见 D3.4） | P0 |
| 13 | 仲裁 | 锁模式与策略组合 | 仅 `stream_arbiter_lock` = 固定优先级 + 事务锁；`round_robin` 无锁且 stall 期振荡（`stream.h:797`）；无组合/配置 API | **实施**（单一参数化引擎，策略 × 锁；至少 `{lowerFirst, roundRobin} × {noLock, transactionLock}` + `sequentialOrder`（固有 transactionLock）；`round_robin` 的 `last_grant` 仅在 `output.fire` 更新 = D3.3 dated 订正） | P0 |
| 14 | 仲裁 | `fragmentLock` | 无 | **不做**（依赖 `Stream[Fragment]`，ADR-087 残留④⑦不引入） | — |
| 15 | Fork | `synchronous=false` 真异步 fork | 未实现；建图期 `CHFATAL_EXCEPTION`（`stream.h:631-638`，ADR-057 D2） | **实施**（dated 订正 ADR-057 D2；方程见 D3.6；同步不变） | P1 |
| 16 | 路由 | Stream 型 `select` 的安全 Mux/Demux 变体 | 仅普通 `ch_uint` select | **实施**（`joinSel` 式全同步握手；不采用 `regSel`；语义见 D3.7，Mux/Demux 越界均对称处理） | P0 |
| 17 | 分发 | `StreamDispatcherSequencial` | 无 | **不做**（上游 SpinalHDL 已标 `@deprecated Do not use`；文档给出 `stream_demux` + `StreamTransactionCounter`/计数器组合范式） | — |
| 18 | 事务控制 | `StreamTransactionExtender` / `StreamTransactionCounter` | 无 | **实施**（状态与采样语义见 D3.8；`noDelay=true` 不入本期；须为 `stream_` 前缀自由函数形态，见 D3.9） | P1 |
| 19 | Join | N 路异构/tuple payload join + 既有缺陷 | `stream_join<T,N>` 同型数组，payload 仅取第一个（`stream.h:715`）；且 ready 未门控（`stream.h:711`）导致错拍丢数 | **实施**（旧 `stream_join` 的 ready 门控按 D3.3 订正、payload 取首语义保留；新增 N 路异构组合接口 `stream_join_combine`，输出 payload 为 bundle（bundle_base + `CH_BUNDLE_FIELDS_T`）） | P1 |
| 20 | Flow | Flow 工具函数 / `FlowCCByToggle` | `ch_flow` 仅基本 payload/valid + 方向 + `toStream()` | **不做**（本 ADR 限 Stream；Flow 另案） | — |
| 21 | 仿真辅助 | `StreamMonitor` / `StreamDriver` / `StreamReadyRandomizer` / `ScoreboardInOrder` | 无 | **暂缓**（非硬件 IP；验证基础设施另案） | — |
| 22 | 文档 | `docs/usage_guide/06-spinalhdl-comparison.md` 当前 API 过时 | 活跃指南含三参 `stream_fifo(clk,rst,input)`、`stream_fork(...,false)`（现为重复拒绝/将可用）、旧 arbiter 签名；工具清单不全 | **实施**（随关联 change 同步订正为现行 API 与工具清单） | P1 |
| 23 | 既有缺陷订正 | `stream_s2m_pipe` 无 skid buffer | ready 寄存 1 拍、valid/payload 0 拍 ⇒ 下游沿上拉低 ready 时上游 fire 的数据丢失（`stream_pipeline.h:186-193`） | **实施**（补 1 深度 skid buffer；`input.ready` 必须含 skid 占用项；冲突拍按 skid 承接，**仅无冲突拍保持 0 拍直通**；D3.3 dated 缺陷订正） | P0 |

> ⚠️ **2026-12-17 实施状态**：本表中判定「实施」的 16 项已全部落地（关联 change 已归档 · AC A1–A12 验收通过）；
> 判定「暂缓 / 不做」的 7 项仍维持原判定，未越界引入。本表仍是 chlib stream 接口组件库补全的**唯一范围清单**
> （改范围需新 ADR）；「起草时缺口 / 现状」列保留 2026-12-16 决策时的基线描述。

**范围边界**：`stream-bus` 产品线本身不使用 `ch_stream<T>`，其后续事项属 ADR-088/090 轨道；既有约束继续有效（ADR-008 D2 单时钟域、ADR-087 残留④⑦、ADR-057 同步 fork 契约、spec Scenario + 护栏 R12 禁 `stream_arbiter_sequence`）；不触碰 `include/axi4/stream_interconnect*`。注意回归面：`EngineMS` 使用 `chlib::round_robin_selector`，`AxiLiteCrossbar` 使用 `chlib::stream_mux`/`stream_demux` 21 处（`axi_lite_crossbar.h:543-762`），`examples/stream/*` 与 `examples/spinalhdl-ported/fifo/*` 也是消费者；修改共享组件须把上述列入必跑回归（`ctest -L base` + `./run_all_ported_tests.sh` + `bash scripts/run_all_samples.sh`）。

### 2.3 **D3** —— 关键机制、兼容与命名约束

#### D3.1 Bundle payload：表示策略 + 封闭支持面

- **payload 概念**：`Bundle` = `bundle_base` 派生且用 `CH_BUNDLE_FIELDS_T` 声明字段；叶子限 `ch_bool` / `ch_uint<N>` / 嵌套 Bundle。**普通 C++ struct（含现有 `StreamCombinePayload`）不在 Bundle 支持面**；如需参与，须先转为 Bundle 类型。
- **表示策略 = (a) chlib 局部 pack/unpack**（不改 `core/`）：内部存储/选择用 `ch::core::serialize` 打包为 `ch_uint<W>`（`bundle_serialization.h:18` 只接受 `is_bundle_v`），输出侧用 `deserialize` 回填 Bundle 的一等字段节点。**禁止**在 stream 组件中以 `ch_reg<Bundle>` 直接存储（`reg.tpp:69-87` 不调用 `create_field_proxy_nodes()` ⇒ 字段 `impl()` 为 null ⇒ 静默读 0）；`select()` 对 Bundle 的调用必须先 pack 成 `ch_uint<W>`。
- **必须支持 Bundle payload 的组合子封闭清单**：`stream_fifo` / `stream_queue` / `stream_m2s_pipe` / `stream_s2m_pipe` / `stream_half_pipe` / `stream_mux` / `stream_demux` / `stream_fork` / `stream_join`（含新 `stream_join_combine`）/ `stream_arbiter_*`。`stream_width_adapter` 维持**数值位向量专用**（不做 Bundle）；Bundle 支持不引入例外登记开口。

#### D3.2 FIFO 任意深度 + `flush`：引擎归属、真值表与护栏联动

- **任意深度引擎归属**：扩展 `include/chlib/fifo.h::sync_fifo` 支持显式 `DEPTH`（如可选模板参，默认 `1<<ADDR_WIDTH` 保持存量调用签名），`is_full` 阈值改 `DEPTH`，读写指针按 `ptr == DEPTH-1 ? 0 : ptr+1` 回绕；`ch_mem<..., DEPTH>` 的 codegen 已发 `[0:depth-1]`（`src/codegen_verilog.cpp:1749-1751`），非 2 次幂可行。`stream_fifo` **单点调用** `sync_fifo`，**不得**在 `stream.h` 重抄指针/count 引擎（ADR-045）。`DEPTH >= 1`，`DEPTH=1` 容量 MUST 为 1。
- **`flush` 落点 = `sync_fifo` 内部**（新增 flush 入参或等价默认参数，存量调用不驱动时恒 0；**新实参 MUST 追加在参数列表末尾**，不得改变 R2/R4 位置型判据依赖的 `args[0]`/`args[2]` 位置）：`sync_fifo` 的 `will_write`/`will_read` 均含 `!flush`，沿后指针/count 清零；`stream_fifo` 只做端口转发与接口层门控。**R2/R4 的 `stream.h` 层 canonical 实参保持不变**（R2 读使能 = `result.pop_stream.ready`；R4 写使能 = `input_stream.valid` ⇒ 与在约主 spec `chlib-stream-ready-ownership` 的写使能 Requirement/Scenario 不冲突，**不需要**该 Requirement 的 MODIFIED）。
- **`flush` 真值表**（同步，默认时钟沿采样）：接口层 `flush=1` ⇒ 该拍 **不观测任何握手**（`push_stream.ready=0`、`pop_stream.valid=0`）；内部 `sync_fifo` 同时抑制读写并在沿后清零（empty=1、full=0、occupancy=0）；`flush=0` ⇒ 正常 `ready = !full`、`valid = !empty`。禁止「`ready=1` 且丢弃写入」。`StreamBuilder::queue()` **不新增** flush 句柄；需要 flush 时用显式 `stream_fifo` 组合。
- **护栏联动**：R2/R4 文本判据语义不变（但需在新实现上复跑命中）；`sync_fifo` 的 flush 行为与接口门控须配行为判据；`chlib-stream-semantics` 的「DEPTH MUST 是 2 的幂」Scenario 与 `## Purpose:5` 的文字须按 D3.9 走 spec delta / Purpose 通道。**本 ADR 取代 ADR-045 §2.3 的「`DEPTH` MUST 是 2 的幂」约束**；关联 change 须在 ADR-045 修订记录追加 dated 指针（ADR-087 D7 先例）。

#### D3.3 既有流控组件缺陷边缘的 dated 订正

- `stream_arbiter_round_robin`：`last_grant_reg->next` 仅在 `output.fire`（`selected_valid & output_stream.ready`）时推进；stall 期保持选中/payload 稳定。标称无 stall 路径逐位不变。
- `stream_join`：`input_streams[i].ready = output_stream.ready & AND_{j≠i} input_streams[j].valid`（`output.valid = AND_i input_streams[i].valid`）；修复错拍先到输入被误消费。全部同拍有效的既有路径逐位不变；新 N 路 `stream_join_combine` 与旧 `stream_join` 共用该门控引擎。
- `stream_s2m_pipe`：增加 1 深度 skid buffer；**「0 拍直通」限定为无冲突拍**（下游 `output.ready` 未拉低的拍）；冲突拍（`input.ready` 仍为 1 的沿上 `output.ready` 拉低）由 skid 捕获本拍数据并在后续输出。上游 ready 方程 `input.ready` MUST 含 skid 占用项（不再等价于纯 `RegNext(output.ready)`；具体表达式与逐拍表由 change 手推钉死），对外形态 = 无冲突拍 0 拍 valid/payload + 1 拍 ready 延迟。旧「无缓冲」测试预期须同步迁移，并订正 `.rddf/checks/chlib-naming-honesty-registry.md` 的 `stream_s2m_pipe` 行。三者均记为 dated 缺陷订正（ADR-055/ADR-065 先例），并在 change 内配「缺陷前必红」变异自证。

#### D3.4 仲裁策略 × 锁 = 单一参数化引擎

- 收敛为**单一参数化引擎**（策略：`lowerFirst` / `roundRobin` / `sequentialOrder`；锁：`noLock` / `transactionLock`），既有 `stream_arbiter_priority` / `stream_arbiter_round_robin` / `stream_arbiter_lock` 作为薄封装委托，禁止 5+ 平行实现。
- `lowerFirst` = 低索引优先（新增，与现有 `stream_arbiter_priority` 高索引优先形成显式对照；后者行为/名字登记不变）。
- `sequentialOrder` = **严格顺序**：只授予当前期望口（从 0 起），当前口无 valid 时**阻塞**后续口（头阻塞为契约行为），仅 `out.fire` 推进计数器，越界回绕到 0；**`ch_stream` 没有 last/end-of-frame 字段** ⇒ 本策略不存在 end-of-frame 释放语义；其锁释放条件 = `out.fire`（= 固有 transactionLock）。**合法组合矩阵** = `{lowerFirst, roundRobin} × {noLock, transactionLock}` 加 `sequentialOrder`（固有 transactionLock，**不提供 `sequentialOrder × noLock`**）。新组件用新符号（建议 `stream_arbiter_sequential_order`），MUST NOT 复活 `stream_arbiter_sequence`（spec `chlib-stream-arbitration` Scenario「固定优先级仲裁器 MUST NOT 声称轮转」+ 结构护栏 R12）。
- `transactionLock` = 选中后在 `out.fire` 前保持通道/payload 不变；`roundRobin + transactionLock` 标称路径与旧 roundRobin 无 stall 时一致，仅 stall 期由 D3.3 订正。

#### D3.5 WidthAdapter：安全收紧与 `order`/`padding`

- `order` 为唯一参数（枚举 `LOWER_FIRST`/`HIGHER_FIRST`），默认 `LOWER_FIRST` 保持现行位放置；**不**新增 `endianness` 别名。输出 `valid`/`payload` **保持寄存（+1 拍，ADR-064 D3 不变）**，新增 `order`/`padding` 不改变该输出时序形态。
- `padding=false`（默认）：非整数倍宽度（`TWide::ch_width % TNarrow::ch_width != 0`）**建图期 `static_assert` 响亮拒收**——这是对 ADR-064 的 **dated 安全收紧**（ADR-064 D4/D5 只定义整数倍；旧静默截断从未是合法契约）。
- `padding=true`：`RATIO = ceil(Wide/Narrow)`；narrow→wide 第 k 个窄字放 `[k*NB, (k+1)*NB)`（`HIGHER_FIRST` 时反向 `(RATIO-1-k)*NB`），超出宽字高位截断、未覆盖位填 0；wide→narrow 输出 RATIO 个窄字：`LOWER_FIRST` 第 k 个输出取 `[k*NB, (k+1)*NB)`（与现行一致），`HIGHER_FIRST` 第 k 个输出取 `[(RATIO-1-k)*NB, (RATIO-k)*NB)`；末字高位不足补 0。移位量 MUST 用编译期常量展开或足够位宽，**禁止**用 `ch_uint<8>` 的 `count/shift`（`stream_width_adapter.h:82,87,140,144` 在 `k*NB>255` 溢出）。
- 现有整数倍默认路径回归必须逐位不变；改动须补 `padding=false` 非整数倍拒收反例与 `padding=true` 位放置手推判据。

#### D3.6 异步 fork 方程与 ADR-057 D2 订正

- 本 ADR 把 `stream_fork(synchronous=false)` 纳入实施（**dated 订正 ADR-057 D2** 的「未实现 ⇒ 响亮拒绝」终态；同步 `true` 契约、既有同步测试不变）；`N_OUTPUTS >= 2` 约束保留。
- 方程（`consumed[i]` 为每输出 1 bit 寄存器，复位 0；`in.fire = in.valid & in.ready`）：
  - `out[i].valid = in.valid & !consumed[i]`；`out[i].payload = in.payload`；
  - `in.ready = AND_i(consumed[i] | out[i].ready)`（两分支仍经 `detail::drive_master_ready` 保 R13 绿）；
  - `consumed[i].next = select(in.fire, ch_bool(false), consumed[i] | out[i].fire)`（`in.fire` 清 0，防同拍全消费后不清零造成下一拍丢数）。
- **退役义务**：`tests/chlib/test_stream.cpp:967-975` 中「`stream_fork(false)` 必须抛异常」用例迁移为异步语义行为用例；主 spec `chlib-stream-ready-ownership` 的 Scenario「fork 的 synchronous=false MUST 在建图期响亮拒绝」经 MODIFIED delta 替换（其余 Scenario 逐字保留）。

#### D3.7 Safe-select Mux/Demux

- 采用 **`joinSel` 式全同步握手**（显式排除 `regSel`/独立锁存 select 形态，另案）：select 是一个 Stream token，**恰好被一笔数据事务消费一次**。
- Mux（Stream-select）：`out.valid = sel.valid & in[sel].valid`；被选输入与 select 的 ready 由 `out.fire` 门控（`sel.ready = in[sel].valid & out.ready`、`in[i].ready = (i==sel) & sel.valid & out.ready`）；`out.ready=0` 时 select 不消费、路由与 payload 保持不变；`sel.valid=0` 时 out.valid=0 且全部 input.ready=0。**越界 select（`>= N_INPUTS`）**：`out.valid=0`、全部 `input.ready=0`、`sel.ready=0`（不消耗 select）。
- Demux（Stream-select）：`out[sel].valid = sel.valid & in.valid`；`in.ready = sel.valid & out[sel].ready`；`sel.ready = sel.valid & in.valid & out[sel].ready`；越界 select（`>= N_OUTPUTS`）时全输出 valid=0、input.ready=0、sel.ready=0（对齐 ADR-056 D4 的越界语义，不消耗 select）。
- 既有普通 `ch_uint` select 的 `stream_mux`/`stream_demux` API 与行为回归不变。

#### D3.8 TransactionExtender / TransactionCounter

- `StreamTransactionExtender`（`noDelay=false` 仅此形态，`noDelay=true` 明确不入本期）：`Idle`（`working=0`，`input.ready=1`）→ `input.fire` 拍捕获 `payload` 与 `count`，进入 `Working`（`id=0`）→ `Working` 期 `output.valid=1`，`output.payload = driver(id, captured_payload, last=(id==count))`；仅 `output.fire` 推进 `id`；`id==count` 且 `output.fire` ⇒ 输出 `done=1` 并回 `Idle`（允许 1 拍气泡，不要求无延迟背靠背）。`Working` 期 `input.ready=0`。
- `StreamTransactionCounter`（`noDelay=false`）：输入 `trigger`/`target` 两个 fire 事件 + 外部 `count`；`trigger.fire` 捕获 `count` 并进入 `working`；`working` 期 `target.fire` 递增 `value=(counter)`；`last = (counter >= captured_count) & working`；`done = last & target.fire`（清 counter、`working` 置 0）；`available = !working | done`。
- 两者均须有 `Idle/Working/done` 状态表的手推逐拍判据、反压/复位/边界（`count=0`、连续事务）用例与变异自证。**组件形态**：自身及其余新增流组件 MUST 为 `stream_` 前缀的**自由函数**（如 `stream_transaction_extender` / `stream_transaction_counter` / `stream_join_combine`）或同步扩 R8 的发现规则，否则 `stream_ready_ownership.py` 的函数名正则扫不到（见 D3.9）。

#### D3.9 兼容、命名、护栏扫描面与 spec delta

- 默认行为不变：`stream_arbiter_priority` 高索引优先、`stream_fifo` 位向量路径、width adapter 整数倍低位先、`stream_join`/`stream_combine_with` 既有语义、`stream_mux/demux` 普通 select 形式保持；新增能力一律新名字或默认等价的可选参数（例外 = D3.3/D3.5/D3.6 的 dated 订正/安全收紧）。
- `ch_stream::queue<DEPTH>()` 返回 `StreamFifoResult<T,DEPTH>`，定义放 `include/bundle/stream_bundle_member_inlines.h`——按其文件头注记的**包含顺序**约束（由 `include/chlib.h` 在 `chlib/stream.h` 之后包含）与 `namespace ch` 对 `::chlib` 的**名字遮蔽**处理（`::chlib::stream_fifo` 显式限定），它不隐式改写调用方的 ready/连接，消费端反压仍按 ADR-054 形态 E 由调用方显式覆盖（`stream_fifo_connect_ready`/`<<=`）。
- **护栏扫描面**：`scripts/lib/stream_ready_ownership.py` 的 R8 扫描面 MUST 扩至全部公开 `include/chlib/stream*.h`（当前只扫 `stream.h`/`stream_arbiter.h`/`stream_pipeline.h`），并补 `--self-test` 投毒；新增组件 MUST 以 `stream_` 前缀自由函数命名（否则 R8 发现正则不命中），或同步扩发现规则。
- **命名诚实性登记**：新增组件（lowerFirst / sequentialOrder / safe-select mux·demux / `stream_join_combine` / Extender·Counter）与被改动组件（round_robin / s2m_pipe / join / width adapter）MUST 登记 `.rddf/checks/chlib-naming-honesty-registry.md`，且 change proposal MUST 声明 `<!-- touched-components: ... -->`（capability Scenario `chlib-stream-arbitration` 的命名诚实性要求 + 护栏 R3/R14）。
- **spec delta 义务**（关联 change 走 openspec MODIFIED，不直接手改主 spec）：
  - `chlib-stream-semantics` 的 DEPTH=2 的幂 Scenario；**新增 ADDED Scenario 承载 flush 语义**（flush=1 拍 MUST NOT 前进指针、count 清零，并限定「满 FIFO 不破坏数据」既有 Scenario 的适用范围——因 flush 落点在 `sync_fifo` 内，Requirement 1 的门控公式文本已不再字面成立）；其余 Scenario 逐字保留（含刻意保留旧标题的 `fwft_fifo` Scenario）；该 spec 的 `## Purpose` 仍写「模板深度 MUST 为 2 的幂」⇒ 按 ADR-087 B11 先例拆 `skip_specs:true` 载体或显式登记人工同步。
  - `chlib-stream-ready-ownership` 的 fork `synchronous=false` 拒绝 Scenario；写使能 Requirement/Scenario 不需改（D3.2 的 flush 落点在 `sync_fifo` 内，`stream_fifo` 写使能仍 = `input_stream.valid`）。
  - `chlib-stream-arbitration` 的 `## Purpose` 与「仲裁器清单收敛为 3 个」表述在新增仲裁器后必然失真 ⇒ 同样需 `skip_specs:true` 载体或人工同步登记；其余 Scenario 逐字保留。
- **ADR 交叉引用/取代登记**：本 ADR 取代 ADR-045 §2.3 的 2 的幂约束（关联 change 在 ADR-045 修订记录追加 dated 指针）；本 ADR D3.1 的 pack/unpack 使 ADR-087 D2 选项 D 的事实依据②（「bundle payload 无法从 `ch_uint` 回写」）失效（ADR-087 的决策结论不变，仅该事实依据需在修订记录/交叉引用处 dated 标注）。

## 3. 选项对比表

| 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|
| 补全范围 | **A 核心能力补全（D2 表中「实施」项）** | ✅ **采纳** | 覆盖影响 IP 组合的高频能力（FIFO/位宽/仲裁/路由/事务控制），遵守 ADR-008 D2/ADR-087 边界；工作量与验收可逐项化 |
| 补全范围 | **B 全量对齐 SpinalHDL（含 CDC、fragment、FIFO 所有选项、仿真类）** | ❌ **拒** | 撞 ADR-008 D2 单时钟域（无 ClockDomain/BufferCC）、ADR-087 残留④⑦；配置项/仿真类非硬件核心，范围过大 |
| 补全范围 | **C 不补，仅文档记录差距** | ❌ **拒** | 任意深度 FIFO/flush、async fork、lowerFirst/sequential 仲裁、safe-select 等缺口持续限制 chlib stream IP 组合；文档漂移已实证 |
| 既有缺陷 | **A 做 dated 缺陷订正（round_robin stall 振荡 / join 错拍丢数 / s2m_pipe skid 丢拍 / width adapter 非整数倍截断与溢出）** | ✅ **采纳** | 静默数据损坏不得冻结为契约（ADR-052「要么语义正确、要么响亮拒绝」+ ADR-065 先例）；标称路径逐位不变 |
| 既有缺陷 | **B 绝对冻结既有行为，只补新接口** | ❌ **拒** | 会把已证实缺陷固化成受保护契约，后续修复要再次破坏兼容 |
| 仲裁兼容 | **A 保留现有 priority（高索引优先），新增 lowerFirst / sequentialOrder 等独立策略** | ✅ **采纳** | 不破坏既有测试/调用方；语义显式命名，避免 priority 方向二义 |
| 仲裁兼容 | **B 把 priority 改成 lowerFirst** | ❌ **拒** | 行为变更破坏既有调用方；命名诚实性登记已写明高位优先 |
| 仲裁兼容 | **C 只改文档、不提供 lowerFirst** | ❌ **拒** | 仍缺低索引优先能力 |
| 仲裁实现形态 | **A 单一参数化引擎（策略 × 锁），旧三仲裁器薄封装委托** | ✅ **采纳** | 避免 5+ 平行实现漂移与 Zero-Debt 违背；策略组合矩阵可一处钉死（`sequentialOrder` 固有锁、不提供 `sequentialOrder × noLock`） |
| 仲裁实现形态 | **B 保留既有三个实现 + 每策略再加一份独立实现** | ❌ **拒** | 重复逻辑、锁/相位语义易漂移；后续每加一策略再复制一份不可持续 |
| 仲裁实现形态 | **C 只新增策略不改旧组件，不做委托收敛** | ❌ **拒** | 新旧实现并存，修复/护栏需双份维护 |
| Bundle payload | **A 单点 `stream_fifo`/成形组合子 pack/unpack（`serialize`→`ch_uint<W>` 存储/选择→反序列化回填字段）** | ✅ **采纳** | 零 `core/` 改动；消除 `ch_reg<Bundle>` 无字段 proxy 的静默读 0 风险；与 SpinalHDL 任意 Data payload 对齐 |
| Bundle payload | **B 保持位向量-only，仅文档写明限制** | ❌ **拒** | 限制 stream IP 复用；Bundle 是组合接口常态 |
| Bundle payload | **C 另建 bundle 专用 fifo/组合子家族** | ❌ **拒** | 双实现/双契约漂移；普通 C++ struct 亦不因此获得支持 |
| 任意深度 FIFO | **A 扩 `sync_fifo`（显式 DEPTH 模板参）并保持 `stream_fifo` 单入口** | ✅ **采纳** | 单点引擎（不重抄指针，守 ADR-045）；`ch_mem` 支持非 2 次幂深度数组；既有签名默认值兼容 |
| 任意深度 FIFO | **B 另建 `stream_fifo_n` 平行类型** | ❌ **拒** | 双入口/双契约；`StreamBuilder` 与 guard 需要同时适配两份 |
| 宽度默认 | **A `padding=false` 非整数倍编译期拒收（dated 安全收紧）** | ✅ **采纳** | 旧静默截断/8 位移位溢出是缺陷，不是契约；`padding=true` 显式定义后可用 |
| 宽度默认 | **B 默认接受非整数倍并静默截断/补零** | ❌ **拒** | 数据损坏且无法从接口观测；违反 ADR-052 响亮失败原则 |
| Safe-select 语义 | **A `joinSel` 式全同步握手** | ✅ **采纳** | select token 与数据事务一一绑定，stall 期不消费、路由稳定，越界对称定义（Mux/Demux 均 valid=0/ready=0） |
| Safe-select 语义 | **B `regSel`/锁存 select 形态** | ❌ **拒** | 上游自身警告 data→select 不同步/死锁风险；本 ADR 留作另案 |
| Safe-select 语义 | **C 不做 Stream 型 select，只在文档加注** | ❌ **拒** | 仍缺安全路由能力（普通 select 可在 stall 期改路由破坏事务） |
| CDC / fragment / Dispatcher | **A 明确不做（CDC 按 ADR-008 D2、fragment 按 ADR-087、Dispatcher 因上游 deprecated 改文档组合范式）** | ✅ **采纳** | 与既有已签批决策一致；不重开架构级约束；`stream_demux + StreamTransactionCounter` 可组合替代 |
| CDC / fragment / Dispatcher | **B 纳入本期补全（改 ADR-008/087 或包装 deprecated API）** | ❌ **拒** | 重开已签批 ADR 且范围爆炸；把上游已弃用组件引入本仓违背命名诚实性 / Zero-Debt |

## 4. 后果 / 代价

**正面**：
- 一份 ADR 钉死「要补 / 暂缓 / 不做 + 验收判据」，缺口清单成为 planner 立项/change 拆分的唯一上游依据，避免零散补丁与命名漂移。
- 补齐后 `chlib` stream 组件在 FIFO/位宽/仲裁/路由/事务控制上接近 SpinalHDL 常用能力集；`stream_fifo` 支持 Bundle payload、任意深度与 flush；既有缺陷边缘修复消除静默丢数/振荡。
- 全部为增量扩展 + 明确的 dated 缺陷订正/安全收紧（不重开已签批架构约束）；`stream-bus` 产品线零改动。

**负面 / 代价**：
- 修改面集中在 `include/chlib/{stream.h,fifo.h,stream_pipeline.h,stream_width_adapter.h,stream_arbiter.h}` 新增头/成员文件：任意深度 FIFO（`sync_fifo` 引擎扩深度 + flush 入参）、Bundle pack/unpack、skid buffer、仲裁单引擎收敛属于结构性改动，成本与回归面高于纯新增 API；须重跑双后端/护栏/变异自证。
- `stream_fifo` 的 DEPTH=2 次幂约束移除后，文档/测试/`chlib-stream-semantics` Scenario 与 `## Purpose` 需双通道同步；`stream_s2m_pipe` 旧「无缓冲」期望与命名登记、`stream_fork(false)` 拒绝用例与 `chlib-stream-ready-ownership` Scenario、`chlib-stream-arbitration` Purpose/清单需迁移（已列 D3 义务）。
- 新 API 面带来 spec delta、usage guide 订正、护栏 R8 扫描面扩大、命名诚实性登记与锚点维护；`padding=true`、Bundle payload 与异步 fork 的状态边界需要完整手推判据。

**风险与回滚**：
- 风险：新模型与既有语义混淆（priority 高索引 vs lowerFirst、sequential 阻塞 vs roundRobin 公平、noLock vs transactionLock）⇒ 独立命名 + 逐项真值表 + 既有回归锁；`stream_arbiter_sequence` 禁复活由 spec Scenario + 结构护栏 R12 兜底。
- 风险：`sync_fifo` 深度/flush 扩展、Bundle pack/unpack、skid buffer 改动导致既有位向量路径回归 ⇒ 现有 `test_stream_fifo_dual`/`test_stream_builder_backpressure_dual`/`test_stream_pipeline_dual`/`test_stream_arbiter_dual`/`test_axi_lite_crossbar` 等回归面 + 新增边界用例（非 2 次幂、DEPTH=1、flush、Bundle roundtrip、stall/skid）承接。
- 回滚路径：按项回退——删除新增 API/可选参数与对应测试；恢复 `stream_fifo` 的 2 次幂断言/容量语义及 `stream_fork(false)` 拒绝（同步恢复 ADR-057 D2 dated 订正记录与 ADR-045 修订指针）；撤销 D3.3 缺陷订正并恢复旧测试预期（须同时恢复被冻结缺陷的登记）；`stream-bus` 产品线无需回滚（未被本 ADR 触及），共享 selector 原语保留。

## 5. Verification（前瞻验收判据 —— 可勾选；实施后逐条回填 · AC 映射见元数据）

> 2026-12-17 回填：V1–V12 全部满足；关联 change 已归档（AC A1–A12 验收通过）；
> 测试证据与补测记录见 `.rddf/improvements/stream-interface-gap-remediation-2026-12.md`。

- [x] **V1 核心接口**：`ch_stream::isFree()` 对 `!valid` / `valid&&!ready` / `valid&&ready` 真值手推正确；`ch_stream::queue<DEPTH>()` 返回 `StreamFifoResult<T,DEPTH>` 且与 `stream_queue<DEPTH>` 行为等价，不自动改写调用方 ready/连接，消费端反压仍可由 `stream_fifo_connect_ready`/`<<=` 生效；既有 `fire()`/`isStall()` 回归不变。
- [x] **V2 FIFO 扩展**：`sync_fifo` 显式 DEPTH 支持任意 `>=1`（含 `DEPTH=1` 容量=1、3/5/6 非 2 次幂）push/pop 顺序/容量/occupancy/full/empty 手推正确；`flush` 真值表（flush=1 拍接口无握手、内部抑制读写、沿后清空、flush=0 正常；R2/R4 canonical 实参保持且护栏复跑绿）；既有 2 次幂与 `StreamBuilder::queue` 回归全绿；`stream_ready_ownership` 自测绿。
- [x] **V3 payload 泛化**：D3.1 封闭清单的每个组合子对 Bundle（`bundle_base`+`CH_BUNDLE_FIELDS_T`，含多字段/嵌套/ch_uint 字段）编译且逐字段往返一致（fifo/mux/demux/arbiter/pipe/fork/join）；**禁止** `ch_reg<Bundle>` 直接存储（变异：改回直接 reg/proxy ⇒ 字段读 0 ⇒ 判据红）；普通 C++ struct 明确不在支持面；位向量路径逐位不变。
- [x] **V4 仲裁策略与锁**：`lowerFirst` 在 0/1 同时有效时 0 获胜（与现有 priority 选 1/2 高索引优先对照）；`sequentialOrder` 严格顺序（当前期望口无 valid 时阻塞后续口、仅 `out.fire` 推进、回绕到 0、无 end-of-frame 语义）；`roundRobin + transactionLock` stall 期不换人、`output.fire` 才推进（`last_grant` 仅在 fire 更新）；合法矩阵 `{lowerFirst, roundRobin} × {noLock, transactionLock}` + `sequentialOrder`；既有 priority/roundRobin/lock 标称路径与新单引擎回归绿；`stream_arbiter_sequence` 符号不出现（spec Scenario + 护栏 R12）；`stream_ready_ownership` R8 扫描面扩至全部公开 stream 头 + `stream_` 前缀自由函数形态（或扩发现规则）+ 自测投毒绿。
- [x] **V5 异步 fork**：按 D3.6 方程手推逐拍真值（各输出独立消费、输入在所有输出消费完才 ready、`consumed` 同拍全消费后清零、N>=2、stall/reset 边界）；变异（删/错更新 `consumed` 或 in.fire 清零分支 ⇒ 红）；旧「必须抛异常」用例迁移；同步 fork 回归不变；ADR-057 D2 dated 订正与 spec MODIFIED 落地。
- [x] **V6 Safe-select Mux/Demux**：按 D3.7 `joinSel` 式手推判据：select token 恰好随一笔输出 fire 被消费一次；`out.ready=0` 时 select 不消费、路由/payload 稳定；`sel.valid=0` 时 out.valid=0 且 input.ready=0；**Mux 与 Demux 越界均**全 valid=0、input.ready=0、sel.ready=0；普通 `ch_uint` select 的既有 API/行为回归不变。
- [x] **V7 事务展长/计数**：D3.8 的 `Idle→Working→done→Idle` 状态表手推逐拍判据：`count` 在输入/trigger fire 拍捕获、输出 `count+1` 次、`id`/`last`/`done`/`working`/`available` 逐拍正确；反压/复位/`count=0`/连续事务边界；`StreamTransactionExtender` 与 `StreamTransactionCounter` 计数一致；`noDelay=true` 未引入。
- [x] **V8 WidthAdapter 选项**：`order=LOWER_FIRST/HIGHER_FIRST` 两个方向的位放置与输出顺序手推；默认 `padding=false` 对非整数倍宽度编译期拒收反例（旧静默截断必须变红）；`padding=true` 非整数倍窄→宽/宽→窄规则与边界；大位宽（`k*NB` 超过 8 位范围）移位正确；输出寄存（+1 拍）形态不变；整数倍默认调用既有测试逐位不变。
- [x] **V9 N 路 Join 与 join 缺陷订正**：旧 `stream_join` 错拍到达时先到输入 ready=0（不被消费）、全 valid 同拍行为逐位不变；新 `stream_join_combine` 2 路异型/N 路全部有效才 fire、ready 门控正确、bundle payload 字段逐项手推；变异（去掉 `AND_{j≠i} valid` 项 ⇒ 红）；既有 `stream_combine_with` 回归不变。
- [x] **V10 s2m_pipe 缺陷订正**：无冲突拍保持 0 拍 valid/payload 直通；下游在沿上拉低 ready 的冲突拍上游本拍发送数据不丢失（skid 接住并在后续输出）；`input.ready` 含 skid 占用项（不再纯 `RegNext(output.ready)`）；旧「无缓冲」期望迁移为 skid 行为判据并订正 `chlib-naming-honesty-registry` 的 s2m_pipe 行；变异（禁用 skid ⇒ 丢拍 ⇒ 红）；m2s/half pipe 回归不变。
- [x] **V11 文档与登记**：`docs/usage_guide/06-spinalhdl-comparison.md` 的 CppHDL 示例全部改为现行可编译 API（删三参 `stream_fifo(clk,rst,input)`、旧 `stream_fork(...,false)` 不可用描述/旧 arbiter 签名），工具清单含本 ADR 实施项，文档给出 Dispatcher 替代组合范式（`stream_demux` + `StreamTransactionCounter`）；capability spec delta（含 `chlib-stream-semantics`/`chlib-stream-arbitration` Purpose 与 `chlib-stream-ready-ownership` fork Scenario，其余 Scenario 逐字保留）与 Purpose `skip_specs`/人工同步登记落地；`chlib-naming-honesty-registry.md` 登记 + proposal `touched-components` 声明；新增测试按仓规登记/锚点同步；无静默 TODO/半截实现/被 skip 测试。
- [x] **V12 边界与共享回归**：验证不做项未被越界引入——无 CDC 组件、无 `ch_stream<ch_fragment<T>>` 组合子族、无 `stream_arbiter_sequence` 符号复活、未改 `include/axi4/stream_interconnect*` 与 `stream-bus` 产品线；`chlib::selector_arbiter.h` 原语（`round_robin_selector` 等）保留不被删除；共享组件回归面必跑：`AxiLiteCrossbar`（21 处使用 `stream_mux/demux`）、`EngineMS`（使用 `round_robin_selector`）、`examples/stream/*`、`examples/spinalhdl-ported/fifo/*` 相关既有测试（`ctest -L base` + `./run_all_ported_tests.sh` + `bash scripts/run_all_samples.sh`）。
