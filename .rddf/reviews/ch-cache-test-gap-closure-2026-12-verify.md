# 验收报告 · `ch-cache-test-gap-closure-2026-12`

- **change**: `openspec/changes/archive/2026-12-22-ch-cache-test-gap-closure-2026-12/`
- **实现分支 tip**: `openspec/ch-cache-test-gap-closure-2026-12` @ `0954d397fd830aa3cc82f1c47ae6594e017016fa`
- **归档提交**: `bc41eb4c`（归档为 `2026-12-22-ch-cache-test-gap-closure-2026-12`）
- **判定**: **PASS（12 pass / 0 partial / 0 fail）** · `verification_state=passed` · `failed_acs=[]`
- **已用轮次**: 1（首次验收 · 无返工）
- **判据来源**（按优先级）：
  1. `proposal.md` 的 `## Acceptance`（`rddf rdd-verify --stage` 解析 = 12 个 AC，`ac_fingerprint=5583e57312ae34e4ac1986eea3eafd097fa14056e5adc3b020661f312212bc0c`）
  2. `design.md` §1–§5（改动面 · 手推期望表）
  3. `openspec/specs/ch-cache-stream-semantics/spec.md`（行为契约）
  4. `tasks.md`（7/7 已勾选）
- **证据纪律**：每条 AC ≥ 1 条工具证据；期望值手推；verifier 不改实现。
- **verdict cache**: `.rddf/state/verifier/.ac-verdict-ch-cache-test-gap-closure-2026-12.json`（schema 3 · commit 0954d397）

---

## 1 逐条判定 + 证据

### A1（AC-1）下游反压 — **PASS**

- `tests/test_ch_cache.cpp:1902` 新 dual pair `downstream backpressure holds requests and follows ready`：覆盖 `down.rd_req_ready=0`（1922/2077）、`down.wr_addr_ready=0`（1975/2110）、`down.wr_beat_ready=0`（2041/2130），断言下游 `valid` / 全部 payload 字段保持、`up.*_ready` 方向（含写穿 `up.wr_addr_ready` 不被 `down.wr_addr_ready` 门控）与旁路读/写反压字段逐字保留。
- 测试通过（`test_ch_cache` 1/1，双后端）。

### A2（AC-2）单 outstanding / 读优先 — **PASS**

- `tests/test_ch_cache.cpp:2159` 新 dual pair `single outstanding rejects new requests and read has priority`：fill/响应待消费/write-through 三相/`wrsp_valid`/旁路读/旁路写/非法读/非法写排空各态断言 `up.rd_req_ready==0`、`up.wr_addr_ready==0`、零下游写；同拍窗口内合法读+写（2486-2487）断言读被接受、`up.wr_addr_ready==0`、`down.wr_addr_valid==0`。
- 测试通过。

### A3（AC-3）读 fill 错误变体 — **PASS**

- `tests/test_ch_cache.cpp:736` fill 原子性 dual 用例扩展：第 0 拍（849/862）、中间拍（890）、末拍（b 段）失败；错误形态覆盖 `corrupt=1 && resp=Okay`、`resp!=Okay && corrupt=1`、`ExOkay/Retry/Denied`（`kFillErrCodes` 147/969/981）；断言中止后续 beat、victim 保持 invalid（同址重读完整 4 拍）、上游 `resp/corrupt/id/last` 原样上送。
- 测试通过。

### A4（AC-4）非法请求字段完整 — **PASS**

- `tests/test_ch_cache.cpp:1169` illegal dual 用例扩展：非法写 `size=1`（1326）、`len=1` 多拍排空（1284）、opcode ∈ {Get,Hint,ReservedFirst}（`kBadOpCodes` 160/1355）、burst 非法（1391）；非法读 opcode ∈ {PutFull,PutPartial,Hint,ReservedFirst}（`kBadRdOps` 161/1418）；覆盖 `len=0`/多拍 `len`、延迟 beat 不提前响应、保持型 SlaveErr、id 回显、零下游写/读。
- 测试通过。

### A5（AC-5）I-cache 写拒收完整 — **PASS**

- `tests/test_ch_cache.cpp:1448-1450` ICache dual 用例扩展：2 拍 `wr_beat`（`last=0` 1480 → `last=1`）排空期间 `up.wr_beat_ready==1` / `down.wr_beat_valid==0` / `up.wr_resp_valid==0`；上游 `wr_resp_ready=0` 保持（1505-1516）；延迟 beat 不提前响应；窗口外写地址同形态 SlaveErr + id 回显（6/7）；被拒后原行仍温命中（1552）。
- 测试通过。

### A6（AC-6）reset 完整 — **PASS**

- `tests/test_ch_cache.cpp:1559` reset dual 用例扩展响应寄存器复位（1674/1724：`rsp_valid`/`wrsp_valid` 捕获且 `ready=0` 时 `rst_n=0` + `tick()` 清空）；`2500` 新 `DCacheBig` dual pair `reset clears replacement pointer`：按手推序列用 `g_repl_wP/A/B/C`（2492-2495）验证 `repl_ptr` 复位为 0、C 驱逐 way0 的 A、B 温命中、A 重读冷 fill（2515-2523）。同步复位断言均在 `tick()` 之后。
- 测试通过。

