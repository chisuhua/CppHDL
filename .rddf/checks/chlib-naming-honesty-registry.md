---
scope: chlib 的**对外暴露**组合子（stream / fifo / selector 族 / FSM 族）
rule: capability `chlib-stream-arbitration` 的「仲裁器的命名与文档 MUST 与实现行为一致」
evidence: probe:scripts/verify_chlib_naming_honesty.sh
---

# chlib 命名诚实性**登记表**（B8）

> ⚠️ **为什么有这张表**：本仓反复出现「**名字/注释承诺了不存在的行为**」这一族缺陷
>   （`fwft_fifo` 承诺 FWFT 实则不是 · `stream_arbiter_sequence` 注释承诺
>   round-robin 实则 `priority_encoder` · `stream_arbiter_round_robin` 承诺轮转
>   实则恒传 0）⇒ ⇒ ⇒ **每次都靠「临时普查」发现 ⇒ ⇒ 下次还会漏**。
> ⇒ ⇒ 本表把「**哪些组件的名字曾经说谎 / 被改动过**」与「**它现在由哪条
>   行为用例锁定**」**绑定在一起** ⇒ ⇒ ⇒ 退化（用例被删）可被**自动检出**。

> ⚠️ **范围是「被改动过 / 名字说过谎」的组件**，**不是**全仓普查 ⇒ ⇒
>   「新增组件忘了登记」这一格**不由本表自动抓**（抓它需要全仓组件全集 ⇒ ⇒
>   那正是 B8 裁决时被**明确否决**的「全仓普查」义务）⇒ ⇒ 那一格由
>   capability 的 **per-change 义务** + 评审抓（见护栏 R3：最近的 chlib change
>   MUST 在 proposal 里列出它触及的组件 ⇒ ⇒ 那张列表 ⊆ 本表）。

## 登记表

