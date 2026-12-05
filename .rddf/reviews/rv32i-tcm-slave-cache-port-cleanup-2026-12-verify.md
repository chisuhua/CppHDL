# 验收报告 —— `rv32i-tcm-slave-cache-port-cleanup-2026-12`（C-B8）

- **日期**：2026-12-05 · **角色**：verifier（build agent）· **轮次**：**1 / 3**
- **判据来源**（按优先级）：
  1. 用户 2026-12-05 指令：C-B8 收口后交验收，通过即归档；
  2. `proposal.md` 的 **AC1–AC6**（本 change 自己声明的验收标准）；
  3. 两份 spec delta（`axi-slave-conformance` · `rv32i-dcache-timing`）；
  4. ADR 无直接 AC 映射（本 change 不改决策面）。
- **分流记录**：`rddf rdd-verify --dry-run` ⇒ **`No eligible changes`**（该 change 的 T3.3/T3.4 未勾，
  而这两项**本身就是「验收报告」与「归档」**）⇒ ⇒ 走**本地验收**（1–5 步），判定未使用 skill 的 verdict cache。
- **证据说明**：全量测试与护栏均由 verifier 在本轮**亲自运行**；变异判据（AC2）依赖**改实现代码**，
  verifier 不改实现 ⇒ ⇒ 证据 = ① builder 在 `tasks.md §1.1` 记录的实测（缺陷形态 ①②③ 全红；还原 + 重建复绿）
  ② verifier 对用例**判别结构**的复核（见 AC2 行）。**未做**独立重跑变异（角色边界）。

## 1. 逐条判定

| AC | 判据（摘要）| 工具证据 | 判定 |
|---|---|---|---|
| **AC1**（R1 修复 · 可判）| 库层级用例构造「AW 已握手、W 未到」窗口并发 AR ⇒ 写生效 + 不死锁 | `tests/test_tcm_axi_slave.cpp:199-320`（读）：拍 1 AW 握手 → 拍 1.5 `CHECK(ar_ready==0)` → 拍 2 并发 AR → 拍 3 W beat（哨兵 `0xDEADBEEF`）→ `REQUIRE(ar_taken)` → `REQUIRE(win_done)` → `CHECK(win_rdata==kSentinel)`。运行：`ctest -R test_tcm_axi_slave` **Passed（0.79 s）**；全量套件 **286/286** | **PASS** |
| **AC2**（变异必红）| 还原缺陷形态 ⇒ AC1 用例转红；还原 + 重建 ⇒ 复绿 | ① `tasks.md §1.1` 变异证据表：缺陷形态下 ①窗口内 `ar_ready=1` ②窗口读回 `0x0` ③写后读回 `0x0` ⇒ **三个判别点全红**；还原 + 重建 ⇒ 8 用例 / 74 断言复绿。② verifier 结构复核：缺陷形态下 `ar_fire_next=true` ⇒ 拍 2 即接受 AR ⇒ 读先于写被服务 ⇒ `win_rdata==0` ⇒ `CHECK` 必红；`ar_ready==0` 的 `CHECK` 同时红 | **PASS**（证据类 = 记录 + 结构复核；**未**独立重跑）|
| **AC3**（R2 移除 · 公开面）| `tcm_ready` 被移除；登记 + 探针 + CHANGELOG + 锚点 | `grep -rn "tcm_ready" include examples tests` ⇒ **非注释命中 0**（仅头注释/SoC 注释提及）；`public-api-surface.md:66` 移除行；`public-api-removals.tsv:81` = `tcm_ready removed`；`CHANGELOG.md:331-342` 条目；`verify_public_api_visibility.sh` **PASS**（`EXPECTED_PROBES=56` · `EXPECTED_REMOVAL_ROWS=37`）| **PASS** |
| **AC4**（R3 移除 · 公开面）| `b_resp` / `b_valid` / `b_ready` 被移除；核端口 117 不变 | `grep` 非注释命中 **0**（`d_cache_sync.h` 仅头注释；实例化点已同步）；`public-api-surface.md:67` 移除行；tsv 三条 `removed`（`:82-84`）；`verify_riscv_soc_core_ports.sh --line riscv-full` **PASS（117）**；核 `d_*` = 22 根（7 IN + 15 OUT，无 B）| **PASS** |
| **AC5**（零回归）| 既有判据逐字仍绿；双后端不缩面 | `cmake --build build -j4` ⇒ **exit 0 / 0 error**；`ctest -LE perf` ⇒ **286/286 通过**（2474 s）；定向 13/13；`verify_test_counts.sh` PASS；`verify_dual_backend_parity.sh` PASS（C1–C4 + C2b）；锚点 = `CTEST_TOTAL` 289/2/6 · `VERILATOR_E2E_TOTAL` 86/1/0 · `DUAL_BACKEND_PARITY_TOTAL` 73 · `..._PAIRS` **339**（= 基线 338 + c1 新增 1 对）| **PASS** |
| **AC6**（治理面 + 遗留清扫）| 锚点/期望源/护栏全绿；死端口/死输入/半截实现/临时日志/skip 测试逐条闭合 | 见 §2 清扫表；护栏 12 条全绿（含 `port_naming` 1432 · `examples_rtl_sim` PASS 20 项 · `run_all_ported_tests` 30 PASS/0 FAIL）| **PASS** |

