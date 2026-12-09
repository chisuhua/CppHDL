# stream-bus golden manifest —— legacy full SoC 冻结基线 + 差分观测矩阵

> **载体** = ADR-088 D1（冻结的机制形态）+ D5（差分的单一真相）· change `stream-interface-hw-and-soc-2026-12` A1/A2。
> **本文件是 stream 线差分的判定输入**：verifier 只认本文件的登记态，不认「当前 HEAD 恰好一致」。
> 更新纪律：行为变更型 bugfix 或语料新增 ⇒ 先在本文件登记（类别 + 理由 + 过审记录）**再**改代码；
> **禁止**用新输出反向刷新 golden。

## 1. 基线

| 字段 | 值 |
|---|---|
| 基线 commit | `60e00a6e569a528348988e537a318f40f9206793`（T0 spike 回填 · 开工点） |
| 三面判据文件 | `examples/riscv-full-soc/src/rv32i_full_soc_top.h` `sha256:42c3073d98b65657…` · `examples/riscv-full-soc/src/full_soc_interconnect_map.h` `sha256:5eccf40563f99cd3…` · `examples/riscv-full-soc/tests/test_full_interconnect.cpp`（U6 所在 :18） |
| 传递依赖锚点 | `include/cpu/riscv/rv32i_mem_map.h` `sha256:452cb24e31e74cf7…`（数值行冻结 · 注释订正除外）· `examples/riscv-full-soc/tests/full_soc_program.h` `sha256:d1e02078dd4b62c0…`（legacy 侧只增不改） |
| 允许变更面 | ① bugfix（不改可观测行为 ⇒ 免登记；改 ⇒ 必须登记 §3）② 语料新增（类别=corpus-addition，新程序/新期望入 §3，legacy 既有文件逐字不动）③ 注释/文档订正 |
| 禁改面 | 地址语义 / 互连装配 / U6 判据 / DMA 共口 mux（ADR-084 D1=B）|

**diff 机械对象**：`git diff <基线>..HEAD -- <三面文件>`；「已登记偏差」单列比对（= §3 行），
护栏实现者**不得自选** diff 对象。

## 2. 两线故意差异（逐项登记 · 排除面不得自动扩大）

| # | 段/面 | legacy | stream | ADR 依据 | 差分处置 |
|---|---|---|---|---|---|
| Δ1 | `kReserved 0xF000_0000` | 路由 s2 · tie0 · **无响应挂死** | **不进表** ⇒ 引擎 ERR ⇒ DECERR | ADR-088 D3 | **激励层排除**（语料不访问）；stream 侧单独断言 A3 |
| Δ2 | MMIO `kDma 0x8010_6000` | 走 Lite 互联（`AxiLiteCrossbar` s6） | **进 full 引擎表** w3→s3 | ADR-088 D3 MMIO 裁定 | 行为值可比；路径不同 ⇒ A7 单列 |
| Δ3 | 其余 7 个 MMIO 段 | Lite 互联 kErr → DECERR（1 拍） | 引擎 ERR → DECERR（Lite 腿 `arlen=0` ⇒ 1 拍） | 同上 | **值同路径异** ⇒ 差分失明面；A3 边界集单列 |
| Δ4 | I/D 并发 | 全局 grant-hold 串行化 | per-slave 可并发 | ADR-088 D5 | 不用逐拍等价；观测矩阵带完成条件+超时 |

## 3. 观测矩阵（逐程序 · b4 填充执行记录）

列定义：`程序 | 固件哈希 | 观测量 | 关系 | 完成条件 | 超时上限 | 配套变异`

| 程序 | 固件哈希（sha256 前 16） | 观测量 | 关系 | 完成条件 | 超时上限 | 配套变异 |
|---|---|---|---|---|---|---|
| P0 基础程序（`full_soc_program.h` 12 字） | `d1e02078dd4b62c0` | store_count / writeback_count | **精确** = `2 / 9`（手推：字 3/11 store；写回 = rd≠x0 的 0/1/2/4/5/7/8/9/10） | 终值 + 连续 5 拍稳定 | `kCycles=300`（余量 >4× 尾段基准 240） | M5（期望改错 ⇒ 红） |
| P1 DRAM 程序（b 批语料 · 经 L2） | *b4 登记* | store_count / writeback_count / line_id(2↔3) + **总线落点证据** | 精确 + 下界（按项） | 终值 + K 拍稳定 | *b4 实测登记* | M1/M2 |
| P2 末 store 读回哨兵（新增 · corpus-addition） | *b4 登记* | 读回 == 哨兵 + m0 腿监视（I6 首选） | 精确 | 同上 | 同上 | **M1 主锚**：「删末次 store 的 W 拍 ⇒ 必红」 |
| P3 边界集（I5 · 新增） | *b4 登记* | 段末字/段外首字 DECERR 形态 | 精确 | 同上 | 同上 | M3 |
| DMA boot（full 线既有 · 时序敏感） | *b4 登记* | 轮询量 / done | **下界**（手推最小轮询量 = 段长/beat·带宽 · b4 推导登记） | done=1 + K 拍稳定 | *b4 登记* | M2 |

⚠️ 空语料守卫（I7）：每程序 MUST ≥1 非零观测量 + 全局负对照 M5；「差分成立」不得在空集上空洞真。

## 4. 回滚清单（A11 输入）

删除即回滚（legacy 零依赖 stream 资产）：
`examples/stream-full-soc/` · `examples/stream-riscv-mini/` · `include/axi4/stream_interconnect_full.h` ·
`scripts/verify_stream_ic_compile_guards.sh` + ci.yml 两 leg + 台账行 · tsv 新行 · 期望表新节 ·
两线 `.rddf-line.yaml::members` 新行 · `product-lines.md` 重生成 · AGENTS 锚点回退 ·
`example-only-headers.tsv`（full 行删除；lite 行**恢复**——lite.h 的库侧消费者随 full.h 消失而消失）。
`EngineMS::kM/kS` **保留**（零行为 + 潜在消费者），如需删除走 public-api-surface 移除登记。

## 5. 登记日志

- 2026-12-10 初版（b2 批）：§1 基线 + §2 差异四条 + §3 P0 行（其余 *b4 登记* 占位如实可见，**非**完成态）。
