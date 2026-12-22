# ChCache Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.
> **设计权威**：`openspec/changes/ch-cache-stream-native-2026-12/design.md`（端口面 / 存储模型 / 状态机 / 策略表 / 原子性手推表）+ ADR-098 D1/D5 + `.rddf/improvements/ch-cache-stream-native-2026-12.md`（实施前置）。

**Goal:** 新增独立库 `include/ch-cache/**`（namespace `ch::ch_cache`）：`ChStreamICache`（只读）与 `ChStreamDCache`（读写）—— canonical MemMapped **双边** 的 stream-native cache（write-through + write-no-allocate · 2-way · 16B line · 128 sets · 原子 fill 提交 · 错误失效命中行 · 单窗口外 1:1 旁路）。

**Architecture:** 两个组件 + 一个共享配置头；端口 = 上游 `canonical::MemMappedMasterPorts`（cache 作从端）/ 下游 `canonical::MemMappedSlavePorts`（cache 作主端）+ 根级 `rst_n`。存储 = 每 way 一块整行 `ch_mem<128,128>`（数据）+ `ch_mem<TAG,128>`（标签）+ **可复位** `ch_reg<ch_uint<256>>`（有效位向量）+ 1-bit 替换指针 + `ch_reg<ch_uint<128>>`（fill 整行缓冲）。单 outstanding（读/写合计）；命中路径组合（`aread` 与当拍地址对齐）；fill 期间 victim **先失效**、全 beat 成功才**整行原子提交**。

**Tech Stack:** C++23 · header-only（`ch::Component` + `__io`）· `ch_mem`（`aread` 组合读 / `write` 带使能写）· `ch_reg` / `select` / `ch_uint` / `ch_bool` · `ch::interconnect::WindowDesc` / `window_is_valid` / `window_fits` · Catch2 v3.7（`tests/`）· 双后端（interpreter + Verilator，`add_dual_backend_test`）。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/ch-cache/ch_cache_config.h`（新） | 配置 / 几何 / 位段公式 / 编译期守卫 token / 窗口断言 / cache⊂fabric 窗口 constexpr 助手 |
| `include/ch-cache/ch_stream_i_cache.h`（新） | `ChStreamICache`：只读特化（写请求 ⇒ 显式 `SlaveErr`，不下发写） |
| `include/ch-cache/ch_stream_d_cache.h`（新） | `ChStreamDCache`：读写（write-through · 写命中合并 · 错误失效命中行） |
| `include/ch-cache/AGENTS.md`（新） | 局部权威：边界 / 端口方向表 / 策略表 / 位段公式 / 支持集 / 复位排空表 |

### Tests

| File | Responsibility |
|---|---|
| `tests/test_ch_cache.cpp`（新） | 组件级判据：事务计数 + 顺序（冷 miss = 4 笔 `rd_req` / 温命中 = 0 笔 / 写穿 = 1+1 笔）、写错误失效、fill 原子性、替换驱逐、窗口旁路、非法请求失败、I-cache 写拒收、复位、stray 排空、`valid` fanin 判据、双后端 parity |
| `tests/compile_fail/ch_cache_*.cpp`（新 ×N） | 几何 / 宽度 / 窗口的编译负例 TU（固定 token）+ 正例对照 |

### Registration / Docs

| File | Responsibility |
|---|---|
| `scripts/verify_ch_cache_no_cpu_dep.sh`（新） | 双向零依赖 + `.d` 闭包 + `--self-test`（ch-cache→ch-cpu 红 / ch-cpu→ch-cache 红 / SoC 同时 include 绿） |
| `.github/workflows/ci.yml`（改） | 登记新护栏 |
| `.rddf/checks/guard-reachability.md`（改） | 登记表同步（派生 ⇒ 由 `verify_guard_reachability.sh` 复核） |
| `.rddf/checks/interconnect-adapter-field-contracts.md`（改） | `core:ch_cache` 行（tie / 转接 / 生成 / 拒收）+ 捕获测试名 |
| `scripts/lib/interconnect_field_contracts.py`（改） | R3 扫描面扩展 `tests/test_ch_cache*.cpp` + `--self-test` |
| `.rddf/checks/input-port-required-registry.md`（改） | 两个组件的 `rst_n` 行 + 判别性用例指针 |
| `include/AGENTS.md` / `AGENTS.md` / `include/ch-cache/AGENTS.md`（改/新） | 目录说明 / 护栏索引 / 计数锚点 |

---

### Task 1: 配置头 + 编译期守卫 + 窗口断言

**Files:**
- Create: `include/ch-cache/ch_cache_config.h`
- Create: `tests/compile_fail/ch_cache_width_violation.cpp`, `ch_cache_cap_pow2_violation.cpp`, `ch_cache_assoc_violation.cpp`, `ch_cache_line_violation.cpp`, `ch_cache_strb_width_violation.cpp`, `ch_cache_window_violation.cpp`, `ch_cache_positive_control.cpp`
- Modify: `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test** — 7 个编译负例 TU（每个只实例化一个非法模板参数组合，期望固定 token 出现在编译错误里）+ 1 个正例对照（合法几何可实例化）。
- [x] **Step 2: Run test to verify it fails** — `ctest --test-dir build -R "ch_cache_.*compile" --output-on-failure` ⇒ 期望全红（`ch_cache_config.h` 不存在 ⇒ 编译失败信息里无目标 token）。
- [x] **Step 3: Write minimal implementation** — `ch_cache_config.h`：`ChCacheConfig<AW,IDW,DW,SW,CAPACITY,ASSOC,LINE_SIZE>`（几何常量 + 位段常量 + 6 个 `static_assert` token）+ `ChCacheWindow` 断言助手（`window_is_valid` / `window_fits` / `size >= LINE_SIZE`）+ cache⊂fabric 窗口 constexpr 助手。
- [x] **Step 4: Run test to verify it passes** — 同 Step 2 的命令 ⇒ 6 个负例红在**指定 token**上 + 正例绿（`ctest` 条目显式注册 ⇒ `CTEST_TOTAL` 增量）。
- [x] **Step 5: Defer commit** — 按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

