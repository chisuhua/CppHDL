# ch-cache-test-gap-closure-2026-12 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use skill_use("execute") to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> 权威引用：ADR-098（Accepted）D1/D5/V1/V3 · `.rddf/improvements/ch-cache-test-gap-closure-2026-12.md`
> （设计前置 / 精确用例清单 / metis 结论）· `openspec/changes/ch-cache-test-gap-closure-2026-12/proposal.md`
> （A1–A12）· 同目录 `design.md` §3–§5 手推表 · 行为契约 = `openspec/specs/ch-cache-stream-semantics/spec.md`。
> **纯补测**：生产代码 `include/ch-cache/**` 预期零 diff；暴露缺陷时按设计前置 §6 门槛最小修复。
> **无 spec delta**（`.openspec.yaml` `skip_specs: true`）· 不新增 guard 脚本 / CI job。

**Goal:** 收口 ch-cache 测试缺口（P1 6 项 + P2 5 项）：7 个既有 plain 用例转双后端 + 6 个新 dual pair +
2 个编译负例 TU + 锚点同步。

**Architecture:** 只改 `tests/test_ch_cache.cpp`（复用既有 helper：`cache_idle` / `cache_reset` /
`cold_fill_line` / `expect_warm_hit` / `write_through`；新增测试 helper 只做驱动/断言不做 oracle）+
2 个新 compile-fail TU + `tests/CMakeLists.txt` + 根 `AGENTS.md` 锚点 + change 文档。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, `DUAL_BACKEND_TEST_PAIR`（interpreter + verilator）, bash 护栏。

---

## File Structure

### Tests

| File | Responsibility |
|---|---|
| `tests/test_ch_cache.cpp` | P1/P2 判据：7 转 dual + 6 新 dual pair + 既有 dual 用例扩展 |
| `tests/compile_fail/ch_cache_window_invalid_violation.cpp` | 负例：`window_is_valid` 失败 + 隔离断言 |
| `tests/compile_fail/ch_cache_window_fits_violation.cpp` | 负例：`window_fits` 失败 + 隔离断言 |
| `tests/compile_fail/ch_cache_window_violation.cpp` | 补隔离断言（另两条件为真） |
| `tests/CMakeLists.txt` | ch_cache compile-fail foreach 列表 +2 TU |

### Docs / Anchors

| File | Responsibility |
|---|---|
| `AGENTS.md`（根） | `CTEST_TOTAL` 368→370 · `DUAL_BACKEND_PARITY_PAIRS` 382→395 · `non-perf` 373→375 |
| `openspec/changes/ch-cache-test-gap-closure-2026-12/design.md` | 手推表 / 用例清单 / 锚点（本 change 文档） |

---

### Task 1 (A7): 7 个既有 plain 用例转 `DUAL_BACKEND_TEST_PAIR`

**Files:** `tests/test_ch_cache.cpp`

- [ ] Step 1：按设计前置 §3 清单把 7 个 plain `TEST_CASE` 转为 `DUAL_BACKEND_TEST_PAIR`（描述串**保持不变**）：
  `write miss does not allocate` · `fill commits atomically (partial failure leaves the victim invalid)` ·
  `replacement prefers an invalid way then rotates` ·
  `illegal in-window request fails explicitly (len!=0 / size mismatch / unsupported opcode)` ·
  `i-cache: write request is rejected with SlaveErr and no downstream write` ·
  `rst_n=0 clears valid bits and holds r_valid/wr_resp_valid low` ·
  `stray downstream response is drained and never forwarded`；
  局部带逗号聚合初始化数组移到文件作用域；lambda 内无 `SECTION`
- [ ] Step 2：既有 5 个 dual pair 与 2 个保留 plain 用例（`out-of-window read bypasses 1:1 without allocation`、
  `valid does not combinationally depend on ready`）保持不动；`dual_backend_fixture.h` 的 `Dual` 展开成对可见
  （`--list-tests` 含成对用例）
- [ ] Step 3：编译 + `ctest --test-dir build -R '^test_ch_cache'`（已配置构建中重新 configure）确认 8 项全绿
  （含 test_ch_cache 双后端）；若断言红 ⇒ 按 design §6 判缺陷/修正手推期望（不得抄仿真输出）
- [ ] Step 4：双后端运行时间记录（冷/热），确认 < 600s timeout 余量
- [ ] Step 5：单独 commit（按路径显式 `git add`，commit 单独成段）

### Task 2 (A1+A2): 新增 2 个 dual pair（下游反压 / 单 outstanding 与读优先）

**Files:** `tests/test_ch_cache.cpp`