## 2. 遗留清扫（本 change 范围）

| 项 | 检查 | 结果 |
|---|---|---|
| 死端口 / 死输入残留 | `grep` 非注释引用（`tcm_ready` / `b_resp` / `b_valid` / `b_ready`）| **0** |
| 半截实现 | 移除后的实例化点全部同步（5 处 `tcm_ready` + 3 处 B 通道）| 已同步 |
| 临时日志 / 调试输出 | 被触文件中非注释 `printf`/`cout` | 仅 `tests/test_tcm_axi_slave.cpp:324` 的 `[R1-throughput]` **诊断输出**（T1.5 要求记录吞吐，属有意保留）|
| 被 skip 的测试 | `SKIP` / `DISABLED` / `!mayfail` | **0** |
| 关键不变量回归 | mini 核的 `dslave.bready` MUST tie 1（消费自身 `bvalid`）| `rv32i_core_top.h:347` 已 tie 1 + 注释说明（防写方向死锁）|
| 登记面 | 公开面 / 探针 / CHANGELOG / 端口命名债 | 齐备且护栏绿 |

## 3. 失败项与路由

- **无失败项**。无需回 builder 修复，无需 `plan_drift` / `design_drift`。

## 4. 备注（不影响判定）

- `verify_example_test_wiring.sh` 在本机（4 核）**内部逐条跑 CTest** ⇒ 实际耗时 >600 s；
  给 **3600 s** 预算后 **PASS**。属**预算注记**，不是判据失败（C-D2 的 ③ 已按 ADR-085 定性）。
- `update_test_count_anchors.sh --check` 内部调用上述慢护栏 ⇒ 本机未在合理时间内跑完；
  **CI 侧锚点门 = `verify_test_counts.sh` 已绿**（该工具非门）。
- 本 change 的 spec delta 已按实测订正「永久卡死 → 写入静默丢失」（2026-12-05 · G0 批）；
  主句「MUST NOT 在写数据在途时接受读地址」未变；`verify_openspec_delta.sh` 4 条绿。

## 5. 结论

**PASS（轮次 1/3）**。AC1–AC6 全部满足，遗留清扫闭合。

**后续（由 builder 执行）**：
1. 勾 `T3.3`（本报告即其产物）；
2. `rddf archive` + `archive-sync` 并勾 `T3.4`；回填母 improvement 与 roadmap；
3. 更新 `.rddf/roadmap/full-line-acceptance-track-2026-12.md`（G1 → done）。