### Task 2: D-cache 读命中 / 读 miss fill（事务计数判据）

**Files:**
- Create: `include/ch-cache/ch_stream_d_cache.h`
- Create: `tests/test_ch_cache.cpp`

- [x] **Step 1: Write the failing test** — `TEST_CASE("ch-cache d-cache: cold miss issues exactly BEATS_PER_LINE downstream reads, warm hit issues none")`：冷 miss ⇒ 下游 `rd_req` **恰好 4 笔**（`len=0` · `burst=INCR` · `size=2` · `opcode=Get` · 地址 = line base + k*4）；再读同址 ⇒ **0 笔**下游读且数据一致。
- [x] **Step 2: Run test to verify it fails** — `./build/tests/test_ch_cache` ⇒ FAIL（组件尚未实现）。
- [x] **Step 3: Write minimal implementation** — `ChStreamDCache`：端口面 + 存储模型（整行 `ch_mem` / tag `ch_mem` / **可复位** valid 位向量 / 1-bit 替换指针 / fill 缓冲）+ `kIdle`/`kFillRd` 状态 + 命中路径组合 + miss fill 的 4 笔单拍读。
- [x] **Step 4: Run test to verify it passes** — `./build/tests/test_ch_cache` ⇒ PASS。
- [x] **Step 5: Defer commit** — 同上。

### Task 3: 写穿（write-through）+ 写命中合并 + 写 miss 不分配

**Files:**
- Modify: `include/ch-cache/ch_stream_d_cache.h`
- Modify: `tests/test_ch_cache.cpp`

