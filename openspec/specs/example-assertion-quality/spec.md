# example-assertion-quality Specification

## Purpose

本 capability 管辖 **`examples/` 下测试的断言质量** —— 即「被执行的测试 MUST 真的
断言语义输出」，而不是只有 `SUCCEED` 或只有结构性检查。

**它不**管辖「测试源有没有被执行到」：那是 `example-runtime-coverage` 的职责 ——
本 capability 假设测试**已经跑过**，只检查它**断言了什么**。两者是**正交**的护栏
（前者管「归属守恒」，后者管「断言质量」），拆开的原因见 `example-runtime-coverage`
的 Purpose。

**本 capability 的由来**（2026-10-26）：`riscv-mini-test-triage-2026-10` 把断言质量
护栏从「归属守恒」护栏里拆出来并挂进 CI，但护栏的**静态分析器**当时**没有任何
可执行的期望值** —— 「它到底认什么形态」只有散文描述。而该分析器在连续三轮
对抗审稿里**全部** BLOCKER 都出在它身上（词频冒充可执行断言 / 宏体与死分支可灌
计数 / `#elif` 死分支与 `#ifdef` 的 `#else` 判定错误）⇒ 根因是「两份实现必然漂移」。

⇒ 本 capability 因此要求两件事：① 「机制 → 期望计数」固化为**可执行的 fixture
规格**（期望值 MUST 显式写死，MUST NOT 由实现反推 —— 那会变成循环论证）；
② 护栏与 fixture 规格 MUST **共用同一份分析器实现**。

## Requirements

### Requirement: examples 内的测试 MUST 断言语义输出

- **WHEN** 一个 examples 内的测试 target 被注册进 CTest
- **THEN** 它的**每个**用例 MUST 至少断言一个**语义确定的输出**
  （`REQUIRE` / `CHECK` / 其 throws / nothrow / STATIC 变体）
- **AND** MUST NOT 仅以 `SUCCEED(...)` 作为用例的全部内容
  （那只能证明「构造没崩」，不能证明行为对 ⇒ 是**账面覆盖**）
- **AND** 每个测试源的可执行断言数 MUST 不低于仓库登记的下限锚点
  （机制与 `CTEST_TOTAL` 同型：任何**减**都必须显式改锚点 ⇒ 可审计的行为）

#### Scenario: 计数只统计活代码

- **WHEN** 断言出现在**不可能执行**的位置
- **THEN** 它 MUST NOT 计入可执行断言数
- **AND** 这些位置 MUST 至少包括：
  - **宏体**（`#define` 行，含 `\` 续行）—— 宏体**可能永不展开** ⇒
    计入即等于给了「灌计数」的后门
  - `#if 0` 区段
  - `#if 1` 之后的 `#elif` / `#else`（**死分支**）
  - `#ifdef` / `#ifndef` / 非常量 `#if` 的**整个区段**（连同其 `#elif` / `#else`）
- **AND** 反之，**活分支**内的断言 MUST 计入：
  - `#if 0` 之后的 `#else`
  - `#if 0 / #elif 1` 的 `#elif` 体
- **AND** 词边界 MUST 生效：`MYREQUIRE(` / `XCHECK(` 这类**非**断言宏 MUST NOT 计入

#### Scenario: 逐用例下限

- **WHEN** 一个测试文件含多个用例
- **THEN** 每个**字面**用例 MUST 各自 ≥ 1 条可执行断言
- **AND** 该检查 MUST NOT 仅做**文件级**下限 —— 文件级下限会被同文件其它用例掩盖
  （实测：往一个 52 断言的文件尾追加一个只有 `SUCCEED` 的 `TEST_CASE`，
  文件级计数不变 ⇒ 护栏全绿）

#### Scenario: 宏生成的用例 MUST 在锚点里被写明

- **WHEN** 测试用 `#define` 出来的宏**生成**用例（如 `test_riscv_tests.cpp` 的
  `TEST_CASE_FOR_each(...)`，41 个调用点）
- **THEN** 这些用例体内的断言位于**宏体**中，按「宏体 MUST NOT 计入」的规则
  **不进入**锚点计数
- **AND** 该局限 MUST 在锚点条目里**显式写明**（避免读者以为那 41 个用例的断言
  已被覆盖）
