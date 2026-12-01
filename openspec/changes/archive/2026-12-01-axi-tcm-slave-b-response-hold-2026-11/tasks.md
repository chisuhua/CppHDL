# Tasks: `TcmAxiSlave` 的写响应保持（D-4′ 硬前置）

> **BASELINE** = `46728a7`（change 创建时的真实父提交：批准 C-B1′）
> **禁令（越界即返工）**：不改 `d_cache_sync.h` / 不改 `axi_dma.h` / 不加 `rst_n` / 不加 ID 路由与 burst 校验 /
> 不重基线 mini 线 golden / 不动读侧 `r_pending`。

## 1. T1 —— 代码修复（2 处）

- [x] T1.1 `tcm_axi_slave.h` 新增 `b_valid` 寄存器（置位 = 末拍 W 被接受；清除 = `b_valid & bready`；**置 1 优先**）
- [x] T1.2 `aw_ready` 增加 `!b_valid` 门控（写方向单 outstanding 跨 B）
- [x] T1.3 `bvalid <<= b_valid`（不再是组合脉冲）

## 2. T2 —— 测试（AC1–AC5）

- [x] T2.1 测试 DUT wrapper 补 `b_id` / `b_resp` 探针端口（**仅测试文件**）
- [x] T2.2 新增双后端用例：保持 K 拍（K=2）+ `aw_ready==0` + `bid`/`bresp` 稳定 + 握手计数 + DMA 形态
- [x] T2.3 `./build/tests/test_tcm_axi_slave` 绿（**44 断言 / 4 test case**）

## 3. T3 —— 判别力（AC9）

- [x] T3.1 M-a：恢复组合写法 ⇒ **红**（2 case failed）⇒ 还原
- [x] T3.2 M-b：去掉 `!b_valid` 门控 ⇒ **红**（2 case failed）⇒ 还原
- [x] T3.3 还原后重建 ⇒ **全绿（44 断言）**；两条变异均先确认可编译（0 error）

## 4. T4 —— spec delta（AC6）

- [x] T4.1 `specs/axi4-full-slave-burst/spec.md` 写 **ADDED ×1**（`TcmAxiSlave` 适用对象扩展 + 3 Scenario）
- [x] T4.2 `bash scripts/verify_openspec_delta.sh` ⇒ 4 条全绿
- [x] T4.3 `openspec validate --specs`（**非 strict**）不新增红项

## 5. T5 —— 护栏（AC10）

- [x] T5.1 新增 `scripts/verify_tcm_axi_slave_bvalid.sh`（判据 + 反向判据 + `--self-test`）
- [x] T5.2 `.rddf/checks/guard-reachability.md` 由 `--render` 重生成（禁手改）
- [x] T5.3 `.github/workflows/ci.yml` 加 step（**无条件执行**，与 `guard-reachability.md` 双向 1:1）

## 6. T6 —— 文档与锚点（AC7）

- [x] T6.1 `include/axi4/AGENTS.md` 的 STRUCTURE / KEY FILES 补 `tcm_axi_slave.h`
- [x] T6.2 `.rddf/checks/public-api-surface.md` 的「行为变更」节加一行（引 `ADR-084`）
- [x] T6.3 `docs/CHANGELOG.md` 一行
- [x] T6.4 `CTEST_TOTAL` 不变；`DUAL_BACKEND_PARITY_PAIRS` **+1** ⇒ 根 `AGENTS.md` 同步

## 7. T7 —— mini 线 / 产物级回归（AC8）

- [x] T7.1 `ctest -R test_rv32i_soc_dual_parity`（`store_cycles == 5u` 金丝雀）
- [x] T7.2 `build/examples/riscv-mini/tb_rv32i_soc`（24 条手推判据）
- [x] T7.3 `bash scripts/rv32i_rtl_sim_env.sh`（产物级）
- [x] T7.4 `scripts/verify_rv32i_official_rtl.sh`

## 8. T8 —— 收口

- [x] T8.1 好消息/坏消息如实登记：mini 线 store 拍位是否漂移（AC11②）
- [x] T8.2 `TcmAxiSlave` 无 `rst_n` 的边界登记为 C-B3 缺口（AC11①）
- [x] T9.1 **验收**（verifier）· 报告落 `.rddf/reviews/axi-tcm-slave-b-response-hold-2026-11-verify.md`
      ⇒ ⇒ **PASS（AC1–AC11 全过 · 轮次 1/3）**（AC8 的四条 mini 线/产物级判据全绿；AC9 变异由 verifier 独立复现）
- [x] T9.2 **归档** + `rddf archive-sync`
      ⇒ ⇒ **已完成**（2026-12-01）：归档为 `openspec/changes/archive/2026-12-01-axi-tcm-slave-b-response-hold-2026-11`；
      delta **合并进主 spec** `axi4-full-slave-burst`（**+1 requirement** ·「`TcmAxiSlave` MUST 遵守同一相位分离与响应保持形态」）