- [x] **Step 1: Write the failing test** — `TEST_CASE("ch-cache d-cache: write-through issues one wr_addr + one wr_beat and waits for wr_resp")` + `TEST_CASE("ch-cache d-cache: write hit merges wstrb lanes and read-after-write hits")` + `TEST_CASE("ch-cache d-cache: write miss does not allocate")`。
- [x] **Step 2: Run test to verify it fails** ⇒ FAIL。
- [x] **Step 3: Write minimal implementation** — `kWriteThru` 状态 + `wr_addr`/`wr_beat` 下发（下游 `id` 恒 0）+ `wr_resp` 后按 `wstrb` 合并命中行（仅 Okay && !corrupt）+ 写 miss 不填行。
- [x] **Step 4: Run test to verify it passes** ⇒ PASS。
- [x] **Step 5: Defer commit** — 同上。

### Task 4: 错误语义 + fill 原子性 + 替换驱逐

**Files:**
- Modify: `include/ch-cache/ch_stream_d_cache.h`
- Modify: `tests/test_ch_cache.cpp`

- [x] **Step 1: Write the failing test** — `TEST_CASE("ch-cache d-cache: write error invalidates the hit line (no stale warm hit afterwards)")`（写命中遇 `resp!=Okay` / `corrupt` ⇒ 失效 ⇒ 重读产生**新** fill）+ `TEST_CASE("ch-cache d-cache: fill commits atomically (partial failure leaves the victim invalid)")` + `TEST_CASE("ch-cache d-cache: replacement prefers an invalid way then rotates")`。
- [x] **Step 2: Run test to verify it fails** ⇒ FAIL。
- [x] **Step 3: Write minimal implementation** — 错误判定 `(resp != Okay) || corrupt` · 写错误 ⇒ 失效命中行 · fill 逐拍累计 + **全成功才整行提交**（victim 先失效）· 替换：invalid 优先（way0 优先）→ 1-bit 指针轮换（提交后翻转）。
- [x] **Step 4: Run test to verify it passes** ⇒ PASS。
- [x] **Step 5: Defer commit** — 同上。

### Task 5: 窗口旁路 + 非法请求失败 + I-cache 只读特化

**Files:**
- Create: `include/ch-cache/ch_stream_i_cache.h`
- Modify: `tests/test_ch_cache.cpp`

- [x] **Step 1: Write the failing test** — `TEST_CASE("ch-cache: out-of-window request bypasses 1:1 without allocation")`（请求/响应字段逐字保留）· `TEST_CASE("ch-cache: illegal in-window request fails explicitly (len!=0 / size mismatch / unsupported opcode)")` · `TEST_CASE("ch-cache i-cache: write request is rejected with SlaveErr and no downstream write")`。
- [x] **Step 2: Run test to verify it fails** ⇒ FAIL。
- [x] **Step 3: Write minimal implementation** — `kBypass` 状态（1:1 透传 · 不缓存）· 窗口内非法请求按 ADR-094 §6.4 显式失败（读 `len+1` 拍 SlaveErr / 写排空后保持型 `wr_resp` SlaveErr · id 回显）· `ChStreamICache`（只读 + 写请求 ⇒ 排空后 SlaveErr · **不下发写**）。
- [x] **Step 4: Run test to verify it passes** ⇒ PASS。
- [x] **Step 5: Defer commit** — 同上。

### Task 6: 复位 + 流纪律 + stray 排空 + `valid` fanin 判据

**Files:**
- Modify: `include/ch-cache/ch_stream_d_cache.h`
- Modify: `include/ch-cache/ch_stream_i_cache.h`
- Modify: `tests/test_ch_cache.cpp`

- [x] **Step 1: Write the failing test** — `TEST_CASE("ch-cache: rst_n=0 clears valid bits and holds r_valid/wr_resp_valid low")`（fill 中途复位 ⇒ 状态清空 · 无陈旧响应）· `TEST_CASE("ch-cache: stray downstream response is drained and never forwarded")` · `TEST_CASE("ch-cache: valid does not combinationally depend on ready")`（lnode fanin 判据：节点清单 + 负例投毒 DUT）。
- [x] **Step 2: Run test to verify it fails** ⇒ FAIL。
- [x] **Step 3: Write minimal implementation** — 根级 `rst_n` 同步清空（状态 / valid 位向量 / 替换指针 / 缓冲 / 锁存）· `rst_n=0` 期间上游应答 `valid=0` · stray 响应按 `ready` 排空不上送 · `valid` 不组合依赖 `ready`。
- [x] **Step 4: Run test to verify it passes** ⇒ PASS。
- [x] **Step 5: Defer commit** — 同上。

