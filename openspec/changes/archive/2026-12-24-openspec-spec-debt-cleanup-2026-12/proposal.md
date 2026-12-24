# openspec-spec-debt-cleanup-2026-12

> **载体型 change**：主 spec 规范债清理（`.rddf/checks/openspec-spec-debt.tsv` 的 open `kind=debt` 行 · 18 条）
> **依据**：`docs/developer_guide/openspec-specs-guide.md`（主 spec 经 change delta → archive 合并）

## Why

`.rddf/checks/openspec-spec-debt.tsv` 登记 19 条 `kind=debt` 规范债（1 条已 closed），其中 18 条 open —— 主 spec 的 Requirement 文本与现行实现 / 事实相反或过期（如 3 步时钟 vs 实现 2 步、`popen` 直调 vs 共享 helper、二级 CMakeLists 计数过期、VCD 每拍自动 dump 未实现、`num_srcs() > 0` 方向危险的括号等）。这些债此前按「下一个触碰该 capability 的 change 顺带修」登记；本 change 一次性清理 open 的 Requirement 级债。

## What Changes

- `verilator-backend-e2e`：D01（5 符号 → 7）· D02（`verilator --cc --build` → 两阶段编译）· D03（缓存产物 `libVtop.so`）· D04（VCD 改写为「显式 `dump_vcd` 调用」）· D05（ChipForge 跨仓引用 → 本仓 `tests/test_verilator_complex_e2e.cpp`）· D06（3 步时钟 → 2 步时钟，REMOVED 旧标题 + ADDED 新 Requirement）
- `verilator-e2e-coverage`：D07（`popen` → 共享 helper `ch_test::lint_verilog`）· D11（`examples/axi4/axi4_full_example.cpp` → `tests/test_axi4_full_burst.cpp`）· D08 / D09 / D10（删除「误导命名改名」与「8 阶段 tasks.md」两条一次性/过程日志 Requirement）
- `verilator-error-flow`：D12（删掉指向归档 change `design.md` 的不可复验 Scenario）· D13（对齐实现：3 个变体标 ADR 风险 + 5 个标 `no-ADR`）
- `verilator-hier-input`：D14（删「等价 `num_srcs() > 0`」错误括号 + 去掉过期函数位置，改描述行为）
- `jit-llvm-compat-tests`：D15（删 `git diff --stat HEAD~1 HEAD` 一次性 commit 快照 Scenario）
- `build-cpp-standard`：D16（「25 个二级 CMakeLists」派生计数 → 继承判据）· D18（6 个硬编码文档路径 → 四类载体）
- `verilator-reg-init`：D19（告警文案对齐实现：`init_node is not type_lit`）

## Out of Scope

- 不改代码行为 / 公开 API（仅 `include` / `src` 两处注释的 O1 / O2 在另一提交里按 obs 登记处理）
- `kind=obs` 的 O3（VCD 每拍自动 dump 实现缺口 —— 需用户裁决）· O4（rv32i-privilege 改名）· O6（Purpose 规范落点）· O7（docs link 护栏盲区）
- 不再触碰 `## Purpose`（不在本 change 的 delta 通道内）

## 验证

- [ ] `bash scripts/verify_openspec_delta.sh openspec-spec-debt-cleanup-2026-12` 全绿
- [ ] 归档后 `openspec validate --specs` exit 0 · `bash scripts/verify_openspec_purpose.sh` exit 0
- [ ] `.rddf/checks/openspec-spec-debt.tsv` 对应 18 行改 `status=closed`

## 用户可见变更

- **无公开 API / 行为变更**：仅同步 `openspec/specs/**` 主 spec 文本使其与现行实现一致
  （`verilator-backend-e2e` · `verilator-e2e-coverage` · `verilator-error-flow` ·
  `verilator-hier-input` · `jit-llvm-compat-tests` · `build-cpp-standard` · `verilator-reg-init`）。

## Acceptance

- [ ] **AC1**：`verify_openspec_delta.sh` R1–R4 全绿（delta 无 change 名 / 无占位符路径 / MODIFIED 标题逐字一致 / tasks bash 块可达）。
- [ ] **AC2**：7 个 capability 的 delta 合并后 `openspec validate --specs` 65 passed / 0 failed；
  `verify_openspec_purpose.sh` 绿（0 placeholder）。
- [ ] **AC3**：`.rddf/checks/openspec-spec-debt.tsv` 的 18 条 open `kind=debt` 行全部 `status=closed`
  （`obs` 行不动）；`verify_openspec_purpose.sh` 仍绿。
