# chlib-stream-arbitration Specification

## Purpose
定义 `chlib` 的 **stream 仲裁语义契约**：`chlib` 的 stream 仲裁器 MUST 收敛为
**单一参数化引擎** `stream_arbiter_engine`（策略 `higher_first` / `lower_first` /
`round_robin` / `sequential_order` × 锁 `no_lock` / `transaction_lock`，合法矩阵 =
`{lower_first, round_robin} × {no_lock, transaction_lock}` + `sequential_order` 固有
`transaction_lock`，不提供 `sequential_order × no_lock`）；既有
`stream_arbiter_priority` / `stream_arbiter_round_robin` / `stream_arbiter_lock`
MUST 为**薄封装委托**。**名字承诺的语义 MUST 兑现**：round-robin 必须真轮转
（`last_grant` 仅在 `output.fire` 推进，stall 期不振荡）；**固定优先级类 MUST 如实描述**；
**ready 链**受 `chlib-stream-ready-ownership` 管辖（本 capability 不重复）。

**为什么需要**：`stream_arbiter_round_robin` 名为 round-robin，实现却**恒传
`last_grant = 0_d`** ⇒ ⇒ 每拍扫描起点相同 ⇒ ⇒ **轮转从不发生** ⇒ ⇒
**低位通道饿死**（实测：输入 0 与 2 持续有效 ⇒ 恒选 2；四输入全有效 ⇒
恒选 1）。且 `stream_arbiter_sequence` 的注释谎称
「using round-robin selection」/「wraps around」而实现是 `priority_encoder`。
⇒ ⇒ **仲裁语义此前无任何契约载体** ⇒ ⇒ 同类缺陷可**静默复发**
（既有测试只测「唯一有效输入」⇒ 该场景下轮转与固定优先级**逐位相同**
⇒ ⇒ **零判别力**）。

⇒ ⇒ ⇒ **当前状态（2026-11-01）**：`stream_arbiter_round_robin` **已真轮转**
（反馈寄存器 + `valid` 条件更新 ⇒ 实测 `0,2,0,2,…` / `2,3,0,1,2,3,0,1`）
⇒ ⇒ 判别力用例（`[rotation]` tag · 逐拍金标）已进 `tests/chlib/test_stream.cpp`
⇒ ⇒ 护栏投毒 `rr-feedback-const`（9 种投毒全被抓）
⇒ ⇒ ⇒ `stream_arbiter_sequence` 的注释**已订正**（**零行为变更**）⇒ ⇒
⚠️ 它与 `stream_arbiter_priority` 的**重复去留**曾是 **backlog**（架构裁决）
⇒ ⇒ 2026-11-01 **裁决为删除**，已于 2026-11-02 走**独立 change** 物理删除
（消费者已迁移：3 个用例移植/删除 + 1 处在 `test_stream.cpp` 改用 priority；
回归禁令 = 结构护栏 R12）⇒ ⇒ 本 capability 的仲裁器清单收敛为 **3 个**。
⇒ ⇒ 来源：`openspec/changes/archive/2026-11-01-stream-arbiter-rr-rotation-2026-11/`。

> ⚠️ **2026-12-16 dated 更新（ADR-091 D3.4）**：上段为 2026-11-01 历史状态签；现行仲裁器为
> 单一参数化引擎 `stream_arbiter_engine` + `stream_arbiter_lower_first` /
> `stream_arbiter_sequential_order`（既有三仲裁器为薄封装）⇒ 公开清单不再是「3 个」；
> 现行契约见 `## Purpose` 与下方「仲裁策略 × 锁矩阵 MUST 被定义」Requirement。

⇒ ⇒ ⇒ **当前状态（2026-11-03 · ADR-065）**：`stream_arbiter_lock` 与
`round_robin_arbiter` 的**两处「建图期求值」缺陷**已修 —— ① 锁定仲裁器的选择
逻辑原写成**普通 C++ `if/else`** ⇒ 恒选通道 0 且**输出别的通道的 payload**
（**静默数据损坏**）；② 轮转仲裁器的 `next_ptr` 原**恒 0**（实为「固定最低位
优先」⇒ 低位通道饿死高位通道）⇒ ⇒ 新增第 3 条 Requirement（选择与锁存 MUST
用硬件原语表达）⇒ 来源：
`openspec/changes/archive/2026-11-03-chlib-arbiter-buildtime-eval-fix-2026-11/`。
⚠️ **实施期另挖出一个框架层缺陷**：interpreter 的 `eq` 在「宽操作数 vs 窄操作数」
且**移位量 ≥ 2** 时判错 ⇒ ⇒ 轮转判定 MUST 用 `bit_select` 而非「与宽移位结果
比较」⇒ 该框架缺陷已**独立立项**。

