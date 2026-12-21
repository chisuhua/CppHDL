# ch-cpu-stream-native-gap-closure-2026-12 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use skill_use("execute") to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> 权威引用：行为权威 = `docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md`（D3/D4/D5 L1/D7 R6/R7 · V3/V7）；
> 分层权威 = `docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`；
> 范围/设计前置/AC = `.rddf/improvements/ch-cpu-stream-native-gap-closure-2026-12.md`（§设计前置 R-A1..R-A8）
> + `openspec/changes/ch-cpu-stream-native-gap-closure-2026-12/proposal.md`（A1–A8）。
> **不改 ISA 行为 / 不改 ADR-096·097 正文 / 无 spec delta / 不新增 ctest target / 不动计数锚点。**

**Goal:** 收口 `ch-cpu-stream-native-2026-12` 验收报告 4 条未闭合项 + `include/ch-cpu/AGENTS.md` §已知缺口
（D7 R6 early-DW 暂存槽 / D5 L1 `len`·`last` 闭集拒收 / D4·R3 半笔写复位与 tag 上界 / D3 `valid` 不依赖
`ready` 机判 / D7 R7 单拍 R 仲裁 / 登记收口），DUT ISA 行为零变化。

**Architecture:** ① 两处共享 RAM slave 模型（`tests/ch_cpu_tb.h` 与 `examples/ch-riscv-mini/tb_ch_riscv_mini.cpp`，
C3 禁互 include ⇒ 双改守恒）补齐 R6/R7 + 复位清空 + 可定向驱动接口；② `ChCpuAdapter::slave_forward_out`
返回 `ch_bool` 拒收（payload 级判定，不扩端口面字段集）；③ 测试并入既有 `tests/test_ch_cpu.cpp`（不新建 target）。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, 解释器后端（单后端）, bash 护栏。

---

### Task 1 (A2): `ChCpuAdapter::slave_forward_out` 闭集拒收 `len!=0` / `last!=1`

**Files:** `include/ch-cpu/core/channel_adapter.h` · `tests/test_ch_cpu.cpp` · `.rddf/checks/interconnect-adapter-field-contracts.md`

- [ ] Step 1 (Red)：`tests/test_ch_cpu.cpp` 新增包装 DUT（`slave_forward_out` 返回值 + `a.valid`/`dw.valid` 门控输出）与用例：负例 `A.len∈{1,0xFF}`、`A.last=0`、`DW.last=0` 断言 reject=1 且 `a_valid`/`dw_valid` 门控为 0；正例 `len=0,last=1` 通过；先写期望 → 编译/断言红
- [ ] Step 2：`slave_forward_out` 返回值 `void` → `ch_bool`（`a.len!=0 || !a.last || !dw.last`），门控 `s.a_valid`/`s.dw_valid`；不扩 `ChCpuMasterPorts`/`ChCpuSlavePorts` 字段集；既有 `master_forward_in`/`slave_reverse_in` 行为不动
- [ ] Step 3 (Green)：`test_ch_cpu` 全绿；既有 master 生成侧 `len=0,last=1` 断言保持；表外 opcode 与非法 len/last 同拍断言
- [ ] Step 4：`.rddf/checks/interconnect-adapter-field-contracts.md` 增拒收行（绑定真实 TEST_CASE 名）；`verify_interconnect_field_contracts.sh` 绿
- [ ] Step 5：全量重建 + `test_ch_cpu` 绿

### Task 2 (A1): `tests/ch_cpu_tb.h` slave 模型 early-DW 暂存槽 + 孤儿 DW 单拍脉冲 + 可定向驱动接口

**Files:** `tests/ch_cpu_tb.h` · `tests/test_ch_cpu.cpp`

- [ ] Step 1 (Red)：新增 slave 模型直驱判据（不依赖 CPU 轨迹）：DW 先于 A 同 tag 配对提交落盘 / 异 tag A 丢弃 + 1 拍脉冲 / 非写 `Get` A 丢弃 + 1 拍脉冲 / 槽已占再来 early-DW 丢新 + 脉冲 / `rst_n=0` 清空槽且脉冲被屏蔽 / 不阻塞后续合法请求 → 红
- [ ] Step 2：`SlaveState` 增 per-leg early-DW 槽 + 公开直驱入口（`reset_state()` / `on_a_accept` / `on_dw_accept` / 脉冲日志）+ 同 tag 配对提交；`settle()` 改调这些入口
- [ ] Step 3 (Green)：判据全绿；既有 `test_ch_cpu` 24 用例保持绿
- [ ] Step 4：检查 `rst_n=0` 期间 D 腿 `a_valid`/`dw_valid=0` 断言（补全 I/D 两腿）
- [ ] Step 5：重建 + 运行

### Task 3 (A3+A5): TB slave 复位清空 + 半笔写复位 / tag 回绕上界 + R7 单拍 R 仲裁

**Files:** `tests/ch_cpu_tb.h` · `tests/test_ch_cpu.cpp`