- [ ] Step 1 (Red)：新增 `ch-cache: downstream backpressure holds requests and follows ready`
  （`[ch-cache][dcache][backpressure][dual]`）与
  `ch-cache: single outstanding rejects new requests and read has priority`
  （`[ch-cache][dcache][outstanding][dual]`）两个 `DUAL_BACKEND_TEST_PAIR`；期望按 design §4 P1-1 / P1-2 手推表
  显式字面断言（fill 请求 / 写穿 addr·beat / 旁路读·写反压；8 个在途状态 ready==0；同拍读+写读优先）
- [ ] Step 2：循环场景之间 `cache_reset()` / `cache_idle()` 重置；用 `sim.eval_combinational()` + `tick()`
  逐拍断言；不得断言「窗口外读被 `down.rd_req_ready=0` 阻塞时同拍写行为」
- [ ] Step 3 (Green)：`ctest -R '^test_ch_cache'` 绿；若无行为缺口则全绿；若红 ⇒ 按 design §6 判缺陷
- [ ] Step 4：确认新增 pair 在 verilator 后端真实执行（`verilator_e2e` 真跑）；记录运行时间
- [ ] Step 5：commit

### Task 3 (A3+A4): 扩展 fill 原子性 dual 与 illegal dual

**Files:** `tests/test_ch_cache.cpp`

- [ ] Step 1 (Red)：在 Task 1 转换后的 fill 原子性 dual 用例扩展 design §4 P1-3 变体：错误形态
  `corrupt=1 && resp=Okay`、`resp!=Okay && corrupt=1`、`ExOkay`/`Retry`/`Denied`；位置 第 0 拍 / 中间拍 / 末拍；
  断言中止后续 beat、不提交（victim 保持 invalid）、上游 `resp`/`corrupt`/`id` 原样且 `last=1`、同址重读完整 4 拍；
  不新增 `data=0` 断言
- [ ] Step 2 (Red)：在 illegal dual 用例扩展 design §4 P1-4：非法写 `size!=2`、opcode ∈
  {`kOpGet`,`kOpHint`,`kOpReservedFirst`}、burst ∈ {`kBurstFixed`,`kBurstReserved`}；`len=0` 与多拍
  `len>=1` 均排空至 `wr_beat_last=1` 后保持型 `SlaveErr`、零下游写、id 回显；上游延迟 `wr_beat_valid=0`
  不提前响应；非法读 opcode ∈ {`kOpPutFull`,`kOpPutPartial`,`kOpHint`,`kOpReservedFirst`}；`len=0` 1 拍、
  `len=N` N+1 拍仅末拍 `last=1`；零下游事务
- [ ] Step 3 (Green)：`ctest -R '^test_ch_cache'` 绿；若红 ⇒ 按 design §6 判缺陷
- [ ] Step 4：记录 verilator 运行时间
- [ ] Step 5：commit

### Task 4 (A5+A6): 扩展 I-cache 写拒收 / reset dual + 新增 `DCacheBig` repl_ptr dual pair

**Files:** `tests/test_ch_cache.cpp`

- [ ] Step 1 (Red)：I-cache dual 扩展：2 拍 `wr_beat`（`last=0→1`）排空期间 `up.wr_beat_ready==1` ∧
  `down.wr_beat_valid==0` ∧ `up.wr_resp_valid==0`；`last=1` 后 `wr_resp_valid==1`、`up.wr_resp_ready=0` 保持；
  上游延迟 beat 不提前响应；窗口外写地址同形态 SlaveErr + id 回显 + 零下游写；被拒后原缓存行仍温命中
- [ ] Step 2 (Red)：新增 `ch-cache d-cache: reset clears replacement pointer`
  （`[ch-cache][dcache][reset][dual]`）：`DCacheBig` 窗口 0x4000 · 同组（stride 0x800）手推序列
  见 design §4 P1-6(a)：reset 前 odd fill 使 `repl_ptr=1` → reset → A(way0)/B(way1)/C 驱逐 way0 的 A
  → B 温命中、A 冷 fill；数据数组文件作用域显式字面
- [ ] Step 3 (Red)：reset dual 扩展：温命中响应已捕获 + `up.rd_beat_ready=0` ⇒ `rst_n=0` + `tick()` 后
  `up.rd_beat_valid==0`（释放后仍 0）；写穿 Okay `wr_resp` 已捕获 + `up.wr_resp_ready=0` 同理；
  同步复位断言均在 `tick()` 之后
- [ ] Step 4 (Green)：`ctest -R '^test_ch_cache'` 绿；若红 ⇒ 按 design §6 判缺陷；记录运行时间
- [ ] Step 5：commit

### Task 5 (A8+A9+A11): 新增 3 个 dual pair（响应反压 / PutFull+wstrb / 低两位地址）

**Files:** `tests/test_ch_cache.cpp`

- [ ] Step 1 (Red)：新增 `ch-cache: response backpressure holds fill, write-through and bypass payloads`
  （`[ch-cache][backpressure][dual]`）：fill 完成响应 / 写穿 Okay `wr_resp` / 旁路读 / 旁路写响应在对应
  上游 `ready=0` 时逐拍 `valid==1`、payload 逐字段不变、无新请求接受、无重复事务；解除后恰一次握手；
  旁路写断言 `down.wr_resp_ready==0` 且下游 payload 保持（design §4 P2-8）
