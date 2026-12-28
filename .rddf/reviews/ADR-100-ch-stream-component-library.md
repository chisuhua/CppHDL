# ADR-100 审稿报告

- **对象**: `docs/adr/ADR-100-ch-stream-component-library.md`（`include/ch-stream` Component 形态 stream 组件库）
- **轮次**: oracle **2 轮**（第 1 轮 + 增量复审）· critic **3 轮**（第 1 轮 + 复审 + **用户批准的预算例外**单点复核）
- **结论**: **双审闭合** ⇒ ADR Status = **Proposed**（待用户签批转 Accepted）· `mergeable: yes` · **无 BLOCKER**
- **日期**: 2026-12-25

---

## 1. 背景

用户 2026-12-25 裁决（目标 A+B 都要 · 分两条独立 change）：仓外 C++ 用户要**用 C++ 组装自己的 HDL 设计**，但仓内只有两种
stream 组件形态 ——（a）`include/chlib/stream.h` 的 **functional 组合子**（泛型但**无 `__io`/无端口面**）；（b）
`examples/stream/*_top.h` 的 **Component 包装**（有 `__io` 但**固定几何**、**库侧消费者 = 0**）⇒ ⇒ 仓外要么拷源码
（同一语义两个物理载体），要么退回 functional 组合子（自己重做端口接线 + **ready 方向** ⇒ 正是 ADR-091 D3.7 刚修过的那类坑）。
本 ADR 决策 = 新建**一个**库 `include/ch-stream/` + **pilot 仅 1 个**组件 `ChStreamMux<N,T>`。

---

## 2. oracle（第 1 轮 + 增量闭合复核）

### 2.1 第 1 轮：**REJECT**（4 组 finding）

1. **D3 的 A/B 不是同一公开契约的两种实现** —— A 宣称泛型 `N>=2`、B 缩成 `{2,4,8}`，却声称 D4「与形态 A/B 无关」；且
   `if constexpr` **不能**用于条件声明类成员（B 若落地应是**模板特化**）；**越界 AC 实际不可执行**（V4 要测非 2 次幂的越界
   编码，V5 却只注册 `N=2/4/8` ⇒ 这些编码空间全部落在合法范围内）。
2. **D2 把依赖隔离误当成行为委托证明** —— 在允许 include `core/chlib` 的前提下，直接把 `stream_mux` 的比较 / 归约 /
   ready 扇出复制进 wrapper 照样能过依赖护栏（现有算法本身就只依赖这些设施，`include/chlib/stream.h:1101-1154`）⇒ ⇒
   「拿不到协议适配器 ⇒ **结构上**无法实现路由/仲裁」**不成立**（且与将来 `chlib` 是否增加 crossbar 无关，**现已**不成立）；
   D5 又把正向允许依赖与反向禁止依赖写进**同一清单** ⇒ 字面同时允许并禁止 `core/bundle/chlib`。
3. **V5 的背压保持承诺超出普通 `stream_mux` 的语义** —— 普通 `ch_uint select` 在 stall 期改变会改变路由；ADR-091 正是因此
   另设 safe-select，且明文普通形式不变（`docs/adr/ADR-091-stream-interface-gap-remediation.md:111-116,158-160`）⇒ ⇒
   V5 的无条件「连续背压下 payload/valid 保持」与 D2「原样委托、零新增语义」**冲突**。
4. **D7/V8 漏了真实登记义务，计数也与既有注册机制不符** —— 新的**顶层**公共头 `include/ch-stream.h` MUST 进公开 API 活账的
   「登记清单」（该账明确扫描顶层 `include/*.h`）；且按既有 `add_test` 模式，编译负例与正例对照都是**独立 CTest**
   ⇒ 「主测试 +1」不能覆盖它们 ⇒ `CTEST_TOTAL +1` **不成立**。

### 2.2 已修订（oracle 轮）