⚠️ **命名诚实性的**持续**机制**（2026-11-02 · B8）：本仓已发生**三次**「名字/注释
承诺了不存在的行为」（`fwft_fifo` · `stream_arbiter_sequence` ·
`stream_arbiter_round_robin`）⇒ ⇒ 三次都是**临时普查**发现的 ⇒ ⇒ 需要一条
**持续**机制 ⇒ ⇒ ⇒ **命名诚实性登记表**（`.rddf/checks/chlib-naming-honesty-registry.md`）
把「**被改动过 / 名字说过谎**」的组件与「**锁定它声称语义**的行为用例」绑定
⇒ ⇒ 护栏 `scripts/lib/chlib_naming_honesty.py` 检出「登记漂移 / 判别力消失 /
新增组件忘登记」。⇒ ⇒ ⚠️ 范围**刻意不是**全仓普查（不可达成 ⇒ 会立刻全红）。

## Requirements

### Requirement: 轮转仲裁器 MUST 真正轮转（MUST NOT 饿死持续有效的通道）

`chlib` 中**名字或文档承诺轮转**的仲裁器（当前 = `stream_arbiter_round_robin`）
MUST 兑现该承诺：当**多个输入持续有效**时，授予 MUST **在有限拍内覆盖全部
有效通道** ⇒ ⇒ MUST NOT 存在「某个持续有效的通道**永远**得不到授予」的情形。

⇒ ⇒ 该判据 MUST 由**行为**用例承载（**MUST NOT** 词法/结构判据）：期望值
**逐拍手推**，且 MUST 有**反向判据**证明「变异后断言转红」。
MUST NOT 要求某一具体相位（首拍授予谁取决于实现的状态初值）。

#### Scenario: 多通道持续有效 MUST 全部被服务

- **WHEN** `stream_arbiter_round_robin<T, 4>` 的**四个输入全部持续有效**，
  消费端 ready 恒为 1，连续运行 `4` 拍
- **THEN** 授予序列 MUST 覆盖 **全部 4 个通道**（周期 = `N`，**相位不限**）
- **AND** 修复前该场景恒选同一通道（实测恒选 `1`）⇒ ⇒ 本条 MUST 能区分两者

#### Scenario: 两个有效通道 MUST 交替（饿死禁止）

- **WHEN** 仅输入 `0` 与 `2` 持续有效，其余无效，消费端 ready 恒为 1
- **THEN** `0` 与 `2` MUST **各占一半、严格交替** ⇒ ⇒ **相位不限**
      （首拍是 `0` 还是 `2` 都合法 —— 相位取决于实现的状态初值
      ⇒ ⇒ ⇒ ⇒ ⇒ **⇒ 锁死字面量会冻错主 spec**）
- **AND** 修复前该场景**恒选 `2`**（⇒ ⇒ 通道 `0` **饿死**）⇒ ⇒ 本条 MUST 能区分两者

#### Scenario: 唯一有效通道 MUST 仍被选中（既有语义的回归锁）

- **WHEN** 只有**一个**通道有效
- **THEN** 该通道 MUST 被选中 ⇒ ⇒ 轮转的实现 MUST NOT 改变这一基本语义
- **AND** 既有测试（只测「唯一有效输入」）对轮转缺陷**零判别力**
  ⇒ ⇒ 它 **MUST NOT** 被当作「轮转已正确」的证据

#### Scenario: 变异 MUST 被行为用例抓住（反向判据）

- **WHEN** 把「上一次授予」的反馈改成**常量**（= 轮转失效的实现形态）
- **THEN** 上述行为用例 MUST **转红**
- **AND** 该变异 MUST **先确认可编译**（不可编译的变异会跑旧二进制 ⇒ 假绿）
- **AND** 还原后 MUST **复绿**，且还原 MUST 刷新文件 mtime（否则二进制陈旧）

### Requirement: 仲裁器的命名与文档 MUST 与实现行为一致

任何 `chlib` 仲裁器的**名字**与**头注释** MUST 如实描述其**实际仲裁策略**
⇒ ⇒ MUST NOT 声称轮转 / wrap-around 而实现是固定优先级
（「名字/注释 over-promise」会**诱导**调用方写出依赖不存在行为的代码）。

⇒ ⇒ 若**无法**在不制造组件重复的前提下兑现名字 ⇒ ⇒ MUST **订正文档**
（零行为变更）并把「组件去留」作为**独立架构裁决**登记，MUST NOT 在本类
缺陷修复中**顺手改行为**。

