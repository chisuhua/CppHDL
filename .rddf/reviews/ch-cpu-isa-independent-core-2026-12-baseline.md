# Baseline — ch-cpu-isa-independent-core-2026-12（批 1 前拍数基线）

- 日期: 2026-12-20
- 基线 commit: ddf2aea1369002eb58fc5444c474b6f36f169fb8（批 1 代码改动前 HEAD）
- 运行环境: 本机 Linux（exp 单线程解释器；官方 8 片并行 4 路，nice -n 10）
- 说明: 本文件记录批 1 实施前的拍数/退休基线（V4 证据），代码重构后逐镜像比对 `cycles`/`retired` 相等。

## 汇总（既有判据，批 1 前）
- `./build/tests/test_ch_cpu`：All tests passed (1130 assertions in 24 test cases)
- `./build/examples/ch-riscv-mini/tb_ch_riscv_mini`：`RESULT: checks=16 fails=0`
- 官方 riscv-tests 8 片：40 镜像全部 tohost==1 PASS（g1–g8 rc=0）

## 官方镜像基线（`./build/tests/test_ch_cpu_official_g<N> -s` 的 `INFO`）

| group | test | cycles | retired | tohost |
|---|---|---:|---:|---:|
| g1 | `rv32ui-p-jal` | 317 | 50 | 1 |
| g1 | `rv32ui-p-ld_st` | 6161 | 958 | 1 |
| g1 | `rv32ui-p-lhu` | 1669 | 273 | 1 |
| g1 | `rv32ui-p-slti` | 1417 | 232 | 1 |
| g1 | `负向对照（tohost FAIL 值如实读到）` | 23 | 2 | 3 |
| g2 | `rv32ui-p-andi` | 1183 | 193 | 1 |
| g2 | `rv32ui-p-lh` | 1615 | 264 | 1 |
| g2 | `rv32ui-p-lw` | 1699 | 278 | 1 |
| g2 | `rv32ui-p-sub` | 2755 | 452 | 1 |
| g2 | `rv32ui-p-sw` | 3115 | 509 | 1 |
| g3 | `rv32ui-p-bne` | 1785 | 286 | 1 |
| g3 | `rv32ui-p-lb` | 1519 | 248 | 1 |
| g3 | `rv32ui-p-sb` | 2756 | 449 | 1 |
| g3 | `rv32ui-p-sltiu` | 1417 | 232 | 1 |
| g3 | `rv32ui-p-sra` | 3085 | 507 | 1 |
| g4 | `rv32ui-p-beq` | 1781 | 286 | 1 |
| g4 | `rv32ui-p-sh` | 3074 | 502 | 1 |
| g4 | `rv32ui-p-sltu` | 2767 | 454 | 1 |
| g4 | `rv32ui-p-srai` | 1531 | 251 | 1 |
| g4 | `rv32ui-p-xori` | 1237 | 202 | 1 |
| g5 | `rv32ui-p-addi` | 1447 | 237 | 1 |
| g5 | `rv32ui-p-bltu` | 1931 | 311 | 1 |
| g5 | `rv32ui-p-jalr` | 697 | 110 | 1 |
| g5 | `rv32ui-p-slt` | 2767 | 454 | 1 |
| g5 | `rv32ui-p-srl` | 3049 | 501 | 1 |
| g6 | `rv32ui-p-add` | 2803 | 460 | 1 |
| g6 | `rv32ui-p-auipc` | 341 | 54 | 1 |
| g6 | `rv32ui-p-bgeu` | 2057 | 329 | 1 |
| g6 | `rv32ui-p-sll` | 2971 | 488 | 1 |
| g6 | `rv32ui-p-slli` | 1441 | 236 | 1 |
| g7 | `rv32ui-p-bge` | 1907 | 304 | 1 |
| g7 | `rv32ui-p-lui` | 373 | 60 | 1 |
| g7 | `rv32ui-p-or` | 2941 | 483 | 1 |
| g7 | `rv32ui-p-simple` | 227 | 36 | 1 |
| g7 | `rv32ui-p-srli` | 1495 | 245 | 1 |
| g7 | `rv32ui-p-st_ld` | 2882 | 478 | 1 |
| g8 | `rv32ui-p-and` | 2923 | 480 | 1 |
| g8 | `rv32ui-p-blt` | 1781 | 286 | 1 |
| g8 | `rv32ui-p-lbu` | 1519 | 248 | 1 |
| g8 | `rv32ui-p-ori` | 1225 | 200 | 1 |
| g8 | `rv32ui-p-xor` | 2935 | 482 | 1 |

## 重构后比对（批 1/2 后，2026-12-20）

- `./build/tests/test_ch_cpu`：All tests passed (1130 assertions in 24 test cases) —— 与基线一致
- `./build/examples/ch-riscv-mini/tb_ch_riscv_mini`：`RESULT: checks=16 fails=0` —— 与基线一致
- 官方 riscv-tests 8 片：40 镜像 + g1 负向对照共 41 条 `cycles`/`retired` 记录逐值相等（diffs=0），
  各片 rc=0；断言计数与基线一致（g1 = 10 assertions/5 cases，g7 = 12/6，其余 10/5）。
- 结论：重构后行为与拍数零漂移（V4 证据）。