- **D3** 改**两层分离**：**公开契约（ADR 锁）** = 路数支持集 **{2,3,4,8}**（**含非 2 次幂 `N=3`** ⇒ 越界编码可测）·
  端口名 / C++ 访问 API / `select` 宽度 / 越界语义**与表示机制无关**；**表示机制（探针后定）** = 形态 A **或** 形态 B
  （**模板特化**）⇒ 两者 MUST 提供**逐字相同**的 C++ 访问 API ⇒ **探针只决定实现形态，不改变公开契约**。
- **D2** 改**三层证据**：① 依赖护栏（**只**证分层与依赖方向）② **调用面白名单**（行为入口**只允许** `chlib::stream_mux`，
  其余仅限端口构造与接线 ⇒ 任何 `mux<>`/比较/归约/ready 扇出的**直接调用**都属越界 ⇒ **零算法的主约束**）
  ③ 评审 + 手推 golden + 针对性变异（兜底）。
- **D5** 拆**两张表**（表 1「本库正向允许/禁止」· 表 2「其他库对本库的反向禁止」）。
- **D4** 增「**普通 select 的调用方义务**」（本 pilot 是**非** safe-select ⇒ 调用方 MUST 在 stall 期保持 `select` 与被选中
  上游稳定 ⇒ 本库**不得**擅自加锁存 ⇒「修」它属**新增行为**）；**`T` 支持包络**理由收窄（`>64` 是**顶层 Verilator 端口**
  限制，非内部流普遍限制 —— ADR-092:91-92）；**D7** 增顶层头登记义务 + 「豁免 ≠ 移除/退役许可」。
- **§1.4 新增前提订正**：「`chlib` 目前是纯 functional 库」**错** —— `include/chlib/pipeline.h:60,142,297` ·
  `include/chlib/onehot.h:53` · `include/chlib/forwarding.h:74-75` 已是 Component ⇒ ⇒ 新库的正当理由 =「**建立边界一致的
  stream 视图层产品族**」。

### 2.3 oracle 增量复核：**6/7 闭合**

余 2 处**收口级**：① V8 少算 1 个编译负例（仓内 `tests/chlib/compile_fail/expect_compile_failure.cmake` 每次只接
**1 `SRC` + 1 `TOKEN`** ⇒ 3 种失败配置 ⇒ **3 个**负例 CTest ⇒ `CTEST_TOTAL` 应 **+5**）② D5 表 2 漏 `utils` + 「补集」
表述与 V1 不一致 ⇒ ⇒ 已修（+5 / 补 `utils` / 改「覆盖表 1 允许集的每一个成员」）⇒ oracle **预算用尽**（2 轮）。

---

## 3. critic（第 1 轮 + 复审 + 单点复核）

### 3.1 第 1 轮：**REJECT**（2 BLOCKER + 2 SHOULD_FIX + 1 NIT）

- **BLOCKER 1**：V1/D5 的「允许闭包」与自身允许的 `ch.hpp` **自相矛盾**（`include/ch.hpp:5-20` 实拉入
  `ast/ast_nodes.h` + 9 个顶层 infra 头 ⇒ 「闭包**仅含**白名单」**按字面不可验收**）⇒ 文档内对同一决策自相矛盾。
- **BLOCKER 2**：形态 A/B 的「逐字相同 C++ 访问 API」与给出的机制 / 成员命名**不可同时满足**（`std::array` ⇒ 天然索引访问；
  D4 锁平铺成员）⇒ 公开 C++ API 到底是平铺还是索引**未定**。
- **SHOULD_FIX 1**：「调用面白名单」是 D2 主约束却**无机械判据**，而 §4/V1 措辞说「机判/护栏承担」。
- **SHOULD_FIX 2**：探针是否计入 CTest 未定，V8 只留「另计」口子。
- **NIT 1**：`N >= 2` 与 `N ∈ {2,3,4,8}` 两条 `static_assert` 同 token、前者被后者包含 ⇒ 易被误读为冗余。

### 3.2 已修订（critic 轮）

