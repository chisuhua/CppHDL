# P4 输入：stream SoC 收口现状 + legacy 替换前置条件（2026-12-15）

> **性质**：这是 **builder 侧的证据汇总 / 决策输入**，**不是**决策，也不是 roadmap 写入。
> P4 的正式「替换前置条件清单」由 **planner** 起草、**architect / 用户**裁定（ADR-088 D2：本线是
> **并行轨**，非就地替换）。本文件只把「已经拿到的证据」与「仍缺的决策」分开列清，避免重复论证。

## 1. P4 出口判据的当前态

| 出口判据 | 状态 | 证据 |
|---|---|---|
| stream SoC **两形态全绿** | ✅ | `verify_hierarchical_rtl.sh` R8′ 4 单元 PASS（stream full 9 根 / stream mini 53 根端口表 == 手推）· `verify_examples_rtl_sim.sh` PASS（24 项）· 两形态 `RESULT: checks=8 fails=0` |
| 顶层端口面 / 行为面判据 | ✅ | SoC 根 9 端口（与 legacy 同集）· `test_stream_full_diff` / `_decerr` / `_trap` / `test_stream_ic_reset` |
| 全量回归 | ✅ | `ctest -L base -j2` **270/270**（A3 最终分支 tip `68de4a2b` 上实测 · 3067s） |
| 挂载点清单 | ✅ | `.rddf/checks/stream-ip-inventory.tsv` 10 行全 `verified=prod`（含补登 `dtcm_slave`） |

## 2. 替换前置条件清单（证据已齐 / 未决）

| # | 前置条件 | 状态 | 证据 / 说明 |
|---|---|---|---|
| 1 | **同一份固件**在 stream 线整机跑通 | ✅ | A2 `openspec/changes/archive/2026-12-15-stream-dma-boot-program-diff-2026-12/`：DMA boot 同程序差分（match 5 / mismatch 4 · 两线逐值相等 · delta 恒 1） |
| 2 | 封装层用户可踩语义有机械判据 | ✅ | A3 `openspec/changes/archive/2026-12-15-stream-wrapper-incremental-hooks-2026-12/`：B 回传 / SLVERR 透传 / per-leg 单 outstanding（kernel 层 M1–M3 变异自证） |
| 3 | DECERR / trap / 复位代际 / golden 差分 | ✅ | `test_stream_full_decerr` D1–D5 + v7A/B/C · `test_stream_full_trap` · `test_stream_ic_reset` · `stream-golden-manifest.md` |
| 4 | 两形态交付证据（扁平 / 层次化） | ✅ | tsv `kind=target` + `kind=hier` 行；⑧′ module 数 17 / 9；R8′ 覆盖守恒 4 单元 |
| 5 | 故意差异已登记（不是漂移） | ✅ | `stream-golden-manifest.md` §2：Δ1 `kReserved`（legacy 挂死 / stream DECERR）· Δ2 MMIO 进引擎表 · Δ3 其余 MMIO 段值同路径异 · Δ4 并发度不同 · line_id 2 vs 3 |
| 6 | 地址表单真相 / N==S | ✅ | `stream_full_soc_map.h` 编译期 `static_assert`（N==S · 窗口==库层表） |
| 7 | 单引擎 + 单表（无第二份路由真相） | ✅ | `StreamFullIc` = `EngineMS<3,4,...>`；legacy 的 `AxiInterconnect4x4` / `AxiLiteCrossbar` 不出现在 stream 产物（17 module 清单已登记） |
| 8 | 性能面（轮询下界等） | ✅（契约面） | v7B/v7C：MMIO 经引擎表路由 + 每次轮询 ≥ 2 拍；**未做**整机性能基准（非本线 AC） |
| 9 | **legacy 退役 / 就地替换的决策** | ❌ **未决（决策层）** | ADR-088 D2 明定本线为**并行轨**；就地 cutover 会踩 **ADR-086 D1**（须走已签批 ADR 修订）+ 退役 `test_full_interconnect.cpp` 的 **U6**（把「`0xF000_0000` ⇒ s2 无响应」固化成判据）+ 930 断言重回归面 |
| 10 | 多 outstanding master | ❌ **明确不做** | 设计 §2.5 I2：本线三腿均单 outstanding；接入多 outstanding master = **design_drift** |

## 3. 需要 architect / 用户拍板的三件事（planner 起草时需要）

1. **替换 vs 并行**：维持 ADR-088 D2 并行轨（推荐，当前零回退风险），还是启动 ADR-086 D1 的受控修订？
2. 若启动替换：**U6 退役**与 `test_full_interconnect.cpp` 的 930 断言回归预算谁承担、以什么门验收？
3. 若维持并行：P4 的「替换前置条件清单」应作为**长期备查**（本文件即输入），还是随 ADR-088 的 D2 前提
   （legacy 需长期保留 + 双份维护成本已接受）定期复核？

## 4. 明确不在本文件内

- 不写 roadmap / improvement（planner 所有权）。
- 不改 ADR（architect 所有权）。
- 不承诺「替换」或「不替换」——两个方向都需决策者签字。