- [ ] Step 2 (Red)：新增 `ch-cache d-cache: PutFull hit merge and wstrb boundaries`
  （`[ch-cache][dcache][write][dual]`）：PutFull 命中合并 / `wstrb=0` / `wstrb=1111` / 部分 `wstrb=0b0110`
  （手推 `0x55667788 → 0x55BBCC88`）/ 同行未写字保持；读回均温命中（design §4 P2-9）
- [ ] Step 3 (Red)：新增 `ch-cache d-cache: in-window low address bits select word by addr[3:2]`
  （`[ch-cache][dcache][addr][dual]`）：`addr=kWinBase+0x15` 选 word1；写 `wstrb=0b0110`、`data=0xAABBCCDD`
  得 `0x55BBCC88`（不按 `addr[1:0]` 移位）；`kWinBase+kWinSize-1` 读命中（fill 4 拍不越窗）；期望全字面手推
- [ ] Step 4 (Green)：`ctest -R '^test_ch_cache'` 绿；记录 verilator 运行时间
- [ ] Step 5：commit

### Task 6 (A10 + 锚点): 2 个编译负例 TU + CMake 注册 + 既有 TU 隔离断言 + 锚点同步

**Files:** `tests/compile_fail/ch_cache_window_invalid_violation.cpp` ·
`tests/compile_fail/ch_cache_window_fits_violation.cpp` · `tests/compile_fail/ch_cache_window_violation.cpp` ·
`tests/CMakeLists.txt` · `AGENTS.md`

- [ ] Step 1：新增 `ch_cache_window_invalid_violation.cpp`（`WindowDesc{0x1001, 0x1000}`；
  隔离 `static_assert`：`window_fits(...,32)==true`、`size>=16`）；新增
  `ch_cache_window_fits_violation.cpp`（`WindowDesc{0x1'0000'0000ull, 0x1000}`；隔离
  `window_is_valid==true`、`size>=16`）；既有 `ch_cache_window_violation.cpp` 补隔离断言
- [ ] Step 2：`tests/CMakeLists.txt` ch_cache foreach 列表 +2 条目
  （`ch_cache_window_invalid_violation:ch_cache_window_violation`、`ch_cache_window_fits_violation:ch_cache_window_violation`）
- [ ] Step 3：重新 configure + `ctest -N -R '^test_ch_cache'` 核对 8→10；`cmake --build` + 跑 2 个新 compile-fail
  target 绿（诊断含 `ch_cache_window_violation`）且正例对照仍绿
- [ ] Step 4：同步锚点：`AGENTS.md` `DUAL_BACKEND_PARITY_PAIRS` 382→395、`CTEST_TOTAL` lib 368→370、
  `non-perf` 373→375；其余锚点核对不变（`VERILATOR_E2E_TOTAL` 93 / `DUAL_BACKEND_PARITY_TOTAL` 80 /
  `tests/test_*.cpp` 198 / `EXAMPLES_TEST_SOURCES`）
- [ ] Step 5：`verify_test_counts.sh` / `verify_dual_backend_parity.sh` 绿；commit

### Task 7 (A12): 全量验证 + 护栏 + 遗留清扫

**Files:** `openspec/changes/ch-cache-test-gap-closure-2026-12/tasks.md` · `openspec/changes/ch-cache-test-gap-closure-2026-12/design.md`

- [ ] Step 1：全量重建（预算 token + `nice -n 10`）0 error；重新 configure 后 `ctest -N` 核对全部锚点
- [ ] Step 2：`ctest --test-dir build -R '^test_ch_cache' --output-on-failure`（10 项全过 · 含 verilator 双后端）；
  记录冷/热运行时间并确认 < 600s 余量
- [ ] Step 3：护栏清单全绿：`verify_test_counts.sh` / `verify_dual_backend_parity.sh` /
  `verify_ch_cache_no_cpu_dep.sh`（主+self-test）/ `verify_interconnect_field_contracts.sh`（主+self-test）/
  `verify_rst_n_wiring.sh` / `verify_header_self_contained.sh` / `verify_input_port_required_registry.sh` /
  `verify_port_naming.sh` / `verify_component_naming.sh` / `verify_docs_links.sh` / `verify_guard_reachability.sh`
- [ ] Step 4：`git diff --name-only` 核对改动落在「范围」白名单；保护面零 diff 且 `include/ch-cache/**` 预期零 diff
  （若有缺陷修复须按 design §6 记录）；无新增 `SKIP`/空测试/注释掉的测试/临时日志；勾选 `tasks.md`
- [ ] Step 5：P2.5 review + verifier 验收 + 归档（按 rdd-builder P3）