- **BLOCKER 1** ⇒ 改 **denylist-primary**（同 `scripts/verify_ch_dev_no_forbidden_dep.sh` C1 形态）：D5 表 1 允许集补全真实
  基础设施闭包（子目录加 **`ast/**`** · **`lnode/**`**；顶层加 `ch.hpp` 传递所需的 9 个 infra 头）⇒ V1 改为「闭包**不得含**
  表 1 禁止项」⇒ **不再穷举闭包**（理由：基础设施头的传递闭包随仓内演进）。
- **BLOCKER 2** ⇒ **裁决 (A) 锁平铺 API**：D3 改「端口名与 C++ 访问 API **均锁为平铺具名**」+ 形态 A =「能生成**同名平铺
  成员**的参数化结构」+ **⛔ 禁止索引暴露**（`io().<inst>.in[i].payload`）；**形态 B（模板特化 + 显式平铺成员）天生平铺**
  ⇒ ⇒ 「探针失败 ⇒ 回退 B ⇒ **API 不变**」在机制上**成立** ⇒ D4/V2/V3/V4 同步。
- **SHOULD_FIX 1** ⇒ 两者都做：V1 增白名单**机判口径**（对 `chlib` 的行为调用符号**只允许** `stream_mux`；显式禁
  `stream_fork`/`stream_demux`/`stream_arbiter`/`stream_mux_with_select`/`mux<`；`--self-test` fixture 塞入 `stream_demux` +
  手写 ready 归约 ⇒ **必红**）· §4 措辞收敛（「依赖方向**机判**；零算法由**白名单机判** + 手推 golden/变异兜底」）。
- **SHOULD_FIX 2** ⇒ **钉死**：探针 = 一次性 task 证据、**不注册** ctest ⇒ `CTEST_TOTAL` **+5** 不变。
- **NIT 1** ⇒ 增「**为何保留两条**」（更早/更通用的失败信息 + 防未来放宽支持集时**漏改**）。

### 3.3 第 2 轮复审：**5 项全部闭合**（无 BLOCKER）

唯余 1 处**措辞对齐**：V1 的反向口径写「无允许集成员 include」⇒ 而 D5 表 2 已枚举**非允许集**的库 ⇒ 护栏实现者无法判断
反向扫描范围 ⇒ ⇒ 已按 critic 的最小修补改成与 D5 表 2 **逐字一致**（「**D5 表 2 所列库**均不得 include `ch-stream/`」）。

### 3.4 第 3 轮（**用户批准的预算例外** · 只验 1 处）：**APPROVE_WITH_CONDITIONS** · `mergeable: yes` · 无 BLOCKER

- 目标 BLOCKER **闭合**（V1:241 逐字对齐 D5 表 2；旧口径残留 0；`含 chlib/**` 无重复）。
- **SHOULD_FIX 1 条**（不阻断）：D5 表 2 标题宣称「覆盖表 1 允许集的每一个成员」，但**枚举行缺 `ast` / `lnode`**（两者在
  表 1 允许集内）⇒ ⇒ 照表 2 抄护栏会漏这两个库的反向检查 ⇒ ⇒ **已吸收**：表 2 补一行
  `| include/ast/** · include/lnode/** | ✅ 禁 |`。
- **NIT 1 条**：闭合证据称 285 行 / 实测 284 ⇒ 纯计数，已按 ADR 内实测（287 行，含本轮补入的行）更新。

---

## 4. architect 自查记录（本轮我自己的错误，非审稿者提出）

1. **D1 论证事实错误**：曾写「`chlib` 目前是纯 functional 库」⇒ 实测 `chlib` 已有 5 处 Component 成员 ⇒ 已加 §1.4
   前提订正 + 改 §3 选项②的否决理由（基于**产品族边界**而非「纯 functional」）+ D6「并存」区分。
