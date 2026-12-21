---
name: ch-cpu-stream-native-gap-closure-2026-12
priority: P1
source: >-
  change `ch-cpu-stream-native-2026-12` 验收报告（`.rddf/reviews/ch-cpu-stream-native-2026-12-verify.md`
  「未闭合项」4 条 · A3/A7 partial）+ `include/ch-cpu/AGENTS.md` §已知缺口（V3/V4/V6/V7 未闭合子项）
phase: phase-6
category: core-impl
type: feature
状态: "✅ **已完成并归档**（2026-12-21 归档） · 原记录：approved"
状态依据: planner 2026-12-21 起草并批准（首期未闭合项收口 · metis 第 1 轮 gap 分析已逐条处置；
  设计前置已在规划期钉死，见 §设计前置）
created_at: 2026-12-21
evidence: unmeasured
依赖: ADR-096, ADR-097
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: ch-cpu stream-native 首期未闭合项收口（V3/V7 判据与共享 slave 模型补齐）

**主题**: stream-native RV32I 微架构（ADR-096/ADR-097）
- **关联 ADR**: `docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md`（Accepted · 2026-12-19）·
  `docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`（Accepted · 2026-12-20）
- **上游 change（均已归档）**:
  - `openspec/changes/archive/2026-12-20-ch-cpu-stream-native-2026-12/`（首期 stream-native 微架构 · A3/A7 记 partial）
  - `openspec/changes/archive/2026-12-21-ch-cpu-isa-independent-core-2026-12/`（`core/`+`riscv/` 分层重构 · 行为零变化）
- **依据文件**: `.rddf/reviews/ch-cpu-stream-native-2026-12-verify.md`（「未闭合项」4 条）·
  `include/ch-cpu/AGENTS.md` §「已知缺口（后继批次 · 显式登记）」·
  `docs/adr/ADR-096` D4/D5 L1/D7 R6/R7 · V3/V7
- **metis 结论**（2026-12-21，第 1 轮，已逐条处置）：
  - **已并入本稿（§设计前置）**：① A2 拒收落点钉死在 `ChCpuAdapter` 流侧 helper（payload 级判定，
    **不扩** `ChCpuMasterPorts`/`ChCpuSlavePorts` 字段集；观测信号 = helper 返回的组合拒收
    `ch_bool`，口径同既有 opcode reject；`R.last` 显式**不纳入**）；② A1 明确 slave 模型须
    可定向驱动（公开 step/事件接口）+ per-leg 1 深槽 + 复位语义/优先级；③ A4 单选「测试内
    lnode 组合 fanin 遍历」路线（**不新建 guard 脚本**），列明被检节点清单与 `type_reg`/`type_mem`
    停 + `type_input` 穿透规则；④ A5 跨腿全序 = A 接受时刻全局序号（写 R 序位 = A 接受时刻）、
    每拍 ≤1 腿 `r_valid`、`sample()` 出队绑定本拍实际驱动；⑤ A3 明确 tag 实际值域维持现状
    （4-bit 递增 1..15,0，既有 `(last_tag+1)%16` 断言不变；ADR-096 R3 公式差异只记 design 不
    改 ADR 正文），并把「TB slave 复位清 `inflight`/响应队列/暂存槽」列为必改项（修当前
    `reset()` 后 D 腿被 stale inflight 卡死的根因）；⑥ A6 明确 `ChCpuRegfile` 无 `rst_n`
    写入 registry 的**非解析段**（4 列表行会触发 R1 红）、文档落在 `include/ch-cpu/AGENTS.md`
    新小节（**不动 KNOWN LIMITATIONS 表**）、本 change **不做 spec delta**；⑦ A7「行为零变化」
    拆为 DUT ISA 可观测行为 + 40 镜像 cycles/retired 两层，baseline 单一真相 = 基线条目
    （24 cases / 1130 assertions；verify 报告的 21/295 是陈旧数字，引用处订正）；⑧ A8 补全
    护栏清单与「不新增 ctest target / 不动计数锚点」守恒；⑨ 「tests 与 examples 两处 slave
    模型同改 + 各自带断言」（C3 禁互 include）。
  - **保持原判**：优先级 P1、范围 7 项（5 功能/判据 + 2 登记/文档收口）、外包边界不改 ADR /
    不改保护面 / 不引入第二 ISA / 不做功能延后批。

