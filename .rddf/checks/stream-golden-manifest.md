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
| 传递依赖锚点 | `include/cpu/riscv/rv32i_mem_map.h` 基线 `sha256:d1e02078dd4b62c0…`（HEAD `2e87d358bb3bb8ce…` = 2026-12-10 **注释 dated 限定** 4 行 · **数值行零变动**）· `examples/riscv-full-soc/tests/full_soc_program.h` `sha256:452cb24e31e74cf7…`（基线 == HEAD · legacy 侧只增不改） |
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
| P0 基础程序（`full_soc_program.h` 12 字） | `452cb24e31e74cf7` | store_count / writeback_count | **精确** = `2 / 9`（手推：字 3/11 store；写回 = rd≠x0 的 0/1/2/4/5/7/8/9/10） | 终值 + 连续 5 拍稳定 | `kCycles=300`（余量 >4× 尾段基准 240） | **M3a**（期望改错 ⇒ 红）· **M5**（W 面破坏 ⇒ wb 8） |
| P1 DRAM 程序（既有语料 · 经 L2） | `989adfc6e67162a5`（`full_soc_dram_store_program.h` · 8 字） | store_count / writeback_count | **精确** = `1 / 5`（手推：字 3 store；写回 = 字 0/1/2/4/6 · 失败路 4） | 终值 + 连续稳定 | **800 拍**（legacy 基准 500 + 余量） | **M5**（W 面破坏 ⇒ wb 4 = 语料自带失败值 ✓） |
| P2 末 store 读回哨兵（新增 · corpus-addition） | `a9e4c4d62f0d9110`（`stream_corpus.h` · P2/P3 共用头） | 写回计数（= 末 store 读回命中侧）+ m0 腿监视（I6 首选） | **精确** = `store 2 / wb 11`（期望值 = 语料常量 · 单一真相） | 同上 | 300 拍（`e2e::kCycles`） | **M5**（wb 10 = 语料自带失败值 ✓）· **M3a**（期望改错 ⇒ 红） |
| P3 边界集（I5 · 新增） | `a9e4c4d62f0d9110`（同上头） | store/writeback + **段末字/段外首字 DECERR 形态** + 活性（x5/x8 跨两处 DECERR 续增） | **精确** = `store 2 / wb 8` + DECERR 形态 | 同上 | 300 拍 | **M3b**（段外首字 ↔ 段末字对调 ⇒ 红） |
| P4 trap 三元组（A3 · 新增 · 仅 stream 侧） | `trap` 程序 4 字（`test_stream_full_trap.cpp` 内联 · 期望逐字写死在测试头注释） | `dbg_illegal_reason` / `mcause_value` / `mepc_value` + **核 I 侧 AR 上升沿计数** | **精确** = `2 / 2 / 0xF000_0000`（稳态陷阱环） | 陷阱触发 + 跨窗口 AR 增长 | 700 拍（手推下界 ~60） | **M8**（错 CSR ⇒ mtvec 未写 ⇒ 红） |
| DMA boot J6（change `stream-dma-boot-program-diff-2026-12` · 创建 2026-12-14 / 归档 2026-12-15 · 补录 2026-12-16） | 共享头 `examples/riscv-full-soc/tests/dma_boot_program.h`（`riscv_full_soc::dma_boot` · legacy 原语抽头 · 两线同一符号） | `store_count` / `writeback_count` / `load_clean` / `monotonic` / `tail` 稳定 + 条件控制流（match / mismatch 两变体） | **精确**：`stores` match **5** / mismatch **4**（每条腿两变体差恒 **1**）· `wbs ≥ 9`（手推下界 `kMinWritebacksBranch`）· 两线逐值相等 | 尾段稳定（`tail_*`）· `load_clean` 全真 | `kBootCycles=700`（手推上界 · `kBootLenBytes=20`） | 程序侧变异（J6：比较值 / BNE imm / `src_init` 位置）见 `test_stream_full_diff.cpp:239` 与归档 tasks |

⚠️ 空语料守卫（I7）：每程序 MUST ≥1 非零观测量 + 全局负对照 M5；「差分成立」不得在空集上空洞真。

## 4. 回滚清单（A11 输入）