⇒ ⇒ **被改动过 / 名字说过谎**的组件 MUST 登记在**命名诚实性登记表**
（`.rddf/checks/chlib-naming-honesty-registry.md`），并 MUST 绑定一条**行为**
用例锁定其**声称语义** ⇒ ⇒ 登记漂移与判别力消失 MUST 由**自动化护栏**检出。

#### Scenario: 固定优先级仲裁器 MUST NOT 声称轮转

- **WHEN** 检查固定优先级仲裁器（现为 `stream_arbiter_priority`）的头注释
- **THEN** 它 MUST NOT 声称 round-robin / wrap-around
- **AND** 它 MUST 说明实际策略（固定优先级扫描、较高索引优先）
- **AND** `stream_arbiter_sequence` MUST **不存在**（它的注释曾谎称
  「using round-robin selection」/「wraps around」而实现是 `priority_encoder`
  ⇒ ⇒ 经**独立架构裁决**后于 2026-11-01 **物理删除**）
- **AND** 该「不得回归」MUST 由**结构护栏**守住（源文件 MUST NOT 再出现该符号）

#### Scenario: 与既有组件近乎重复时 MUST 登记而非删除

- **WHEN** 发现两个仲裁器在**仲裁逻辑上逐位相同**（`stream_arbiter_sequence`
  与 `stream_arbiter_priority` 都用 `priority_encoder(valid_vector)`，
  仅 ready 链的门控不同）
- **THEN** 该重复 MUST 作为**独立架构裁决**登记（组件身份/去留）
- **AND** MUST NOT 在该类**语义修复**中**删除**其中一个（仓内有消费者
  ⇒ 删除是 API 变更）
- **AND** 裁决为「删除」时，删除 MUST 走**独立的 change**（含消费者迁移 +
  回归禁令护栏）⇒ ⇒ MUST NOT 夹在语义修复里

#### Scenario: 被改动的组件 MUST 登记并绑定判别性行为用例

- **WHEN** 一个 change 引入 / 改名 / 订正注释 / 改动某个 `chlib` 组合子
- **THEN** 该组件 MUST 在命名诚实性登记表中有**一行**（含它**声称**的语义 +
  指向那条**行为**用例的 tag / macro）
- **AND** 该 change 的 proposal MUST 用 `<!-- touched-components: ... -->`
  声明它触及的组件 ⇒ ⇒ 那些组件 MUST 都已登记
- **AND** 自动化护栏 MUST 检出「登记的组件已不存在」与「判别性用例被删 / 改名」
- **AND** ⇒ ⇒ 本条的覆盖范围 MUST NOT 被读作「全仓普查」：既有组件**不**因
  未登记而违规 ⇒ ⇒ 「新增组件忘了登记」那一格由 **per-change 义务** + 评审抓

### Requirement: 仲裁器的选择与锁存 MUST 用硬件原语表达（建图期求值 MUST NOT 决定硬件行为）

`chlib` 的仲裁器 MUST NOT 用**普通 C++ 控制流**（`if` / `else` / 三元）来决定
**硬件量**（通道选择、锁存、指针推进）—— 此类条件在**建图期**求值 ⇒ ⇒
**恒取默认值** ⇒ ⇒ 表现为「恒选通道 0」/「指针永不推进」。

选择 MUST 用硬件原语表达（`select` 链 / 真 `&` `|`），寄存器写入 MUST 用
`->next`（**MUST NOT** 用对 `ch_reg` 的 C++ 赋值）。

#### Scenario: 选择 MUST NOT 由建图期求值的条件决定

- **WHEN** 只有一个输入通道有效（其余无效）
- **THEN** 被选中的通道 MUST 是该有效通道
- **AND** 输出 payload MUST 是**该通道**的 payload（MUST NOT 是其它通道的）
- **NOTE**: 「输出别的通道的 payload」比「选错通道」更严重 ⇒ ⇒ 属
      **静默数据损坏** ⇒ ⇒ 判据 MUST 同时断言「选中索引」与「payload」。

#### Scenario: 锁存式仲裁 MUST 保持选中直到事务完成

- **WHEN** 某通道被授予且事务尚未完成（下游未就绪）
- **THEN** 即使**其它**通道此后变为有效，选中 MUST **保持不变**
- **AND** 该通道的 payload MUST 持续输出（MUST NOT 换成别的通道）
- **NOTE**: 「保持到事务完成」= 释放条件是 `valid & ready`（**事务完成**），
      而**不是**「被锁通道是否仍然 valid」—— 后者会在通道中途撤销 valid 时
      换人（打断已送出的数据）。