| 组件 | 名字/注释**声称**的语义 | 判别性用例（**tag 或 macro**） | 登记原因 |
|---|---|---|---|
| `stream_demux` | 把一个上游流按 `select` **分流**到 N 路中的**一路**；上游 ready 由**被选中**输出的消费端驱动 | `tests/test_stream_demux_fork_dual.cpp` · `DUAL_BACKEND_TEST_PAIR` | 2026-11-02 方向修正（ADR-056）：修复前输出的 ready 由**输入**驱动（颠倒） |
| `stream_fork` | 把一个上游流**广播**到 N 路；同步模式下**全部**输出就绪才推进 | `tests/test_stream_demux_fork_dual.cpp` · `DUAL_BACKEND_TEST_PAIR` | 2026-11-02 同步语义落地（ADR-057）：修复前 `synchronous` 参数**不改变任何真实语义** |
| `stream_arbiter_round_robin` | **轮转**仲裁（持续有效的通道 MUST NOT 饿死）；stall 期选中/payload 稳定（`last_grant` 仅在 `output.fire` 推进，ADR-091 D3.3） | `tests/chlib/test_stream_arbiter_dual.cpp` · `[chlib][stream][arbiter][round_robin][grant][ready][dual]` | 2026-10-31 真轮转修复（修复前恒传 `last_grant = 0_d` ⇒ 低位通道饿死）⇒ 2026-11-03 首次双后端验证 ⇒ 2026-12-16 ADR-091 D3.3 stall 期稳定订正（改由 `stream_arbiter_engine` 薄封装）⇒ 登记 |
| `stream_arbiter_priority` | 固定优先级仲裁（**高位优先**：`priority_encoder` 的语义） | `tests/chlib/test_stream_arbiter_dual.cpp` · `[chlib][stream][arbiter][priority][grant][ready][dual]` | 2026-11-03 首次双后端验证 ⇒ 登记（⚠️ 方向 = **高位优先**，与 `priority_selector` 的低位优先**相反** ⇒ 名字里的「优先级」在本仓含义不唯一）|
| `sync_fifo` | 同步 FIFO；`q_async` = **FWFT / show-ahead**（0 拍队首视图） | `tests/test_stream_fifo_dual.cpp` · `DUAL_BACKEND_TEST_PAIR` | 2026-10-22 FWFT 语义确立（0 拍 `aread`） |
| `stream_fifo` | stream 包装的 FIFO；`pop_stream.payload` = **FWFT（0 拍）** | `tests/test_stream_fifo_dual.cpp` · `DUAL_BACKEND_TEST_PAIR` | 2026-10-22 同上 |
| `stream_m2s_pipe` | master→slave 管道；`valid`/`payload` 各延迟 **1 拍**；下游停顿时 MUST **保持**数据 | `tests/chlib/test_stream_pipeline_dual.cpp` · `[chlib][stream][pipeline][m2s][ready][dual]` | 2026-11-01 ADR-055 重写（修掉「下游一停顿就丢数据」）⇒ 2026-11-03 首次双后端验证 ⇒ 登记 |
| `stream_s2m_pipe` | slave→master 管道：无冲突拍 `payload`/`valid` **0 拍**直通、`ready` 延迟 **1 拍**；冲突拍由 1 深度 skid buffer 承接（`input.ready` 含 skid 占用项） | `tests/chlib/test_stream_pipeline_dual.cpp` · `[chlib][stream][pipeline][s2m][ready][dual]` | 2026-11-01 ADR-055 重写 ⇒ 2026-11-03 首次双后端验证 ⇒ 2026-12-16 ADR-091 D3.3 补 skid（修掉下游拉低 ready 时丢拍）⇒ 登记 |
| `stream_half_pipe` | 半带宽管道；**全信号寄存**且**隔拍**才接收 | `tests/chlib/test_stream_pipeline_dual.cpp` · `[chlib][stream][pipeline][half][ready][dual]` | 2026-11-01 ADR-055 重写（修掉「toggle 由传输驱动 ⇒ 无数据时死锁」）⇒ 2026-11-03 首次双后端验证 ⇒ 登记 |
| `priority_encoder` | 优先级编码器：**编号最大**的置位优先（**高位优先**） | `tests/chlib/test_stream_arbiter_dual.cpp` · `[chlib][stream][arbiter][priority][grant][ready][dual]` | 2026-11-03 `header-self-containment-fix-2026-11` 订正了它的**头注释**（原文写「优先处理低位」⇒ 与实现**相反**；实测 `priority_encoder<4>(0b1010) == 3`）⇒ ⇒ 该方向由 `stream_arbiter_priority` 的 `[priority][grant]` 用例锁定 ⇒ 登记 |
| `ch_state_machine` | 「`tick_state()` 能推进状态」「`is_built()` 表示 DSL 已 build」「`current_state()` 返回运行时状态」—— 三条**均不成立**（前者重复发射节点、中者只看状态定义是否注册、后者返回**编译期** entry）⇒ ⇒ 三者已按 ADR-050 移除 / 改名 | `tests/test_chlib_composability_api.cpp` · `[dtor][composability]` | 2026-11-09（ADR-067 / P15）：该类型被改动（新增 `dtor_detection` 第三模板实参 + `check_unresolved()`），且历史上是**名字说谎**最集中的组件 ⇒ 按本表自身的范围定义（「被改动过 / 名字说过谎」）登记；判别性用例 = 可组合性契约（析构异常规格 / 拾取落差 / 子进程兜底） |
| `priority_selector` | 优先级选择器；**最低**置位优先（低位优先级更高） | `tests/chlib/test_selector_arbiter_dual.cpp` · `[chlib][selector][priority][grant][dual]` | 2026-11-03 首次双后端验证（方向只有多位同时置位时才可观测）⇒ 登记 |
| `round_robin_selector` | 轮转选择器；扫描起点 = **上次授予位置 + 1**（环绕） | `tests/chlib/test_selector_arbiter_dual.cpp` · `[chlib][selector][round_robin][grant][dual]` | 2026-11-03 首次双后端验证（**有生产消费者**：`include/chlib/stream.h` 的 `stream_arbiter_round_robin`）⇒ 登记 |
| `stream_narrow_to_wide` | 累积 `RATIO` 个窄字为**一个**宽字；`order=LOWER_FIRST` 默认 `[k*NB,(k+1)*NB)`、`HIGHER_FIRST` 反向 `(RATIO-1-k)*NB`；`padding=false` 非整数倍编译期拒收、`padding=true` 显式截断/补 0；宽字**含最后一个窄字**且**组间隔离**；输出 `valid`/`payload` **寄存器化**（+1 拍） | `tests/chlib/test_stream_width_adapter_dual.cpp` · `[chlib][stream][width_adapter][narrow_to_wide][dual][adr064]` | 2026-11-03 ADR-064 重写：修复前**一仿真就 SIGSEGV**、且宽字**缺最后一个字** + 累积器不清零（跨组污染）|
| `stream_wide_to_narrow` | 把宽字拆成 `RATIO` 个窄字；`order=LOWER_FIRST` 默认低字节优先、`HIGHER_FIRST` 反向切片；`padding=false` 非整数倍编译期拒收、`padding=true` 末字高位补 0；输出满时上游 `ready=0` | `tests/chlib/test_stream_width_adapter_dual.cpp` · `[chlib][stream][width_adapter][wide_to_narrow][dual][adr064]` | 同上（修复前 `initialize()` SIGSEGV + `input.ready` 用 `operator=` ⇒ 上游收不到反压）|
| `stream_width_adapter` | 按位宽**自动择向**的泛型入口；透传 `order`/`padding` 选项；同宽 ⇒ 零状态直通 | `tests/chlib/test_stream_width_adapter_dual.cpp` · `[chlib][stream][width_adapter][passthrough][dual][adr064]` | 同上（修复前同宽分支同样 SIGSEGV）|
| `stream_arbiter_lock` | **租借式**仲裁：一旦授予某通道，**保持选中直到事务完成**（`valid & ready`）；输出 `valid` = **选中通道**的 valid；输出 payload = **选中通道**的 payload | `tests/chlib/test_stream_arbiter_lock_dual.cpp` · `[chlib][stream][arbiter][lock][select][dual][adr065]` | 2026-11-03 ADR-065 修复：修复前选择由**建图期求值**的 C++ `if` 决定 ⇒ **恒选通道 0 且输出别的通道的 payload**（静默数据损坏）；且锁存**从未实现**（`ch_reg` 的 C++ 赋值）；`out.valid` 用「任一通道 valid」 |
| `round_robin_arbiter` | selector 层的**轮转**原语：自持 `ptr_reg`，`next_ptr` = 被授予位 + 1（环绕）⇒ **每拍推进**、无饿死 | `tests/chlib/test_stream_arbiter_lock_dual.cpp` · `[chlib][selector][round_robin_arbiter][rotation][dual][adr065]` | 2026-11-03 ADR-065 修复：修复前 `UpdatePriority` 的外层 `if (result.valid)` **建图期恒假** ⇒ `next_ptr` **恒 0** ⇒ 实为「固定最低位优先」⇒ 低位通道饿死高位通道 |

