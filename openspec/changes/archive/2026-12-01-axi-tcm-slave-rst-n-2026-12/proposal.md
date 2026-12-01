# Proposal: `TcmAxiSlave` 的**低有效复位**（D-4′ 的硬前置）

> **架构依据**：`docs/adr/ADR-084-d4prime-i-tcm-port-sharing.md`（**Accepted** 2026-11-30）的 **D3**
> 与 **§2.2**（「mux 的 `rst_n` MUST 与下游 slave **同窗口**复位」）
> **来源**：C-B1′ 的验收报告 §4.4 遗留缺口 + `.rddf/roadmap/soc-bus-changes-2026-11.md` §3.5
> **spec 变更**：`axi4-full-slave-burst` **ADDED ×1**（把 `TcmAxiSlave` 的复位面纳入契约）
> **性质**：**公开端口面扩展**（新增必需端口）+ 复位语义落地

## Why

`TcmAxiSlave`（`include/axi4/tcm_axi_slave.h`）**没有** `rst_n` 端口 —— 它的 9 个状态寄存器
（读侧 `r_active` / `r_pending` / `r_addr` / `r_left` / `r_id_reg`，写侧 `w_active` / `w_addr` /
`w_id_reg` / `b_valid`）只能被框架 `default_reset` 清除。

这与 ADR-084 §2.2 冲突：D-4′ 的 2:1 串行 mux 与 `TcmAxiSlave` 是**上下游**，mux 有 `rst_n`
（互连层契约要求），slave 没有 ⇒ 两者**无法在同一复位窗口复位** ⇒ 上游 mux 的在途标志被清零
而下游 slave 的 `b_valid` / `w_active` 残留（或反之）⇒ 按 ADR-084 事实 ⑧⑨ 的同一机制，装配期会撞
**永久写死锁**。ADR-084 已把「先修 slave、后做 mux」写成硬前置（顺序反了必死锁）。

## What Changes

1. `include/axi4/tcm_axi_slave.h`：新增 `ch_in<ch_bool> rst_n`（低有效，**在时钟沿生效**）；
   9 个状态寄存器的 `next` 全部改为 `select(!io().rst_n, <init>, ...)`（**复位优先**于所有其他条件）。
2. `examples/riscv-mini/src/rv32i_core_top.h`：唯一生产实例化点接线
   `dslave.io().rst_n <<= !io().ext_rst;`（`ext_rst` 高有效 ⇒ 取反）。
3. `tests/test_tcm_axi_slave.cpp`：测试 DUT wrapper 加 `rst_n` 端口 + 透传；2 个既有用例补默认驱动；
   新增 1 个双后端复位用例（写事务中途复位 + 复位释放后重新握手）。
4. `openspec/changes/axi-tcm-slave-rst-n-2026-12/specs/axi4-full-slave-burst/spec.md`：
   **ADDED ×1** Requirement（`TcmAxiSlave` 的低有效复位 + 3 Scenario）。
5. 新护栏 `scripts/verify_tcm_axi_slave_rst_n.sh`（R1 端口 / R2 复位 pattern / R3 登记表 /
   R4 全实例化点驱动 + `--self-test` 四投毒）⇒ `ci.yml` 两个 step + `guard-reachability.md` 由 `--render` 重生成。
6. 登记：`.rddf/checks/input-port-required-registry.md`（`TcmAxiSlave` / `rst_n` 行）·
   `.rddf/checks/public-api-surface.md`（新增符号章 + 行为变更章）· `include/axi4/AGENTS.md` ·
   `docs/CHANGELOG.md`。
