# stream post-archive re-check（2026-12-16 · dated · 证据补录）

> **性质 = dated post-archive re-check（证据补录）**：不回溯修改当时的验收报告，也不伪造历史
> verifier 轮次；只记录当前仓快照（HEAD `1a972187` + 本轮工作树修改）下可复现的命令与结果，
> 用于收口 §修订顺序 P2 的验收证据缺口。
> 记录人：general（按用户「根据修订后的顺序进行实施」指令执行；非 verifier 轮次）。

## 1. 覆盖对象

| 对象 | 原遗留 | 本轮处置 |
|---|---|---|
| `stream-dma-boot-program-diff-2026-12` | 已归档（创建 2026-12-14 / 归档 2026-12-15；archive `07285454`）但无独立 `.rddf/reviews/<change>-verify.md`，tasks 把全量回归交 P3 verifier | 本文件 §2 证据补录 + `stream-golden-manifest.md` §3 DMA boot 行补录 J6 |
| `stream-wrapper-incremental-hooks-2026-12` | 已归档（创建 2026-12-14 / 归档 2026-12-15；archive `1c16df62`）但无独立验收报告 | 本文件 §2 证据补录 |
| `stream-full-core-ip-form-2026-12` AC-6 | DMA 跨窗/边界 burst 专项用例缺失（PARTIAL） | 新增 `T10`（`examples/stream-full-core/tests/test_stream_full_core.cpp`）· 手推期望 PASS |
| `stream-full-core-ip-form-2026-12` AC-15 | 全量 `ctest -L base` / `verify_example_test_wiring.sh` C3 未取证（PARTIAL） | §2 列出本轮已跑证据与**未跑理由 / 残余风险** |
| `stream-full-core-ip-form-2026-12` AC-1 | AC 文本点名 `obs_store_count` / `obs_writeback_count` 与 ADR-090 D2 冲突 | 文档对齐记录（ADR-090 D2 已承接；不改实现） |

## 2. 本轮实测命令与结果（2026-12-16）

### 2.1 目标测试（`ctest --test-dir build -j2 --output-on-failure -R '^(...)$'`）

| target | 结果 | 说明 |
|---|---|---|
| `test_stream_full_core` | **Passed 226.51 s** | 11 cases / 483 assertions（含新增 `T10`） |
| `test_stream_full_decerr` | **Passed 130.44 s** | wrapper 增量钩子 D6（B 回传 / SLVERR / per-leg 写向） |
| `test_stream_ic_reset` | **Passed 6.68 s** | StreamFullIc 在途复位 / B 代际 |
| `test_stream_riscv_mini` | **Passed 43.31 s** | 5 cases（含新增 `N5`：StreamMiniIc 在途复位 / 旧 B 不泄漏） |
| `test_stream_full_diff` | **Passed 997.80 s** | J1–J6（含 J6 DMA boot 同程序差分；与 full_core 并行 `-j2` 争用下耗时拉长） |

> 单独复跑 `T10` 过滤（`./build/examples/stream-full-core/test_stream_full_core "T10*"`）：
> `All tests passed (9 assertions in 1 test case)`。
> 本轮命令整体结果：`100% tests passed, 0 tests failed out of 5`（`Total Test time (real) = 997.95 sec`）。

### 2.2 守卫 / 静态检查

| 命令 | 结果 |
|---|---|
| `bash scripts/verify_input_port_required_registry.sh` | PASS（24 条登记 · 含新增 `StreamMiniIc`） |
| `bash scripts/verify_rst_n_wiring.sh` | PASS（每模拟 DUT 驱动 rst_n；每 wrapper 转发） |
| `bash scripts/verify_stream_ic_compile_guards.sh` | PASS（G1/G2/G3 · 2 产品） |
| `bash scripts/verify_stream_ic_compile_guards.sh --self-test` | PASS（2 产品 × 2 投毒全检出） |
| `bash scripts/verify_example_assertion_quality.sh` | PASS |
| `bash scripts/verify_examples_rtl_sim_coverage.sh` | PASS（守恒 34 == 22 ∪ 12） |
| `bash scripts/verify_test_counts.sh` | PASS（锚点与 `ctest -N` 一致） |
| `bash scripts/verify_agents_size.sh` | PASS（根 AGENTS 62666 B ≤ FAIL 72 KiB；超 WARN 56 KiB 提示保留） |
| `bash scripts/verify_docs_links.sh` | PASS |
| `bash scripts/verify_guard_reachability.sh` | PASS |
| `bash scripts/verify_openspec_delta.sh` / `verify_openspec_purpose.sh` | PASS / PASS |
| `bash scripts/verify_improvement_index.sh` / `verify_improvement_status_truth.sh` | PASS / PASS |
| `bash scripts/verify_arch_ledger_residuals.sh` / `verify_product_lines.sh` / `verify_roadmap_fragments.sh` | PASS / PASS / PASS |
| `python3 scripts/lib/stream_ip_inventory_check.py --inventory ... --expectations ...` | PASS（⑪/⑥：hier 集合 6 双向相等 · 列守恒） |
| `python3 scripts/lib/stream_ip_portface_check.py --inventory ...` | PASS（三 unit 端口面 / 方向 / 位宽 / 覆盖守恒） |

