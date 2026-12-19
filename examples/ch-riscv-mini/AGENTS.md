# examples/ch-riscv-mini — ch-cpu stream-native 最小示例（ADR-096 D6）

- 设计头：`ch_riscv_mini_top.h`（直接在示例目录，**无 `src/`**；无 `main`）
  - 顶层 = `ChCpuCore` + 每腿 `ChCpuAdapter`（I / D 两腿平铺标量端口 + `rst_n` + 观测口）
  - 平坦 RAM slave 由 TB 装配（不在设计头内；ADR-096 D7 R1）
- 激励驱动：`tb_ch_riscv_mini.cpp`（main 程序；**禁止** `TEST_CASE` / `tests/` 子目录）
  - 默认模式：解释器路径 + 手推断言（退休指令数不变量 + store 事件序列 + 终态内存读回）
    ⇒ 输出 `RESULT: checks=N fails=0`（失败非零退出）
  - `--emit-rtl --out <dir>`：RTL 发射（`rtl_emit/cli.h` 的 `strip_mode_flags` + `require_out_dir` + `run_emit_cli`）
    ⇒ 缺 `--out` 或未知参数 = exit 2（禁自动兜底）
- 登记：
  - `examples/CMakeLists.txt`（`CH_TRACKED_EXAMPLE_TARGETS`）
  - `examples/.non-product-lines`（非产品线分发形态）
  - `.rddf/checks/examples-rtl-sim-exclusions.tsv`（emit smoke 由 `verify_examples_ch_cpu_emit.sh` 承担；
    首期不跑 Verilator lint —— ADR-096 D5 L5 显式非承诺）
- 护栏：`scripts/verify_examples_ch_cpu_emit.sh`（含 `--self-test`）
- 设计边界 / 9 CSR 表 / KNOWN LIMITATIONS：`include/ch-cpu/AGENTS.md` 与 ADR-096