- [ ] Step 1 (Red)：新增判据：(a) `A 已握手 → 无 DW → 复位 → 新写`（旧地址未写、新地址=新数据、新 tag 续号、不死锁）；(b) 多次未排空中途复位上界断言（旧 tag 响应丢弃；tag 回绕前排空）；(c) R7 逐拍：`compute_ready` 直驱下 I+D 同 valid ⇒ I `a_ready=1`/D `a_ready=0`，下一拍 D `a_ready=1`；(d) 每拍驱动 `r_valid` 的腿数 ≤1；(e) 返回顺序 = 全局 accept 序 → 红
- [ ] Step 2：`ChCpuTb::reset()` 清 `inflight`/响应队列/early 槽；`Response` 加全局 `accept_seq`（写入时记 A 接受序）；`drive()` 跨腿择优（最小 seq）单腿驱动 `r_valid`；`sample()` 只对本拍实际驱动腿出队；`compute_ready` 暴露为公开直驱入口
- [ ] Step 3 (Green)：新判据绿 + 既有仲裁/标签用例绿
- [ ] Step 4：全量重建 + 跑 `test_ch_cpu`；记录官方 8 片 `cycles`/`retired` 是否漂移（漂移须手推原因+重录基线）
- [ ] Step 5：commit

### Task 4: 示例 TB slave 模型同改（`examples/ch-riscv-mini/tb_ch_riscv_mini.cpp`）

**Files:** `examples/ch-riscv-mini/tb_ch_riscv_mini.cpp`

- [ ] Step 1 (Red)：示例 TB 加判别断言（每拍驱动 `r_valid` 跨腿 ≤1；返回序 = accept 序；early-DW 模型语义直驱断言 / 复位清空断言）→ 红
- [ ] Step 2：示例内共享 RAM slave 模型同改（early-DW 槽、孤儿 DW 脉冲、跨腿全局序单 R、复位清空 `inflight`/`rsp`/槽）
- [ ] Step 3 (Green)：`RESULT: checks=N fails=0`（N>0）；默认模式绿
- [ ] Step 4：`--emit-rtl --out` smoke 绿（`verify_examples_ch_cpu_emit.sh`）
- [ ] Step 5：重建 + 运行

### Task 5 (A4): `valid` 不组合依赖 `ready` 的 lnode 组合 fanin 判据

**Files:** `tests/test_ch_cpu.cpp`

- [ ] Step 1 (Red)：写 lnode 组合 fanin 遍历助手（遇 `type_reg`/`type_mem` 停；`type_input` 穿透 driver，无 driver 视为顶层输入停）+ 负例投毒 DUT（`valid = a & b_ready`）→ 遍历器判红（必红）
- [ ] Step 2：正例覆盖 A4 节点清单：各 stage `out.valid`、`fetch.a_out.valid`/`out.valid`、`data.a_out.valid`/`dw_out.valid`、Core `i_a.valid`/`d_a.valid`/`d_dw.valid`、adapter 包装 DUT `a.valid`/`dw.valid`（`r.valid` 不纳入）；断言可达输入不含 ready 端口；显式 PASS/FAIL
- [ ] Step 3 (Green)：正例绿 + 负例必红；不新建 guard 脚本
- [ ] Step 4：重建 + 运行
- [ ] Step 5：commit

### Task 6 (A6): 文档 / 登记收口 + design.md

**Files:** `include/ch-cpu/AGENTS.md` · `.rddf/checks/input-port-required-registry.md` · `openspec/changes/ch-cpu-stream-native-gap-closure-2026-12/design.md`

- [ ] Step 1：`include/ch-cpu/AGENTS.md` 增「首期补充边界（非 D5）」小节；已知缺口逐条勾销（每条指向可运行判据）；**不动 KNOWN LIMITATIONS 表**
- [ ] Step 2：`.rddf/checks/input-port-required-registry.md` 增非解析小节「设计豁免（无 `rst_n` 端口）」含 `ChCpuRegfile` + 依据 + 现状测试指针；`verify_input_port_required_registry.sh`（主 + `--self-test`）绿
- [ ] Step 3：`design.md` 记录 tag 实际值域（4-bit 1..15,0）与 ADR-096 R3 公式差异 + 实现设计；无 spec delta
- [ ] Step 4：`verify_ch_cpu_no_cpu_dep.sh`（主+self-test）等护栏清单全绿
- [ ] Step 5：commit

### Task 7 (A7/A8): 全量验证 + 验收报告

**Files:** `.rddf/reviews/ch-cpu-stream-native-gap-closure-2026-12-verify.md` · `openspec/changes/ch-cpu-stream-native-gap-closure-2026-12/tasks.md`

- [ ] Step 1：全量构建（预算 token + `nice -n 10`）0 error
- [ ] Step 2：`test_ch_cpu` 全绿；官方 8 片全 rc=0 且 40 镜像 `cycles`/`retired` 与 baseline 比对；`tb_ch_riscv_mini` `RESULT: checks=N fails=0`
- [ ] Step 3：保护面零 diff（`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、`include/{chlib,core,bundle,utils}/**`、`examples/riscv-mini/tests/riscv-tests/**`）+ ADR-096/097 正文零 diff
- [ ] Step 4：护栏清单（`verify_ch_cpu_no_cpu_dep` 主+self-test、`verify_examples_ch_cpu_emit`、`verify_header_self_contained`、`verify_rst_n_wiring`、`verify_input_port_required_registry` 主+self-test、`verify_port_naming`、`verify_test_counts`、`verify_openspec_delta`、`verify_docs_links`、`verify_interconnect_field_contracts`、`verify_interconnect_protocol_isolation`）全绿；`verify_test_counts.sh` 锚点不变
- [ ] Step 5：验收报告落 `.rddf/reviews/` + 遗留清扫复核 + 归档准备