- **AND** 这些用例的行为覆盖 MUST 由**运行期**证据承担（其所在二进制在 CTest 中
  真实执行）

#### Scenario: 不可见的用例 MUST 被点名

- **WHEN** 某个用例宏位于被条件编译跳过的区段
- **THEN** 护栏 MUST **报出**它（不得完全静默）
- **AND** 该报告 MUST 说明它**未被**逐用例检查覆盖

#### Scenario: 分析器失效 MUST 视为违规（fail-closed）

- **WHEN** 静态分析器**未完整执行**（中途出错退出 / 返回空输出）
- **THEN** 护栏 MUST 报违规，MUST NOT 打出「OK」或以 0 违规退出
- **AND** 护栏 MUST 能区分「分析器失败」与「该文件真的没有断言」——
  典型失效形态：awk 在输出计数后**出错退出** ⇒ 逐用例扫描根本没跑 ⇒
  原实现会打印「0 个字面用例，每个都 ≥ 1 条断言」并让违规数保持 0 ⇒ **假绿**
- **AND** 该判定 MUST 有**可执行的验证**（把分析器换成失效版本 ⇒ 护栏 MUST 报违规）

#### Scenario: 能力边界 MUST 如实声明

- **WHEN** 护栏的文档描述其覆盖范围
- **THEN** 它 MUST **明确声明**不覆盖「等量替换」（把 `REQUIRE(pc == X)` 换成
  `REQUIRE(1 == 1)` 时断言数不变 ⇒ 任何计数守恒都发现不了）
- **AND** 它 MUST 明确声明该条由 **code review** 承担
- **AND** 文档 MUST NOT 把「等量替换」写进任何 MUST 的立法理由

### Requirement: 静态分析的期望值 MUST 有可执行的 fixture

- **WHEN** 断言质量护栏的计数机制被修改
- **THEN** MUST 有一组**最小 fixture** 覆盖每种形态（注释 / 宏体 / 死分支 / 活分支 /
  词边界 / throws / SUCCEED-only）
- **AND** 每个 fixture MUST 有**期望计数**（`A` 与逐用例计数）
- **AND** 自检 MUST 在 CI 中运行
- **AND** ⚠️ 该机制**不可能完全闭合** ⇒ 任何扩展 MUST 先补 fixture 再改实现

#### Scenario: fixture 覆盖每种计数形态

- **WHEN** 计数机制新增或修改一种形态（注释 / 宏体 / 死分支 / 活分支 / 词边界 /
  throws / SUCCEED-only）
- **THEN** MUST 有对应的最小 fixture 与**期望计数**
- **AND** 该 fixture MUST 参与 CI 自检
- **AND** fixture 的期望值 MUST 是**显式写死**的（不得由实现反推 —— 那会变成循环论证）

### Requirement: 逐用例断言扫描 MUST 对**raw string** 稳健，且 MUST 与分析器报告的用例数一致

逐用例扫描 MUST 不被源文件里的 **raw string**（`R"delim(...)delim"`）破坏 brace-matching
⇒ ⇒ 扫描 MUST **跳过 raw string 区段**且**不**把其中的内容当代码 ⇒ ⇒ 逐用例计数 MUST 与
分析器报告的**字面用例数相等**⇒ ⇒ 不相等 MUST 判违规（MUST NOT 只判「无用例」而放过）。
⚠️ **该「计数一致」判据 MUST 对任何会破坏 brace-matching 的词法形态成立** —— 已实测的一种是
**C++14 数字分隔符**（撇号：`{1, 0x1234<撇号>5000ull},` 的 `}` 会被误判吞掉 ⇒ 用例收尾
`}` 永远等不到 ⇒ 零 `C` 行）⇒ ⇒ 不得只修 raw string 而放过它。

#### Scenario: 含 raw string 的文件 MUST 被完整扫描

- **WHEN** 一个测试文件含 raw string 且其内部有不配平的 `{` / `}`
- **THEN** 逐用例扫描 MUST 完整覆盖该文件的**全部**字面用例
- **AND** 逐用例计数 MUST 与分析器报告的字面用例数**相等**
- **AND** 不等时 MUST **判违规**（MUST NOT 以「0 个用例」静默通过）