2. **「从端方向不存在」**：曾写「新层只有主端方向 / AXI4-Lite 从端方向尚不存在」⇒ 实测新层
   `include/interconnect/proto/axi4_lite/axi4_lite_adapter.h` 有 `master_in/out` + `slave_in/out` **四象限齐** ⇒ ⇒ 缺的是
   **功能等价性**（`AxiLiteSlave` 是 4 寄存器简化态机 ⇒ 与标准 AMBA 面非同一契约），不是「方向」。
3. **两处「替换吞行」**：python 按行区间替换时吞掉相邻两行（V8 的 leaf 半句 + §4「负面」首行）⇒ ⇒ 已**逐字节补回并
   校验**（python 逐行验证：旧口径残留 0 / `chlib` 重复 0）⇒ ⇒ 教训：**脚本化替换必须打印替换前后首行 + 逐字节校验**，
   不能只看「脚本 exit 0」。
4. **长文本的字符完整性**：曾因 `read` 工具的**显示渲染**把两行误显为乱码（混入西里尔字母）⇒ ⇒ python 逐字节核实文件
   **完好** ⇒ ⇒ 教训：**长文本校验用 `python`/`grep -P`，不信 read 渲染**。

---

## 5. 结论与遗留

- **§7 式双审闭合** ⇒ ADR-100 Status = **Proposed**（双审已过，**待用户签批转 Accepted**）。
- **关联 change 尚未立项** ⇒ §5 的 V1–V8 **AC 编号暂缺**（立项后回填）。
- **遗留（不阻断 · 记账）**：① 同行 **287 行**（> 250 自检线）⇒ 判定为**决策文档**（非设计规格）⇒ **不拆分**
  （critic 第 2 轮已明确「行数**不**单列为 BLOCKER」）⇒ 推导与逐项证据在 improvement + research.md；
  ② D5 表 2 与 V1 的反向口径现已**逐字一致** ⇒ 护栏实现须**按表 2 实际枚举集**写反向 fixture（`--self-test` 投毒清单同步
  `ast` / `lnode` 各一例）。
- **planner 侧同步项**（不在本轮审稿范围）：`.rddf/improvements/stream-component-library-2026-12.md` 仍是本轮修订**前**的
  版本 ⇒ 需回写：公开支持集 `{2,3,4,8}` · 调用面白名单（机判口径）· V5 的普通 select 调用方义务 + 判别用例 · 顶层头登记义务 ·
  example-only「实际被判违规的新头」+「豁免 ≠ 移除许可」· **计数 `CTEST_TOTAL` +5 / `PAIRS` +4** · `T` 支持包络理由 ·
  `N=3` 用例 · **平铺 API** 判据 · D1 论证订正。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：8 条 checkbox 收口 + AC 映射字段行。

---

## 2026-12-28 治理后续批复审（oracle 第 1 轮 + critic 第 1 轮 · 本批）

- **批次**：`governance_tasks` 落地批（同日 follow-up；台账 = `.rddf/reviews/adr-092-102-governance-followup-2026-12-28.md`）· 上承主审账本 `adr-092-102-governance-review-2026-12-28.md` §7.4 P-2 / §8.2 与复跑报告 `adr-092-102-acceptance-recheck-2026-12-28.md` §6.2 / §8.2。
- **oracle（arch 档 · 本批第 1 轮）**：判定 **APPROVE**（V2 回写与归档 `design.md §1` 逐条一致 · 探针源 `git log --all` 无记录属实 · 改勾合规 · R7/R8 + M3 与 V7 判据一致）。
- **critic（arch, plan, build 档 · 本批第 1 轮）**：**APPROVE**（`mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER · 0 SHOULD_FIX · 1 NIT（`verify_downstream_consumer.sh:236` 报错路径指向已删 `$WORK` —— 记录，不阻断））。
- **本 ADR 本批落笔**：`## dated addendum（2026-12-28 · V2 回写 + V7 载体）` + V2 `- [ ]` → `- [x]`（探针结论回写 + 探针源退役登记）+ V7 行尾安装树长期载体指针（`tests/fixtures/ch_stream_ports/consumer_tu.cpp` + `scripts/verify_downstream_consumer.sh` R7）。