## 设计前置（规划期已裁决 · builder 按此实现，不再重开）

- **R-A1（early-DW 暂存槽）**：
  - 共享 RAM slave 模型须可**定向驱动**（公开接口注入 A/DW/`rst_n`；每次推进 = 一拍，输出
    每拍观测脉冲/事件），测试直接驱动模型、不依赖 CPU 轨迹（CPU 本身不发「DW 先于 A」）。
  - 1 深槽**按腿独立**（I 腿不发 DW ⇒ 实际仅 D 腿使用）；同 tag 且 opcode ∈ {PutFull, PutPartial}
    的 A 到 ⇒ 配对提交；**非写 A**（`Get`）或异 tag A ⇒ 丢弃暂存 DW + 1 拍孤儿观测脉冲，不
    配对提交、不阻塞新请求；**槽已占时又来 early-DW** ⇒ 丢弃**新** DW + 1 拍脉冲（保留原槽）；
    表外 opcode 先由既有 opcode 拒收路径处理（其观测与孤儿 DW 脉冲可同拍）。
  - `rst_n=0` ⇒ 清空暂存槽；观测脉冲为寄存单拍且 `& rst_n`（复位拍不拉高、释放后不补发）。
  - 脉冲宽度断言以模型每拍输出为准（当拍 1 / 下一拍 0）。
- **R-A2（`len!=0` / `last!=1` 闭集拒收）**：
  - 判定落在 `ChCpuAdapter` 流侧 helper（payload 级）：`slave_forward_out(...)` 返回值改为
    `ch_bool` 拒收信号；判据 = `a.payload.fields.len != 0 || !a.payload.last || !dw.payload.last`
    （`len` 任意非 0 均拒；`last` 0 拒）。`R.last` **不纳入**（R payload 由本侧生成恒 1；
    `master_stream_in` 不读取 R.last）。
  - **不扩** `ChCpuMasterPorts`/`ChCpuSlavePorts` 的字段集（不加 `a_last`/`dw_last`/新端口）。
  - 拒收语义：下游 `s.a_valid` / `s.dw_valid` 门控为 0（不发起/不接受事务、不落盘、不合成
    错误应答包、不阻塞后续合法事务）；观测 = helper 返回的组合拒收信号（同既有 opcode reject
    口径）；测试用包装 DUT 直接构造非法 `ch_stream<PA>/<PDW>` payload 注入断言。
  - 既有 master 生成侧恒 `len=0,last=1` 的断言保持。
- **R-A3（tag / 复位 / 半笔写）**：
  - tag 编码**维持现状**：4-bit 递增序列 `1..15, 0, 1..`（既有断言 `(last_tag+1)%16` 不变）；
    ADR-096 R3 的 `((n-1) mod 2^IDW)+1` 与实际 4-bit 表示差异**只在 `design.md` 记录现状**，
    不改 ADR-096 正文、不改编码行为；上界用例以实际 16 值（含 0）为域。
  - TB slave 必须随 `rst_n=0` 清 `inflight` / 响应队列 / 暂存槽（当前 `ChCpuTb::reset()` 只拉
    `rst_n` 不清这些 ⇒ 复位后 D 腿被 stale `inflight` 卡死；这是实现修复项，不只是补用例）。
  - 「A 已握手 → 无 DW → 复位 → 新写」用例：旧地址未写、新地址=新数据、新 tag 续号（不重置）、
    不死锁；「多次未排空中途复位」用例：上界以**可证伪断言**表达（连续中途复位后注入旧 tag
    响应被丢弃；tag 回绕到与旧响应同 tag 前旧响应已排空；`r_ready` 恒 1）。