### 2.3 未跑项与残余风险（如实登记）

- **完整 `ctest -L base` 未在本轮重跑**：本轮只重跑 5 个 stream 相关 target（上表）。运行全量
  `-L base`（174+ targets · 含 `test_rv32i_official_suite_g1` 等慢测）耗时过长，本轮未执行；
  残余风险 = 其它 target 未在本次会话复核。**本轮改动不含 `include/**` / `src/**` 生产代码**
  （只改测试 / 文档 / 登记表 / 脚本注释），故对其它 target 无行为面影响。
- **`verify_example_test_wiring.sh` C3 未重跑**：C3 顺序执行全部 examples ctest（~25 min 级）；
  本批没有新增/删除测试 target 或测试源文件（`T10`、`N5` 均加在既有测试文件内）⇒ `CTEST_TOTAL`
  / `EXAMPLES_TEST_SOURCES` 锚点不变（`verify_test_counts.sh` PASS 可证）。C0/C1/C2 上一轮
  `stream-full-core-ip-form-2026-12` 验收报告已记录全绿（`:118`）。
- **`verify_examples_rtl_sim.sh` 全量未重跑**：需要 Verilator 编译/lint 全部产品；本轮只改
  TB 头注释计数与文档，静态覆盖判据由 `stream_ip_inventory_check.py` 的 ⑪/⑥ PASS 覆盖；⑪⑥
  （`stream-full-core-hier` 已入主 spec，`openspec/specs/examples-rtl-sim-coverage/spec.md:276`）
  的集合等式在本轮复跑中保持 PASS。

## 3. 逐对象闭合结论（证据补录）

1. **`stream-dma-boot-program-diff-2026-12`**：tasks 4/4 归档；`test_stream_full_diff` 本轮
   PASS（含 J6 · match 5 / mismatch 4 · 两变体差恒 1 · wbs≥9 · `kBootCycles=700`）。
   `stream-golden-manifest.md` §3 DMA boot 行已由「未执行（显式缓办 · b6.5）」补录为 J6 已执行
   （2026-12-16 · §7 记 dated 登记依据），不动 §1 基线 / §2 差分项。
2. **`stream-wrapper-incremental-hooks-2026-12`**：tasks 2/2 归档；`test_stream_full_decerr` 本轮
   PASS（D6 三钩子：B 回传 / SLVERR 透传 / per-leg 写方向单 outstanding；读方向 per-leg 另案）。
   边界登记见设计文档 `docs/architecture/stream-bus-product-line-design.md` §2.5 I8。
3. **`stream-full-core-ip-form-2026-12` AC-1**：proposal 文本与 ADR-090 D2 的 port 命名冲突已
   由 ADR-090 D2「不新增 `obs_store_count` / `obs_writeback_count`」承接（原验收报告
   `stream-full-core-ip-form-2026-12-verify.md:6/:29` 已记录）⇒ 本轮只作文档对齐记录，不改实现。
4. **AC-6**：新增 `T10 DMA burst crossing I-TCM window end wraps to word0 (low-bit wrap boundary)`：
   `dma_*` 从 `kItcm.base + kItcm.size - 4`（末字 `0x8000_3FFC`）起 2-beat 写 ⇒ beat0 末字
   = `0xDEADBEEF`、beat1 地址 +4 到窗尾经 TCM 从口低位回绕写 word0 = `0x03700513`（`addi x10,x0,55`）；
   程序经 D 侧读回 **x4 = 末字哨兵**、**x5 = 回绕 word0 数据**（手推期望，非抄仿真）⇒ 单独跑 PASS 9 断言，
   全文件 11 cases PASS。**闭合 AC-6 的覆盖缺口**（未改实现；ADR-090 §4 继承边界成立）。
5. **AC-15**：本轮已补 `test_stream_full_core`（含 T10）全量通过、`verify_example_*` / 锚点 /
   静态守卫全绿；全量 `ctest -L base` 与 wiring C3 未跑（见 §2.3 理由与残余风险），
   不把「未跑」当通过。

## 4. 轮次 / 状态

- 本文件不是 verifier 判定报告；`iteration.json` 的 `verification` 字段与历史 `*-verify.md` 不改。
- 记录时间：2026-12-16（UTC 当日）；工作树基线 `git rev-parse HEAD` = `1a972187`（本轮改动未提交前）。