| `stream_mux` | 按 `select` 从 N 路中选一路输出；支持 Bundle payload（pack→mux→unpack）；被选输入与输出同拍 ready（forward 类形态 E） | `tests/chlib/test_stream_gap.cpp` · `[chlib][stream][gap][v3][bundle]` | 2026-12-16 ADR-091 D3.1 Bundle payload 支持（pack/unpack；禁 `ch_reg<Bundle>`）⇒ 登记 |
| `stream_join` | 等所有输入有效才传输；`input[i].ready = output.ready & AND_{j≠i} valid[j]`（ADR-091 D3.3 错拍门控订正） | `tests/chlib/test_stream_gap.cpp` · `[chlib][stream][gap][v9][join]` | 2026-12-16 ADR-091 D3.3 dated 缺陷订正（修复错拍先到输入被误消费）⇒ 登记 |
| `stream_arbiter_engine` | 单一参数化仲裁引擎（策略 `higher_first`/`lower_first`/`round_robin`/`sequential_order` × 锁 `no_lock`/`transaction_lock`） | `tests/chlib/test_stream_gap.cpp` · `[chlib][stream][gap][v4][arbiter]` | 2026-12-16 ADR-091 D3.4 单引擎收敛（旧三仲裁器薄封装委托）⇒ 登记 |
| `stream_arbiter_lower_first` | 低索引优先仲裁（与 `stream_arbiter_priority` 高位优先显式对照） | `tests/chlib/test_stream_gap.cpp` · `[chlib][stream][gap][v4][arbiter]` | 2026-12-16 ADR-091 D2#11/D3.4 新增 ⇒ 登记 |
| `stream_arbiter_sequential_order` | 严格顺序仲裁（只授予当前期望口；当前口无 valid 阻塞后续；仅 `out.fire` 推进；越界回绕；固有 transactionLock；无 end-of-frame 语义） | `tests/test_stream_gap_dual.cpp` · `[chlib][stream][gap][v4][arbiter][sequential_order][dual]` | 2026-12-16 ADR-091 D2#12/D3.4 新增 ⇒ 登记 |
| `stream_mux_with_select` | Safe-select Mux（joinSel 式全同步握手）：select 为 Stream token，恰好随一笔输出事务消费一次；越界 select ⇒ out.valid=0 / 全 input.ready=0 / sel.ready=0 | `tests/chlib/test_stream_gap.cpp` · `[chlib][stream][gap][v6][mux]` | 2026-12-16 ADR-091 D2#16/D3.7 新增 ⇒ 登记 |
| `stream_demux_with_select` | Safe-select Demux（joinSel 式全同步握手）：select token 与一笔输入事务绑定；越界 select ⇒ 全输出 valid=0 / input.ready=0 / sel.ready=0 | `tests/chlib/test_stream_gap.cpp` · `[chlib][stream][gap][v6][demux]` | 2026-12-16 ADR-091 D2#16/D3.7 新增 ⇒ 登记 |
| `stream_join_combine` | N 路异构 payload 汇合：输出 payload 为 Bundle（字段按输入顺序低位先），全部有效才 fire，ready 门控与 `stream_join` 同型 | `tests/chlib/test_stream_gap.cpp` · `[chlib][stream][gap][v3][bundle]` | 2026-12-16 ADR-091 D2#19/D3.1 新增 ⇒ 登记 |
| `stream_transaction_extender` | StreamTransactionExtender（noDelay=false）：Idle→Working（输出 count+1 笔，driver(id,payload,last)）→done→Idle；Working 期 input.ready=0 | `tests/test_stream_gap_dual.cpp` · `[chlib][stream][gap][v7][transaction][extender][dual]` | 2026-12-16 ADR-091 D2#18/D3.8 新增 ⇒ 登记 |
| `stream_transaction_counter` | StreamTransactionCounter（noDelay=false）：trigger_fire 捕获 count 进入 working；target_fire 递增 value；`last=(counter>=captured)&working`；`done=last&target_fire`；`available=(!working) OR done` | `tests/chlib/test_stream_gap.cpp` · `[chlib][stream][gap][v7][transaction]` | 2026-12-16 ADR-091 D2#18/D3.8 新增 ⇒ 登记 |