删除即回滚（legacy 零依赖 stream 资产）：
`examples/stream-full-soc/` · `examples/stream-riscv-mini/` · `include/axi4/stream_interconnect_full.h` ·
`scripts/verify_stream_ic_compile_guards.sh` + ci.yml 两 leg + 台账行 · tsv 新行 · 期望表新节 ·
两线 `.rddf-line.yaml::members` 新行 · `product-lines.md` 重生成 · AGENTS 锚点回退 ·
`example-only-headers.tsv`（full 行删除；lite 行**恢复**——lite.h 的库侧消费者随 full.h 消失而消失）。
`EngineMS::kM/kS` **保留**（零行为 + 潜在消费者），如需删除走 public-api-surface 移除登记。

**接线层（编译/守卫面 · 2026-12-11 A11 实测补 · 缺任一条即回滚后留红）**：

| 面 | 回滚动作 | 不做的后果 |
|---|---|---|
| `tests/test_full_adapter_fields.cpp` + `tests/CMakeLists.txt` 的 `add_catch_test` 行 | **删除文件 + 删行** | `tests/` 编译断（该文件 include `stream_interconnect_full.h`）|
| `examples/CMakeLists.txt`：`add_subdirectory(stream-full-soc)` · `add_subdirectory(stream-riscv-mini)` · `CH_TRACKED_EXAMPLE_TARGETS` 里的 `tb_stream_full_soc` | 删 3 行 | configure 断 / `all-examples` 引用不存在 target ⇒ **generate 阶段报错** |
| `.rddf/checks/examples-rtl-sim-targets.tsv`：stream 两行注册（kind=target / kind=hier）+ 锚点 `REGISTERED_TARGETS: 17→16` + `REGISTERED_HIER: 3→2` | 删 2 行 + 回退 2 锚点 | `verify_examples_rtl_sim` ②「TB 缺失」+ ⓪ 桶守恒双红 |
| `.rddf/checks/runtime-budget-registry.tsv` 的 `test_stream_full_diff` 行 | 删行 | C3 预算回落默认 300 s（该 target 已不存在 ⇒ 无害，但清单须与资产同进退）|

> ⚠️ 本表是 **A11 模拟实测**补的（2026-12-11 · 验收轮 3 §11.2）—— 原清单按字面执行会在回滚态留
> **编译断 + 5 处守卫红** ⇒ ⇒ 「按清单删除即可回滚」这个前提**原先不成立**，现补齐。

## 5. 登记日志

- 2026-12-10 初版（b2 批）：§1 基线 + §2 差异四条 + §3 P0 行（其余 *b4 登记* 占位如实可见，**非**完成态）。
- 2026-12-10 订正（验收轮 1 · G4）：**哈希换位修正** —— 初版把 mem_map 的基线哈希 `d1e02078…` 误登到 `full_soc_program.h` 槽，并把 program.h 的 `452cb24e…` 误登到 mem_map 槽 + P0 固件哈希列 ⇒ ⇒ 两者互换已按 `sha256sum` + `git show 60e00a6e:<f>` 实测对调（**纯订正 · 不改判据口径**）。

## 6. 差分 golden 的**定性**与演化纪律（2026-12-10 · oracle 咨询后登记）

> **定性**：本文件的差分期望 = **当前实现行为的快照（characterization）**，**不是**产品规范。
> ⇒ 两线相等只证明「同构」，**不**证明「正确」（仓内既有铁律：双后端一致 ≠ 正确性证据）。
> ⇒ 每条判据 MUST 同时具备：**绝对**（各自 == 手推值）+ **相对**（两线相等）+ **机制**
> （落点/拍数/错误形态的产物级证据）。

**演化纪律（单线修复时 MUST 遵守）**：

1. **契约与手推期望先行** ⇒ ⇒ 再修实现 ⇒ ⇒ 再更新绝对期望 ⇒ ⇒ 最后恢复差分相等；
2. 单线先修时，**旧差分判据 MUST 转红**（这是**期望**，不是事故）⇒ 过渡期拆成
   「各线绝对断言 + 显式 Δ 登记」，另一线收敛后恢复 `legacy == stream`；