### Task 7: 新护栏 `verify_ch_cache_no_cpu_dep.sh` + CI 登记 + 字段契约表 + 扫描面扩展

**Files:**
- Create: `scripts/verify_ch_cache_no_cpu_dep.sh`
- Modify: `.github/workflows/ci.yml`, `.rddf/checks/guard-reachability.md`, `.rddf/checks/interconnect-adapter-field-contracts.md`, `scripts/lib/interconnect_field_contracts.py`

- [x] **Step 1: Write the failing test** — 护栏的 `--self-test` 三条投毒：ch-cache include ch-cpu ⇒ 红 / ch-cpu include ch-cache ⇒ 红 / SoC 同时 include 两者 ⇒ 绿；字段契约表缺 `core:ch_cache` 行 ⇒ 红。
- [x] **Step 2: Run test to verify it fails** ⇒ 护栏不存在 ⇒ 红。
- [x] **Step 3: Write minimal implementation** — 护栏脚本（双向 include 扫描 + `.d` 闭包 + `--self-test` 投毒）+ `ci.yml` 登记 + `guard-reachability.md` 同步 + `core:ch_cache` 字段契约行（每条绑定真实 Catch2 捕获测试名）+ `interconnect_field_contracts.py` R3 扫描面扩展 `tests/test_ch_cache*.cpp`（含 `--self-test`）。
- [x] **Step 4: Run test to verify it passes** — `bash scripts/verify_ch_cache_no_cpu_dep.sh`（主 + `--self-test`）· `bash scripts/verify_interconnect_field_contracts.sh`（主 + `--self-test`）· `bash scripts/verify_guard_reachability.sh` ⇒ 全绿。
- [x] **Step 5: Defer commit** — 同上。

### Task 8: 双后端 parity + 计数锚点 + 文档 + spec delta

**Files:**
- Modify: `tests/test_ch_cache.cpp`, `tests/CMakeLists.txt`, `AGENTS.md`, `include/AGENTS.md`, `include/ch-cache/AGENTS.md`, `.rddf/checks/input-port-required-registry.md`
- Create: `openspec/changes/ch-cache-stream-native-2026-12/specs/ch-cache-stream-semantics/spec.md`

- [x] **Step 1: Write the failing test** — 用 `DUAL_BACKEND_TEST_PAIR` 把读命中 / 读 miss 计数 / 写穿 / 写错误失效 / 旁路 五条判据改为双后端跑；锚点未更新 ⇒ `verify_test_counts.sh` 红。
- [x] **Step 2: Run test to verify it fails** ⇒ 红（锚点漂移 / 无 verilator_e2e 标签）。
- [x] **Step 3: Write minimal implementation** — `add_dual_backend_test(test_ch_cache ...)` 注册（带 `verilator_e2e` 标签）· 按实增同步 `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / `EXAMPLES_TEST_SOURCES`（+ 派生的 `product-lines.md`）· `include/AGENTS.md` 目录说明 + `include/ch-cache/AGENTS.md`（边界 / 端口方向表 / 策略表 / 位段公式 / 支持集 / 复位排空表）· `input-port-required-registry.md` 两个组件的 `rst_n` 行（**测试注释不写带 `rst_n` 的组件类名**）· change-local spec delta（`## ADDED Requirements`，capability `ch-cache-stream-semantics`）。
- [x] **Step 4: Run test to verify it passes** — `ctest --test-dir build -R ch_cache --output-on-failure` + `bash scripts/verify_test_counts.sh` + 全部相关护栏 ⇒ 全绿。
- [x] **Step 5: Defer commit** — 同上。