## 变更记录

| 日期 | 变更 |
|---|---|
| 2026-11-02 | **创建**（B8 落地：5 条登记 ⇒ `stream_demux` / `stream_fork` / `stream_arbiter_round_robin` / `sync_fifo` / `stream_fifo`）⇒ 护栏 R14 守「登记不漂移 + 判别性用例不消失」 |
| 2026-11-03 | **+6 条**（路线 B G/H/I 批触达的组件）⇒ `stream_m2s_pipe` / `stream_s2m_pipe` / `stream_half_pipe`（ADR-055 重写过的三个 pipe）· `priority_selector` / `round_robin_selector`（首次双后端验证）· `stream_arbiter_priority`（首次双后端验证）⇒ ⇒ 触发护栏 **R3**（最近的 chlib change MUST 声明 `touched-components`） |
| 2026-11-03 | **+3**：`stream_narrow_to_wide` · `stream_wide_to_narrow` · `stream_width_adapter`（ADR-064 重写）⇒ 登记 **11 → 14**；⚠️ 同时**删除** `stream_extend` / `stream_truncate`（零消费者 + 零测试 + 静默失效）⇒ **MUST NOT** 登记它们（R1 会检「登记 ⊆ 组件全集」）|
| 2026-11-03 | **+2**：`stream_arbiter_lock` · `round_robin_arbiter`（ADR-065 修复两处「建图期求值」缺陷）⇒ 登记 **14 → 16** |
| 2026-11-03 | **+1**：`priority_encoder`（`header-self-containment-fix-2026-11` 订正其头注释「优先处理低位」⇒ 实为**高位优先**）⇒ 登记 **16 → 17** |
| 2026-11-09 | **+1**：`ch_state_machine`（ADR-067 / P15：析构异常规格 ⇒ 第三模板实参）⇒ 登记 **17 → 18** ⇒ ⚠️ 该行是 R3 首次触发的直接后果：P15 的 change 触及 chlib 组件，但该组件此前**不在**登记表里 ⇒ 护栏转红 ⇒ 补登记（不是把标记写成空） |
| 2026-12-16 | **+10 新登记 + 4 行语义订正**（ADR-091 stream 接口组件库补全）：`stream_mux` / `stream_join` / `stream_arbiter_engine` / `stream_arbiter_lower_first` / `stream_arbiter_sequential_order` / `stream_mux_with_select` / `stream_demux_with_select` / `stream_join_combine` / `stream_transaction_extender` / `stream_transaction_counter`；订正 `stream_s2m_pipe`（skid）/ `stream_arbiter_round_robin`（stall 稳定）/ `stream_narrow_to_wide`、`stream_wide_to_narrow`、`stream_width_adapter`（order/padding）|