3. ⛔ **禁止**为保绿而把期望钉死在当前实现行为上（⇒ 那会把潜在缺陷固化成契约）；
4. 期望值一律取**语料自带常量**（单一真相）⇒ I7 负对照的投毒点唯一（M3a）。

> ⚠️ **已知边界（诚实登记 · 非缺陷）**：
> ① **「m1 腿 AR 计数续增」按「跨陷阱跃迁增长」实现** —— I-L1 **不检查 rresp** ⇒ ERR 填的 line
>    **仍被缓存** ⇒ 稳态后同址取指命中缓存 ⇒ AR 计数**不会无限增长**（详见
>    `test_stream_full_trap.cpp` 头注释）。
> ② **A5 原文的投毒形态「删登记行 ⇒ R2+R1 必红」在本仓不可满足** —— R2 的反向扫描根
>    **只含 `include/`** ⇒ examples 侧组件（如 `StreamFullIc`）不在其扫描面 ⇒ 删行不被察觉
>    （M6b 如实登记为**无效变异**）⇒ ⇒ 实际采用**有判别力的等效形态**：改名判别性用例 ⇒ R3 红（M6 ✓）。

## 7. IP 级第二形态 `StreamFullCoreTop`（ADR-090 · 2026-12-15 · 独立小节）

> **2026-12-16 登记**：§3 的 DMA boot 行已由「未执行（显式缓办 · b6.5）」补录为 J6 已执行态 ——
> 依据 = change `stream-dma-boot-program-diff-2026-12`（创建 2026-12-14 / 归档 2026-12-15）交付
> `test_stream_full_diff.cpp` J6（共享头 `riscv_full_soc::dma_boot` · match/mismatch 两变体 ·
> `kBootLenBytes=20` · `kBootCycles=700`）；legacy 既有文件 `full_soc_program.h` 未动，抽头仅改
> `test_dma_boot.cpp` 的内联定义（抽到 `dma_boot_program.h` 后改为 include · 断言/期望逐字不变 ·
> 已由该 change 的 negative control 覆盖）；`full_soc_program.h` 未动。
> ⚠️ 本节不修改 §1 基线 / §2 差分项。

> ⚠️ **独立小节（不插入 §2/§3 差分判定输入）**：本形态**没有独立可跑孪生** ⇒
> ADR-088 D5 的 legacy golden 差分对**本形态不适用**（无差分对象）⇒ 交付判据改由
> **手推期望 + 变异自证**承接（ADR-090 · `stream-bus-product-line` MODIFIED 条）。

| 字段 | 值 |
|---|---|
| 形态 | IP 级第二形态 `StreamFullCoreTop`（`examples/stream-full-core/`）· 根端口 69（自有 67 = 23 in + 44 out） |
| 决策权威 | `docs/adr/ADR-090-stream-full-core-ip-form.md`（Accepted）· 主题文档 §9 |
| 窗表（本形态 · 与 SoC 级 4 窗故意不同） | 2 窗 `{kItcm→s0, kDtcm→s1}`；`kDram`/`kReserved`/其它非 MMIO 段 ⇒ 引擎 ERR ⇒ DECERR；MMIO 地址经 wrapper 腿直驱同走 ERR ⇒ DECERR（程序级 MMIO 经核 pre-cache 直送 `axil_*` 根口 · 不进引擎） |
| 判据载体 | `examples/stream-full-core/tests/test_stream_full_core.cpp`（唯一 Catch2 源 · S1 + T1–T10 · A1–A4；T10 = DMA 跨 TCM 窗边界 burst 用例 2026-12-16 补）· `tb_stream_full_core`（C++ 默认 12 判据）· `tb_stream_full_core.sv`（手写独立 TB · 17 判据 · 两形态共用） |
| 期望源 | `.rddf/checks/examples-rtl-expectations.md#stream-full-core-rv32i-core`（手推端口表 69 + 程序编码 + 判据） |
| 变异自证（A6 · 10 条 · 逐条记录改行/编译确认/转红判据/还原重建/复绿） | 见 `openspec/changes/stream-full-core-ip-form-2026-12/design.md` §变异自证 |
| 与 legacy 差分的关系 | **不适用**（无孪生）· 不更新 §1 基线 / §2 差异 / §3 观测矩阵 |