- **R-A4（`valid` 不组合依赖 `ready` 判据）**：
  - **单选测试内 lnode 组合 fanin 遍历**（不新建 `scripts/verify_*.sh` 护栏 ⇒ 不动 ci.yml /
    guard-reachability / 根 AGENTS.md 计数）。
  - 遍历规则：从列明的 `valid` 输出节点出发沿组合 fanin（`src()/num_srcs()`）走，**遇
    `type_reg` / `type_mem` 停**；`type_input` 穿透到父侧 driver（无 driver 视为顶层输入 = 停）；
    断言可达输入中不含任何 `ready` 端口节点。
  - 被检节点清单：各 stage `out.valid`、`fetch.a_out.valid` / `fetch.out.valid`、
    `data.a_out.valid` / `data.dw_out.valid`、Core `i_a.valid` / `d_a.valid` / `d_dw.valid`、
    adapter 包装 DUT 的 `a.valid` / `dw.valid`（`r.valid` 是透传，不纳入）。
  - 正例 = 真实组件（上述节点）；负例 = 投毒 DUT（`valid = a & b_ready`）⇒ 同一遍历器必红。
- **R-A5（R7 单拍 R 仲裁）**：
  - 跨腿全序 = **A 接受时刻的全局单调序号**（slave 模型内新增 accept seq）；写事务 R 须等
    A+DW 齐备后才可返回，但其序位 = 该写 A 的接受时刻。
  - 每拍至多驱动一个腿的 `r_valid`（跨腿 ≤ 1 笔），返回顺序 = 全序；`sample()` 只在「本拍真的
    驱动了该腿 r_valid」时出队并记 `served_tags`（修现在只看 `delay<=0` 就出队的账目错位）。
  - N/N+1 断言用 slave 模型定向驱动（不依赖 CPU 轨迹）；并发 I/D 功能断言保持（不写固定拍数）。
- **R-A6（登记 / 文档 / spec）**：
  - `ChCpuRegfile` 无 `rst_n` 记入 `.rddf/checks/input-port-required-registry.md` 的**非解析段**
    （新小节「设计豁免（无 `rst_n` 端口）」；不写 4 列表行 —— 解析器会因无 `ch_in<rst_n>` 判 R1 红），
    写明依据（架构寄存器不随复位清零，ISA 可接受）与现状测试指针（`tests/test_ch_cpu.cpp` regfile 用例）。
  - `ChCpuCore::opcode_err` 首期恒 0 的边界说明收口；`include/ch-cpu/AGENTS.md` 新增小节
    「首期补充边界（非 D5）」承载此类说明，**不动 KNOWN LIMITATIONS 表**（它与 ADR-096 D5 同文）。
  - 「已知缺口」逐条收口：每条删除/移出必须映射到可运行判别用例或新小节条目（禁文档擦除）。
  - **不做 spec delta**（现有 `ch-cpu-isa-contract` 4 条 Requirement 不承载这些 V3/V7 子项；
    行为契约不变；本 change 不改任何 spec ⇒ 不需要 Purpose 同步）。
