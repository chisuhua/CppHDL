# AGENTS.md 历史变更流水（归档）

> **来源**：本文件是根 `AGENTS.md` 的 `## NOTES` / `## 已消除的过时信息` /
> `## C-CLASS REFACTOR` 三段，以及 `## KNOWN LIMITATIONS` 中**已解决**条目的
> **逐字归档**。
>
> **归档日期**：2026-11-05（根 `AGENTS.md` 从 **393,052 B / 1753 行 / 150,663 token**
> 精简到 **46,193 B / 491 行 / 15,358 token**，**−90%**）。
>
> **为什么归档**：根 `AGENTS.md` 是**每次 agent 会话都注入上下文**的文件 ⇒
> 它承载的必须是「**当前态约束**」，不是「变更流水账」。而流水的真源已经存在三份：
> `openspec/changes/archive/`（每个 change 的 proposal / design / tasks）、
> `docs/adr/`（66 个 ADR）、以及 git history ⇒ 留在 `AGENTS.md` 里只是
> **第四份副本**，而且是唯一一份**每次会话都要付费**的副本。
> ⇒ 流水回流由 `scripts/verify_agents_size.sh` 守住（FAIL 阈值 72 KiB）。
>
> **本文件的用法**：**按需检索**，不要整篇读。找「某个组件当年的坑」用
> `grep -n '<组件名>' docs/archive/agents-notes/AGENTS-NOTES-2026-11.md`。
>
> **内容保真**：以下每个条目**逐字**保留（含全部 `⚠️` / `🔴` / `⇒ ⇒` 记号与
> 手推金标）。条目之间按月份重排，条目**内部**未作任何改动。

---

## 目录

| 章节 | 内容 |
|------|------|
| [2026-11](#2026-11) | 51 条 —— 双后端 parity 路线 A/B/C · ADR-063/064/065 · 层次化 RTL T3-①～④ · 根 `AGENTS.md` 二次瘦身（2026-11-19）|
| [2026-10](#2026-10) | 25 条 —— chlib stream/FIFO/FSM 语义收敛 · multi_if 接受面 · AXI4 peripheral · RV32I 单源化 |
| [杂项](#杂项无日期条目) | 11 条 —— 无日期条目（测试计数口径 / perf 套件说明）|
| [已消除的过时信息](#已消除的过时信息历史记录) | 曾经有过、后来被消除的过时说法（**不构成当前约束**）|
| [C-CLASS REFACTOR](#c-class-refactor-2026-06-completed) | 2026-06 的 C++ 类重构记录（含 rollback tag 表）|
| [附录](#附录--从-known-limitations-移出的已解决条目逐字) | 从根 `AGENTS.md` 的 `## KNOWN LIMITATIONS` 移出的**已解决**条目（逐字）|


## 2026-11

- **2026-11-02 `sread` 的禁读拍语义两后端分歧收口（`sread-disable-cycle-divergence-2026-11`）**
  → 真 parity 分歧：`ch_mem::sread(addr, enable)` 在 **`enable == 0`** 时
  **Simulator 保持上一拍值**（`src/ast/instr_mem.cpp` 的 `if (!enabled) return;`）
  而**生成的 Verilog 清零**（`src/codegen_verilog.cpp` 的 `else proxy <= 1'b0;`）。
  ⚠️ **那个 `else` 不是 reset 分支** —— 按 Verilog 的 **dangling-else** 规则它与
  **内层** `if (en)` 配对 ⇒ 「`enable == 0` 清零」；`default_reset` 为高时整个外层
  体被跳过（保持）。原源码注释写「Reset branch clears the read proxy」⇒
  **措辞与实现相反**，已订正（只改注释，生成代码逐字节不变）。
  ✅ **裁决 = 对齐 Verilog（清零）**：只改 Simulator 一侧 ⇒ 既有用户生成的 Verilog
  **零变化**；且「不读就没有数据」比「读到上一拍的陈旧值」更不易被下游误用。
  否决「对齐 interpreter（保持）」：需给生成的 `always_ff` 另加真正的 reset 分支
  （否则复位期间 proxy 保持 X），改动面更大且**改变对外 RTL 行为**。
  ⚠️ **影响面实测**：`aread` **不受影响**（恒传 `nullptr` ⇒ 无 enable；interpreter
  的 async 分支同形代码**不可达**，已加防复发注释）；受影响的生产组件**只有
  `chlib::memory`** 的 `single_port_ram` / `dual_port_ram`（`sread(addr, !we)` ⇒
  **写的那一拍就是禁读拍**）。`chlib/fifo.h` 用恒 `ch_bool(true)` ⇒ 不受影响。
  ⚠️ **为什么此前零覆盖**：`tests/test_mem.cpp` 里 sread 相关的 4 个 SECTION 全是
  **结构断言**（不跑仿真）；`tests/test_mem_connection.cpp:43` 虽有可变 `enable_in`
  端口但用例**恒驱动 1** ⇒ 禁读拍从未被任何测试触及。
  ✅ **判据**：`tests/test_mem_sread_disable_dual.cpp`（**24 == 2 × 12**）+
  `tests/chlib/test_memory_dual.cpp`（**26 == 2 × 13**，写拍 = **0**）。
  **变异 2/2 全抓**：M1 把 interpreter 改回 `return;`（**复现原分歧**）⇒ 2 failed ·
  M2 把 codegen 改成禁读拍保持（删 dangling else）⇒ 2 failed。
  ⇒ `test_memory_dual` 的写拍期望值 = 0 ⇒ 任一侧回归「保持」即红 ⇒ **回归探针**。
  ✅ **计数**：`CTEST_TOTAL` 222 → **224** · `VERILATOR_E2E_TOTAL` 54 → **56** ·
  `DUAL_BACKEND_PARITY_TOTAL` 45 → **47** · `PAIRS` 233 → **237** ·
  non-perf 211 → **213** · `tests/test_*.cpp` 126 → **127** ·
  `tests/chlib/test_*.cpp` 40 → **41**。`ctest -LE perf` **213/213** 零回归
  （interpreter 改动影响面广 ⇒ 必须全量）。capability `mem-read-timing`
  **ADDED ×1** ⇒ 归档**禁** `--skip-specs`。
  ⚠️ **连带解锁**：路线 A 的 **D 批**（`test_mem_comb_read` / `test_mem_connection` /
  `test_mem_timing`）此前被本分歧阻塞（`enable` 是端口）⇒ 现可推进（另批次）。

- **2026-11-02 路线 A（D 批）第 1 个文件 —— `ch_mem` 读端口的 4 种**连接形态**进双后端 parity**
  → `tests/test_mem_connection_dual.cpp`（**新**，4 个 `DUAL_BACKEND_TEST_PAIR` /
  **40 == 2 × 20** 断言）⇒ parity **47 → 48** 文件 / **237 → 241** pair
  （`CTEST_TOTAL` 224 → **225** · `verilator_e2e` 56 → **57** · non-perf 213 → **214** ·
  `tests/test_*.cpp` 127 → **128**）；**无 spec 变更**（`skip_specs: true`）。
  ⚠️ **为什么这 4 条连接形态值得单独钉**：`ch_mem` 的读端口是**虚构节点**（它自己
  没有 Verilog 信号），数据靠 `data_proxy` 承载 ⇒ codegen 必须同时做对三件事：
  ① **跳过**「`src(0)` 是 mem read port」的 proxy 赋值（否则双驱动）· ② `print_output`
  的代理链遍历**不得越过** read port（否则 `assign out = <read_port>` 引用**未声明**
  信号）· ③ **不把** `type_mem_read_port` 放进 wire 声明 ⇒ ⇒ **任一错了单后端测试
  完全看不见**（interpreter 走 `data_map`，不经过这些 codegen 分支）。
  ⇒ 与 `test_mem_sread_disable_dual`（**禁读拍**）和 `test_mem_read_timing_dual`
  （**时序**）**正交**：本文件 `enable` 恒 1。
  ⚠️ **与原 DUT 的两处有意偏离**：① **省略** `clk_in`/`rst_in`（原 DUT 声明了但
  **从未驱动也从未使用** ⇒ 双后端下未驱动端口读到**未定义值**，保留只引入风险）·
  ② 不复制 `toDAG(...)` 调试调用。⚠️ 原文件 **MUST NOT 修改**。
  ✅ **变异 2/2 全抓**：M1' sync 读端口恒读地址 0 ⇒ **3 failed** · M2 aread 恒读
  地址 0 ⇒ **1 failed**。⚠️ **如实登记一条无效变异**：原计划 M1（`always_ff` 里的
  `<=` 改 `=`）实测**恒绿** ⇒ 在「只在 `tick()` 后读」的模型下两者**语义等价**
  （阻塞赋值同样只在沿上生效）⇒ 该变异**不改变可观测行为**，不是判别力缺口。

- **2026-11-02 路线 A（D 批）第 2 个文件 —— `ch_mem` 的**写口 × `aread` 交互**进双后端 parity**
  → `tests/test_mem_comb_read_dual.cpp`（**新**，2 个 `DUAL_BACKEND_TEST_PAIR` /
  **14 == 2 × 7** 断言）⇒ parity **48 → 49** 文件 / **241 → 243** pair
  （`CTEST_TOTAL` 225 → **226** · `verilator_e2e` 57 → **58** · non-perf 214 → **215** ·
  `tests/test_*.cpp` 128 → **129**）；**无 spec 变更**（`skip_specs: true`）。
  ⚠️ **本批最重要的产出不是代码，而是一次「可转性」否定**：交接文档判「6 可转」，
  逐个读断言实现后**实际只有 2 个**有增量 ⇒ ⇒ **初稿的 5 个 pair 里砍掉 3 个**
  （自查发现，不是审稿要求）：① `:289` / `:323`（aread 0-cycle / sread 1-cycle）
  **已被** `tests/test_mem_read_timing_dual.cpp` 覆盖，且用的是**同一判别形态**
  （寄存器驱动地址）+ **同一组初值与期望值**（0xE5 / 0xD4 / 0xE5…）⇒ 再写一份 =
  **零增量重复**（初稿那两个 pair 就是这么写的 ⇒ 已删）；② `:203` / `:247`
  （输入地址 + `tick()` 后读）**对 0/1-cycle 零判别力**（见下 T2）且数据通路已被
  `test_mem_connection_dual` 覆盖 ⇒ 连「非时序的数据通路 pair」也**不值得保留**
  （初稿曾写了一个 `pair 5` 专门承载它 ⇒ 变异实测**没有任何变异能抓它** ⇒ 删）；
  ③ `:368` / `:439` 是 **codegen 文本断言**，与跑哪个后端**无关**。
  ⇒ ⇒ 真实空缺 = 裸 `ch_mem` 的**写口 × `aread` 交互**：实测三个 mem dual 文件的
  `.write(` 计数全为 **0**，`tests/chlib/test_memory_dual.cpp` 的写口属
  `chlib::memory` **RAM 族**（不是 `ch_mem`）⇒ ⇒ 本文件钉
  **跨拍写后读 + `we=0` 不写**（pair 1）与**同拍写+aread 的写后值 + 持久化**（pair 2）。
  🔴 **T2（新登记的通用陷阱，比本批本身重要）**：`set_input_value(addr) → tick() →
  get_port_value()` **无法区分 0-cycle 与 1-cycle** —— 地址是输入端口，TB 在 `tick()`
  之前就写进 `data_map_` ⇒ 沿上采样到的已是新地址 ⇒ 两种时序**观测值相同**；
  ⚠️ 「tick 之间观测」也救不了（`get_port_value` 只读 `data_map_`，
  `include/simulator.h:113-140`；`set_input_value` 不触发组合求值 ⇒ 两侧都读到上一拍）。
  ⇒ ⇒ **唯一可判别的形态 = 地址由「同沿提交的 `ch_reg`」驱动**（沿前值 ≠ 沿后值）
  ⇒ ⇒ 这也是为什么 `:289` / `:323` 那类**必须**用寄存器形态，而 `:203` / `:247` 那类
  **不可能**有判别力。
  ✅ **变异 4/4 全抓**（每条先确认仍可编译；还原用 `cp` 后重建）：M1 codegen
  `aread`→`always_ff` ⇒ pair 2 · M2 interpreter `aread` 归入 sequential（历史 drift）
  ⇒ pair 2 · M3 codegen 写口忽略 `we` ⇒ pair 1（`:185` 先红，读回 `0x00`）+ pair 2 ·
  M4 codegen 写口忽略地址 ⇒ pair 1 + pair 2。⇒ **每条 pair 都有 ≥2 条变异能抓它**（无填充 pair）。
  ⚠️ **一处新增（不是转换，已登记）**：pair 1 的 `we=0` 却给 `wdata=0x77` 的负向对照
  在原文件里**不存在**（原文件的 `we=0` 拍从未验证「真的不写」）⇒ 它让同一条断言
  同时判别三种失败模式（写没落地 ⇒ 0xF6 · `we` 被忽略 ⇒ 0x77 · 写串槽 ⇒ 其它初值）。
  ⚠️ **对 planner 判据的影响（build 不擅自改）**：`objective-test-coverage-100pct` §2
  的「路线 A 剩余 **12**，逐个复核全部成立」里**至少有 2 个（`test_mem_comb_read`
  的时序对）不带来新覆盖**（已被 `test_mem_read_timing_dual` 覆盖）⇒ ⇒ **可达上限
  需要 planner 复核**（本次只把「现状」跟到实测 **49**）。

- **2026-11-02 路线 B（新文件）—— chlib 三个**零覆盖**组件进双后端 parity**
  → 3 个**新**文件：`tests/chlib/test_bitwise_dual.cpp`（2 pair / **100** 断言/后端）·
  `tests/chlib/test_onehot_dual.cpp`（3 pair / **16**）· `tests/chlib/test_forwarding_dual.cpp`
  （1 pair / **10**）⇒ parity **49 → 52** 文件 / **243 → 249** pair
  （`CTEST_TOTAL` 226 → **229** · `verilator_e2e` 58 → **61** · non-perf 215 → **218** ·
  `tests/chlib/test_*.cpp` 41 → **44**）；**无 spec 变更**（`skip_specs: true`）。
  ⚠️ **本批的真正产出是「实测覆盖矩阵」**：把「含 `DUAL_BACKEND_TEST_PAIR(` 调用」的
  源文件全集 × `include/chlib/*.h` 求交 ⇒ ⇒ 得出**零 dual 覆盖**的 chlib 组件清单
  = `arithmetic_advance.h` · `bitwise.h` · `onehot.h` · `selector_arbiter.h` ·
  `stream_arbiter.h` · `stream_pipeline.h` · `stream_width_adapter.h`
  ⇒ ⇒ **且发现原计划（E/F 批）漏了两个高价值目标**（`test_bitwise.cpp` 与
  `test_arithmetic_advance.cpp` **不在**任何批次里）⇒ ⇒ 路线 B 的"新文件"池
  **不是 1–3 个，而是 7 个** ⇒ ⇒ 这直接改变「可达上限」的算法（需 planner 重算）。
  ⚠️ **三问判据之外补了第 4 问**：本批 3 个目标的既有单后端测试**形态上不可转换**
  （`test_bitwise.cpp` 全是**裸 context** ⇒ R6 排除项 · `test_onehot.cpp` 用
  **21 个 SECTION** ⇒ R6 排除项 · `test_forwarding.cpp` 8 个里 **6 个**是函数式
  裸 context）⇒ ⇒ **「形态不可转换」≠「不值得覆盖」** ⇒ ⇒ 必须允许**新写**路线
  （自带 DUT + 手推期望）⇒ ⇒ 而"新写"要求期望值**手推** ⇒ ⇒ 手算笔误的风险上升
  ⇒ ⇒ 本批实测到一次：`bit_field_insert` 的 `0xE2|0x14` 被手算成 `0xE6`
  （实为 **0xF6**）⇒ ⇒ 被**双后端一致地**证伪 ⇒ ⇒ 改为按实现公式逐行重算
  （**不是**抄仿真输出）⇒ 「两后端一致地红 ⇒ 同一处推导错」这条反向判据的又一实例。
  🔴 **两条判别力边界（如实登记）**：① `onehot_dec`/`onehot_enc` 的**链方向**在
  **合法单置位输入**下**不可判别**（方向只改多置位结果，而多置位是**未定义**行为
  ⇒ 本文件**只断言合法输入** ⇒ 不冻结未定义行为 ⇒ 代价 = 方向变异抓不到）；
  ② `bit_field_insert` 的 `inserted2` 与 `inserted3` **同函数** ⇒ M5 先在
  `inserted3` 转红 ⇒ `inserted2` 无**专属**变异。
  ✅ **变异 15/15 全抓**（每条先确认仍可编译；还原用 `cp` 后重建）：bitwise M1–M9
  （链方向 / 逐位贡献 / 移位量 / 反馈取反 / 忘记清域 / 源位未互换）· onehot O1–O3 ·
  forwarding F1–F3（`is_jump` 取反 = ADR-047 D4 的核心 · 档位比较取反 · 两档源互换）。
  ⚠️ **零 DUT 复制**：onehot / forwarding 两个文件**直接用库组件**当 DUT
  （`chlib::onehot_dec_module<4>` · `chlib::onehot_enc_module<4>` ·
  `chlib::ForwardingMux<32>`）⇒ ⇒ 测的就是**生产代码本身**（先例：
  `tests/test_blt_debug_behavior.cpp`）。

- **2026-11-02 路线 A（D 批）第 3 个文件 —— `ch_mem` 的两个**新 codegen 形态**进双后端 parity**
  → `tests/test_mem_multiplex_dual.cpp`（**新**，2 个 `DUAL_BACKEND_TEST_PAIR` /
  **28 == 2 × 14** 断言）⇒ parity **52 → 53** 文件 / **249 → 251** pair
  （`CTEST_TOTAL` 229 → **230** · `verilator_e2e` 61 → **62** · non-perf 218 → **219** ·
  `tests/test_*.cpp` 129 → **130**）；**无 spec 变更**（`skip_specs: true`）。
  ⚠️ **本批 3 个 DUT 形态里只有 2 个有增量**（`test_mem_timing.cpp` 的 7 个用例逐个过
  4 问后：`:535` 禁读拍 ⇒ 已被 `test_mem_sread_disable_dual` 覆盖 · `:389`/`:435`
  写后读 ⇒ 已被 `test_mem_comb_read_dual` 覆盖 · `:306` aread+init ⇒ 已被
  `test_mem_connection_dual` pair 2 覆盖）⇒ ⇒ 剩下的新形态 =
  ① **`select()` 的操作数里嵌读端口**（mux 的 false 分支 = 读端口的 **data proxy**
  ⇒ codegen 必须引用**已声明**的那个 proxy，而不是那个**虚构**的 `read_port` 节点）
  ② **同一 mem 上两个读端口**（既有 dual 文件每个 DUT **只有一个**读端口）。
  ✅ **变异 3/3 全抓**：N1 sync 读端口恒读地址 0 · N2 写口忽略 `we` · N3 写口忽略地址。
  🔴🔴 **本批最重要的产出是 N4 挖出的【框架层不变量】** —— 我按 T2 预测
  「N4（`aread` 改发射 `always_ff`）会**恒绿**（无效变异）」，**实测转红**，追查后机制确定：
  ① 把该变异生成的 `top.v` 用**独立简易 harness** 驱动（同 rst 脉冲 + 同 clk 0→1→0）
  ⇒ **读到正确值** ⇒ ⇒ **生成的 Verilog 语义本身没错**（含 dangling-else：
  `if (!rst) if (1'b1) proxy <= mem[a]; else proxy <= 0;` 的 `else` 绑**内层** `if`）；
  ② `Simulator::tick()` 的 `eval()`（⇒ `eval_sequential()` ⇒ Vtop 时钟 0→1→0）
  **只在 `default_clock_instr_` 存在时**才调用；
  ③ 而 `src/simulator_init.cpp:153` 有一行
  `if (sequential_instr_list_.empty()) default_clock_instr_ = nullptr;`
  ⇒ ⇒ **无时序节点的设计**（pair 2 的 DUT 只有 `aread` + `ch_out`）⇒ 时钟**从不翻转**
  ⇒ `always_ff` **永不触发** ⇒ 读出 **0**（无任何报错）。这也解释了 pair 1（用 `sread`
  ⇒ 时序表非空）在同一变异下**完好**。
  ⇒ ⇒ **不变量（待独立立项）**：「codegen 为该设计发射了任一 `always_ff`」 ⟺
  「Simulator 的 `sequential_instr_list_` 非空」—— 两者漂移 ⇒ 生成的时序逻辑**静默不工作**。
  ⚠️ 当前是否有**其它**构造也在漂移（例如某个组件发射 `always_ff` 但全组合）**未审计**
  ⇒ 独立立项，本 change 不追。
  ⚠️ **T2 的表述因此收窄**（原文写「本文件两个 DUT 对 0/1-cycle 零判别力」**过强**）：
  正确说法 = 「对 **0/1-cycle 采样语义**不判别（地址来自 TB 驱动的输入端口 ⇒ tick 前已进
  `data_map_`）」;**但**「`aread`→`always_ff` 这个形态替换**会**转红」⇒ 二者并不矛盾
  （N4 抓的不是 0/1-cycle 采样，而是「时钟压根没 toggle」）。

- **2026-11-02 路线 B（新文件）—— `chlib/arithmetic_advance.h` 首次进双后端 parity**
  → `tests/chlib/test_arithmetic_advance_dual.cpp`（**新**，3 个 `DUAL_BACKEND_TEST_PAIR` /
  **208 == 2 × 104** 断言）⇒ parity **53 → 54** 文件 / **251 → 254** pair
  （`CTEST_TOTAL` 230 → **231** · `verilator_e2e` 62 → **63** · non-perf 219 → **220** ·
  `tests/chlib/test_*.cpp` 44 → **45**）；**无 spec 变更**（`skip_specs: true`）。
  ⚠️ **不是转换**：`tests/chlib/test_arithmetic_advance.cpp` 用**裸 context**
  （`ctx_swap`、零 `ch_device`、无顶层端口）⇒ 命中 R6 排除项 ⇒ 结构上不可转换；
  **且它不在任何既有批次清单里**（E/F 批都没列）⇒ 计划漏项的第二个实例
  （第一个是 `test_bitwise.cpp`）。
  ✅ **变异 12/12 全抓，且每个断言组都有专属变异**（red 行互不相同）：
  `:254` cla_sum（A1 `carry_in` 被忽略）· `:256` cla_carry（A2 取错位）·
  `:258` csa_sum（A3 丢掉第三个操作数）· `:260` csa_carry（A4 忘左移）·
  `:277` wallace（A5 乘法→加法）· `:281` booth（A6 乘法→恒等）·
  `:283` quot（A7 除零守卫返回 0）· `:285` rem（A8 余数不减去乘积）·
  `:301` fadd（A11）· `:303` fsub（A12）· `:305` fmul（A9 `>>Q` 改为 `>>Q-1`）·
  `:307` fdiv（A10 `<<Q` 改为 `<<Q+1`）。
  🔴🔴 **读实现时挖出三个既有缺陷 / 名不副实（本批【不修】，独立立项）**：
  ① **`wallace_tree_multiplier` 与 `booth_multiplier` 函数体逐字相同**
  （都是 `ch_uint<2*N>(a) * ch_uint<2*N>(b)`）⇒ 既不是 Wallace 树也不是 Booth 编码
  ⇒ 与 `fwft_fifo`（承诺 FWFT 实则不是）、`stream_arbiter_sequence`（注释承诺
  round-robin 实则 priority）**同型**的「名字 over-promise」。⚠️ 现状处置 =
  **断言两者逐位相同**（把当前事实钉住 + 供后人参考）⇒ 改名/重写会改变生成的 RTL 结构
  ⇒ 需 ADR ⇒ **独立立项**。
  ② **`carry_save_adder` 的 `carry` 会静默截断**：签名是 `ch_uint<N>`，而内部
  `ch_uint<N+1> temp` 再 `temp << 1_d`（N+1 位）⇒ 赋回 N 位时**最高位（= 真正的
  carry-out）被丢掉**。本文件按签名定义的当前行为断言，并**刻意**放了
  `(0x80,0x80,0x00)` 这种「只有 carry-out 置位」的向量 ⇒ 该截断被**显式钉住**
  （将来改 `ch_uint<N+1>` 会转红 ⇒ 是一次**有意的**行为变更信号）。
  ③ **`fixed_point_divider` 的除零保护是死代码**：`if (b == 0_d) { ... return all-ones; }`
  是 **C++ 控制流作用于硬件值**；`ch_bool::operator uint64_t()`
  （`src/lnode/bool.cpp:44-49`）**只对 const 节点返回真值、非 const 恒返 0**
  ⇒ 端口形态下该 `if` **建图期恒假** ⇒ 那条 return 从不发射 ⇒ 硬件是裸 `(a<<Q)/b`，
  **b == 0 无任何保护**。⇒ 本文件**不喂** b == 0（interpreter 侧是原生整数除法
  ⇒ **SIGFPE**；为一条已知死代码触发进程崩溃不值得）⇒ **独立立项**。
  ⚠️ **对照**：`non_restoring_divider` 用的是**真 `select`** 守卫
  （`select(is_zero, all_ones, ...)`）⇒ 那是**真保护** ⇒ 本文件**会**测它的 b == 0
  （商 0xFF / 余 0）⇒ ⇒ 「同仓两种除零守卫、一种有效一种无效」这个对比本身
  就是**可执行的**判据。
  ⚠️ **又一处手算笔误（如实登记）**：向量表首版把 **CSA 列**按 `(a,b,cin)` 猜着填了
  （而 CSA 吃的是 `(a,b,c)` 这个**不同的三元组**）⇒ 2 行错 ⇒ 被**双后端一致地**证伪
  （`0xFF^0x01^0xFF` 是 `0x01` 不是 `0xFF`）⇒ 改为按 `a^b^c` 与
  `((a&b)|(b&c)|(a&c))<<1` 逐行重算。⇒ 这是「同一张表里混用不同入参组合」这一类笔误的
  第一次实例（上一次是 `bit_field_insert` 的 OR 运算）。

- **2026-11-02 路线 A（E 批）—— `ICacheAsync` / `DCacheAsync` 的 0-cycle 语义进双后端 parity
  ⇒ ⇒ **并用事实裁决了 capability 里 Async 禁令的自相矛盾****
  → `tests/chlib/test_cache_async_dual.cpp`（**新**，3 个 `DUAL_BACKEND_TEST_PAIR` /
  **146 == 2 × 73** 断言）⇒ parity **54 → 55** 文件 / **254 → 257** pair
  （`CTEST_TOTAL` 231 → **232** · `verilator_e2e` 63 → **64** · non-perf 220 → **221** ·
  `tests/chlib/test_*.cpp` 45 → **46**）；**本批有 spec 变更**（见下）⇒ 归档**未**用 `--skip-specs`。
  🔴🔴 **核心结论：Async 可以走 parity —— 本文件 3 个 pair 在 verilator 半边全绿**。
  ⇒ ⇒ 这**用事实裁决**了 capability 里两条互相矛盾的条款：一个 Requirement 写
  「Async 禁令已解除、MUST 逐周期一致」，另一个 Requirement 的 Scenario 仍写
  `ICacheAsync`/`DCacheAsync` **MUST NOT** 用 macro ⇒ ⇒ **后者被实测证伪** ⇒ ⇒
  按「**原地订正内容、标题 MUST NOT 改**」（CLI 按标题匹配 Scenario；ADR-052/053
  已两次踩过）订正 ⇒ ⇒ capability `dual-backend-test-coverage` **MODIFIED ×1**。
  ⚠️ **只取 Async 3 个用例**：Sync 6 个已被 `tests/chlib/test_cache_sync.cpp`（10 pair）
  覆盖 ⇒ 转 Sync = 重复计数（4 问 ①）。
  🔴🔴 **陷阱 T6（本文件实测挖出，比本批本身重要）**：**填充在同一 `tick()` 内就可见**
  ⇒ ⇒ 「填充拍之后」`miss` / `axi_valid` **不可观测**。机制：`aread` 是 **0-cycle
  组合**读，而填充是 `ch_mem::write`（**沿上**提交），而 `Simulator::tick()` 的
  **最后一步是 `eval_combinational()`** ⇒ ⇒ 沿之后再求值一次 ⇒ ⇒ 刚写进去的
  valid/tag 在同一 tick 的收尾求值里就被 `aread` 读到 ⇒ `hit=1` ⇒ **`miss` 已是 0**。
  ⇒ ⇒ **要观测 `miss=1`，MUST 用「冷地址 + `axi_resp_valid=0`」的拍**。
  ⚠️ 我首版把「填充拍」的 `miss` 期望写成 1 ⇒ ⇒ **两后端一致地给 0** ⇒ ⇒
  按「两后端一致 ⇒ 同一处推导错」判据改的是**期望值**（第 3 次命中这条判据）。
  ✅ **变异 11/11 全抓**（每条先确认仍可编译；还原用 `cp` 后重建）：
  M1 data 直通接反 · M2 ready 接反（hit/axi_ready 互换）· M3 填充门控用 `!miss` ·
  M4 写直达 way0 门控接到 `hit_way1` · M5 `axi_valid` 的 miss_read/we 互换 ·
  M6 rdata 直通接反 · M7 `fill_way0_en` 取反 · **M8 块对齐掩码去掉** ·
  **M9 `axi_wdata` 接成 `axi_rdata`** · **M10 `axi_we` 接成 `req`** ·
  **M11 `axi_valid` 的 `& req` 门控去掉**。
  ⚠️ **两处判别力缺口是我自己发现并补掉的**（不是审稿要求）：
  ① 首版三条向量**全部 16 字节对齐** ⇒ ⇒ **块对齐掩码接不接都看不出来** ⇒
  补了非对齐地址 `0x2004`（`DCacheConfig` 是 `OFFSET_BITS=4/INDEX_BITS=7`
  ⇒ 同 line 内偏移不参与 hit 判定 ⇒ 仍应 hit，而 `axi_addr` MUST 被掩码成 `0x2000`）
  + 变异 M8；
  ② `req` 恒 1 ⇒ ⇒ **`axi_valid & req` 门控不可见** ⇒ 补一拍「冷地址 + `req=0`」
  （`miss=1` 且 `axi_valid=0`）+ 变异 M11。
  ⚠️ **相对原用例的 4 个增量**（原用例**从未**断言的维度）：`miss==1` ·
  `ready` 在 miss 时跟随 `axi_ready` · **写直达真的写进了 cache**（`rdata == 0xCAFEBABE`
  —— 原用例只断「hit 了」，若 `do_write & hit_way0` 被写成 `& hit_way1`，
  way0 永不写而原用例**仍然全绿**）· `axi_wdata`/`axi_we`/`axi_addr` 三个主端输出。
  🔴 **另登记一个既有缺陷（本批绕过，独立立项）**：`i_cache_async.h` / `d_cache_async.h`
  **不自包含** —— 它们用 `ICacheConfig` / `DCacheConfig`（定义在 `*_sync.h`）却
  **不** include 它 ⇒ ⇒ 单独 include async 头**编译不过**（实测
  `'DCacheConfig' was not declared in this scope`）⇒ ⇒ 违反根 AGENTS.md 的
  CONVENTIONS「Headers self-contained」⇒ 本文件通过**先 include `*_sync.h`** 绕过。

- **2026-11-02 路线 A（F 批）—— `riscv::HazardUnitComplete` 进双后端 parity（零 DUT 复制）**
  → `tests/chlib/test_hazard_complete_dual.cpp`（**新**，**1** 个 `DUAL_BACKEND_TEST_PAIR` /
  **224 == 2 × 112** 断言）⇒ parity **55 → 56** 文件 / **257 → 258** pair
  （`CTEST_TOTAL` 232 → **233** · `verilator_e2e` 64 → **65** · non-perf 221 → **222** ·
  `tests/chlib/test_*.cpp` 46 → **47**）；**无 spec 变更**（`.openspec.yaml` 显式 `skip_specs: true`）。
  ✅ **零 DUT 复制**：`HazardUnitComplete` **本身就是**带顶层端口的 `Component`
  （18 个 `ch_in` + 7 个 `ch_out`，全部 ≤32 bit）⇒ 直接用**库组件**当 DUT
  （先例 `tests/chlib/test_forwarding_dual.cpp` · `test_blt_debug_behavior.cpp`）
  ⇒ ⇒ **测的就是生产代码本身**，不复制、不复刻。
  ⚠️ **如实登记价值定位**：该组件的**生产消费者 = 0**（真实流水线用的是 `riscv::HazardUnit`）
  ⇒ ⇒ 本文件锁的是「前推档位 × 优先级 × 停顿 × 冲刷」这套**组合语义契约**，
  **不是**关键路径回归 ⇒ ⇒ **不包装成「性能/集成保障」**。
  ⚠️ **现有单后端测试对语义的覆盖极薄**：`tests/chlib/test_hazard_complete.cpp` 是
  interpreter-only，且**每个用例只断 1–2 个输出**（`:19` 还是 `REQUIRE(true)` 空断言）。
  ✅ **16 个向量 × 7 个输出**（手推，见文件头公式）⇒ 钉住四条：
  ① **优先级 EX(1) > MEM(2) > WB(3) > REG(0)**（「三处全命中 ⇒ EX 胜」+「EX 的 `we=0`
  ⇒ MEM 胜 WB」）· ② **`x0` 不前推**（前推侧 + load-use 侧**各一条**）·
  ③ **`we` 门控**（EX / MEM / WB 三级各一条）· ④ **load-use 只看 `mem_is_load` 且 `rs1`/`rs2` 独立**
  + **`flush`/`pc_src` 的 `ex_branch` 门控两面**（branch+taken / branch+not-taken / **non-branch+taken**）。
  ⚠️ **5 个数据源取互不相同**的值（`ex_alu`/`mem_alu`/`wb`/`rs1_reg`/`rs2_reg`）⇒ 串源立刻可见。
  ✅ **变异 7/7 全抓**（每条先确认仍可编译；还原用 `cp` 后重建）：
  M1 优先级链跳过 EX · M2 前推的 x0 保护去掉 · M3 `we` 门控去掉 ·
  M4 load-use 只看 rs1 · M5 `flush` 丢掉 `ex_branch` 门控 · M6 load-use 的 x0 保护去掉 ·
  M7 rs2 数据 mux 的默认支路接成 `rs1_data_reg`。⚠️ **7 条全部是「两半边同时红」**
  ⇒ 变异在两后端**同构**生效（不是单侧假象）。
  🔴 **读实现时发现两个死端口（本批不修，独立立项）**：`rv32i_hazard_complete.h:35-36` 的
  `id_is_load` / `id_is_branch` 在 `describe()` 里**从未被读取**（实测：两个名字在全文
  各只出现 **1** 次 = 各自的声明处）⇒ ⇒ 与 ADR-047 D7 从 `HazardUnit` 删掉的那 5 个
  「预留输入」**同类** ⇒ ⇒ 删它们 = 改公开 API ⇒ **不在本批**（本文件仍**显式驱动**它们：
  未驱动端口读到的是**未定义值**，即使当前无消费者，依赖「未驱动也无所谓」也是**碰巧通过**）。
  ⚠️ **冷缓存墙钟 24.1 s / 1 pair**（假 HOME；热缓存 0.38 s）⇒ ⇒ **高于**
  模型 §5 的 10.6–11.6 s/pair —— 原因：该文件**只有 1 个 pair** ⇒ verilator 工具链的
  **固定开销无法摊薄**（3 pair 的 `test_cache_async_dual` 是 32.8 s ⇒ 10.9 s/pair）
  ⇒ ⇒ **成本模型 MUST 按「pair 数」摊薄**，单 pair 文件的边际成本被固定开销主导。

- **2026-11-03 路线 B（G 批）—— `chlib` 三个 stream pipe 进双后端 parity（回归价值最高的一批）**
  → `tests/chlib/test_stream_pipeline_dual.cpp`（**新**，**3** 个 `DUAL_BACKEND_TEST_PAIR` /
  **144 == 2 × 72** 断言）⇒ parity **56 → 57** 文件 / **258 → 261** pair
  （`CTEST_TOTAL` 233 → **234** · `verilator_e2e` 65 → **66** · non-perf 222 → **223** ·
  `tests/chlib/test_*.cpp` 47 → **48**）；**无 spec 变更**（`.openspec.yaml` 显式 `skip_specs: true`）。
  ✅ **为什么这批价值最高**：`stream_pipeline.h` 的三个 pipe 在 **ADR-055（2026-11-01）刚被重写**，
  且重写**修掉了三个真缺陷**（m2s 的「下游一停顿就丢数据」· s2m 的「寄存的是上游自己的
  ready ⇒ 方向反了的自环」· half 的「toggle 由传输驱动 ⇒ 无数据时死锁」）⇒ ⇒
  **重写后的语义从未被双后端验证过** ⇒ 且含 `ch_reg` ⇒ 走 `always_ff` codegen 路径 ⇒
  正是两后端最易分叉处；且有生产消费者（`bundle/stream_bundle_member_inlines.h` 的
  `m2sPipe()` / `s2mPipe()` / `halfPipe()`）。
  ⚠️ **不可转换**：既有 `tests/test_stream_pipeline.cpp`（12 用例 / 68 断言）**全是裸 context**
  （`ch_device=0`、无顶层端口）⇒ 命中 **R6 排除项** ⇒ ⇒ 原文件 **MUST NOT 修改**。
  ⚠️ **DUT 是端口 wrapper**（三个 pipe 是**函数式组合子**，不是 `Component`）⇒ 语义全在库组件里
  ⇒ ⇒ **不是「DUT 复制」**（先例 `tests/chlib/test_stream_builder_backpressure_dual.cpp`）。
  ✅ **读模型已钉死**（`src/simulator.cpp:308-328`）：`tick()` = 边沿前组合求值 → 寄存器提交 →
  边沿后组合求值 ⇒ ⇒ **tick 后读到的端口 = 边沿后的状态**（与 `ch_reg` 同约定；既有单后端测试
  `test_stream_pipeline.cpp:30-33`「tick 一次即见 0x42」与此一致）⇒ ⇒
  期望值表由**独立 Python 模型**（`/tmp/opencode/gen_pipe_table.py`）逐拍生成 ⇒
  **一次通过**（两后端都吻合 ⇒ 无推导错）。
  ✅ **三个 pipe 各钉住**：m2s（1 拍延迟 + **停顿保持** + 缓冲满挡住上游）· s2m（payload/valid
  **组合直通** + `in_ready` 跟随消费端）· half（**隔拍捕获**（半带宽）+ 停顿保持 + 满则挡住）。
  ⚠️ **判别点**：激励的 c1（**空缓冲 + 消费端不就绪**）⇒ m2s 的 `in_ready`=**1**（缓冲还有空位）
  而 s2m 的 `in_ready`=**0**（ready 是寄存的 R）⇒ ⇒ 若把 s2m 的 `in_ready` 误改成组合直通
  `output.ready`，c1 会读到 1 ⇒ 转红。
  ✅ **变异 7/7 全抓**（每条先确认仍可编译；还原用 `cp` 后重建）：M1 m2s 丢数据（ADR-055 修复前
  的形态）· M2 m2s `out_free` 忽略 `output.ready` · M3 s2m `output.valid` 恒 0 · M4 s2m `ready_reg`
  方向反了的自环 · M5 half `accept` 不看 toggle · M6 half toggle 永不前进 · M7 m2s `input.ready`
  忽略缓冲占用。
  ⚠️ **两条判别力边界（如实登记，不是缺陷，是读模型的固有限制）**：
  ① **s2m 的「ready 被寄存」与「组合直通」在读模型下不可区分**（两者都观测到**本拍**的 R）
  ⇒ ⇒ 本文件钉的是「`in_ready` **跟随**消费端 ready 且非零」，**不是**「它被寄存了」
  ⇒ ⇒ 要钉「寄存」需要「两次 tick 之间改 R 再读」这个观察点，但 `get_port_value` 只读
  `data_map_`、组合值不会自动重算 ⇒ ⇒ 需要框架级 eval 触发点 ⇒ **独立议题**；
  ② **「1 拍延迟」在端口读值上与 `ch_reg` 同约定**（tick 后即可见）⇒ ⇒ 本文件钉的是
  「c1 时 `out_valid` 仍为 0、c2 才为 1」这个**跨拍相对关系**，而非绝对的「晚一拍」。
  ⚠️ **冷缓存墙钟 32.2 s / 3 pair**（假 HOME；热缓存 0.46 s）⇒ ⇒ **10.7 s/pair**
  ⇒ ⇒ 与模型 §5 的 10.6–11.6 s/pair **一致**（对比 hazard_complete 的 24.1 s / 1 pair
  ⇒ ⇒ 单 pair 文件的固定开销无法摊薄）。

- **2026-11-03 路线 B（H 批）—— `priority_selector` / `round_robin_selector` 进双后端 parity**
  → `tests/chlib/test_selector_arbiter_dual.cpp`（**新**，**2** 个 `DUAL_BACKEND_TEST_PAIR` /
  **68 == 2 × 34** 断言）⇒ parity **57 → 58** 文件 / **261 → 263** pair
  （`CTEST_TOTAL` 234 → **235** · `verilator_e2e` 66 → **67** · non-perf 223 → **224** ·
  `tests/chlib/test_*.cpp` 48 → **49**）；**无 spec 变更**（`.openspec.yaml` 显式 `skip_specs: true`）。
  ⚠️ **刻意只取同文件里两个「干净」的组合子**：`round_robin_arbiter` 的 `UpdatePriority` 用
  `if (result.valid)` 做硬件判断 ⇒ **建图期求值** ⇒ 恒假 ⇒ **`next_ptr` 恒 0 ⇒ 不轮转**（实测）
  ⇒ **带真缺陷** ⇒ ⇒ dual parity 会给缺陷**盖章**（两后端一致地错 ⇒ parity 看不见）
  ⇒ ⇒ **先修缺陷再覆盖**（独立立项 `selector-round-robin-not-rotating-2026-11.md`）。
  ✅ `round_robin_selector` **有生产消费者**（`include/chlib/stream.h` 的
  `stream_arbiter_round_robin` 调它）⇒ ⇒ 它的语义正确性直接决定 stream 仲裁器的正确性。
  ⚠️ **不可转换**：既有 `tests/chlib/test_selector_priority.cpp`（4 用例）与
  `tests/chlib/test_selector_round_robin.cpp`（2 用例）**全是裸 context**（`ch_device=0`）
  ⇒ ⇒ 命中 **R6 排除项** ⇒ ⇒ 原文件 **MUST NOT 修改**。
  🔴 **判别力要害：单位置位时两种语义给出同一个 grant** ⇒ 「低位优先」**只有多位同时置位时
  才可观测** ⇒ ⇒ 激励 MUST 含多位向量：`0b1010` ⇒ grant `0b0010`（最低置位胜）·
  `0b1111` ⇒ grant `0b0001`；轮转侧 `request=0b1111` + `last_grant=0b0001` ⇒ 起点 1 ⇒
  grant `0b0010`（若起点错写成恒 0 ⇒ grant 会是 `0b0001` ⇒ 转红）。
  ⚠️ **位宽自洽性**：`compute_idx_width(4)` = `bit_width(3)` = **2** ⇒ ⇒ 「2 位加减」在数值上
  **恒等于 mod 4** ⇒ ⇒ `(start_pos + i) % 4` 的**环绕**语义无歧义（无论加法被扩到 2 位还是
  3 位，mod 4 结果相同）。
  ✅ **变异 6/6 全抓**（每条先确认仍可编译；还原用 `cp` 后重建）：M1 priority 方向反转
  （`!result.valid` → `result.valid` ⇒ 变成最高置位胜）· M2 priority `valid` 恒 0 ·
  M3 round_robin 扫描起点少 1 · M4 round_robin `grant` 恒 0 · M5 round_robin `valid` 恒 1 ·
  M6 round_robin 扫描方向反转（往回扫）。
  ⚠️ **冷缓存墙钟 21.5 s / 2 pair**（假 HOME；热缓存 0.37 s）⇒ ⇒ **10.75 s/pair**
  ⇒ ⇒ 与模型 §5 的 10.6–11.6 s/pair **一致**。

- **2026-11-03 路线 B（I 批）—— `stream_arbiter_priority` / `stream_arbiter_round_robin` 进双后端 parity**
  → `tests/chlib/test_stream_arbiter_dual.cpp`（**新**，**2** 个 `DUAL_BACKEND_TEST_PAIR` /
  **192 == 2 × 96** 断言）⇒ parity **58 → 59** 文件 / **263 → 265** pair
  （`CTEST_TOTAL` 235 → **236** · `verilator_e2e` 67 → **68** · non-perf 224 → **225** ·
  `tests/chlib/test_*.cpp` 49 → **50**）；**无 spec 变更**（`.openspec.yaml` 显式 `skip_specs: true`）。
  ✅ `stream_arbiter_round_robin` 含 `ch_reg`（`last_grant_reg`）⇒ 走 `always_ff` codegen 路径
  ⇒ 两后端最易分叉处；且它的**轮转反馈**是 **ADR-055（2026-11-01）刚修好的**
  （修前恒传 `last_grant = 0_d` ⇒ 扫描起点恒为 1 ⇒ **低位通道饿死**）⇒ ⇒ **修复后的语义
  从未被双后端验证过**。
  🔴 **钉住两条「反直觉」语义**：① 优先级方向 = **高位优先**（`priority_encoder` 的循环
  `i = 0 → N-1` 且每次 `select` **覆盖** ⇒ 最高位胜 ⇒ 实测 `priority_encoder(0b1010) == 3`）
  ⇒ ⚠️ 它的**注释写「优先处理低位」⇒ 与实现相反**（独立立项
  `priority-encoder-doc-contradicts-implementation-2026-11.md`）⇒ 且与同仓
  `priority_selector`（**低位**优先）**方向相反** ⇒ 「优先级」在本仓含义不唯一；
  ② 两个仲裁器的 `ready` 门控**不同**：priority **不被** valid 门控（无请求时**通道 0 仍拿到
  ready**）而 round_robin **被**门控（无请求时**全部** ready=0）⇒ ⇒ 是判别点。
  ⚠️ **不可转换**：既有 `tests/test_stream_arbiter.cpp`（4 用例）与 `tests/chlib/test_stream.cpp`
  都是**裸 context**（`ch_device=0`）⇒ 命中 **R6 排除项** ⇒ ⇒ 原文件 **MUST NOT 修改**。
  ✅ **变异 7/7 全抓**（每条先确认仍可编译；还原用 `cp` 后重建）：M1 `priority_encoder` 方向反转 ·
  M2 priority 上游 ready 恒 0 · M3 priority 输出 valid 恒 1 · M4 round_robin 轮转反馈恒 0
  （⇒ **饿死复现**）· M5 round_robin ready 去掉 valid 门控 · M6 反馈寄存器初值改 bit1
  （⇒ 相位变化）· M7 `round_robin_selector` 扫描起点少 1。
  ⚠️ **如实登记一个无效变异**：M6 的初版用 `1_d` ⇒ ⇒ **恒绿** ⇒ ⇒ 原因：**零初值与 `1_d`
  初值的 `last_idx` 都是 0** ⇒ ⇒ `start_pos` 相同 ⇒ ⇒ **相位不可观测** ⇒ ⇒ 改用 `2_d`
  （bit1 ⇒ `last_idx=1`）才可观测 ⇒ ⇒ 这条**说明「初值 ≠ 0」本身不是判别点**，
  **相位偏移量**才是。
  ⚠️ **冷缓存墙钟 21.4 s / 2 pair**（假 HOME；热缓存 0.41 s）⇒ ⇒ **10.7 s/pair** ⇒ ⇒ 与模型一致。
  🔴 **顺带挖出一个框架层问题（跨 DUT 状态污染）**：本文件**完整运行**时 stderr 出现 **6 条**
  `[instr_op_bit_sel] Error: Bit index out of range!` ⇒ ⇒ 插桩显示
  **`operand_width=1` + `src1_width=32`** ⇒ ⇒ 某个 `bit_select` 的**操作数被污染成 1 位**
  ⇒ ⇒ 复现矩阵：**只有 interpreter → interpreter（同进程建两个 DUT）才复现**
  （单独跑任一半边 = 0 条；两个 DUT 的 verilator 半边一起跑 = 0 条）⇒ ⇒
  **不是 verilator 的问题** ⇒ ⇒ 与 `tests/AGENTS.md` 记录的 **K1「ORC JIT 跨 DUT 状态污染」**
  **同族**（但**不涉及 JIT** ⇒ 污染源不限于 JIT 状态）⇒ ⇒ 仓内其它 8 个 dual 文件**均不复现**
  ⇒ ⇒ **本批断言值未受影响**（192 全绿 ⇒ 越界落在**未被断言消费**的死路径上）
  ⇒ ⇒ 但「换个激励就可能落到被断言的路径上」⇒ ⇒ **独立立项**
  `.rddf/improvements/cross-dut-bit-select-out-of-range-2026-11.md`（**根因未定位**）。

- **2026-11-03 路线 C 第 1 批 —— RV32I 微架构组件进双后端 parity ⇒ ⇒ ⭐ **parity 60 ⇒ 阈值达成**
  → `tests/test_rv32i_stage_dual.cpp`（**新**，**3** 个 `DUAL_BACKEND_TEST_PAIR` /
  **920 == 2 × 460** 断言）⇒ parity **59 → 60** 文件 / **265 → 268** pair
  （`CTEST_TOTAL` 236 → **237** · `verilator_e2e` 68 → **69** · non-perf 225 → **226** ·
  `tests/test_*.cpp` 130 → **131**）；**无 spec 变更**（`.openspec.yaml` 显式 `skip_specs: true`）。
  ⭐ **这条路线是「全仓 `include/**` 只读盘点」的产物**（上一轮的「阈值 60 不可达」是在
  **chlib 语料 + 路线 A 候选清单**这个**封闭语料**内测得的 ⇒ ⇒ 扩到全仓后查出**第 6 类候选**
  ⇒ ⇒ 13 个 RV32I 组件在 58 个 macro dual 文件里**各出现 0 次**（组件层零 dual 覆盖）
  ⇒ ⇒ 详见 `.rddf/checks/handoff-2026-11-02-parity-route-ab.md` §4.7）。
  ✅ **零 DUT 复制**：`MemStage` / `ExStage` / `Rv32iDecoder` **本身带顶层端口** ⇒ 直接当 DUT
  （与 `test_hazard_complete_dual.cpp` 同型）⇒ ⇒ 三个组件**纯组合**（`ch_reg` 计数 = 0）
  ⇒ ⇒ **不发射 `always_ff`** ⇒ ⇒ **陷阱 T5 不适用**（无「codegen 有时序逻辑但时序表为空」的漂移）。
  ✅ **价值不只于补数字**：这些组件是 **RV32I 微架构的单一权威**（ADR-046）⇒ ⇒ **最近 3 个真缺陷
  全在这一层**（`MemStage` 的 `LB` 掩码 · `IdStage` 的 U 型立即数与 `alu_op` 误判 · `DataTCM` 的
  `strbe`）⇒ ⇒ 且当初**都只被 SoC 级固件抓到** ⇒ ⇒ **组件级覆盖能把它前置**。
  ✅ **期望值手推**（独立 Python 模型 + **规范编码器**生成指令字 ⇒ 期望值**不是**从实现反推）
  ⇒ ⇒ **一次通过**（两后端都吻合）。
  ⚠️ **实测到 2 处「我自己的表错」并当场修正**（**第 4 次命中「两后端一致 ⇒ 同一处推导错」**）：
  ① 译码器表的 `rs2` 手抄错 4 处 ⇒ ⇒ 两后端一致给出正确值 ⇒ ⇒ 改**表**（并改用**机械生成**表
  以杜绝手抄）· ② `branch_type` 用了 `ex_stage.h` 的 `BRANCH_*` **常量块**（BLT=2）⇒ ⇒
  而**实现**用 RISC-V funct3（BLT=4）⇒ ⇒ 两后端一致 ⇒ ⇒ 改**表**。
  ✅ **变异 12/13 抓 + 1 条如实登记的判别力边界**：M1 LB 符号扩展 · M2 字节道恒取 lane0 ·
  M3 store 字节使能输出恒 0 · M4 `is_load` **双重**门控被整体去掉 · M5 SB 字节使能掩码 ·
  M6 `OP_STORE` 不再进第二操作数选择 · M7 LUI 不再覆盖 `alu_result` · M9 BLT 条件改成相等 ·
  M10 JALR 不再清 bit0（**补了「奇数目标」向量后才可判别** ⇒ **我自己的激励缺口，已补**）·
  M11 **把 B 型立即数的缺陷修好** ⇒ 转红 ⇒ **证明本批的钉点有判别力** · M12 U 型立即数退回
  20 位掩码（2026-10-26 修过的老缺陷形态）· M13 S 型立即数丢掉高 7 位。
  ⚠️ **M8 恒绿 = 如实登记的判别力边界**：`ex_stage.h` 的 SRA `shift_amt != 0` 守卫**不可判别**
  ⇒ ⇒ 机制：框架的 `bv_shl_scalar`（`include/bv/bv_shift.h:22`）对 **移位量 ≥ 位宽**已返回 **0**
  ⇒ ⇒ 那道守卫**冗余但无害** ⇒ ⇒ **不是**测试缺口（是框架语义层面的边界）。
  🔴🔴 **本批挖出 2 个新缺陷（均实测确认 + 独立立项）**：
  ① 🔴🔴 **`Rv32iDecoder` 的 B 型立即数 bit 11 被放在 bit 0**（`rv32i_decoder.h:109-114`，
  **同一处笔误也在生产路径 `id_stage.h:140-145`**）⇒ ⇒ `|偏移| ≥ 2048` 的条件分支**跳到错误地址**
  ⇒ ⇒ 探针实测：`beq x1,x2,-8` ⇒ 规范 `-8` / 实现 **`-2055`**（误差 = bit 11 丢失 −2048
  + bit 0 误置 +1）⇒ ⇒ 立项 `.rddf/improvements/rv32i-b-type-immediate-bit11-misplaced-2026-11.md`
  ⇒ ⇒ ⚠️ **本批刻意不修**（行为变更 ⇒ 需 ADR）⇒ ⇒ **钉住当前行为**（修复时转红 = 有意的变更信号）
  ⇒ ⇒ 「`|imm| < 2048` 时 `imm[11]=0` ⇒ 误置的 bit 0 = 0 ⇒ 无误差」⇒ ⇒ **仓内小固件完全不受影响**
  ⇒ ⇒ 这就是它长期未暴露的原因；② `ex_stage.h` 的 `BRANCH_*` **常量块**（BLT=2）与**实现**
  （RISC-V funct3：BLT=4）**相反**，且**零消费者** ⇒ ⇒ 立项
  `.rddf/improvements/rv32i-branch-type-constants-contradict-impl-2026-11.md`。
  ⚠️ **三个组件的**死输入端口**（未驱动 = 未定义值 ⇒ MUST 显式驱动）**：`MemStage.rs2_data` ·
  `MemStage.is_store` · `ExStage.funct3` · `ExStage.funct7`（`describe()` 从不读）
  ⇒ ⇒ 本文件对**每一个**输入端口都显式驱动 ⇒ ⇒ 不依赖「未驱动也无所谓」的**碰巧通过**。
  ⚠️ **冷缓存墙钟 37.9 s / 3 pair**（假 HOME；热缓存 1.80 s）⇒ ⇒ **12.6 s/pair**
  ⇒ ⇒ **高于**模型的 10.6–11.6 s/pair ⇒ ⇒ 原因：这三个 DUT 的 `select` 链比 chlib 组合子长
  ⇒ ⇒ ⇒ **成本模型 MUST 按 DUT 复杂度分档**（与 B2 批的教训同型）。

- **2026-11-03 路线 C 第 2 批 —— RV32I 的「时序侧」组件进双后端 parity（parity 60 → 61）**
  → `tests/test_rv32i_timing_dual.cpp`（**新**，**3** 个 `DUAL_BACKEND_TEST_PAIR` /
  **464 == 2 × 232** 断言）⇒ parity **60 → 61** 文件 / **268 → 271** pair
  （`CTEST_TOTAL` 237 → **238** · `verilator_e2e` 69 → **70** · non-perf 226 → **227** ·
  `tests/test_*.cpp` 131 → **132**）；**无 spec 变更**（`.openspec.yaml` 显式 `skip_specs: true`）。
  ✅ **与第 1 批互补**：第 1 批是三个**纯组合**组件 ⇒ 本批是三个**含时序状态**的组件
  ⇒ ⇒ `IdStage`（**16** 个 `ch_reg` = ID/EX 流水线寄存器）· `Rv32iRegFile`（**32** 个
  `ch_reg` = 仓内**最大的 always_ff 面**）· `DataTCM<8,32>`（`ch_mem` **aread** 0-cycle
  + **读-改-写**字节合并）⇒ ⇒ 三个组件**都走 always_ff / mem 写口** ⇒ ⇒
  **正是两后端最易分叉的路径**。
  ✅ **零 DUT 复制**（三个组件本身带顶层端口 ⇒ 直接当 DUT）。
  ✅ **期望值手推**（独立 Python 模型 + 规范编码器生成指令字 ⇒ **一次通过**）。
  ✅ **钉住「气泡契约」（2026-10-25 的修复）**：`stall`/`flush` ⇒ 控制信号 + `rd_addr` +
  `valid` **清零**，但**数据字段仍刷新**（`valid=1` ⇒ `en=1`）⇒ ⇒ 而 `valid=0` ⇒
  **全部保持** ⇒ ⇒ 这三个形态互为判别。
  ✅ **变异 11/12 抓**（+ 1 条**等价变异**）：M1 气泡不清 valid · M2 气泡不清 is_load ·
  M3 valid=0 也刷新数据字段 · M4 气泡不清 rd_addr · M5 **把 B 型立即数的缺陷修好**
  （⇒ 转红 ⇒ **证明生产路径的钉点有判别力**）· M6 JALR 不进 rs1 mux · M8 写地址分派错位 ·
  M9 读地址分派错位 · M10 写使能忽略 valid · M11 不做读-改-写 · M12 合并的旧字恒为 0。
  ⚠️ **M7 恒绿 = 如实登记的「等价变异」**：写 x0 被**三重**冗余防护
  （① `we = (rd_addr != 0) & rd_we` ② `x0->next = x0` ③ 读端硬连线 0）⇒ ⇒
  去掉 ① 仍被 ②③ 挡住 ⇒ ⇒ **不可判别** ⇒ ⇒ **不是**测试缺口
  ⇒ ⇒ 顺带得到一条事实：**x0 的「不可写」在实现里是冗余的**（契约仍被守住，只是**无冗余地**）。
  ⚠️ **为什么不做 `InstrTCM`（`sread` 那一侧）**：**陷阱 T2** ⇒ 地址是**顶层输入端口**时
  TB 在 `tick()` **之前**就已把它写进 `data_map_` ⇒ ⇒ 沿上采样到的已是新地址 ⇒ ⇒
  **0-cycle 与 1-cycle 的观测值完全相同** ⇒ ⇒ **组件级的 `sread` 时序不可判别**
  ⇒ ⇒ 唯一可判别的形态需要「地址由同一条沿提交的 `ch_reg` 驱动」⇒ ⇒ 需要一层 wrapper
  ⇒ ⇒ **不是零 DUT 复制** ⇒ ⇒ **本批不做**（记此以免后人重复）。
  ⚠️ **顺带挖出一个头文件卫生缺陷**：`include/cpu/pipeline/stages/id_stage.h` **非自包含**
  （`#include "rv32i_decoder.h"` 在**上一级**目录 ⇒ 单独 include **编译失败**）
  ⇒ ⇒ 本批用**构建脚本补丁**绕过（沿用既有 `test_rv32i_pipeline_behavior` 的同款处理）
  ⇒ ⇒ 独立立项 `.rddf/improvements/id-stage-header-not-self-contained-2026-11.md`
  ⇒ ⇒ ⚠️ 根因在**头文件**，补丁在**构建脚本** ⇒ ⇒ 属于「症状被压住」的形态。
  ⚠️ **冷缓存墙钟 32.6 s / 3 pair**（假 HOME；热缓存 1.01 s）⇒ ⇒ **10.9 s/pair**
  ⇒ ⇒ **回到**模型的 10.6–11.6 s/pair 区间（比第 1 批的 12.6 s/pair **低**
  ⇒ ⇒ 印证「成本 MUST 按 DUT 复杂度分档」：第 1 批的三个 DUT 的 `select` 链更长）。

- **2026-11-03 ADR-063 落地 —— RV32I **B 型立即数 bit 11** 修复（生产路径真 bug，误差恒 2047）**
  → 2 处各 1 行（`rv32i_decoder.h:113` + **生产路径** `stages/id_stage.h:145`）+
  3 处 golden 翻转 + **1 个新 dual pair**（D4 等价性判据）；capability `rv32i-isa-semantics`
  **ADDED ×1**（1 Requirement + 4 Scenario）⇒ 归档**未**用 `--skip-specs`。
  🔴 **缺陷**：RISC-V 的 `imm[12|10:5|4:1|11] = instr[31|30:25|11:8|7]` ⇒ `instr[7]` 承载
  **`imm[11]`**；两处实现都**未移位**就 OR 到 bit 0（**注释都写着 `imm[11]`** ⇒ 笔误）⇒
  `|偏移| ≥ 2048` 的条件分支目标错 **2047**（`beq x1,x2,-8` 得 `0xFFFFF7F9`，规范
  `0xFFFFFFF8`；`+2048` 得 `1`，规范 `0x800`）。
  ⚠️ **为何从未暴露**：所有固件的分支偏移都是 `+8` ⇒ `imm[11]=0` ⇒ 误置的 bit 0 也是 0
  ⇒ **无误差** ⇒ 历史 golden 全部不受影响（实测确认）。
  ⚠️ **为何 parity 看不见**：两个组件纯组合 ⇒ 同一份 C++ 生成两套后端 ⇒ **一致地错**
  ⇒ 恒绿（同型先例 ADR-047 的「距离 3 读旧值」）⇒ 只有**手推期望值**能抓（= 路线 C 的产物）。
  ✅ **D4 补偿判据**：两份实现是**重复代码**（B 型笔误同时在两处）⇒ 新增 `ImmConsistencyDut`
  把 `Rv32iDecoder` 与 `IdStage` **并排实例化**、断言 `dec_imm == id_imm`。
  ⚠️ **如实登记的判别力边界**：该判据只能抓「**不一致**」；**两份一起错**时恒绿（M-c 实测）
  ⇒ 「一起错」由各自的**绝对期望值表**抓 ⇒ 两者互补。
  ✅ **变异 5/5 全抓**：M-a 只回退 decoder（⇒ C1 4 failed，C2 绿）· M-b 只回退 id_stage
  （⇒ C1 2 + C2 2）· M-c 两处都回退（⇒ 各 2；**D4 pair 绿** = 已登记边界）· M-d `<<11`→`<<12`
  · M-e `sext`→零扩展。⚠️ M-d 首版注入器**吞掉了行尾分号**（注释覆盖 `;`）⇒ 编译失败
  ⇒ 注入器正确报 "not judged"（**未**声称抓到）⇒ 修正后重跑才转红 —— T4「fail-closed」
  的另一面：**正则命中 ≠ 语法有效**。
  ⚠️ **计数**：`CTEST_TOTAL` **238 不变** · `verilator_e2e` **70 不变** ·
  `DUAL_BACKEND_PARITY_TOTAL` **61 不变** · `DUAL_BACKEND_PARITY_PAIRS` **271 → 272** ·
  non-perf **227 不变**。⇒ **正是 objective §2 已登记的「口径盲区」实例**：在既有 dual
  文件里加 pair 对**源文件数**零贡献（但边际价值高）⇒ 归 planner（T-10）。
  ⚠️ **不在本次范围（ADR-063 D8）**：立即数提取「两份 → 单一实现」的**代码级去重**
  （= 选项 F，需新增共享头 + Verilog diff 验证门）· 移位量容器宽度统一 ·
  `id_stage.h` 非自包含 · `ex_stage.h` 的 `BRANCH_*` 常量 —— 后两者已独立立项。
  ⇒ 顺带：`include/cpu/AGENTS.md` 的**行数锚点** 6459 → **6464**（护栏自动抓到）。

- **2026-11-03 路线 C 第 3 批 —— RV32I 的三个「含时序状态」组件进双后端 parity**
  → 新 `tests/test_rv32i_arch_dual.cpp`（**4** 个 `DUAL_BACKEND_TEST_PAIR` /
  **366 == 2 × 183** 断言）：`riscv::Rv32iPc`（顺序 +4 / 跳转 / **高有效**复位 /
  **32 位回绕**）· `ch::chlib::Clint<1>`（`mtime` 64 位**自由运行** + **写优先**校时 +
  高低半读写 + `mtimecmp` + `mtip`）· `riscv::CsrBank`（复位值 + 读写 + **只读**寄存器
  `misa`/`mip` + `mip` **粘住** + `mstatus` 字段 + 中断请求链）⇒ parity 源文件数
  63 → **64** · PAIRS 283 → **287**；**无 spec 变更**（纯覆盖增量 ⇒ `skip_specs`）。
  ⭐ **为什么这三个值得做**：三者**dual 覆盖均为 0**、且**都含寄存器状态** ⇒ ⇒ 走
  `always_ff` codegen 路径 ⇒ ⇒ **正是两后端最易分叉处**（组合逻辑的错在两后端**同构**
  ⇒ parity 看不见；**时序**的错会分叉）⇒ ⇒ 且与路线 C 第 1/2 批（流水线核心）
  **互补** —— 本批覆盖**体系结构层**（PC / 定时器 / CSR）。
  ⚠️ **三个组件的契约早已存在**（`rv32i-pipeline-commit-path` · `cpu-clint-timer` ·
  `rv32i-isa-semantics`）⇒ ⇒ 本批只是把「零 dual 覆盖」补成「有双后端判据」
  ⇒ ⇒ **无 delta**（`skip_specs: true`）。
  ✅ **变异 9/9 抓**（M1 步长 · M2 复位分支 · M3 跳转取反 · M4 递增恒 0 ·
  M5 写优先 · M6 mtip 恒 0 · M7 misa 可写 · M8 中断链门控 · M9 mip 不粘住）。
  ⚠️⚠️ **M8 首轮恒绿 = 激励的判别力缺口**（如实登记）：首版激励把 `mstatus.MIE` 在
  **写 `mie` 之前**就置 1 ⇒ ⇒ **全局门控从未起作用** ⇒ ⇒ 「去掉 `mstatus.MIE` 门控」
  **不可判别** ⇒ ⇒ 重排激励补一拍「`mie.MTIE=1` 且 `mtip=1` 但 **`mstatus.MIE=0`**」
  后转红 ⇒ ⇒ 这是本仓**第 4 次**「变异抓到测试自身的缺陷」（前三次：ADR-063 的 M-d
  吞分号 · ADR-064 的按位或掩盖污染 · ADR-065 的链序等价变异）。
  ⚠️ **期望值全部由独立 Python 模型逐拍生成**（`/tmp/opencode/gen_route_c_batch3.py`，
  **不入仓**）⇒ **禁抄仿真输出**的纪律兑现；读模型：`tick()` = 沿前组合 → 寄存器提交
  → **沿后**组合 ⇒ ⇒ tick 后读到的是**沿后状态**。
  ⚠️ **计数**：`CTEST_TOTAL` 240 → **241** · `verilator_e2e` 72 → **73** ·
  `DUAL_BACKEND_PARITY_TOTAL` 63 → **64** · `DUAL_BACKEND_PARITY_PAIRS` 283 → **287** ·
  non-perf 229 → **230** · `tests/test_*.cpp` 132 → **133**。

- **2026-11-03 ADR-065 落地 —— chlib 仲裁器族的两处「建图期求值」缺陷**
  → `include/chlib/stream_arbiter.h`（A-3 `stream_arbiter_lock`：选择改 `select` 链 +
  `->next` + **新增 `locked` 寄存器** + `out.valid` 改为**选中通道**的 valid）+
  `include/chlib/selector_arbiter.h`（A-4 `round_robin_arbiter`：删外层
  `if (result.valid)` ⇒ select 链无条件执行）+ 新 `tests/chlib/test_stream_arbiter_lock_dual.cpp`
  （**7** pair / **184 == 2 × 92** 断言）；capability `chlib-stream-arbitration`
  **ADDED ×1**（1 Requirement + 5 Scenario）⇒ 归档**未**用 `--skip-specs`。
  🔴 **A-3 修前实测**（唯一有效 = 通道 1、payload `0x22`）：`selected=0` 且
  **`out.payload=0x11`** ⇒ ⇒ 不只「选错通道」，而是**输出别的通道的数据** ⇒
  **静默数据损坏**（`out.valid` 仍是对的 ⇒ 更难发现）。
  ⚠️ **A-3 的锁存从未实现**：`locked_channel = selected_idx;` 是对 `ch_reg` 的
  **C++ 赋值**（既非 `->next` 也非数据流边）⇒ 头注释承诺的「stays selected until the
  transaction completes」**完全没有实现** ⇒ ⇒ 本次新增 `locked` 寄存器才真正兑现。
  ⚠️ **实施期又挖出 2 个缺陷**：① `out.valid` 用的是「**任一**通道 valid」⇒ 锁定通道撤销
  valid 而其它通道有效时 `out.valid=1` 但 payload 属于**另一个**通道；
  ② **框架层**：interpreter 的 `eq` 在「64 位 vs 127 位」且**移位量 ≥ 2** 时**判错**
  （独立最小复现：`a=0x4`、`shl=0x4` ⇒ `eq` 返回 0）⇒ ⇒ 64 位宽度下轮转**不工作**
  ⇒ ⇒ 本次**只绕开**（改用 `bit_select`），框架缺陷**独立立项**。
  ⚠️ **既有 12+ 个裸-context 用例逐条核对**：**8 处转红** ⇒ **全部**是「钉住了缺陷」
  （旧语义 = 指针恒 0）⇒ 按**正确语义 + 手推读模型**更新并补 `next_ptr` 断言
  （84 → **120** 断言）；既有 lock 用例补**行为断言**（10 → **17**）。
  ✅ **变异 6/6 抓** + **1 条等价变异如实登记**（链序反转：只有被授予位的 cond 为真
  ⇒ 链序无关 ⇒ 不是判别点）。
  ⚠️⚠️ **变异纪律的再次命中**：还原「原始缺陷形态」时 MUST 用**原始写法** ——
  首版 M5 写成 `if (!result.valid) return;`，而 `!` 是**硬件算子**（产出节点）⇒
  `if (节点)` 建图期恒假 ⇒ **永远不 return** ⇒ 该变异**恒绿**（等价）⇒ ⇒ 改回
  原始的 `if (result.valid) { ... }` 才转红。另：注入器 `text=True` 会因 Verilator 的
  **非 UTF-8 输出**抛 `UnicodeDecodeError` ⇒ MUST 用 `errors="replace"`。
  ⚠️ **计数**：`CTEST_TOTAL` 239 → **240** · `verilator_e2e` 71 → **72** ·
  `DUAL_BACKEND_PARITY_TOTAL` 62 → **63** · `DUAL_BACKEND_PARITY_PAIRS` 276 → **283** ·
  non-perf 228 → **229** · `tests/chlib/test_*.cpp` 51 → **52**。

- **2026-11-03 ADR-064 落地 —— chlib stream 宽度适配器**重写**（三个 API 修前「一仿真就 SIGSEGV」）**
  → `include/chlib/stream_width_adapter.h` 重写（形态 E + **寄存输出** + 数据通路修正）
  + **删除** `stream_extend` / `stream_truncate` + 新 `tests/chlib/test_stream_width_adapter_dual.cpp`
  （4 pair / **152 == 2 × 76** 断言）；capability `chlib-stream-ready-ownership`
  **ADDED ×1**（1 Requirement + 4 Scenario）⇒ 归档**未**用 `--skip-specs`。
  🔴 **缺陷（实测 exit=139）**：`result.ready` 是刚建出来的 `ch_stream` 字段、**无任何节点**，
  却被直接喂给 `select(...)` ⇒ mux 操作数为空 ⇒ `Simulator::initialize()` **SIGSEGV**。
  成因 = **缺 ADR-054 形态 E 的那一步**（先建默认驱动、再读）。同型第二处：
  `stream_wide_to_narrow` 的 `is_done & result.ready`。⚠️ 另一类：`input.ready = ...`
  用 **`operator=`**（节点重绑定）⇒ 上游**收不到反压**（静默失效）。
  ⚠️ **为何既有 8 个 TEST_CASE 完全看不见**：`Simulator` 出现 **0 次** ⇒ 全裸 `context`
  + 只断 `.width` ⇒ **图从不被实例化** ⇒ 空操作数永不兑现 ⇒ 长期「假绿」。
  ⇒ 这是「**裸 context 的测试连『图能否被实例化』都验证不了**」的直接证据。
  🔴 **数据通路也错**（实测）：宽字**缺最后一个窄字**（`00a2a1a0`）+ 累积器**从不清零**
  ⇒ 跨组污染（`a3a2a1b0`）。
  ⭐ **核心裁决 = 输出改成寄存器（+1 拍）**，理由是**可测试性**不是实现偏好：
  组合输出在本仓 `set_input → tick → get_port_value` 读模型下**不可观测**（读到沿后
  组合值，而正确值出现在沿前 ⇒ 错位一拍）⇒ 选它等于**放弃为该组件写 parity 判据**
  （而它正是路线 B 仅剩的候选）。
  ✅ **变异 5/5 抓**：M1 去掉默认驱动 ⇒ **CRASH** · M2 `<<=` 改回 `operator=` ⇒ exit=4 ·
  M3 累积器不清零 ⇒ exit=2 · M4 输出改组合 ⇒ exit=4 · M5 宽字不含当前字 ⇒ exit=4。
  ⚠️⚠️ **M3 首轮恒绿 = 测试数据本身的判别力缺口**（如实登记）：首版数据
  组 1 `0xA0..0xA3` / 组 2 `0xB0..0xB3` ⇒ 每个字节都满足「组 1 **或** 组 2 == 组 2」
  ⇒ **按位或掩盖了跨组污染** ⇒ 改为**位错开**（组 1 高半字节 / 组 2 低半字节）后转红
  ⇒ 该约束已写进测试注释 + capability 的 Scenario NOTE（防后人再踩）。
  ⚠️ **为何选重写而非删除**（删除先例 `fwft_fifo` / `stream_arbiter_sequence` 都**有替代**）：
  宽度适配**无替代**（`extend`/`truncate` 只做单拍零扩展/截断，不做多拍累积/拆分）
  ⇒ 删除 = 造能力缺口。
  ⚠️ **计数**：`CTEST_TOTAL` 238 → **239** · `verilator_e2e` 70 → **71** ·
  `DUAL_BACKEND_PARITY_TOTAL` 61 → **62** · `DUAL_BACKEND_PARITY_PAIRS` 272 → **276** ·
  non-perf 227 → **228** · `tests/chlib/test_*.cpp` 50 → **51**。
  ⚠️ **不在范围**：`stream_arbiter_lock`（恒选通道 0，静默数据损坏）· `round_robin_arbiter`
  （不轮转）· `priority_encoder` 注释与实现相反 ⇒ 各自独立立项。
  🔴 **连带触发命名诚实性护栏（B8 的 R3）**：本批与 G 批**改动过** chlib 组件 ⇒ ⇒
  护栏 `scripts/verify_chlib_naming_honesty.sh` 的 **R3**（per-change 义务）要求
  「最近的 chlib change MUST 在 proposal 里用 `<!-- touched-components: ... -->`
  声明它触及的组件，**且那些组件 MUST 已在登记表登记**」⇒ ⇒
  ① G 批归档 proposal **补上**该标记（3 个 pipe）· ② 登记表 **+5 条**
  （`stream_m2s_pipe` / `stream_s2m_pipe` / `stream_half_pipe` / `priority_selector` /
  `round_robin_selector`，各附**判别性用例的 tag**）⇒ 登记 **5 → 10** 条。
  🔴 **顺带修掉护栏自检的一处脆弱性**（`scripts/lib/chlib_naming_honesty.py`）：
  自检的「删掉一条登记」投毒**删的是登记表第一行** ⇒ ⇒ 而 R1 只查「登记 ⊆ 组件全集」、
  R2 只查「判别性用例仍存在」⇒ ⇒ 删掉一条**与最近 change 无关**的登记时
  **R1/R2 仍绿、R3 也不红** ⇒ ⇒ 投毒**没有效果** ⇒ ⇒ 自检误报「判别力为零」
  （实测：G 批归档后自检真的红了 ⇒ ⇒ 该脆弱性是**真实存在**的，不是理论风险）。
  ⇒ ⇒ **修法**：投毒**定位到「最近 change 触及」的那一行**（读 proposal 的
  `touched-components` 标记）⇒ ⇒ 删掉它 ⇒ ⇒ R3（该组件未登记）**必红**
  ⇒ ⇒ 且**fail-closed**（找不到 change / 标记 / 对应行 ⇒ ⇒ 抛异常 ⇒ ⇒ 自检报
  「投毒失败」而不是「判别力为零」）。⇒ ⇒ 自检 **3/3** 全绿。

- **2026-11-03 路线 B 的**只读查重**（4 问①）—— 🔴🔴 挖出**两个真缺陷**（已独立立项）**
  ⇒ 查重对象 = 路线 B 剩余 4 个候选（`selector_arbiter` · `stream_arbiter` ·
  `stream_pipeline` · `stream_width_adapter`）⇒ 结论：
  **① 无重复**：13 个候选符号在 54 个 dual 文件里**各出现 0 次**；
  **② 不可转换**：7 个既有测试**全是裸 context**（`ch_device=0`）⇒ 命中 R6 排除项 ⇒ ⇒
  4 个候选**没有一条**能走「转换」路线 ⇒ ⇒ 全部只能新写。
  🔴 **缺陷 1：`chlib::stream_arbiter_lock` 恒选通道 0（且输出错误的数据）**
  （`include/chlib/stream_arbiter.h:62-68`）⇒ C++ `if / else if / else` 做硬件选择 ⇒
  建图期求值 ⇒ 恒走 `else` ⇒ `selected_idx = locked_channel`（恒 0）⇒
  **独立探针实测**：唯一有效输入 = 通道 1 ⇒ `selected=0` 且 **`out.payload=0x11`（通道 0 的数据！）**
  ⇒ ⇒ 不只是选错通道，而是**输出别的通道的数据** ⇒ **静默数据损坏**。
  ⇒ 既有测试**零判别力**（只断宽度 + `valid==true`，`selected` 从未被断言）。
  ⇒ 立项：`.rddf/improvements/stream-arbiter-lock-selects-channel-zero-2026-11.md`。
  🔴 **缺陷 2：`chlib::round_robin_arbiter` 不轮转**（`include/chlib/selector_arbiter.h:94-115`）
  ⇒ `UpdatePriority` 的 `if (result.valid)` 建图期求值 ⇒ 恒假 ⇒ `next_priority` 永不更新 ⇒
  `ptr_reg` 恒 0 ⇒ **恒从位置 0 扫描**。⇒ 探针实测 `next_ptr` 连续 3 拍恒 0。
  ⇒ 既有测试 5 用例/几十 SECTION 但**只断 `grant`/`valid`** ⇒ `next_ptr` 从未被断言 ⇒ 零判别力。
  ⇒ 立项：`.rddf/improvements/selector-round-robin-not-rotating-2026-11.md`。
  ⚠️ **对执行顺序的影响**：这两个组件带**已知缺陷** ⇒ ⇒ 做 dual parity 会把缺陷**盖章**
  （两后端一致地错 ⇒ parity **看不见**）⇒ ⇒ **先修缺陷、再做覆盖** ⇒ ⇒
  本轮**避开**它们，优先做**无缺陷**的 `stream_pipeline`（已落地）。
  ⚠️ **全 `include/chlib/*.h` 已扫**（剥注释后逐行找 C++ `if`）⇒ 同家族**其余命中点**
  均为 **C++ 侧判断**（容器 `size()` / 模板常量 / 节点守卫）⇒ **无第二处同型缺陷**；
  唯一边缘项 = `arithmetic.h:190` 的 `if (sign_bit)`（**仅**当移位量 ≥ 位宽时命中 ⇒
  负数应返回全 1 却返回全 0 ⇒ 低severity，登记待处理）。

- **2026-11-04 层次化 T3-①b：归属真源（ADR-059 §2.1 + D1/D2′/D2″/D6/D7/D8/D9/D10）**
  → 变更面：`include/component.h` + `src/component.cpp`（构造作用域栈 + `node_owner()`）·
  `include/module.h`（parent 取 `node_owner()`、build ctx 取**环境 ctx**、无 parent ⇒ `CHFATAL_EXCEPTION`）·
  `include/device.h`（顶层构造帧）· `src/core/lnodeimpl.cpp`（`parent_` / `current_component()` 走 `node_owner()`）·
  `src/core/context.cpp` + `include/core/context.h`（D10 归属抑制）。
  🔴 **修掉的三形态**（ADR-059 §1.1）：成员 `ch_reg` 归**父**组件 · 成员 `ch_module` 挂**祖父** ·
  成员 `ch_module` **直接消失**（构造期 `ctx_ == nullptr` ⇒ 早退 ⇒ `io()` SIGSEGV）。
  ⭐ **旗舰判据**：`ch::ch_device<riscv::Rv32iPipeline>` **可实例化且不 SIGSEGV**
  ⇒ `examples/removed_examples.txt` 的 `test_rv32i_pipeline_device` 归位条件**解除**
  （7 个成员 `ch_module` 全部挂到直接父 + 各拥有节点）。
  ⚠️ **三处实施期订正（ADR 的推导不完整，决策未变；已记入 change 的 design.md §4）**：
  ① **「构造函数出口弹出」不可直接实现** —— `Component` 的**基类构造先于派生类成员构造**，
     基类局部守卫会在成员构造**之前**析构 ⇒ 作用域帧 MUST 活到「派生类成员造完」，
     而基类无法感知那一刻 ⇒ 新增 `Component::ConstructionFrame`（RAII 截断），
     由**唯一知道构件何时造完**的三方（`ch_device` / `ch_module` / `create_child`）在
     `make_shared`/`make_unique` 返回后截断。⇒ 直接构造（三者之外）的帧保留到析构
     （`~Component` 兜底移除）⇒ **已知限制**：该对象存活期间「组件外建的节点」归它。
  ② **D9 的 `add_child` 补绑在成员形态下无效** —— 那时**宿主自己**还没被 `shared_ptr` 接管
     ⇒ `weak_from_this()` 为空 ⇒ 子组件 `parent_` 仍空 ⇒ MUST 在宿主 `build()` 里补绑
     （`rebind_children_parents()`）⇒ 两处合起来才覆盖全部路径。
  ③ **D10 的抑制实现放 core 侧** —— 放 `Component` 嵌套类型会让 `src/core/context.cpp`
     include `component.h` ⇒ 带入 `core/io.h` 的 `ch::core::core` 别名 ⇒ 破坏该 TU 既有的
     `core::clockimpl` 限定名（编译失败）⇒ 改为 `core::NodeOwnershipSuppression` +
     `node_ownership_suppressed()`（`include/core/context.h`）。
  ⚠️ **文本变化（ADR-059 D5 允许）**：**构造期**建的成员节点名带上组件全路径
  （`_reg` → `top.mid.leaf._reg`）⇒ Verilator 缓存 key 全失效 ⇒ 本轮 `ctest -LE perf`
  墙钟从 357 → 714 sec*proc（**冷编译**，非性能回归）。
  ✅ **判据**：`tests/test_component_ownership.cpp`（**1** ctest 条目 / **8** TEST_CASE / 76 断言）：
  归属 · 作用域配平（含「`create_child` 不 build」与「构造抛异常」）· `io.h` 四处守卫**条件成立**
  （`CHREQUIRE` 只打日志 ⇒ 判据 MUST 是「无触发」而非「触发面一致」）· `type_input` 无新增无归属节点
  （`simulator_init.cpp:95` 分流不变）· 跨 ctx 两支 · env ctx 为空 ⇒ 推迟 build · 无 parent ⇒ 抛。
  ✅ **变异 6/6 全抓**（每条先确认可编译）：M1 `lnodeimpl` 回落 `current()` · M2 `ch_module` parent 回落
  `current()` · M3 去掉 `rebind_children_parents` · M4 分支②守卫移到 `built_` 早退之后 ·
  M5 去掉分支①守卫 · M6 去掉 D10 抑制。还原后复绿。
  ✅ **零回归**：`ctest -LE perf` **234/234** · samples 39/39 · examples 28/28 ·
  `verify_test_counts` / `verify_component_naming` / `verify_header_odr` / `verify_dual_backend_parity` /
  `verify_openspec_delta` 4/4 / `verify_roadmap_fragments` 全 PASS。
  ⚠️ **in-tree 无「构造在 ctx 内却用 `build()` 自建 ctx」的调用**（否则分支①守卫会拒）
  ⇒ 该形态从「静默丢子模块」变成**响亮拒绝**（与 D2″ 的意图一致）。
  🔴 **顺带修掉 T2a 护栏的一处静默失效**：`scripts/verify_header_odr.sh --self-test`
  把「投毒锚点」**硬编码**成 `include/module.h`，而 T3-①a 已把 `build_hierarchical_name`
  **移到** `include/component.h` ⇒ ⇒ 自检报「锚点不存在 ⇒ 判定作废」，而**主路径仍 PASS**
  ⇒ ⇒ 判别力**静默失效**（只有 `--self-test` 能看见）。⇒ 改为在
  `component.h` / `module.h` / `ch.hpp` 之间**动态定位**锚点。

- **2026-11-04 层次化 T3-①c：层级粒度由**显式声明**决定（ADR-061 决策①⑤⑥ + ADR-059 §2.2.1 四档）**
  → 变更面：`include/component.h`（`Granularity` / `PortPolicy` / `UndrivenPolicy` 三个枚举 +
  `is_layer()` + `GranularityScope` + 实例级声明存储）· `src/component.cpp`（判定与 `module_type_name()` 四档）·
  `include/module.h`（`InstanceDecl` + 受保护 ctor ⇒ **`ch_module` 公开签名零变更** · `ch_layer<T>` / `ch_inline<T>`）。
  ⭐ **落地的语义**：**默认 inline**（未声明者不产生 module）· 类级 `CH_HIERARCHY_LAYER("name")` ⇒ 每个实例成层 ·
  实例级 `ch_inline<T>` 覆盖类级 · 实例级 `ch_layer<T>` 提升 helper · `Granularity` 总开关（`ForceInline` /
  `ForceLayer` 逃生门）· **成层判定与装配点解耦**（无 active parent 处装配仍按声明成层）。
  ⚠️ **为什么不用 tag 参数**：`ch_module` 的构造实参**转发给组件 ctor** ⇒ tag 会要求**每个**组件都改 ctor
  ⇒ ⇒ 改为**受保护的第二个 ctor** + 两个薄封装 ⇒ 公开面零破坏。
  ⚠️ **四档的可表达性靠 `requires` + `static_assert` 钉死**（不是运行期检查）：
  ① 类级（`CH_HIERARCHY_LAYER("name")` 缺名**编译期不可表达**）· ② `ch_layer<T>` 且 `T` 已声明 ⇒ **单参**形态
  （**另给名字 `MUST NOT` 编译过** —— 否则「同类型 ⇒ 同一 `<module_type_name>` 组」被破坏 · 序号失去分组依据）·
  ③ `ch_layer<Helper>` 且 `Helper` 未声明 ⇒ **缺名 `MUST NOT` 编译过**（MUST NOT 推迟到发射时的运行期硬错）·
  ④ `ForceLayer` 且用户未声明 ⇒ 回退 `typeid` + `CHWARN`（**每组件只告警一次**）。
  实例级 setter **不是公开 API**（`ch_module` 是 `Component` 的 friend）⇒ 公开面只有 `ch_layer` / `ch_inline`。
  ✅ **判据**：`tests/test_component_granularity.cpp`（**1** ctest 条目 / 5 TEST_CASE / 25 断言 + **7** 条 `static_assert`）：
  类级 × 实例级三组合 · `ch_inline` 覆盖 · `Granularity` 两档 + RAII 复原 · **无 active parent 处装配仍成层**
  （且 `add_child` 先于 `build(ctx)`、名字由装配方自己算）· 三个枚举的默认值。
  ✅ **变异 6/7 抓 + 1 条等价变异如实登记**：M1 忽略实例级覆盖 · M2 忽略类级声明 · M3 档②也写实例名 ·
  M4 忽略 `Granularity` · M5 `ForceLayer` 不回落 `typeid` · M7 档③去掉「未声明」约束（⇒ **`static_assert` 直接编译失败**
  = 编译期判据生效）。⚠️ **M6（把「实例名优先」改成「类级优先」）恒绿 = 等价变异**：在 M3 的约束下
  ② 永不写实例名、③ 只作用于**无**类级名的类型 ⇒ ⇒ 两条分支**互斥** ⇒ 优先级顺序**不可观测**
  ⇒ ⇒ 不是测试缺口（顺序本身是防御性写法，契约只钉「② MUST 继承类级名」）。
  ✅ **零回归**：`ctest -LE perf` **235/235** · samples 39/39 · examples 28/28 ·
  `verify_component_naming` / `verify_header_odr` / `verify_test_counts` / `verify_dual_backend_parity` /
  `verify_openspec_delta` / `verify_roadmap_fragments` 全 PASS。
  ⚠️ **本段不产生产物**（`is_layer()` 的消费者是 T3-② 分析层与 T3-④ 发射器）⇒ ⇒ 「成层 ⇒ 真的多一个 module」
  **尚未可观测**（T3-④ 的判据）。

- **2026-11-04 层次化 T3-②：分析层（模块清单 / 端口表 / 连接表 · ADR-058 §2.1 + 060 + 061 + 062）**
  → 新增 `include/hierarchy_analysis.h` + `src/hierarchy_analysis.cpp`（`analyze_hierarchy(root)` ⇒
  `HierarchyAnalysis{modules, edges, warnings}` + `to_text()`）· `include/codegen_naming.h`（**新增**，
  Verilog 命名唯一真源）· `include/component.h`（`is_built()` 只读访问器）。
  ⭐ **分析层只读**（ADR-060 §2.1：MUST NOT 改 IR —— `set_src` 会让**扁平产物**也变）。
  **产出形态**：模块清单按 post-order（叶子在前、根最后）· 端口四类 origin（`self` / `clock_reset` /
  `inline_folded` / `bubbled`）· 体内节点 · 实例（名 = 父→子的**多段**相对路径）· 跨模块边 + 实例端口映射。
  🔴 **命名必须复用扁平发射器的全局表**（`codegen_naming.h`，`verilogwriter::sanitize_name` 转调它）：
  `ch_in` 默认名全是 `unnamed_input` ⇒ 不去重则**同一 module 内端口重名**（实测两个 8 bit 输入都叫
  `top_helper_unnamed_input`）⇒ 无法发射；且契约要求顶层端口名与扁平产物**逐字相同**（ADR-061 决策④）
  ⇒ 两处若各写一份去重逻辑，等价性判据就成了「自己说了算」。
  🔴 **父侧端点不需要是端口**（设计稿伪码的订正）：inline 折叠的、有 driver 的 `ch_in` 正是**父 module 的
  体内 wire** ⇒ 只有**子侧**端点必须是端口（父→子要求子 `input`；子→父要求子 `output`）。
  按原判据会把**合法**形态误拒。
  ⚠️ **范围界定（不是欠账，是分派）**：**隐式端口合成**（子侧端点非端口 / 兄弟边 / 跨层 pass-through /
  ADR-060 第三轴）⇒ 本层**识别 + `CHFATAL_EXCEPTION`**，**合成归 T3-④**。理由：合成会凭空新增端口，
  其命名/方向/冒泡是发射期契约；在本层「猜」出来会让 golden 把分析层缺陷**合法化**（而 golden 是后续段的基线）。
  三条前置校验（全部在端口表/连接表**之前**跑 ⇒ 诊断指根因）：① 节点归属的组件不在树里（给 `add_child` 修法）·
  ② 已登记但从未 `build()`（判据 `!is_built()`）· ③ **成层**组件自驱动自己的 `ch_in`（非法 Verilog）。
  `owner == nullptr` 的**非** clock/reset 节点 ⇒ 归顶层 + `CHWARN` + 记入 `warnings`（判据可断言，不靠抓 stderr）；
  clock/reset 归顶层端口且**不告警**（否则每个含 `ch_reg` 的设计恒响）。
  ✅ **判据**：`tests/test_hierarchy_analysis.cpp`（**1** ctest 条目 / 11 TEST_CASE / 87 断言）：
  两层 · 三层 · inline 折叠 + 悬空输入冒泡 · `owner == nullptr` · 实例名多段路径 · 三条前置校验 · 三类 fail-closed
  ⇒ **4 份 golden 逐字节比对**（`tests/golden/hierarchy/`，`CPPHDL_GOLDEN_DIR` 注入，`UPDATE_GOLDEN=1` 重生成）。
  ⭐ **其中 `three_layers.txt` 是手推的**（推导表在 change 的 `design.md` §4.1，按 ADR-060 §2.1 逐项）。
  ✅ **变异 12/12 全抓**（M1 不折叠 · M2 不冒泡 · M3 clock/reset 当体内 · M4 折叠端口标 self ·
  M5 实例名反向 · M6/M10/M11 三条前置校验 · M7 跨 module `ch_mem` · M8 兄弟/跨层边 · M9 命名退回原始 ctx 名 ·
  M12 端口方向写反 ⇒ **手推那份 golden 直接报 diff**）。⚠️ **M5 / M11 首轮是绿的**（判别力缺口，已补 DUT）：
  M5 需「成层组件藏在 **inline 包装层**里」才有**多段**路径（单段下方向不可观测）；
  M11 需真的自驱动 `ch_in` 的成层组件。
  🔴 **顺带发现的框架级陷阱（未修，建议独立立项）**：`CHWARN` / `CHERROR` / `CHFATAL` 宏内部声明
  `std::string msg = printf_format(...)` ⇒ **实参里若出现名为 `msg` 的变量**，会绑定到宏内那个**尚未初始化**的
  `msg` ⇒ 实测 **SIGSEGV** / 打印 `(null)` 或乱码。本次靠把 lambda 参数改名为 `text` 规避；宏本身未动
  （改它要动公共头 + 属框架治理面）。
  ✅ **零回归**：`ctest -LE perf` **236/236** · samples 39/39 · examples 28/28 ·
  `verify_test_counts` / `verify_component_naming` / `verify_header_odr` / `verify_dual_backend_parity` /
  `verify_openspec_delta` / `verify_roadmap_fragments` 全 PASS（含 naming/odr 的 `--self-test`）。
  ⚠️ 本段**仍不产生 Verilog**（发射是 T3-③/④）⇒ 「成层 ⇒ 真的多一个 module」仍不可观测。

- **2026-11-04 层次化 T3-③：emitter 拆分 + 时钟/复位名参数化（纯重构 · `skip_specs: true`）**
  → `include/codegen_verilog.h` 新增 `ModuleView` / `ModuleEmitter` / `make_flat_module_view`；
  `src/codegen_verilog.cpp` 原 `verilogwriter` 的实现体整体搬进 `ModuleEmitter`，`verilogwriter`
  变成**薄适配器**（`unique_ptr<ModuleEmitter>`）。
  ```cpp
  struct ModuleView { module_name; clock_name; reset_name; nodes; ports; names; };
  ```
  ⚠️ **端口选择不再是发射器的事**：`print_header` 原来自扫 `ctx_->get_nodes()` 挑
  input/output/clock/reset 再排序/过滤 —— 这段**逐字搬进** `make_flat_module_view`
  （层次化路径由 T3-② 的分析层给端口表）⇒ 发射器只认 `ModuleView`。
  🔴 **时钟/复位名 MUST 参数化（4 处，缺一即错）**：`emit_always_ff` · `print_reg`（无 next
  的保持分支）· `print_mem_read_port`（`sread` 的 `always_ff`）· `print_mem_write_port`。
  原因：子 module 的 `always_ff` 引用 RTL 顶层的 `default_clock` / `default_reset` =
  **本模块里不存在的信号**。
  ✅ **「逐字节不变」是实测的**（单测只能证明两条路径互相一致，不能证明与拆分前一致）
  ⇒ 外部基线：3 个设计拆分前 vs 拆分后 `cmp` **全 0**（`RegChain` reg+mux · `MemTop` mem 读写 ·
  `riscv::Rv32iPipeline` **145 KB**）。
  ✅ **M1（去掉参数传递）实测**：单测 RED + `verilator --lint-only` **exit 1**
  （`%Error: Can't find definition of variable: 'default_clock'`）；对照组（改名产物）lint **exit 0**。
  ✅ **判据**：`tests/test_verilog_module_emitter.cpp`（2 TEST_CASE / 11 断言）：
  ① `verilogwriter` 输出 == `ModuleEmitter(make_flat_module_view)` 输出；② 改名成 `clk_i`/`rst_ni`
  ⇒ 新名出现、`default_clock`/`default_reset` **彻底消失**、`posedge clk_i` ≥ 2（覆盖 reg 与 mem 两条路径）。
  ⚠️ **顺带清掉死代码**（Zero-Debt）：`verilogwriter::node_uses_`（建表但**从不读**）+
  `print_reg` 里 `(void)clock_name;` 的未用变量。
  ✅ **零回归**：`ctest -LE perf` **237/237** · samples 39/39 · examples 28/28 · 6 个护栏 +
  naming/odr 的 `--self-test` 全 PASS。⚠️ 本段**仍不产生层次结构**（module 主体 / 实例化语句是 T3-④）。

- **2026-11-04 层次化 T3-④（**第一部分**）：层次发射的核心形态已落地**
  → 新增 `include/hierarchy_verilog.h` + `src/hierarchy_verilog.cpp`
  （`toVerilogHierarchical(path, root, options)` ⇒ **一个文件、多个 module**（子在前、根在后））。
  ✅ **已落地**：多 module + **实例化语句**（端口映射走 `.port(net)`）· RTL 顶层端口表 = 扁平规则
  （clock → reset → 无 driver 的 input → 全部 ch_out）· **全 inline ⇒ 与扁平产物逐字相同**（实测）·
  **clock / reset 分开判**（纯 RAM 写 module 只要 clock）· **时钟需求向上传导**（子要 clock ⇒ 父也要）
  · **零跨 module assign**（跨 module 的驱动边 ⇒ 值由实例端口映射提供）· 产物**确定性**（两次逐字节相同）·
  错误模型（**校验先于 I/O** · 临时文件 → rename · 失败**可被调用方观测**（`HierarchyEmitResult`）·
  **不留半套产物**）。
  🔴 **实现期挖出的三个真问题（都已修）**：
  ① **跨 module 的驱动边**在子 module 内仍发 `assign <子输入> = <父层信号>` ⇒ 引用**本模块里不存在**
     的信号 ⇒ ⇒ 新增 `ModuleView::suppress_driver_assign`（跨 module 的驱动边 ⇒ 该 module 不发这条
     assign ⇒ 值由实例端口映射提供）；⚠️ 扁平路径该集合恒空 ⇒ 产物逐字节不变。
  ② **module 端口节点被重复声明**（既是端口又是内部 `logic`）⇒ Verilator 报
     `Duplicate declaration of signal` ⇒ ⇒ `print_decl` MUST 跳过 module 端口节点。
  ③ **实例化缺 clock/reset pin** ⇒ `PINMISSING` ⇒ ⇒ 时钟需求**向上传导** + 实例化补连
     `.default_clock(...)` / `.default_reset(...)`。
  ⚠️ **顺带修掉一个分析层缺陷**：`nearest_layer()` 在**根组件未声明成层**时返回 `nullptr`
     ⇒ 全 inline 设计的根节点**全部丢失**（产物只剩空壳）⇒ ⇒ 根组件永远是 RTL 顶层 module。
  ✅ **判据**：`tests/test_hierarchy_verilog.cpp`（**1** ctest 条目 / 4 TEST_CASE / 40 断言）：
  三层（3 module + 2 实例化 + 顶层端口 + 零跨 module assign + 确定性）· 全 inline == 扁平（逐字节）·
  RAM 写 module 只有 clock · 错误模型（失败 ⇒ `ok=false` + 无文件、无 `.tmp`）。
  ✅ **外部证据**：`verilator --lint-only --top-module top` 对三层产物 **exit 0**（无 Error/Warning）。
  ⚠️ **本段尚未落地（仍在本 change 内，下一步）**：**隐式端口合成**（ADR-060 §2.1 方向矩阵 +
  第三轴 pass-through）· 悬空冒泡的 `strict` 抛 · **接口白名单**（ADR-062 §2.6）· 护栏脚本
  `scripts/verify_hierarchical_rtl.sh` + CI 两处 · 等价性（T3-⑤）。
  ⚠️ 当前对「子输出驱动父层**非端口**节点」这类形态**响亮拒绝**（fail-closed）⇒ 不产出非法 Verilog。

- **2026-11-05 层次化 T3-④：B1（策略枚举收敛）+ B2a（发射循环 collect 化）**
  → 架构裁决已转正（ADR-058 **v2.9** · 059 **v2.3.2** · 060 **v1.7** · 061 **v1.6.3**；
  台账 `docs/architecture/2026-11-02-hierarchical-rtl-output.md` **§11**）⇒ ⇒ 实施路径重排为
  **B1 / B2a / B2b / B3 / B4**（`.rddf/roadmap/features/feat-hierarchical-rtl-output.md`）。
  ✅ **B1**（`b9b2120` · 零行为变化）：删 `HierarchyPortPolicy` / `HierarchyUndrivenPolicy`
  ⇒ 用 `ch::PortPolicy` / `ch::UndrivenPolicy`（**唯一权威** = `include/component.h`）·
  删 `Component::set_granularity()`（**零调用点** ⇒ 绕过 RAII 的永久泄漏通道 ⇒ 粒度只能经
  `Component::GranularityScope`）· 判据 = 编译期 `static_assert` + **粒度作用域三格**
  （**半生效** ⇒ `RespectDeclarations` 形态 · 正向 `ForceInline` ⇒ 单 module · 正向
  `ForceLayer` ⇒ 3 module）。
  ✅ **B2a**：分析层新增 `ImplicitPortHandling{Reject, Record}` ⇒ ⇒ **默认仍 `Reject`**
  ⇒ ⇒ **T3-② 的 fail-closed 判据零削弱**（11 用例 / 87 断言一字不改仍绿）⇒ ⇒ 新字段
  `pending_implicit_edges` **不进 `to_text()`** ⇒ ⇒ **4 份 golden 逐字节不变**；
  发射层把合成类问题**全部 collect**（并上移到发射前的**预检** ⇒ ⇒ 失败时**尚未**产生任何输出）
  ⇒ ⇒ **策略驱动的诊断广度**（`Reject` 只报**第一条** · `SynthesizeWarn`/`SynthesizeFatal`
  报**全部**）⇒ ⇒ **变异验证**（退回首错即返 ⇒ 转红）⇒ ⇒ ⚠️ **中间态**：合成本身属 B2b
  ⇒ ⇒ 三档策略本批**一律 fail-closed**（差异只在诊断广度）。
  ⚠️ **实施期挖出的两个缺口（F2 / F3）**：① 分析层的冒泡**只覆盖 inline 组件** ⇒ ⇒
  **成层组件**的悬空 `ch_in` **不冒泡** ⇒ ⇒ 顶层无法驱动 ⇒ ⇒ 与扁平行为分叉；
  ② 非顶层 module 的 inline 后代 `ch_out` **被上端口表**（违反 ADR-061 决策②）⇒ ⇒ 且
  `print_decl` **没有** `type_output`-as-wire 分支 ⇒ ⇒ 体内输出 = **未声明信号** ⇒ ⇒ 归 B2b/B3。

- **2026-11-05 层次化 T3-④：B2b-1（行 2「子 → 父」的隐式端口合成）**
  ⇒ ⇒ 实施期发现 **B2b 必须拆三批**（B2b-1 行 2 · B2b-2 行 1（驱动重定向 · 风险最高）
  · B2b-3 = F3 + 第三轴 + 兄弟边）⇒ ⇒ **行 1 与 F3 都依赖行 2** ⇒ ⇒ 顺序不可换。
  ✅ **B2b-1**（行 2）：**父层读子成员的内部寄存器**（`io().dout <<= inner.instance().acc`）
  ⇒ ⇒ 子侧端点**不是**子端口 ⇒ ⇒ 在**子侧**合成 **output** 端口 `__x_<n>` +
  子体内 `assign __x_<n> = <子侧节点>;` + 父侧实例端口映射 `. __x_<n>(<父侧端点>)`
  ⇒ ⇒ 父侧那条跨 module `assign` 由既有 `suppress_driver_assign` 抑制。
  ⚠️ **两条新增口径**：① **未被消费的子 output 端口 MUST 以空连接 `.port()` 出现**
  （ADR-061 决策② ②「成层组件的 `ch_out` 即使无人消费也是端口」⇒ ⇒ 父层**必须接**它
  ⇒ ⇒ 否则 Verilator 报 `PINMISSING`（warning 即 error ⇒ ⇒ lint 失败）⇒ ⇒ **实测**：
  空连接 ⇒ lint **exit 0**）；② **子 input 端口不在此列**（未驱动的子 input MUST **冒泡**
  ⇒ ⇒ 现在**故意不接** ⇒ ⇒ 让 `PINMISSING` 把它**响亮暴露**，而不是静默产生 X ⇒ ⇒ 归 B3）。
  ⚠️ **实施期踩到的坑**：`PendingImplicitEdge` 的**子实例名必须按方向**取
  （行 2 的「子」= **驱动端**所在 module ⇒ ⇒ 取反 ⇒ ⇒ 合成静默不生效）。
  ⚠️ **合成端口不是 IR 节点** ⇒ ⇒ 不能塞进 `ModuleView::ports`（那是 `lnodeimpl*`）
  ⇒ ⇒ 新增 `ModuleView::synthesized_ports` + `print_header` 追加 ⇒ ⇒ **扁平路径恒空**
  ⇒ ⇒ 产物逐字节不变。
  ✅ **判据**：`tests/test_hierarchy_verilog.cpp`（**7** 用例 / **74** 断言）
  ⇒ 变异 **M1**（关掉行 2 合成 ⇒ 转红）· **M2**（去掉空连接 ⇒ 转红）· 还原复绿
  ⇒ ⇒ `verilator --lint-only` 对三个产物 **exit 0**
  ⇒ ⇒ `ctest -LE perf` **238/238** · 扁平外部基线 3 设计 `cmp` 全 0 · 6 护栏 + samples/examples 全 PASS
  ⇒ ⇒ 计数锚点不变（无新 ctest 条目）。

- **2026-11-05 层次化 T3-④：B2b-2（行 1「父 → 子」的隐式端口合成）**
  ⇒ ⇒ **父层直接改子层寄存器**（`inner.instance().acc->next = io().din`）⇒ ⇒ 子侧端点
  **不是**子端口 ⇒ ⇒ 在**子侧**合成 **input** 端口 `__if_<n>` + **驱动重定向**
  + 父侧实例端口映射 `. __if_<n>(<父层驱动节点>)`。
  ⚠️ **驱动重定向是承重件**：`print_reg` 命中重定向表 ⇒ ⇒ 寄存器 next **改由合成端口驱动**
  ⇒ ⇒ ⚠️ **不重定向 ⇒ ⇒ 子 module 引用不到父层节点 ⇒ ⇒ 该寄存器退化成「保持」
  ⇒ ⇒ ⇒ 静默丢驱动**（⇒ ⇒ 这是行 1 必须重定向的原因）⇒ ⇒ 判据里显式断言
  「**不得**出现 `Register update (no next)`」。
  ⚠️ **MUST NOT 写回 IR**（ADR-060 §2.1 · oracle R12）⇒ ⇒ 重定向表是**发射期**的
  `ModuleView::port_drives_node`（节点 → 端口名）⇒ ⇒ 既有 `toVerilog()` 产物 /
  解释器行为 / 两次生成的确定性**全部不变**⇒ ⇒ **扁平路径恒空** ⇒ ⇒ 产物逐字节不变
  （外部基线 3 设计 `cmp` 全 0）。
  ⚠️ **范围收窄**：本批只覆盖「子侧端点是**寄存器**」+「父侧驱动节点在父 module 内」
  ⇒ ⇒ 「proxy/op 源」子形态与**第三轴**（pass-through）⇒ ⇒ 归 B2b-3（仍 fail-closed）。
  ✅ **判据**：`tests/test_hierarchy_verilog.cpp`（**8** 用例 / **84** 断言）
  ⇒ 变异 **M1**（关掉行 1 合成 ⇒ 转红）· **M2**（不做驱动重定向 ⇒ 转红）· 还原复绿
  ⇒ ⇒ `verilator --lint-only` 对**四个**产物 **exit 0** · `ctest -LE perf` **238/238**
  ⇒ ⇒ 6 护栏 + samples 39/39 + examples 28/28 全 PASS ⇒ ⇒ 计数锚点不变。
  ⭐ **B2b-2 的机制可被 B3 复用**：冒泡需要的正是「合成 input 端口 + 实例端口映射」
  ⇒ ⇒ B3 不必重写 ⇒ ⇒ 只需把重定向表从「寄存器」扩到「input 节点」（B3 的活）。

- **2026-11-05 层次化 T3-④：B2b-3（proxy 子形态 + 合成名去重 + 探针矩阵骨架）**
  ⇒ ⇒ 形态边界由 **ADR-060 v1.9** 定死（据 oracle + critic 双审）：
  reg next ✅ / **proxy ✅** / **op 操作数 ❌ 拒绝**（第七格）/ **父驱动子 `ch_out` ❌ 拒绝**
  （第八格）/ `operator=` 无处理（不产生边）。
  ✅ **proxy 跨层驱动**（`inner.instance().strm.payload <<= io().din`）⇒ ⇒ 子侧
  `input __if_<n>` + 子内 `assign <proxy> = __if_<n>;` + 父侧实例映射。
  🔴 **实施期挖出的真缺陷（proxy 特有）**：**代理链穿透**必须停在「被重定向的 proxy」——
  `print_output` 的 proxy-chain walk 若继续走到 proxy 的 `src(0)`，而那已被**父层**驱动
  覆盖 ⇒ ⇒ 子 module 内引用**父层信号**（该信号在子 module 内**未声明** ⇒ 非法 Verilog）
  ⇒ ⇒ 被重定向的 proxy 是**子 module 内的本地 wire** ⇒ ⇒ 穿透停在它自己 = 正确。
  ⚠️ **漏接是静默的**：proxy 无驱动时**默认 warning 集不查 `UNDRIVEN`** ⇒ ⇒ lint **零告警**
  通过 ⇒ ⇒ **只有结构断言（`assign <proxy> = __if_<n>;` 存在）+ T3-⑤ 的值判据**能抓
  ⇒ ⇒ 本批承担结构判据，**值**判据归 T3-⑤（其 DUT 清单已明列「bundle 成员跨层」）。
  ⚠️ **合成名去重**：`__if_<n>` / `__x_<n>` **不经过**全局命名表 ⇒ ⇒ 用户节点同名 ⇒
  **重复声明** ⇒ ⇒ 发射前断言 + 冲突顺延 `_N`。
  ⚠️ **一条实施期教训**：探针**自身**重复连接了同一端口 ⇒ ⇒ lint 报
  `Duplicate pin connection` ⇒ ⇒ **差点被误判为实现缺陷** ⇒ ⇒ 与「还原源码 ≠ 复原」同型：
  **探针也可能是错的** ⇒ ⇒ 判读 lint 输出前 MUST 先确认探针自身无重复连接。
  ✅ **判据**：`tests/test_hierarchy_verilog.cpp`（**11** 用例 / **101** 断言）
  ⇒ 变异 **M1**（关掉 `print_proxy` 重定向 ⇒ 转红）· **M2**（白名单去掉 `type_proxy` ⇒
  2 处转红）· **M3**（去掉代理链停止条件 ⇒ 转红）· 还原复绿
  ⇒ ⇒ `verilator --lint-only` 对**五个**产物 **exit 0** · `ctest -LE perf` **238/238**
  ⇒ ⇒ 扁平外部基线 3 设计 `cmp` 全 0 · 6 护栏 + samples 39/39 + examples 28/28 全 PASS
  ⇒ ⇒ 计数锚点不变（无新 ctest 条目）。

- **2026-11-05 层次化 T3-④：B2b-4（F3：inline 后代 `ch_out` 的作用域落点）**
  ⇒ ⇒ **ADR-061 决策② 的两作用域表**落地：inline 后代的 `ch_out` ⇒ **顶层** ⇒ output
  端口（与扁平规则一致 ⇒ 「全 inline ⇒ 与扁平逐字节相同」不受影响）；⇒ **非顶层成层
  module** ⇒ **体内普通信号**（**不上**该 module 的端口表 ⇒ 由发射层发 `logic` 声明）。
  🔴 **实现期发现**：`print_decl` 原**没有** `type_output`-as-wire 分支 ⇒ ⇒ 体内输出
  会成为 `assign` 的目标却**无声明** ⇒ ⇒ Verilator 报 undeclared identifier。
  ⚠️ **前置核实（省了一次返工）**：4 份 golden 的两处 `inline_folded` **都在 root module**
  ⇒ ⇒ 本改动**不动 golden** ⇒ ⇒ T3-② 的零差异判据保持（实测 87 断言全绿）。
  ✅ **判据**：`tests/test_hierarchy_verilog.cpp`（**12** 用例 / **112** 断言）⇒ 变异
  **M1**（关掉 as-wire 分支 ⇒ 转红 · 且产物缺 `logic` 声明）· ⭐ **产物确定性**（两次生成
  逐字节相同）⇒ ⇒ `verilator --lint-only` 对**六个**产物 **exit 0** · `ctest -LE perf`
  **238/238** · 扁平外部基线 3 设计 `cmp` 全 0 · 6 护栏 + samples/examples 全 PASS。
  ⚠️⚠️ **一条未复现的疑点（如实登记，不编造解释）**：实施期观察到**一次**「同一份源码、
  跨 build 的两次运行产物不同」—— 早先那份产物**缺** `assign top_mid_leaf_unnamed_output = …`
  （而 `logic` 声明在）⇒ ⇒ 根因**未能复现**：同进程两次相同 ✔ · 全文件跑与单跑该用例
  相同 ✔ · 关掉 as-wire 分支的变体下**有** assign ✔ ⇒ ⇒ ⇒ **根因未定位**。
  ⇒ ⇒ **处置**：① 判据里断**具体的 assign 行**（断「体内出现该名字」**太弱** ⇒ ⇒ 缺
  assign 也不红）② 加**产物确定性**判据（同一设计两次生成逐字节相同）⇒ ⇒ ⇒ 它若再出现
  ⇒ ⇒ 这两道判据会转红。
  ⚠️ **纪律强化**：**只 build `--target cpphdl` 不足以让下游测试二进制重链**（静态库归档
  的时间戳可能不变 ⇒ ⇒ 链接器判「二进制是最新的」）⇒ ⇒ 改了 `src/**` 之后，MUST build
  **测试 target** 或**全量**（`cmake --build build -j4`）⇒ ⇒ 否则会跑旧二进制（**假绿**）。

- **2026-11-02 路线 B 第 5 批 —— 带进位/带借位算术 + 门/寄存器/计数器进双后端 parity** → 2 个新文件 / **7** 个 dual pair / **482** 断言（112 + 370）⇒ parity **42 → 44** 文件 / **223 → 230** pair（`CTEST_TOTAL` 219 → **221** · `verilator_e2e` 51 → **53** · non-perf 208 → **210** · `tests/chlib/test_*.cpp` 37 → **39**）；**无 spec 变更**（`.openspec.yaml` 显式声明 `skip_specs: true`）。
  ⚠️ **危险点**：前者的实现是「**扩位 + 截断**」三步（`ch_uint<N+1>` → 算 → `bits<N-1,0>` 截断 + `bit_select(result,N)` 取进位）⇒ 扩位方式与截断是两后端最易分叉处；后者的实现是「**寄存器 + 条件组合**」（`reg->next = select(en, d, reg)`）⇒ **保持语义**（`en=0` 时保持**上一拍的值**而不是 0）是最易写错的一类 ⇒ ⇒ 只有「先命中一个值、再关掉使能、断言读回**旧值**」这种序列才能抓到。
  🔴🔴 **本批挖出【三个真缺陷】（框架层 · 独立立项 · 本 change 不修）**，三者**同型**：**「条件量在【建图期】被求值」**，而**既有测试恰好用建图期常量** ⇒ ⇒ 全部**从未被暴露** ⇒ ⇒ 本批的 DUT 改成**端口** ⇒ ⇒ 缺陷立刻显形：① **`add_with_carry`/`sub_with_borrow` 的 `cin`/`bin` 被完全忽略**（根因：`make_literal(carry_in ? 1ULL : 0ULL, 1)` 的 **C++ 三元在建图期求值** ⇒ 建图期 `carry_in` 未驱动 ⇒ 恒取 else）；② **`edge_detector` 的 `pos`/`neg` 恒为 0**（根因：`prev_signal->next = signal` **无条件跟随** ⇒ `prev` 恒等于 `signal` ⇒ `signal & !signal = 0`）；③ **`johnson_counter` 恒为 0**（根因：`ch_bool feedback = !bit_select(counter, N-1);` 的 **`!` 是 C++ 布尔非**（非按位非）+ 建图期求值 + 建图期三元）。
  ⇒ ⇒ **处置**：**不修**（独立立项）+ **如实钉住当前行为** ⇒ ⇒ 「端口下恒为固定值」⇒ ⇒ **将来修好时本文件立即变红** ⇒ ⇒ 两个新文件因此成为这三个缺陷的**回归探针**。
  ✅ **判据（N2′）**：**112 == 2 × 56** · **370 == 2 × 185** ✔。**变异 2/2 全被抓**（每条先确认仍可编译）：M1 `register_` 去掉 `en` 门控（失去「保持」）⇒ 2 failed · M2 `add_with_carry` 的 `carry_out` 取 bit0 ⇒ 2 failed。⚠️ 还原用 `copyfile` ⇒ 复验 112 / 370 全绿；既有 `test_arithmetic`(16) / `test_sequential`(98) / `test_logic`(58) **不回归**。
  ⚠️ **手推被实测纠正 4 处**（全部是**两后端一致**⇒ ⇒ 推导错，非 parity 分歧）：`borrow_out` 的绝对值语义 · 计数器的「tick N = 第 N 次推进后」（第 1 拍就是 1）· 三个计数器的**周期**（binary 16 / BCD **10** / gray **16** / ring **4**）。

- **2026-11-02 路线 B 第 4 批 —— 编码器/译码器/BCD/格雷码进双后端 parity** → 1 个新文件 / **4** 个 dual pair / **172** 断言 ⇒ parity **41 → 42** 文件 / **219 → 223** pair（`CTEST_TOTAL` 218 → **219** · `verilator_e2e` 50 → **51** · non-perf 207 → **208** · `tests/chlib/test_*.cpp` 36 → **37**）；**无 spec 变更**（`.openspec.yaml` 显式声明 `skip_specs: true`）。
  ⚠️ **为什么值得**（盘点实测：dual 覆盖率 = **0**）：`priority_encoder` / `binary_encoder` / `binary_decoder` / `binary_to_onehot` / `onehot_to_binary` / `bcd_to_binary` / `binary_to_bcd` / `gray_to_binary` 在 41 个 dual 文件里**一个都没出现** ⇒ ⇒ 它们的 Verilog codegen 路径**从未被验证**。
  ⚠️ **这类语义特别危险的原因**：全由 **`select` 链**实现（`result = select(cond_i, v_i, result)` 逐层套）⇒ ⇒ **链的方向**决定语义 ⇒ ⇒ 而方向在 interpreter 侧**几乎不可观测**（既有测试**只覆盖单 bit** ⇒ 分不出方向；`binary_decoder` 输入**互斥** ⇒ 同样不可观测）⇒ ⇒ **「多 bit 同时置位选哪个」这条真正的语义，两条后端都没被钉过**。
  ⚠️ **方向的两条参考**：`chlib::compose_guard_chain` 是「**先收集者在外层**」，而 `combinational.h` / `converter.h` 的 `for (i = 0..N-1)` 是「**后写的外层优先**」⇒ ⇒ 两者**方向相反** ⇒ ⇒ 这正是值得双后端验证的地方。**172 == 2 × 86** ✔（手推穷举表；**一次通过**）。
  ⚠️ **本批如实登记的四个发现**：① **`priority_encoder` 头注释与实现相反**（注释「优先处理低位」vs 实现**高编号优先**）⇒ 既有断言（`0x32`→5）与实现一致 ⇒ ⇒ **注释是错的** ⇒ 订正 = 独立议题；② **我的首个变异 M1 是【无效变异】**（在原链后**追加一层同向链** ⇒ 两层同向 ⇒ 结果不变 ⇒ **恒绿**）⇒ 换成 M1′（**反向遍历**）才抓住 ⇒ **教训**：「追加同向链」不改变语义；③ **手推被实测纠正两次**（`gray_to_binary` 的标准折叠异或表 · `binary_to_gray(0x80)` = `(0x40)^0x80` = **0xC0**，我漏了 `>>1` 那一半）⇒ ⇒ 两次都是**两后端一致**给出标准值 ⇒ ⇒ **是推导错，不是 parity 分歧**（这个判据在反向使用：两后端一致 ⇒ 同一处推导错）；④ `instr_op_bits_extract` 报 `Invalid bit range [7:0]`（10 次/运行）但**值全部正确** ⇒ ⇒ **只影响日志** ⇒ 触发条件 = `gray_to_binary` 的**运行时** `bit_select` 路径 ⇒ 独立议题。
  ✅ **变异 2/2 全被抓**（每条先确认仍可编译）：M1′ `priority_encoder` 反向遍历 ⇒ 2 failed · M2 `binary_to_bcd` 的 `/10 %10` 改 `>>4 &0xF` ⇒ 2 failed。⚠️ 还原用 `copyfile` ⇒ 复验 172 全绿；既有 `test_converter`(16) / `test_combinational`(56) / `test_arithmetic`(16) **不回归**。

- **2026-11-02 路线 B 第 3 批 —— `sync_fifo` 本体的空/满门控进双后端 parity** → 1 个新文件 / **2** 个 dual pair / **88** 断言 ⇒ parity **40 → 41** 文件 / **217 → 219** pair（`CTEST_TOTAL` 217 → **218** · `verilator_e2e` 49 → **50** · non-perf 206 → **207** · `tests/chlib/test_*.cpp` 35 → **36**）；**无 spec 变更**（`.openspec.yaml` 显式声明 `skip_specs: true`）。
  ⚠️ **为什么值得**：`sync_fifo` 是**所有** FIFO 型组件的本体（`stream_fifo` / `StreamBuilder::queue` / 两个 cache 的队列都建在它上面），而它的**空/满门控（自保护）** 在 codegen 路径上**零验证**；该缺陷类在仓内**真实发生过**（ADR-045：写口用裸 `wren` ⇒ 满写**覆写队首**；读指针用裸 `rden` ⇒ 空读让指针**自由运行** ⇒ 之后写入的元素**永远读不出来**）⇒ 而两条**只在 interpreter 上被钉过**。
  ⚠️ **不能复用既有 dual 文件**：`tests/test_stream_fifo_dual.cpp` 覆盖的是 `stream_fifo` **wrapper**（读使能外部驱动）⇒ **不是**本体 ⇒ 本体的 `will_write` / `will_read` 门控**从未**在 verilator 下跑过。
  ⚠️ **是新增不是转换**：`tests/chlib/test_fifo.cpp` 是**裸 context + 直接调 `sync_fifo()`**（无 `ch_device` / 无端口）⇒ macro **不适用** ⇒ 必须新建带端口的 DUT。原文件 **MUST NOT 修改**。
  ⚠️ **判定为不适用并如实登记**：`tests/test_stream_operators.cpp` 的 **15 条断言全是结构性**（`impl() != nullptr` / `num_srcs()` / `src(0) == …`），且带仿真的那条是**裸 context** ⇒ 既无 DUT 也无运行期语义 ⇒ **硬转只会制造零判别力的假覆盖** ⇒ 不转。
  ✅ **期望值手推的关键**：`q_async` 是 **0-cycle 组合**读 ⇒ pop 沿**之后**就指向**下一个**队首 ⇒ 「要看的元素」MUST 在 **pop 之前**采样 ⇒ 节奏是「`rden=0` 采样 → `rden=1` 推进 → `rden=0` 采样」。**88 == 2 × 44** ✔（手推值两后端**一次通过**）。
  ✅ **变异 2/2 全被抓**（每条先确认仍可编译）：M1 `will_write` 去掉 `!is_full(count)` ⇒ 2 failed · M2 读指针从 `will_read` 换成裸 `rden` ⇒ 2 failed。⚠️ 还原用 `copyfile` ⇒ 复验 88 全绿，且既有 `test_fifo`（52 断言）/ `test_stream_fifo_dual`（62 断言）**不回归**。

- **2026-11-02 路线 B 第 2 批 —— 条件语义的**两条唯一实现点**进双后端 parity** → 2 个新文件 / **5** 个 dual pair / **34** 断言（26 + 8）⇒ parity **38 → 40** 文件 / **212 → 217** pair（`CTEST_TOTAL` 215 → **217** · `verilator_e2e` 47 → **49** · non-perf 204 → **206** · `tests/chlib/test_*.cpp` 33 → **35**）；**无 spec 变更**（`.openspec.yaml` 显式声明 `skip_specs: true`）。
  ⚠️ **两者合起来才覆盖完整面**：`test_if_stmt_dual` 覆盖 **语法层**（`chlib::conditional_block` / `_if`）· `test_guard_contribution_dual` 覆盖 **合成器**（`chlib::compose_guard_chain`，仓内**唯一**一处「多条 (守卫,值) 合成一条 select 链」的代码）。
  ⚠️ **`_if` 是本仓「假绿」病的原型病例**：ADR-051 记录的缺陷（`end()` **先**置 `finalized_` **再**遍历分支体 ⇒ 遍历期 `is_active()` 恒 false ⇒ 赋值走「直接写入」⇒ **条件被彻底忽略**）曾被**既有测试钉住**（原注释明写「pins down that current behavior」）⇒ ⇒ 绿灯承载的是缺陷 ⇒ ⇒ 「条件真的参与了求值」的判据是**该病种的疫苗**。
  ⚠️ **`compose_guard_chain` 的独特价值**：它是「优先级方向（先匹配者胜）」的**唯一定义点**，而那条契约在 ADR-050 的**状态守卫**侧是**运行期不可观测**的（`is_in(S)` **两两互斥** ⇒ 链序怎变结果都相同）⇒ ⇒ 只能靠**结构级**断言钉住 ⇒ ⇒ **结构断言验的是图，不是行为** ⇒ ⇒ 本文件用**非互斥**守卫（`g0=1,g1=1`）让链序**运行期可观测** ⇒ ⇒ 「方向」第一次有了**运行期**判据。
  ⚠️ **不是转换**：`test_if_stmt.cpp` 的 **4/10** 用例是**构图期**判据（输出无 `else_` 被拒 · `validate` 抛 ×2 · 捕获语义）⇒ 两后端同一段 C++ 代码 ⇒ 零增量价值；`test_guard_contribution.cpp` 的 **4/4** 用例是**结构级且不跑仿真** ⇒ 无运行期语义可 dual。⇒ 两个原文件 **MUST NOT 修改**。
  ⚠️ **实施期实测的三条**（已写进代码注释）：① `ch_in<ch_bool>` **不能**绑到 `const ch_bool&`（ADR-051 的 E3）；② 用 `ch_reg<ch_bool>` 中转守卫会让它**多两拍**延迟（一拍给寄存器 + 一拍因组合逻辑读到沿**前**值）⇒ 金标退化成难读的偏移序列 ⇒ **改为** `port<ch_uint<1>> == ch_uint<1>(1_d)`（**组合直读、同拍**）；③ `port<ch_uint<N>>` **没有** `bits<>` 成员（实测编译失败）。
  ✅ **判据（N2′）**：**26 == 2 × 13** · **8 == 2 × 4** ✔。**变异 2/2 全被抓**（每条**先确认仍可编译**）：M1 把分支体换成裸 `r->next = v`（绕过 `conditional_assign` ⇒ 条件被忽略）⇒ 2 failed · M2 把 `compose_guard_chain` 的 `rbegin/rend` 换成 `begin/end`（链序反转）⇒ 2 failed。⚠️ 还原用 `copyfile`（刷新 mtime ⇒ 强制重建）⇒ 复验回到 26 / 8 全绿。
  ⚠️ **手推被实测纠正一次**（如实登记）：首版期望值按「守卫经寄存器中转、晚一拍」推导 ⇒ 实测**两后端一致**给出 30（而非 10）⇒ ⇒ 说明是**推导**错而不是实现分歧 ⇒ ⇒ 由此反推出「中转 = 晚**两**拍」并改用组合直读 ⇒ ⇒ 这条纠正**本身**也是「两后端一致 ⇒ 缺陷同构」的一个小型范例。

- **2026-11-02 P2 —— `pr-verilator-fast` 的三个墙钟杠杆（其中分片是**负结果**）** → 45 min 预算的 `pr-verilator-fast` 里，**45 min 覆盖的是「装依赖 + 编 verilator + 编整个 CppHDL + `ctest -L verilator_e2e`」全部**，而此前**只缓存 ccache**（`~/.cache/cpphdl/verilator` 与 verilator 构建产物都没缓存）。
  ✅ **杠杆 ③（收益最大，实测）**：缓存 `build/verilator-build` + `build/verilator-install`（key 含 `git rev-parse HEAD:third_party/verilator` ⇒ **submodule 一变缓存必失效**）。依据 = `cmake --build build --target verilator` 是 ExternalProject（`BUILD_ALWAYS TRUE`，`CMakeLists.txt:311`）⇒ **冷构建 10–30 min / 增量实测 2 s**。⚠️ 只缓存 install **不够**（make 需要 BINARY_DIR 的对象）。
  ✅ **杠杆 ①**：缓存 `~/.cache/cpphdl/verilator`。**不可能错配** —— 子目录名**本身就是** `compute_cache_key` 的 SHA-1（verilog 源 + 模板 + flags + verilator 版本）⇒ 命中 ⇔ 内容相同。
  🔴 **杠杆 ②（分片）实测是【负结果】**：plan §6.1.3 原写的 `-I 0,2` / `-I 1,2` **是错的** —— `-I` 前两位是**区间 start,end**，不是「起点、步长」（实测各只选 2 个测试且两片**完全相同** ⇒ **44/46 静默不跑而 CI 仍绿**）。正确语法 = **`-I <start>,,<stride>`**（实测 `-I 1,,2`=23 · `-I 2,,2`=23 · 交集 0 · 并集 46）。⚠️ **但真实跑起来每片仍 361/362 s**，与不分片同量级：① 单个 `test_axi_interconnect_4x4` = **281–284 s**（占一片 **78%**）；② **新增一个测试会让后续序号奇偶整体翻转** ⇒ 我两次运行之间加了 `test_state_machine_dual`，结果**两片都跑了**那个重测试。⇒ ⇒ **按序号分片既不均衡也不稳定** ⇒ 只保留「容量预留 + 覆盖护栏」的价值，**不宣称墙钟收益**。
  ✅ **护栏**：`Verify shard partition covers all labelled tests`（非空 / 不相交 / 并集==全集）。⚠️ **它的首个版本是错的**：ctest 输出**列对齐**（`Test  #15` 两个空格 vs `Test #113` 一个空格）⇒ 正则 `Test #` 漏掉**全部两位数** ⇒ 算出 `full=20=10+10` ⇒ **绿着但错** ⇒ 已改 `Test +#?[0-9]+` 并复验 `full=46`。负向对照：`-I 0,2 / -I 1,2` ⇒ RED(overlap=2) · `-I 1,,3 / -I 2,,3` ⇒ RED(16+15≠46) · 两片相同 ⇒ RED(overlap=23)。
  ✅ **归档**：P1（「诚实上限」构成重述，含**新增有意义的 dual 文件数**）+ P2 的裁决记录落在 `objective-test-coverage-100pct` §2/§11；**capability 零 MODIFIED**（判据口径未变）。

- **2026-11-02 路线 B 第 1 批 —— `ch_state_machine` 的**运行期转移**首次进双后端 parity** → `tests/test_state_machine_dual.cpp`（**新**，2 个 `DUAL_BACKEND_TEST_PAIR` / **36** 断言）⇒ parity **37 → 38** 文件 / **210 → 212** pair（`CTEST_TOTAL` 214 → **215** · `verilator_e2e` 46 → **47** · non-perf 203 → **204** · `tests/test_*.cpp` 125 → **126**）；**无 spec 变更**（`.openspec.yaml` 显式声明 `skip_specs: true`）。
  ⚠️ **立项理由是「这条语义值得双后端覆盖」，不是凑数**：`ch_state_machine` 是仓内**唯一**的 FSM DSL，其**运行期转移**在 codegen 路径上**从未被验证**；而同一缺陷类已在仓内**两次真实发生**且**两次都被弱断言掩盖** —— `uart_tx`（状态寄存器 `q <= q` **自环**、`is_in` 比较节点**零消费者** ⇒ FSM 从未工作）· `test_verilator_complex_e2e` 的 SPI fixture（状态卡死 `TRANSFER`、`STOP` 不可达）⇒ ⇒ 后者的断言**只有 parity**，而两后端由**同一份** fixture 生成 ⇒ 缺陷**同构** ⇒ **parity 结构性失明**。
  ⚠️ **不是转换**：`tests/test_state_machine.cpp` 的 **6/8** 用例是**编译期 / 构图期**判据（被移除符号不存在 · `set_entry` 越界抛 · `contrib` 重复抛 · `compute_state_bits` 纯函数）⇒ 对两后端是**同一段 C++ 代码** ⇒ dual 化**零增量价值**；余下 2 个运行期用例只覆盖「复位后停在 entry」与「`resolve_or` 默认尾部」⇒ **转移路径零覆盖**。⇒ 原文件 **MUST NOT 修改**。
  ✅ **期望值手推**（禁抄仿真输出）：两条 DUT（无条件链 A→B→C · 条件转移且 `cyc` 为 3 位自由计数器）逐拍金标写进文件头，并用**两条已知良好的 interpreter 断言**互证语义前提（`StateMachineDut` 复位后 = 0 · `DefaultTailDut` tick1 读 7 / tick2 读 99 ⇒ 沿前状态驱动组合逻辑、沿后是新值）⇒ ⇒ **手推值在两条后端上一次通过**（这本身是推导正确的证据）。
  ✅ **判据（N2′）**：**36 == 2 × 18** ✔。**变异 2/2 全被抓**（每条**先确认仍可编译**）：M1 删掉 A→B 的 `transition_when` ⇒ 状态停在 A ⇒ tick1 红（2 failed = 两后端半边）· M2 `cyc==2` 改 `cyc==3` ⇒ tick3 红。⚠️ 还原用 `copyfile`（刷新 mtime ⇒ 强制重建），复验回到 36 断言全绿。

- **2026-11-02 A5 批次 B2（连接语义组）—— 4 个 `_behavior` 文件 / **16** 个 dual pair** → parity **33 → 37** 文件 / **194 → 210** pair（`CTEST_TOTAL` 210 → **214** · `verilator_e2e` 42 → **46** · non-perf 199 → **203**）；**无 spec 变更**（`.openspec.yaml` 显式声明 `skip_specs: true`）。
  ⚠️ **立项理由是「这些语义值得双后端覆盖」，不是「凑数」**（critic SHOULD_FIX #2：「补足到 60」的动机表述本身有诱导凑数的嫌疑 ⇒ ⇒ MUST 改写）⇒ ⇒ 逐条给了理由：`operator<<=` 的**连线语义**（bool / uint<1> / reg / literal 四种源）· 连线 + `select` + `bits<>` + 寄存器推进 · wire 链（4 级）+ **4 位溢出截断** + **宽度零扩展** · `multi_if` 的**零扩展**金标（`0x0A5` / `0x00F`，**高位为 1 的形态** ⇒ 误用 `sext` 可判别）+ **直接赋 `ch_out` ≡ 先转 `ch_uint`** 的逐位等价性（ADR-052 的 E1/E3）⇒ ⇒ 这四条此前**只有** interpreter 一条路径 ⇒ ⇒ 「codegen 与 interpreter 在连线上是否一致」**从未被问过**。
  ⚠️ **被刻意排除的（不为了计数而转换）**：① `test_axi_pwm_simple` 的 `Simulation` 用例 —— 只断 `REQUIRE(true)` ⇒ **零判别力**，且 PWM **已被** `test_axi_pwm_behavior.cpp` 覆盖 ⇒ **重复**；② `test_jit_concat` / `test_interpreter_jit_compat` —— 身份是 **JIT-vs-interpreter** parity ⇒ 与「interpreter-vs-verilator」**正交** ⇒ **零增量价值**；③ `multi_if_acceptance` 的 3 个 `REQUIRE_THROWS_AS` —— **构图期**拒绝 ⇒ 两后端是**同一段 C++ 代码** ⇒ **零增量价值**；④ `wires_connection` 的「节点身份」用例 —— **裸 context**（macro R6 排除）；⑤ 「空节点语义」用例 —— **解释器专属**。
  ⚠️ **实测打脸了成本模型**：冷缓存 **33 s / 16 pair ≈ 2.1 s/pair** ⇒ ⇒ 比 plan §3 的 **10.66 s/pair** **低 5 倍** ⇒ ⇒ **成本模型 MUST 按 DUT 复杂度分档**（本批全是**纯组合 / 轻连线** DUT；AXI peripheral（批次 C）才是**重** DUT）⇒ ⇒ 已回填 plan §5 墙钟账本（累计 104 s，CI 余量 44.2 min ⇒ ⇒ **本批不是 CI 墙钟风险**）。
  ✅ **判据（N2′）**：每个新文件都满足「断言数(with verilator) == **2 ×** 断言数(interpreter-only)」⇒ **14/7** · **32/16** · **68/34** · **12/6** ⇒ ⇒ **verilator 半边真的跑了**。
  ⚠️ **实施期踩到的宏坑**：`DUAL_BACKEND_TEST_PAIR` 的 body 参数里**花括号内的逗号**会被预处理器当成**参数分隔**（**只有圆括号才保护**）⇒ ⇒ 用例表里 `{2, 3, 5, 3}` 这类初始化会让宏收到 **22** 个参数 ⇒ 编译失败 ⇒ ⇒ **用例表 MUST 放在文件作用域**。
  ⚠️ **与并发进程的一次冲突**：`tests/chlib/test_assert_behavior.cpp`（批次 B1 已落地）我**误覆盖**了 ⇒ ⇒ 已 `git checkout` **还原**（该文件**已 tracked** ⇒ 可无损还原）⇒ ⇒ 并**撤销**了重复转换。

- **2026-11-02 未驱动字段的**只读诊断** API（B7）—— 框架层「读未驱动字段返回 0 且不报错」的**第三个实例**收口** → **新 capability** `core-node-driver-visibility`（ADDED ×1，1 条 Requirement + **5** 个 Scenario）⇒ 归档**禁** `--skip-specs`。
  ⚠️ **「静默」的机制（本次读代码实测，不是推理）**：`ch_uint::operator<<=`（`include/core/uint.h:147`）在目标**没有节点**时 ⇒ ⇒ **另建**一个 assign 节点并**只绑到本地副本** ⇒ ⇒ 调用方**看不到**任何效果；在目标**有节点**时 ⇒ ⇒ `set_src(0, …)` ⇒ ⇒ **传播**。⇒ ⇒ 而 `logic_buffer()` 默认构造 = `node_impl_(nullptr)` ⇒ ⇒ 「**没有节点**」是**可达**状态（= 缺 `as_master()`）。
  ✅ **落地**：`ch::core::drive_state`（**五态**枚举：`no_node` · `literal` · `undriven` · `driven_by_literal` · `driven`）+ `diagnose_drive(const lnodeimpl*)`（**唯一的判定实现**）+ 三个便捷谓词 ⇒ ⇒ **只读**：MUST NOT 改变任何读取语义 ⇒ ⇒ **零回归**。
  ⚠️ **为什么是枚举而不是三个 bool**：两个「响亮拒绝」的实现（`stream.h` 的 `detail::drive_master_ready` 与 `stream_pipeline.h` 的 `detail::drive_upstream_ready`）需要区分**五种**情形 ⇒ 若用 bool 组合表达 ⇒ ⇒ **两份实现必然漂移** ⇒ ⇒ ⇒ 改为**共用同一个枚举** ⇒ ⇒ **判据只有一处** ⇒ ⇒ 护栏 **R11 / R13 追加**：「MUST 用 `diagnose_drive(` 且 MUST NOT 重新实现（body 里出现 `type_lit` / `num_srcs()` ⇒ 红）」⇒ ⇒ 这就是「**所有护栏受益**」的**可机械核验**形态。
  ⚠️⚠️ **变异期间撞出来的关键事实**：`no_node` 与 `driven` 在 **helper 里都导致抛异常** ⇒ ⇒ **helper 无法区分二者** ⇒ ⇒ ⇒ **只有诊断判据能区分** ⇒ ⇒ ⇒ **诊断判据不是冗余的**（已写进 spec 的 Scenario）。且两个状态**正交** ⇒ ⇒ 只做一个变异会**漏掉**另一格 ⇒ ⇒ 变异 **M1**（`undriven`→`driven`）与 **M2**（`no_node`→`driven`）**各做一次** ⇒ ⇒ 两次都让诊断判据**转红**（2 / 1 用例 failed）⇒ ⇒ 还原后复绿。
  ✅ **判据**：`tests/test_node_driver_diagnosis.cpp`（**21 断言 / 2 用例**）⇒ 五态逐一钉住 + 与 helper 的联动（`literal` / `driven` ⇒ 响亮拒绝；`undriven` ⇒ 允许）。
  ⚠️ **如实登记的边界**：诊断**不**回答「这个设计会不会跑起来」（框架**不跟踪**「是否连到顶层」⇒ ⇒ 「有源但未连到顶层」与「完全无源」**无法**区分）；诊断**不**改变读取行为（读未驱动字段仍返回 0）。
  ✅ **验收**：`ctest -LE perf` **199/199** · `openspec validate --strict` valid · `verify_openspec_delta` 4/4 · 护栏全 PASS · **计数**：`CTEST_TOTAL` 209 → **210** · non-perf 198 → **199** · `tests/test_*.cpp` 121 → **122**（verilator_e2e 42 / parity 33·194 **不变**）。

- **2026-11-02 命名诚实性的**可判定**条款（B8）—— 三次「名字说谎」的教训 ⇒ ⇒ 一条**持续**机制** → capability `chlib-stream-arbitration` **MODIFIED ×1**（既有 2 个 Scenario **逐字保留** + 新增 1 个）；⇒ ⇒ **stream 域收官**（收口清单 16 行 · **✅ 16 / ❌ 0**）。
  ⚠️ **起因：本仓已发生**三次**「名字/注释承诺了不存在的行为」**：`fwft_fifo` 承诺 FWFT 实则 `q` 只在读之后才更新 · `stream_arbiter_sequence` 注释承诺「using round-robin selection」/「wraps around」实则 `priority_encoder` · `stream_arbiter_round_robin` 承诺轮转实则恒传 `last_grant = 0_d`（低位通道饿死）⇒ ⇒ **三次都是临时普查发现的 ⇒ ⇒ 下次还会漏**。
  ⚠️ **为什么**不立「全仓普查」条款：全仓 `chlib` 有 **27** 个对外暴露的组合子，其中大量只有**结构断言**（width / 节点存在）⇒ ⇒ 条款一落地就**立刻全红** ⇒ ⇒ **不可达成** ⇒ ⇒ 这正是 B8 裁决把范围收窄到「本次 change 引入或改动的组件」的原因（**可判定**口径）。
  ✅ **落地**：**命名诚实性登记表**（`.rddf/checks/chlib-naming-honesty-registry.md`，初始 **5** 条：`stream_demux` · `stream_fork` · `stream_arbiter_round_robin` · `sync_fifo` · `stream_fifo`）⇒ 每条含「它**声称**的语义」+ **判别性用例**（tag/macro）+ 登记原因 ⇒ ⇒ 新护栏 `scripts/lib/chlib_naming_honesty.py`（+ `verify_chlib_naming_honesty.sh`，CI **2 处**挂载）三条判据：**R1** 登记 ⊆ 组件全集（穷举 `include/chlib/*.h`）⇒ 登记漂移 ⇒ 红 · **R2** 判别性用例存在且仍带其 tag ⇒ 判别力消失 ⇒ 红 · **R3** per-change 义务（最近的 chlib change MUST 用 `<!-- touched-components: ... -->` 声明它触及的组件 ⇒ 那些组件 MUST 已登记）⇒ 「新增组件忘了登记」这一格才可抓。self-test **3/3** 投毒全红 + 还原复绿。
  ⚠️ **如实登记的边界**：① 登记表**只**覆盖「被改动过 / 名字说过谎」的组件 ⇒ ⇒ **不是**全仓普查 ⇒ ⇒ 「既有组件一直没人登记」**不**违规；② R3 只覆盖**最近的** chlib change ⇒ ⇒ 更早的 change **不再**被回溯核对；③ 登记表**不变量**是「登记的行有判别性用例」，**不**保证那条用例**真的判别**（那靠 mutation ⇒ 见各 change 的变异记录）⇒ ⇒ 三者都是**漏报方向**（宁可漏报不误报）。
  ⚠️ **实施期的一个坑**：判别性用例的 tag（如 `[stream][arbiter][round_robin][rotation]`）**住在字符串字面量里** ⇒ ⇒ 复用 `strip_comments_and_strings` 会把 tag 一起剥掉 ⇒ ⇒ 判据**恒红** ⇒ ⇒ 必须**只剥注释、留字符串**（本护栏自带 `strip_comments_only`）。
  ✅ **验收**：`openspec validate --strict` valid · `verify_openspec_delta` 4/4 · 护栏 + self-test 全 PASS · CI YAML 合法 · **零代码改动**（计数锚点不变）⇒ ⇒ 收口清单第 14 行 → **✅** ⇒ 锚点 `16/1 → 16/0`。
  ⚠️ **收官 ≠ 以后不会再有新的说谎组件** ⇒ ⇒ 仍靠**每条** capability 的「契约 + 判据 + 护栏」逐项守住。

- **2026-11-02 `stream_demux` / `stream_fork` 的 ready 语义落地 —— 两个组件首次进入 ready 契约（ADR-056 + ADR-057）** → 两个新 ADR（**不修订** ADR-054/055 的决策内容）；capability `chlib-stream-ready-ownership` **ADDED ×1**（1 条 Requirement + **9** 个 Scenario）⇒ 归档**禁** `--skip-specs`。
  ⚠️ **起因（两个组件都「不在任何 ready 契约覆盖范围内」）**：护栏 R8 对 `stream_demux` / `stream_fork` 都是**豁免**状态（理由：「方向修正是行为变更」/「同步语义从未工作过」）⇒ ⇒ 且既有测试对 ready **零判别力**（只断 `valid` / `payload`）。
  ⚠️ **B2 `stream_demux` 的 ready 方向是颠倒的**：① **输出的 `ready`** 由**输入**的 `ready` 驱动（`ready` 的语义方向本应是从端 → 主端）；② `input_stream.ready = …` 用 **`operator=`** ⇒ 只重绑定**本地句柄** ⇒ ⇒ **调用方持有孤儿节点** ⇒ 上游**永远收不到反压**；③ ② 的值由 ① 推出 ⇒ **自引用**；④ `select` **越界未定义**。
  ⚠️ **B3 `stream_fork` 的 `synchronous` 参数此前「不改变任何真实语义」**：两条分支的 `input.ready` 都是自引用；**同步分支的 AND 从未被计算**；**异步分支把数据面的 `valid` 接到反压面的 `input.ready` 上** ⇒ ⇒ 上游不就绪时 `valid` 会**消失**（数据面被反压面污染）。
  ✅ **落地**：`input.ready = in_range & OR_i((select==i) & out_i.ready)`（demux · 与 `stream_mux` **双向对称**）· `input.ready = AND_i out_i.ready`（fork）· `valid`/`payload` **只依赖输入**（两者的数据面 MUST NOT 依赖任何 ready）· 输出 `ready` 是**形态 E 字段**（默认恒就绪 + 消费端 `<<=` 覆盖）· **越界 ⇒ 全 `valid=0` 且 `input.ready=0`**（上游停顿 = **可观测**，而不是「ready=1 并丢弃」的静默丢数据）· **`synchronous=false` ⇒ 建图期响亮拒绝**（`CHFATAL_EXCEPTION` ⇒ `std::runtime_error`，归位条件 = 异步 fork 独立立项）。
  ⚠️ **三处「驱动不了」MUST 响亮拒绝**（无节点 / literal 目标 / 已被真信号驱动）⇒ 新增 `chlib::detail::drive_master_ready`（`stream.h`）。⚠️ **没有复用** `stream_pipeline.h` 的 `drive_upstream_ready` —— 后者的**位置**被护栏 **R11** 钉住（判据要求「3 个 pipe 都调它」），而两个头文件的 include 关系是**反向**的 ⇒ ⇒ 复用会**打破 R11** ⇒ ⇒ 两处判据完全相同、**语义不得漂移**（改一处 MUST 同步另一处）。
  ✅ **判别性关键**：修复前 `input_stream.ready` 是**孤儿节点** ⇒ 读 **0**，而「被挡住」时**也**是 0 ⇒ ⇒ 只断「为 0」**不可区分**（假绿）⇒ ⇒ MUST 断**默认态 `in_ready == 1`**。新 `tests/test_stream_demux_fork_dual.cpp`（**2** 个 `DUAL_BACKEND_TEST_PAIR`）：demux（默认 1 → 被选中拉低 0 → **非选中隔离** → 切换 → 越界）· fork（AND 的**两面** + 数据面独立）⇒ 有 verilator **44** 断言 / 无 **22** ⇒ `44 == 2 × 22` ✔。
  ✅ **护栏**：**R8 豁免清单清零**（收口 15 → **17**）· **新增 R13**（`drive_master_ready` 的 `<<=` / `type_lit` / `num_srcs()` / ≥3 处 `CHFATAL_EXCEPTION` + **demux 与 fork 都必须调用它**）⇒ ⇒ ⚠️ **R8 与 R13 不可互相替代**：helper 的 `<<=` 被改成 `operator=` ⇒ **两个组件同时静默失效**而 R8 仍绿（它只看到「调用了 helper」）⇒ ⇒ 必须对 helper 本身有判据。投毒 13 → **15** 种（新增 `demux-fork-master-ready-operator-assign` / `demux-fork-drop-drive`）⇒ self-test **15/15** 全红 + 还原复绿。
  ⚠️ **实测澄清（探针，不是推理）**：`result.input_stream = input_stream;` 整体拷贝**确实共享**成员节点（`payload`/`ready` 的 `impl()` 指针相同）⇒ 可作只读别名；⚠️ 反过来**逐字段**写 `result.input_stream.ready = …` 会被 R8 **误判**为「上游驱动用了 `operator=`」（它只看 `xxx.ready =` 这个形态，不看前缀）⇒ ⇒ **必须**整体拷贝。
  ⚠️ **调用点迁移的代价**：`test_stream.cpp`（demux/fork 3 处 + 异步 SECTION 改 `REQUIRE_THROWS_AS`）· `test_stream_mux_demux.cpp`（2 处）· 两个 demo ⇒ 全部补 `as_master()` + 删自驱动 `ready`（旧写法 `input_stream.ready = true` 正是**自己驱动**了本该由组合子驱动的节点）。⚠️ `REQUIRE_THROWS_AS(stream_fork<T, N>(…))` —— **模板实参里的逗号会被宏当参数分隔** ⇒ MUST 再包一层括号。
  ✅ **收口清单**：第 11 / 12 行 → **✅** ⇒ 锚点 `16/3 → 16/1` ⇒ ⇒ **stream 域的能力面全部兑现**（✅ 15 / ❌ 1）⇒ ⇒ 只剩第 14 行 = **B8 的「命名诚实性通用条款」**（立法项，非能力缺口）。
  ✅ **验收**：`ctest -LE perf` **198/198** · self-test **15/15** · `openspec validate --strict` valid · `verify_openspec_delta` 4/4 · 护栏全 PASS · **计数**：`CTEST_TOTAL` 208 → **209** · `VERILATOR_E2E_TOTAL` 41 → **42** · `DUAL_BACKEND_PARITY_TOTAL` 32 → **33** · `PAIRS` 192 → **194** · non-perf 197 → **198** · `tests/test_*.cpp` 120 → **121**。
  ⚠️ **如实登记的已知缺口**：现状有 **15 个**组合子（mux / arbiter×3 / join / filters / pipes…）**直接** `<<= upstream.ready` 而**没有**多驱动守卫 ⇒ 「调用方自行驱动 upstream.ready」在那些组合子上仍是 **last-wins 静默接管** ⇒ ⇒ 本次只给 demux / fork 补了守卫（它们的新契约明写 D5）⇒ ⇒ **其余组合子的同类守卫 = 独立议题**（见 change 的 `design.md` §5）。

- **2026-11-01/02 chlib 的两处「名字 over-promise」形态收口 —— `fwft_fifo` 与 `stream_arbiter_sequence` 物理删除（B4 + B5）** → 两个独立 change（各一个 commit + 归档），共同点：**组件的行为没错，是名字在说谎** ⇒ ⇒ 处置 = **删除**（不是改名 / 重写：零生产消费者 ⇒ 前两者是纯成本）。
  ⚠️ **B4 `chlib::fwft_fifo`（`fwft-fifo-physical-removal-2026-11` → 归档 `2026-11-01-...`）**：名字承诺 FWFT（show-ahead），实测 `q` **只在读之后**才更新（A1 已把注释订正为「本组件【不是】FWFT」，但**名字仍在说谎**）。真 FWFT 能力**已在** `sync_fifo` 的 `q_async`（0-cycle `aread`，有 `test_stream_fifo_dual` 的双后端 parity 判据）。
  ⚠️ **实测推翻了「零消费者」**：编译期才发现 `tests/chlib/test_fifo.cpp:417` 仍调用它 ⇒ ⇒ 真值 = 「**零设计**消费者 + **一个**自测」，而那个自测对 FWFT 语义**零判别力**（只断言复位后 `empty`/`full`，**从未**断言 show-ahead）⇒ ⇒ 删掉它**不损失任何判别力**。⇒ **教训**：`grep` 搜「消费者」时**不能**只看 `include/`/`src/`（测试也是消费者），且**必须以编译结果为准**。
  ⚠️ **B5 `stream_arbiter_sequence`（`stream-arbiter-sequence-removal-2026-11` → 归档 `2026-11-02-...`）**：与 `stream_arbiter_priority` 的**仲裁逻辑逐位相同**（`valid_vector → priority_encoder → mux`），唯一差异是 ready 链多一个 `& has_valid`（协议合法、无生产消费者）；而它的注释曾谎称「using round-robin selection」/「wraps around」（**既不轮转也不 wrap**）。消费者 = **4 处测试**（`tests/chlib/test_stream.cpp` ×1 · `tests/test_stream_arbiter.cpp` ×3）⇒ ⇒ **移植 2 个**到 `priority`（basic 补 `payload` 行为断言 + no-valid）、**删 1 个**（"wraps around" 断言的是**不存在**的行为 ⇒ 零判别力）、**改 1 处**（反压用例 variant 1）。⚠️ 「Wraps around」用例是**假绿**的教科书样本：它测的是一个**从未存在过的行为**。
  ✅ **新增两条回归禁令**（同型判据，都在 `scripts/lib/stream_domain_closure.py`）：**R11** = `fifo.h`（剥注释）MUST NOT 出现 `fwft_fifo`/`FwftFifoResult` **且** `q_async` MUST 仍在；**R12** = `stream_arbiter.h` MUST NOT 出现 `stream_arbiter_sequence`/`StreamArbiterSequenceResult` **且** `stream_arbiter_priority` MUST 仍在。⚠️ **两面判据是必需的**：只查「符号不存在」的话，**为让判据绿而误删真能力**同样会绿 ⇒ ⇒ ⇒ 反向判据堵住这一格。判别力均用**原地投毒**验证（写回符号 ⇒ 红；还原 ⇒ 绿）。
  ✅ **spec 侧**：`chlib-stream-semantics` **MODIFIED ×1**（fwft Scenario 内容订正为「MUST 不存在 + MUST NOT 重新引入同名组件 + 由结构护栏守住」）· `chlib-stream-arbitration` **MODIFIED ×1**（两个 Scenario 就地订正：Scenario 1 改查 `priority` + 声明 `sequence` MUST 不存在；Scenario 2 补「裁决为删除时 MUST 走**独立 change**（含消费者迁移 + 回归禁令）」）。⚠️ **两处的 Scenario 标题都保留** —— CLI 按**标题**匹配 Scenario ⇒ 改标题 = 「丢弃旧 + 新增」⇒ **拒绝归档**（ADR-053 同型先例；正文已注明「标题已过时」）。两处归档**均未**用 `--skip-specs`。
  ✅ **ADR-008 v1.2**：§4 的 async FIFO 替代方案清单去掉已删组件（**单时钟域决策零改动**）。
  ✅ **收口清单（`.rddf/checks/stream-domain-closure.md`）**：先**还账**（13/13b → ✅ · 删过程行 15 · 锚点 17/6 → **16/3** · 已知边界补 `stream_pipeline.h`）；再在第 14 行记「`fwft_fifo` 实例**已消除**」并补 `guard:R11`、`debt` 改指 **B8** ⇒ ⇒ ⚠️ **该行保持 ❌ 而不改 ✅**：删除的**正确性**属「不存在性」，`test` 列**没有真实判据可填**；而**通用条款**（新增/改动组件 MUST 有行为用例锁定其声称语义）确实**未完成**。
  ✅ **验收**：两个 change 各自 `ctest -LE perf` **197/197** · `openspec validate --strict` valid · `verify_openspec_delta` 4/4 · `verify_stream_domain_closure.sh` PASS（含 `--self-test` 6/6）· **计数锚点全部不变**（204→208 那条链不动：无新增/删除 ctest 条目）。
  ⚠️ **操作教训（本批实际踩到）**：工作区**有并发进程**在写文档（`docs/usage_guide/**` + `AGENTS.md`）⇒ ⇒ 首次 commit 用 `git add -A` **误纳**了对方未完成的两份文档 ⇒ ⇒ **已 `reset --soft` 拆分**。⇒ ⇒ **纪律**：本仓多人/多会话并行时，commit **MUST 按路径显式 `git add`**，MUST NOT 用 `-A`。

- **2026-11-01 `chlib` 链式组合的 ready 归属 —— builder 链内闭包不变式 + pipe 族修复（`stream-builder-and-pipe-ready-ownership-2026-11`，ADR-055）** → **新 ADR** `docs/adr/ADR-055-chain-intermediate-ready-ownership.md`（**不修订** ADR-054：已签批的决策内容一字不改）；capability `chlib-stream-ready-ownership` **ADDED ×1**（1 条 Requirement + **8** 个 Scenario）⇒ 归档**禁** `--skip-specs`。
  ⚠️ **起因（两条，均由实测挖出）**：① **`StreamBuilder` 链是死路** —— `stream_fifo` **不驱动**入参 `ready`（写使能只用 `valid`，内部 `sync_fifo` 自保护）⇒ ⇒ builder 链里**没人驱动** `source.ready` ⇒ ⇒ 它**恒为 0** ⇒ ⇒ **上游遵守 ready 协议 ⇒ ⇒ 永远推不动** ⇒ ⇒ 「FIFO 满 ⇒ 上游暂停」在 builder API 下**不可演示**；② **`stream_pipeline.h` 的三个 pipe 只在 `ready = true` 常量接线下活着** —— `input_stream.ready = …` 用 **`operator=`**（节点重绑定 ⇒ ⇒ 调用方被**孤儿化**）· `output.ready` **从未被驱动**（消费端无处施加反压）· `s2m`/`half` 寄存的是**上游自己的** ready（**方向反了**的自环）⇒ ⇒ 「正确接线」下**零数据通过**（A4 判决性对比 46/14 vs 23/14 test cases）。
  ⚠️ **ADR-055 的裁决骨架**：链内中间级的读使能 MUST 由**下一级的容量信号**驱动、链尾由**消费端 ready** 驱动；**不立「第三类」**（ADR-054 §3.2 第 1 条对链内中间级**不适用** = **适用面界定**，不是例外）。
  ✅ **B1（`include/chlib/stream_builder.h` 重写）**：私有 `pending_ready_`（= **下一级要驱动**的那一个节点）+ `pending_is_source_` + `adopt_stage_output()` + `drive_pending_ready()` ⇒ ⇒ ⚠️ **三处响亮拒绝**（`CHFATAL_EXCEPTION`，⇒ **抛**；`CHERROR`/`CHFATAL` 只打日志 = 假安全网）：**无节点**（缺 `as_master()`）· **literal**（`operator=` 喂常量）· **链首多驱动**（`num_srcs() > 0` ⇒ last-wins ⇒ 静默接管）。**公开 API 零变更**（存量调用点零迁移）。⚠️ 过滤类（`haltWhen`/`continueWhen`/`throwWhen`/`takeWhen`/`map`）**只登记输出**、**不动**入参 ready —— 它们**自己**驱动且那条驱动含 `| condition`（抹掉会**丢数据**）。
  ✅ **B6（`include/chlib/stream_pipeline.h` 重写）**：三个 pipe 共用 `detail::drive_upstream_ready(...)`（一处实现、三处使用 ⇒ 语义**不会漂移**；多驱动判据**允许**覆盖「默认常量驱动」⇒ 否则**链式 pipe** 被误判 ⇒ `test_stream_operators` 的 4 个链式用例全崩）；`output.ready` 改成**带默认驱动、可被消费端覆盖**的字段（ADR-054 形态 E）；**顺带修两个数据通路缺陷**（`m2s` 的 `valid_reg->next = input_fire` 与 `half` 的 `valid_reg->next = accept_data` ⇒ ⇒ 下游一停顿就**丢数据**；修复前只在常量接线下「看起来对」）；`half` 的 toggle 改**自由运行**（MUST NOT 由传输驱动 ⇒ 否则无数据时**死锁**）；`s2m`/`half` 的 ready 寄存对象从 `input_stream.ready` 改成 `output.ready`。
  ✅ **判别性判据（关键）**：修复前 `source.ready`/`in_ready` **无驱动 ⇒ 读 0**，而「满」时**也**是 0 ⇒ ⇒ 只看「满时为 0」**不可区分**（假绿）⇒ ⇒ MUST 断言**空链时 `in_ready == 1`**。
  ✅ **行为证据**：新 `tests/test_stream_builder_backpressure_dual.cpp`（**2** 个 `DUAL_BACKEND_TEST_PAIR`，两级链 8 词 / 一级链 4 词；⚠️ 有 verilator **54** 断言 / 无 **27** ⇒ `54 == 2 × 27` 成立 ⇒ 证明 verilator 半边**真的跑过**）· `tests/test_stream_builder.cpp`（接线订正 + 2 个反例用例 ⇒ **14 断言 / 7 用例**）· `tests/test_stream_pipeline.cpp`（全部接线订正 `as_master()` + 2 个新行为用例 ⇒ **68 断言 / 12 用例**）· `tests/test_stream_operators.cpp` 不变（**45 断言 / 11 用例**全绿 ⇒ 链式 pipe 未被多驱动守卫误伤）。
  ✅ **护栏**：**新增 R10**（builder 链内闭包：`queue()` MUST 调 `drive_pending_ready(` · `<<=` · `type_lit` · `num_srcs()` · ≥3 处 `CHFATAL_EXCEPTION`）· **新增 R11**（`drive_upstream_ready()` 同三条 + 3 个 pipe **都必须调它**）· **R8 扫描面加 `stream_pipeline.h`**（已收口 13 → **16**）⇒ ⇒ ⚠️ **R8 与 R11 不可互相替代**：pipe 把驱动收在 helper 里 ⇒ 若 helper 的 `<<=` 被改 `operator=` ⇒ **三个 pipe 同时静默失效**而 R8 仍绿（它只看到「调用了 helper」）⇒ ⇒ 必须对 helper 本身有判据。
  ✅ **变异 13/13 全被抓**（`bash scripts/verify_stream_ready_ownership.sh --self-test` ⇒ 行为 + 静态**双红** + 还原后复绿；新增 3 种：`builder-drop-chain-closure` / `builder-upstream-operator-assign` / `pipe-upstream-operator-assign`）⇒ ⚠️ **投毒的判别力二进制 MUST 与被投毒文件匹配**（`builder-*` ⇒ `test_stream_builder` · `pipe-*` ⇒ `test_stream_pipeline` · 其余 ⇒ `test_stream`）—— 拿错二进制会**恒绿** ⇒ ⇒ 「判别力为零」被读成「投毒未被抓住」。
  ✅ **实现形态偏离 ADR-055 §2.3（如实登记在 `design.md` §1.1）**：ADR 写「用私有成员保存链上各级的 result 对象」，实现改为只保存「下一级要驱动的那一个节点」`pending_ready_` ⇒ ⇒ **语义等价**（第 k 级的 output ready 在建立第 k+1 级时立刻被驱动掉，之后再也不需要）· **不随链长线性增长**（ADR 的「负面：内存线性增长」因此不成立）⇒ ⇒ **决策未变**，仅实现更省。
  ✅ **提交粒度**：**单 commit**（初稿写「两个 commit」⇒ 订正理由记在 `tasks.md` 头部）：C1 与 C2 **共用**同一份护栏基础设施（`scripts/lib/stream_ready_ownership.py` 的 `check` 入口 / `POISON_TARGETS` 表 · `scripts/verify_stream_ready_ownership.sh` 的 `poison_bin`/`poison_target` 分派）⇒ ⇒ 强行拆分会需要 `git add -p` 切割同一函数内的相邻行 ⇒ ⇒ 「commit 粒度」的可读性收益抵不上「中间 commit 不可编译」的风险；且 capability delta 本就是**一份**（ADDED ×1）⇒ ⇒ 一个 change 一个 commit 与「delta 不可分割」一致。
  ✅ **验收**：`ctest -LE perf` **197/197** · self-test **13/13** · `openspec validate … --strict` **valid** · `verify_openspec_delta.sh` **4 条全绿** · `verify_test_counts.sh` / `verify_dual_backend_parity.sh` 通过 · **计数**：`CTEST_TOTAL` 207 → **208** · `VERILATOR_E2E_TOTAL` 40 → **41** · `DUAL_BACKEND_PARITY_TOTAL` 31 → **32** · `PAIRS` 190 → **192** · non-perf 196 → **197** · `tests/test_*.cpp` 119 → **120**。
  ⚠️ **本 change 不做（各自独立立项）**：`stream_demux` 的 ready 方向（B2，行为变更 ⇒ 需独立 ADR）· `stream_fork` 的真同步语义（B3，从未工作过 ⇒ 等于新功能）· `fwft_fifo` 物理删除（B4）· `sequence` 删除（B5）· 未驱动字段诊断 API（B7）。
  ✅ **归档**（2026-11-01，**未**用 `--skip-specs` ⇒ ADDED ×1 已合并进主 spec：`chlib-stream-ready-ownership` **6 → 7** Requirement / **20 → 28** Scenario）：`openspec/changes/archive/2026-11-01-stream-builder-and-pipe-ready-ownership-2026-11/`。⚠️ archive **不合并** delta 的 `## Purpose` ⇒ 已手写补齐「覆盖面扩展」段（链内中间级 + pipe 族 ⇒ ADR-054 §3.2 第 1 条**不适用**）。


### 2026-11-19 · 根 `AGENTS.md` 二次瘦身（本批归档）

> **来源**：2026-11-19 审查根 `AGENTS.md` 时移出的**变更流水**（**逐字**保留）。
> **触发**：根 `AGENTS.md` = **63,725 B（62 KiB）** ⇒ 超 `scripts/verify_agents_size.sh` 的
> **WARN** 阈值 56 KiB（基线 45.1 KiB · **+38%**）⇒ CI 每次跑都打 warning；且根文件
> §NOTES 自身写着「新增 change 的**当前态**影响 MUST 落在上面各段，**MUST NOT** 再往本文件
> 追加流水条目 —— 本文件是**每次会话都注入上下文**的文件」⇒ ⇒ **现状违反了自己的规则**。
> **处置**：① 修 **3 处陈旧事实**（load-use 停顿拍数 / dmem 读口口径 / §NOTES 计数表）；
> ② 合并 **4 处重复**（两条取指条 / 两条 cache 变体条 / 计数表与锚点重复 / 陷阱节归位）；
> ③ 本批流水归档 ⇒ ⇒ 压回 WARN 阈值内。
> ⚠️ 移出时的**口径变更**（不是「丢信息」）：
> · **load-use 停顿拍数** ⇒ 由「写 3 拍」改为「**只留 capability 指针**」⇒ ⇒ 数字的唯一
>   权威 = capability `rv32i-data-forwarding`（ADR-069 决策 A0）⇒ 与根文件既有的
>   「距离矩阵的唯一权威」规则**同型**。
> · **dmem 读口** ⇒ 由「dmem MUST use `aread`（0-cycle）」改为「D-TCM 读口 = **固定 1 拍
>   `sread`**（ADR-069 决策 A0）⇒ 仅**字节写 RMW** 与**寄存器堆**仍是 `aread`」。
> · **§NOTES 计数表** ⇒ 删掉与 CI 锚点**重复**的 4 行（两份真值必然漂）⇒ 只留**非锚点**
>   指标；锚点行是 CI 解析的**唯一真相**。
> · **仿真时序陷阱 T2 / T5 / T6** ⇒ 由「VERILATOR BACKEND RULES」节**移到**「CONVENTIONS」
>   节（紧随 `Mem read port` 条）⇒ ⇒ 内容**未删**，只是归位（它们是通用 `aread`/`sread`
>   与 codegen↔Simulator 语义，不是 verilator 专属）。

- **2026-10-28 通用「未驱动端口」状态型护栏的 spike 结论**（原变更归档于 `openspec/changes/archive/2026-10-28-input-port-driving-guard-2026-10/`）——
  ✅ **2026-10-28 spike 已给出结论**（`openspec/changes/archive/2026-10-28-input-port-driving-guard-2026-10/`）：**通用状态型护栏关闭**（实测：① 运行期**无法识别端口身份** —— 节点名恒为 `unnamed_input`、`source_location` 恒为 `include/core/io.h:219`、Verilog 端口名为 `dut_unnamed_input_N` ⇒ 诊断**不可行动**；② **语义判定缺承重件**：「从未被驱动」≠「应该被驱动」⇒ 需「必需端口注册表」（规范层**已明文**要求，`openspec/specs/rv32i-isa-semantics/spec.md:60-87`）⇒ 且「per-TEST-CASE」是**必需**的粒度（文件粒度会掩盖），而平规则在该粒度上**必然**误报（只跑写路径的用例**理应**不驱动读通道）⇒ **死结**；③ 驱动藏在 **29 个 helper + 186 次宏**里 ⇒ 需过程间分析）⇒ ⇒ **义务继续留在本节**（人工核对 + code review）⇒ ⇒ 替代路线**已于 2026-11-03 落地**：**事件驱动（git diff）增量检查**（实测近 100 commit 的生产代码新增 `ch_in` 分布 = **99×0 / 1×1**〔口径 B〕⇒ 典型负载 ≈ 0）与 **必需端口注册表**（D2-A，见上方两条护栏）。
- **2026-11-10 补 · 2026-11-09 订正 —— OPENSPEC WORKFLOW 的两条 dated 条目**（⚠️ 其中「`openspec/specs/` 的 capability 计数变更史」= **纯历史**，当前事实只有「51 个 capability」）——
  - ⚠️ **口径分层（★ 2026-11-10 补 · 对齐 ADR 判据面）**：**非 strict** 的 `openspec validate --specs` 作为 **ADR 判据面**的 MUST（**人工执行** · 实测 `47 passed / 0 failed`（2026-11-14 · B3 归档后）⇒ ⇒ **可满足且有判别力**）⇒ ⇒ 但 **CI 不跑** `openspec validate` ⇒ ⇒ **不在 CI 门内** ⇒ ⇒ 与下面的「archive 前的实际门」**不是同一件事**
  - **CI 校验（★ 2026-11-09 订正）**：`openspec validate --specs --strict` **当前仓级为红**（CLI **1.14.x** 新增的两条 strict 规则 ⇒ ⇒ **与本仓改动无关** ⇒ ⇒ 成因与快照见 COMMANDS 段的「openspec CLI 版本漂移」条）⇒ ⇒ **archive 前的实际门 = `scripts/verify_openspec_delta.sh`**（绿即可）⇒ ⇒ `validate --specs`（**strict**）在 **CI / archive 门内仅作参考，不作为门**（⚠️ **非 strict**
    的 `validate --specs` 作为 **ADR 判据面**的 MUST，见上一条 ⇒ ⇒ 两者**不是同一件事**） ⇒ ⇒ 证据：2026-11-09 的 P15 归档（`2026-11-09-chlib-dtor-composability-2026-11`）在仓级红的情况下**归档成功**。当前 `openspec/specs/` 已含 **51** 个 capability（含 `chlib-aggregator/` · 2 requirements · 来自 `2026-06-17-fix-include-aggregation`；**2026-11-14** B3 归档新增 `rv32i-memory-timing`（5 reqs）+ `rv32i-firmware-loading`（7 reqs）⇒ ⇒ **44 → 47**；**2026-11-16** `rv32i-privilege` ⇒ ⇒ **47 → 48**（⚠️ 原先此处写 47 ⇒ **已陈旧**，2026-11-17 订正）；**2026-11-17** `soc-rtl-product-and-tb-2026-11` 归档新增 `rtl-soc-output` ⇒ ⇒ **48 → 49**；**2026-11-18** `example-file-boundary-2026-11` 归档新增 `example-component-boundary`（3 reqs）⇒ ⇒ **49 → 50**；**2026-11-19** `rtl-verification-single-source-2026-11` 归档新增 `examples-rtl-sim-coverage`（7 reqs）⇒ ⇒ **50 → 51**）。
- **2026-11-15 · B4 · G1+G4 订正 —— RV32I ISA 覆盖边界**（⚠️ 此前写「`FENCE` 也不在任何 capability 内」= **已过时**）——
  ⚠️ **2026-11-15 · B4 · G1+G4 订正**（此前写「`FENCE` 也不在任何 capability 内」= **已过时**）：
  · `FENCE` / `FENCE.I`（opcode `0x0F`）**已显式实现**（本版 = **NOP**：单核无 cache
    ⇒ 无排序语义）⇒ ⇒ 已进 capability `rv32i-isa-semantics`。
  · **非法指令**（含 `CSR`/`ECALL`/`EBREAK` 所属的 `OP_SYSTEM`）MUST **可观测**：
    `dbg_illegal_reason`（`0` 合法 / `1` **已知未实现** / `2` **未知 opcode** / `3` **保留组合**）⇒ ⇒
    进入 ID 级即**冻结**（PC 不前进 · 该指令**永不退休**）⇒ ⇒ 「跑飞」不再**静默**
    （此前未知 opcode 被**当 NOP 逐条退休**）。
    ⚠️ **2026-11-16 订正（纯事实 · 无决策变更）**：本条原写「**未知 opcode**」+ **3 态**（缺 `3`）
    ⇒ ⇒ `0e44c0a`（4b · `funct3`/`funct7` 保留组合检测）起 `illegal_reason` 为 **4 态**
    （`3` = **保留组合**）⇒ ⇒ 故标题由「未知 opcode」扩为「**非法指令**」（`3` 态不是「未知 opcode」）
    ⇒ ⇒ 权威载体 = capability `rv32i-isa-semantics` 的「4 态 + 优先级」条款（含 `1` > `3` > `2` > `0`）
    · 实现 = `include/cpu/pipeline/rv32i_decoder.h:217-220`
- **2026-11-16 订正（纯事实 · 无决策变更）—— 「非法指令」4 态**（本条原写「**未知 opcode**」+ **3 态**（缺 `3`）⇒ ⇒ `0e44c0a`（4b · `funct3`/`funct7` 保留组合检测）起 `illegal_reason` 为 **4 态**（`3` = **保留组合**）⇒ ⇒ 故标题由「未知 opcode」扩为「**非法指令**」（`3` 态不是「未知 opcode」））⇒ ⇒ 权威载体 = capability `rv32i-isa-semantics` 的「4 态 + 优先级」条款（含 `1` > `3` > `2` > `0`）· 实现 = `include/cpu/pipeline/rv32i_decoder.h:217-220` —— 上面的 2026-11-15 条目里已含本条**逐字**原文（故此处不重复）。
- **2026-11-12 dated 前向注记（ADR-069）—— load-use 停顿拍数**——
  ⇒ ⇒ ⚠️ **2026-11-12 dated 前向注记（ADR-069）**：**「3 拍」在 B3 实施前仍属实**
  ⇒ ⇒ 但**「零改动」已前向为假** —— `docs/adr/ADR-069-mem-data-alignment.md`（**Accepted · 2026-11-12**
  · 决策 = **A0**）把 **load-use 停顿修订为 4 拍**（`EX→WB` 级数 2→3 **推导**出来的结果值）
  ⇒ ⇒ **B3 实施后 MUST 改本行为 4** ⇒ ⇒ ⚠️ **在 B3 实施前禁改**（那是**未验证的值**）
  ⇒ ⇒ 依据：`docs/adr/ADR-047-rv32i-data-forwarding.md` **§5.5**（dated addendum）。
  ⚠️ **本条已于 2026-11-13/14 失效**：B3 批（T1/T3）已实施 ⇒ ⇒ 停顿链已由 2 级加到 3 级 ⇒ ⇒ 根 `AGENTS.md` 的「3 拍」陈述**已陈旧** ⇒ ⇒ 本批已把根文件里的数字**删除**（只留 capability 指针）。
- **2026-11-09（phase-6 P9）—— cache wrapper 的死数据 / 死配置面删除**——
  ⚠️ **2026-11-09（phase-6 **P9**）**：① ② 两项的**死数据 / 死配置面已删除**
  （`WriteBufferEntry` / `WriteBufferConfig` / `PrefetchConfig` / 三个 `prefetch_*` 缓冲
  ⇒ 零消费者 ⇒ Zero-Debt；删除走 **P14 登记**）⇒ ⇒ **真 FIFO 写缓冲 / 真预取 = 独立立项**；
  ③ 新增**契约**「调用方 MUST 在 `miss` 期间保持 `addr` 不变」（否则 AXI 请求跟**新地址**
  发出 ⇒ 取回的是**新块**数据）⇒ ⇒ 载体 = capability `cpu-cache-subsystem` 的
  「`miss` 期间的地址稳定性」Requirement ⇒ ⇒ 判别力 = 新增的**错位探针**用例。
- **2026-11-13 · ADR-035 v2.2 R9 · phase-6 P8 —— 运行期 A/B（interpreter vs JIT）双跑校验移除 + 订正**——
  - **运行期 A/B（interpreter vs JIT）双跑校验已移除**（2026-11-13 · ADR-035 v2.2 **R9** · phase-6 **P8**）：
    `Simulator::set_ab_verification()` / `is_ab_verification()` / `ab_verification_` 是**从未做过比对**的
    no-op（开启后每 `tick()` 只打一条 `CHWARN`，**不改变任何行为**）⇒ ⇒ 已按 Zero-Debt **整体删除**
    （含那段 WARN 与两个只为它存在的局部量）⇒ ⇒ **残余风险** = 运行期**无**双跑校验
    ⇒ ⇒ 缓解 = **golden 测试**（`tests/jit/test_jit_golden.cpp` · 以**手推期望值**逐值断言）+ JIT 默认 ON
    ⇒ ⇒ ⚠️ **订正**：「`CH_JIT_ENABLE=OFF` 时该符号不存在」是**事实错误** —— `__has_include` 对**源树物理头**
    恒真 ⇒ ⇒ 该 API 在**两种构建中都存在**，删除因此也是**无条件**的（两种构建各自编译通过已验证）。
- **2026-10-19 cache-complete-rewrite —— `*_cache_complete.h` 兼容 shim**（原「dead-on-arrival」已修复）——
  - **`*_cache_complete.h` 是兼容 shim** (2026-10-19 cache-complete-rewrite 完成, ADR-041). 原"dead-on-arrival"已修复 (commit 91a0833 ch_mem-based rewrite + 1221819 test coverage + ADR-041 Sync/Async variant split). `ICacheComplete` / `DCacheComplete` 现在是 `using ICacheComplete = ICacheSync;` 别名, 指向 **1-cycle sread 版本** (`include/cpu/cache/{i,d}_cache_sync.h`). 0-cycle TCM-style 用户可用 `include/cpu/cache/{i,d}_cache_async.h`. 见 `include/cpu/AGENTS.md` STRUCTURE 表.
- **Cache 变体条目的历史片段**（2026-10-24 C2 从 `examples/riscv-mini/src/` 提升到此，ADR-046 D3 #9/#10 · 2026-10-20 `fix-riscv-mini-cache-prefetch-sigsegv` 修复 ch_reg array → ch_mem + ch_module 替换 `Component ctor + parent`, instantiation 0 SIGSEGV · stub 头文件于 2026-10-20 物理删除，change `cache-stub-physical-removal-2026-10`）—— ⇒ ⇒ **当前态**（留在根 `AGENTS.md`）：`*_complete.h` 是兼容 shim 别名指向 `*_sync.h`；新代码用 `_sync` / `_async` 变体直接引用；stub 已物理删除且**没有**替代的 BYPASS 模式。
- **CI 锚点的批次变更史**（锚点行的**当前值**留在根 `AGENTS.md`；此处是**历史**）——
     ⚠️ **B1 批（N1 + P1 + C4/C3 manifest + C6 产物卫生）** —— `test_port_name_named_ctor`
     + `test_port_name_parity` + `test_rtl_manifest` + `test_rtl_emit_hygiene` 四个新增
     ⇒ ⇒ 由 **257** 增至 **261**（+4）⇒ ⇒ 判别力实测（逐条）：让具名构造**忽略显式名**
     （节点创建回落 `unnamed_input`）⇒ ⇒ **3 个用例转红**；P1 三条 `Ratchet*` 各有正向变异
     （① 改匿名 / ② 空名 fallback 保空 / ③ counter 恒 0）⇒ ⇒ **三条各自转红**；
     `test_rtl_manifest` 的 `driven`（节点级）vs `effective`（功能级）**两字段分别验**
     ⇒ ⇒ ⚠️ 实测踩坑：`get_users()` 判「被消费」⇒ ⇒ **恒 true** ⇒ 零信息量。
     ⚠️ **B2 批 E2（TB 骨架）**：`test_rtl_tb_stub` 新增 ⇒ ⇒ **262**（+1）。
     ⚠️ **B1 批 C5（产物护栏）**：`test_rtl_emit_contract` 新增 ⇒ ⇒ **263**（+1）
     （5 个 TEST_CASE · 见 `tests/test_rtl_emit_contract.cpp`）。
     本次同步由 `scripts/update_test_count_anchors.sh` 完成（E8）。
  ⚠️ **VERILATOR_E2E_TOTAL 的锚点由来**：⚠️ 2026-10-28 之前**没有**这个锚点 ⇒ `37` 这个数只出现在**历史** NOTES 条目里（记录当时的真值 ⇒ **不可**改）⇒ 本锚点是**新增**的。
  ⚠️ **2026-11-11 · B0 批（`rv32i-dead-component-consolidation` C5+C6 同批退役）**：`test_hazard_complete_dual` 退役 ⇒ ⇒ **76**（−1）⇒ ⇒ **这是显式批准的缩面**（`riscv::HazardUnitComplete` 无交付路径消费者 + 独有语义为空集 ⇒ ⇒ 组件随之退役）。
  ⚠️ **2026-11-11 · B0 批（C5+C6 同批退役）**：`test_hazard_complete_dual.cpp` 整文件退役 ⇒ ⇒ **65**（−1）⇒ ⇒ **这是显式批准的缩面**（用户 2026-11-11 批准）。
  ⚠️ **2026-11-11 · B0 批（C5+C6 同批退役）**：−6（`ForwardingUnit` ×3 + `HazardDetectionUnit` ×2 + `HazardUnitComplete` ×1）⇒ ⇒ **这是显式批准的缩面**（用户 2026-11-11 批准 · metis finding 9 要求登记）。
- **§NOTES「Test counts」表的旧值**（⚠️ 与上方 CI 锚点**重复** ⇒ 两份真值必然漂 ⇒ 本批已删表中的重复行）——
  | 指标 | 旧值 | 现值 |
  |------|----:|-----:|
  | CTest 条目总数 | 269 | 269（= 锚点） |
  | `verilator_e2e` 标签数 | 77 | 77（= 锚点） |
  | 双后端 parity 源文件数 | 66 | **65**（= 锚点） |
  | 双后端 parity macro 调用数 | 290 | **285**（= 锚点） |
  | `tests/chlib/test_*.cpp` | 52 | **51** |
  | examples 的 main() 程序 | 32（28 跟踪 + 4 未跟踪） | **42**（全部已跟踪） |
  ⚠️ 锚点 `DUAL_BACKEND_PARITY_TOTAL` 的注释里原写「⇒ 现值 **33**」= **陈旧**（与同一锚点的值 65 矛盾）⇒ 本批已删。


## 2026-10

- **2026-10-31 `chlib::stream_fifo` 的读使能外部化 —— ADR-054 形态 E 落地 + 2 个 disabled sample 归位（`chlib-stream-ready-ownership-2026-10`）** → **新 capability** `chlib-stream-ready-ownership`（**ADDED ×5** ⇒ 归档**禁** `--skip-specs`）⇒ ⇒ 归档于 `openspec/changes/archive/2026-10-31-chlib-stream-ready-ownership-2026-10/`。
  ⚠️ **起因**：`stream_fifo` 的读使能**硬编码**为 `true` ⇒ ⇒ 消费端恒就绪 ⇒ ⇒ FIFO 永远在排空 ⇒ ⇒ **`full` 不可达** ⇒ ⇒ 「FIFO 满 ⇒ 上游暂停」**不可演示** ⇒ ⇒ 且**违反**已签批 ADR-045:160 ⇒ ⇒ 2 个 disabled sample 的**全部价值**依赖它 ⇒ ⇒ 而该组件此前**零行为覆盖**（只做 width 结构断言）⇒ ⇒ 长期「假绿」。
  ⚠️ **形态的裁决链**（4 轮实施 + 1 轮误判）：形态 **B**（延迟构造）被**实施期证伪**（框架对「读未驱动字段」返回 **0** 不报错 ⇒ ⇒ 存量调用点**静默退化** ⇒ ⇒ 「响亮失败」**在框架层不可实现** ⇒ ⇒ 「读未驱动字段诊断」**独立立项**）⇒ ⇒ 改裁**形态 E**（默认值 + 可覆盖）⇒ ⇒ ⚠️ **形态 E 的「零回归」承诺直到第 4 次尝试才达成** —— 而**第 4 次其实已经成功** ⇒ ⇒ 🔴 **元教训（本仓第 N+1 次）**：**「探针输出」的解读本身**也必须被独立复核 ⇒ ⇒ 「队首**不动**」恰恰是**反压生效**的证据（**不是**失效的证据）⇒ ⇒ ⇒ **判别性探针 MUST 输出显式 PASS/FAIL 判定**（而非把期望值塞进 printf 的括号里让人肉眼比对）⇒ ⇒ ⇒ 事后改用显式判定版 ⇒ ⇒ **一击定案**。
  ✅ **两条实施期实测确认的承重约束**（**ADR-054 已原地补入**）：① **默认驱动的源 MUST 活得比结果对象久** ⇒ ⇒ 落地形态 = **结果对象持有源节点**（`StreamFifoResult::default_ready_source`）⇒ ⇒ MUST NOT 用**临时**字面量（⇒ ⇒ 驱动未建立 ⇒ ⇒ `sync_fifo` 拿到**无效操作数** ⇒ ⇒ 💥 SIGSEGV）⇒ ⇒ 且目标 MUST 是**非 literal** 节点 ⇒ ⇒ **MUST 用 `<<=`**（MUST NOT `operator=` —— 重绑定会把字段换成 literal 节点 ⇒ ⇒ 而 **literal 节点不可被 `set_src`** ⇒ ⇒ 覆盖**无效**）⇒ ⇒ **两约束缺一不可**；② **写使能 MUST 只用 `input_stream.valid`** ⇒ ⇒ MUST NOT 与 `in.ready` 合取（⇒ ⇒ **先读后写** ⇒ ⇒ `in.ready` 是空 proxy ⇒ ⇒ 报 "Invalid operands" ⇒ ⇒ **组合子完全不可用** ⇒ ⇒ 实测**承重**）。
  ✅ **行为证据**（`stream_fifo` 此前**零行为覆盖** ⇒ ⇒ 本次 MUST 有）：`tests/chlib/test_stream.cpp` 新增 **3** 个用例（反压阻止推进 28 断言 · 未接背压⇒**逐位旧语义** 9 断言 · 多驱动⇒**抛异常** 1 断言）⇒ ⇒ **94/12 → 132/15**；`tests/test_stream_builder.cpp` 新增「`queue<>()` 的反压**传过 builder 链**」（6 断言）⇒ ⇒ **4 → 5 用例 / 10 断言**。
  ✅ **变异 5/5 全被抓**（每条**先确认编译成功**）：M1 读使能改引用**局部常量节点** · M2'' 字段连接 `<<=`→`operator=` · M3 删**多驱动守卫** · M4 写使能改回 `valid & ready`（⇒ ⇒ **SIGSEGV**）· M5 `stream_handshake_example` 的读使能**漏掉忙门控**（⇒ ⇒ **丢数据**被抓住）。
  ✅ **新护栏** `scripts/verify_stream_ready_ownership.sh` + `scripts/lib/stream_ready_ownership.py`（CI **2 处**挂载）：R0 fail-closed · R1 **效果判据**（运行期：反压能阻止推进）· R2~R6 静态判据（**剥注释**后匹配 ⇒ ⇒ 复用 `scripts/lib/fsm_wiring.py` 的剥离器 ⇒ ⇒ 与 FSM 护栏口径**不漂移**）· R6 调用点判据（**豁免非静默** ⇒ `::notice` 点名 **8** 处）⇒ ⇒ `--self-test` 用 **4 种原地投毒**验证判别力。
  ⚠️⚠️ **护栏自身踩的两个坑**（本仓「护栏自身有盲区」病症的新实例）：① **shell 双引号里的反引号**被当**命令替换** ⇒ ⇒ 护栏消息被**静默吞掉** ⇒ ⇒ 消息 MUST NOT 含反引号；② 🔴 **还原源码 ≠ 复原**（**二进制也是状态**）—— 原地投毒的还原用 `shutil.copy2` ⇒ ⇒ **保留 mtime** ⇒ ⇒ `make` 判定「已是最新」⇒ ⇒ **不重新编译** ⇒ ⇒ **跑的仍是被投毒的二进制** ⇒ ⇒ 报「还原写坏了文件」的**假失败**，且**下一轮** R1 也**假红** ⇒ ⇒ 修法：**还原 MUST 用 `copyfile`**（刷新 mtime ⇒ 强制重建）**且** R1 MUST **先重建再跑** ⇒ ⇒ 彻底消灭「stale binary」这一整类假结果。
  ✅ **2 个 disabled sample 归位**（**重写** —— 旧版同时踩了 5 个坑：旧 `stream_fifo` 签名 · `Stream<T>` · `get_default_clk/rst` 改名 · `ch_reg` 的 `->clk/->rst` 已移除 · ⚠️ **`bundle-as-IO` 违反仓库约定** ⇒ ⇒ 改用**独立端口** + 加**自检断言**（samples 护栏**只查退出码** ⇒ ⇒ 退化而 `return 0` 会被判 PASS ⇒ ⇒ 这正是长期「假绿」的机制））：`stream_component_example` 演示「**FIFO 满 ⇒ 上游暂停**」· `stream_handshake_example` 演示「**有效消费端 ready**」（FIFO 的读使能 MUST 用 `out_ready & !busy` ⇒ ⇒ 否则**丢数据且无报错**）⇒ ⇒ samples **37 → 39** / 禁用 **3 → 1** ⇒ ⇒ **39/39** 全绿。
  ✅ **验收**：`ctest -LE perf` **194/194** · `run_all_samples.sh` **39/39** · `run_all_ported_tests.sh` **28/28** · **全部护栏 + 全部 `--self-test`** exit 0 · `openspec validate chlib-stream-ready-ownership --type spec --strict` **valid** ⇒ ⇒ ⚠️ `openspec validate --specs --strict` 的 **21** 个失败是 **CLI 1.14.3 版本漂移**（仓库钉 **1.4.1**）⇒ ⇒ **纯净 HEAD 同样 21 个失败** ⇒ ⇒ **本次零新增失败**。
  ✅ **计数**：`CTEST_TOTAL` **205** 不变（用例进**既有** target）· `VERILATOR_E2E_TOTAL` **38** 不变（⚠️ **双后端 parity 本次【不】纳入** ⇒ ⇒ 避免一次动 3 个锚点）· `DUAL_BACKEND_PARITY_TOTAL` **29** / `PAIRS` **184** 不变 · non-perf **194** 不变 · `EXAMPLES_TEST_SOURCES` **17** 不变。
  ⚠️ **登记为已知缺口**（**独立立项**）：① **builder 链的上游侧反压** —— `StreamBuilder::queue<>()` 把 FIFO 的 `push_stream.ready`（= `!full`）**丢弃**了 ⇒ ⇒ 链上游收不到「FIFO 满了」（本 change 只打通**消费端 → 读使能**这条方向）；② **demux / arbiter 的 ready 所有权**（T3-b）；③ **`fwft_fifo` 重写/改名**（ADR-045:148）。


- **2026-10-28 perf baseline 重采集（`perf-baseline-refresh-2026-10`）** → **重采集** `tests/benchmark/perf_baseline.json`（`git_sha` = **0758fa0**；3 个样本的**起始**时刻 2026-10-28T08:06:17Z / 08:27:38Z / 08:44:39Z UTC）⇒ 起因：`perf_regression` 长期**假红**（2026-10-28 实测 `TC-08|regs=1000|verilator` 比值 **1.403** > 阈 1.3 ⇒ 噪声淹没真回归）。
  ⚠️ **实施期发现：同一 capability 内两条 Requirement 互相矛盾**（⇒ 初稿「无 spec 变更 ⇒ `--skip-specs`」的前提**不成立**）：`perf-test-isolation` 的 ① TC-09 条款要求 baseline 与 current **两侧皆 `median_us=0`**，而 ②「perf baseline 重生成 MUST 守恒」要求 TC-09 锚点 **MUST 仍 `> 0`** ⇒ 而仓内**已提交**的 baseline 里那 6 个 TC-09 锚点正是 `PASS` 且 `> 0` ⇒ **互斥**；且 ② 是**可执行**的（护栏 C2 对「锚点降级为 0」**fail-closed**）⇒ **裁决**：以 ② 为准（锚点保留是**安全方向**：宁可误报不可漏报），把 ① 改写为 **Shape A（锚点保留 + current 为 0 ⇒ 比值 0 ⇒ 无假阳性）/ Shape B（两侧皆 0 ⇒ 比较被跳过）** 都合法 ⇒ **MODIFIED ×1** ⇒ 归档**未**用 `--skip-specs`。
  ⚠️ **采样方法学（本次新增，且**推翻**了两个先入为主的推断）**：① 「单次采样不可信」——本机同一二进制的 run 间**双模**：TC-11 regs=10 在一次运行里 ~54 ms、另一次 ~94–103 ms（**1.87×**）⇒ 故采 **3 次**、取**逐行中位数**（不是 min/max ⇒ **不挑样本**；中位数落在**多数模**⇒ 两种模相对基线的比值都 < 阈值 ⇒ 闸门不抖）；② 「独立跑 `perf_tests --tc=11` 与 `--all` 测的不是一个东西」⇒ **被第三个 `--all` 样本证伪**（它同样测到 53.5 ms ⇒ 只是恰好落在另一个模 ⇒ **命令不是判别因子**）⇒ 但仍**全部**用 CI 的同一条 ctest 条目采集（`perf_tests --all`，旗标与 CI 一致）⇒ 无需任何路径等价的推断。
  ⚠️ **抖动行（离散度 > 阈值）= 2 行，但**仍会报假回归的只有 1 行**：「离散度」（max/min）与「仍会假回归」（max/中位数 vs 阈值）是**两个不同**的问题 —— 只有**高于**基线的采样才触发门禁：`TC-08|regs=100|verilator` 的中位数落在**快模** ⇒ 慢模的最坏比值 **1.631×** > 阈 1.3× ⇒ **仍会假回归**；`TC-11|regs=10|jit` 的中位数落在**慢模** ⇒ 快模比值 **0.546×**（< 1）⇒ **不会**假回归。⚠️ 前者属**既有**性质（阈值表 `kBackendThresholds` 假定「verilator 噪声 ≈ JIT 噪声」，**实测不成立**；且该行在新旧 baseline 下**行为相同**：旧值 2392.3 → 新值 2413.7 = 1.009×）⇒ **改阈值是本 change 的 Non-Goal** ⇒ 已在 baseline 的 `note` 与 `tests/benchmark/CMakeLists.txt` 的 `t_meas` 注释块里**如实登记**，并已立项 `.rddf/improvements/perf-verilator-threshold-recalibration-2026-10.md`。
  **变松披露（护栏 C3 强制）**：仅 **1 行**超阈 —— `TC-11|regs=10|jit` 旧 49654.4 → 新 99906.5（**2.012×** > 阈 1.6×）⇒ 该行的检出下限由 1.6× 抬到 **2.01×** ⇒ 已在 `note` 的披露表逐行点名（old/new/ratio 数值与实际一致）。
  **为什么不是代码回归（四条实测证据）**：① perf 编译闭包**零**依赖 `include/cpu/**`（`.d` 零命中，整个 `cpphdl` 库同样零命中）⇒ 2026-10-25..28 的全部 RV32I/cache 改动**不在** perf 二进制里；② 闭包内自 `7c5038e` 以来只改过 `src/jit/jit_compiler.cpp` 与 `src/simulator.cpp`，且**两处都是错误路径归因**（写 `last_error_msg_` + 改 `CHINFO` 文案）⇒ **零热路径**；③ 采集窗口**独占且空闲**（无并发 ctest/build；cgroup `cfs_quota_us=-1` 且 `nr_throttled=0`；`steal=0.00%`）；④ 三次采样的**代码逐字节相同** ⇒ 样本间差异**按构造**就是测量噪声。
  **TC-09 的 6 个锚点**：本次仍 SKIPPED（`subprocess_runner.h` 的 180 s 超时对 `ch_uint<32>` 算术链仍不够）⇒ **逐字恢复**（`note_restored`，取值与旧 baseline 完全相同 ⇒ 护栏 C2 断言）⇒ 记录的是 2026-10-16 机器状态 ⇒ 机器变慢时**偏严**（安全方向）。
  **计数不变**：`CTEST_TOTAL` **202** / `EXAMPLES_TEST_SOURCES` **17** / `verilator_e2e` **38** / non-perf **191**（本 change 只动数据文件 + 一处契约 + 注释）。


- **2026-10-30 删除无约束的 `get_lnode` 入口 —— 消除 SFINAE 毒化与「报错指向框架内部」（`get-lnode-entry-set-2026-10`，ADR-053）** → `include/core/bundle/bundle_base.h:551-553` 的**无约束** `get_lnode(const Derived &)` 与 `include/core/lnode.h:42-46` 的受约束版**签名完全相同** ⇒ ⇒ 它**可证**「对有 `impl()` 者**死**（C++20「约束更严者胜」偏序 ⇒ 受约束版恒胜）、对无 `impl()` 者**有害**」⇒ ⇒ **两条独立证据**：① **报错指向框架内部**（`samples/if_demo.cpp` 实测 `bundle_base.h:552: 'multi_if<ch_uint<9>>' has no member named 'impl'` ⇒ 用户误判为框架 bug）② **SFINAE 毒化**（返回类型**显式** ⇒ `requires { get_lnode(x); }` **不实例化函数体** ⇒ 对无 `impl()` 类型返回 **true** ⇒ 能力探测**假阳性**）⇒ ⇒ **决策**：物理删除 ⇒ **通用**入口 = 1，MUST NOT 有无约束的**通用**入口 ⇒ ⇒ 顺带 Zero-Debt 删掉 `get_lnode_noport`（**零消费者** + **名字说谎**：它的约束 `requires { t.impl(); }` **并不排除 port**）+ `lnode.h` 的注释死块。
  ⚠️ **实施期实测订正**（**决策未变**）：① 「入口集合 = **2**」**不准确** ⇒ 实测活声明是 **3** 个（`include/core/uint.h:197-200` 还有 `get_lnode(const ch_uint<N> &)` ⇒ 含 `uint.h:186` 的 friend 声明）⇒ ⇒ 且它**实测生效**（把返回类型改成 `lnode<int>` 后 `get_lnode(ch_uint<8>)` 选中的是它 ⇒ 「更特化」胜过「更受约束」）⇒ ⇒ 但它**不**违反契约（形参是**具体类型** ⇒ 只匹配 `ch_uint` ⇒ **不**产生假阳性探测 ⇒ **合法**）⇒ ⇒ 契约精确化为「**通用**入口 = 1」+「MUST NOT 有无约束的**通用**入口」② 🔴 **「只靠编译期判据」会漏报** —— 恢复那个无约束重载后，fixture 里的 `static_assert` **仍全绿**（它**只能看到 fixture 自己 include 的**那些头文件 ⇒ 缺陷真正的所在地 `bundle_base.h` **不在可见集内**）⇒ ⇒ 契约必须**两层**（编译期 + **源码级扫描** `scripts/lib/get_lnode_entry_set.py`，覆盖 `include/**` + `src/**` 的**全部**声明点）⇒ ⇒ 这是本仓「**护栏自身有盲区**」病症的一个**新实例**。
  ⚠️ MUST NOT 用 `= delete` 兜底 —— 实测 **GCC / Clang 均为硬错误**（`use of deleted function` / `call to deleted function`）⇒ 把「静默假阳性」换成「探测直接编译不过」⇒ **更坏**；也 MUST NOT 用函数体 `static_assert` 陷阱（体不实例化 ⇒ **真正**的重新毒化）。
  ✅ **变异 2/2**（M1 恢复无约束重载 ⇒ 源码级扫描转红；M2 去掉受约束入口的 `requires` ⇒ R1 + R4 双层转红）· **验收**：`ctest -LE perf` **193/193** · samples **36/36** · examples **28/28** · 护栏全 exit 0。
  ✅ **已归档**（2026-10-30，`openspec/changes/archive/2026-10-30-get-lnode-entry-set-2026-10/`，实现 commit `8a0db15`）⇒ **新建** capability `core-lnode-entry-set`（ADDED ×1，归档**未**用 `--skip-specs`）⇒ ⇒ 归档后已**补写**其 `## Purpose`（⚠️ archive **不合并** delta 的 `## Purpose` ⇒ 必须手写）。


- **2026-10-30 `multi_if` 的两条「可赋值性 / 可接受性」修复（E1 + E3）—— `core/` **零改动**（`multi-if-output-assignability-2026-10`）** → **E1**：`multi_if` **不能**直接赋给 `ch_out` ⇒ ⇒ **编译不过**（`include/core/io.h:115: error: no matching function for call to 'get_lnode(const chlib::multi_if<ch::core::ch_uint<9> >&)'`）⇒ ⇒ 而 `select` 对同类操作数**可用** ⇒ ⇒ 框架内不一致。**E3**：`if_then` 的条件**不能**是 `ch_in<ch_bool>` 端口 ⇒ ⇒ **编译不过** ⇒ ⇒ 而 `_if`（语句块形式）对端口**可用** ⇒ ⇒ 框架内不一致。⇒ ⇒ 两条限制此前**已被写进 capability**（「权威表面」Requirement 的两个 Scenario 明确写「MUST 编译不过」）⇒ ⇒ 它们是**已登记的限制**，本次**修掉** ⇒ ⇒ 那两个 Scenario MUST **原地订正**。
  ✅ **E1 的修法与关键机制（ADL）**：`core/io.h:112-115` 的 `get_lnode(value)` 是**非限定**调用 ⇒ ⇒ 候选集 = 「定义点普通查找」+「**实例化点 ADL**」⇒ ⇒ `multi_if` 在 `chlib` ⇒ ⇒ **ADL 会找到 `chlib::get_lnode`** ⇒ ⇒ **`core/` 零改动**。⚠️ **踩过的坑**：把 `get_lnode(multi_if)` 写进 `namespace ch::core` ⇒ ⇒ **ADL 找不到**（关联命名空间是 `chlib`）⇒ ⇒ 修复**失效** ⇒ ⇒ 必须写在 **`namespace chlib`** 内；而 `ch_width_impl` 的特化**必须**写在 **`namespace ch::core`** ⇒ ⇒ 两者命名空间不同 ⇒ ⇒ 都放在 `if.h` **末尾**（`} // namespace chlib` **之后**）⇒ ⇒ 两个独立 namespace 块。⚠️ 形参 MUST 是**具体类型**（`const multi_if<T> &`）⇒ ⇒ 它是**类型专用**入口 ⇒ ⇒ **不**违反 ADR-053（「MUST NOT 有**无约束的通用**入口」）⇒ ⇒ ADR-053 的源码级扫描器**不**会报它。⚠️ 需要 `ch_width_impl<::chlib::multi_if<T>>` 特化（`lnode<T>` 的 `ch_width_impl` 用 `ch_width_v<T>`）⇒ ⇒ 结果宽度 = `ch_width_v<T>`。
  ✅ **E3 的修法**：条件形参 `const ch_bool &` ⇒ `const C &condition` + 经 **`to_operand`** 归一化（`ch_bool cond(to_operand(condition).impl());`）⇒ ⇒ 端口 / 硬件类型 / 表达式**都**可用 ⇒ ⇒ 与 `_if` 的**可表达性对齐**。⚠️ 归一化**不新建节点**（`to_operand` 对硬件类型走 `get_lnode`）⇒ ⇒ 零额外节点 ⇒ ⇒ 既有行为**逐位不变**。⚠️ **实测**：顶层 `ch_in<ch_bool>` 在 `describe()` 内作条件**可用**。
  ✅ **两层判据**：**编译期**（`tests/fixtures/multi_if_output/` 的 `pos_output_assignability.cpp` 覆盖 4 种组合「显式/推导 `T` × 端口/硬件条件」· `neg_control.cpp` 作对照）+ **运行期**（`tests/chlib/test_multi_if_acceptance.cpp` 新增 1 个 DUT 与 1 个用例：**直接赋 `ch_out`** 与「**先转 `ch_uint` 再赋**」**逐位等价** + 零扩展金标 `0x0A5` / `0x00F`）。**新护栏** `scripts/verify_multi_if_output_assignability.sh`（R0 fixture 存在性 · R1 接受面 · R2 判别力 · R3 源码级）+ CI 两处。
  ⚠️⚠️ **R1 与 R3 不可互相替代（实测）**：把 fixture 里的「直接赋 `ch_out`」改成「先转 `ch_uint` 再赋」⇒ ⇒ **编译仍通过** ⇒ ⇒ R1 **抓不到** ⇒ ⇒ 必须靠 R3 ⇒ ⇒ `--self-test` 就用这个投毒证明「R1 只能证明『能编译』⇒ R3 是必需的」。
  ⚠️⚠️ **Scenario 的标题也 MUST NOT 改**（实测）：OpenSpec CLI 按**标题**匹配 Scenario ⇒ ⇒ 改 E3 的标题（「不能是」→「MAY 是」）⇒ ⇒ 被判定为「**丢弃旧 Scenario + 新增一个**」⇒ ⇒ **拒绝归档**（`omits scenario(s) the current spec still has`）⇒ ⇒ ⇒ 只能**原地订正内容** + 在正文里标注「⚠️ 本 Scenario 的标题已过时」⇒ ⇒ 与 ADR-052 处理 E2 假 `THEN` 的做法**一致**。
  ✅ **变异 2/2 全被抓**：M1 删掉 `get_lnode(multi_if)` ⇒ 护栏 **R1 + R3 转红** · M2 条件改回 `const ch_bool &` ⇒ 护栏 **R1 + R3 转红**。⚠️ 两条的**预期结果都是编译失败** ⇒ ⇒ 「先确认编译成功」这条纪律**不适用**于**编译期**判据 ⇒ 如实登记。
  ✅ **验收**：`ctest -LE perf` **194/194** · `run_all_samples.sh` **36/36** · `run_all_ported_tests.sh` **28/28** · 全部护栏（含 `--self-test`）exit 0 · **计数锚点不变**（用例进**既有** target ⇒ `CTEST_TOTAL` **205** / `EXAMPLES_TEST_SOURCES` **17** / `verilator_e2e` **38** / non-perf **194**）。


- **2026-10-30 `conditional_assign` 接受**裸 literal** —— 连框架**自己的头注释示例**都编译不过（`conditional-assignment-literal-2026-10`）** → `include/chlib/if_stmt.h` 的头注释写着 `conditional_assign(count).next() = 0_d;` ⇒ ⇒ **实测：照抄就编译失败**（`include/core/io.h:455: error: no matching function for call to 'get_lnode(const ch::core::ch_literal_impl<170, 8>&)'`）⇒ ⇒ **框架内的真实影响**：`tests/chlib/test_if_stmt.cpp` 的**全部**既有 DUT 都写 `ch_uint<8>(7_d)`（**显式包裹**）⇒ ⇒ 那正是**绕过**缺陷的写法 ⇒ ⇒ 缺陷**从未被触发** ⇒ ⇒ 只有照抄文档示例的人会撞上。
  ⚠️ **根因**：`conditional_assignment::assign()` 的 else 分支（**块外直写**）写 `(*out_) <<= value;` ⇒ 它走 `operator<<=` ⇒ 用 `get_lnode(driver)` ⇒ ⚠️ `ch_literal_impl` **不是** `HardwareType`（它**无** `impl()`）⇒ ⇒ **没有** `get_lnode` 重载 ⇒ ⇒ literal **编译不过**。
  ⚠️⚠️ **放大机制**：`if` / `else` **两个分支都是模板代码** ⇒ ⇒ **两条路都会被实例化** ⇒ ⇒ 即使运行期 `reg_` 非空（走不到 else）⇒ ⇒ else 那行**仍会编译** ⇒ ⇒ 一旦有 literal 实参 ⇒ ⇒ **整个调用点编译失败** ⇒ ⇒ **「能不能编译」与「走哪条分支」无关**。
  ✅ **修复**（**1 行** + 注释，**零** `core/` 改动）：else 分支经 **`to_operand`** 归一化（它对 hardware / port / **literal** / 算术**四类**都有分支）⇒ ⇒ 全部可用。⚠️ **为什么不用「给 `ch_literal_impl` 加 `get_lnode` 重载」**：那会给框架**新增**一条「literal → lnode」路径 ⇒ ⇒ 与 `to_operand` 的既有路径**可能分叉**（宽度、节点构造方式都不同）⇒ ⇒ 归一化到 `to_operand` 更安全。
  ✅ **两层判据**：**编译期**（`tests/fixtures/conditional_assign_literal/` 的 `pos_literal.cpp` 覆盖 4 种组合「寄存器/输出端口 × 块内/块外」· `neg_control.cpp` 作对照）+ **运行期**（`tests/chlib/test_if_stmt.cpp` 新增 2 个 DUT 与 2 个用例：裸 literal 的条件赋值语义（真/假两路）· 块外裸 literal 的直写语义）。**新护栏** `scripts/verify_conditional_assign_integrity.sh`（R0 fixture 存在性 · R1 接受面 · R2 判别力 · R3 两条路径都归一化）+ CI 两处。
  ⚠️⚠️ **护栏自身也踩了一个盲区（已修）**：初版**没有**「fixture 必须存在」的检查 ⇒ ⇒ fixture **文件不存在**时编译器报「No such file」⇒ ⇒ 被 R1 误判为「编译失败」（**假绿**）⇒ ⇒ 且 R2 也判「对照正确」⇒ ⇒ **两条判据同时假绿** ⇒ ⇒ 已加 **R0（fail-closed）**。⇒ 这是本仓「**护栏自身有盲区**」病症的**又一实例**（前例：只查标签数看不见文件数缩面 · 只查 include 到的头文件看不见没 include 的 · fixture 缺失被当成「编译失败」）。
  ✅ **变异 3/3 全被抓**：M1 撤掉归一化 ⇒ 护栏 R1+R3 转红（⚠️ 预期结果就是**编译失败** ⇒ 「先确认编译成功」这条纪律**不适用**于**编译期**判据 ⇒ 如实登记）· M2 吞掉块外直写 ⇒ **编译成功**且运行期用例转红（`0x5A` ⇒ `0`）· M3 删 fixture ⇒ R0 转红。
  ✅ **验收**：`ctest -LE perf` **194/194** · `run_all_samples.sh` **36/36** · `run_all_ported_tests.sh` **28/28** · 全部护栏（含 `--self-test`）exit 0 · **计数锚点不变**（用例进**既有** target ⇒ `CTEST_TOTAL` **205** / `EXAMPLES_TEST_SOURCES` **17** / `verilator_e2e` **38** / non-perf **194**）。
  ⚠️ **N7（块外裸直写会覆盖条件合成）另立 change** —— 该项是**预防性**护栏（实测**零受害者**）⇒ 优先级低于本项 ⇒ ⇒ 归 `conditional-assignment-outside-block-2026-10`（**待建**）。


- **2026-10-31 `if_demo` 归位 —— 条件构造的**优先级 / 互斥**语义有了可运行的活文档** → 该 sample 此前在 `samples/disabled_samples.txt` 里登记为「编译失败：字面量宽度不匹配 + `ch_in<ch_bool>` 不能绑到 `const ch_bool&`」⇒ ⇒ **实测 5 个错误**（`priority_if_then` 已删 · `.else_(lambda)` 签名漂移 · `posedge` 成员已移除 · `next_type::value` 不存在 · `always_ff` 未定义）⇒ ⇒ **是重写而非改名**。
  ⚠️🔴 **比编译错误更危险的是被它掩盖的语义缺陷**：原 `_if(io().en).then([&] { reg_count->next = ...; })` 走的是**普通赋值** ⇒ ⇒ **未经** `conditional_assign` 捕获 ⇒ ⇒ 条件**不参与**（ADR-051 §1.2 ② 的双重失效形态）⇒ ⇒ 即便改到当时的 DSL，计数器也**永远在计数**（与意图相反）⇒ ⇒ 现改为 `conditional_assign(reg_count).next() = ...`。
  ⚠️ **顺带删掉两处死代码**：① `always_ff(io().clk.posedge(), ...)` —— 框架**没有** `always_ff`，且 `ch_reg` 用**隐式时钟** ⇒ ⇒ 该写法的语义「每拍保持」**本就多余**（`ch_reg` 的 `next` 默认就是保持）⇒ ⇒ 连带 `clk` 端口成为**死端口** ⇒ ⇒ 删除；② 原 `auto special_result = priority_if_then(...)` 是**未被任何输出使用**的局部变量 ⇒ ⇒ 死代码 ⇒ ⇒ 改为驱动**真实的** `ch_out` 端口并**加自检断言**。
  ⚠️ **与 `conditional_demo` 的分工**（避免两个 sample 演示同一件事）：那个演示「**语句块形式 + 嵌套**」；本个演示「**表达式形式**的**优先级 / 互斥**」+「**直接赋给 `ch_out`**」（E1）+「**端口作条件**」（E3）+「**裸 literal**」（A2-1）⇒ ⇒ 原 sample 的 ALU 部分（与 `conditional_demo` 重复）已删除。
  ✅ **自检断言 8 条**（⚠️ **这是关键**：运行护栏只查退出码 ⇒ 返回 0 会让行为退化被判 PASS ⇒ 这正是它长期「假绿」的机制 ⇒ ⇒ 断言失败 ⇒ `return 1`）⇒ 其中**两条是判别性**：「两者同时命中 ⇒ **先匹配者胜** ⇒ 0」（若链序反了 ⇒ 取 255 ⇒ 转红）·「rst=0,en=0 ⇒ 保持 0（**条件真的被求值**）」（若条件被忽略 ⇒ 每拍无条件 +1 ⇒ 读到 1 ⇒ 转红）。⚠️ **如实登记**：「两者同时命中」在真实设计中**互斥**不可能同时为真 ⇒ ⇒ 该用例验证的是「**顺序即优先级**」这条**契约本身**，不是某个真实场景。
  ✅ **归位后**：`samples/CMakeLists.txt` 的 `CH_SAMPLE_TARGETS` 加 `if_demo`（36 → **37**）⇒ ⇒ `samples/disabled_samples.txt` 移除该行（4 → **3**）+ 更新判定基准 ⇒ ⇒ **samples 护栏 37/37 PASS**（C1 归属守恒 + C2 数量守恒）⇒ ⇒ 根 `AGENTS.md` + `samples/AGENTS.md` 的「当前状态」计数**同步订正**（⚠️ **历史** NOTES 条目里的旧数字**不动** —— 它们记录的是当时的真值）。
  ✅ **验收**：`ctest -LE perf` **194/194** · samples **37/37** · examples **28/28** · 全部护栏（含 `--self-test`）exit 0 · **计数锚点不变**（`CTEST_TOTAL` **205** / `VERILATOR_E2E_TOTAL` **38** / non-perf **194** —— samples **不是** ctest target ⇒ ⇒ `CTEST_TOTAL` 不受影响）。


- **2026-10-30 `multi_if::elif` 的条件也能是端口 —— A3 的**修复不完整**被实测撞出（`multi-if-elif-port-condition-2026-10`）** → 归位 `samples/if_demo.cpp` 时**实测编译错误**：`no matching function for call to 'chlib::multi_if<ch::core::ch_uint<8> >::elif(ch::core::ch_in<ch::core::ch_bool>&, ch::core::ch_uint<8>)'` ⇒ ⇒ **根因**：`multi_if::elif` 的条件形参**仍是** `const ch_bool &` ⇒ ⇒ 而 A3（E3）只把 **`if_then` 的首分支**条件模板化 ⇒ ⇒ ⇒ 「`if_then` 的条件可以是端口、`.elif` 的不行」= **同一能力面**上的**框架内不一致**。
  ✅ **修法**：`multi_if` 的 **ctor** 与 **`elif`** 的条件形参**模板化**（`const C &condition`）+ 经 **`to_operand`** 归一化 ⇒ ⇒ 端口 / 硬件类型 / 表达式**都**可用 ⇒ ⇒ 归一化**不新建节点** ⇒ ⇒ 既有行为**逐位不变**（`ctest -LE perf` **194/194** 零回归）⇒ ⇒ ⚠️ **`if_then` 与 `multi_if` 的两次归一化是幂等的**（第二次走 `get_lnode` 取现有节点）⇒ ⇒ 零额外节点。
  ⚠️⚠️ **这暴露了 A3 的护栏盲区**（又一次「护栏自身有盲区」实例）：R3 用 **grep 找 `if_then` 的形参** ⇒ ⇒ 它**只能**看见它**知道**要看的那个符号 ⇒ ⇒ **漏了** `elif` 与 ctor ⇒ ⇒ **对策**：R3 改为**穷举**该头里**所有**接受条件的公开入口（`if_then` / `multi_if` ctor / `multi_if::elif`）⇒ ⇒ 每条都配**负向**检查（不得退回 `const ch_bool &`）⇒ ⇒ 加**原地投毒**的 self-test 钉住。
  ⚠️⚠️ **self-test 的坑（实测）**：投毒**副本**是**无效**的 —— fixture 通过 `-I include` include **仓内**的 `include/chlib/if.h` ⇒ ⇒ 投毒到临时目录的副本**根本不会被 include** ⇒ ⇒ 编译**仍成功** ⇒ ⇒ 判据**恒绿**（假绿）⇒ ⇒ MUST **原地**投毒（备份 → 改 → 编译 → **还原**）+ `trap` 保证异常路径也还原 + **还原后 MUST 再确认一次绿**（⇒ 证明还原没写坏文件）。
  ⚠️ **顺带修**两处**未转义反引号**（shell 把它们当**命令替换** ⇒ 护栏的消息被吃掉 ⇒ 「R1 `multi_if` 可直接赋给...」打印成「R1  可直接赋给  且条件可为端口」）。
  ✅ **契约**：capability `chlib-conditional-semantics` **MODIFIED ×1**（E3 的 Scenario **原地订正**：MUST 覆盖 `if_then` 链的**每一个**分支 ⇒ ⚠️ **Scenario 标题 MUST NOT 改** —— CLI 按标题匹配 ⇒ 改标题 = 丢弃旧 + 新增 ⇒ 拒绝归档）⇒ 既有 **6** 个 Scenario **逐字保留** ⇒ 归档**未**用 `--skip-specs`。
  ✅ **验收**：`ctest -LE perf` **194/194** · 全部护栏（含 `--self-test`）exit 0 · **计数锚点不变**。


- **2026-10-30 库测试不再编译 example 的源文件（ADR-046 D3 反向耦合的**第三种形态**收口）** → 根 `tests/CMakeLists.txt` 此前有 `add_catch_test(test_csr_unit ${PROJECT_SOURCE_DIR}/examples/riscv-mini/tests/test_csr_unit.cpp)` ⇒ ⇒ **库**的测试 target 的编译闭包**依赖 example 目录** ⇒ ⇒ **库 → example 的层级倒置**。⚠️ 前两种形态（反向 `-I` 与反向 `#include`）**已被** `verify_no_duplicate_rv32i_headers.sh` 的 C2 / C3 覆盖 ⇒ ⇒ 但**这一种未被覆盖** ⇒ ⇒ **零阻力复发** ⇒ ⇒ ADR-046 §1.3 此前也**只**记录了前两种 ⇒ ⇒ 本次补登记 §1.3.1。
  ✅ **收口**：归属改到**源文件所在的一侧**（`examples/riscv-mini/CMakeLists.txt` 的 `riscv_mini_catch_test(test_csr_unit tests/test_csr_unit.cpp)`）⇒ ⇒ **CTest 条目名不变**（`test_csr_unit`）⇒ ⇒ **计数锚点不变**（`CTEST_TOTAL` **205** / non-perf **194** 均未变）⇒ ⇒ 顺带获得 `TIMEOUT 300`（**防 CI 挂死** ⇒ 是改善）。⚠️ 旧二进制 `build/tests/test_csr_unit` **已删除**（否则会误导人工查找）。
  ✅ **新护栏 C7**（`scripts/verify_no_duplicate_rv32i_headers.sh`）：根 `tests/CMakeLists.txt` MUST NOT 编译 `examples/` 的源文件 ⇒ ⚠️ 三个实现要点：① **多行命令**按**括号配平**拼接（与 C2 同构 ⇒ 否则 `add_catch_test(test_x\n  ${...}/examples/...)` 的跨行形态会**漏报**）② **先剥注释再拼接**（⇒ 否则行尾注释截断命令 ⇒ 漏报；且说明性注释里的 `examples/` 会**误报**）③ 判据只认「**源文件位置**」（`add_catch_test` / `add_dual_backend_test` / `add_executable` / `add_library` / `target_sources` ⇒ `add_test` 不带源文件 ⇒ 不算）。⚠️ **已知边界**：`#` 在**引号内**时是字面量 ⇒ 剥注释会误伤 ⇒ 本仓 CMake 无「引号内 `#`」⇒ 零实际影响（如实登记）。
  ✅ **3 个 self-test fixture**（⑰ 单行耦合 MUST 被抓 · ⑱ **跨行**耦合 MUST 被抓 · ⑲ **注释里**提到 `examples/` MUST NOT 误报）⇒ ⇒ 增量归因成立（fixture 是**干净树** ⇒ 只加一行 ⇒ exit=1 **只可能**来自 C7）。
  ✅ **验收**：`ctest -LE perf` **194/194** · `run_all_samples.sh` **36/36** · `run_all_ported_tests.sh` **28/28** · 全部护栏（含 `--self-test`）exit 0 · **计数锚点不变**（`CTEST_TOTAL` **205** / `VERILATOR_E2E_TOTAL` **38** / `DUAL_BACKEND_PARITY_TOTAL` **29** / non-perf **194**）。


- **2026-10-30 CLINT 的 `mtime` 从「静态比较器」变「64 位自由运行计数器」（`clint-mtime-autoincrement-2026-10`，ADR-049）** → `include/cpu/riscv/clint.h` 的 `mtime` 此前是 `select(write_mtime_lo, write_data, mtime_lo)`（**纯保持**）⇒ ⇒ 无任何递增源 ⇒ `mtime` 恒为软件写的那个值 ⇒ `mtip = (mtime >= mtimecmp)` 退化为「**软件写过的比较值**的比较」⇒ ⇒ **软件不写就不产生定时器中断** ⇒ ⇒ 组件**名不副实**（叫 CLINT / timer，实际是静态比较器）。⇒ 该缺口由 `riscv-mini-test-triage-2026-10` 实测挖出（修 `test_interrupt_flow` 断言时）⇒ 当时只把注释改成如实描述并删掉空 `tick()` ⇒ **缺陷登记未修**。
  ✅ **实施**（形态 B = ADR-049 D6 推荐：单一 64 位 `ch_reg` + `bits_update<32>` ⇒ 进位**自动正确** ⇒ 少一类 bug）：`mtime` → 64 位自由运行计数器（每递增拍 +1，无符号回绕）· **编译期** `TIMER_DIVIDER`（默认 1）· **写优先**（写的那一拍取写值 · **另一半保持** · **本拍不递增** ⇒ 写后的值成为下一次递增的起点 = RISC-V 的校时语义）· 复位值 **0**（`mtimecmp` 保持全 1 ⇒ 复位后**不**触发中断）· 64 位读**允许撕裂**（**不**新增端口）· `Clint` ⇒ `Clint<>`（**纯类型名**，2 处实例化点同步）。
  ⚠️ **实施期实测新发现第 3 条陷阱**（ADR-049 §1.4 只载了 2 条）：**`bits_update<32>` 在 64 位 target 上返回的是 64 位值**（`make_uint_result<ch_width_v<Target>>`）⇒ ⇒ 用 `ch_uint<32>` 接收 ⇒ **静默截断** ⇒ ⇒ **「写高半」完全失效**（探针实测：写 hi=7 ⇒ mtime 仍 `0x0`）⇒ ⇒ **现场复现了 ADR-052 要治的「静默截断」病** ⇒ ⇒ 已写入 capability 契约（Requirement 6 + Scenario）。
  ⚠️ **读时序的三个实测事实**（决定了全部用例的期望值模型，design.md §3）：① `read_data` 是**组合**输出 ⇒ 其值在**时序更新之后**求值（⇒ 读到的是**最近一次 tick 之后**的值）② **读的那一拍本身会让 `mtime` 递增** ⇒ ⇒ **任何** tick 都推进**分频相位**（相位 = 自复位以来的拍数 ⇒ 连写 `mtimecmp` 的拍也算）③ ⇒ ⇒ **「写-读同拍」**（`write_en=1` + `write_data=V` + `read_en=1` + 同一 `addr`）读到**精确的写值**（写的那一拍不递增）⇒ ⇒ 这是**消除时序脆弱性**的关键手段。
  ✅ **判别性用例 8 个**（进**既有** target ⇒ 计数锚点**不变**）：V1 递增（`TIMER_DIVIDER=1` ⇒ 读 k 次读到 k）· V2 **跨 32 位边界**（初值 `0xFFFFFFFF` ⇒ 读高半 = **1** ⇒ 抓「进位用 C++ 三元 ⇒ 恒 0」）· V3 分频相位（`TIMER_DIVIDER=4` ⇒ 读序列 `0,0,1,1,1,1,2,…` ⇒ 每 4 拍 +1）· V4 相位**不**被写复位 · V5 写拍恰落递增边界 ⇒ 递增**被丢弃**且相位**不变** · V6 写优先三项（被写半 = 写值 · 另一半保持 · 本拍不递增）· V7 写后从写值继续 · V8 复位后 `mtip == 0`。
  ⚠️ **既有用例 1 已重写**（ADR-049 §4 的要求）：它此前写 `mtime=50` 后只 tick 1 拍就断言 `mtime < mtimecmp(100)` ⇒ 新语义下实际是 51 ⇒ **靠 49 的余量才通过** ⇒ ⇒ 改成「**每次采样前重写 `mtime`**」（用「写-读同拍」）⇒ ⇒ 断言**不再依赖任何余量**。
  ✅ **变异 7/7 全被抓**（每条**先确认编译成功**）：M1 分频边界换 C++ 三元（建图期恒假 ⇒ 6 个用例转红）· M2 位段位置写错（等效「静默破坏另一半」）· M3 去掉写优先 · M4 忽略 `TIMER_DIVIDER` · M5 写拍复位分频器 · M6 删掉递增源（回静态比较器）· M7 `bits_update` 用 32 位接收（⇒ 写高半失效）。⚠️ **如实登记**：ADR-049 §5.4 的 M2（手写 `hi | lo` 漏移位）是**形态 A 专属** ⇒ **形态 B 下该路径不存在** ⇒ 改用等效变异（位段位置写错）⇒ ⇒ 这正是 ADR-049 §5.4 预留的「形态 A 时 M2 不适用」的同型情形。
  ✅ **验收**：`ctest -LE perf` **194/194** · `run_all_samples.sh` **36/36** · `run_all_ported_tests.sh` **28/28** · 全部护栏（含 `--self-test`）exit 0 · `test_interrupt_flow` **18 用例 / 68 断言** 全绿 · **计数锚点不变**（`CTEST_TOTAL` **205** / `EXAMPLES_TEST_SOURCES` **17** / `verilator_e2e` **38** / non-perf **194**）。⚠️ 顺带订正 `include/cpu/AGENTS.md` 的**行数锚点**（6376 → **6459**，因新增 CLINT 契约段 ⇒ 被 `verify_no_duplicate_rv32i_headers.sh` 的 C5 抓到）。
  ✅ **新 capability** `cpu-clint-timer`（ADDED ×6）⇒ 归档**未**用 `--skip-specs` ⇒ ⇒ 归档后已**补写**其 `## Purpose`（archive **不合并** delta 的 `## Purpose`）。


- **2026-10-30 `multi_if` 的接受面从「隐含」变「契约」—— 五种「框架放行却无法正确执行」的形态逐一收口（`multi-if-acceptance-surface-2026-10`，ADR-052）** → ⚠️ **前提被实测推翻**：原以为「分支宽度不一致 ⇒ 模板推导冲突 ⇒ **编译不过**」⇒ ⇒ **实测**：编译通过、零告警、**静默丢位**（`add_add(9b) → bits(8b) → mux` ⇒ 生成 Verilog 是 `top__add_add[7:0]` ⇒ **bit[8] 被丢**）⇒ ⇒ 探针连带挖出**五种**形态：**A** 首窄后宽（静默丢高位）· **B** **单分支**（**条件被完全忽略** —— `operator T()` 的循环 `rbegin()+1 → rend` 对单分支是**空循环** ⇒ 生成 Verilog 里**零 mux**、`cond` 零消费者）· **C** `T`=port（模板深渊）· **D** `T`=纯算术（ctor 放行、转换处失败 ⇒ **两次**用户定义转换 ⇒ 「**接受但不可用**」死路）· **E** 显式 `T` 过窄（静默截断到 1 位）。
  ⚠️ **形态 B 是「条件被忽略」缺陷家族的第三个实例**（一 = `_if` 双重失效 / ADR-051；二 = `uart_tx` 的 FSM / ADR-050）⇒ **控制流不生效** > 数值丢位。
  ⚠️ **为什么长期无人发现（假绿机制）**：截断在**进入 mux 之前**插入 ⇒ 两后端**同构** ⇒ 双后端 parity 对这一类缺陷**结构性失明**；Verilog 侧 `WIDTHTRUNC` 又被**全局关闭**（`src/codegen_verilog.cpp:299-300`，理由是 CH_MEM select-tree 的已知宽度差 ⇒ **正当不可撤**）⇒ ⇒ 唯一能「变响」的位置是 **C++ 前端**。
  ✅ **决策**（总原则：接受面里每一格 MUST **要么语义正确、要么响亮拒绝**，不允许第三态）：D1 结果宽度 = `width(T)`、**更宽 ⇒ 编译期拒绝** · D2 `ch_literal`(sized) 走**静态**判据 / 裸算术(unsized) 走**建图期值域**判（`ch_width_v<int>`=32 是**占位语义** ⇒ 裸比较必误拒 `elif(c,1)`）· D3 **单分支 ⇒ 拒绝**（`CHFATAL_EXCEPTION`）· D4 **port 归一化**（与 `select`/`to_operand` 的既有特判一致 ⇒ 消除框架内不一致）、算术**拒绝** · D5 结果类型恒为 `T` · D6 六种写法 MUST 合法（防过度实现）。
  ⚠️ **实施期抓到真缺陷**：初版把判据写成 `checked_value<T>(value, ...)` ⇒ **显式实参绑到了函数模板参数 `U`**（不是类模板参数 `T`）⇒ ⇒ 形参变成 `const T&` ⇒ ⇒ **更宽的分支被隐式窄化**（静默截断）⇒ ⇒ **宽度判据根本没跑到** ⇒ **D1 形同虚设** ⇒ ⇒ 由**编译期** fixture 抓出（**运行期用例看不见**「该拒却没拒」）⇒ ⇒ 已在实现处加**防再犯注释**。
  ✅ **两层护栏**：**编译期**（`tests/fixtures/multi_if_width/` 的 4 个拒绝 + 3 个正向 fixture，`scripts/verify_multi_if_width.sh` 的 R1/R2/R3，**GCC + Clang 各一次**）· **运行期**（`tests/chlib/test_multi_if_acceptance.cpp`：单分支拒绝 / 字面量值域 / 负数拒绝 / **零扩展手推金标** `0x0A5` / `0x00F`）。⚠️ **R2「中性化对照」是必需的** ⇒ 它证明了「拒绝**确实**来自对应断言」⇒ 且实测抓到「宽度判据有**两处**」（`if.h` + `uint.tpp` 的自带 `static_assert(W <= N)`）⇒ 中性化必须**两处同做**。
  ✅ **变异 6/6 全被抓**：M1 宽度断言放宽 ⇒ 护栏红 · M2 `zext`⇒`sext` ⇒ 金标 `0x0A5`→`0x1A5` 红 · M3 去值域检查 ⇒ 不抛红 · M4 删单分支检查 ⇒ 不抛红 · M5 去 port 归一化 ⇒ 护栏红 · M6「更宽⇒拒绝」误写成「不等⇒拒绝」⇒ **正向 fixture 编译失败**。⚠️ 如实登记无判别力的变异：「zext 换**恒等存储**」**不红**（窄值存宽 `T` 天然无损）。
  ✅ **验收**：`ctest -LE perf` **194/194** · `run_all_ported_tests.sh` **28/28** · `run_all_samples.sh` **36/36**（含 `conditional_demo` 自检 ⇒ 它走的正是 D6 positive 形态）· 全部护栏（含 `--self-test`）exit 0 · **计数**：`CTEST_TOTAL` 204 → **205** · non-perf 193 → **194** · `tests/chlib/test_*.cpp` 30 → **31**。
  ✅ **已归档**（2026-10-30，`openspec/changes/archive/2026-10-30-multi-if-acceptance-surface-2026-10/`，实现 commit `c540980`）⇒ capability `chlib-conditional-semantics` **MODIFIED ×1 + ADDED ×1**（归档**未**用 `--skip-specs`）⇒ 含把 E2 那条 Scenario 的**假 `THEN`** **原地订正**（⇒ ⚠️ OpenSpec CLI **拒绝删除** Scenario ⇒ ⇒ 只能原地订正、不能删）⇒ ⇒ ⚠️ **归档后发现标题不准**（「要么**编译期**拒绝」⇒ 而形态 B / D 实为**建图期**拒绝 ⇒ 标题与正文自相矛盾）⇒ ⇒ 另立 `chlib-conditional-acceptance-title-fix-2026-10`（**已归档**）⇒ ⚠️ **改标题 MUST 用 `RENAMED` delta**（`FROM:`/`TO:`）—— 用 `MODIFIED` 会被 CLI **静默不合并**（仓内护栏 `verify_openspec_delta.sh` 的 **R3** 正好抓到）。


- **2026-10-30 共享「守卫贡献」的**优先级**从「隐含」变「契约」+ 链序首次被钉住（`chlib-guard-contribution-priority-2026-10`）** → ADR-051 D10 把 ADR-050 的 `contrib`（**状态**守卫）与 `_if` 的条件贡献（**条件**守卫）统一到**同一个**共享组合器 `include/chlib/guard_contribution.h` ⇒ ⇒ **一处实现、两处使用** ⇒ ⇒ **语义不会漂移**。
  ⚠️ **但 D10 初稿的「抽取是**纯重构**，不是行为变更」经实施期实测被证伪** —— 在**链序（= 贡献优先级）**这一个维度上**是**行为变更：抽取前（内联 `compose()` 的**正向**状态序迭代 ⇒ **后写的在外层**）是**高编号** state 优先；抽取后（共享组合器 `rbegin→rend` ⇒ **先收集的在外层**）是**低编号** state 优先 ⇒ ⇒ **优先级被静默翻转**。
  ⚠️ **为什么既有金标 100% 绿**：状态守卫 `is_in(S)` = `state_reg == ch_uint<STATE_BITS>(S)` ⇒ ⇒ 同一寄存器对**互不相同**的枚举字面量作比较 ⇒ ⇒ **两两互斥是构造保证** ⇒ ⇒ 同一时刻至多一个守卫为真 ⇒ ⇒ 无论链序如何**结果逐位相同** ⇒ ⇒ ⇒ **运行期不可观测** ⇒ ⇒⇒ **「绿」完全掩盖了它** ⇒ ⇒⇒ 「链序」这个属性此前**零覆盖**。
  ✅ **证据**：对**真实 dogfood**（`uart_tx` 的 `UartTxTop`，用 `#define main` 改名后原样 include ⇒ **不是**复刻）在 `102f39b^` 与 `102f39b` 各生成一次 Verilog 做**逐字节 diff** ⇒ ⇒ 观测到 `is_in(S)` 比较的创建顺序由 `3,2,1,0` 变为 `0,1,2,3`（⇒ mux 链的**嵌套结构**逐字相同 ⇒ ⇒ 变的**只是**「哪个 state 在最外层」）⇒ ⇒ **critic SF1 要求的这个 diff 正是把它抓出来的**。
  ✅ **口径裁决**（用户，2026-10-30）：**保留新行为**（=「先匹配者胜」）⇒ ⇒ 理由：① `_if` 与 `multi_if` **已是**该惯例；② 若回退旧行为 ⇒ 共享组合器的「先匹配者胜」文档对 ADR-050 侧就是**错的** ⇒ ⇒ 与 D10「语义**不漂移**」的初衷**矛盾**；③ 旧行为是**偶然反转**（内联循环的副作用）⇒ ⇒ 新行为是**修正**而非**破坏** ⇒ ⇒ **决策未变**，仅订正**事实表述**。
  ✅ **契约**（本次的真正价值）：`chlib-state-machine-semantics` **ADDED ×1**「状态守卫贡献的优先级 MUST 是『先匹配者胜』」+ 3 个 Scenario ⇒ ⇒ 该 capability 从此**有**优先级条款 ⇒ ⇒ 将来再翻转就**违反契约**（而不只是「没人写」）。
  ✅ **结构级断言**（新增 `tests/chlib/test_guard_contribution.cpp`，**9 断言 / 4 用例**）：断言**最外层 mux 的守卫 = 第一个贡献的守卫** ⇒ ⇒ 链序**第一次**被钉住 ⇒ ⇒ 变异 M1（`rbegin→rend` ⇒ `begin→end`）**转红** ⇒ ⇒ **反向判据** M2 证明同一变异下 ADR-050 的两个 dogfood 运行期**仍绿**（⇒ 「运行期不可观测」这条事实本身也被钉住）。
  ✅ **变异 harness 入仓**（`scripts/lib/mutation_harness.py`）：⚠️ 此前它只活在 `/tmp/opencode/` 的**会话级临时脚本**里 ⇒ ⇒ **产生器不可复算**（审稿无法复核）+ **下个 change 必然重新推导** ⇒ ⇒ 同类缺陷会以**新品种**复发 ⇒ ⇒ 入仓并补**三处硬化**：① `ctest` 一律加 `--no-tests=error`（ctest 默认在「匹配 0 个测试」时返回 **0** ⇒ ⇒ 「仍绿」会**静默变成空转** ⇒ **危险侧**）；② fail-closed 校验「被观测的 target ⊆ `build_targets`」（否则「观测面 ⊄ 重建面」⇒ ⇒ 观测退化成「看旧结果」）；③ 还原后与 `git show HEAD:` 比对（而非自读自比）。
  ⚠️ **顺带收口**（同一批，`chlib-conditional-semantics`）：**ADDED ×1**「条件块的析构 MUST 兼容抛出路径」（ADR-051 SF4 的裁决此前**无契约载体**）+ **MODIFIED ×1**「权威表面 MUST 唯一」⇒ 追加**表达式形式接受面限制**（E1 不能直接赋给 `ch_out` · E2 分支值须同类型 · E3 条件不能是 `ch_in<ch_bool>` 端口）的**已知限制 NOTE** ⇒ ⇒ 修复者**无从判断**哪些限制是**契约**、哪些是**偶然**的问题被消除。
  ✅ **验收**：`ctest -LE perf` **192/192** · `run_all_ported_tests.sh` **28/28** · `run_all_samples.sh` **36/36** · 全部护栏（含 `--self-test`）exit 0 · **变异 2/2**（含 1 条**反向**判据）· **计数**：`CTEST_TOTAL` 202 → **203** · non-perf 191 → **192** · `verilator_e2e` **38** 不变 · `tests/chlib/test_*.cpp` 29 → **30**（⇒ ⚠️ 新测试**文件** ⇒ ctest **条目数** +1 ⇒ 与 `scripts/verify_test_counts.sh` 同步）。


- **2026-10-30 `_if` 语句块 DSL 首次真正工作（`chlib-conditional-semantics-2026-10`，ADR-051）** → 该 DSL（仓内**唯一**的「语句块风格」条件构造，已由 `include/chlib.h` 导出、被 `tests/chlib/test_if_stmt.cpp` 覆盖）**双重失效** ⇒ **条件被彻底忽略**（`end()` **先**置 `finalized_` **再**遍历分支体 ⇒ 遍历期间 `is_active()` 恒 false ⇒ 走「直接赋值」分支 ⇒ 写 `_if(rst).then([&]{ reg->next = 0; })` ⇒ `reg` **每拍**被清零，**与意图相反**）⇒ 且原测试的注释明写「This test pins down that current … behavior so future changes are noticed」⇒ ⇒ **钉住了坏行为** ⇒ 长期「假绿」。
  ⚠️ **裁决（ADR-051，critic `review_profile: arch` 第 1 轮 **APPROVE_WITH_CONDITIONS** / **0 BLOCKER**）**：语义模型 = **守卫贡献**（与 ADR-050 的状态守卫**同型** ⇒ 抽取**共享**组合器 `include/chlib/guard_contribution.h`，**一处实现、两处使用**）+ 优先级 = **先匹配者胜** + 默认尾部（**寄存器保持** / **输出必须**有 `else_`，缺则**构建期抛异常** ⇒ 否则输出「保持」= 引用自身 = **组合环** ⇒ 拓扑排序 CHFATAL ⇒ **难**诊断 ⇒ 拒绝判据是 **target 级**）+ 拦截点改名 **`conditional_assign`**（统一 `ch_reg`/`ch_out`，**不留** deprecated 别名）+ `priority_if`/`priority_if_then` **物理移除**（与 `multi_if` **逐行等价** ⇒ 名字 over-promise）+ **词法级静态护栏** ⇒ capability **新建** `chlib-conditional-semantics` ⇒ 归档**禁** `--skip-specs`。
  ✅ **护栏** `scripts/verify_if_stmt_wiring.sh`（复用 `scripts/lib/fsm_wiring.py` 的**词法器 + 花括号配平** ⇒ 两份护栏对「什么算一个闭包」的口径**不会漂移**；**6** 个 fixture；**禁用清单**里的 sample 以 `::notice` 点名豁免，**豁免不是静默的**）+ CI **2 处**挂载（主路径 + `--self-test`）。
  ✅ **变异 6/6 全被抓**（每条**先确认编译成功**；注入器 **fail-closed** + **还原后重建**）：M1 `finalized_` 置回遍历之前 · M2 捕获分支改回空实现 · M3 `_if` 侧的**贡献收集顺序**反转 · M4 去掉输出「缺 `else_` ⇒ 抛异常」+ 默认退化为 `0` · M5 嵌套不再委托给外层 · M6 **共享组合器**的链构造方向反转。
  ⚠️ **M6 的初稿预测被实测证伪**：原写「M6 ⇒ ADR-050 金标转红」⇒ 实测**仍绿** ⇒ 根因 = ADR-050 的守卫是**状态守卫**（`is_in(S)`）⇒ **同一时刻至多一个为真** ⇒ ⇒ **链序对 ADR-050 侧不可观测** ⇒ ⇒ 「D10 是纯重构」的证据 MUST 是「**ADR-050 金标逐项不变**（绿灯）」，**不**可能是「链序变异下金标转红」⇒ ⚠️ 若将来 ADR-050 引入**非互斥**守卫，MUST 补一条**顺序敏感**的用例。
  ⚠️ **变异工具链自身的两条教训**（**比变异本身更重要**）：① 「**还原源码**」**不等于**「复原」—— **二进制也是状态** ⇒ 还原后 MUST **重建**（否则后续跑的是上一条变异的二进制 ⇒ **假红**：本次差点被误判为「嵌套实现有缺陷」）；② `build_targets` MUST 覆盖**每一个**被观测的测试（否则「观测」退化成「看旧结果」）。
  ⚠️ **实施期实测的 3 条框架约束**（写 DSL / 扩 API 时 MUST 携带）：① **`ch_in<ch_bool>` 不能绑到 `const ch_bool&`** ⇒ 条件参数 MUST 是**模板**（**语句块侧已改**；⚠️ 表达式形式 `if_then` **仍有**此限制）；② **`operator->` 只对类类型对象生效** ⇒ 指针上 MUST 写 `(*reg)->next`；③ **lambda MUST 按值捕获目标指针**（`conditional_assign(x)` 是**临时对象** ⇒ 捕获 `this` 会**悬垂** ⇒ 实测 `regimpl_node_ is null`）。
  ⚠️ **3 个独立缺陷（不在本 change 范围，已登记）**：E1 `multi_if` **不能**直接赋给 `ch_out`（须显式 `ch_uint<N>(...)`）· E2 `multi_if<T>` 要求**所有分支值同类型 T**（`a+b` 是 9 位、`a-b` 是 8 位 ⇒ 推导冲突）· E3 `if_then` 的条件**不能**是 `ch_in<ch_bool>` 端口 ⇒ ⇒ E3 与 `samples/if_demo.cpp` 的归位条件**同源**。
  ✅ **验收**：`ctest -LE perf` **191/191**（351 s）· `run_all_ported_tests.sh` **28/28** · `run_all_samples.sh` **36/36**（`conditional_demo` 归位并**带自检**）· **12** 个护栏 + **6** 个 `--self-test` 全 exit 0 · **计数全部不变**（`CTEST_TOTAL` **202** / `verilator_e2e` **38** / non-perf **191** / `EXAMPLES_TEST_SOURCES` **17**）⇒ ⚠️ 初稿写的「203 / 18」是**事实错误**：用例进**既有**已注册 target ⇒ 一个 Catch2 二进制 = **1** 个 ctest 条目 ⇒ **条目数**不变；新增的是 **samples/** 下的 sample ⇒ `examples/**` 口径的锚点不变 ⇒ ⇒ **只有** samples 注册数变（35 → **36** / 禁用 5 → **4**）。


- **2026-10-29 `uart_tx_example` 的状态机首次真正工作（`uart-tx-fsm-live-logic-2026-10`）** → 该 example 的 FSM **从未工作过**（生成的 Verilog 里输出是**两个常量**、状态寄存器**自环**、`is_in` 比较节点**零消费者**）⇒ 本 change 用**正确形态**首次实现它 + 加**自检断言**。
  ⚠️ **三个叠加的根因**：① `if (ch_bool)` / `if (ch_uint == lit)` / 三元 `? :` 在**建图期**求值（`ch_bool`/`ch_uint` 的 `operator uint64_t()` **只对 const 节点返回真值** ⇒ `src/lnode/bool.cpp:44-49`）⇒ **无 else 的 `if` 分支体永不发射、有 else 的只发射 else**；② `ch_state_machine::build()` **遍历所有状态**执行各自 `on_active` ⇒ 4 个状态都**无条件**写同一 `ch_out` ⇒ `set_src(0,…)`（覆盖）⇒ **最后发射的 STOP 获胜** ⇒ 与实测逐字吻合；③ **`reg->next` 是 last-wins**（`regimpl::set_next` = `set_src(0,next)`，`include/ast/ast_nodes.h:47-54`）⇒ **「每状态各写一次」无法表达多状态 FSM**。
  ✅ **正确形态的 5 条纪律**（写 FSM MUST 遵守）：① 条件逻辑只用硬件原语（`transition_when` / `select`），**禁**一切「硬件值参与 C++ 控制流」—— `if` / `? :` / `switch` / `while`-`for` 行程条件 / early `return` / 传给 `bool` 形参（⇒ 全触发 `explicit operator bool`）；② **每个寄存器只有一个 `next` 写入点**（各状态候选值用 `select` 组合成单一表达式，写在 `build()` **之后**）；③ **每个输出只驱动一次**（按 `is_in()` 多路选择）；④ ⚠️ **`transition_when` 的条件是电平敏感**（每拍求值、为真即走），**不是**「事件/完成」语义 ⇒ 「持续 N 拍后转移」MUST 与计数器条件**合取**（例：`bit_last & baud_done`）—— ⚠️ **第 1 轮审稿 BLOCKER 正是漏了这条**（⇒ 第 8 个数据位只发 1 拍）；⑤ **不把 parity 当正确性证据**（两后端**同构** ⇒ 同构缺陷恒被 parity 掩盖）。
  ⚠️ **审稿 BLOCKER 的检出依赖「时长」断言**：采样网格（每 434 拍取一点）对「**位段长度**」**零判别力**（每位样本落在位段**末尾** ⇒ 位段被截短时采样值仍可能正确）⇒ ⇒ 必须另加 **`busy` 高电平总拍数 == 3906**（手推 = 9 位 × 434）⇒ 实测去掉门控后为 **3473** ⇒ 转红。⚠️ **根因是流程缺陷**：草案契约的两条（「每位持续 434 拍」「busy 期间为 1」）在实现时被**静默丢弃**（未落进断言表 + 无丢弃记录）⇒ ⇒ **教训**：实现 MUST 逐条核对草案的验收条款，丢弃 MUST 留痕。
  ⚠️ **实现期踩到的框架事实**：`port<ch_bool>` **无** `ch_bool` 转换（`io.h:232` 只有 `ch_uint` 有）⇒ 实测 `ch_bool(port)` 与 `ch_uint<1>(port)` **都编译不过** ⇒ `frame_start` MUST 经 `ch_reg<ch_bool>` **中转** ⇒ 代价：条件**晚 1 拍**。
  ⚠️ **顺带修正一处 off-by-one**：原注释「9 位：起始位 + 8 数据位」⇒ `bit0`=起始位、`bit1..bit8`=数据位 ⇒ **期望发 `bit1..bit8`** ⇒ 原代码发 `bit0` ⇒ **少发 `data[7]`**（对 `data[7]=0` 碰巧正确）⇒ 现发 `(shift_reg>>1)&1`。
  ✅ **自检断言**（新增 ⇒ 该 example 从「恒绿」变成「可红」）：以 **`busy` 上升沿**为帧起点、每 **434** 拍采样 ⇒ 期望 `[0, 1,0,1,0,0,1,0,1, 1]`（起始位 + `0xA5` 的 8 位 LSB-first + 停止位）⇒ 数据 MUST 用 **`0xA5`**（`bit7=1`）⇒ `0x55`（`bit7=0`）与起始位相同 ⇒ **抓不到** off-by-one ⇒ 不匹配 ⇒ `return 1`（运行护栏只查退出码 ⇒ 返回 0 会让行为退化被判 PASS ⇒ 这正是它长期「假绿」的机制）。
  ✅ **变异 7/7 全被抓**（每条先确认**编译成功**）：M1 恢复 off-by-one（5 个位错）· M2 位序反 · M3 起始位错 · M4 停止位错 · M5 波特分频错 · M6 少移一位 · **M7 去掉 `& baud_done` 门控**（⇒ `busy` 高 3473 ≠ 3906；⚠️ 该变异的 **10 个采样值全对** ⇒ 证明「采样网格对位段长度零判别力」）。⚠️ **变异注入器 fail-closed**（`/tmp/opencode/mutate.py`，按**行号**注入 ⇒ 越界/不匹配 ⇒ `MUTATE_FAIL` + exit 2）⇒ 杜绝「注入失败却跑旧代码 ⇒ 假绿」（**首次尝试 M2 时正是**字符串替换失败 ⇒ 跑的是 M1 残留 ⇒ 已修正）。
  ✅ **Verilog 硬证据**：状态寄存器 `reg_3 <= mux_select_11[2:0]`（**无自环**）；`eq_eq_4..7` 出现 11/6/5/5 次（**有消费者**，原为零消费者）；`uart_tx`/`busy` 各**单条** assign。
  **验收**：`ctest -LE perf` **191/191**；`run_all_ported_tests.sh` **28/28**；`run_all_samples.sh` **35/35**；12 护栏全 exit 0；**计数不变**（202 / 38 / 191 / 17）。
  ⚠️ **对抗审稿第 1 轮 = REJECT**（1 BLOCKER + 2 SHOULD_FIX + 1 NIT）⇒ BLOCKER = **DATA→STOP 转移条件漏 `& baud_done`**（⇒ 第 8 个数据位只发 1 拍）⇒ 已修 + 补「`busy` 高电平 3906 拍」断言 + 补 M7 变异 ⇒ 2 SF（纪律清单补第 4 条 + 注释修正）与 1 NIT（roadmap 路径/状态）同批闭合。⚠️ **数值订正**：审稿推演给出「错误版 3493 拍」，**实测 3473** ⇒ 以实测为准。
  ⚠️ **仍未做（独立立项 / planner 议题）**：「`reg->next` 多驱动」是**框架层能力缺口**（`ch_reg` 只能有一个 next 源）⇒ 独立立项（✅ 已由 `chlib-fsm-semantics-2026-10` 立项：契约 + 框架文档 + 静态护栏已落地 ⇒ **但「多源 next」的能力变更本身仍待 architect 的 ADR**，见下下条）；`test_verilator_complex_e2e.cpp` 的 SPI fixture 同型缺陷 ⇒ 独立立项（✅ 已由 `spi-fsm-fixture-live-logic-2026-10` 立项并归档，见下条）；main() 型 example 的语义输出无人校验 ⇒ `example-assertion-quality` 的**边界**问题 ⇒ planner。


- **2026-10-29 `test_verilator_complex_e2e.cpp` 的 SPI fixture 首次真正工作（`spi-fsm-fixture-live-logic-2026-10`）** → 该 fixture 是 capability `verilator-e2e-coverage`「代表性复杂设计」场景的**唯一**实现，而它的 DUT **从未真正工作过**（实测：`shift` 恒 `0x00` / FSM 卡死在 `TRANSFER(2)` / `mosi` 恒 0 / `bit_count` 从不 reset）⇒ 且断言**只有 parity** ⇒ 两后端由**同一份** fixture 生成 ⇒ 缺陷**同构** ⇒ **长期「假绿」**。
  ⚠️ **三个叠加的根因**（全部**实测**确认，非推理）：① **`reg->next` 是 last-wins**（`regimpl::set_next` = `set_src(0,next)`，`include/ast/ast_nodes.h:47-54`）⇒ `shift->next` 在 IDLE 与 TRANSFER **各写一次** ⇒ `ch_state_machine::build()` **遍历所有 state** 执行各自 `on_active` ⇒ TRANSFER 后发射 ⇒ **覆盖** IDLE 的「装载 `data_in`」⇒ ⇒ `shift` 恒 0；② **三元 `? :` 在建图期求值** ⇒ `transition_when` 的 target MUST 是**编译期常量**（`build()` 注册转移时固化）⇒ `last_bit ? STOP : TRANSFER` 恒取 `TRANSFER` ⇒ ⇒ **`STOP` 永不可达** ⇒ 状态卡死；③ **断言只有 parity** ⇒ 同构缺陷恒被掩盖。
  ✅ **修复形态**（与 `uart-tx-fsm-live-logic-2026-10` 的 5 条纪律同型）：每寄存器**单** next 写入点（写在 `sm.build()` **之后**）· 每输出**只**驱动一次 · `transition_when` 拆成**两条互斥**（`last_bit`→STOP / `!last_bit`→TRANSFER）· 条件只用硬件原语（**禁**三元选 target）· `start` 经 `ch_reg<ch_bool>` 中转（`port<ch_bool>` **无** `ch_bool` 转换，`io.h:232` 只有 `ch_uint` ⇒ 条件**晚 1 拍**）。
  ⚠️ **判别力踩坑 2 处（实测）**：① **发送字节 `0xA5` 是回文**（`10100101`）⇒ 其 MSB-first 与 LSB-first **完全相同** ⇒ 「位序」维度**零判别力** ⇒ 「`mosi` == MSB-first 序列」这条断言**抓不到位序错** ⇒ 改用 **`0x96`**（`10010110`）；② **单次传输**时「装载时复位计数器」**不可观测**（计数器在装载前本来就是 0）⇒ 变异 M6（去掉复位）**全绿** ⇒ ⇒ 改做 **2 次传输**（`start` 在 cycle 0 与 cycle 12 各拉高一次）⇒ M6 转红。⚠️ 与 uart 案例的区分：那里 `0xA5` 是**对的**（判别轴是「**哪一位是起始位**」，不是「位序」）⇒ **不可**照搬。
  ✅ **语义断言**（新增 ⇒ 从「恒绿」变「可红」）：**手推**金标（change 的 `design.md` §3.1 逐拍表）—— 状态序列 `IDLE, START, TRANSFER×8, STOP, IDLE, IDLE, START, TRANSFER×8, STOP, IDLE…`（⇒ **每次传输都必过 STOP**）· `mosi` 的 8 bit 序列 == `0x96` 的 MSB-first（`1,0,0,1,0,1,1,0`）· `bit_count` 在**第 2 次**装载时复位（⇒ 复位**可观测**）。⇒ parity 断言**保留**（**必要非充分**条件）。
  ✅ **变异 9/9 全被抓**（每条先确认**编译成功** ⇒ 无假绿）：M1 装载失效 · M2 **恢复三元选 target**（= 原缺陷形态）· M3 `STOP` 不可达 · M4 位序反 · M5 移位量 · M6 计数不复位 · M7 少发一位 · M8 输出门控缺失 · M9 计数溢出。⚠️ 注入器 fail-closed（`/tmp/opencode/mutate_spi.py`，按**行号**注入 ⇒ 越界/不匹配 ⇒ `MUTATE_FAIL` + exit 2）⇒ 杜绝「注入失败却跑旧代码 ⇒ 假绿」。
  ✅ **⭐「旧 fixture + 新断言 ⇒ 转红」**（`/tmp/opencode/revert_describe.py` 把 `describe()` 换回 HEAD 的旧版、但保留新 TB 与新断言 ⇒ 首个失败 = `count_seq[0]`：**1 ≠ 0**）⇒ ⇒ **假绿被打破的直接证据**。
  ✅ **Verilog 硬证据**：状态寄存器 `top_reg <= top_mux_select_5;`（**无自环**）· 三个输出**各 1 条** assign · `eq_eq_1..8` **有消费者**（5–7 次，原为**零消费者**）。
  ⚠️ **spec 侧**：① `dual-backend-test-coverage` R9 增补第 **3** 条例外（该文件**历史上已被改过两次**（`48ed836` +140 行、`957758f` 18 行）却**从未**加过例外 ⇒ **主 spec 与实现已 drift** ⇒ 本次**补登记**）；② `verilator-e2e-coverage` 的 SPI 场景收紧为「parity **+** 手推语义金标」（含发送字节 MUST **非回文**、传输次数 MUST ≥ 2）⇒ 归档**禁** `--skip-specs`。
  **验收**：`ctest -LE perf` **191/191**（357.03 s）· `run_all_ported_tests.sh` **28/28** · `run_all_samples.sh` **35/35** · 12 护栏全 exit 0 · **计数不变**（`CTEST_TOTAL` 202 / `verilator_e2e` 38 / non-perf 191 / `EXAMPLES_TEST_SOURCES` 17）。
  ⚠️ **仍未做（框架层能力缺口）**：`ch_reg` 只能有**一个** next 源 ⇒ 「每状态各写一次」**无法**表达多状态 FSM；`ch_state_machine::build()` **遍历所有 state** ⇒ 写在 `on_active` 内的 `reg->next` **必被**后执行者覆盖 ⇒ 框架**本身**鼓励的写法在多状态下**必然**出错 ⇒ 本 change **只**在 fixture 侧规避，**不**改框架语义 ⇒ ✅ 已由 `chlib-fsm-semantics-2026-10` 立项（**契约** + **框架文档** + **静态护栏**已落地）⇒ **但「多源 next」的能力变更本身仍待 architect 的 ADR**（决策材料见该 change 的 `design.md` §5）。


- **2026-10-29 FSM 的「正确形态」从**隐性陷阱**变成明文契约 + 静态护栏（`chlib-fsm-semantics-2026-10`）** → `include/chlib/state_machine.h` 是仓内**唯一**的 FSM DSL，而它有**两条**此前**完全未文档化**的陷阱 ⇒ **同一缺陷在仓内两次真实发生**（`uart_tx` 的 FSM · `test_verilator_complex_e2e.cpp` 的 SPI fixture），两次都被「**只有 parity**」的断言掩盖 ⇒ 长期「假绿」。
  ⚠️ **陷阱 A**：`build()` **遍历所有** state 执行各自 `on_active`（describe 期，注释原文「run every state's active action at describe time」）⇒ 写在闭包内的 `reg->next` / 输出驱动**必被覆盖**（`ch_reg::next` 是 **last-wins**：`regimpl::set_next` = `set_src(0,next)`）⇒ 典型症状 = 「装载数据的分支**永不生效**」。
  ⚠️ **陷阱 B**：`transition_when` 的 target MUST 是**编译期常量**（转移在 `build()` 注册时固化）⇒ **禁**用三元 `cond ? A : B` 选 target（三元**建图期**求值 ⇒ `ch_bool::operator uint64_t()` 只对 const 节点返真值 ⇒ 恒假）⇒ 另一个目标状态**永不可达** ⇒ 状态卡死。
  ⚠️ **框架自己的头注释就演示了坏写法**（`if (io().start) sm.transition_to(...)`）⇒ ⇒ 照抄示例就会写错。
  ⚠️ **只读盘点（重要）**：全仓 `on_active` 使用点只有 **3** 个文件（+ `test_state_machine.cpp` 只写 C++ 标志，无害）⇒ ⇒ **当前仓内已无受害站点**（两次都已修）⇒ ⇒ 这是「**框架的诱导性设计**」而非存量 bug ⇒ ⇒ 处置 = **契约 + 文档 + 护栏**（不是继续逐个修 example）。⚠️ `examples/spinalhdl-ported/spi/spi_controller.cpp` **不用** `ch_state_machine`（手写 `ch_reg` + `select`）⇒ **本就是正确形态** ⇒ **不需要**修。
  ✅ **契约**（**新** capability `chlib-state-machine-semantics`，ADDED ×6 ⇒ 归档**禁** `--skip-specs`）：① `ch_reg::next` 写入是 **last-wins**（**现状契约** ⇒ 将来若加「多源 next」MUST 走 **MODIFIED** delta ⇒ **把「静默」变成「受控」**）· ② `build()` 遍历所有 state ⇒ 闭包内 MUST **只**写 `transition_when` · ③ target MUST 是编译期常量 ⇒ 拆成**多条**互斥条件 · ④ `transition_when` 条件**电平敏感** ⇒ 「持续 N 拍」MUST 与计数器**合取** · ⑤ 硬件值 MUST **NOT** 参与 C++ 控制流 · ⑥ 寄存器与输出 MUST 有**唯一**写入点 / 驱动点。
  ✅ **框架文档**（`include/chlib/state_machine.h`，**仅注释** ⇒ 零行为变更 ⇒ 爆炸半径为零 ⇒ **不需要 ADR**）：坏示例已修 + 新增「**5 条纪律**」+「**2 条陷阱**」+「**现状契约**」段。
  ✅ **静态护栏** `scripts/verify_fsm_next_wiring.sh`（分析器抽成 `scripts/lib/fsm_wiring.py` ⇒ 护栏与 fixture 自检**共用同一份** ⇒ 不会漂移）：R1 闭包内 `->next =` / R2 闭包内 `io().x =` / `<<=`；⚠️ 判据**宁可漏报、不误报**（除 `parse-error` **fail-closed**）⇒ 方向性缺陷如实登记在 lib 的头注释里。
  ✅ **判别力**：**12/12 fixture**（干净 / 闭包内写 reg / 闭包内 `=` / 闭包内 `<<=` / 闭包外写 / IO 作操作数 / 注释 / 字符串 / 嵌套 lambda / 花括号不配平（fail-closed）/ `on_active` 成员函数**定义** / 无参数列表 lambda）+ ⭐ **对真实历史缺陷有效**（把 `complex_e2e` 的 `describe()` 换回 `5801911` 的旧版 ⇒ 护栏报出 **5** 处 `reg-next-in-closure`）+ CI **2 处**挂载（主路径 + `--self-test`）。
  **验收**：`ctest -LE perf` **191/191** · `run_all_ported_tests.sh` **28/28** · `run_all_samples.sh` **35/35** · 13 个护栏（含 4 个 `--self-test`）全 exit 0 · **计数不变**（202 / 38 / 191 / 17）。
  ⚠️ **待裁决（architect / ADR）**：`ch_reg` 的「**多源 next**」⇒ 选项 A（现状，单源 + `select`）/ B（多源合成 select 树）/ C（状态局部寄存器抽象）⇒ ⚠️ **选项 B 会静默改变既有语义**（当初那两处「多写」**正是缺陷** ⇒ 改成多源会让它们**变成合法的**）⇒ ⇒ **本 change 是选项 B 的前置**；决策材料见该 change 的 `design.md` §5。


- **2026-10-29 FSM 的**状态动作语义**已立项（实施 ADR-050，`chlib-fsm-action-semantics-2026-10`）** → 上一条（`chlib-fsm-semantics-2026-10`）把两条陷阱写成**契约 + 静态护栏**（把「静默」变成「可抓」）；本条处理**更上位的根因** —— `ch_state_machine` 的**设计意图**（2026-03-30 设计文档：`on_active` ≡ SpinalHDL `whenIsActive` = **状态守卫**）与**实现**（`build()` **遍历所有** state 执行各自 `on_active` ⇒ 展平）的**语义分歧**。
  ✅ **决策（ADR-050，2 轮对抗审稿：REJECT → APPROVE_WITH_CONDITIONS，0 BLOCKER）**：**状态守卫的组合贡献** —— 新增 `sm.contrib(target, S, value)` + `sm.resolve_hold(reg)` / `sm.resolve_or(target, default)` ⇒ 框架只合成**一条** select 链、**写入动作留在用户手里** ⇒ ⇒ **`core/` 与 `ch_reg`/`ch_out` 的公开契约零变化** ⇒ capability 第 ① 条零 MODIFIED。
  ⚠️ **同时物理移除死 / 误导 API**（15 个符号 + `current_state()`→`entry_state()` 改名）—— 依 Zero-Debt「Never 'leave for later'」+ ADR-043 先例（`on_exit` **从不执行** · `on_entry` 只在 build 期对 entry 态执行一次 · `tick_state()` **说谎**（`current_state()` 返回**编译期** entry ⇒ 永远跑 entry 态闭包 + 二次执行重复发射节点）· `state_changed` **从不赋值**）。
  ⚠️ **保留 `transition_to()`**（不删）：主 spec 第 ② 条的 MUST 与 `## Purpose` **都引用它** ⇒ 删它会**冻错主 spec** ⇒ 归档**禁** `--skip-specs`（capability **MODIFIED ×1**：第 ⑥ 条放宽为「手写 `select` **或** `resolve_*` 生成」+ **以 NOTE 冻结**已知盲区）。
  ⚠️ **实施期 MUST 核对的高发点**：检出**必须**用 **`CHFATAL_EXCEPTION`** —— ⚠️ 实测 `CHERROR` / `CHFATAL` / `CHREQUIRE` **只打日志、不抛异常** ⇒ 用它们做安全网 = **假安全网**；合成链**必须**是**一条**表达式（**MUST NOT** 每状态一个 mux ⇒ 重新引入多驱动）；贡献表 key **必须**用 `impl()` 指针（⚠️ 全仓输入节点名恒为 `unnamed_input` ⇒ 用名字必错）；迁移时旧手写链**必须物理删除** ⇒ 否则双写 ⇒ last-wins ⇒ 金标仍全绿 ⇒ contrib 路径可能是**死的** ⇒ **变异 M1「删任一 contrib ⇒ 转红」是「假绿」的最后一道闸**。
  ⚠️ **顺带挖出**：① `entry_state` 字段**未在 ctor 初始化列表** ⇒ 读它是 **UB**；② `set_entry(非 0 枚举)` = **静默错误复位态**（`state_reg` 初值构造期定死 `0_d`）；③ `set_static_destruction()` 的 **3** 处调用点**全部被注释** ⇒ `in_static_destruction()` 守卫**当前从不生效**（ADR-017 §2.2 的欠账仍在）。
  ✅ **commit 1 = 移除 + 硬化**（已完成）：移除 **15** 个死/误导符号（`on_exit`/`on_entry`/`then()` 三件套/`state_changed`/`tick_state()`/`is_built()`/三宏/`state_def::parent`+`friend`）+ `current_state()` → **`entry_state()`**（字段同步 `entry_state_`）；硬化 3 项：① `entry_state_` **未在 ctor 初始化列表**（读它是 **UB**）⇒ 已初始化 ② `set_entry(非 0 枚举)` ⇒ **`CHFATAL_EXCEPTION`**（此前**静默**的错误复位态）③ `states_[…]` **无边界检查**（越界 UB）+ `static_cast<uint8_t>` **静默截断**（≥256 的 target 指向错误状态）⇒ 枚举越界**显式拒绝**。⚠️ **保留 `transition_to()`**（主 spec 第 ② 条引用它 ⇒ 删它会**冻错主 spec**）。⇒ `tests/test_state_machine.cpp` 重写：原 3 个用例**都没有 context** ⇒ `ch_reg` 拿不到节点 ⇒ 断言的全是**编译期字段** ⇒ **零硬件覆盖**（「is_in check」把「陷阱存在」伪装成「功能正常」）⇒ 现改为走 `ch_device`+`Simulator` 断言**运行时**状态 + 编译期断言被移除的 API **不存在**（SFINAE 检测）⇒ **8 → 17 断言 / 4 → 5 用例**。
  ✅ **commit 2 = 状态守卫贡献 API + dogfood**（已完成）：新增 `sm.contrib(target, S, value)` + `sm.resolve_hold(reg)` / `sm.resolve_or(target, default)` ⇒ 框架只把各状态候选值合成**一条** select 链、**写入动作仍由用户持有** ⇒ ⇒ **`core/` 与 `ch_reg`/`ch_out` 的公开契约零变化**（capability 第 ① 条零 MODIFIED）。⇒ 两个 fixture 迁移为 dogfood：`uart_tx.cpp`（3 寄存器 + 2 输出）· `test_verilator_complex_e2e.cpp`（2 寄存器）⇒ **既有金标逐项不变**（`busy` 高 **3906** 拍 + `0xA5` 位序；`0x96` MSB-first 16 位 + 状态序列 + `bit_count` 复位）⇒ ⇒ **贡献 API 与手写链逐位等价**。
  ⚠️ **实施期实测的三条**（已写进 change 的 `design.md` §2.5）：① **失败机制**：`CHERROR`/`CHFATAL`/`CHREQUIRE` **只打日志** ⇒ 检出**必须**用 **`CHFATAL_EXCEPTION`**；② **编译期拒绝**不能用 `= delete` —— 被删除的调用在 SFINAE 语境下是**硬错误**（实测）⇒ **无法**写成自动化断言 ⇒ 改用「**无可用重载**」形态（`ch_in` 参与 `contrib` / 输出调 `resolve_hold` ⇒ 「no matching function」）⇒ 才有 **6** 条**可执行**的编译期断言；③ **析构函数默认 `noexcept`** ⇒ 析构期抛异常会 `std::terminate` ⇒ 须显式 `noexcept(false)` + 「展开期不抛」守卫。
  ⚠️ **判别力**：**变异 7/7 全被抓**（每条先确认编译成功）—— M1 贡献值中性化（**「假绿」的最后一道闸**）· M2 贡献值改错 · M3 `resolve_hold` 丢 hold 尾 · M4 `resolve_or` 忽略 default · M5 守卫取反 · M6 **`CHERROR` 冒充 `CHFATAL_EXCEPTION`**（证明「假安全网」被抓住）· M7 合成链 state 过滤失效。⚠️ **M4/M6 第一轮恒绿** ⇒ 定位到**两个真实缺口**：① `resolve_or` 的 default 在两个 dogfood 里**永远取不到**（4 态全被贡献）⇒ 补**只覆盖 1 态**的 DUT（`DefaultTailDut`）⇒ ② 相关 lambda **也**会因「未 resolve」在**析构**时抛 ⇒ **掩盖**被测的那条检查 ⇒ 补 `resolve` 隔离。⇒ `tests/test_state_machine.cpp`：**8 → 33 断言 / 4 → 8 用例**（含编译期断言 + **7** 条运行期 `REQUIRE_THROWS_AS`）。
  ⚠️ **护栏**：`scripts/verify_fsm_next_wiring.sh` 加**词法级** R3（闭包内禁 `contrib`）⇒ **12 → 14 fixture**（仍是「宁可漏报、不误报」方向，**未**扩成 contrib 语义分析）。
  **状态**：🟡 **实施完成，待验收与归档**。


- **2026-10-28 `io().X = value` 落在 `ch_in` 上的静默失效修复（`input-port-assignment-antipattern-fix-2026-10`）** → 修 **4** 处（`examples/spinalhdl-ported/uart/uart_tx.cpp`：`frame_start`×3 + `data`×1）⇒ 改成 `simulator.set_input_value(port, <纯整数>)`。
  ⚠️ **缺陷机制**：`ch_in` 的 `operator=` 只做 `CHERROR("Cannot assign value to input port!")` + **无任何赋值动作**（`include/core/io.h:236-240`）⇒ 端口保持未驱动 ⇒ 但**编译通过 / 运行不崩 / exit 0** ⇒ `run_all_ported_tests.sh` 判 PASS ⇒ **静默失效**。
  ✅ **A/B 实测证据**（`git show HEAD:<file>` 取出旧源、同一份 flags/link 命令编成 `/tmp/opencode/uart_tx_old`）：`Cannot assign value to input port!` **4 条 → 0 条**。
  ⚠️ **但 stdout 不变**（`uart_tx=1` / `busy=0` 恒定）—— 原因**不是**改动没生效，而是⇒⇒ **该 example 的状态机从未工作过**（独立立项 `.rddf/improvements/uart-tx-fsm-live-logic-2026-10.md`）：
  生成的 `uart_tx.v` 里 `uart_tx` = 常量 `1'b1`、`busy` = 常量 `1'b0`、状态寄存器 `q <= q`（**自环**）、`is_in(状态)` 的 4 个比较节点**零消费者**（死节点）。**根因** = `ch_bool`/`ch_uint` 的 `operator uint64_t()` **只对 const 节点返回真值**（`src/lnode/bool.cpp:44-49`）⇒ `if (ch_bool_expr)` 在**建图期恒假** ⇒ **无 else 的 `if` 分支体永不发射、有 else 的只发射 else**；而 `ch_state_machine::build()` 会**遍历所有状态**执行各自 `on_active` ⇒ 4 个状态都**无条件**写同一 `ch_out` ⇒ `ch_out::operator=` 是 `set_src(0,…)`（覆盖）⇒ **最后发射的 STOP 获胜** ⇒ 与实测逐字吻合。⚠️ 框架 `include/chlib/state_machine.h:34-38` **已文档化**这只坑（应使用 `transition_when`）⇒ 该 example 用的是**已文档化的反模式**（同型先例：`riscv-mini-cache-wrapper-live-logic-2026-10`）。
  ⚠️ **同一只坑的三种形态**（全仓扫描）: ① `if (ch_bool_expr)`（`uart_tx.cpp` **5 处**，examples 内**唯一**文件）；② `if (ch_uint == lit)`（同上 4 处）；③ **三元条件** `cond ? A : B`（`tests/test_verilator_complex_e2e.cpp:150` 的 `last_bit ? STOP : TRANSFER` ⇒ **`STOP` 不可达**，而该用例的断言是 `REQUIRE(sa == sb)` ⇒ 两后端**同构** ⇒ **parity 抓不到** ⇒ 又一实例印证「parity 通 ≠ 正确」）。
  ⚠️ **2026-10-29 订正**：上一条把 `tests/test_verilator_complex_e2e.cpp:119-170` 称为「**正确形态范例**」**不准确** —— 该 fixture **自身也有** last-wins 多驱动问题（`shift->next` 在 IDLE `:134` 与 TRANSFER `:153` **两处**都发射 ⇒ TRANSFER 后发射 ⇒ **覆盖 IDLE 的加载** ⇒ 「IDLE 载入 `data_in`」**永不生效**；`bit_count->next` 同理）⇒ ⇒ **正确形态需要 5 条纪律**（见下条）。
  ⚠️ **仍待 ADR 的 6 处**：`samples/stream_component_example.cpp`（4）+ `samples/stream_handshake_example.cpp`（2）⇒ 这两个 sample 在 `samples/disabled_samples.txt` 里、**当前连编译都不过**（归位条件 = `chlib::stream_fifo` 读使能外部化 ⇒ **公开 API 变更需 ADR**）⇒ 其整体结构届时重写 ⇒ 现在改没意义。
  ⚠️ **顺带登记的契约边界缺口（planner 议题）**：`uart_tx_example` 是 **main() 型**程序（非 Catch2）⇒ 运行护栏只查退出码，而 `example-assertion-quality` 只管「**examples 内的测试** MUST 断言语义输出」⇒ ⇒ **main() 型 example 的语义输出无人校验**（这就是本例「输出是常量」而一直 PASS 的原因）。
  **验收**：`run_all_ported_tests.sh` **28/28**；`run_all_samples.sh` **35/35**；`ctest -LE perf` **191/191**；9 个 `scripts/verify_*.sh` + 3 个 `--self-test` 全 exit 0；**计数不变**（`CTEST_TOTAL` 202 / `EXAMPLES_TEST_SOURCES` 17 / `verilator_e2e` 38 / non-perf 191）。


- **2026-10-28 输入端口驱动护栏可行性 spike（`input-port-driving-guard-2026-10`）** → **只出文档**（零代码改动）⇒ **决策门结论：通用状态型护栏关闭**（不是「做不到」，而是 ① **运行期方案诊断不可行动** + ② **语义判定缺承重件**（「从未被驱动」≠「应该被驱动」⇒ 需「必需端口注册表」）⇒ 且平规则在**必需的** per-TEST-CASE 粒度上**必然**误报 ⇒ **死结**）。
  ⚠️ **实测推翻候选 3 的「零误报」前提**（且比「不成立」更强）：**运行期完全无法识别端口身份** —— ① 节点名**全部** = `dut.unnamed_input`（`include/` 的 **641** 个 `ch_in` 声明**零**个带显式名字）；② `source_location`**全部** = `include/core/io.h:219`（端口类的默认构造点，**不是**成员声明行 ⇒ C++ 无法从默认构造反推成员位置）；③ 生成的 Verilog 顶层端口名 = `dut_unnamed_input` / `_1` / …（位置化无语义）⇒ ⇒ 候选 C 最多只能说「这个 DUT 有 3 个未驱动输入（宽度 32/1/4）」⇒ **开发者仍不知道该驱动哪个** ⇒ ⇒ **关闭**（修复它需 641 处声明改造 + Verilog 端口名变 ⇒ Verilator 缓存 key 变 ⇒ golden file 变 ⇒ 需 ADR + 全库级机械改动 ⇒ 成本 ≫ 收益）⇒ ⇒ **「哪些端口应该被驱动」这层判定：可行，但只在静态层可行**（C++ 成员名只在源码里）。
  ⚠️ **平规则「所有未驱动端口都报」是死结**（**结构论证，非测量**）：**per-TEST-CASE 是必需的粒度**（现有护栏头注释已述：文件粒度会让「一个 DUT 的驱动掩盖另一个 DUT」）⇒ 而只跑**写**路径的用例**理应**不驱动读通道（`araddr`/`arprot`/`arvalid`/`rready`）⇒ ⇒ **在必需的粒度上必然误报，在不误报的粒度上无效**。⚠️ **本 change 初稿曾给出一张「4 个 DUT 的未驱动端口计数」表，该表已被自查作废**（测量脚本的正则 bug：捕获首实参时用了 `[^,;)]+` ⇒ 该字符类排除 `)` ⇒ 对最常见的 `io().X` 形态只匹配到 `io` ⇒ 端口名全体错位）⇒ ⇒ **修正后的文件闭包实测是 4/4 个 DUT 的未驱动端口 = 0** ⇒ ⇒ ⇒ **关闭平规则的两条理由因此改为与该测量无关的更强两条**：① 运行期端口身份不可得 ⇒ 诊断不可行动；② 「从未被驱动」≠「应该被驱动」⇒ 缺「必需端口注册表」（规范层**已明文**要求，`openspec/specs/rv32i-isa-semantics/spec.md:60-87`：「不同端口的未驱动读值语义不同」）。
  ⚠️ **驱动藏在 helper / 宏**（全仓普查 `tests/`+`examples/`+`samples/` = **271** 文件）：`set_input_value(` 出现 **2557**（含注释；剥注释后 2542）｜ `TEST_CASE(` 调用 **1143** ｜ **文件作用域 helper 含驱动 29 个 / 213 处调用 / 15 个文件** ｜ `DUAL_BACKEND_TEST_PAIR` **186** 次（133 次驱动在 lambda 体内）｜ 6 个文件「驱动 100% 在 helper 里」｜ `io().X <<= ` **682** 处（其中落在 `ch_in` 上的 **187** 处 = wrapper 接线 ⇒ **不是缺陷**）⇒ ⇒ 只扫 `TEST_CASE` 体内会**全部误报** ⇒ ⇒ 现有 `verify_rst_n_wiring.sh` 的 `calls_driver()` 是可复用原型（但**不查实参** ⇒ 同 helper 驱动两个 DUT 会互相掩盖）。
  ⚠️ **顺手发现 10 处真缺陷**（`io().X = value` 落在 `ch_in` 上 ⇒ `CHERROR` + 端口保持未驱动 ⇒ **静默失效**）：`examples/spinalhdl-ported/uart/uart_tx.cpp:193,194,203,205` · `samples/stream_component_example.cpp:78,79,80,119` · `samples/stream_handshake_example.cpp:92,131`（**`tests/` 0 处**；端口方向**已逐处核实**均为 `ch_in`）⇒ **不需要**通用护栏 ⇒ 直接修即可 ⇒ 已立项。
  **推荐替代（分 2 个 change，均不实施于本 spike）**：① **事件驱动（git diff）增量检查** —— 只查**本次新增**的 `ch_in`（实测近 100 commit 的新增分布 = 92×**0** / 5×1 / 1×2 / 1×4 / 1×**85**〔一次性单源化重构 `e015c027`〕⇒ 典型负载 **0–2** ⇒ 成本趋零、误报趋零 ⇒ **半自动 + 人工确认** ⇒ 挂 PR 事件）；② **必需端口注册表**（逐端口的**未驱动读值风险**分级，不是布尔清单）+ 通用豁免机制（当前只有 `rst_n_guard` 一个特例）+ 「登记表 ⊆ 实际端口」交叉校验 ⇒ 可扩展现有 `verify_rst_n_wiring.sh`。
  **计数不变**：`CTEST_TOTAL` 202 / `verilator_e2e` 38 / non-perf 191 / `EXAMPLES_TEST_SOURCES` 17（本 change **零代码改动**）。


- **2026-10-28 riscv-mini 两个 cache wrapper 的组合逻辑真发射（`riscv-mini-cache-wrapper-live-logic-2026-10`）** → **修 bug**（无架构决策变更 ⇒ 不需要 ADR）。**根因**：`include/cpu/cache/{i_cache_prefetch,d_cache_write_buffer}.h` 用**普通 C++ `if`** 包裹 `ch_bool` 条件发射 RTL ⇒ `ch_bool` 有 `explicit operator bool()` ⇒ C++ `if` 拿到的是「**当前节点是否非零**」，而 `describe()` 在**建图期**执行 ⇒ 条件建图期恒为假 ⇒ **分支体从不发射** ⇒ `DCacheWriteBuffer::ready` / 两个 wrapper 的 `axi_valid`/`axi_addr`/`axi_wdata`/`axi_we` **恒为未驱动**（读到 0）⇒ 两个 wrapper **功能上是死的**（只能证明「不 SIGSEGV」）。
  ⚠️ **不止是 `if`**：只把 `if` 换掉 ⇒ `axi_addr`/`axi_wdata` **仍然未驱动**（驱动是**注释掉的**）且 `axi_we` **从未被驱动过** ⇒ 会发出「**地址 0、无写使能**」的 AXI 请求 ⇒ **比「恒未驱动」更危险**（下游可能把它当成一次合法事务）⇒ **10 个 `ch_out` 全部改为无条件驱动**（条件落在表达式的**取值**里）。⇒ **`ICachePrefetch` 的 AXI 主端改为转发内层**（内层 `ICacheSync` **本身**就是完整 AXI 主端 ⇒ 不在 wrapper 层重推导 ⇒ AXI 的「**VALID 不得等 READY**」纪律天然成立）⇒ 内层 cache 的 **5 个输入端口全部显式驱动**（此前全部未驱动 ⇒ `miss` 恒为冷 miss ⇒ hit/miss **不可区分**）。
  **判别力**：`examples/riscv-mini/tests/test_cache_smoke.cpp` 由 2 个用例重写为 **8 个用例 / 58 断言**、**双后端**（用仓内**共享**的 `DUAL_BACKEND_TEST_PAIR` 宏，不复制粘贴）⇒ 断言分三层：①「每个输出**跟随自己的输入**」（逐个输入 → 逐个输出，**不是**只断言「非零」）；②「`axi_valid` **不依赖** `axi_ready`」（AXI 纪律 ⇒ 堵住「静默丢写」）；③「**内层 cache 的 fill → hit** 路径」（`axi_resp_valid` + `axi_data` ⇒ 填充 ⇒ 再读同一块 ⇒ **hit** ⇒ `miss`→0 且 `data` 返回**缓存值**）⇒ 只有内层 5 个输入**真的**被驱动才会发生 ⇒ 这是「内层输入 MUST 被全部驱动」这条契约的**可执行**证据。⇒ **变异 7/7 全转红**（每条先确认编译成功）：M1 退回 C++ `if` / M2 `axi_addr`←常量 0 / M3 `ready` 条件取反 / M4 内层输入←常量 0 / M5 `axi_valid` 引入 READY 依赖 / **M6 去掉内层的块对齐** / **M7 给 DWB 的 `axi_addr` 错加块对齐**。⚠️ **M6/M7 为什么必需**：初稿的地址断言**全用已对齐地址** ⇒ 「对齐」与「不对齐」两种**相反**语义**给出同一个值** ⇒ **零判别力** ⇒ 断言改用**不对齐**地址（`0x80000042` / `0x2003`）⇒ M6/M7 各自转红。⚠️ **「8 个用例全绿」本身不证明 verilator 半边跑过**（fixture 在工具缺失时是 WARN + 跳过 ⇒ 跳过也全绿）⇒ **正向证据** = **断言数差**：verilator 在 PATH ⇒ **58 断言**；不在 PATH ⇒ **29 断言** ⇒ 差值 29 = verilator 半边 ⇒ 它真的执行了。
  ⚠️ **计划期草案有 3 处前提不成立**（已在该 change 的 `design.md` §8 逐条订正）：① 「MUST 用 `select(...)` 表达」**过窄**（布尔 AND 的自然写法是 `&` —— 框架已把 `&&` 标为 **deprecated**；`select` 的语义是「**值**多路选择」）⇒ spec delta 同步改为「组合表达式（`select` / `&` / `|` / `!` 皆可）」⇒ 否则会把**正确**的实现判为违规；② M4 的「**断开**内层驱动」转红**不确定**（未驱动端口读到的是**未定义值**）⇒ 改为「驱动改成**常量 0**」；③ 「根 `AGENTS.md` 有 `verilator_e2e` 计数锚点」**不成立**（`37` 只出现在**历史** NOTES 条目里 ⇒ 记录当时的真值 ⇒ **不可**改）⇒ **新建**一个 `VERILATOR_E2E_TOTAL` 锚点（值 38）+ `scripts/verify_test_counts.sh` 的**第 2 条**检查（⚠️ **为什么需要独立锚点**：给一个**已注册**的 target 加/删 `verilator_e2e` 标签**不改变** `CTEST_TOTAL` ⇒ 只改标签的话 `CTEST_TOTAL` 护栏**完全看不见** ⇒ 双后端覆盖会**静默缩面**；护栏自检：改成 37 ⇒ exit 1 / 改回 38 ⇒ exit 0 ✓）。
  ⚠️ **顺带消掉 3 条既有 warning**（2 处 `&&` deprecated + 1 处未用变量 `next_line_addr`）⇒ 两个改动文件**零 warning**；另删 `get_block_addr`（转发内层后**再无消费者** ⇒ ZERO-DEBT「无死代码」）与 `d_cache_write_buffer.h` 的**未使用 include**（`d_cache_complete.h`）。
  ⚠️ **如实登记的遗留债务**（backlog）：`DCacheWriteBuffer` **并不真缓冲**（直通式 ⇒ 名字 over-promise ⇒ `ready` 无背压语义 ⇒ `WriteBufferEntry buffer[4]` 在图里产生 **16 个死节点**，加 `ICachePrefetch` 的 3 个预取 `ch_mem` ⇒ 合计 **19 个**）；**`axi_resp_valid`（AXI B 响应）不被观察** ⇒ `ready` 只是 **W 握手成立**、**不是**「写已提交」；`DCacheWriteBuffer` **没有内层 cache、也没有读通路**（⇒ 根 `include/cpu/AGENTS.md` 原写「instance DCacheSync」是**假陈述**，已订正）；`ICachePrefetch` 的**预取缓冲**是死数据（真预取未实现）；⚠️ **内层 cache 的 `miss`(1 拍 `sread`) 与 `axi_addr`(当拍地址) 的 1 拍错位** —— 后果**不止**「多取一个 block」：内层的 fill 用**当拍** `index`/`tag` 写入 ⇒ 消费方在 miss 落定前换 `addr` ⇒ **上一个地址的数据被写进当前 entry** ⇒ **静默返回错误数据**；且**转发是「首次暴露」**（修复前顶层 `axi_valid` 恒 0 ⇒ 下游看不到内层 AXI 请求 ⇒ 该错位**不可达**）⇒ 契约侧已写入「读侧消费方 MUST 保持 `addr`/`req` 直到 `ready`」；`i_cache_sync.h:116` 的 `offset` 未用 warning **仍在**（属 cache 本体 ⇒ Non-Goal）。
  ⚠️ **对抗审稿第 1 轮 = REJECT**（2 BLOCKER + 7 SHOULD_FIX + 6 NIT）⇒ **全部处置完毕**（逐条留痕见该 change 的 `design.md` §8.8）：BLOCKER ① = delta 里引用了**自己的 change 名** ⇒ `verify_openspec_delta.sh` 的 **R1** 命中 ⇒ **CI 硬门必红** ⇒ 已删（路径订正理由改记 design.md）；BLOCKER ② = spec 的 `ready` 语义子句是**写**语义 ⇒ 字面命中**两个** wrapper ⇒ `ICachePrefetch`（读主端、无 `we`/`wdata`）**无法满足** ⇒ 会**冻错主 spec** ⇒ 已拆成**按组件分别适用**的两条子句。
  **计数**：`CTEST_TOTAL` **202 不变** / non-perf **191 不变** / `EXAMPLES_TEST_SOURCES` **17 不变**（无新测试文件）/ `ctest -L verilator_e2e` **37 → 38**（加 `verilator_e2e` 标签 ⇒ +1）。


- **2026-10-28 RV32I load 字节道语义（`rv32i-load-byte-lane-2026-10`）** → **含 2 行实现修复**（不是纯验证 change）。**修掉一个从未被文档化的缺陷**：`include/cpu/pipeline/stages/mem_stage.h` 的 `LB` 符号扩展用 `ch_uint<32>(4278190080_d)`（= **`0xFF000000`**，而**同行注释写 `0xFFFFFF00`**）⇒ 符号位只填到 bit31..24 ⇒ `lb` 返回 `0xFF0000C3`（应为 `0xFFFFFFC3`）。⇒ **改用框架已有的 `sext<32>` 原语**（interpreter / JIT / Verilog codegen **三后端都支持** ⇒ 不会造成双后端语义分叉）；`LH` **一并**改（`0xFFFF0000` 本来就对 ⇒ **逐位等价** ⇒ 既有 golden 零变化）⇒ 目的：一次消掉「**手写填充掩码**」这**一整类**错误（只修 LB 会把同型的 LH 掩码留在原地 ⇒ 与理由不自洽）。⚠️ **缺陷为何从未暴露**：`LB`/`LBU`/`LH`/`LHU` 在仓内的**唯一**用例依赖**仓外** riscv-tests 二进制（`lb.bin`）⇒ CI 中**全部 SKIP** ⇒ **有效覆盖为 0**。
  **判别性用例**：`examples/riscv-mini/tests/test_rv32i_soc_dual_parity.cpp` 新增独立 **20 字固件**（4× `ADDI` + 4× `SB` 造字 + 4× `NOP` + **8 条 load**）+ **12 项手推写回金标**（`design.md` §2.3，**禁**抄仿真输出）+ **编译期判别力护栏**（`static_assert(load_byte_lane_is_discriminating())`：钉死「4 个字节值两两不同且 bit7 全为 1」/「4 条 `SB` 覆盖 4 个不同车道」/「8 条 load 覆盖 4 字节道 + 2 半字道」）⇒ 判别力前提被钉死，**不会静默归零**。⇒ 断言三层：逐拍双后端**无掩码**全等（27 个顶层输出）+ 12 项写回序列**逐项**比对（**不去重**）+ 8 条 load 的**独立**断言（每条失败信息直接指向那条指令）+ 4 条 `SB` 的**车道对齐**断言。
  ⚠️ **实测推翻了提案里的一个前提**：提案 §2.1 假定「4 次 `SW` 到字节偏移能拼出 `0xA1B2C3D4`」—— **实测不成立**：`SW` 的 `funct3=010` ⇒ 字节使能是 `0xF`（**整字**）且其数据**不**按 `addr[1:0]` 移位（`rv32i_pipeline.h` 的 lane 对齐**显式排除** funct3=010）⇒ 4 次 `SW` **互相覆盖** ⇒ 实测 `[0x100] = 0x000000A1`、被读字退化成「1 个非零 + 3 个相同的 0x00」⇒ **判别力归零** ⇒ **造字 MUST 用 `SB`**。⇒ 该前提的推翻是**实施期**的（design.md §2.2 记录）。
  **变异 7/7 全被抓**（每条**先确认编译成功** ⇒ 否则跑旧二进制 ⇒ 假绿）：M1 byte 恒取 lane0 / M2 符号扩展写成零扩展 / M3 half 选择取反 / M4 `funct3` 分派漏 `LBU`/`LHU` / **M5 `LB` 掩码写回 `0xFF000000`（本次缺陷的回归锁）** / M6 `LH` 掩码写回 `0xFF000000`（对称钉住）/ **M7 造字用 `SW` 代替 `SB`**。⚠️ **M7 被编译期护栏**（`static_assert`）**先抓** ⇒ 比运行期转红**更强**；但「编译失败 ⇒ 跑旧二进制 ⇒ 假绿」⇒ 另**单独**把护栏中性化后验证**运行期亦转红**（首个失败 = 写回 #4 `0xFFFFFFA1` ⇒ 与手推值一致）。⚠️ **实测订正了一处初稿预测错误**：初稿称「M7 下 **#7**（`LBU@0x103`）**不红**」—— **错**：`SW` 的字节使能是 `0xF`（**整字**）且数据**不**按 `addr[1:0]` 移位 ⇒ 4 次 `SW` **末次整字覆盖** ⇒ `[0x100]` = `0x000000A1` ⇒ 车道 = `0xA1 / 0x00 / 0x00 / 0x00`（**不是** `…/0xA1`）⇒ lane3 = `0x00` ≠ 期望 ⇒ **#7 转红** ⇒ **M7 的实测转红项 = 全部 8 条 load（#4–#11）** ⇒ 已回 `design.md` §2.2/§2.3/§4 三处订正。⚠️ **核对方法**（比「看首个失败」更强）：Catch2 的 `REQUIRE` 在**首个**失败处**中止** ⇒ 只看测试输出**无法**核对「完整的转红项集合」⇒ 另用**探针**把 12 项写回值**全部** dump 出来做**集合比对** ⇒ 实测：M1 `#5,#6,#7` / M2 `#4,#5,#8,#9` / M3 `#8,#9,#10,#11` / M4 `#6,#7,#10,#11` / M5 `#4,#5` / M6 `#8,#9` ⇒ **初稿的其余 6 条预测与实测逐项一致**。⚠️ **#4 / #10 读的是基线车道/半字** ⇒ 对「车道/半字选择」维度**零判别力**（只能区分「整体错位」类变异）⇒ 同样如实登记。
  ⚠️ **顺带收口一个既有红**：`tests/test_verilator_complex_e2e.cpp` 的退休数金标 **17 → 16** —— ADR-048 D6 的 **`primed` 门控**（`if_stage.h`：复位后首个非复位周期结束前 `if_id_update_en` 被 `primed` 门掉 + `flush` ⇒ **填充期取到的那条指令不进 EX ⇒ 不退休**）落地时**只更新了它自己那个** SoC 用例（179 → 178），**漏了本用例** ⇒ 该断言自那时起一直红。⚠️ **归因**：`ctest -LE perf` 首轮跑出 `16 == 17` ⇒ 已用 `git stash` 实测确认在**本 change 之前**（HEAD `6d28264`）**同样失败** ⇒ 与本 change 的主题**无关**（该用例固件是 `addi/addi/NOP×3/add`，**零** `LB`/`LH`）⇒ 按 ZERO-DEBT「Red → fix immediately」顺带收口。
  **计数三者均不变**（用例进**既有** target ⇒ 无新测试文件）：`CTEST_TOTAL` **202** / `EXAMPLES_TEST_SOURCES` **17** / `ctest -L verilator_e2e` **37**。**验收**：单测 **13062 断言 / 6 用例**全绿（was 10859/5）；`ctest -LE perf` **191/191**；`run_all_ported_tests.sh` **28/28**；`run_all_samples.sh` **35/35**；8 个护栏脚本全 exit 0（其中 `verify_no_duplicate_rv32i_headers.sh` 的 C5 抓到了 `include/cpu/AGENTS.md` 的**行数锚点**漂移 6364 → **6383** ⇒ 已同步）。⇒ **`feat-rv32i-isa-completeness` ⑤ 收口** ⇒ ISA 语义边界（**不含** CSR / `ECALL`/`EBREAK` / `FENCE`，**不含**预测取指）**全部**落地；剩余三项**不在**任何仓内 capability 覆盖内 ⇒ 需**独立立项**。
  ⚠️ **`ctest -L perf` 10/11**（2326 s）：唯一失败 = `perf_regression`
  （`TC-08|regs=1000|verilator` 2338.13 → 3281.32 µs，比率 **1.403** > 阈 1.3）
  ⇒ **判定为环境漂移，非本 change**（五项证据）：① **perf target 零依赖 `include/cpu/**`**
  （`.d` 文件零命中）⇒ 本次唯一实现面 `mem_stage.h` **不在** perf 编译闭包内；
  ② **interpreter / jit 同档正常**（1.179 / 1.087）⇒ 真回归会波及全后端；
  ③ **verilator 绝对值几乎不随工作量变化**（2512/3089/3281 µs）⇒ 测的是**固定开销**
  （编译/进程启动/共享主机负载）**不是**逐拍吞吐；
  ④ **同二进制三次独立测量**：超阈**档位每次都不同**（regs=1000=1.759 → 全绿 → regs=100=1.862），
  同档离散度 **1.048–1.862** ⇒ **抖动**特征；
  ⑤ 与上一会话的失败**同型**（上次 `TC-08|regs=10|verilator`）⇒ **漂移档位不固定**。
  ✅ **已解决**：perf baseline 已在 2026-10-28 **重采集**（`perf-baseline-refresh-2026-10`
  ⇒ 3 次采样取逐行中位数 ⇒ `git_sha=0758fa0`）⇒ 见下方 2026-10-28 的 NOTES 条目。


- **2026-10-27 RV32I 取指 skid buffer + 填充期 `primed` 门控（`rv32i-fetch-skid-buffer-2026-10`，ADR-048）** → 一个 change、**两个 commit**（D13.1）：**C1** = 缺陷 A（停顿丢指令 ⇒ 1 级 skid buffer）、**C2** = 缺陷 B（填充期双装 ⇒ `primed` 门控 `valid`）。实现面只有 `include/cpu/pipeline/stages/if_stage.h` 一个文件（**不加任何顶层端口** —— ADR-046 D10 的 32 端口冻结；D12）。
  **新 capability 面**：`rv32i-commit-path` 的 **2 条 Requirement MODIFIED**（停顿契约**去例外** + 新增 Scenario「取指填充期 MUST NOT 把同一条指令装进流水线两次」+ 退休数基线 **188 → 179 → 178** 订正）。
  ⚠️ **实测推翻/补充了 3 处文档表述**：① **PC 回退不需要**（ADR-048 D3 的论证成立：停顿已冻结 `pc_reg` ⇒ 在途数据至多一条）；② 缺陷 B 的根因**不是**「建图期组合求值」而是 **`load_firmware` 的加载拍预填**（两后端对称）；③ **ADR 未记载的新事实** —— 停顿之后还有一次**重复装载**（同一 word 连装两拍）⇒ C1 的「救回 1 条」与「消掉 1 条重复」在计数上**相抵** ⇒ C1 单独**零观测面扰动**（退休数 179 / `non_retired` 20 / 写回序列 24 项全部不变），C2 才是 **178 / 21**（fill 段 2 → 3 拍）。
  **判别性用例**：SoC 级新增 `Rv32iSoc - FetchSkidBufferDiscriminating`（独立 24 字固件：首条**自依赖** `ADDI x16,x16,1` ⇒ 双装时 `x16 = 2`；停顿点之后放 **非 NOP** `ADDI x19,x0,0x5A` + `SW x19` ⇒ 未修时该指令**消失**；停顿后第一条 `ADDI x20` ⇒ 未修时被**写两次**）+ **word 序列不变式**（去重后 MUST 逐 4 递增 = 无跳号、无倒退）。组件级新增 **Batch 4 ×3**（`IfStage` 的 flush×skid 防御性契约 + `skid_pc` 对齐）进**既有** dual target。
  ⚠️ **组件级的判别力边界（如实登记）**：**只有 M4「删掉 flush 清空 skid」是组件级独有的**（流水线级不可达 ⇒ 与 ADR-048 D5 的预测一致）；M2/M3（排空）与 M5（`primed`）在组件级**抓不到**（`skid_valid` 是粘性的；组件用例不查 `valid`）⇒ 由 SoC 级抓。**M1（`skid_pc` 取 `pc_reg`）需要「停顿首拍填充」的场景**才对 pc 有区分度（Batch 4-c 因此增设）。
  **变异 6/6 全被抓**（每条先确认 `error:` = 0）：M1 SoC 1 + 组件 2；M2/M3 SoC 2；**M4 组件 2（SoC 全绿）**；M5 SoC 2；M6 SoC 1（`ta[0]` 的 `dbg_id_pc == 0x80000000` 钉住「只门控 valid」这个选择）。
  计数**三者均不变**（用例进既有 target）：`CTEST_TOTAL` **202** / `EXAMPLES_TEST_SOURCES` **17** / `ctest -L verilator_e2e` **37**。⇒ `feat-rv32i-isa-completeness` ④ 收口 ⇒ ISA 语义边界（不含 CSR/ECALL/FENCE/LB·LH、不含预测取指）**全部**落地。
  **对抗审稿 2 轮（预算用尽）**：第 1 轮 **REJECT**（1 BLOCKER + 2 SF + 1 NIT）—— BLOCKER = **spec delta 的退休数 NOTE 仍是实施前基线 179/20 + 冻结的 TODO** ⇒ 归档会冻错主 spec ⇒ 已回填为 **199 − 21 ⇒ 178**（行号 `:907-908`）并删掉过程性指令；2 SF = design.md §5.1 与实现漂移（32 字 vs 24 字等）/ §5.3 端口数 9 → 7；1 NIT = 组件级注释的手推值（`fetch_pc` 晚一拍 ⇒ 0x80000000）。第 2 轮 **APPROVE**（无 BLOCKER、无 SF）⇒ 2 条 NIT 同批处置 ⇒ 归档（**禁** `--skip-specs` ⇒ 主 spec 合并 **~ 2 modified**）。
  ⚠️ **`ctest -L perf` 10/11**：`perf_regression` 报 2 处（TC-08 **regs=10** 最小档）⇒ **判定为环境漂移，非本 change**：① perf 目标**零**依赖 `include/cpu/**`（无 include、`.d` 零命中）⇒ 本次唯一实现面 `if_stage.h` **不在**编译闭包内；② regs=100/1000 的比率仅 **1.06–1.15×**（逐拍吞吐几乎不变）；③ 劣化集中在 `build_us`（**5198 → 16220 µs**，JIT 编译/进程启动）；④ 同二进制二次测量 verilator 行 3070 → **2734 µs**（**掉回阈值内**）⇒ 抖动。✅ **已解决**：perf baseline 已于 2026-10-28 重采集（`perf-baseline-refresh-2026-10` ⇒ `git_sha=0758fa0`）。


- **2026-10-27 RV32I 子组件 dual-backend 覆盖补齐 Batch 2/3（`dual-backend-rv32i-integration-2026-10`）** → 在**既有** `tests/test_rv32i_pipeline_behavior.cpp` 追加 **3** 个 `DUAL_BACKEND_TEST_PAIR`（Batch 2 ×2 = `IfIdPipelineReg` 传输 / flush；Batch 3 ×1 = `BranchPredictor` BNT）⇒ 该文件 **13 → 16** dual pair / **26 → 32** 用例。**机制更正（推翻了 roadmap / plan T6 的风险画像）**：所谓「`IfIdPipelineReg` clk-spike」**不存在** —— 该组件的 `clk` 是**死端口**（`rv32i_pipeline_regs.h:190` 声明了它，`describe()` 从不读）⇒ 寄存器推进靠**隐式时钟**，而隐式时钟的 dual 能力已由 `tests/test_dual_backend_clock.cpp` 证明；`BranchPredictor` 纯组合 ⇒ 真实风险只剩「**输入端口漏驱动读到未定义值**」（`AGENTS.md §ANTI-PATTERNS`）。
  ⚠️ **第 1 轮 critic 抓到 1 个真 BLOCKER**：Batch 2-b 在**第 1 拍前**只驱动了 6/7 个输入端口（`flush` 到第 2 拍才驱动）⇒ 违反本 change 自己声明的「逐个显式驱动」纪律，且比被重写的原用例（`test_rv32i_pipeline.cpp:106` 有驱动 `flush=false`）**倒退**；补驱动后仍全绿 ⇒ 证实是**纪律**违反而非可观测缺陷。第 2 轮 **APPROVE**（2/2 预算用尽）。
  ⚠️ **变异 3/3 全被抓**（M1 flush 分支反向 / M2 `predict_error` 恒 0 / M3 漏驱 `if_instr_valid`；每条先确认编译成功），**但 M3' 实测零判别力**（删掉 Batch 2-b 的 `flush=false` 驱动仍全绿）⇒ 如实记录：**「未驱动端口」没有通用变异判别力**（当期望值恰好等于未驱动时读到的值时，变异不转红；M3 能转红只是因为它的期望值是 1 ⇒ **运气**）⇒ 这一类缺陷只能靠**端口驱动表逐条核对 + 代码评审**兜住 ⇒ 印证 `AGENTS.md §ANTI-PATTERNS` 里「**未驱动端口没有通用变异判别力**」的登记（`verify_rst_n_wiring.sh` 只覆盖 `rst_n`；2026-11-03 起另有「新增端口事件驱动检查」+「必需端口登记表」两条护栏，但都**只列/只覆盖已登记的两类风险**，不改变这条结论）。
  **无 spec 变更**（`.openspec.yaml` 显式声明 `skip_specs: true` ⇒ 归档用 `--skip-specs`，符合「只有显式声明 no spec changes 的 change 才可用该标志」）⇒ `openspec/changes/archive/2026-10-27-dual-backend-rv32i-integration-2026-10/`。**计数三者均不变**（用例进**既有** target）：`CTEST_TOTAL` **202** / `EXAMPLES_TEST_SOURCES` **17** / `ctest -L verilator_e2e` **37**。**验收**：单测 62 断言 / 32 用例全绿；`ctest -LE perf` **191/191**；`run_all_ported_tests.sh` 28/28；`run_all_samples.sh` 35/35；8 个护栏脚本 exit 0。⇒ **`objective-rv32i-e2e` 的 Go 判据 6/6 全部达成 ⇒ `status: active` → `completed`**（判据 5 = 本 change 归档；判据 6 = ISA 语义边界，2026-10-27 达成）。


- **2026-10-27 RV32I 流水线接数据前推（`rv32i-forwarding-decision-2026-10`，ADR-047）** → 新 capability **`rv32i-data-forwarding`**（**5** 条 Requirement：最新值 / 档位与时间对齐 / 源选择可单测 / 不成环 + 负向对照 / 证据 MUST 判别），它是**距离矩阵的唯一权威**（其它 capability 与文档 MUST 引用、MUST NOT 自述）；4 个 capability 同步 MODIFIED：`rv32i-isa-semantics`（`JALR` 的 `rs1` MUST 取 EX 级**最新值** ⇒ 旧「不依赖前推」条款作废）、`rv32i-commit-path`（load-use 停顿的**前提**从「无数据前推」改写为「档位 `1` **保守地不覆盖** load」，且消费者 MUST 读**新值**）、`rv32i-canonical-home`（数据 mux 归属 + 档位语义 + 源选择在组件内部）、`verilator-rv32i-e2e`（既有 fixture 的 NOP 间隔 **MUST NOT** 被当作前推正确性的证据；「无掩码逐拍比对」MUST 列端口清单）。**变更面**：`include/chlib/forwarding.h`（`ForwardingMux` 新增 `is_jump`/`jump_result` 端口 + 函数式 `forward_select<>` 同步）、`include/cpu/pipeline/hazard_unit.h`（删 5 个预留输入端口 + 前推判定补 `& !ex_is_load` 门控 + 修假注释）、`include/cpu/pipeline/rv32i_pipeline.h`（mux 实例 + 档位 select **打一拍** `fwd_a_d1`/`fwd_b_d1` + 3 个数据源 + **D11 读点旁路** `wb_bypass_hit_a/b` + 删 `id_stage` 输入的双驱动）、7 个 `HazardUnit`/mux 实例化点补 `ex_is_load` 驱动。
  ⚠️ **距离 3 是「此前就存在」的缺陷，且双后端 parity 抓不到**：`id_stage.h:255` 的 `idex_rs1_data` 锁存的是寄存器堆的**组合读** ⇒ ID→EX 锁存沿与 WB 写回沿**同沿** ⇒ 距离 3 的依赖读**旧值**；Verilog 侧**同构** ⇒ 两后端**一致地错**（既有 108 字固件用 3 条 NOP = 距离 4 恰好躲开，故该缺陷从未被文档化）⇒ 本 change 用**寄存器堆读点的 WB→ID 组合旁路**消除，靠**判别性固件**抓（期望值手工推导 + 反向期望，MUST NOT 抄仿真输出）。
  **验收**：`ctest -LE perf` **191/191**；`ctest -L perf` **11/11**（1857 s）；`run_all_ported_tests.sh` **28/28**；`run_all_samples.sh` **35/35**；7 个护栏脚本全 exit 0；**变异 6/6 全被抓到**（去掉打拍 / 交换档位 1-2 数据源 / 漏 `& !ex_is_load` / 档位 1 忘接 `link_value` / 去掉 D11 旁路 / 函数式接口漏接 `is_jump` —— 每条先确认**变异后仍编译成功**，否则跑的是旧二进制 ⇒ 假绿）。**对抗审稿**：第 1 轮 **APPROVE_WITH_CONDITIONS**（`review_profile: plan, build` 两档一致，`mergeable: yes` / `scope_exceeded: false`，**无 BLOCKER**）⇒ 按评审预算（只有 BLOCKER 触发返工与复审）**不发起第 2 轮**，4 条 SHOULD_FIX + 2 条 NIT 在同批 commit 内 CLOSED。**`CTEST_TOTAL` 202 不变**：判别性固件加在**既有** target `test_rv32i_soc_dual_parity`（独立固件 + 独立 TEST_CASE）⇒ 无新测试文件 ⇒ `EXAMPLES_TEST_SOURCES` 17 与 NOTES 算术链**均不变**。
  ⚠️ **仍未消除**：load-use 停顿（3 拍）与「停顿丢弃消费者之后第一条指令 ⇒ 固件 MUST 让它是 NOP」是**并列**的既有约束，归下游 **T5 取指 skid buffer**；「档位 1 覆盖 load」= V2 独立立项；`riscv::ForwardingUnit` 与 `chlib::ForwardingMux` 的合并不在范围。
  ⚠️ **CLI 版本漂移（与本 change 无关）**：`openspec validate --specs --strict` 在 **1.14.3** 下对本 change 触及的 4 个 capability 新增「Requirement > 500 字符」warning（仓库钉 **1.4.1**，该规则不存在；CI **不跑**该命令）⇒ 看到时先确认 CLI 版本。


- **2026-10-26 AXI 互连层全路由（`axi4-interconnect-routing-2026-10`）** → 新 capability `axi-interconnect-routing`（**6** 条 Requirement），管辖**互连侧**（4×4 crossbar + 2×2 matrix）：**路由锁存**（AW/AR 握手当拍锁存目标 slave，写读各自独立）+ **16 对 / 4 对全扇出**（AW/W/B/AR/R 五通道全路由 —— 此前 `m1-3` 的 `wready/arready`、`s1-3` 的 AR/B/R、`m0-3` 的 `rresp` **全部零赋值** ⇒ 3/4 的 master 与 slave 之间**根本不通**）+ **AW/AR 独立仲裁**（此前读写共用一套 grant）+ **编译期可配置地址窗口映射**（`AxiAddrWindow` + `Map` 模板参数；默认映射与旧硬编码 `awaddr >> 30` / `awaddr >> 31` **逐位等价**）+ **互连层自应答的 DECERR error responder**（写：`bvalid` 是**寄存器**且保持到 `bready`；读：AXI4 Full `arlen+1` 个 beat / AXI4-Lite 恒 1 个 beat）+ **低有效 `rst_n`**（互连层不再「纯路由」，状态 MUST 由组件级复位清零 —— `Simulator::reset()` 不委派 backend ⇒ 这是唯一两后端一致的中途复位机制）。
  **变更面**：`include/axi4/axi_interconnect_4x4.h`（520 → **1094** 行）+ `include/axi4/axi4_lite_matrix.h`（333 → **544** 行，接近重写）+ 新增 `include/axi4/interconnect_common.h`（两个互连组件共用的地址窗口类型 + 编译期合法性校验）+ 新增 `include/axi4/axi_resp.h`（`AxiResp` 的**唯一权威**定义 —— 此前 `axi4_full.h` 与 `axi_interconnect_4x4.h` 各有一份逐值相同的副本，且后者的 include guard 宏名不同 ⇒ 那个 guard **永不可能碰撞**，是死 guard）+ `examples/axi4/{phase3a_complete,axi_soc_example}.cpp` 接线 + 2 个新测试文件。
  ⚠️ **响应载荷也按在途标志门控**（`m*_bresp` / `m*_bid` / `m*_rdata` / `m*_rresp`）—— 否则本 master 没有在途事务时仍会镜像某个从设备的当前值（可能是**另一个 master 正在用**的那个）⇒ 表面上像「响应串到了别人身上」（契约：响应 MUST **只**出现在发起它的 master 上）。
  ⚠️ **默认映射把地址空间铺满 ⇒ DECERR 在默认配置下不可触发**（每个地址都命中恰好一个窗口）⇒ 测 DECERR MUST 用**非默认映射**实例化（测试里的 `SparseTestMap`：4×4KiB / 2×4KiB 窗口）。
  ⚠️ **`examples/axi4/phase3a_complete.cpp` 此前只构建设计、不跑仿真** ⇒ AXI-Lite 链路从未被验证过；现补上**协议合规的内部 AXI4 Full master**（AWVALID / WVALID 各自保持到握手 —— 旧写法同拍拉高，而下游 converter 与 slave 都是**相位分离**的 ⇒ 同拍 AW+W 的 W 永不被接受）+ 写/读回**数据断言**（写 0xAB → 读回 0xAB）；同时修掉 `io().done` / `io().rdata` 被 `<<=` **双驱动**的缺陷。
  **验收**：`test_axi_interconnect_4x4` **46/46**（23 对 × 2 后端，474 断言 × 2）、`test_axi_lite_matrix_2x2` **34/34**（17 对 × 2 后端，170 断言 × 2）；`ctest -LE perf` **191/191**；`ctest -N` = **202**（+2）；`run_all_ported_tests.sh` **28/28**；`run_all_samples.sh` **35/35**；`scripts/verify_rst_n_wiring.sh` exit 0（两个组件已加入 `COMPONENTS_W_RST_N` 清单）。
  **critic 对抗审稿 2 轮**：第 1 轮 **REJECT**（2 BLOCKER + 4 SHOULD_FIX + 5 NIT）→ 第 2 轮 **APPROVE_WITH_CONDITIONS**（条件项 + 4 NIT 同批处理）。两个 BLOCKER 都是**规格缺口**导致的真缺陷，`inflight` 语义因此被写进 capability：① **未映射地址的多 beat 写永久死锁**（`err_w_valid` 在**第一个** W beat 就置位 ⇒ 后续 beat 永不被接受 + B 在 `wlast` 前发出）⇒ 改为「`err_w_remaining` 记**当前拍之后**还需的 beat 数，逐拍递减，BVALID 只在末拍后置位」；② **幻影 AW / AR**（正向转发只吃当拍 grant、**没吃** `!active` 门控 ⇒ master 在途期间举起的下一笔 `awvalid` 被转给 slave 并被接受，而互连侧 `awready=0` ⇒ **双向永久死锁**）⇒ 正向转发补门控，并把该条款写进 spec。**变异验证 12/12**（脚本 MUST 校验编译成功 —— 编译失败的变异会跑旧二进制 ⇒ 假绿）。⚠️ **测试盲区教训**：`write_txn`/`read_txn` 此前**恒 `len = 0`** ⇒ 多 beat 路径与 `wlast` **零覆盖**；「幻影」用例初版只有**负向半面** ⇒ 一个把请求**永久丢弃**的实现同样能通过 ⇒ 已补 liveness 半面。
  **状态**：✅ **2026-10-26 已归档**（`openspec/changes/archive/2026-10-26-axi4-interconnect-routing-2026-10/`）—— 主 spec `openspec/specs/axi-interconnect-routing/spec.md`（**6** 条 Requirement，含 `## Purpose` 长期契约 + 「本 capability 的由来」段）。


- **2026-10-24 RV32I 单源化收敛（`rv32i-canonical-convergence-2026-10`，ADR-046 D1–D12）** → `include/cpu/` 成为 RV32I 微架构的**唯一权威**，`examples/riscv-mini/src/` 从 **32** 个头收敛到 **1** 个（只剩 SoC 顶层 `rv32i_pipeline_top.h`，ADR-046 D1 类别 1 / D3 #15）。**变更面**：① **删 17 个死头**（12 个零 incluer + 5 个传递性死，与 ADR-046 §1.4 的手工核实清单完全吻合）；② **提升 10 个**到 `include/cpu/`（`pipeline/` 8 个 + `cache/` 2 个；`rv32i_core.h` → **改名** `hazard_detection_unit.h`，ADR-046 D8；namespace 保持 `riscv`）；③ **删 4 个同名双副本**的 example 副本；④ **消除反向依赖**（根 `tests/CMakeLists.txt` 的 6 处 `-I` + 6 个根测试 TU 的 `#include`）；⑤ 新护栏 `scripts/verify_no_duplicate_rv32i_headers.sh`（**6 条检查** + 期望条数豁免表 + stale 检查 + **`--self-test` 自测**（**44 个 fixture** ⇒ 断言每条判据各自有判别力））。⚠️ C4 的**安全属性**（绝不把活头判死）实现为「两证据源都判无 includer **且源② 可信**」才判死。**第六轮审稿后源① 整体重写**：不再用 ~420 行手写 include 解析器（5 轮审稿每轮都在它身上找到新洞，且本文件已记录同类教训 —— `verify_example_assertion_quality.sh` 的自研 C 子集分析器「不可能被完全闭合」），改为 **basename 原文提及**搜索：某文件里出现 `foo.h` 这个字符串 ⟺ 它**可能** #include 了该头（引号/尖括号/宏 `#include HDR`/续行/仓库根相对路径/`-I` 差异一律覆盖）⇒ **不存在「解析失败」状态** ⇒ 只可能漏报。代价如实：注释或文档提到死头名字即判活（**漏报方向**）。⚠️ 三个必需细节：(a) **自身提及按文件归属排除**（`/** @file foo.h */` 在本仓 31 个头里 29 个存在 ⇒ 不排除则每个头恒活、C4 完全失去判别力；且 MUST 按**文件**判，不能用「整仓次数 > 自身次数」—— 续行拼接会改变行数 ⇒ 两侧口径不同会误杀活头）；(b) 续行按 **C++ 语义零插入拼接**（删 `\` 与换行、其余原样连接 —— 插空格会把 `be` + `ta.h` 拼坏 ⇒ 活头被判死），且续行状态**按文件重置**、文件末尾的悬空续行**仍参与判定**；(c) 扫描面 fail-closed：仓库出现扫描面**之外**的 C/C++ 扩展名 ⇒ 违规，且 awk 实际馈入的 TU 数 MUST == 扫描面文件数（崩溃/少读 ⇒ 违规）。**源② 可信** ⟺ 存在 `.d` 证据**且**没有「**非本树构建**」的 `.d`（仓库被移动 ⇒ `.d` 记旧绝对路径 ⇒ 整文件跳过并降级为保守模式）；`.d` **不按 target 名过滤**（target 名抽取有盲区 ⇒ 过滤会误杀活头），且与源① **同口径只比 basename** ⇒ 上一版的「前缀剥离把 root 当正则」整类缺陷**结构性消失**（无正则参与路径处理）。另：perf baseline 新增守恒护栏 `scripts/verify_perf_baseline_anchors.sh`（C1 行集 / C2 锚点 / C3 变松披露；已挂 CI 两处 job，PR 比 base branch）⇒ 护栏自带 **`--self-test`（15 项断言）**，因为它在开发中**实测暴露过 3 个真缺陷**（① heredoc 后残留的 `RC=$?` 把退出码覆盖回 0 ⇒ 违规只打印 CI 却见 PASS；② 披露判定曾用「三个子串各自出现」⇒ note 里任何无关文字提到该三元组都算「已披露」⇒ 删掉披露表的行不会被发现；③ `note_restored` 曾是**降级逃逸口** —— 加一个 JSON 字段就能把 PASS 锚点永久摘掉（而 `perf_regression.cpp:179` 的 `if (base <= 0.0) continue;` 会让它永远退出比较集合）⇒ 现改为「带该标记的行 MUST 断言取值与基准**逐字相等**」）⇒ 三者都由 fixture 钉住（变异验证：退回任一缺陷 ⇒ 对应 fixture 转红）。⚠️ 阈值**从 `perf_regression.cpp` 读出**（不硬编码副本 ⇒ 消除漂移风险）；披露表的 `old=/new=/ratio=` **数值**与实际比对（写错也算违规）。⚠️ CI 的 `git fetch` 失败 ⇒ **硬失败**（去掉 `|| true`）：否则脚本走「ref 解析不到 ⇒ ::warning + 跳过」路径 ⇒ 闸门在 PR 上**静默失效**而 CI 仍绿。⚠️ push/schedule 事件下基准 = `HEAD` ⇒ **自比恒过** ⇒ 闸门只在 PR 事件生效（脚本会打印 notice 明示）。C5（文档一致）改为 **fail-closed**（表被清空 / 计数被删 ⇒ 违规）。
  **⚠️ 关键裁决（ADR-046 D3 #14 与 D5 实测互斥）**：`hazard_unit.h` 的两版**语义不同**（lib 版禁用数据 mux，example 版启用）⇒ 把 mux 搬进 lib 版**实测 5 个 target 直接红**（`FATAL: Cycle detected in IR graph during topological sort`，`top.ex_stage._lt_lt`；`git show bf78367` 证明那是 2026-04-15 的消环事故记录，**不是**臆测）⇒ 「删 example 副本 + 消费者重指 lib」= 对 3 个 example 消费者**功能回退**（它们确实断言 `rs1_data == 42 // 前推后的数据`）。⇒ **裁决**：数据 mux 拆到**既有的** `chlib::ForwardingMux`（`include/chlib/forwarding.h`，档位语义与原 mux **逐档等价**：0→REG / 1→EX / 2→MEM）⇒ `HazardUnit` 保持唯一一份且不带 mux、**零新增组件**、**断言值不变**；3 个测试改用组合 DUT（`examples/riscv-mini/tests/forwarding_dut_fixture.h`）。⚠️ **D5 悬置的问题仍未裁决**（lib 流水线是否接上数据前推 —— 仍是「不接」）。
  ✅ **后续状态（2026-10-27）**：D5 已由 **ADR-047** 裁决（「接」）⇒ lib 流水线**已接**
  数据前推（mux = 既有 `chlib::ForwardingMux` + 档位 select 打一拍 + 档位 1 的源选择
  收进 mux 组件内部）⇒ 本条保留为**当时的裁决记录**。
  **护栏的判据边界（如实声明）**：**硬死头**（零消费者）判定用**两个独立证据源**（源① basename 原文提及 + 源② 编译器 `.d`）⇒ 只在两者**都判无 includer 且源② 可信**时判死（**保守**：只漏报，不把活头误判成死头）。⚠️ 源① **不做 include 形态识别** ⇒ 没有「未识别形态」这回事（宏 / 根相对 / 续行 / `-I` 差异一律覆盖）；代价是**注释或文档里提到死头名字即判活**（漏报方向，可接受）。⚠️ `.d` **不按 target 名过滤**（target 名抽取有盲区 ⇒ 过滤会误杀活头）也不按仓库路径过滤，而是**整文件跳过**「非本树构建」的 `.d`（仓库被移动 ⇒ 记的是旧绝对路径）⇒ 源②不可信 ⇒ 不判死。⚠️ 「源码有 includer 但无 TU 编译它」（可能是**传递性死**，也可能是 target 名抽取盲区）**只警告、不违规** ⇒ 永不产生「删掉活头」的错误指引。**传递性死**本身不覆盖。⚠️ **扫描面边界由 2 条 fail-closed 探针守着**（仓库出现扫描面外的 C/C++ 扩展名 / 源① 实际馈入的 TU 数 ≠ 扫描面文件数 ⇒ 违规）。⚠️ **扫描面的 prune 列表 MUST 只含「第三方 / VCS 元数据」+「构建输出目录」**，且构建输出目录 MUST 用**纯内容**判定（实测判据：含 `CMakeCache.txt`，**与目录名无关**）⇒ **不可**只按**目录名前缀** prune（`build*` 这类 glob 会连带 prune 掉 `buildtools/`、`builder/`、以及本仓真实存在的 `openspec/specs/build-cpp-standard/` 这类**非构建目录** ⇒ 那里的消费者既不被扫到、也不被探针报出 ⇒ 活头会被误判成死头 ⇒ **安全属性失效**；反过来名字锚定 ⇒ `cmake -B out` 这类合理布局里的生成物会被探针报成「扫描面之外」⇒ CI 被无关布局阻断）。⚠️ **豁免 stale 检查的方向 MUST 正确**：「已有消费者」只能由**真 include 证据**（`.d`）**且必须是当前的**证明 —— 当前性 = ① 源文件**仍存在** ② 源文件**仍 `#include` 它**（⚠️ 比对对象是 include 的**操作数**（引号 / 尖括号内的文本，取最后一段 == basename）：只查「文本提及」连注释也算证据；只查「行首是 `#include` 的整行」则行尾注释里的提及仍被当成证据；⚠️ **已知误报向量**：`#if 0` / `#ifdef` **非激活区**里的字面 `#include` **仍被计入证据**（预处理语义不在判据内；真修需嵌套 `#if`/`#else` ⇒ 否决；实际行为由 fixture ⑨h 钉住））③ `.d` **不早于该源文件**（阈值 = 0：`.d` 由预处理阶段写出，与源文件 mtime 常常**同秒** ⇐ `g++ -MD` 实测 ⇒ 硬阈值「≥ 1 秒」必然漏判；且用**显式时间差**而非裸 `-nt`：macOS bash 3.2 只比秒级 st_mtime；`.d` 是**累积**产物，TU 被删后残留 ⇒ 「出现过」≠「现在有」）⇒ 任一不满足 ⇒ **只警告**；源① 的「原文提及」同样**只警告**、不得报违规（否则注释里提到头名即假违规，且错误信息会指示删豁免行 ⇒ 移除后护栏报「硬死头 MUST 删除」⇒ 诱导删掉 ADR-046 D10 **冻结**的 C3 DUT）。
  **状态**：✅ **2026-10-25 已归档**（`openspec/changes/archive/2026-10-25-rv32i-canonical-convergence-2026-10/`）—— 主 spec `openspec/specs/rv32i-canonical-home/`（6 条 Requirement）+ `openspec/specs/perf-test-isolation/` +1 条；13 轮对抗审稿（第 6/7/8/9/12 轮 REJECT、第 10/11 轮 APPROVE_WITH_CONDITIONS、**第 13 轮 APPROVE**）。
  **验收**：`ctest -LE perf` **188/188**；`ctest -L perf` **11/11**（2116 s，2026-10-25 实测）；`run_all_ported_tests.sh` **28/28**；`run_all_samples.sh` **35/35**；7 个护栏脚本全 exit 0（含新增的 `verify_perf_baseline_anchors.sh` 及其 `--self-test` 15/15、`verify_no_duplicate_rv32i_headers.sh --self-test` 44/44）；`ctest -N` = **199**（测试数不变 —— 纯结构收敛）。
  **⚠️ 仍未覆盖的形态（如实声明）**：根 `tests/CMakeLists.txt` 把 **example 目录下的源文件**编进库测试 target（当前 1 处：`test_csr_unit` 编 `examples/riscv-mini/tests/test_csr_unit.cpp`）—— 这是「库 → example 反向耦合」的**第三种形态**（前两种是反向 `-I` 与反向 `#include`，两者已被护栏 C2/C3 覆盖）⇒ 本 change **不覆盖**它（属测试归属问题，非微架构单源化）⇒ 已登记待独立 change 处理。



## 杂项（无日期条目）

- **Test counts (single source of truth — re-verify before quoting in PRs/docs)**
  - **249 CTest tests registered** as of 2026-11-04 (post `hierarchical-rtl-emission-2026-11`: was 248, **+1** — `test_hierarchy_verilog`（层次化 RTL T3-④ 的层次发射判据（**第一部分**）：三层 ⇒ 3 module + 2 实例化 · **全 inline ⇒ 与扁平逐字节相同** · clock/reset 分开判 + 向上传导 · 零跨 module assign · 确定性 · 错误模型（校验先于 I/O ⇒ 不留半套产物）· **1 个** ctest 条目 + 4 TEST_CASE / 40 断言）). 历史：post `hierarchical-rtl-emitter-split-2026-11`: was 247, **+1** — `test_verilog_module_emitter`（层次化 RTL T3-③ 的 emitter 拆分判据：`verilogwriter` 委托给 `ModuleEmitter` + `make_flat_module_view` 且**逐字节相等** · 时钟/复位名参数化覆盖**每一处** `always_ff` · **1 个** ctest 条目 + 2 TEST_CASE / 11 断言）). 历史：post `hierarchical-rtl-analysis-2026-11`: was 246, **+1** — `test_hierarchy_analysis`（层次化 RTL T3-② 的分析层判据：两层 / 三层 / inline 折叠 + 悬空输入冒泡 / `owner == nullptr` 归顶层 / 实例名多段路径 / 三条前置校验 / 三类 fail-closed；4 份 golden 逐字节比对 + **1 个** ctest 条目 + 11 TEST_CASE / 87 断言）). 历史：post `hierarchical-rtl-granularity-declaration-2026-11`: was 245, **+1** — `test_component_granularity`（层次化 RTL T3-①c 的粒度判据：类级 × 实例级三组合 · `ch_layer` 四档（②继承 / ③实例处给名 / ④ForceLayer 回退）· `ch_inline` 覆盖 · `Granularity` 总开关 · **无 active parent 处装配仍按声明成层** · 三个策略枚举的默认值 · **1 个** ctest 条目 / 5 TEST_CASE + 7 条 `static_assert`）). 历史：post `hierarchical-rtl-ownership-fix-2026-11`: was 244, **+1** — `test_component_ownership`（层次化 RTL T3-①b 的归属判据：成员 `ch_reg` / 成员 `ch_module` 的归属 · 作用域配平 · `ch_device<Rv32iPipeline>` 不 SIGSEGV · 跨 ctx 守卫两支 · env ctx 为空时推迟 build · io.h 四处方向守卫 · ctx 级节点无归属 · **1 个** ctest 条目 + 8 个 TEST_CASE / 76 断言）). 历史：post `hierarchical-rtl-naming-fix-2026-11`: was 243, **+1** — `test_component_naming`（层次化 RTL T3-①a 的命名判据：深度 ≥3 无重复前缀 + `local_name()` / `module_type_name()` 两个命名维度 · **1 个** ctest 条目 + 编译期 fixture 护栏 `scripts/verify_component_naming.sh`）). 历史：post `wide-shl-truncate-word-carry-2026-11`: was 242, **+1** — `test_wide_shl_dual`（`bv_shl_vector` 的跨 word 进位方向反了 + 漏左移量 ⇒ 多 word 左移产生虚假高位 / 丢进位，Verilog 侧正确 ⇒ 两后端分歧；1 个 dual pair）). 历史：post `mux-slot-width-preservation-2026-11`: was 241, **+1** — `test_mux_width_dual`（`instr_mux::eval` 用拷贝赋值把槽位宽度压窄的根因修复，1 个 dual pair + ctest 的 `FAIL_REGULAR_EXPRESSION` 抓越界日志）). 历史：post `dual-backend-parity-route-c-rv32i-arch-2026-11`: was 240, **+1** — `test_rv32i_arch_dual`（路线 C 第 3 批：`riscv::Rv32iPc` · `ch::chlib::Clint<1>` · `riscv::CsrBank` 三个**含时序状态**的体系结构层组件，**4** 个 dual pair）). 历史：post `chlib-arbiter-buildtime-eval-fix-2026-11`: was 239, **+1** — `test_stream_arbiter_lock_dual`（ADR-065：`stream_arbiter_lock` + `round_robin_arbiter` 两处「建图期求值」缺陷修复后的行为判据，**7** 个 dual pair）). 历史：post `chlib-stream-width-adapter-rewrite-2026-11`: was 238, **+1** — `test_stream_width_adapter_dual`（ADR-064：三个宽度适配器重写后的行为判据，4 个 dual pair）). 历史：post `dual-backend-parity-route-c-rv32i-timing-2026-11`: was 237, **+1** — `test_rv32i_timing_dual`（路线 C 第 2 批：`riscv::IdStage` / `Rv32iRegFile` / `DataTCM<8,32>` 三个**含时序状态**的组件，**3** 个 dual pair）). 历史：post `dual-backend-parity-route-c-rv32i-stage-2026-11`: was 236, **+1** — `test_rv32i_stage_dual`（路线 C 第 1 批：`riscv::MemStage` / `ExStage` / `Rv32iDecoder` 三个 RV32I 微架构组件，**3** 个 dual pair ⇒ ⇒ **parity 60 ⇒ 阈值达成**）). 历史：post `dual-backend-parity-route-b-stream-arbiter-2026-11`: was 235, **+1** — `test_stream_arbiter_dual`（路线 B · I 批：`stream_arbiter_priority` / `stream_arbiter_round_robin` 的**高位优先** + 真轮转，**2** 个 dual pair）). 历史：post `dual-backend-parity-route-b-selector-arbiter-2026-11`: was 234, **+1** — `test_selector_arbiter_dual`（路线 B · H 批：`priority_selector` / `round_robin_selector` 的最低位优先 + 环绕扫描，**2** 个 dual pair）). 历史：post `dual-backend-parity-route-b-stream-pipeline-2026-11`: was 233, **+1** — `test_stream_pipeline_dual`（路线 B · G 批：`chlib` 三个 stream pipe （m2s/s2m/half）的 1 拍延迟 + 停顿保持 + 半带宽，**3** 个 dual pair）). 历史：post `dual-backend-parity-route-a-hazard-complete-2026-11`: was 232, **+1** — `test_hazard_complete_dual`（路线 A · F 批：`riscv::HazardUnitComplete` 的前推档位/优先级 + load-use 停顿 + 分支冲刷，**1** 个 dual pair）). 历史：post `dual-backend-parity-route-a-cache-async-2026-11`: was 231, **+1** — `test_cache_async_dual`（路线 A · E 批：`ICacheAsync`/`DCacheAsync` 的 0-cycle 语义，**3** 个 dual pair；**同时用事实裁决了 capability 里 Async 禁令的自相矛盾**）). 历史：post `dual-backend-parity-route-b-arithmetic-advance-2026-11`: was 230, **+1** — `test_arithmetic_advance_dual`（路线 B 新文件：`chlib/arithmetic_advance.h` 的 CLA / CSA / Wallace / Booth / 非恢复除法 / 定点四则，**3** 个 dual pair）). 历史：post `dual-backend-parity-route-a-mem-multiplex-2026-11`: was 229, **+1** — `test_mem_multiplex_dual`（路线 A · D 批第 3 个：`ch_mem` 的 **mux 嵌读端口** + **同一 mem 两个读端口**，**2** 个 dual pair）). 历史：post `dual-backend-parity-route-b-chlib-zero-coverage-2026-11`: was 226, **+3** — `test_bitwise_dual` · `test_onehot_dual` · `test_forwarding_dual`（路线 B 新文件：chlib 三个**零覆盖**组件）). 历史：post `dual-backend-parity-route-a-mem-comb-read-2026-11`: was 225, **+1** — `test_mem_comb_read_dual`（路线 A · D 批第 2 个：`ch_mem` 的**写口 × `aread` 交互**，**2** 个 dual pair）). 历史：post `dual-backend-parity-route-a-mem-connection-2026-11`: was 224, **+1** — `test_mem_connection_dual`（路线 A · D 批：`ch_mem` 读端口的 4 种**连接形态**，**4** 个 dual pair）). 历史：post `sread-disable-cycle-divergence-2026-11`: was 222, **+2** — `test_mem_sread_disable_dual`（`sread` 禁读拍清零的双后端判据）+ `test_memory_dual`（`chlib::memory` RAM 族的写拍 = 0）). 历史：post `dual-backend-parity-route-b-pipeline-2026-11`: was 221, **+1** — `test_pipeline_dual`（路线 B 第 6 批：`chlib::pipeline` 的 `stall`/`flush`/`rst` 控制语义，**3** 个 dual pair）. 历史：post `dual-backend-parity-route-b-arithmetic-2026-11`: was 219, **+2** — `test_arithmetic_carry_dual` + `test_sequential_counters_dual`（路线 B 第 5 批：**带进位/带借位算术 + 门/寄存器/计数器**，**7** 个 dual pair）). 历史：post `dual-backend-parity-route-b-arithmetic-encoding-2026-11`: was 218, **+1** — `test_arithmetic_encoding_dual`（路线 B 第 4 批：**编码器/译码器/BCD/格雷码**，**4** 个 dual pair）). 历史：post `dual-backend-parity-route-b-fifo-2026-11`: was 217, **+1** — `test_sync_fifo_dual`（路线 B 第 3 批：`sync_fifo` 本体的**空/满门控**，**2** 个 dual pair）). 历史：post `dual-backend-parity-route-b-conditional-2026-11`: was 215, **+2** — `test_if_stmt_dual` + `test_guard_contribution_dual`（路线 B 第 2 批：条件语义的**两条唯一实现点**，**5** 个 dual pair）). 历史：post `dual-backend-parity-route-b-fsm-2026-11`: was 214, **+1** — `test_state_machine_dual`（路线 B 第 1 批：`ch_state_machine` 的**运行期转移**，**2** 个 dual pair）). 历史：post `dual-backend-parity-batch-b-connections-2026-11`: was 210, **+4** — `test_bool_connection_behavior` · `test_operator_connection_behavior` · `test_wires_connection_behavior` · `test_multi_if_acceptance_behavior`（A5 批次 B 的**连接语义**组，**16** 个 dual pair）). 历史：post `node-driver-diagnosis-2026-11`: was 209, **+1** — `test_node_driver_diagnosis`（`ch::core::diagnose_drive` 的**五种**驱动状态，capability `core-node-driver-visibility`）). 历史：post `stream-demux-fork-ready-semantics-2026-11`: was 208, **+1** — `test_stream_demux_fork_dual`（`stream_demux` 的 ready 方向 + `stream_fork` 的 AND 同步语义，2 个 dual pair）). 历史：post `stream-builder-and-pipe-ready-ownership-2026-11`: was 207, **+1** — `test_stream_builder_backpressure_dual`（`StreamBuilder` 链的**上游反压**：ADR-055 链内闭包不变式，2 个 dual pair）). 历史：post `dual-backend-parity-batch-b-2026-11`: was 206, **+1** — `test_assert_behavior`（`chlib::AssertChecker` 的 4 个 dual pair）). 历史：post `dual-backend-parity-batch-2026-11`: was 205, **+1** — `test_blt_debug_behavior`（**双后端 parity**批次 A 的试点 ⇒ ⇒ 1 个 ctest 条目内含 2 个 TEST_CASE（interpreter + verilator））。历史：2026-10-30 post `multi-if-acceptance-surface-2026-10`: was 204, **+1** — `test_multi_if_acceptance`（`multi_if` **接受面**契约的**运行期**断言）). 历史：2026-10-30 post `get-lnode-entry-set-2026-10`: was 203, **+1** — `test_lnode_entry_set`（`get_lnode` **入口集合**契约的**可执行**断言）). 历史：2026-10-30 post `chlib-guard-contribution-priority-2026-10`: was 202, **+1** — `test_guard_contribution`（共享「守卫贡献」组合器的**结构级**断言）). 历史：2026-10-26 post `axi4-interconnect-routing-2026-10`: was 200 post `rv32i-pipeline-commit-path-2026-10`, **+2** ctest entries — `test_axi_interconnect_4x4`（4×4 互连 16 对全路由）+ `test_axi_lite_matrix_2x2`（2×2 矩阵活地址解码），二者均**双后端**（interpreter + verilator，同一个 Catch2 二进制内跑 ⇒ 每文件只占 1 个 ctest 条目）). 历史推算（2026-10-25，`rv32i-pipeline-commit-path-2026-10`: was 199 post `rv32i-canonical-convergence-2026-10`, **+1** ctest entry — `examples/riscv-mini/` 的 SoC 级双后端 parity 测试 `test_rv32i_soc_dual_parity`). 历史推算（2026-10-23，post riscv-mini-test-triage-2026-10: was 185 post chlib-stream-semantics-2026-10, **+14** ctest entries from `examples/riscv-mini/` — 此前「编译但从不执行」的 Catch2 target 现已通过 `add_test` 进 CTest；根因是 `enable_testing()` 排在 `add_subdirectory(examples)` **之后** ⇒ examples 子目录的 `add_test()` 是空操作。⚠️ 19 个里**只有 14 个进 CTest**（算术：19 − 6 删除 − 1 只构建 = 12，另**修好并新注册** 2 个高价值 orphan `test_interrupt_flow` / example 版 `test_rv32i_pipeline` ⇒ 14）：① `test_riscv_tests_pipeline` 的 46 个用例**全部**依赖仓外 riscv-tests 二进制 ⇒ CI 中全部 SKIP ⇒ Catch2 v3 退出码 **4** ⇒ CTest 判红 ⇒ 只构建不注册；② **6** 个 target 因「0 断言（只有 `SUCCEED`）= 账面覆盖」或「前提不可实现 / 端口在 ADR-046 D10 被冻结 ⇒ 无法写出非空洞断言」被删除（另有 2 个从未进 CMakeLists 的孤儿源文件一并删除；8 条留痕均在 `examples/removed_examples.txt`）= 185+14 = 199 ⇒ 2026-10-25 再 +1 = **200**). Verify: `cd build && ctest -N | tail -1`.
  - **238 non-perf CTest** (= 249 − 11 perf). Verify: `cd build && ctest -N -LE perf | tail -1`.
  - **141 Catch2 test source files** at `tests/test_*.cpp` (all registered; was 140, **+1** `test_hierarchy_verilog.cpp` from `hierarchical-rtl-emission-2026-11`; was 139, **+1** `test_verilog_module_emitter.cpp` from `hierarchical-rtl-emitter-split-2026-11`; was 138, **+1** `test_hierarchy_analysis.cpp` from `hierarchical-rtl-analysis-2026-11`; was 137, **+1** `test_component_granularity.cpp` from `hierarchical-rtl-granularity-declaration-2026-11`; was 136, **+1** `test_component_ownership.cpp` from `hierarchical-rtl-ownership-fix-2026-11`; was 135, **+1** `test_component_naming.cpp` from `hierarchical-rtl-naming-fix-2026-11`; was 134, **+1** `test_wide_shl_dual.cpp` from `wide-shl-truncate-word-carry-2026-11`; was 133, **+1** `test_mux_width_dual.cpp` from `mux-slot-width-preservation-2026-11`; was 132, **+1** `test_rv32i_arch_dual.cpp` from `dual-backend-parity-route-c-rv32i-arch-2026-11`; was 131, **+1** `test_rv32i_timing_dual.cpp` from `dual-backend-parity-route-c-rv32i-timing-2026-11`; was 130, **+1** `test_rv32i_stage_dual.cpp` from `dual-backend-parity-route-c-rv32i-stage-2026-11`; was 129, +1 `test_mem_multiplex_dual.cpp` from `dual-backend-parity-route-a-mem-multiplex-2026-11`; was 128, +1 `test_mem_comb_read_dual.cpp` from `dual-backend-parity-route-a-mem-comb-read-2026-11`; was 127, +1 `test_mem_connection_dual.cpp` from `dual-backend-parity-route-a-mem-connection-2026-11`; was 126, +1 `test_mem_sread_disable_dual.cpp` from `sread-disable-cycle-divergence-2026-11`; was 125, +1 `test_state_machine_dual.cpp` from `dual-backend-parity-route-b-fsm-2026-11`; was 122, +3 `test_bool_connection_behavior.cpp` · `test_operator_connection_behavior.cpp` · `test_wires_connection_behavior.cpp` from `dual-backend-parity-batch-b-connections-2026-11`; was 121, +1 `test_node_driver_diagnosis.cpp` from `node-driver-diagnosis-2026-11`; was 120, +1 `test_stream_demux_fork_dual.cpp` from `stream-demux-fork-ready-semantics-2026-11`; was 119, +1 `test_stream_builder_backpressure_dual.cpp` from `stream-builder-and-pipe-ready-ownership-2026-11`; was 118, +1 `test_blt_debug_behavior.cpp` from `dual-backend-parity-batch-2026-11`; was 117, +1 `test_lnode_entry_set.cpp` from `get-lnode-entry-set-2026-10`; was 115 post `rv32i-pipeline-commit-path-2026-10`, +1 `test_axi_interconnect_4x4.cpp` +1 `test_axi_lite_matrix_2x2.cpp` from `axi4-interconnect-routing-2026-10` = 115+2 = 117; was 114 post bundle-ecosystem-hardening-2026-10, +1 `test_stream_fifo_dual.cpp` from chlib-stream-semantics-2026-10 = 114+1 = 115; was 112 post bundle-master-slave-io-2026-10, +1 `test_bundle_ecosystem.cpp` +1 `test_stream_connect_dual.cpp` from bundle-ecosystem-hardening-2026-10 = 112+2 = 114; was 111 post dual-backend-mem-read-timing-parity-2026-10, +1 `test_bundle_master_slave.cpp` from bundle-master-slave-io-2026-10 = 111+1 = 112; was 110 post legacy-axi-peripheral-test-cleanup-2026-10, +1 `test_mem_read_timing_dual.cpp` from dual-backend-mem-read-timing-parity-2026-10 = 110+1 = 111; was 109 post axi4-full-generic-slave-burst-2026-10, +1 `test_axi_rst_n_guard.cpp` from legacy-axi-peripheral-test-cleanup-2026-10 = 109+1 = 110; was 108 post axi4-lite-generic-slave-conformance-2026-10, +1 `test_axi4_full_burst.cpp` from axi4-full-generic-slave-burst-2026-10 = 108+1 = 109; was 107 post axi4-slave-byte-lane-2026-10, +1 `test_axi_lite_slave_conformance.cpp` from axi4-lite-generic-slave-conformance-2026-10 = 107+1 = 108; 3 bit-rot orphans — `test_memory_leak.cpp` / `test_memory_optimization.cpp` / `test_memory_performance.cpp` — deleted 2026-10-15 because they used a pre-refactor `ch_reg` API that no longer compiles; see `tests/CMakeLists.txt:279-281`; +4 dual_backend_* added 2026-10-19 by verilator-parity-all-tests Phase 1 +1 test_axi_spi_behavior added 2026-10-19 by axi-spi-behavior-tests Phase 3).
  - **52 Catch2 test source files** at `tests/chlib/test_*.cpp` (all registered; was 51, **+1** `test_stream_arbiter_lock_dual.cpp` from `chlib-arbiter-buildtime-eval-fix-2026-11`; was 50, **+1** `test_stream_width_adapter_dual.cpp` from `chlib-stream-width-adapter-rewrite-2026-11`; was 49, **+1** `test_stream_arbiter_dual.cpp` from `dual-backend-parity-route-b-stream-arbiter-2026-11`; was 48, **+1** `test_selector_arbiter_dual.cpp` from `dual-backend-parity-route-b-selector-arbiter-2026-11`; was 47, **+1** `test_stream_pipeline_dual.cpp` from `dual-backend-parity-route-b-stream-pipeline-2026-11`; was 46, **+1** `test_hazard_complete_dual.cpp` from `dual-backend-parity-route-a-hazard-complete-2026-11`; was 45, **+1** `test_cache_async_dual.cpp` from `dual-backend-parity-route-a-cache-async-2026-11`; was 44, **+1** `test_arithmetic_advance_dual.cpp` from `dual-backend-parity-route-b-arithmetic-advance-2026-11`; was 41, **+3** `test_bitwise_dual.cpp` · `test_onehot_dual.cpp` · `test_forwarding_dual.cpp` from `dual-backend-parity-route-b-chlib-zero-coverage-2026-11`; was 40, +1 `test_memory_dual.cpp` from `sread-disable-cycle-divergence-2026-11`; was 39, +1 `test_pipeline_dual.cpp` from `dual-backend-parity-route-b-pipeline-2026-11`; was 37, +2 `test_arithmetic_carry_dual.cpp` + `test_sequential_counters_dual.cpp` from `dual-backend-parity-route-b-arithmetic-2026-11`; was 36, +1 `test_arithmetic_encoding_dual.cpp` from `dual-backend-parity-route-b-arithmetic-encoding-2026-11`; was 35, +1 `test_sync_fifo_dual.cpp` from `dual-backend-parity-route-b-fifo-2026-11`; was 33, +2 `test_if_stmt_dual.cpp` + `test_guard_contribution_dual.cpp` from `dual-backend-parity-route-b-conditional-2026-11`; was 32, +1 `test_multi_if_acceptance_behavior.cpp` from `dual-backend-parity-batch-b-connections-2026-11`; was 31, +1 `test_assert_behavior.cpp` from `dual-backend-parity-batch-b-2026-11`; was 30, +1 `test_multi_if_acceptance.cpp` from `multi-if-acceptance-surface-2026-10` —— `multi_if` **接受面**契约的运行期断言（单分支拒绝 / 字面量值域 / 零扩展金标）; was 29, +1 `test_guard_contribution.cpp` from `chlib-guard-contribution-priority-2026-10` —— 共享「守卫贡献」组合器的**结构级**断言；was 28, +1 from dual-backend-cache-tests Phase 2 partial: `test_cache_sync.cpp` for ADR-041 `ICacheSync` / `DCacheSync`).
  - **3 Catch2 test source files** at `tests/jit/test_*.cpp` (registered separately).
  - **40 sample programs** at `samples/*.cpp`（**39 已注册**进 `CH_SAMPLE_TARGETS` + **1 已禁用**登记在 `samples/disabled_samples.txt` ⇒ 合计 40，无遗漏；⚠️ **2026-10-31** `stream_component_example` / `stream_handshake_example` 已归位（37 → **39** / 3 → **1** ⇒ ADR-054 形态 E 落地后「`stream_fifo` 读使能外部化」的归位条件达成 ⇒ ⇒ 两个 sample **重写**：旧签名 · `Stream<T>` · `get_default_clk/rst` 改名 · `ch_reg` 的 `->clk/->rst` 已移除 · ⚠️ **bundle-as-IO 违反仓库约定** ⇒ ⇒ 改用**独立端口** + 加**自检断言**）。samples **不是** ctest target ⇒ **不计入 `CTEST_TOTAL`**；它们由 `bash scripts/run_all_samples.sh` 守护（CI job `samples-regression`，Linux-only）。
  - **32 main()-bearing examples** in `examples/`. **28 are tracked** by `run_all_ported_tests.sh`（跟踪集合的**单一来源** = `examples/CMakeLists.txt` 的 `CH_TRACKED_EXAMPLE_TARGETS`；它同时驱动聚合 target `all-examples` 与运行护栏）。其余 **5** 项登记在 `examples/disabled_examples.txt`（**存活但未跑** ⇒ 豁免，带理由 + 归位条件）= **4** 个未被跟踪的 main() 程序（`examples/verilator/0{1,2,3}_*.cpp` + `examples/spinalhdl-ported/testbench_template.cpp`）+ **1** 个「已构建但不进 CTest」的 target（`test_riscv_tests_pipeline`，全部用例依赖仓外 riscv-tests ⇒ Catch2 exit 4 ⇒ CTest 判红）。⚠️ **8 条删除留痕在 `examples/removed_examples.txt`**（其中 **6** 条是曾声明过的 CMake target：`test_pipeline_debug3/4/5/6`、`test_pipeline_smoke`、`test_rv32i_pipeline_device`；另 **2** 条 —— `test_pipeline_debug2`、`test_hazard_minimal` —— 是**从未出现在任何 CMakeLists** 的孤儿源文件）（**不是**豁免清单 —— 按名字的永久自动豁免会让「新建同名测试」静默通过，见该文件头部注释）。⚠️ **`examples/riscv-mini/` 的 14 个 Catch2 测试 target 自 2026-10-23 起已进 CTest**（`add_test`，change `riscv-mini-test-triage-2026-10`，**2026-10-24 已归档**）⇒ **计入 `CTEST_TOTAL`**；它们是**测试**不是 demo ⇒ 不由 example 运行护栏跟踪（护栏的「已构建但未跟踪」检查认得 CTest 这个归属，且对**已删除 target 的陈旧二进制**另报 `STALE-ARTIFACT`）。examples 的 **demo** 不是 ctest target ⇒ **不计入 `CTEST_TOTAL`**；demo 运行护栏由 CI job `examples-runtime` 守（Linux-only）。
  - Verify: `ls tests/test_*.cpp tests/chlib/test_*.cpp tests/jit/test_*.cpp | wc -l` (= 152) and `grep -rl '^int main' examples --include='*.cpp' | wc -l` (= 32).

- `perf_tests` runs `perf_tests --all` (F2 subprocess-isolated), wall-clock ~15-20 min; TIMEOUT 1800 in CMake. Pass count rerun before claiming.

- **perf 套件实测（2026-10-25，git_sha `7c5038e` + 未提交的 C2 第四轮整改，change `rv32i-canonical-convergence-2026-10` 归档前）**：`ctest -L perf` → **11/11 全绿**（总耗时 **2116 s**；`perf_tests` 1024 s / `perf_subprocess_isolation` 920 s / `perf_three_way` 166 s / 其余 4 项 < 5 s）。⚠️ **本次附带重生成 `tests/benchmark/perf_baseline.json`**（旧 baseline 是 2026-10-16 在 `37ab63f` 采的，已对当前机器过时 ⇒ `perf_regression` 曾以 **1.3×–6.9×** 的比率报 9–11 处「回归」）。**这不是 C2 的性能变化**，由**对照实验**证明：在 pre-C2 的 worktree（`5191c47`）与 C2 HEAD 上**背靠背**跑 `perf_tests --tc=07 --tc=08`，两者**编译选项完全一致**（`-O3 -DNDEBUG -O2 -DNDEBUG -std=c++23`）且**依赖闭包不含 `include/cpu/`**（perf 源文件不 include 任何 cpu/ 头，`src/**` 也不 include ⇒ `cpphdl` 库未被 C2 触碰）⇒ **HEAD/pre-C2 比率 = 0.89–1.21（均值 ~1.03）⇒ C2 零性能影响**；而 **pre-C2/baseline = 1.01–2.36×** ⇒ **pre-C2 构建同样"回归"** ⇒ 漂移是**环境性的**（共享 4 核主机上有另一项目的并发负载；cgroup 无 CPU 配额、无 throttle 迹象）。旁证：C2 完全没碰的 `TC-08|regs=1000|interpreter`（**对照实验**的实测：baseline 6591.8 us → pre-C2 **11043.4** us / HEAD **10140.5** us ⇒ HEAD/pre-C2 = **0.92**）也全面变慢。⇒ **排查指引**：`perf_regression` 再报红时**先做 pre-C2-vs-HEAD 对照** —— 真正的代码回归表现为**稳定**的比率，环境漂移表现为**波动**的比率且会同时波及 pre-C2 构建与 interpreter 行（新 baseline 的 `note` 字段已写入同样内容 + 旧值留档）。
  ⚠️ **重生成 baseline 时 TC-09 的 6 个锚点已逐行恢复**（本次采集 TC-09 全 SKIPPED —— `subprocess_runner.h` 的 180 s 超时不足，与 2026-10-16 同根因；而 `perf_regression.cpp` 的 `if (base <= 0.0) continue;` 会让 `median_us=0` 的行**永久退出比较集合** ⇒ 未来的 TC-09 真回归会**不可见**）⇒ 恢复后实测：合成 10× 的 TC-09 回归**被抓到**（6 处 rc=1），而「降级为 0」的版本**完全不可见**（rc=0）⇒ 锚点存活。**代价**：这 6 个锚点记的是 2026-10-16 的机器状态 ⇒ 机器再变慢时它们**偏严**（宁可误报不可漏报）。

- **perf 套件实测（2026-10-24，git_sha `c4a49b7`，change `riscv-mini-test-triage-2026-10` 归档前）**：`ctest -L perf` → **11/11 全绿**（总耗时 **1338 s**；`perf_tests` 632 s / `perf_subprocess_isolation` 612 s / `perf_three_way` 90 s / 其余 4 项 < 3 s）。该次运行覆盖了 C1 的全部代码改动 —— ⚠️ 其中唯一触碰 `include/**` 的是 `include/cpu/riscv/clint.h` 的**地址解码位域修正**（`bits<1,0>` → `bits<3,2>`）与 3 处死代码删除（CLINT 不在 perf 基准路径上：基准是寄存器链 / 异或链）。上一次记录（2026-10-22，`e4a5f15`，1378 s）覆盖的是 `examples-runtime-coverage-2026-10` / `disabled-samples-remediation-2026-10` / `fifo-read-data-path-2026-10`。

- **perf 套件实测（2026-10-22，git_sha `e4a5f15` + 3 个 follow-up change 的改动）**：`ctest -L perf` → **11/11 全绿**（总耗时 **1378 s**）。该次运行覆盖了 `examples-runtime-coverage-2026-10` / `disabled-samples-remediation-2026-10` / `fifo-read-data-path-2026-10` 的全部代码改动 —— ⚠️ 其中 `include/chlib/stream.h` 的 **3 处空操作数缺陷修复**改的是**共享库头文件**（`stream_fifo` / `stream_fork` / 两个 arbiter）⇒ 爆炸半径覆盖全仓 stream 组件 ⇒ perf 全绿是关键证据（perf 基准是寄存器链 / 异或链，不含 stream 组合子 ⇒ 它们本身仍靠 `tests/chlib/test_stream.cpp` 的**行为级**用例覆盖）。上一次记录（2026-10-21，`bd56b4c`，1311 s）覆盖的是 `sim-mem-read-timing-align-2026-10`。

- **perf 套件实测（2026-10-21，git_sha `bd56b4c` + `sim-mem-read-timing-align-2026-10` 的改动）**：`ctest -L perf` → **11/11 全绿**（总耗时 1311 s；`perf_tests` 617 s / `perf_subprocess_isolation` 约 600 s / `perf_three_way` 90 s）；`perf_results.json` 的 **18/18 行全 PASS**（TC-07 / TC-08 × interpreter / jit / verilator × 3 档规模）。该次运行覆盖了 `sim-mem-read-timing-align-2026-10` 的全部代码改动（`ch_mem` 读端口时序改动不触碰 perf 路径；perf 基准全部是寄存器链 / 异或链，不含 mem 读端口）。上一次记录（`cc41a21`，1428 s）覆盖的是 `axi4-full-generic-slave-burst-2026-10`。

- 28 main() examples tracked by `run_all_ported_tests.sh`（运行护栏，CI job `examples-runtime`；**2026-10-22 实测 28/28 全绿**；缺失二进制 = 失败且**不中止**整轮 + C2 数量守恒 + C1 注册一致性）

- riscv-mini: Pipeline compile-time fixes complete, runtime requires ch_device wrapper

- I2C controller is simplified (no ACK handling)

- **Verilator 三路 perf 对比** (interpreter / JIT / Verilator) 默认要求 `BUILD_VERILATOR=ON`；CI/快速迭代用 `-DBUILD_VERILATOR=OFF`，Verilator 列在 perf 报告中显示 `UNSUPPORTED`（详见 `docs/developer_guide/verilator-integration.md`）

- **`perf_three_way` ctest 入口**（`ctest -L verilator -R perf_three_way`）专跑 TC-07（XOR 链 depth=10/100/1000）+ TC-08（寄存器链）的三路子集 subprocess 隔离对比，TIMEOUT 360。完整三路 perf 仍走 `perf_tests --all`（TIMEOUT 1800）。修复 TC-07 depth=1000 verilator 编译失败：`src/codegen_verilog.cpp::get_literal_str` 单参数版本对字面量值按宽度 mask，避免 `ch_uint<N>(literal)` 触发 Verilator "Too many digits for N bit number" 语法错误（width=64 路径保留 `value` 原值，符合 ADR-035 64-bit port cap）



## 已消除的过时信息（历史记录）

> ⚠️ 本段是**墓碑**：记录「曾经有过、后来被消除」的过时说法。
> **不构成当前约束** —— 当前约束见根 `AGENTS.md` 的 `## KNOWN LIMITATIONS`。

- "7 个禁用测试" → fix-test-completeness 计划将 4 个被注释的 `add_catch_test` 重新启用（`test_branch_predictor`、`test_cache_pipeline`、`test_phase4_chlib`、`test_rv32i_pipeline`），目标 0 禁用
- `test_mod_width_simple` → 已被 `test_mod_width` 覆盖，冗余
- `test_ch_flow`, `test_stream_width_adapter`, `test_branch_predictor_v2` → 已注册且通过
- **2026-10-15 cleanup-orphan-code** → 8 个孤儿文件删除（`include/bundle.h`, `include/chlib/axi4lite.h`, `tests/test_branch_predict.cpp`, root `tests/test_forwarding.cpp`, `tests/test_pipeline_regs.cpp`, `tests/test_memory_leak.cpp` / `test_memory_optimization.cpp` / `test_memory_performance.cpp`, `tests/chlib/test_axi4lite.cpp`）；同步 6 个 AGENTS.md 文件到 single-source-of-truth 测试计数；新增 `scripts/verify_test_counts.sh` 作为 CI 防 drift 护栏。`CTEST_TOTAL: 159` (= 148 non-perf + 11 perf)。
- **2026-10-15 deprecate-hdl-logical-operators 首次尝试 rollback** → 加 `[[deprecated]]` 时触发 315 个 `-Wdeprecated-declarations` 警告，因 migration 不完整（剩余 ~200 行未迁移，包括 `include/axi4/{axi4_full,axi_to_axilite,axi4_lite_matrix,peripherals/axi_i2c,peripherals/axi_dma}.h`、`examples/spinalhdl-ported/{quadrature_encoder,i2c,ws2812,spi,uart_rx,vga,timer}`、`examples/riscv-mini/src/{rv32i_regfile,rv32i_alu,rv32i_tcm}`、`examples/axi4/phase3a_complete.cpp`、`samples/pod_bundle_conversion.cpp`），attributes 已全部撤回。Follow-up change `deprecate-hdl-logical-operators-redo` 重新发起，**必须先完成全量 migration，再加 attributes**，避免 self-warning 状态。
- **2026-10-16 deprecate-hdl-logical-operators-redo 落地** → 颠倒顺序完成：先 migration（35 个文件、~233 行 `&&`/`||` → `&`/`|` rewrite，涵盖 `stream_bundle.h` template 边界 / `chlib/*` 全集 / `axi4/*` / `cpu/pipeline/*` / `spinalhdl-ported` 7 例 / `riscv-mini/src` / `phase3a_complete.cpp` / `bundle_top_example` / `pod_bundle_conversion`），然后加 `[[deprecated("...")]]` 到 8 个 `ch_bool` / `port<ch_bool>` overload（2 `port<ch_bool>&&`/`||` + 4 mixed `ch_uint<N>` 显式 nonzero-test 警告 + 2 `ch_bool` only）。5 个 test 文件：3 个 sed-rewrite（`test_operator` / `test_comparison_ops` / `test_reg`），2 个 pragma 包裹保留 deprecated API 调用（`test_chipforge_mux_segv_repro` 因 SEGV repro 必须保留 `ch_bool(false) && (a != 0)` 模式；`test_operator_advanced` 的 mixed `ch_bool/ch_uint` 是 nonzero-test 重载行为覆盖）。变更归档至 `openspec/changes/archive/2026-10-15-2026-10-16-deprecate-hdl-logical-operators-redo/`。
- **2026-10-17 cache stub deprecate 落地 + ADR-037 物理删除规划** → 给 `include/cpu/cache/{i,d}_cache.h` 加 `__attribute__((deprecated))` + 改名 `*_stub.h` + 3 test pragma-wrap（78fa178 / 67cc739 / 0ae3ebb / 0f 相关归档）。`ADR-037-cache-stub-removal.md` 决策 6 个月（至 2027-04-17）calendar deadline 物理删除，迁移路径 = 加 `BYPASS` mode 到 `*_complete.h` + 重写 `test_cache_pipeline_integration.cpp` + `git rm` 2 个 SKIP-only test。**解决"≥1 release cycle" 不可判定问题**（项目无 formal release 节奏）。
- **2026-10-20 cache stub 物理删除落地** → `cache-stub-physical-removal-2026-10`（variant b，ADR-037 §2 fallback）提前 6 个月执行：`git rm include/cpu/cache/*_stub.h`（pass-through stub 类 `chlib::ICache` / `chlib::DCache` 一并消失）。3 个 stub 消费方**改而非删**：`test_cache_pipeline_integration.cpp`（5 个 TEST_CASE 全改用 `ICacheSync` / `DCacheSync`，断言从 stub 直通语义换成真实 cold-miss → AXI fill → refilled-hit 时序，模板取自 `test_cache_sync.cpp`）、`test_cache_simple.cpp`、`test_phase4_integration.cpp`（HazardUnit 4 个 case 原样保留）。**否决 ADR-037 §4 commit 1 的 BYPASS mode 方案**：`i_cache_complete.h` 已是 `i_cache_sync.h` 的 alias（ADR-041）无 `describe()` 可改，`ICacheConfig` 是纯 `static constexpr` struct 无运行时 config 通道，且 stub 语义（`ready := req` 无视 `axi_ready`、`data := axi_data` 无视 `axi_resp_valid`、`axi_addr` 未 block 对齐）不构成合法 cache 行为。测试可执行数不变（CTEST_TOTAL 169 / non-perf 158）。
- **2026-10-17 openspec dead-state cleanup** → active 副本 `verilator-rv32i-pipeline-e2e` + `strengthen-verilator-e2e-coverage` 实际 work 已在 git history (81d9aa7/2c250d4/02daa2f/72a29c3/0710804/9aad3c8/8facced/686f80d 等) 完成且 archive 副本齐全。188e541 删 8 个 dead active file + 9623bf8 修 5 处 live spec/script/cmake dangling ref + 1 处 archive-frozen stale path。`openspec list` 现 0 active changes。
- **2026-10-20 AXI4 peripheral 规范形态收敛 + 2x2 矩阵修复** → `axi4-peripheral-followups-2026-10`（实施中，尚未 archive）。`AxiLitePwm`/`AxiLiteI2c`/`AxiLiteSpi` 收敛到 `busy/aw_done/b_valid/r_valid` 四件套 + `rst_n` 复位 + AW→W 相位分离 + 地址锁存（`axi_i2c.h` 的 `rst_n` 端口此前**完全未使用** —— 14 个 `ch_reg` 无一有复位 pattern）；`AxiDma` 加 `rst_n`（13 个 `ch_reg` 显式复位表）；`axi_uart.h` 的 `status_reg` 单一赋值（bit0=TX_EMPTY 恢复、bit1=RX_VALID，RX 引擎未实现已显式标注）；孤儿头 `examples/riscv-mini/src/rv32i_soc.h` 删除（零引用）；GPIO 写侧/读侧地址映射对齐（`0x04` DATA_IN 改只读 → 写该地址回 DECERR）+ 6 个 peripheral 全部补 `bresp`/`rresp` 的未映射地址 DECERR（`axi_spi.h` 此前**完全未驱动 BRESP**）。**`include/axi4/axi4_lite_matrix.h` 的 6 类缺陷修复**（此前全被"端口方向声明反 → `io().x = ...` 变运行时 no-op"掩盖）：24 个端口方向按"父驱动→`ch_in` / 矩阵驱动→`ch_out`"重写、AWVALID/ARVALID/WVALID 转发完全缺失、B/R 响应转发缺失、AW 地址链式赋值自读形成组合环（拓扑排序报 `Cycle detected`）、仲裁器按 AW 握手轮转导致 W 被路由到别的从设备、grant 不看读通道 —— 补齐后 AXI SoC example 的**写路径打通**（`GPIO_OUT` 从 0x0 变 0xab）。example 的 `AxiLiteTestMaster` 改为状态驱动（AWVALID/WVALID 各自保持到对应握手；原写法用从设备 ready gate 自己的 valid，违 AXI）。**遗留（已于 2026-10-20 收口，见 `axi4-peripheral-deferred-2026-10` D3）**：读路径"不通"的**原诊断是错的** —— 并非框架层"子模块输入端口的值在 tick 内被覆盖"（实测：顶层输入跨 tick 保值，最小复现与 SoC 探针均证伪该症状）。真实原因是 example 侧完成判定：`AxiLiteTestMaster` 的 `io().done` 是组合单拍脉冲，读完成那一拍 `state` 同拍归位，测试台在 `tick()` 之后采样必然错过。修法：`done` 改注册一拍 + 删掉 known limitation 打印（读失败改为非零退出），`DATA_IN` 读回 `0x5a`。既有 `_behavior` 测试的旧式 master（断言即撤）改用共享的协议合规 fixture `tests/axi_lite_slave_fixture.h`。
- **2026-10-20 AXI4-Lite peripheral 规范形态收敛** → `fix-axi4-peripheral-rst-n-port-2026-10`（archive: `2026-10-20-fix-axi4-peripheral-rst-n-port-2026-10`）。`AxiLiteUart` / `AxiLiteTimer` / `AxiLiteGpio` 三个 slave 收敛到 `busy/aw_done/b_valid/r_valid` 四件套 + `rst_n` 复位。**根因更正**：原 proposal 的"busy 永久锁因缺 clock gating"是错的 —— 真实死锁链是 `io().bvalid = w_handshake`（组合直通、仅 1 周期）→ 合规 master 看不到 BVALID 就不拉 BREADY → `any_ready` 恒 0 → `busy` 恒 1 → `awready` 恒 0；`rst_n` 只是逃生阀不修协议。第二缺陷 `w_handshake` 要求 W 与 AW 同周期（分离两周期则写被静默丢弃）。潜伏缺陷：`axi_timer.h:123` 的 `aw_handshake || ar_handshake` 是 **ambiguous overload 硬编译错误**，因 `AxiLiteTimer` 全仓库零实例化而不进编译单元 → CI 长期看不见（新建 `tests/test_axi_timer.cpp` 消除该盲区）。归档后 review 的实测发现（**地址锁存**）：相位分离把 W 接受窗口拉长到"AW 之后任意周期"，而地址解码仍读活的 `io().awaddr` → master 在 AW 握手后改写 AWADDR 会让写静默落到错误寄存器（实测 `gpio_dir=0xab` 而非 `gpio_out=0xab`）→ 3 个 peripheral 各加 `addr_reg` / `ar_addr_reg` 锁存 + 3 条回归用例（已验证移除锁存则变红）。`axi_uart.h` 的 `status_reg->next` 双赋值合并为单处（TX_EMPTY 位死代码）。`AxiDma`（AXI4 master）与 GPIO 写侧/读侧地址映射不一致等 9 项 → follow-up `axi4-peripheral-followups-2026-10`。CTEST_TOTAL 169→172，non-perf 158→161，`tests/test_*.cpp` 99→102。
- **2026-10-16 verilator-harness-absolute-fix** → `perf_results.md` 6 行 verilator 全 SKIPPED "verilog or harness file missing"。根因：`subprocess_runner.h:186` 在 fork 前 `current_path(temp_dir)` 改父 cwd，子进程继承 cwd=temp_dir，`perf_main.cpp` 4 处硬编码相对 `"build/tests/benchmark/verilator_harness_tcXX.cpp"` 在子进程 cwd 下解析失败（cache_root/workdir 同样问题 → 子进程每次冷编译 → TIMEOUT 360 风险）。修复（commit 37ab63f）：CMake `target_compile_definitions` 注入绝对 `CPPHDL_PERF_HARNESS_DIR` + `perf_main.cpp` 4 处 harness 字面量替换为宏拼接（带 `#ifndef` fallback 兼容手工编译）+ `cache_root`/`workdir` 在 `main()` 入口 `std::filesystem::absolute()` 化 + 拆分 `||` 合并分支给独立 reason（`"verilog file missing"` vs `"verilator harness not implemented"`）。`tests/CMakeLists.txt` 同步给 `test_verilog_gen` 加 `_vl_path_env` ENVIRONMENT 注入消除相对 `build/verilator-install/bin/verilator` candidates。结果：`perf_results.md` TC-07/08 verilator × 6 行翻 PASS（median_us=1689~4264us）；`ctest -L perf` 11/11 全绿；`perf_baseline.json` 重生成（commit ed89fa4，git_sha=37ab63f）；`openspec/specs/perf-test-isolation/spec.md` 加 3 条 Requirement 形式化新契约（harness-absolute 注入 + missing 分支独立 reason + cache_root/workdir 入口 absolute-ize）。

- **2026-10-20 dual-backend AXI4-Lite peripheral 收官** → `dual-backend-axi4-peripherals-extended-2026-10`（archive: `2026-10-20-dual-backend-axi4-peripherals-extended-2026-10`）。新增 `tests/test_axi_{timer,gpio,uart}_behavior.cpp`（各 7 dual pairs = 14 TEST_CASE，interpreter + verilator 双跑），Phase 3 的 AXI4-Lite slave 覆盖达 **6/6**（Spi/Pwm/I2c 已 archived）。每个 peripheral 覆盖：BRESP=OKAY、寄存器回读、peripheral-specific 状态、复位默认值、rst_n 复位清零、AW→W 相位分离、BVALID 保持到 BREADY。**UART 无 TX/RX 串行引擎**（归 `axi4-peripheral-deferred-2026-10` D2）→ 只断言寄存器级语义（`tx_empty` / `status_reg` bit0），不断言 `uart_tx` 波形或 `rx_valid`。**规范形态修复**：上一个归档 change `2026-10-20-dual-backend-axi4-peripherals` 用 `--skip-specs` 归档，其 peripheral 列表 delta 被静默丢弃 → 本 change 用 MODIFIED 显式把主 spec 的该 Requirement 补全为 6 个 AXI4-Lite slave（`AxiLiteSpi` 也在内；`AxiDma` 是 AXI4 master，无 `_behavior` 测试，不在范围且未排期）。CTEST_TOTAL 172→175，non-perf 161→164，`tests/test_*.cpp` 102→105，`ctest -L verilator_e2e` 23→26。

- **2026-10-20 AXI4 peripheral 新增功能落地** → `axi4-peripheral-deferred-2026-10`（archive: `2026-10-20-axi4-peripheral-deferred-2026-10`）。三件事：**(1) D1 字节道语义** —— 新增 `include/axi4/byte_lane.h`（`byte_lane_mask` / `byte_lane_valid_mask<W>` / `byte_lane_apply<W>`），6 个 AXI4-Lite slave peripheral 的写路径全部改为 `new = (old & ~mask) | (wdata & mask)`（`mask` 由 `wstrb` 逐字节展开并与寄存器有效字节道相交）；新增 `tests/test_axi_byte_lane.cpp`（7 个 TEST_CASE，覆盖 6 个 peripheral）。⚠️ **既有测试的 `wstrb` 前提被证伪**：`tests/test_axi_{gpio,timer,uart}.cpp` 的 6 处手写 AXI 写序列从未驱动 `wstrb`（读出 0）→ 按 AXI4-Lite 要求补 `wstrb=0xF`（master 侧义务）。**(2) D2 UART 串行引擎** —— `AxiLiteUart<UART_BIT_PERIOD>`（模板参数原名 `PRESCALE_WIDTH` 且从未被使用，现真正生效为 bit 周期）实现 8N1 收发：TX 移位 + 起始/停止位，`tx_empty` 反映移位寄存器空；RX 起始位检测 + 1.5 bit 同步 + 8 位采样 + 停止位校验，`STATUS` bit0=TX_EMPTY / bit1=RX_VALID / **bit2=RX_FRAME_ERROR**（停止位错误，仅 `rst_n` 清除），`CTRL` 保留不门控。新增 3 个 dual-backend（interpreter + verilator）串行用例：TX 波形可还原 / RX 收帧 + 读走即清 `rx_valid` / 停止位错误。**根因更正（框架层）**：组合逻辑的"结束/完成"判定 MUST 用**下一个值**（`next_phase == 10` / `next_bits == 8`）而非当前值 —— 本框架组合求值是**单遍、无拓扑序**（`src/simulator.cpp::eval_combinational`），寄存器比较的求值时机受节点创建顺序影响，用当前值判定会让 RX 状态机早一拍离开 DATA 态 → 实测只采到 7 位、收到错误字节。**(3) D3 AXI SoC example 读事务** —— 原诊断（"框架层子模块输入端口在 tick 内被覆盖"）**被实测证伪**（顶层输入跨 tick 保值，master 状态正常 0→2，AR 握手发生），真实根因是 example 侧 `done` 为组合单拍脉冲、与 `state` 同拍归位导致测试台在 `tick()` 后采样必然错过；改为注册一拍 + 读失败非零退出，`DATA_IN` 读回 `0x5a`。CTEST_TOTAL 175→176，non-perf 164→165，`tests/test_*.cpp` 105→106。

- **2026-10-20 字节道双后端覆盖补齐** → `axi4-byte-lane-dual-parity-2026-10`（archive: `2026-10-20-axi4-byte-lane-dual-parity-2026-10`）。`tests/test_axi_byte_lane.cpp` 由 interpreter-only 改为**双后端**（7 个 `DUAL_BACKEND_TEST_PAIR` = 14 个 TEST_CASE，interpreter + verilator；`add_catch_test` → `add_dual_backend_test`）。**动机**：`axi4-peripheral-deferred-2026-10` 落地字节道语义时只验了 interpreter —— 既有 dual behavior 测试虽经 `byte_lane_apply<32>` 走 verilator，但 `wstrb` 恒为 `0xF`（整字写），**部分字节道掩码路径与窄寄存器截断路径从未在 verilator 下跑过**（窄寄存器 `ch_uint<8>` / `ch_uint<16>` 截断正是 Verilog codegen 宽度推导与 interpreter 差异最大的地方）。主 spec 的「AXI4 peripheral MUST 支持字节写」补 2 个 Scenario（双后端一致性 / 亚 32 位有效字节道双后端一致性）。CTEST_TOTAL 不变（176），`ctest -L verilator_e2e` 26→27。

- **2026-10-20 通用 AXI slave 字节道写语义落地** → `axi4-slave-byte-lane-2026-10`。`include/axi4/byte_lane.h` 由固定 4-bit WSTRB / 32-bit 掩码泛化为 `byte_lane_mask<DATA_WIDTH>(wstrb)`（8/16/32/64 bit 总线，`DATA_WIDTH/8` 条道；掩码用**编译期常量**构造，不走运行期移位）；`byte_lane_valid_mask<W, BUS_WIDTH>` / `byte_lane_apply<W, BUS_WIDTH>` 增加字宽模板参数，`BUS_WIDTH` 放在**非推导上下文**（`std::type_identity_t`）并默认 `max(W,32)` —— 实参常是 `ch_reg` / `ch_in`，模板推导不做用户定义转换，可推导会让既有 32 bit 调用点全部失配。`AxiLiteSlave`（4 寄存器）与 `Axi4Slave`（16 寄存器）写路径改为消费 `wstrb`（`new = (old & ~mask) | (wdata & mask)`），掩码在 W 握手拍按当拍 `wstrb` 展开。**实测发现（记入 proposal 非目标）**：`Axi4Slave` 写状态机 `wready = (write_state == 1) && wvalid`，`!wlast` 后进入的状态 2 不再拉 `wready` → **每笔事务只接受 1 个 W beat**，`awlen > 0` 的多 beat burst 后续 beat 被静默丢弃（`tests/test_verilator_memory_e2e.cpp` 的 4-beat 写实际只落 1 拍，该测试只比较握手信号未断言数据）。故 spec Scenario 收窄为「每次 W 握手取当拍 wstrb」（AW 拍给不同值证明不锁存），多 beat burst 单独立项。新增 `tests/test_axi_slave_byte_lane.cpp`（5 个 `DUAL_BACKEND_TEST_PAIR` = 10 TEST_CASE，覆盖 `AxiLiteSlave` 32/64 bit + `Axi4Slave` 32/64 bit 的部分字节写、空写、AW↔W 掩码不锁存、寄存器不串扰）。CTEST_TOTAL 176→177，non-perf 165→166，`tests/test_*.cpp` 106→107，`ctest -L verilator_e2e` 27→28。顺带修正 NOTES 中重复计数笔误（`ls tests/... | wc -l` 129→139）。

- **2026-10-21 通用 AXI4-Lite slave 协议规范形态收敛** → `axi4-lite-generic-slave-conformance-2026-10`（新 capability `axi-slave-conformance`）。`AxiLiteSlave`（`include/axi4/axi4_lite_slave.h`）此前**一条**都不满足 6 个 AXI4-Lite peripheral 已确立的规范形态，本 change 把它收敛到同一套四件套：`rst_n`（低有效，**在时钟沿生效**）+ 全部 `ch_reg` 复位 pattern + **AW→W 相位分离** + 写/读**地址锁存** + `bvalid`/`rvalid` **保持到 BREADY/RREADY** + `busy` 只在事务真正完成时释放 + 未映射地址 **DECERR**（不再静默别名）+ 空写仍 `OKAY`。**修复的静默缺陷**：① 写/读地址用活的 `io().awaddr`（AW 后改写地址 → 写错寄存器）；② `bvalid`/`rvalid` 组合单拍（合规 master 看不到 BVALID → 永久死锁）；③ `busy` 在裸 `bready` 上清零（两笔写事务交叠）；④ `awaddr>>2 & 3` 掩码（`0x100` 别名到 reg0）；⑤ AW/W 必须同拍（与相位分离型 master 不兼容 —— `AxiToAxiLiteConverter` 正是相位分离型，`examples/axi4/phase3a_complete.cpp` 的 AXI-Lite 读写路径**今天是死的**）。**行为变化（回退点）**：同拍 AW+W **不再被接受**（`aw_done` 是寄存器，AW 握手当拍仍为 0）→ master 必须保持 `WVALID` 到 `WREADY`（AXI 合规义务），与 6 个 peripheral 及主 spec 一致。`AxiToAxiLiteConverter` 加 `rst_n` 透传（`axil_rst_n`）+ 状态机复位 pattern（此前无任何复位 pattern）。`NUM_REGS` 未 honor → 改 `static_assert` 在编译期暴露（不删除参数、不让它生效：后者需本仓库不存在的寄存器数组原语 + 触发 CHWARN + O(N) 节点爆炸 + 零使用场景）。删除死代码 `byte_lane.h::byte_lane_write()`。新增 `tests/test_axi_lite_slave_conformance.cpp`（15 个 `DUAL_BACKEND_TEST_PAIR` = 30 个 TEST_CASE，interpreter + verilator 双跑）。**spec 锁解锁**：`dual-backend-test-coverage` 的「9 个 verilator 测试 MUST 保留原状」与「不破既有 spec 锁」两条 Requirement 经 MODIFIED 解锁（`test_verilator_trace_parity.cpp` / `test_axi_lite_verilator_e2e.cpp` 需接 `rst_n` + 写事务改两拍），`verilator-backend-e2e` 的写拍信号期望同步修正。**文档纠正**：`include/axi4/AGENTS.md` 与 6 个 peripheral 头注释的「低有效**异步**复位」措辞不准确 —— `select(!rst_n, init, ...)` 落在 `ch_reg` 的 `next` 表达式上、由时钟沿采样，实为**沿上生效**；「组合求值是单遍、**无拓扑序**」同样不准确 —— 组合指令列表来自 `context::get_eval_list()` 的**拓扑排序**（`src/core/context.cpp:273` 沿 src 边递归），真实约束是「用当前值 vs 用下一个值」的时序语义 + 纯组合环在 `initialize()` 触发 `CHFATAL`。CTEST_TOTAL 177→178，non-perf 166→167，`tests/test_*.cpp` 107→108，`ctest -L verilator_e2e` 28→29。
- **2026-10-21 撤回 mem 读端口时序实验** → 复核上一会话遗留的未提交实验（`include/ast/mem_port_impl.h` + `src/ast/mem_port_impl.cpp` 的「EXPERIMENT B2」：给 `data_output` 补 `add_src(read_port)` 数据流边 + 读端口改写自身 `data_map` 槽位）后**判定不可提交**：① 该边使 `proxyimpl` 拿到 `src(0)` → `src/codegen_verilog.cpp::print_proxy` 额外发射 `assign <proxy> = <read_port>`，而 `type_mem_read_port` 节点**不在** wire 声明列表（`print_header` 的 wires 收集）→ 生成 Verilog 引用未声明信号 + 同一 wire 双驱动 → `test_cache_sync` / `test_branch_predictor_v2` / `test_verilator_memory_e2e` / `test_verilator_complex_e2e` / `spinalhdl_branch_predictor_v2` 5 个转红。② 同一会话更早的 commit `5fec554`（标题为 docs(openspec)）**夹带**了 `src/simulator_init.cpp` 的「EXPERIMENT（方案 B）」：把 async read port 从 `sequential_instr_list_` 挪进 `combinational_instr_list_` —— 与本仓库既有约定（aread/sread 均在 posedge 求值，见 CONVENTIONS）冲突，并使 `test_mem_comb_read` 的「同拍写+aread 竞态」用例（钉住 Simulator 返回写前值 / Verilog 返回写后值）转红 → **HEAD 自 `5fec554` 起即为红**。本次**回滚**该夹带改动（`git checkout 5fec554^ -- src/simulator_init.cpp`），非 perf ctest 恢复 **167/167 全绿**。B2 实验**已转成独立 openspec change 提案** `sim-mem-read-timing-align-2026-10`（`openspec/changes/sim-mem-read-timing-align-2026-10/`，提案 + `mem-read-timing` capability 的 RENAMED ×2 + MODIFIED ×2 delta + tasks；**完整 diff 存于 proposal.md 附录 A**），原 stash 已 drop（避免后人 `git stash pop` 踩 5 个红测试）。该 change 的风险面已写明：改的是 **Simulator 时序语义**（非局部修复）→ 需同步 `docs/simulation/ARCHITECTURE.md`「Memory read port timing」+ 本文件 CONVENTIONS + 钉住用例反转 + RV32I/cache/FIFO/perf 全量回归，**不得**与 AXI4 变更混提。
- **2026-10-21 `ch_mem::aread` 时序对齐落地（drift 消除）** → `sim-mem-read-timing-align-2026-10`（capability `mem-read-timing`，RENAMED ×2 + MODIFIED ×3）。上条「撤回 mem 读端口时序实验」的 B2 实验**以补齐 codegen 配套的方式重新落地**：`aread`（async_read）从 `sequential_instr_list_` 改入 `combinational_instr_list_`（0-cycle，与 Verilog `assign proxy = mem[addr];` 一致），`sread`（sync_read）**留在时序表**（1-cycle，与 `always_ff` 一致 → `imem` 的 `pc_lag` 对齐不受影响）。**实现要点**：① AST 上建立 `read_port → data_proxy` 的 `src` 边（`mem_read_port_impl` 构造函数）—— interpreter 的求值顺序来自 `context::get_eval_list()` 的拓扑排序且**只沿 src 边递归**，不加边就无法表达「端口先于代理」；② **async 与 sync 读端口都改写自身 `data_map` 槽位**（只改 async 会让 sync 恒读到 0 —— 实测 3 个内存套件转红）；③ codegen 三处配套：`print_proxy` 跳过「`src(0)` 是 mem read port」的代理（避免双驱动）、**`print_output` 的代理链遍历不得越过 mem read port**（否则 `assign out = <read_port>` 引用**未声明信号** → 生成非法 Verilog，Verilator 报错与真因相距甚远）、`type_mem_read_port` **MUST NOT** 进 wire 声明列表（否则产生声明但无驱动的悬空 wire，违反 ZERO-DEBT）。**行为变化（可观测）**：① 寄存器驱动的读地址不再滞后 1 拍（`aread` 与 Verilog `assign` 完全一致）；② 同拍写+`aread` 竞态返回**写后值**（原钉住写前值）—— `tests/test_mem_comb_read.cpp` 的 `[mem][aread][race]` 用例已反转期望值；③ **FIFO 的 `dout` 在 pop 拍移位一拍**（`assign dout = mem[rd_ptr]`，`rd_ptr` 沿前进 → 沿后看到的是**下一个**队首；改后才与 Verilog 一致）—— 消费者需**在 pop 沿之前**采样 `dout`（FIFO 协议）。⚠️ 此前**全仓无任何断言**能发现 ③（`tests/test_fifo_example.cpp` 全是结构检查、两个 sample 只打印不校验、ctest `spinalhdl_fifo` 只查 `empty`）→ 本次补了 `tests/test_fifo_example.cpp` 的**行为断言**与 `tests/test_mem_comb_read.cpp` 的「生成 Verilog 不得引用未声明信号」护栏（实测撤掉 codegen 配套即抓到 4 处未声明引用）。**JIT 不受影响**：含 mem 读端口的设计 JIT 整体编译失败（`jit_compiler.cpp:295` → `jit_ir_gen_lnode_state.cpp:58` `UNSUPPORTED_OP`）→ 永远回落 interpreter。
- **2026-10-22 bundle 字段改为一等节点（`bundle-master-slave-io-2026-10`）** → `docs/adr/ADR-042-bundle-field-first-class-nodes.md`（新 ADR，**supersede** ADR-014 §4.1 第 4 条的切片确认项与 ADR-002 的变通思路）。**起因**：`samples/fifo_bundle.cpp` 一直失败（pristine HEAD 即 `empty=0`/exit=1）—— 审计追出**一条缺陷链**，根因是 `as_master()`/`as_slave()` 经 `set_role()`→`create_field_slices_from_node()`（`include/core/bundle/bundle_base.h`）把每个字段**重绑定**成「零字面量总线」的**位切片** ⇒ **设计只读不写的字段恒为 0**。**决定性探针**：TB 驱动 master 的 `push=1` 而 slave 的 `io.push` 读到 **0** ⇒ **FIFO 从来没看到过 push/pop、从来没写过数据**。下游症状：`get/set_bundle_value` 走常量转换/节点重绑定、字段连接用 `operator=`（重绑定）⇒ 原驱动被孤儿化、`connect()` 方向盲、`fifo_bundle` 的 `push` 方向指认错误。**本次**：① 字段改为**一等节点**（无 src 的 `proxyimpl` 值代理）⇒ 只读字段不再恒 0；② 字段连接改用 `operator<<=`（**数据流边**）⇒ 不再孤儿化既有驱动（设计与连接的**顺序无关**了）；③ `connect()` 改**方向感知**（参数顺序 `connect(src,dst)` ≡ `helper(dst.field, src.field)`）；④ `fifo_bundle` 的 `push` 归到 master OUT（其余 4 个字段本就镜像）；⑤ 顶层改用普通端口（bundle 成员不会成为 Verilog 顶层端口）。**回归护栏**：新增 `tests/test_bundle_master_slave.cpp`（**8 用例 / 30 断言**，覆盖 TB→slave / slave→master 两个方向 + 方向元数据断言 + 未连接 bundle 的槽位读写 + 64/128 位宽度边界；⚠️ 2026-10-22 订正：原文写「5 用例 / 19 断言」是**计数漂移**），并做了**变异验证**：逐项改坏 D0/D1/D2/D3/D4/D5 **六项全部被该护栏抓到**（其中 D5「push 方向反转」**只有**方向元数据断言能抓 —— 连接级测试对同方向字段会碰巧接对）。**遗留债务**（记录不修）：`bundle_concat`/`bundle_slice_view`/`deserialize_bits_to_fields()` 仍依赖切片重绑定、`bundle_base::operator=` 不同步字段成员、`get/set_bundle_value` 的去留。CTEST_TOTAL 181→182，non-perf 170→171，`tests/test_*.cpp` 111→112。
- **2026-10-21 mem 读端口时序纳入双后端 parity 矩阵** → `dual-backend-mem-read-timing-parity-2026-10`（MODIFIED ×2 + ADDED ×1：`dual-backend-test-coverage`；MODIFIED ×2：`mem-read-timing`，**仅行号引用 → 名称引用**）。**起因**：`sim-mem-read-timing-align-2026-10` 的核心主张是「interpreter == Verilog」，但审计发现**没有任何跨后端测试验证它** —— capability `dual-backend-test-coverage` 的 R6 排除清单第 3 条把 **aread-based 设计**排除在外（理由正是该 change 消除的 drift），31 个 `verilator_e2e` 套件**没有一个跑过 `aread`**。⇒ 那条排除项是在**掩盖一个真实的 parity 缺口**。**本次**：① R6 排除清单删去 aread 项（「排除清单由 spec 引用 grep 模式定义」里的 `grep -L aread` 过滤环节同步删除）；② cache Sync/Async 分类要求解除「Async 强制 golden-value」的禁令（golden-value 降为可选；**本次不**改造既有 Async cache 测试）；③ ADDED「mem 读端口时序 MUST 有双后端 parity 覆盖」；④ 新增 `tests/test_mem_read_timing_dual.cpp`（1 个 `DUAL_BACKEND_TEST_PAIR` = 2 个 TEST_CASE，DUT 用**寄存器驱动**的地址 + 顶层 `ch_out` 观测）—— **实测非空转**：临时把 D2 回退为 posedge 求值 → interpreter 半边转红（`0xA1 != 0xE5`）而 verilator 半边仍绿 ⇒ 证明两后端确实曾分歧。⑤ 清理三处**已失效**的注释（`tests/dual_backend_fixture.h` 的 Out-of-scope 清单 / `tests/test_verilator_trace_parity.cpp` 的 fixture 约束 / `mem-read-timing` spec 的两处行号引用）。⑥ 补 `tests/test_mem_timing.cpp` 的 **sread enable 拉低**路径覆盖（此前零覆盖：读端口改写自身槽位后，该路径承载了「sync 恒读 0」陷阱的语义；断言 enable 拉低 → 端口**保持**上次值，与 Verilog `always_ff` 的 hold 语义一致）。CTEST_TOTAL 180→181，non-perf 169→170，`tests/test_*.cpp` 110→111，`ctest -L verilator_e2e` 31→32。⚠️ **未纳入本次**：`samples/fifo_bundle` 的既有失败（`fifo_bundle::as_slave_direction()` 把 `push` 声明为输出 + sample 未接 read data → **共享 bundle API**，需独立立项）。
- **2026-10-21 通用 AXI4 Full slave 规范形态 + 多 beat burst 语义落地** → `axi4-full-generic-slave-burst-2026-10`（新 capability `axi4-full-slave-burst`，ADDED ×7）。`Axi4Slave`（`include/axi4/axi4_full.h`）此前**一条**规范形态都不满足，且多 beat burst 语义**基本不存在**（写状态机每笔事务只接受 1 个 W beat → 后续 beat 静默丢弃；写地址用活的 `io().awaddr` 且 burst 内不递增；读侧每个 beat 返回同一个寄存器值；`AxiBurst` 枚举零引用；`awlen` 写侧完全被忽略；`MAX_BURST_LEN` / `NUM_REGS` 两个模板参数未 honor；未映射地址静默丢弃且响应恒 `OKAY`）。本次重写为「同源但不同形」的规范形态：`rst_n`（低有效，**在时钟沿生效**）+ 全部 **37** 个 `ch_reg` 的复位 pattern + AW→W 相位分离 + 写/读地址锁存 + `bvalid` 保持到 `bready` / `rvalid` 保持到 `rready` + 未映射地址 → `DECERR`；⚠️ **写 / 读方向各自独立 outstanding**（AXI4 的 AW/W/B 与 AR/R 是独立通道组）→ **不**使用共享 `busy`（照抄 `AxiLiteSlave` 的读写互斥形态属于行为回退）。burst 语义：`awlen`/`arlen` 按「beat 数 − 1」解释 → 一笔事务 = `len + 1` 个 beat；`INCR` 每 beat 前进 `2^awsize` 字节（**查表**实现，MUST NOT 用运行期移位）；`FIXED` 地址不变；`WRAP` → `SLVERR` **明确拒绝**（不静默当 INCR）；逐 beat 用**当拍** `wstrb` 重新展开掩码；`wlast` 与预期 beat 数不符 → `SLVERR`（已写入的 beat 不回滚）；`awlen + 1 > MAX_BURST_LEN` → `SLVERR`；INCR 越界 beat 被抑制 + 事务以 `DECERR` 结束；读侧 `rvalid` 为**流式**形态（整个 burst 连续为 1，每拍一个 beat）。模板参数 honor 化：`NUM_REGS` 固定 16（`static_assert` 编译期暴露，裁决为「固定 16 + static_assert」而非改名，与 `AxiLiteSlave` 同源）、`MAX_BURST_LEN` 真正生效、`DATA_WIDTH` MUST ≤ 64（头注释「128–1024 位」已修正）。**实例化点全量接线 `rst_n`**（未接线 = 永久复位 = 零编译错误的静默破坏）：`examples/axi4/axi4_full_example.cpp`（顶层 wrapper **透传** `rst_n`，其 main() 不仿真）、`tests/test_axi_slave_byte_lane.cpp`、`tests/test_verilator_memory_e2e.cpp`。新增 `tests/test_axi4_full_burst.cpp`（11 个 `DUAL_BACKEND_TEST_PAIR` = 22 个 TEST_CASE，interpreter + verilator 双跑）。**spec 锁解锁**：`dual-backend-test-coverage` 的「9 个 verilator 测试 MUST 保留原状」「AXI4 peripheral behavior test SHALL 走 DUAL_BACKEND_TEST_PAIR」「AXI4 peripheral MUST 支持字节写」三条经 MODIFIED 解锁 （`test_verilator_memory_e2e.cpp` 接 `rst_n` + 4-beat 写**补数据断言** + stimulus 改为 AW/W 相位分离）；`axi-slave-conformance` 的「通用 AXI4-Lite slave MUST 提供低有效复位」经 MODIFIED 把指向 change 名的引用改为指向 capability。CTEST_TOTAL 178→179，non-perf 167→168，`tests/test_*.cpp` 108→109，`ctest -L verilator_e2e` 29→30。**已 archive**：`openspec/changes/archive/2026-10-21-axi4-full-generic-slave-burst-2026-10/`，新 capability `openspec/specs/axi4-full-slave-burst/spec.md`（ADDED ×7，archive 后已补写 `## Purpose`）；主 spec 内的 change 名引用已全部改为指向 capability（无 dangling 指针）。
- **2026-10-21 遗留 AXI peripheral 测试清理 + `rst_n` 接线护栏** → `legacy-axi-peripheral-test-cleanup-2026-10`（MODIFIED ×1：`dual-backend-test-coverage`）。**起因**：实施 `axi4-full-generic-slave-burst-2026-10` 时做全仓 `rst_n` 接线清点，连带发现 3 个遗留 AXI4-Lite peripheral 测试已是空壳：`tests/test_axi_spi.cpp` 与 `tests/test_axi_pwm.cpp` 里的 `axi_lite_write` / `axi_lite_read` **定义后零调用**（死代码，且含 5 处**无界** `while (ready == 0) tick();` —— 一旦被调用即 hang 到 ctest TIMEOUT 而非断言失败）；`tests/test_axi_i2c.cpp` **零** `set_input_value`；三者的 DUT 均**不驱动 `rst_n`** → 恒为**永久复位**（零编译错误的静默破坏）。这些文件的 `_behavior` 双后端双胞胎（`test_axi_{spi,pwm,i2c}_behavior.cpp`）已接 `rst_n` 且真跑 AXI 事务，覆盖已被完全接管。**本次**：删除 4 个零调用死 helper（连带 5 处无界等待）；`test_axi_spi.cpp` 的 6 个 device 用例驱动 `rst_n = 1`（DUT 不再永久复位）；新增 **`scripts/verify_rst_n_wiring.sh`** 静态护栏（**per-test-case** 粒度：「仿真了带必需 `rst_n` 端口的组件的用例 MUST 驱动它」+「wrapper MUST 透传 `rst_n <<=`」；只认**真实驱动**（`set_input_value(...rst_n...)` / `rst_n <<=`），**注释里提到 `rst_n` 不算数**；已挂进 CI 的 2 个 job）+ 新增 `tests/test_axi_rst_n_guard.cpp`（**运行时**护栏：故意不驱动 `rst_n` → 断言无 B/R 响应 + 寄存器保持初值，4 个 TEST_CASE 双后端）。⚠️ **护栏当场抓到本会话自己弄丢的 3 行驱动**（备份/恢复实验导致）→ 证明它有效。CTEST_TOTAL 179→180，non-perf 168→169，`tests/test_*.cpp` 109→110，`ctest -L verilator_e2e` 30→31。⚠️ **护栏对自身运行时护栏的豁免**：`tests/test_axi_rst_n_guard.cpp` **故意不驱动 `rst_n`**（那正是它要断言的行为）→ 静态护栏 MUST 豁免它，豁免标记为文件里的 `rst_n_guard: intentionally-unwired` 行；豁免**仅对文件名含 `rst_n_guard` 的文件生效**（往普通测试文件塞标记**不豁免**，实测仍抓到 10 处），且护栏会在 CI 日志打印 `::notice` 点名被豁免文件（**豁免不是静默的**）。**已 archive**：`openspec/changes/archive/2026-10-21-legacy-axi-peripheral-test-cleanup-2026-10/`；`dual-backend-test-coverage` 的「AXI4 peripheral behavior test SHALL 走 DUAL_BACKEND_TEST_PAIR」经 MODIFIED 解锁那 3 个遗留文件的受限清理，并把「未接线 rst_n MUST 有自动化护栏」写成 Scenario。
- **2026-10-22 `fifo_bundle` 的读数据通路** → `fifo-read-data-path-2026-10`（**ADR-044**，capability `bundle-master-slave-io` MODIFIED ×2：方向指认 + 打包式 API 适用范围）。**起因**：`fifo_bundle<T>` 的 `data` 字段被**写数据**与**读数据****双工共用** ⇒ slave 侧**无处输出**读到的数据 ⇒ **该协议的读通路根本不存在**（`samples/fifo_bundle.cpp` 算出 `data_out` 后**直接丢弃**）；⚠️ 该缺陷**不可见**是因为 ADR-042 只修掉了「只读字段恒为 0」⇒ sample 变**绿**了却仍然**没有实现读通路**（「**绿 ≠ 对**」）。**本次**：① **形态 A** —— 加**独立的** `rdata` 字段（master IN / slave OUT）⇒ 总宽 `W+4` → `2W+4`；⚠️ **`rdata` 追加在字段序列末尾** ⇒ 既有 5 个字段的位偏移**完全不变**（`kFifoPushBit` 等常量只需**追加**、不需重排）；② 读通路用 **`aread`（0-cycle 组合读）** ⇒ 与生成的 Verilog `assign dout = mem[rd_ptr];` 逐拍一致；③ **FIFO 协议写死**：`dout` 在 pop 沿**之后**指向**下一个**队首 ⇒ 消费者 MUST 在 pop 沿**之前**采样；`empty` 时 `rdata` 是 **don't-care**（MUST NOT 被强制为 0 —— 那会掩盖 FIFO 空的真实状态）；④ ⚠️ **打包 API 的能力回退**：总宽 > 64 位时打包式 API **显式拒绝** ⇒ `W ≥ 31` 从「可用」变成「报错」（此前 `W ≤ 60`）⇒ ADR 裁决为「接受回退 + 写明逐字段替代路径 + 在 capability 里记录」；⑤ **行为级护栏**：`tests/test_bundle_master_slave.cpp` 新增「读数据通路」用例（推入 0x5A ⇒ `rdata == 0x5A`；再推入 0x3C ⇒ `rdata` **仍是 0x5A**（0-cycle ⇒ `rd_ptr` 未动）；pop 沿生效 ⇒ `rdata == 0x3C`（**下一个**队首））⇒ **变异验证**：去掉 DUT 的 `io.rdata <<= mem.aread(rd_a);` ⇒ 转红（1 failed / 33 assertions）⇒ 真护栏；⑥ **6 处**硬编码断言同步（⚠️ 提案原表只列 4 处 ⇒ `tuple_size_v<decltype(__bundle_fields())>` 那 **2 处**漏网 ⇒ `ctest` 报 `test_bundle_bitstream` 失败（`6 == 5`）⇒ 才被补上）；⑦ `samples/fifo_bundle.cpp` 实现读通路 + **写死期望值表**（该 sample 是 `tick()` **之后**才采样 ⇒ 极易差一拍）+ 顶层加 `ch_out<ch_uint<2>> rdata`；`samples/minimal_fifo_bundle.cpp` **显式驱动** `rdata`（否则新字段恒 0 ⇒ 静默失效）+ 顺带修 `io.full = false;` 的**节点重绑定**（ADR-042 已把 `operator=` 定性为「不是连接手段」）。⚠️ 生成 Verilog 实测含 `logic [1:0] top_rdata;` + `assign top_rdata = top_fifo_inst_mem_aread_data_proxy;` 且**无未声明引用** ⇒ `aread` 的 codegen 三处配套坑仍成立。CTEST_TOTAL 不变（184 —— 本次是**在既有 target 里加用例**）。
- **2026-10-22 修复 9 个禁用 sample + 3 处 chlib 空操作数缺陷** → `disabled-samples-remediation-2026-10`（capability `sample-regression-guard` ADDED ×1：「禁用清单 MUST 可收缩」）。**起因**：`samples/disabled_samples.txt` 登记的 **14 个** sample **一个都编译不过** ⇒ 作为「活文档」的价值为 0。**本次**：① **实测 14 个的**全部** error 数 = 229**（不是「14 个问题」）⇒ 提案原有的根因表（按**首个** error 统计）严重低估工作量 ⇒ `spinalhdl_component_function_area_example` 独占 **98** 个（43%）。② **9 个已修并注册**（清单 **14 → 5**，`CH_SAMPLE_TARGETS` **26 → 35**）：组 A 5 个（十六进制字面量 `_d` → **`_h`** —— ⚠️ **不是**去掉后缀：`lit_dec::is_escape` 只认 `'\''`；且 `1_d`/`0_d` 是十进制、**本来就正确**）+ 组 C/D1/E 4 个（`CH_BUNDLE_FIELDS` → `CH_BUNDLE_FIELDS_T`（ADR-043）/ `chlib/fragment.h` → `bundle/fragment.h` / `as_master() override` → `as_master_direction()` / `set_bundle_field_value()` 是 **private** ⇒ 改用 `ch_uint` 驱动成员）。⚠️ 实测发现并修进各 sample 的 **4 个约束**：**所有节点 MUST 在 `ch::Simulator` 构造之前创建**（否则 `get_value()` 读到 "Value not found"）／**TB 驱动信号 MUST 用 `ch_uint<N>`**（`set_input_value()` 没有 `ch_bool` 重载）／chlib 组合子对 stream 字段做**值**运算 ⇒ MUST 用 `=`（节点重绑定）而非 `<<=`（proxy 节点 ⇒ "Invalid operands"）／chlib 结果对象里**有些字段根本没被驱动** ⇒ 读它们会 CHABORT ⇒ sample 只读被驱动的字段。③ **3 处 chlib 缺陷修复**（`include/chlib/stream.h`，proposal D5 显式记录为**框架层例外**）：`stream_fifo` 的读使能、`stream_fork` 的 ready 链、两个 arbiter 的 `output_stream.ready` —— 全是「**先读后写**」⇒ **空操作数** ⇒ `node_builder` 报 "Invalid operands for binary operation" ⇒ **`stream_fifo` / `stream_fork` / arbiter 此前完全不可用**；⚠️ 之所以**长期无人发现**：`tests/chlib/test_stream.cpp` 的 "Stream: Stream FIFO" 用例**只做结构断言** ⇒ **零行为覆盖** ⇒ 本次补**行为级**用例（3 组断言）+ **变异验证**（改回原写法 ⇒ 转红）。④ **剩下 5 个逐个定性**（不是「还没来得及改」，而是各自被一个**具体的框架层缺口**挡住）：`stream_component_example` + `stream_handshake_example`（依赖 `chlib::stream_fifo` 的背压语义，而其**读使能硬编码为 `pop_ready = true`** ⇒ FIFO 永远在排空 ⇒ **`full` 不可达** ⇒ 反压场景**无法演示**）/ `conditional_demo`（`_if` 条件块内的寄存器赋值捕获是**空实现** ⇒ 改完能编译但计数器**永远不计数**）/ `spinalhdl_component_function_area_example`（需**重写**，独立立项）/ `if_demo`（需**框架层新能力**）⇒ 各自的**归位条件已指向那个具体缺口**。⑤ 顺带修正 POD bundle sample 的**位偏移**：POD 是按**字节 memcpy** 进 uint64 数组的（**不是**位紧凑打包）⇒ 旧 sample 用的 0/64/96/112/120 连续位偏移是错的 ⇒ part2 起全部读回 0。CTEST_TOTAL 不变（samples 不是 ctest target）。
- **2026-10-22 examples 纳入自动化运行护栏** → `examples-runtime-coverage-2026-10`（新 capability `example-runtime-coverage`）。**起因**：`examples/` 的 32 个 `main()` 程序**只有编译覆盖、没有运行覆盖**（CI 里 `grep -rn "run_all_ported"` ⇒ 0 命中）⇒ example 的运行时崩溃无人知晓。**本次**：① **跟踪集合单一来源** —— 新建 `examples/CMakeLists.txt`，`CH_TRACKED_EXAMPLE_TARGETS`（28 个）**同时**驱动聚合 target `all-examples` 与运行护栏（根 `CMakeLists.txt` 的 21 个 `add_subdirectory(examples/...)` 一并迁入 ⇒ 二进制目录**完全不变**）；② **修掉护栏自身的静默缩面** —— 旧 `run_all_ported_tests.sh` 的缺失二进制分支在 `set -euo pipefail` 下 `return 2` ⇒ **脚本在第一个缺失处直接中止**（exit=2、报告被截断、汇总走不到 ⇒ 比 SKIP 更坏）⇒ 改为「缺失分支与失败分支**同构**（记 FAIL + 继续）+ **C2 数量守恒**（EXECUTED == 跟踪数）+ **C1 注册一致性**（已构建程序必须被跟踪或登记在 `examples/disabled_examples.txt`）」；③ 逐例日志落 `build/logs/examples/<name>.log`（原先全丢 `/dev/null` ⇒ CI 里失败只剩退出码）+ CI 上传 artifact；④ `timeout`/`gtimeout` 回退（macOS 本地开发者的门本来就是坏的）；⑤ **新 CI job `examples-runtime`**（Linux-only，`timeout-minutes: 30`，**含 LLVM + g++-13 工具链** —— 根 `CMakeLists.txt:13` 的 `CH_JIT_ENABLE` 默认 ON ⇒ 裸 runner 上 configure 即失败）；⑥ `examples/disabled_examples.txt` 登记 **23** 项（3 个 verilator demo + 1 个未注册 template + **19 个 `examples/riscv-mini/` 的 Catch2 测试二进制** —— ⚠️ `grep -rn "add_test" examples/` = 0 ⇒ 它们**每次 CI 都编译、却从未被执行**，是比 4 个 demo 严重一个量级的缺口）。⚠️ **实测基线 28/28 全绿** ⇒ 豁免清单**为空** ⇒ 豁免机制无现成探针 ⇒ 其验收改用**人为变异**。**变异验证（3 项全被抓到）**：移走一个二进制 ⇒ 记 FAILED + **其余 27 个仍被执行** + exit=1 + C2 MISMATCH；新增一个未跟踪二进制 ⇒ C1 UNTRACKED；缺失时**不中止整轮**。CTEST_TOTAL 不变（examples 不是 ctest target；那 19 个 Catch2 target 的 `add_test` 属独立立项）。
- **2026-10-22 samples 纳入自动化回归护栏** → `samples-regression-guard-2026-10`（新 capability `sample-regression-guard`）。**起因**：`samples/` 的 **40 个源文件零自动化覆盖**（`grep -c 'samples/' tests/CMakeLists.txt` = 1 且是注释行；`grep -c 'samples/' run_all_ported_tests.sh` = 0）⇒ 实测发现 **2 个既有 segfault 长期无人知晓**（`fifo_bundle` 已由 `bundle-master-slave-io-2026-10` 修掉；`nested_bundle_demo` 归 `bundle-ecosystem-hardening-2026-10`）。**本次**：① 新增 `scripts/run_all_samples.sh`（护栏，CI job `samples-regression`，**Linux-only** + job 级 `timeout-minutes: 30`）；② 修 `samples/switch_demo.cpp`（补 `ch::core::context` + `ctx_swap` —— `make_uint<4>(0)` 在无 context 下建节点失败 ⇒ nullptr 解引用，该文件 9 行 / 17 处同源）；③ **覆盖集合守恒**（护栏自身的盲区，与所治之病同型）：**C1 注册一致性**（每个 `samples/*.cpp` 要么在 `CH_SAMPLE_TARGETS`、要么在带理由 + 归位条件的 `samples/disabled_samples.txt`）+ **C2 数量守恒**（实际执行数 == 已注册数）+ **C3 缺失二进制 = 失败**（`run_all_ported_tests.sh` 的 `SKIPPED (binary not found)` 语义对回归护栏太弱 —— 那正是「sample 静默从护栏里消失」的形态）；④ **豁免语义统一**（豁免项**仍被执行**，只影响失败计数；一旦转绿 ⇒ 报 **stale** 并失败 ⇒ 豁免不得永久残留；每条豁免以 `::notice` 点名，**豁免不是静默的**）；⑤ 16 个未注册 sample 逐个定性：**2 个免改可编译**（`dag_compare` / `tlm_bundle_demo` —— 后者是 `deserialize<>` 路径的 sample 级消费方，`samples/tlm_bundle_demo.cpp:121`）⇒ 补进 `CH_SAMPLE_TARGETS`（24 → **26**）；**14 个不能编译** ⇒ 登记进 `samples/disabled_samples.txt`（逐个带根因：`0xAB_d` 字面量后缀不被 `lit_dec` 接受 / `part1/part2` 不再是类型名 / `context::get_default_clk` 改名 / `stream_fifo` 构造签名漂移 / `chlib/fragment.h` 不存在 …）⇒ 它们的腐坏从「静默」变成「可见」。**变异验证（5 项全被护栏抓到）**：stale 豁免 ⇒ 失败；sample 无归属 ⇒ C1 失败；缺失二进制 ⇒ 失败；未豁免 sample 失败 ⇒ 失败；已注册数 ≠ 实际执行数 ⇒ 失败。⚠️ **护栏自身当场暴露一个 bug**：STALE 分支加了 `FAIL` 计数却没进 `FAIL_NAMES` ⇒ 退出码仍是 0（正是本 change 要治的「看起来在工作」）⇒ 已修。**CTEST_TOTAL 不变**（samples 不是 ctest target）。
- **2026-10-22 bundle 生态边角设施的语义契约化** → `bundle-ecosystem-hardening-2026-10`（capability `bundle-master-slave-io` ADDED ×9 + MODIFIED ×2；`bundle-base-integer-ctor` MODIFIED ×1）。**起因**：ADR-042 只覆盖「单 bundle、叶子字段、master↔slave 直连」这条**主路径**；bundle 生态的**边角**（嵌套 bundle / `flip()` / 工厂 / 序列化 / `ch_stream` 连接 / prefix 命名）**既无契约也无断言**，且其中若干处**静默失效**。**本次**：① **D1 prefix 命名**（L1 + L11）—— `bundle_base(const std::string&)` **只存 prefix**（MUST NOT 在基类构造期调虚函数触碰尚未构造的派生类成员 ⇒ **UB / segfault** 的根除；实测 `samples/nested_bundle_demo` 从 segfault 变 exit=0）+ 命名**内生于建节点**（`create_field_proxy_nodes()` 用「prefix + 字段名」建名 ⇒ **幂等** + **无空窗**；此前 prefix 机制是「空壳」—— `set_field_name()` 对普通信号字段是 no-op ⇒ 叶子节点名**从来**不带 prefix）+ 嵌套 prefix **非虚**下推（⇒ 叶子节点名形如 `outer.inner.field`）；② **D2 逐项唯一裁决** —— `bundle_concat` / `bundle_slice_view` + 工厂 `bundle_cat` / `bundle_slice` **物理移除**（**ADR-043**；仓库内零存活消费者 + `bundle_slice_view` 的 `Start`/`Count` 是**死参数** ⇒ 它**根本不做切片**）+ `deserialize_bits_to_fields()` **改为字段一等节点**（**不是**死代码：经 `deserialize<>` 有 4 处活跃消费方；既有断言**全是宽度断言** ⇒ 该路径此前**零行为覆盖** ⇒ 新增行为级断言）；③ **D3** `flip()` 方向**取反**（master→slave / slave→master / **unknown→slave** ⇒ 8 个现存调用点**零行为变化**）；④ **D4** `master()` / `slave()` 工厂产出**字段节点独立**的 bundle（拷贝会共享字段节点 ⇒ 先 `detach_field_nodes()`；**总线节点**仍共享 —— 拷贝构造语义）；⑤ **D5** `bundle_base::operator=` 的「软件拷贝 / 节点重绑定」语义**显式记录**进 capability（保留但**不是**连接手段）；⑥ **D6** `ch_stream` 的**自由** `operator<<=` 收敛为**数据流边**（此前是节点重绑定 ⇒ 与其它 bundle **不一致**）；⑦ **D8** 删死代码 `internal_direction` + `is_internal_v`（全仓零使用）；⑧ **D9** `get/set_bundle_value` 的**适用范围**写明（**只适用于未连接 bundle** —— 已连接字段的值由设计每拍求值产生，TB 写入会被下一拍覆写）。**新护栏**：`tests/test_bundle_ecosystem.cpp`（15 用例 / 70 断言：prefix 生命周期 5 条 + 嵌套 prefix + flip 三态 + 工厂独立性 + deserialize 节点身份 + `ch_stream` 连接语义 + 已移除设施的**编译期**断言）+ `tests/test_stream_connect_dual.cpp`（**双后端 parity**：自由 `operator<<=` 是仓库里唯一走该运算符的路径，此前**零 parity 覆盖**）+ `tests/test_stream_operators.cpp` 补**行为级 + 区分性**断言（原 10 个用例**全是结构性断言** ⇒ 两种语义下都绿 ⇒ **零信号**）。**变异验证（4 类全被抓到）**：连接退回重绑定 ⇒ 3 处断言红；flip 硬编码 `as_slave()` ⇒ 1 处红；工厂共享节点 ⇒ 1 处红；deserialize 退回切片 ⇒ 1 处红。⚠️ **变异验证当场抓到测试自身的零信号**：`test_bundle_ecosystem.cpp` 漏 include `chlib/stream_operators.h` ⇒ 自由运算符根本没进作用域 ⇒ M1 全绿 ⇒ 已修（并写入文件头注释）。⚠️ **实测更正（与提案的「爆炸半径」判断相反）**：自由 `operator<<=` **只在** include 了 `chlib/stream_operators.h` 的 TU 里参与重载决议 ⇒ 全仓**唯一**真实消费方是 `tests/test_stream_operators.cpp`（`samples/bundle_top_example.cpp` 等走的是**成员** `bundle_base::operator<<=`）⇒ 改前存在「**同一份源码因 include 不同而走两套语义**」的不一致 ⇒ D6 收敛恰好**消除**了该不一致。**CTEST_TOTAL 182→184**（+2 个新 target），non-perf 171→173，`tests/test_*.cpp` 112→114。**已 archive**：`openspec/changes/archive/2026-10-22-bundle-ecosystem-hardening-2026-10/`；`bundle-master-slave-io` 主 spec +9 条 Requirement（6 → 15）；⚠️ `bundle-base-integer-ctor` 的 `## Purpose`（派生类清单）**delta 不合并** ⇒ 已**手工订正**为 20 个。
- **2026-10-22 `chlib` FIFO 语义契约化（自保护 + FWFT）** → `chlib-stream-semantics-2026-10`（**ADR-045**，新 capability `chlib-stream-semantics` ADDED ×3 + `verilator-e2e-coverage` MODIFIED ×1；立项自 `2991eed` 的对抗审稿 **REJECT**。⚠️ 归档后对抗审稿又抓到 1 个 BLOCKER：delta 曾误并入「构造期纪律 / 两阶段 ready」两条 Requirement（对位后续立项 `chlib-stream-ready-ownership-2026-10`，现存代码不满足）⇒ 已从主 spec 与 archive delta 收口移除，in-force 契约 = 3 条）。**起因**：① `2991eed` 只修「先读后写 ⇒ 空操作数」（构造期崩），**没修数据通路** —— 实测 `chlib::stream_fifo` 推入 0x5A 后前 4 拍 `payload` 全 `0x0`（1-cycle `sread` ⇒ `payload` 与 `valid` 不同拍）；② 其新增的「行为级」用例**只断言 occupancy/empty、从不断言 payload** ⇒ 对上述缺陷**零信号**，「变异验证 ⇒ 真护栏」的自证只区分「能跑 vs 崩」。**本次**（⚠️ 根因 R「ready 所有权」**未动**，单独立项见 Non-Goals #6）：① **[Phase 1] `sync_fifo` 自保护**（`include/chlib/fifo.h`）—— 写口 / 写指针 / 读指针改用与 `count` **同源**的 `will_write` / `will_read`（此前裸信号 ⇒ 满写覆写队首 `[255,2,3,4]`、空读指针自由运行 ⇒ 之后写入的元素永远读不出）+ 删 `threshold` 死参数；② **[Phase 2] `stream_fifo` FWFT（0-cycle）** —— `sync_fifo` 增加 `aread` 读端口暴露 `q_async`（0-cycle 队首视图；`q` 的 1-cycle `sread` 语义**不变** ⇒ 既有断言零改动；承重不变量是「sread 端口先于 write 口创建」—— 同在 `sequential_instr_list_` 无 src 边时 posedge 求值序回退到节点创建序；`aread` 在 comb 表、创建位置对 sread 时序零影响），`stream_fifo.pop_stream.payload` 改用 `q_async`）；③ `DEPTH` MUST 为 2 的幂 `static_assert`（`compute_idx_width` 会把非 2 幂映射到下一个 2 幂 ⇒ 实际深度 ≠ 声明值；外溢面 = `StreamBuilder::queue<N>()`）；④ 修 `stream.h:277-291` 的**错误安全保证注释**（把 `fifo.h` 的 count 门说成读指针门）。**护栏与其判别力**：`tests/chlib/test_fifo.cpp` +5 组断言 / `tests/chlib/test_stream.cpp` FIFO 段改**三元组**断言（⚠️ payload 每拍变化是区分 FWFT 与 1-cycle sread 的前提——payload 恒定时两者只差一拍、总有一拍相同；tick 序号是防「valid==0 那拍碰巧同值」的前提）/ `samples/{stream_fifo_example,spinalhdl_stream_example}.cpp` 补 payload 自检（此前 payload 全 0 也 exit 0）。**变异验证（8 条全转红，两条非判别性护栏除外）**：Phase 1 ×4（`:153`/`:182`/`:287`/`:176+:233+:277`）+ Phase 2 ×2（`:527`，含「payload 常量 0」——修复前恒绿的那条硬指标）+ dual ×1（2 个 TEST_CASE × 两后端 = 4 FAIL）+ sample ×1（两 sample EXIT 0→1）。**双后端 parity**：新增 `tests/test_stream_fifo_dual.cpp`（2 个 `DUAL_BACKEND_TEST_PAIR` = 8 TEST_CASE / 62 断言），DUT 用顶层 `ch_out` 观测（Verilator 不能看深层内部），⚠️ 本文件同时是仓库**第一例**「同一 `ch_mem` 同时挂 `aread` + `sread`」的设计（codegen 多读端口路径已验证）；其 DUT ② `SyncFifoDualDut` 直接驱动 `sync_fifo` 的 `rden` —— 因为 `stream_fifo` 读使能硬编码 `pop_ready == true` ⇒ 队列深度恒 ≤ 1 ⇒ 「pop 沿后指向下一个队首」**只能**在 `sync_fifo` 上观测。**spec 归因订正**：`verilator-e2e-coverage` 的 Sync FIFO Scenario 原文称 `SyncFifoFixture`「简化自 `examples/spinalhdl-ported/fifo/stream_fifo_example.cpp::FiFo`」——该 example 的指针**无**空/满门（cycle 5 起假满卡死）而 fixture **有** ⇒ 归因反了，fixture 才是正确参照。CTEST_TOTAL 184→185，non-perf 173→174，`tests/test_*.cpp` 114→115，ctest 33→34 `verilator_e2e`。
- **后续立项（2026-10-22 新增 3 个）**（**已起草提案，尚未实施**）：① `examples-runtime-coverage-2026-10` —— `examples/` 的**运行**覆盖进 CI（CI 里只有**编译**覆盖 ⇒ example 的运行时崩溃无人知晓；与 samples 侧同型；新 capability `example-runtime-coverage`）；② `disabled-samples-remediation-2026-10` —— 修复 **14 个**禁用 sample 的编译（按**根因分组**推进：字面量后缀 5 / context 访问器改名 1 / `stream_fifo` 签名 2 / 头文件与命名空间 2 / POD bundle 分区 API 2 / 组件 API 1 / `if_demo` DSL 1；每修好一个 MUST **立即**注册 + 移出禁用清单；新 capability delta：`sample-regression-guard` 的「禁用清单 MUST 可收缩」）；③ `fifo-read-data-path-2026-10` —— `fifo_bundle` 的**读数据通路**（L10；`data` 字段被读写**双工共用** ⇒ slave 侧**无处输出**读到的数据 ⇒ FIFO 永远送不出数据；**公开 API 布局变更** ⇒ MUST 先有 ADR-044；倾向形态 A：加独立的 `rdata` 字段）。⚠️ **实测**：加字段后 **4 处硬编码的宽度/字段数断言** MUST 同步（`test_bundle_bitstream.cpp:85,99` / `test_bundle_advanced_features.cpp:75`（**`STATIC_REQUIRE`** ⇒ 编译期断）/ `test_bundle_ecosystem.cpp:487`）⇒ 不改则当场红；④ `chlib-stream-ready-ownership-2026-10` —— stream 组合子的 **ready 所有权**落地（ADR-045 裁决 1「两阶段 ready + `<组合子>_connect_ready` 用 `<<=`」+ 裁决 3「构造期纪律 + grep-lint 自动化检查」6 个组合子 + `fwft_fifo` 重写 + ready 链改造；`chlib-stream-semantics-2026-10` 收口时从 in-force spec 移除的 2 条 Requirement 归口于此 —— **契约起草已毕（ADR-045）但无实现**，落地前现存 `ready = true` 硬编码仍是合法行为）。
- **后续立项**（**已起草提案，尚未实施** —— 2026-10-21）：① ~~`axi4-interconnect-routing-2026-10`~~ ✅ **2026-10-26 已实施并归档**（`openspec/changes/archive/2026-10-26-axi4-interconnect-routing-2026-10/`，见本文件上方同名 NOTES 条目；本条保留为当时的审计记录）—— `AxiInterconnect4x4` 4×4 全路由（AR/R 通道 18 个端口 0 赋值、R 通道用 AW 地址路由、AW 仲裁不含 AR、`build_decoder()` 空壳死代码）+ `AxiLiteMatrix2x2` 活地址解码修正 + 两侧路由矩阵单测（当前**零单测**）。**两份草案已于 2026-10-21 经双路独立复审并修订**：审计缺陷表从 9/12 项扩到 **9/15 项**（新增 `m*_rresp` 从未路由、`awready` 无在途门控、仲裁饿死、slave 3 的 `bresp` 恒 DECERR），并订正了 2 处误报（`m*_bready`/`m*_rready` 是 `ch_in`、DECERR 分支并非不可达）；互连侧补了**未映射地址 error responder**（写侧 `bvalid` 保持到 `bready`、读侧 `arlen+1` 个 DECERR beat + `rlast`）与**复位契约裁决点**。**建议串行：burst 先、interconnect 后**（两者共享 `tests/CMakeLists.txt` / 两个 `AGENTS.md`，并行必然冲突）。**2026-10-21 已定并执行：串行，burst 先落地（已完成）。** 互连层的 `rst_n` 亦已裁决为**暴露**（proposal D5）：互连在 rst_n 链路上是唯一断点（`phase3a_complete.cpp` 顶层 `rst_n` 已透传到 converter/slave，唯独互连 `:75` 断开；`axi_soc_example.cpp` 同理），且「backend reset pulse 保证复位」只在 t=0 成立 —— `Simulator::reset()` 不委派 backend，interpreter 清 0 而 verilator 加载 INIT，**两后端中途复位语义分歧** → 唯一两后端一致的中途复位机制是组件级 `rst_n`。


## C-CLASS REFACTOR (2026-06, completed)


Major refactor splitting the 7 largest hot files into focused, single-responsibility units. **Pure structural decomposition** — no behavior changes, public API unchanged. See `.omo/plans/c-class-major-refactor.md` for the full plan.

### Aggregator pattern
The refactor introduces a standard **aggregator pattern** for hot headers: a slim aggregator file `#include`s per-category files and provides forward declarations for cross-category templates. The per-category files hold the actual implementation.

| Hot file (was) | Aggregator (now) | Per-category files |
|----------------|-----------------|---------------------|
| `include/core/operators.h` (933) | 157 lines | `operators_width.h` (233), `operators_arith.h` (344), `operators_logic.h` (198), `operators_compare.h` (48), `operators_shift.h` (95) |
| `include/core/io.h` (868) | 500 lines* | `io_logical.h` (177), `io_arithmetic.h` (42), `io_shift.h` (44), `io_lit.h` (145) |
| `include/ast/instr_op.h` (714) | 350 lines** | `instr_op_arith.h` (97), `instr_op_logic.h` (100), `instr_op_compare.h` (100), `instr_op_shift.h` (120) |
| `src/simulator.cpp` (1226) | 536 lines | `simulator_trace.cpp` (514), `simulator_init.cpp` (209) |

\* `io.h` retained port class definitions + `operator<<=` + the 4 CHREQUIRE assertions from `bc0cbdb` (ADR-010 Q3 port validation), so it can't be reduced to <100 lines without invasive refactoring.
\** `instr_op.h` retained the 3 template wrapper classes (`instr_op_binary`, `instr_op_unary`, `instr_op_ternary`) + width/concat ops + special ops + all 28+ type aliases, so it can't be reduced to <250 lines without breaking the public API.

### describe() method splits
5 monolithic `Component::describe()` methods broken into per-concern helper methods:

| File | Helpers extracted |
|------|-------------------|
| `axi_spi.h` | `build_clock_generator()`, `build_transfer_fsm()`, `build_interrupt_logic()` |
| `axi_i2c.h` | `build_register_bank()`, `build_i2c_fsm()` |
| `axi4_full.h` | `build_id_handshake()`, `build_data_channels()`, `build_response_logic()` |
| `axi_interconnect_4x4.h` | `build_address_map()`, `build_arbiter()`, `build_decoder()` (doc-only), `build_mux()` |
| `rv32i_pipeline.h` | `build_datapath()`, `build_control_signals()`, `build_forwarding_paths()` |

### Rollback tags
| Tag | Phase |
|-----|-------|
| `pre-jit-split` | Before Phase 0 |
| `interpreter-arith-fix` | Pre-Phase 1 fix (interpreter arithmetic width) |
| `ch-out-truncation-fix` | Pre-Phase 1 fix (ch_out truncation) |
| `post-jit-split` | After Phase 1 (JIT split) |
| `post-bv-split` | After Phase 2 (bv.h + bitvector.h split) |
| `post-operators-split` | After Phase 3 (operators.h split) |
| `post-io-split` | After Phase 4 (io.h split) |
| `post-describe-split` | After Phase 5 (5 describe() splits) |
| `post-simulator-split` | After Phase 6 (simulator.cpp split) |
| `post-ast-split` | After Phase 7 (instr_op.h split) |
| `c-class-refactor-complete` | After Phase 8 (final integration + this doc update) |

Use `git checkout <tag>` to roll back to any phase boundary.

- **CI 平台范围 = 仅 Ubuntu**（2026-11-03 用户裁决：「CI只做ubuntu系统, macos/windows不做」）⇒ macOS-14 leg **已从 `build-and-test` 矩阵移除**（此前它提供 clang/arm64 编译覆盖 ⇒ ⇒ 现在**没有**多平台编译覆盖）；Windows-2022 **不排期**。恢复多平台覆盖 = **独立立项**（不是把 matrix 行加回来）。 JIT path validated nightly (CH_JIT_ENABLE=ON default, -DCH_JIT_ENABLE=OFF only applies to PR-feedback matrix per design notes in .github/workflows/ci.yml).


## 附录 · 从 `## KNOWN LIMITATIONS` 移出的已解决条目（逐字）

> 这两段在 2026-11-05 的精简中从根 `AGENTS.md` 的「**当前限制**」里移出 ——
> 它们描述的是**已消除**的问题，不是当前限制 ⇒ 留在那里会误导读者。

### 段一：RV32I 段（数据前推 / ISA 覆盖边界 / skid buffer 等）

- **`examples/riscv-mini/src/rv32i_pipeline_top.h` 已归位（不再是孤儿头）**（2026-10-25，change `rv32i-pipeline-commit-path-2026-10`）：此前它**零消费者**（唯一消费者 `test_pipeline_smoke` 在 C1 被删除；且端口**全部是输入** ⇒ 无法写出非空洞断言，而 ADR-046 D10 冻结了端口列表）。**2026-10-25 的前置 change 落地了 ADR-046 D10-rev（端口契约修订）**：删 4 个死端口 + 加固件写端口 + 加 27 个输出（11 个功能观测 + 16 个诊断）⇒ 该头成为 `examples/riscv-mini/tests/test_rv32i_soc_dual_parity.cpp` 的 **DUT** ⇒ 零消费者豁免条目**已移除**（`scripts/verify_no_duplicate_rv32i_headers.sh` 的 `EXPECTED_DEAD_ALLOWANCES` = 0）。
- ~~**RV32I 流水线的「无数据前推」约束**~~ —— ✅ **已消除**（2026-10-27，change `rv32i-forwarding-decision-2026-10`，ADR-047 = ADR-046 **D5** 的落地裁决）：lib 流水线**已接数据前推** —— mux = **既有**的 `chlib::ForwardingMux<32>`（`include/chlib/forwarding.h`），**零新增组件**；档位 select **打一拍**（`fwd_a_d1`/`fwd_b_d1`）⇒ 档位 1 = EX/MEM 级、档位 2 = MEM/WB 级的合并写回值；档位 1 的源选择**收进 mux 组件内部**（新增 `is_jump`/`jump_result` 输入）⇒ `JAL`/`JALR` 的写回值是**返回地址**不是 ALU 垃圾。⚠️ **成环仍然被禁止**：数据源的**叶子** MUST 是**流水线寄存器**（MUST NOT 取 EX/MEM 级的**组合输出** —— 那正是 `git show bf78367` 的事故形态）⇒ 护栏见 `tests/chlib/test_forwarding.cpp` 的**负向对照**用例（组合环 MUST 仍然被拓扑排序抓到 ⇒ **常驻**回归）。
  ⚠️ **距离矩阵**（「依赖指令拿到什么值」的完整契约）⇒ **唯一权威** = capability `rv32i-data-forwarding` ⇒ ⚠️ **本文档 MUST NOT 另写一份**（两份必然漂移；该 capability 的条款明文禁止自述）⇒ **查表去那里**。⇒ 结论：固件**不再需要**为 ALU / load 依赖插任何 NOP 间隔。
  ⚠️⚠️ **距离 3 曾是一个「今天就存在」的缺陷**（2026-10-27 实测挖出）：`idex_rs1_data` **锁存**了寄存器堆的**组合读**（`id_stage.h:255`）⇒ ID→EX 锁存沿与 WB 写回沿**同沿** ⇒ 距离 3 的依赖读**旧值**；Verilog 侧**同构** ⇒ **两后端一致地错** ⇒ 双后端 parity **抓不到** ⇒ 靠判别性固件抓。⇒ **已修**（读点组合旁路）。⚠️ 既有固件用 3 条 NOP（距离 4）恰好躲开 ⇒ 该缺陷**从未被文档化**。
  ⚠️ **load-use 停顿仍在**（3 拍）：档位 1 **保守地**不覆盖 load（`& !ex_is_load` 门控）⇒ 停顿契约**零改动**（那是一个**选择**，不是无奈）⇒ 「档位 1 覆盖 load」= **V2** 独立立项。
  ⚠️⚠️ **但**：停顿会**丢弃「消费者之后的第一条指令」**（见下一条）⇒ 「紧邻 load→use 之后的那条指令 MUST 是 NOP」⇒ 这条约束**仍然存在**（它说的是停顿的**副作用**，不是依赖的间隔）。
- ~~**`HazardUnit` 的「预留输入」端口无内部消费者**~~ —— ✅ **已清理**（2026-10-27，ADR-047 D7）：`wb_reg_write` / `wb_rd_addr` / `ex_alu_result` / `mem_alu_result` / `wb_write_data` **已删除**（`HazardUnit` 只保留 4 个直通端口 `rs1_data_raw`/`rs2_data_raw`/`rs1_data`/`rs2_data` ⇒ 作为**独立组件**仍可用）。⚠️ 删 `ex_alu_result` 的额外理由：它曾被接到 EX 级**组合输出** ⇒ 是**环饵** ⇒ 留着就诱使后人复现 `bf78367` 的组合环。
- **RV32I 的 ISA 覆盖边界**（2026-10-25 实测登记，第 14 轮 critic SHOULD_FIX #6；2026-10-28 **缺口收窄到 CSR/ECALL/FENCE**）：固件**已覆盖** ALU（ADD/SUB/ADDI）+ `LUI`/`AUIPC` + `LW`/`SW`/`SB`/`SH` + `LB`/`LH`/`LBU`/`LHU` + `BEQ`/`BNE` + `JAL`/`JALR` + `SRA`。**仍未实现 / 未验证**的部分 = **CSR**（`csrrw`/`csrrs`/`csrrc` 等）+ **`ECALL`/`EBREAK`** + **`FENCE`**（不含**预测取指**）—— ⚠️ 这三项**不在**任何仓内 capability 覆盖内 ⇒ 需**独立立项**（不可顺手塞进本条）。**已修复**的历史缺口：① ~~**SB/SH 的字节使能**~~ —— ✅ **已修复**（2026-10-26，change `rv32i-store-byte-enable-2026-10`）：`DataTCM` 新增 `strbe` 端口 + 读-改-写合并（`include/cpu/pipeline/rv32i_tcm.h`），流水线侧按 `addr[1:0]` 做 **lane 对齐**（`rv32i_pipeline.h` 的 `shl<32>(rs2, 8*addr[1:0])`，**只对 SB/SH** ⇒ `sw` 零回退），SoC 接线 `dtcm.io().strbe <<= pipeline.io().data_strbe`。⚠️ `DataTCM` 的 `strbe` 是**新增输入端口** ⇒ 全部实例化点 MUST 显式驱动（未驱动端口读到的值是**全 1**，不是 0 ⇒ 整字写会「碰巧」通过 ⇒ 未定义行为依赖）。② ~~**JAL/JALR 不重定向 PC**~~ —— ✅ **已修复**（2026-10-27，change `rv32i-jump-sra-2026-10`）：
`ex_stage.branch_taken`/`branch_target` 扩为「重定向成立/目标」（`JAL` = `pc+imm_j`、
`JALR` = `(rs1+imm_i)&~1`，两者**无条件**），`hazard.ex_branch` 加入 `is_jump` 使其也 flush
错误路径，返回地址走**新增**的 `link_value` 通路（**不再**是 `alu_result`）。⚠️ ~~**已知限制**：
`JALR` 的 `rs1` **无数据前推**（ADR-046 **D5** 悬置）⇒ 固件 MUST NOT 依赖「`JALR` 的 `rs1`
刚被前一条指令写」~~ —— ✅ **已消除**（2026-10-27，ADR-047 接上前推 ⇒ `JALR` 的 `rs1`
紧邻被写时 MUST 用**新值**算目标地址；见 capability `rv32i-data-forwarding`）；
跳转延迟 = 2 拍（EX 级解析），冲刷代价 3 拍（与条件分支同构）。
③ ~~**SRA 简化为 SRL**~~ —— ✅ **已修复**（同一 change）：**两处**都改（`ex_stage.h` 的内联 ALU
+ `rv32i_alu.h` 的 `Rv32iAlu` 组件）；框架层仍**没有**算术右移原语（`operator>>>` 是注释状态）
⇒ 实现在 ALU 层合成（逻辑右移 + 符号位填充，`sh == 0` 不填充）。
⚠️ **同一 change 连带修复两个既有缺陷**（实施中被固件用例逼出）：**(a) U 型立即数**——
`id_stage` 用 20 位掩码（`instr & 0x000FFFFF`）再左移 12 ⇒ 把 `rd`/`opcode` 算进立即数
（`auipc x18, 0` ⇒ `pc + 0x917000`）⇒ `LUI`/`AUIPC` **一直是错的**（此前零覆盖：唯一消费者是
仓外 riscv-tests，CI 全 SKIP）；**(b) `alu_op` 的 SUB/SRA 判定**——用 `funct7[5]`（= `instr[30]`）
判 SUB，但**对 I 型那是 `imm[10]`** ⇒ 任何 `imm >= 0x400` 或负数被误判成 SUB
（`addi x, x0, -8` ⇒ `0 - (-8)` = 8）⇒ 既有固件 imm 全部 `< 0x400` 才侥幸未暴露。
⇒ 固件现在**可以**用 `JAL`/`JALR`/`SRA` 与负数/大立即数。
④ ~~**`LB`/`LH` 的符号扩展是错的**~~ —— ✅ **已修复**（2026-10-28，change `rv32i-load-byte-lane-2026-10`）：`mem_stage.h` 的 `LB` 用 `ch_uint<32>(4278190080_d)`（= **`0xFF000000`**，而**同行注释写 `0xFFFFFF00`**）做符号扩展 ⇒ 符号位只被填到 bit31..24 ⇒ `lb` 返回 `0xFF0000C3`（应为 `0xFFFFFFC3`）。⇒ **改用框架已有的 `sext<32>` 原语**（interpreter / JIT / Verilog codegen **三后端都支持** ⇒ 不会造成双后端语义分叉）；`LH` 一并改（`0xFFFF0000` 本来就对 ⇒ **逐位等价** ⇒ 既有 golden 零变化）⇒ 目的：一次消掉「**手写填充掩码**」这一整类错误（只修 LB 会把同型的 LH 掩码留在原地）。⚠️ **该缺陷为何从未暴露**：`LB`/`LBU`/`LH`/`LHU` 在仓内的唯一用例依赖**仓外** riscv-tests 二进制（`lb.bin`）⇒ CI 中全部 SKIP ⇒ **有效覆盖为 0** ⇒ 本次补了**固件级**判别性用例（独立 20 字固件：4× `SB` 造字 + 8 条 load，**12 项写回序列**手推金标 + 编译期判别力护栏）。⚠️ **造字 MUST 用 `SB`**：`SW` 的字节使能是 `0xF`（**整字**）且数据**不**按 `addr[1:0]` 移位 ⇒ 4 次 `SW` 会**互相覆盖** ⇒ 被读字的 4 个车道退化成「1 个非零 + 3 个相同的 0x00」⇒ **判别力归零**。详见 `include/cpu/AGENTS.md` 的「load 侧的字节道契约」段。
- ~~**RV32I 的 load-use 停顿会丢弃「消费者之后的第一条指令」**~~ —— ✅ **已消除**（2026-10-27，change `rv32i-fetch-skid-buffer-2026-10`，ADR-048 D1–D5）：imem 是 **1-cycle `sread`** ⇒ 停顿首拍 `fetched_instr` / `fetch_pc_reg` 恰好给出「已到达但 IF/ID 装不进」的那一对，而 `pc_reg` 已越过它 ⇒ 没有存放点就等于**永久丢弃**。**修法 = `IfStage` 内置 1 级 skid buffer**（`skid_instr` / `skid_pc` / `skid_valid`；填充 = 停顿拍抓 `fetch_pc_reg` **不是** `pc_reg`；排空与 `if_id_update_en` 同拍原子；`flush`/`flush_d1` 清空）。⚠️ **PC 回退不需要**（ADR-048 D3：停顿已让 `pc_reg` 冻结 ⇒ 落 PC 之后的在途数据至多一条；`PC ← skid_pc` 会制造双装、`← skid_pc+4` 是空操作）⇒ **旧文档的「skid buffer + PC 回退」表述已作废**。⚠️ 实测另发现**停顿后有一次重复装载**（同一 word 连装两拍）⇒ skid 的排空拍恰好顶替它 ⇒ 既有金标（退休数 179 / `non_retired` 20 / 写回序列 24 项）**零变化**。⇒ **「停顿点之后 MUST 是 NOP」这条固件约束已取消**（`stall_drop_slots_are_nop` 编译期护栏已删除）。详见 `docs/adr/ADR-048-rv32i-fetch-skid-buffer.md` + 该 change 的 `design.md` §1/§5.4。
- ~~**RV32I 取指填充期的「同一条指令被装两次」**~~ —— ✅ **已消除**（2026-10-27，同一 change，ADR-048 D6）：固件第一条指令此前被**写回两次**（退休数 +1）⚠️ 而 ADR-047 接上数据前推后第二条会读到第一条的前推值 ⇒ **自依赖时不再幂等** ⇒ 这是**正确性**地雷（不再是计数偏差）。**根因订正**（旧表述「建图期组合求值」**是错的**）：`Simulator` 只把 proxy 槽位分配为 0；真正的预填是 **`load_firmware` 的加载拍**（每 word 一拍，`ext_rst=1` 下 sync 读端口照常工作 —— 解释器无 reset 意识、Verilog 的 reset 分支只对框架 `default_reset` 生效）⇒ **两后端对称**。**修法 = `IfStage` 内部的 `primed` 标志**（复位后首个非复位周期置 1）门控 IF/ID 的 `valid`（**只门控 `valid`** ⇒ `dbg_id_pc` 序列零变化；判据 MUST 内生于 `IfStage` —— `instr_ready` 恒 1 不携带信息）⇒ 退休数 **179 → 178**、`non_retired` **20 → 21**（fill 段 2 → 3 拍，停顿/冲刷段不变）。⇒ `fwd_first_instruction_not_self_dependent` 护栏与「连续重复去重」掩码**均已删除**（C2 修复后无合法重复，掩码会转而掩盖真回归）。详见 ADR-048 D6 / D11 + 该 change 的 `design.md` §5.4。

### 段二：cache wrapper 段（分支驱动输出从不发射等）

- ~~**riscv-mini 的两个 cache wrapper 的分支驱动输出从不发射**~~ —— ✅ **已修复**（2026-10-28，change `riscv-mini-cache-wrapper-live-logic-2026-10`）：`include/cpu/cache/{i_cache_prefetch,d_cache_write_buffer}.h` 里的 `if (io().req == ch_bool(true) && io().we == ch_bool(true)) { io().ready <<= ...; }` 的条件在**建图期**求值（`ch_bool` 有 `explicit operator bool()` ⇒ C++ `if` 拿到的是「当前节点是否非零」，不是运行期条件）⇒ 分支体内的 `io().xxx <<=` **从不发射** ⇒ `DCacheWriteBuffer::ready` 与两个 wrapper 的 `axi_valid`/`axi_addr` **恒为未驱动**（读到 0）。⇒ **修法 = 改成无条件组合赋值**（条件落在表达式的**取值**里 ⇒ 每个 `ch_out` 都被驱动 ⇒ 输出随输入变化）。⚠️ **不止是 `if`**：只把 `if` 换掉会让 `axi_addr`/`axi_wdata` **仍然未驱动**（驱动是**注释掉的**）且 `axi_we` **从未被驱动过** ⇒ 会发出「地址 0、无写使能」的 AXI 请求 ⇒ **比「恒未驱动」更危险** ⇒ 一并补齐。⇒ **`ICachePrefetch` 的 AXI 主端改为转发内层**（内层 `ICacheSync` **本身**就是完整 AXI 主端 ⇒ 不在 wrapper 层重推导 ⇒ AXI 的「VALID 不得等 READY」纪律天然成立）⇒ 内层 cache 的 **5 个输入端口全部显式驱动**（此前全部未驱动 ⇒ `miss` 恒为冷 miss ⇒ hit/miss 不可区分）。⚠️ **如实登记的遗留债务**（backlog）：`DCacheWriteBuffer` **并不真缓冲**（直通式 ⇒ 名字 over-promise ⇒ `ready` 无背压语义）；`ICachePrefetch` 的**预取缓冲**是死数据（真预取未实现）；内层 cache 的 `miss`(1 拍 `sread`) 与 `axi_addr`(当拍地址) 存在 **1 拍错位**（属 cache 本体）。⇒ 判别力见 `examples/riscv-mini/tests/test_cache_smoke.cpp`（**8 个用例 / 58 断言**，双后端，含**内层 fill → hit** 路径）。
- **CLINT 的 `mtime` 不会自动递增**（2026-10-23 实测挖出，**已立项**：`.rddf/improvements/clint-mtime-autoincrement-2026-10.md`，建议 C2 之后实施）：`include/cpu/riscv/clint.h` 的 `mtime` 只能由软件经写端口显式写入 ⇒ 只构成「静态比较器」，而 RISC-V 规范要求它是自由运行计数器。文件头注释已改为如实描述（不再声称「每个 `tick()` 递增」），那个空实现的 `tick()` 与 2 个恒返 0 的占位 getter 已删除。

## 2026-12-30（change `ch-verif-traffic-library-2026-12` 立项 · planner）—— 根 `AGENTS.md` NOTES 段的测试计数变更流水归档

> ⚠️ **为什么归档**：根 `AGENTS.md` 是**每次会话都注入上下文**的文件（`verify_agents_size.sh` 的 FAIL 线 = 72 KiB）⇒
> **变更流水 MUST NOT 追加进根文件**（根文件 NOTES 段自述的规矩）⇒ 本批条目随根文件瘦身一并归档至此。
> 归档不影响任何机械判据（`verify_test_counts.sh` 只解析**锚点行** + ctest 注册表；本表是「快照」非锚点）。

    - **2026-12-20**（change `ch-cpu-stream-native-2026-12` · ADR-096）：
      lib CTEST **341 → 355**（+14：`test_ch_cpu` 1 + 官方 riscv-tests 分片 `test_ch_cpu_official_g1..g8` 8 +
      模板参数编译负例 ×4 + 正例对照 1）· `tests/test_*.cpp` 194 → **196** · non-perf 346 → **360** ·
      `examples 的 main() 程序` 53 → **54**（+`tb_ch_riscv_mini`）· `EXAMPLES_TEST_SOURCES` 不变（TB 是 main 程序不是测试源）·
      `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY*` 不变（单后端 interpreter · ADR-096 D5 L5）·
      新护栏 `verify_ch_cpu_no_cpu_dep` / `verify_examples_ch_cpu_emit`（护栏索引 61 → 63）。
    - **2026-12-18**（change `interconnect-real-protocol-adapters-and-examples`）：
      lib CTEST **316 → 341**（+25：11 个 `test_interconnect_<proto>` 协议测试 + 11 个协议编译负例/正例对照 ctest
      目标 + 3 个批 1 compile-fail/正例对照）· `DUAL_BACKEND_PARITY_PAIRS` 361 → **372**（+11，`test_interconnect_dual.cpp`）·
      `tests/test_*.cpp` 183 → **194** · non-perf 321 → **346** · `examples 的 main() 程序` 41 → **53**（+12 协议示例）·
      `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` 不变 · 新护栏 `scripts/verify_examples_interconnect_emit.sh`（护栏索引 60 → 61）。
    - **2026-12-17**（change `generic-interconnect-architecture-2026-12` P0）：
      lib CTEST **297 → 316**（+19：5 个 pilot/core 单测 + 2 个双后端 target + 11 个编译负例 + 1 个正例对照）·
      `VERILATOR_E2E_TOTAL` lib **89 → 91**（+2：`test_interconnect_dual` / `test_interconnect_wide`）·
      `DUAL_BACKEND_PARITY_TOTAL` 77 → **79**（+2 文件）· `PAIRS` 357 → **361**（+4 对 DUT）·
      `tests/test_*.cpp` 176 → **183** · non-perf 302 → **321**。
    - **2026-12-17**（Flow ↔ Stream 转换 API 收口）：
      lib CTEST **296 → 297**（+1：`test_ch_flow_dual`）· `VERILATOR_E2E_TOTAL` lib **88 → 89** ·
      `DUAL_BACKEND_PARITY_TOTAL` 76 → **77**（+1 文件）· `PAIRS` 354 → **357**（+3 对 DUT）·
      `tests/test_*.cpp` 175 → **176** · non-perf 301 → **302**。
    - **2026-12-16**（change `stream-interface-gap-remediation-2026-12` / ADR-091）：
      lib CTEST **291 → 295**（+4：`test_stream_gap` · `test_stream_gap_dual` ·
      width-adapter padding=false 编译拒收负例 ×2）· `VERILATOR_E2E_TOTAL` lib **87 → 88**
      （+1 `test_stream_gap_dual`）· `DUAL_BACKEND_PARITY_TOTAL` 75 → **76**（+1 文件）·
      `PAIRS` 341 → **347**（+6 对 DUT）· `tests/test_*.cpp` 174 → **175** ·
      `tests/chlib/test_*.cpp` 51 → **52** · non-perf 296 → **300**。
    - **2026-12-17**（同 change 补测 · commit `265be860` 后续）：
      lib CTEST **295 → 296**（+1：`test_stream_arbiter_sequential_no_lock_compile_fail`）·
      `test_stream_gap` TEST_CASE 24 → **32**（断言 340 → **553**）· non-perf 300 → **301**；
      `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY*` 不变。
    - **2026-12-15**（change `stream-full-core-ip-form-2026-12`）：39 → **40**（+1）
      ⇒ 新增 `examples/stream-full-core/tb_stream_full_core.cpp`（stream-bus 产品线 IP 级第二形态的
      三模式激励驱动/发射入口）⇒ ⇒ `CTEST_TOTAL` riscv-full 12→13 · `EXAMPLES_TEST_SOURCES` riscv-full 12→13
      （同批新增唯一测试源 `examples/stream-full-core/tests/test_stream_full_core.cpp`）。
      ⚠️ `非 perf` 快照同批由 **284（既有陈旧 · main 实测 295）→ 296（实测 · 含新增 1 target）**；
      只动与本次相关行。
    - **2026-12-15**（change `riscv-full-ip-rtl-delivery-2026-12`）：38 → **39**（+1）
      ⇒ 新增 `examples/riscv-full/tb_rv32i_full_core.cpp`（riscv-full IP 级 RTL 发射入口）
      ⇒ **`CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` 均不变**（TB 不是 ctest 条目、也不是测试源）
    - **2026-12-11**（change `stream-interface-hw-and-soc-2026-12` b6.5-① 批）：37 → **38**（+1）
      ⇒ 新增 `examples/stream-riscv-mini/tb_stream_riscv_mini.cpp`（mini 线 stream 变体的**产物面发射入口**
      · IP 级四模式）⇒ ⇒ **`CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` 均不变**（TB 不是 ctest 条目、
      也不是测试源）