#### Scenario: 输出 valid MUST 是**选中通道**的 valid

- **WHEN** 锁定的通道撤销了 valid，而其它通道有效
- **THEN** 输出 `valid` MUST 为 `0`
- **AND** MUST NOT 输出其它通道的数据
- **NOTE**: 「任一通道 valid」的实现会在此处给出 `valid=1` + **错通道**的
      payload ⇒ ⇒ 数据/valid 不匹配 ⇒ ⇒ 比「选错通道」更难排查。

#### Scenario: 自持状态的轮转仲裁器 MUST 每拍推进指针

- **WHEN** selector 层的轮转仲裁器被持续请求
- **THEN** 其优先级指针 MUST **每拍推进**（环绕）MUST NOT 停在固定位置
- **AND** 多个请求者 MUST 在有限拍内**全部**被授予
- **NOTE**: 「指针停在固定位置」的实现**逐位等同于固定优先级仲裁** ⇒ ⇒
      持续有效的低位通道**饿死**高位通道。

#### Scenario: 轮转判定 MUST NOT 依赖宽位宽的移位比较

- **WHEN** 实现「被授予位」的判定
- **THEN** MUST 用**取位**（`bit_select`）而非「与宽移位结果比较」
- **NOTE**: `1 << pos` 会生成 **N + (N-1) 位**的中间节点（N=64 ⇒ 127 位）；
      本仓 interpreter 的 `eq` 在「64 位 vs 127 位」且**移位量 ≥ 2** 时**判错**
      ⇒ ⇒ 表现为该宽度下轮转**不工作**（`next_ptr` 恒 0）。

### Requirement: 仲裁器 MUST 收敛为单一参数化引擎

`chlib` 的 stream 仲裁器 MUST 收敛为**单一参数化引擎**（`stream_arbiter_engine`）；
既有 `stream_arbiter_priority` / `stream_arbiter_round_robin` / `stream_arbiter_lock`
MUST 为薄封装委托（MUST NOT 5+ 平行实现）。`MUST NOT` 复活 `stream_arbiter_sequence` 符号。

#### Scenario: 既有仲裁器 MUST 为薄封装委托

- **WHEN** 检查 `stream_arbiter_priority` / `stream_arbiter_round_robin` / `stream_arbiter_lock`
- **THEN** 它们 MUST 委托 `stream_arbiter_engine`（MUST NOT 各自平行实现仲裁逻辑）
- **AND** 标称路径行为 MUST 逐位不变（priority 高位优先 · lock 事务锁语义不变）

### Requirement: 仲裁策略 × 锁矩阵 MUST 被定义

合法组合矩阵 MUST 为 `{lower_first, round_robin} × {no_lock, transaction_lock}` 加
`sequential_order`（固有 `transaction_lock`；**MUST NOT 提供** `sequential_order × no_lock`）。

#### Scenario: lowerFirst MUST 低索引优先

- **WHEN** 多个输入同时有效（例如 0/1/2 同时有效）
- **THEN** 被选中通道 MUST 是最低索引（0）
- **AND** 与既有 `stream_arbiter_priority` 的**高位优先**形成显式对照（后者标称行为 MUST 逐位不变）

#### Scenario: sequentialOrder MUST 严格顺序且头阻塞

- **WHEN** 期望口无 valid 而后续口有 valid
- **THEN** MUST 阻塞后续口（输出 valid=0 且全部 input.ready=0）
- **AND** 仅 `out.fire` 推进计数器，越界回绕到 0
- **AND** `ch_stream` 没有 last/end-of-frame ⇒ 本策略 MUST NOT 声称 end-of-frame 释放语义

#### Scenario: transactionLock MUST 在 stall 期保持选中与 payload

- **WHEN** 某通道被授予且 `out.fire` 尚未发生（消费端不就绪）
- **THEN** 选中通道与 payload MUST 保持不变（即使其它通道变得更优先）
- **AND** 锁释放条件 = `out.fire`；`round_robin` 的 `last_grant` MUST 仅在 `output.fire`
  推进（stall 期不振荡），标称无 stall 路径 MUST 逐位不变

#### Scenario: 合法矩阵 MUST 由编译期判据守卫

- **WHEN** 实例化 `sequential_order × no_lock`
- **THEN** MUST 编译期拒绝（`static_assert`）
- **AND** 既有 priority / roundRobin / lock 标称路径与新单引擎回归 MUST 全绿