- **R-A7（行为零变化定义 / baseline）**：
  - ① DUT ISA 可观测行为不变：既有 `tests/test_ch_cpu.cpp` 24 个 TEST_CASE 全绿（1130 断言基线，
    新增用例可增加断言数）；官方 40 镜像 `tohost` 全 1 PASS。
  - ② 官方 40 镜像 `cycles`/`retired` 以
    `.rddf/reviews/ch-cpu-isa-independent-core-2026-12-baseline.md` 为**单一真相**逐值比对
    （verify 报告的「21 cases / 295 assertions」为陈旧数字，引用处订正为 24 / 1130）；
    若 R7/复位清理导致 cycles 漂移 ⇒ 必须逐镜像手推原因 + 在报告记录并重录基线（禁抄仿真输出）。
  - ③ 保护面零 diff：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、
    `include/{chlib,core,bundle,utils}/**`、`examples/riscv-mini/tests/riscv-tests/**`；
    ADR-096/097 正文零 diff。
  - ④ 不新增 ctest target / 不动计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` /
    `DUAL_BACKEND_PARITY*` / `EXAMPLES_TEST_SOURCES`）；新增 TEST_CASE 并入既有
    `tests/test_ch_cpu.cpp` / 既有 target；`examples/CMakeLists.txt` 计数不变。
- **R-A8（两处 slave 模型同改守恒）**：`tests/ch_cpu_tb.h` 与
  `examples/ch-riscv-mini/tb_ch_riscv_mini.cpp` 的共享 RAM slave 模型（C3 禁 tests/examples 互
  include ⇒ 两处各自实现）**必须同改**并**各自带判别断言**（示例 TB 的 `RESULT: checks=N fails=0`
  且 N>0，更新断言按手推期望写）。

## 架构依据

- **ADR-096 D5 L1（单拍事务）**：`len = 0`、`last` 恒 1；「运行期输入 `len!=0` / `last!=1`
  **闭集拒收**（不发起事务 + 观测口），不静默截断」⇒ 当前 A/DW 生成侧恒 `len=0,last=1`，
  slave 侧无拒收判定与负例测试（见 R-A2）。
- **ADR-096 D7 R6（写通道对称边界）**：slave 1 深 early-DW 暂存槽（DW 先于 A 锁存；同 tag A
  到 ⇒ 配对提交；异 tag A / 非写 A / `rst_n=0` ⇒ 丢弃 + 单拍孤儿 DW 观测脉冲，不阻塞新请求；
  复位清空）（见 R-A1）。
- **ADR-096 D7 R7（共享平坦 RAM 并发仲裁）**：每拍至多接受一个 A（I 腿固定优先、D 反压）；
  已接受写事务的 DW 在 A+DW 齐备前优先于新 A；**R 每拍至多一笔、按腿 + 接受顺序路由返回**
  （见 R-A5）。
- **ADR-096 D4 / R3（复位与陈旧响应 / tag 上界）**：`next_tag` 上电初值 1、不随 `rst_n`
  清零；单腿每次未排空中途复位最多遗留 1 笔旧响应 ⇒ 累计遗留须在 tag 回绕前排空；
  V3 要求「A 已握手 → 无 DW → 复位 → 新写」不死锁、不写错地址（见 R-A3）。
- **ADR-096 D3（流纪律）**：`valid` 不得组合依赖 `ready`（V3 明文要求「IR/源码判据 + 用例」）。
- **ADR-096 D4（含状态单元必填 `rst_n`）**：`ChCpuRegfile` 无 `rst_n`（架构寄存器不随复位清零，
  ISA 可接受）——按「设计豁免」登记；`ChCpuCore::opcode_err` 首期恒 0 登记为正式边界。
- **ADR-097 D1–D3**：`core/` / `riscv/` 分层与旧 `ChCpu*` 兼容面保持不变（本 change 不改
  分层契约、不改 ADR-096/097 正文、不引入第二 ISA）。

## 范围

- **In Scope**（全在 ch-cpu 自有面 + 测试/登记，不碰保护面；设计前置见 §设计前置）：
  1. **slave 模型 early-DW 暂存槽 + 孤儿 DW 观测脉冲**（D7 R6 / R-A1）：`tests/ch_cpu_tb.h` 与
     `examples/ch-riscv-mini/tb_ch_riscv_mini.cpp` 的共享 RAM slave 模型补齐 R-A1 全部语义。
  2. **`len!=0` / `last!=1` 运行期闭集拒收**（D5 L1 / R-A2）：`ChCpuAdapter` 流侧 helper 返回
     拒收信号 + 门控；不改公开端口面字段集。
  3. **半笔写 + 复位 / 多次未排空中途复位 tag 回绕上界用例**（D4/R3 / R-A3）：含 TB slave
     复位清 `inflight`/响应队列/暂存槽 的实现修复 + 可证伪断言。
  4. **`valid` 不组合依赖 `ready` 的机判**（D3/V3 / R-A4）：测试内 lnode 组合 fanin 遍历 +
     正反例 + 被检节点清单。
  5. **R7 共享 RAM 单拍 R 仲裁**（D7 R7 / R-A5）：slave 模型实现 + 逐拍断言 + `sample()` 修正。
  6. **登记/文档收口**（R-A6）：registry 设计豁免小节；`include/ch-cpu/AGENTS.md` 新小节；
     已知缺口逐条勾销（每条有可运行判据）。
- **Out of Scope**：
  - 不改 RV32I ISA 行为/编码（不改 tag 编码、不改 `len/last` 生成侧语义）；
  - 不做 forwarding / cache / 分支预测 / 中断 / 多 outstanding / 突发 / 预取 / 双后端 parity；
  - 不新增 guard 脚本 / 不新增 ctest target / 不动计数锚点；
  - 不改 spec（本 change 无 spec delta）；不改 ADR-096 / ADR-097 正文；
  - 不改保护面 `include/cpu/**` · `include/axi4/**` · `include/interconnect/**` · `src/**` ·
    `include/{chlib,core,bundle,utils}/**` · `examples/riscv-mini/tests/riscv-tests/**`；
  - 不改 `include/ch-cpu/{core,riscv}` 的分层与旧门面兼容契约；不新增第二 ISA；
  - 不重做同批簿记（stale status 行 + `feat-ch-cpu-stream-native` feature fragment 已另行完成）。

## Why

- 首期 change 的 V3/V7 子项被验收报告如实记为 **partial**（4 条未闭合项）⇒ 归属文档登记为
  「已知缺口（后继批次）」⇒ 若不收口，后续 `STRICT_AC_GATE=yes` / 合规审计都会把这批挂账；
  同时 R6/R7 是**已签批口径**，缺实现会让后续 ch-cpu 测试建立在与 ADR 不符的 slave 模型上。
- 这些缺口是**判据/测试模型级**的局部补齐（不改 ISA 语义、不引入新功能）⇒ 适合一次小批收口。

## What Changes

- `tests/ch_cpu_tb.h` / `examples/ch-riscv-mini/tb_ch_riscv_mini.cpp`：共享 RAM slave 模型按
  R-A1 / R-A5 补齐（early-DW 暂存槽 + 孤儿 DW 单拍脉冲、per-leg 槽、复位清空、跨腿全局
  accept seq、每拍 ≤1 腿 `r_valid`、`sample()` 绑定实际驱动）；**两处同改并各自带断言**。
- `include/ch-cpu/core/channel_adapter.h`（按 R-A2）：`slave_forward_out` 返回 `ch_bool`
  拒收信号 + 门控（`len!=0` / `last!=1`）；不改 `ChCpuMasterPorts`/`ChCpuSlavePorts` 字段集。
- `tests/test_ch_cpu.cpp`（并入既有 target/文件）：补齐 R6 / R7 / D4 / R3 判别性用例 +
  `len/last` 拒收负例/正例 + `valid` 不依赖 `ready` 的 lnode 遍历判据正反例。
- `include/ch-cpu/AGENTS.md`：新增「首期补充边界（非 D5）」小节 + 已知缺口逐条收口（不动
  KNOWN LIMITATIONS 表）。
- `.rddf/checks/input-port-required-registry.md`：新增设计豁免小节（`ChCpuRegfile` 无 `rst_n`）。
- 若 `len/last` 拒收/适配器行为变化涉及登记：同步 `.rddf/checks/interconnect-adapter-field-contracts.md`
  等既有登记行（表内新增行须绑定真实 TEST_CASE 名）。
- **无 spec delta**（不改任何 spec）。

## Acceptance

> 单一真相 = ADR-096 V3 / V7 中本稿列出的未闭合子项 + §设计前置 + 本稿以下判据。每条判据
> 须有工具证据（命令 + 输出摘要），禁止凭 AC 文本推断。

- [ ] **A1 early-DW 暂存槽 + 孤儿 DW 观测脉冲（D7 R6 / R-A1）**：两处共享 RAM slave 模型实现
  R-A1 全部语义（可定向驱动接口；per-leg 1 深槽；同 tag 写 A 配对提交；`Get`/异 tag A 丢弃 +
  1 拍脉冲；槽已占丢新 + 脉冲；`rst_n=0` 清空且脉冲被屏蔽）；至少 4 个判别性用例（DW 先于 A
  正常配对落盘 / 异 tag A 孤儿 / 非写 A 孤例 / 复位孤例），断言脉冲宽度 = 1 拍且不阻塞后续请求；
  示例 TB 同步具备该模型语义与至少 1 条判别断言。
- [ ] **A2 `len!=0` / `last!=1` 运行期闭集拒收（D5 L1 / R-A2）**：`ChCpuAdapter::slave_forward_out`
  返回 `ch_bool` 拒收信号（判据 = `a.len!=0 || !a.last || !dw.last`，`R.last` 不纳入），拒收时
  `s.a_valid`/`s.dw_valid` 门控为 0（不落盘、不合成错误应答包、不阻塞后续合法事务）；测试 DUT
  直接注入非法 payload：负例 `A.len∈{1,0xFF}`、`A.last=0`、`DW.last=0` + 正例对照
  （`len=0,last=1` 通过）；`ChCpuMasterPorts`/`ChCpuSlavePorts` 字段集零变化（grep/结构断言）；
  既有 master 生成侧 `len=0`/`last=1` 断言保持通过；表外 opcode 与非法 len/last 同拍的两个
  观测位有断言。
- [ ] **A3 半笔写 + 复位 / tag 回绕上界用例（D4/R3 / R-A3）**：TB slave 在 `rst_n=0` 时清
  `inflight`/响应队列/暂存槽（修 reset 后 D 腿卡死根因）；新增「A 已握手 → 无 DW → 复位 →
  新写」用例（旧地址未写、新地址=新数据、新 tag 续号、不死锁）；新增「多次未排空中途复位」用例
  含可证伪上界断言（旧 tag 响应被丢弃；tag 回绕前旧响应已排空；`r_ready` 恒 1）；`next_tag`
  初值 1 / 不随 `rst_n` 清零的既有判据保持通过；tag 编码维持现状（`(last_tag+1)%16` 断言不变）；
  `design.md` 记录 tag 实际值域与 ADR-096 R3 公式差异（不改 ADR 正文）。
- [ ] **A4 `valid` 不组合依赖 `ready` 的机判（D3/V3 / R-A4）**：`tests/test_ch_cpu.cpp` 内新增
  lnode 组合 fanin 遍历判据覆盖 R-A4 列明的全部 `valid` 节点（遇 `type_reg`/`type_mem` 停；
  `type_input` 穿透 driver）；断言可达输入不含 `ready` 端口；负例投毒 DUT（`valid = a & b_ready`）
  必红；判据输出显式 PASS/FAIL；不新建 guard 脚本。
- [ ] **A5 R7 共享 RAM 单拍 R 仲裁（D7 R7 / R-A5）**：slave 模型实现跨腿全局 accept seq 全序 +
  每拍至多驱动 1 腿 `r_valid`（写 R 序位 = A 接受时刻）+ `sample()` 绑定本拍实际驱动；逐拍用例：
  模型定向驱动下 I/D 同 valid ⇒ I `a_ready=1`/D `a_ready=0`，下一拍 D `a_ready=1`；驱动 `r_valid`
  的腿数逐拍 ≤1；返回顺序 = accept 全序；并发 I/D 功能断言保持（不写固定拍数）；示例 TB 同步。
- [ ] **A6 登记 / 文档收口（R-A6）**：`.rddf/checks/input-port-required-registry.md` 新增
  非解析小节「设计豁免（无 `rst_n` 端口）」含 `ChCpuRegfile` + 依据 + 现状测试指针，且
  `verify_input_port_required_registry.sh`（主 + `--self-test`）仍绿；`include/ch-cpu/AGENTS.md`
  新增「首期补充边界（非 D5）」小节 + 已知缺口逐条勾销（每条映射到可运行判别用例或该小节条目）；
  KNOWN LIMITATIONS 表逐字未改（与 ADR-096 D5 同文）；`ChCpuCore::opcode_err` 恒 0 边界说明落盘；
  无 spec delta（`verify_openspec_delta.sh` 语义不变）。
- [ ] **A7 行为零变化 / 保护面零 diff（R-A7）**：保护面路径零 diff（`git diff --name-only
  <base> -- ...` 为空）；ADR-096/097 正文零 diff；`./build/tests/test_ch_cpu` 既有 24 个
  TEST_CASE 全绿（1130 断言基线保持 + 新增用例）；官方 riscv-tests 8 片全 rc=0 且 40 镜像
  `cycles`/`retired` 与 baseline（`.rddf/reviews/ch-cpu-isa-independent-core-2026-12-baseline.md`）
  逐值比对相等（若因 TB 模型修正漂移 ⇒ 逐镜像手推说明 + 重录基线并记录）；`tb_ch_riscv_mini`
  输出 `RESULT: checks=N fails=0`（N>0）；`verify_test_counts.sh` PASS（`CTEST_TOTAL` /
  `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY*` / `EXAMPLES_TEST_SOURCES` 不变，无新增 target）。
- [ ] **A8 构建与护栏绿**：全量构建 0 error（预算 token + `nice -n 10`）；护栏：
  `verify_ch_cpu_no_cpu_dep.sh`（主 + `--self-test`，含 C4 `core/` 无 RV32I 标识）、
  `verify_examples_ch_cpu_emit.sh`、`verify_header_self_contained.sh`、`verify_rst_n_wiring.sh`、
  `verify_input_port_required_registry.sh`（主 + `--self-test`）、`verify_port_naming.sh`、
  `verify_test_counts.sh`、`verify_openspec_delta.sh`、`verify_docs_links.sh`、
  `verify_interconnect_field_contracts.sh`、`verify_interconnect_protocol_isolation.sh` 全绿；
  改动过的护栏跑 `--self-test`。

## Capabilities

- **无新增/无修改 capability**：本 change 不做 spec delta（行为契约不变，仅补齐 ADR-096 V3/V7
  已签批子项的实现与判据）。既有 capability `ch-cpu-isa-contract` / `rv32i-canonical-home`
  的条款保持不变。

## Impact

- **改动面**：`tests/ch_cpu_tb.h` · `tests/test_ch_cpu.cpp` ·
  `examples/ch-riscv-mini/tb_ch_riscv_mini.cpp` · `include/ch-cpu/core/channel_adapter.h`（拒收
  判定返回值）· `include/ch-cpu/AGENTS.md` · `.rddf/checks/input-port-required-registry.md` ·
  `.rddf/checks/interconnect-adapter-field-contracts.md`（若需新增拒收行）· change 文档
  （design/tasks）。
- **保护面零改动**：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、
  `include/{chlib,core,bundle,utils}/**`、`examples/riscv-mini/tests/riscv-tests/**`；
  ADR-096/097 正文零 diff；无 spec 变更。
- **风险**：① `slave_forward_out` 返回值 `void` → `ch_bool` 属辅助函数签名变化 ⇒ 需全调用点
  检查（当前仓内仅 adapter 测试，已 grep）；② TB slave 模型改 R 仲裁/复位清空后官方 40 镜像
  cycles 可能漂移 ⇒ 按 R-A7 处置（先证后录，禁抄输出）；③ `valid` lnode 遍历若实现有误会假绿
  ⇒ 必须正反例双 DUT；④ 不新增 ctest target ⇒ 不触碰计数锚点；⑤ 两处 slave 模型双改守恒
  靠各自判别断言兜住。
- **依赖**：ADR-096（Accepted）行为权威；ADR-097（Accepted）分层/兼容权威；本 change 不改
  两者正文；上游改善 = 已归档 change 的验收报告与 `include/ch-cpu/AGENTS.md` §已知缺口。
