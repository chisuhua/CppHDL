# stream-wrapper-incremental-hooks-2026-12 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 在既有 `test_stream_full_decerr.cpp` 增加 **D6**，把封装层三个用户可踩语义（B 回传 / SLVERR 透传 / per-leg 单 outstanding）从「注释」升级为机械判据。

**Architecture:** 复用该文件既有的 `Rig`（`StreamFullIc` 全腿 tie-off）与手推期望风格；D6 一个 `TEST_CASE`、三个独立 `SECTION`、每个 SECTION 独立 `Rig`。判据只加测试，不改引擎（`stream_interconnect_s6.h` 仅用于变异自证，临时改后必须还原重建）。

**Tech Stack:** C++23 · Catch2 · CppHDL 解释器 · `StreamFullIc` 交付 wrapper。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `examples/stream-full-soc/tests/test_stream_full_decerr.cpp` | **修改（唯一实现文件）**：新增 D6 三 SECTION；沿用现有 `Rig` / `u64` / 手推期望风格 |

### Tests

| File | Responsibility |
|---|---|
| 同上 | D6 即判据本体（本 change 是 test-only，无产品代码） |

---

### Task 1: D6 —— 封装三钩子判据（B 回传 / SLVERR / per-leg）

**Files:**
- Modify: `examples/stream-full-soc/tests/test_stream_full_decerr.cpp`（文件末尾追加）

- [ ] **Step 1: 写 D6（三个 SECTION · 每段独立 Rig）**

在文件末尾追加 `TEST_CASE("decerr D6: wrapper hooks — B return / SLVERR passthrough / per-leg gate", "[stream][decerr]")`：

- **SECTION("B forward")**：`m0` mapped 写 → kDtcm（表 w1 ⇒ s1），`awid=7`、`awlen=0`、
  `s1.awready=s1.wready=1`；AW 握手后撤 `awvalid/wvalid`；`m0.bready=0`；`s1.bvalid=1/0`
  + `s1.bid=7`；`eval_combinational()` ⇒ 断言 `m0.bvalid==1 && m0.bid==7`；tick 后仍保持；
  `m0.bready=1` tick ⇒ `m0.bvalid==0`（B 握手 = 完成点，非 wlast）。
- **SECTION("SLVERR passthrough")**：两个独立 Rig。
  - 写向：mapped 写（同上）→ `s1.bvalid=1/bresp=2/bid=9` ⇒ `m0.bresp==2`（逐值；不得 0/3）、`m0.bid==9`。
  - 读向：mapped AR（kDtcm · arlen=3 · arid=4）握手后，`s1` 逐拍 `rvalid=1/rresp=2`，仅末拍
    `rlast=1`；每拍 `eval_combinational()` 后断言 `m0.rresp==2`、`rlast` 形态；同时断言
    `s1.rresp==2`（slave 侧观测值与源一致）。
- **SECTION("per-leg single outstanding")**：`m0.bready=0`；第一笔写 kDtcm（s1）完成 AW 握手
  （`act[0]=1`）；随后 `m0.awaddr=kItcm`（同腿另一空闲从口 s0）、`awvalid=1`、`s0.awready=1`；
  `eval_combinational()` ⇒ **`m0.awready==0` 且 `s0.awvalid==0`**（在途期间不转发）；
  再给 `s1.bvalid=1/bresp=0/bid=1` 且 `m0.bready=1`，tick 消费 B ⇒ 第二笔此时才被转发
  （`s0.awvalid==1` / `m0.awready==1`）。

- [ ] **Step 2: 构建并跑 D6（预期绿 —— 引擎已实现，本项是回归防护）**

Run:
```bash
cmake --build build --target test_stream_full_decerr -j$(nproc)
./build/examples/stream-full-soc/test_stream_full_decerr "decerr D6*" -s
```
Expected: PASS（若红 ⇒ 按 improvement 的「缺陷暴露怎么办」：保留探针 + 另立
`backlog: stream-wrapper-hooks-impl-defect`，**不在本项内改引擎**）。

- [ ] **Step 3: 跑既有 D1–D5 + v7A/B/C（负对照）**

Run: `./build/examples/stream-full-soc/test_stream_full_decerr`
Expected: 既有 8 个 TEST_CASE 全绿 + D6 绿。

- [ ] **Step 4: 变异自证 #1（B 转发）**

临时改 `include/axi4/stream_interconnect_s6.h` 的 B 平面：
`m[i]->bvalid = select(act_i, bv, bp);` → `m[i]->bvalid = select(act_i, ch_bool(false), bp);`
重建 + 跑 D6 ⇒ **"B forward" 红**；还原 + 重建 ⇒ 绿。

- [ ] **Step 5: 变异自证 #2（SLVERR 透传）**

临时把 `m[i]->bresp = select(act_i, br, ...)` 与 `m[i]->rresp = select(act_i, rresp, ...)`
中的 `br` / `rresp` 改成 `ch_uint<2>(0_d)`；重建 + 跑 D6 ⇒ **"SLVERR passthrough" 红**；
还原 + 重建 ⇒ 绿。

---

### Task 2: 变异自证 #3 + 回归 / 锚点 / 文档收口

**Files:**
- Modify: `openspec/changes/stream-wrapper-incremental-hooks-2026-12/tasks.md`

- [ ] **Step 1: 变异自证 #3（per-leg 门控）**

临时改 AW 请求条件：`... & (ch_bool((*act[i])) == ch_bool(false)) & notbusy;` 删掉
`act[i]==false` 这一项；重建 + 跑 D6 ⇒ **"per-leg single outstanding" 红**（第二笔被转发）；
还原 + 重建 ⇒ 绿。⚠️ 变异必须打掉 **per-leg 门控**（不是 per-slave busy）。

- [ ] **Step 2: 目标 target 双跑**

Run: `ctest --test-dir build -R 'test_stream_full_decerr|test_stream_full_diff' --output-on-failure`
Expected: 2/2 PASS。

- [ ] **Step 3: 护栏（不新增 target ⇒ 锚点必须不变）**

Run: `bash scripts/verify_test_counts.sh && bash scripts/verify_example_test_wiring.sh && bash scripts/verify_example_assertion_quality.sh`
Expected: PASS。

- [ ] **Step 4: 记录变异结果并勾选 tasks**

在 `tasks.md` 写明 3 条变异的红/绿与还原重建；把 `- [ ]` 全部置 `- [x]`。

- [ ] **Step 5: 提交**

按路径 `git add` 测试源 + tasks，`git commit -F <msg-file>`（一次 shell 调用一条命令）。
