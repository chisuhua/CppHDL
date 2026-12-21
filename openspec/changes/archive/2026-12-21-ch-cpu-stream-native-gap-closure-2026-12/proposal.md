# ch-cpu-stream-native-gap-closure-2026-12

**ac_sharing**: full
**source_improvement**: ch-cpu-stream-native-gap-closure-2026-12
**siblings**: []

## Why

- 首期 change 的 V3/V7 子项被验收报告如实记为 **partial**（4 条未闭合项）⇒ 归属文档登记为
  「已知缺口（后继批次）」⇒ 若不收口，后续 `STRICT_AC_GATE=yes` / 合规审计都会把这批挂账；
  同时 R6/R7 是**已签批口径**，缺实现会让后续 ch-cpu 测试建立在与 ADR 不符的 slave 模型上。
- 这些缺口是**判据/测试模型级**的局部补齐（不改 ISA 语义、不引入新功能）⇒ 适合一次小批收口。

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

## What Changes

**In Scope**:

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

**Out of Scope**:

- 不改 RV32I ISA 行为/编码（不改 tag 编码、不改 `len/last` 生成侧语义）；
- 不做 forwarding / cache / 分支预测 / 中断 / 多 outstanding / 突发 / 预取 / 双后端 parity；
- 不新增 guard 脚本 / 不新增 ctest target / 不动计数锚点；
- 不改 spec（本 change 无 spec delta）；不改 ADR-096 / ADR-097 正文；
- 不改保护面 `include/cpu/**` · `include/axi4/**` · `include/interconnect/**` · `src/**` ·
    `include/{chlib,core,bundle,utils}/**` · `examples/riscv-mini/tests/riscv-tests/**`；
- 不改 `include/ch-cpu/{core,riscv}` 的分层与旧门面兼容契约；不新增第二 ISA；
- 不重做同批簿记（stale status 行 + `feat-ch-cpu-stream-native` feature fragment 已另行完成）。

## Capabilities

- **无新增/无修改 capability**：本 change 不做 spec delta（行为契约不变，仅补齐 ADR-096 V3/V7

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

## 用户可见变更

- **无 ISA / 行为变化**：官方 riscv-tests 40 镜像 `cycles` / `retired` 与基线逐值相等；
  `test_ch_cpu` 既有 24 用例保持全绿；ctest target 与计数锚点不变；无 spec delta。
- **库头变更（唯一）**：`include/ch-cpu/core/channel_adapter.h` 的
  `ChCpuAdapter::slave_forward_out` 返回类型 `void` → `ch_bool`（返回非法帧拒收信号
  `a.len!=0 || !a.last || !dw.last`），`s.a_valid` / `s.dw_valid` 由该信号门控；
  `ChCpuMasterPorts` / `ChCpuSlavePorts` 字段集零变化。ch-cpu 为新增产品线（无下游消费者），
  仓内调用点仅测试 DUT 与示例。
- **测试 / 示例 / 登记面**：`tests/ch_cpu_tb.h`、`tests/test_ch_cpu.cpp`、
  `examples/ch-riscv-mini/tb_ch_riscv_mini.cpp`、`include/ch-cpu/AGENTS.md`、
  `.rddf/checks/{input-port-required-registry,interconnect-adapter-field-contracts}.md`。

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

