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

- [x] T1.1 `include/axi4/tcm_axi_port_mux.h`（类 `TcmAxiPortMux` · 两主一从 · m0 只读 / m1 五通道）
      · 状态寄存器 4 个（`busy` / `holder` / `wr_mode` / `last_m1`）· 全部带 `rst_n` 复位 pattern
      · `last_m1` 复位初值 = **true**（= 「上次是 m1」）⇒ **首笔优先 fetch**（取指延迟敏感）
- [x] T1.2 grant 五条约束（`design.md` §2.2）全部落地：
      ① 持到完成握手（读 = `r_valid & r_ready & r_last`；写 = `bvalid & bready`）·
      ② 未授予侧**双向** mask（`valid` 不外泄 + `ready` 不回送）·
      ③ `rst_n` 低有效 · 时钟沿生效 · 复位最外层（不被 start/done 压过）·
      ④ 每 burst 轮转（`last_m1` 指针在完成拍更新 ⇒ 下一笔给另一侧）·
      ⑤ 停摆上界 = 1 burst（推导见 `design.md` §2.4）
      ⚠️ 另加**两条实现侧收敛**（地址通道仅空闲时接 / 同拍 AW+AR 写优先）⇒ 登记在 `design.md` §2.5
- [x] T1.3 `tests/test_tcm_axi_port_mux.cpp`（**4 个 dual pair / 8 用例 / 88 断言** · P1–P4 · 期望值全手推）
      · P1 两侧同请求只放一个 + 完成后轮转 · P2 未授予侧 valid/ready 双向 mask
      · P3 写 grant 持到 B 握手 · P4 在途复位清零 grant/写模式
      ⚠️ 读端口 MUST 用 `sim.eval_combinational()`（**禁** `sim.eval()`：后者会翻转时钟
      ⇒ 时钟为 0 时翻到 1 ⇒ 走 `eval_sequential()` ⇒ 组合转发不求值 ⇒ 读到全 0）
- [x] T1.4 两条变异均有判别力（先确认编译 0 error → 跑判据 → 还原 → **重建** → 复绿）：
      · **M1**（`wr_done` 从 `s_b_valid & s_b_ready` 改成 `s_w_valid & s_w_last`）⇒ **2 用例红**
        （P3 的 `m1_b_valid == 1` 断言：grant 在 W 末拍就被释放 ⇒ B 通道不再被授予）
      · **M2**（去掉 `m0_ar_ready` / `m1_ar_ready` 上的 `g0` / `g1` 反向 mask）⇒ **4 用例红**
        （P1/P2 各两后端：`m1_ar_ready == 0` 实得 1 ⇒ 幻影握手）
      ⇒ ⇒ **无无效变异**
- [x] T1.5 登记两处：`input-port-required-registry.md`（`TcmAxiPortMux` / `rst_n` / 判别性用例
      = `tests/test_tcm_axi_port_mux.cpp`）· `public-api-surface.md`（`axi4::TcmAxiPortMux`）
      ⚠️ 顺带修**存量红**：`AxiLiteCrossbar`（`include/axi4/axi_lite_crossbar.h:84` 声明了 `rst_n`
      却**未登记** ⇒ `verify_input_port_required_registry` 的 R2 在 **HEAD 上就是红的** ⇒
      本批补一行登记（判别性用例 = `tests/test_axi_lite_crossbar.cpp`，实测该文件**实例化**该组件
      且**驱动** `rst_n` ⇒ 非编造指针）⇒ 登记面恢复全绿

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