### A7（AC-7）双后端 parity 扩展 — **PASS**

- `verify_dual_backend_parity.sh`：`PARITY_COUNT=81`、`PARITY_PAIRS=395`；`AGENTS.md DUAL_BACKEND_PARITY_TOTAL (81)` 与 `DUAL_BACKEND_PARITY_PAIRS (395)` 均与 analyzer 匹配。
- `tests/test_ch_cache.cpp` 内 `DUAL_BACKEND_TEST_PAIR` 调用数 = 18（原 5 + 转换 7 + 新增 6）；`--list-tests` 显示转换/新增用例均为 `[interpreter]`/`[verilator]` 成对；dual lambda 无 `SECTION`。
- 既有 `valid does not combinationally depend on ready` 与 2 个编译负例保持单路径；`test_ch_cache` 通过（双后端实跑）。

### A8（AC-8）正常路径响应反压 — **PASS**

- `tests/test_ch_cache.cpp:2535` 新 dual pair `response backpressure holds fill, write-through and bypass payloads`：fill 完成响应（2543）、写穿 Okay `wr_resp`（2566）、旁路读响应（2625）、旁路写响应（2668）；断言逐拍 `valid==1`、payload 字段稳定、无新请求接受/无重复事务、解除后恰一次握手；旁路写断言 `down.wr_resp_ready==0`（2675/2680）且下游 payload 保持。
- 测试通过。

### A9（AC-9）PutFull / wstrb 边界 — **PASS**

- `tests/test_ch_cache.cpp:2696` 新 dual pair `PutFull hit merge and wstrb boundaries`：PutFull 命中合并（`wstrb=1111`）；`wstrb=0` 仍发写事务且原字保持、行 valid（2708）；`wstrb=1111` 全覆；部分 `wstrb=0b0110` 手推 `0x55BBCC88`（2716-2717）；同行未选字保持。
- 测试通过。

### A10（AC-10）窗口编译负例 — **PASS**

- 新 TU `tests/compile_fail/ch_cache_window_invalid_violation.cpp`（`window_is_valid` 失败 + 隔离断言）、`ch_cache_window_fits_violation.cpp`（`window_fits` 失败 + 隔离断言）；既有 `ch_cache_window_violation.cpp` 补隔离断言；CMake foreach 列表新增 2 条目（`tests/CMakeLists.txt:1933-1934`）。
- `ctest -N -R '^test_ch_cache'` = 10 项（8 个 compile-fail 类 + 正例对照 + `test_ch_cache`）；`ctest -R '^test_ch_cache'` 10/10 通过；`verify_test_counts.sh` 绿（`CTEST_TOTAL` lib=370 matches 386；`non-perf=375`）。

### A11（AC-11）窗口内低两位地址 — **PASS**

- `tests/test_ch_cache.cpp:2733` 新 dual pair `in-window low address bits select word by addr[3:2]`：`addr=kLine+0x5` 读回 word1（2742-2746）；写 `wstrb=0b0110`、`data=0xAABBCCDD` 手推 `0x55BBCC88`（2767-2778，不按 `addr[1:0]` 移位）；窗口最后一行最后一字 `kWinBase+kWinSize-1` fill 4 拍不越窗（2782-2800）。
- 测试通过。

### A12（AC-12）全绿 / 零回归 / 清洁 — **PASS**

- 提交 `0954d397` 改动 12 文件均在白名单（含派生 `.rddf/checks/product-lines.md`）；`git diff --name-only HEAD~1 HEAD -- include/ch-cache` 为空；worktree 干净；无 `SKIP`/空测试/临时日志/dual lambda `SECTION`。
- `test_ch_cache`：38 test cases / 2997 assertions 全过；冷跑 ~351s、热跑 9.45s（< 600s timeout）；`ctest -R '^test_ch_cache'` 10/10 通过（热跑 ~30s）。
- 护栏全绿：`verify_test_counts` / `verify_dual_backend_parity` / `verify_ch_cache_no_cpu_dep`（含 self-test）/ `verify_interconnect_field_contracts`（含 self-test）/ `verify_rst_n_wiring` / `verify_header_self_contained` / `verify_input_port_required_registry` / `verify_port_naming` / `verify_component_naming` / `verify_docs_links` / `verify_guard_reachability` / `verify_product_lines` / commit-gate 其余脚本。

---

## 2 遗留清扫

- 转换 7 个 plain 用例后检查宏参数逗号：数组均提到文件作用域；无残留局部 brace 初始化/裸逗号。
- 修复 7 处手推/时序断言（id 4-bit 截断、缺 `cache_idle`、write-through beat 锁存、bypass read 响应捕获）；生产代码 `include/ch-cache/**` 零改动。
- 清理测试内临时草稿注释（low-address 段）；无 `TODO`/`FIXME`/`SKIP`/调试输出。
- 派生 `product-lines.md` 已同步；third_party/verilator symlink 已还原，不进入 diff。

## 3 失败项与路由

- 无失败 AC，`failed_acs=[]`，route=`archive-ready`；无需回退 planner/builder。