7. 锚点：`CTEST_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `VERILATOR_E2E_TOTAL` 不变；
   `DUAL_BACKEND_PARITY_PAIRS` **310 → 311**（新增 1 个双后端用例）。

## Out of Scope

- **不做** D-4′ 的 2:1 串行 mux（那是 C-B3 本体，须在 C-B2 归档后立项）。
- **不改** `DataTCM`（无 `rst_n`，且**存储内容 MUST NOT** 因本项被清 —— 存储不是 AXI 状态）。
- **不改** `d_cache_sync.h` / `axi_dma.h` / 读侧 `r_pending` 的置位条件（已核实无需改动，见 `design.md` §5）。
- **不加** ID 路由 / burst 长度校验 / 新增数据通路。
- **不重基线** mini 线 golden：若 `store_cycles` 金丝雀漂移 ⇒ 停批交用户裁。

## 验收标准

- [ ] **AC1** `include/axi4/tcm_axi_slave.h` 暴露 `ch_in<ch_bool> rst_n`；**9 个**状态寄存器
      （`r_active`/`r_pending`/`r_addr`/`r_left`/`r_id_reg`/`w_active`/`w_addr`/`w_id_reg`/`b_valid`）
      的 `next` 全部以 `select(!io().rst_n, <init_val>, ...)` 开头（`<init_val>` 带显式位宽）。
- [ ] **AC2** 写事务中途复位（末拍 W 已收、`bready` 仍为低）⇒ 经 ≥1 时钟沿后 `bvalid` 撤销、
      `aw_ready` 恢复 1；复位释放后新 AW 能握手且 `w_ready` 拉高（双后端各 1 次）。
- [ ] **AC3** 全实例化点驱动：`rv32i_core_top.h` 的 `dslave` 与测试 wrapper 均显式接线；
      `scripts/verify_rst_n_wiring.sh` PASS（含 per-test-case 与 wrapper 透传判据）。
- [ ] **AC4** 登记齐备：`input-port-required-registry.md` 有 `TcmAxiSlave` / `rst_n` 行；
      `public-api-surface.md` 的「新增公开符号」与「行为变更」两节各 1 行。
- [ ] **AC5** 新护栏 `scripts/verify_tcm_axi_slave_rst_n.sh`：R1–R4 全绿；`--self-test` 四份投毒
      **各自必红**且基线复绿；`scripts/verify_guard_reachability.sh` PASS（登记表由 `--render` 生成，禁手改）。
- [ ] **AC6** delta 门：`scripts/verify_openspec_delta.sh`（R1–R4）绿；`openspec validate --specs`
      （**非 strict**）不新增红项。
- [ ] **AC7** 锚点：`CTEST_TOTAL` 不变（lib=284）· `DUAL_BACKEND_PARITY_TOTAL` 不变（68）·
      `DUAL_BACKEND_PARITY_PAIRS` = **311**（根 `AGENTS.md` 已同步）· `VERILATOR_E2E_TOTAL` 不变。
- [ ] **AC8** mini 线 / 产物级回归：全量重建后 `ctest -LE perf` 全绿 ·
      `ctest -R test_rv32i_soc_dual_parity`（`store_cycles == 5u` 金丝雀）·
      `build/examples/riscv-mini/tb_rv32i_soc`（`RESULT: checks=24 fails=0`）·
      `bash scripts/rv32i_rtl_sim_env.sh` · `scripts/verify_rv32i_official_rtl.sh`。
- [ ] **AC9** 变异（判别力）：① 抽掉 `b_valid` 的复位 pattern ⇒ 复位用例必红；② 新护栏四份投毒
      （删端口 / 抽 pattern / 删登记行 / 未驱动实例化点）各自必红。两条均须先确认可编译、
      还原后**重建**复绿；无效变异如实登记。
- [ ] **AC10** 诚实边界：① 复位**在时钟沿生效** ⇒ 复位拉低**当拍** `aw_ready`/`ar_ready` 仍可能为 1
      ⇒ 生产装配 MUST 保证 mux 与 slave 同窗口且窗口 ≥1 拍（C-B3 的装配义务）；
      ② 本批**不做** mux；③ `DataTCM` 的存储内容不因 `rst_n` 被清；
      ④ 读侧 `r_pending` 的置位条件已是 `r_active & !r_pending`（`tcm_rd_valid` 局部变量）⇒
      复位打断读事务**不会**留下跨复位残留（`design.md` §5 已核实）。

## 用户可见变更

**破坏性（端口面）**：`axi4::TcmAxiSlave` 新增 **必需** 端口 `ch_in<ch_bool> rst_n`。
**未接线 = 永久复位**（读出 0 ⇒ AXI 侧状态钉在初值 ⇒ 读不出、写不进）—— **零编译错误的静默破坏**。
迁移 = 每个实例化点加一行 `xxx.io().rst_n <<= <低有效复位源>;`（仓内已有 1 处生产点 + 1 处测试 wrapper）。
**行为（复位面）**：AXI 侧状态从「只能被框架 `default_reset` 清除」扩展为「可由上层显式驱动」，
以满足 ADR-084 §2.2 的**同窗口复位**要求。非复位期的行为**逐拍不变**（复位优先分支在 `rst_n=1` 时恒等价于原表达式）。
