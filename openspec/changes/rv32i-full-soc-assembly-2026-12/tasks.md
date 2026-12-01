# Tasks: RV32I full 线 SoC 装配（b2 · C-B3）

> **BASELINE** = `866aac7`（change 创建时的真实父提交：C-B2 归档 + 回填）
> **禁令（越界即返工）**：不做 DMA 真实接入（C-B4）/ 不做 full 互连（C-B5）/ 不改 `include/cpu/**` 共享件 /
> 不改 mini 的核与 SoC 顶层 / 不加 watchdog（ADR-084 §7 的已登记边界）。
> **顺序**（`design.md` §8）：C1 mux → C2 核装配 → C3 SoC + 构建 → C4 per-line 护栏 → C5 产物面 → C6 收口。

## 0. 基线

```
BASELINE = 866aac7e  # C-B2 归档提交（父）
```

- AC1（mini 零回归）/ AC5（per-line）的 `git diff` 一律以本 `BASELINE` 为参照，**不随 HEAD 漂移**。

## 1. C1 —— `TcmAxiPortMux`（AC1 / AC7）

- [ ] T1.1 `include/axi4/tcm_axi_port_mux.h`（类 `TcmAxiPortMux` · 两主一从 · m0 只读 / m1 五通道）
- [ ] T1.2 grant 五条约束（`design.md` §2.2）：持到完成握手 / 双向 mask / `rst_n` / 每 burst 轮转 / 停摆 ≤ 1 burst
- [ ] T1.3 `tests/test_tcm_axi_port_mux.cpp`（P1–P4 四个 dual pair · 期望值手推）
- [ ] T1.4 变异 M1（用 `w_last` 当完成条件）⇒ 必红 · M2（只 mask 正向）⇒ 必红；还原后重建复绿
- [ ] T1.5 登记：`input-port-required-registry.md`（`rst_n`）· `public-api-surface.md`（新增符号）

## 2. C2 —— 核装配（AC2）

- [ ] T2.1 `examples/riscv-full/src/rv32i_full_core_top.h`（`Rv32iFullCoreTop`）
- [ ] T2.2 取指：`ICacheSync` 的 11 根读通道 → mux m0；`icache.req` 由「本拍有取指请求」驱动（**不是恒 1**）
- [ ] T2.3 I 侧：mux 共享侧 → `TcmAxiSlave`(I) → `InstrTCM`；`rst_n` 同源
- [ ] T2.4 D 侧：`DCacheSync → TcmAxiSlave → DataTCM`（与 mini 逐字同型）
- [ ] T2.5 DMA 侧 5 通道**引出为核端口**并 tie 成无请求（C-B4 接入）
- [ ] T2.6 最小 smoke（核可构建 + 取指可跑几条指令）

## 3. C3 —— SoC 顶层 + 构建面（AC3 / AC4）

- [ ] T3.1 `examples/riscv-full-soc/src/rv32i_full_soc_top.h` 接核 + `kFullSocTopPorts`
- [ ] T3.2 `examples/riscv-full/CMakeLists.txt`（`tb_rv32i_full`）+ `examples/CMakeLists.txt` 增子目录
- [ ] T3.3 `verify_product_lines` C3 覆盖完备性（新 target 归 `riscv-full`）

## 4. C4 —— per-line 护栏参数化（AC5）

- [ ] T4.1 `verify_no_duplicate_rv32i_headers.sh` 按 marker 分组（同线内同名才红）
- [ ] T4.2 `verify_riscv_soc_core_ports.sh --line` + per-line 端口表
- [ ] T4.3 反向判据保留：新线未登记 marker ⇒ C1 仍红
- [ ] T4.4 登记：`guard-reachability.md` + `ci.yml` + `product_line_scope.tsv`

## 5. C5 —— 产物面（AC6）

- [ ] T5.1 full 线 `--emit-rtl`（扁平 + 层次化）+ 独立 Verilog TB
- [ ] T5.2 `examples-rtl-sim-targets.tsv` / `exclusions.tsv` 登记
- [ ] T5.3 锚点重算（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`）
- [ ] T5.4 `examples-rtl-expectations.md` 的 full 线小节

## 6. C6 —— 回归 + 收口（AC8 / AC9）

```bash
cmake --build build -j"$(nproc)"
cd build && ctest -LE perf
```

- [ ] T6.1 全量 `ctest -LE perf` 绿
- [ ] T6.2 mini 零回归四条（`tb_rv32i_soc` / `rv32i_rtl_sim_env.sh` / `verify_rv32i_official_rtl.sh` / `verify_full_fetch_isolation.sh`）
- [ ] T6.3 与 mux 串行性相关的探针与变异结论落 `design.md` §6
- [ ] T6.4 验收（verifier · 本地验收或 `rdd-verifier`）→ 报告落 `.rddf/reviews/rv32i-full-soc-assembly-2026-12-verify.md`
- [ ] T6.5 `openspec archive` + `rddf archive-sync` + 回填（roadmap C-B3 → 已归档 · improvement b2 终态）
