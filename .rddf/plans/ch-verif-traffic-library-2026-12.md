# ch-verif-traffic-library-2026-12 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 新建 `include/ch-verif/`（`ch::ch_verif`）—— canonical MemMapped 家族的测试侧三件套：`MemMappedDriver`（总线主端角色）+ `MemMappedResponder`（总线从端角色）+ 场景机制，使任意 MemMapped ch-* IP 可被读写且读回正确性有人判、错误路径族可测。

**Architecture:** 端口束按「对端视角」命名 ⇒ Driver 绑 `MemMappedMasterPorts` 面（驱 20 个 `ch_in`）、Responder 绑 `MemMappedSlavePorts` 面（驱 13 个 `ch_in`）。一拍由**唯一调度器**推进（驱动 → `eval_combinational` → 沿前采样 → 仅调度器 `tick()` → 沿前快照更新），BFM 永不自行 `tick()`。记分板按（BFM 实例 × 方向）各一条 FIFO，**`id` 只作逐笔断言不作键**。期望来源与观测点各有白名单（禁 training、禁读回 BFM 自己驱动的口）。

**Tech Stack:** C++23 · header-only（`include/ch-verif/`）· Catch2 v3.7（`tests/`）· CMake（`add_dual_backend_test` / compile-fail 目标）· bash 护栏（`scripts/verify_ch_verif_*.sh`）· canonical MemMapped（`include/interconnect/canonical/mem_mapped.h`）

**权威文档**：`docs/adr/ADR-104-ch-verif-traffic-library.md`（决策）· `docs/architecture/ch-verif-traffic-library-contract.md`（契约）· `openspec/changes/ch-verif-traffic-library-2026-12/design.md`（实现设计 + 5 条契约细化项）· `.rddf/improvements/ch-verif-traffic-library-2026-12.md`（V1–V13 + V-A-Amends）

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/ch-verif/ch_verif_mem_mapped.h` | 两个角色 + 调度器 + 结果/异常类型 + 位宽 `static_assert` |
| `include/ch-verif/ch_verif_scenario.h` | 场景 DSL（`Scenario` / `ScenarioStep`）+ 记分板（`Scoreboard`） |
| `include/ch-verif/ch_verif.h` | 聚合头（include 上述两个；**唯一**需登记进 `example-only-headers.tsv` 的头） |
| `include/ch-verif/AGENTS.md` | 库级约定：依赖白名单 · 不产生硬件节点 · 命名 · 登记面 · 异常纪律 |
| `scripts/verify_ch_verif_no_forbidden_dep.sh` | 依赖边界护栏：C1 正向白名单 / C2 生产面反向禁令 / C3 纯库 `.d` 闭包 + `--self-test` |
| `scripts/verify_ch_verif_oracle_whitelist.sh` | 期望/观测白名单护栏 + 业务魔数正则 + `--self-test` |

### Tests

| File | Responsibility |
|---|---|
| `tests/test_ch_verif_driver.cpp` | Driver 事务语义（单拍/多拍/反压/逐拍 resp·corrupt/写通道双 valid/低层原始入口/复位中止） |
| `tests/test_ch_verif_responder.cpp` | Responder 存储与协议机制（字节道公式 / INCR·FIXED / preload·peek / 错误注入 / 反压保持 / 复位保留存储） |
| `tests/test_ch_verif_scenario.cpp` | 场景机制 + 记分板（分方向 FIFO / `id` 逐笔断言 / 失败诊断 / 场景完成与超时分流） |
| `tests/test_ch_verif_guards.cpp` | 两个新护栏的 `--self-test` 正反用例（可机判的判别力自证） |
| `tests/compile_fail/ch_verif_bind_wrong_ports.cpp` | 负例：Driver 误绑 `SlavePorts` ⇒ 编译失败 |
| `tests/compile_fail/ch_verif_width_dw_mismatch.cpp` | 负例：`DW != 8*SW` ⇒ 编译失败 |
| `tests/compile_fail/ch_verif_width_sw_too_wide.cpp` | 负例：`SW > 8` ⇒ 编译失败 |
| `tests/compile_fail/ch_verif_width_addr_too_wide.cpp` | 负例：`AW > 64` ⇒ 编译失败 |
| `tests/compile_fail/ch_verif_width_id_too_wide.cpp` | 负例：`IDW > 64` ⇒ 编译失败 |
| `tests/compile_fail/ch_verif_width_ok_positive.cpp` | 正例对照：边界合法（`SW=8` / `DW=64` / `AW=64` / `IDW=64`）⇒ 编译通过 |
| `tests/odr/test_ch_verif_odr_a.cpp` + `tests/odr/test_ch_verif_odr_b.cpp` | 2-TU ODR 链接目标（两个 TU 都 include `ch-verif` 头并链接 `cpphdl`） |
| `examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp` | 端到端业务场景：ch-riscv mini SoC s1 MMIO 窗口（写寄存器 → 读回 → 触发 s0 RAM 写 → 读回比对 + 错误路径） |
| `examples/ch-riscv-soc-common/tests/ch_verif_dev_truth_table.h` | **器件合法性真值表**（RAM / RegBlock）—— **同一张表同时生成激励与期望**（禁两处各写一份） |

---

### Task 1: 库骨架 + 异常类型 + 位宽静态边界

**Files:**
- Create: `include/ch-verif/ch_verif_mem_mapped.h`
- Create: `include/ch-verif/ch_verif.h`
- Create: `tests/compile_fail/ch_verif_width_dw_mismatch.cpp`, `ch_verif_width_sw_too_wide.cpp`, `ch_verif_width_addr_too_wide.cpp`, `ch_verif_width_id_too_wide.cpp`, `ch_verif_width_ok_positive.cpp`
- Modify: `tests/CMakeLists.txt`（compile-fail 目标注册）

- [ ] **Step 1: Write the failing test** —— 建 5 个 compile-fail TU（4 负例 + 1 正例对照），负例 TU 只做实例化：

```cpp
// tests/compile_fail/ch_verif_width_dw_mismatch.cpp
#include "ch-verif/ch_verif.h"
using namespace ch::ch_verif;
template class MemMappedDriver<32, 1, 16, 4>;   // DW=16 != 8*SW=32 ⇒ 编译失败
```

- [ ] **Step 2: Run test to verify it fails** —— Run: `cmake --build build --target test_ch_verif_width_dw_mismatch` → Expected: 编译失败，诊断含 `ch-verif-width-mismatch`；正例对照 TU 编译通过。

- [ ] **Step 3: Write minimal implementation** —— 在 `ch_verif_mem_mapped.h` 顶部加位宽守卫 + 异常类型：

```cpp
namespace ch::ch_verif {
struct MemMappedError : std::runtime_error { using std::runtime_error::runtime_error; };
struct protocol_error   : MemMappedError {};
struct timeout_error    : MemMappedError {};
struct reset_abort_error: MemMappedError {};
struct binding_error   : std::logic_error {};

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct WidthGuard {
    static_assert(DW == 8 * SW,          "ch-verif-width-mismatch: DW MUST == 8*SW");
    static_assert(SW <= 8,               "ch-verif-sw-too-wide: SW MUST <= 8");
    static_assert(AW <= 64 && IDW <= 64, "ch-verif-port-too-wide: 端口宽度 MUST <= 64");
    static constexpr bool ok = true;
};
```

- [ ] **Step 4: Run test to verify it passes** —— Run: 4 个负例 TU 均以**对应 token** 编译失败 + 正例 TU 编译通过。

- [ ] **Step 5: Defer commit** —— 按仓内约定，execute 阶段不逐任务 commit；统一在 archive 阶段提交。

### Task 2: Driver 绑定校验 + 空闲值初始化（V2）

**Files:**
- Modify: `include/ch-verif/ch_verif_mem_mapped.h`
- Create: `tests/test_ch_verif_driver.cpp`
- Modify: `tests/CMakeLists.txt`（`add_dual_backend_test(test_ch_verif_driver ...)`）

- [ ] **Step 1: Write the failing test**

```cpp
// tests/test_ch_verif_driver.cpp
TEST_CASE("ch-verif driver rejects an internally driven port", "[ch-verif][driver]") {
    ch::ch_device<DutWithDrivenInput> dut;      // dut.io().x 已被 <<= 驱动
    auto& io = dut.instance().io();
    REQUIRE_THROWS_AS(ch::ch_verif::MemMappedDriver<32,1,32,4>(sim, io.up),
                      ch::ch_verif::binding_error);
}

TEST_CASE("ch-verif driver initialises every driven input to the table value", "[ch-verif][driver]") {
    // 构造后逐叶读回：5 个 *_ready == 1、valid == 0、wr_beat_last == 1
    REQUIRE(pv(sim, io.up.rd_beat_ready) == 1);
    REQUIRE(pv(sim, io.up.wr_resp_ready) == 1);
    REQUIRE(pv(sim, io.up.rd_req_valid) == 0);
    REQUIRE(pv(sim, io.up.wr_beat_last) == 1);
}
```

- [ ] **Step 2: Run test to verify it fails** —— Run: `cmake --build build --target test_ch_verif_driver && ./build/tests/test_ch_verif_driver` → Expected: 编译失败（`MemMappedDriver` 未定义）。

- [ ] **Step 3: Write minimal implementation** —— Driver 构造：`num_srcs()==0` 校验 + node id 在 `sim.data_map()` 校验 + 重复绑定表 + 逐叶空闲值写入（契约详文 §2.3 的 20 叶表）。

- [ ] **Step 4: Run test to verify it passes** —— Run: 同一命令 → Expected: 2 个用例 PASS。

- [ ] **Step 5: Defer commit**

### Task 3: Scheduler 一拍微步 + Driver 单拍事务（V3 前半）

**Files:**
- Modify: `include/ch-verif/ch_verif_mem_mapped.h`
- Modify: `tests/test_ch_verif_driver.cpp`

- [ ] **Step 1: Write the failing test** —— 构造「Driver → 从端 DUT」单拍读写：

```cpp
TEST_CASE("ch-verif driver single read returns data and resp", "[ch-verif][driver]") {
    // 从端 DUT 用固定值应答 0xCAFEBABE
    auto r = driver.read(0x8000'0000u, canonical::kOpGet, 2, canonical::kBurstIncr, /*id=*/7);
    REQUIRE(r.beats.size() == 1);
    REQUIRE(r.beats[0] == 0xCAFEBABEu);
    REQUIRE(r.resp.resp == canonical::kRespOkay);
    REQUIRE(r.resp.id == 7);
}
```

- [ ] **Step 2: Run test to verify it fails** —— Expected: 编译失败（`read` / `MemMappedReadResult` 未定义）。

- [ ] **Step 3: Write minimal implementation** —— `MemMappedScheduler::step_once()`（五阶段微步）+ Driver 的 `submit_read` / `read`（阻塞包装走 `run_until`）+ `MemMappedReadResult` / `MemMappedResp`。

- [ ] **Step 4: Run test to verify it passes** —— Expected: PASS。

- [ ] **Step 5: Defer commit**

### Task 4: Driver 反压 + 多拍 + 逐拍 resp·corrupt + last/拍数（V3）

**Files:**
- Modify: `include/ch-verif/ch_verif_mem_mapped.h`
- Modify: `tests/test_ch_verif_driver.cpp`

- [ ] **Step 1: Write the failing test** —— 4 条：① 反压（从端 `ready` 每 2 拍拉 1 次 ⇒ Driver 不丢拍不重发）② 多拍读（`len=1` ⇒ 收 2 拍、末拍 `last=1`）③ 中间拍 `resp=SlaveErr` 不得被末拍 `Okay` 掩盖 ④ `last` 位置错 ⇒ 抛 `protocol_error`。

- [ ] **Step 2: Run test to verify it fails** —— Expected: 失败（行为未实现）。

- [ ] **Step 3: Write minimal implementation** —— 逐拍收集 `(data, resp, corrupt, id, last)`；`last` 恰在第 `len` 拍 + 总拍 `len+1` 断言（不符 ⇒ `protocol_error`）；反压下 `valid` 保持到握手。

- [ ] **Step 4: Run test to verify it passes** —— Expected: 4 条 PASS。

- [ ] **Step 5: Defer commit**

### Task 5: Driver 写通道双 valid + 逐拍 data/wstrb + 低层原始入口（V3/V7）

**Files:**
- Modify: `include/ch-verif/ch_verif_mem_mapped.h`
- Modify: `tests/test_ch_verif_driver.cpp`

- [ ] **Step 1: Write the failing test** —— ① W 先于 AW（不 deadlock）② 同拍两 `valid` 皆 `ready` 各算一次 ③ 逐拍不同 `data`/`wstrb`（含 `wstrb=0`）④ 低层入口发保留 opcode / `kBurstWrap` / 超 `size` ⇒ 对端回 `SlaveErr`（**返回值**，不抛断言）。

- [ ] **Step 2: Run test to verify it fails** —— Expected: 失败。

- [ ] **Step 3: Write minimal implementation** —— `write` / `write_beats` / `write_raw`（参数面见 design.md §2.3）；`wr_addr_valid` 与 `wr_beat_valid` **各自**保持到各自 `ready` 握手后撤销。

- [ ] **Step 4: Run test to verify it passes** —— Expected: 4 条 PASS。

- [ ] **Step 5: Defer commit**

### Task 6: Responder 字节存储 + preload/peek + 字节道公式（V4）

**Files:**
- Modify: `include/ch-verif/ch_verif_mem_mapped.h`
- Create: `tests/test_ch_verif_responder.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing test** —— ① `wstrb=0b0101` 写 ⇒ 读回 `0xAA22CC44`（邻字节保持、无 RMW）② `preload` 图案 ⇒ `peek` 逐字节一致 ③ INCR 多拍跨字（`beat_addr(k)=addr0+k*(1<<size_log2)`）④ FIXED 同址重复写。

- [ ] **Step 2: Run test to verify it fails** —— Expected: 编译失败（`MemMappedResponder` 未定义）。

- [ ] **Step 3: Write minimal implementation** —— 稀疏 `std::map<uint64_t,uint8_t>` 存储 + `preload` / `peek` + `byte_addr(k,i) = (beat_addr(k) & ~(SW-1)) + i`。

- [ ] **Step 4: Run test to verify it passes** —— Expected: 4 条 PASS。

- [ ] **Step 5: Defer commit**

### Task 7: Responder 协议机制 + 错误注入 + 反压保持 + 复位保留存储（V4）

**Files:**
- Modify: `include/ch-verif/ch_verif_mem_mapped.h`
- Modify: `tests/test_ch_verif_responder.cpp`

- [ ] **Step 1: Write the failing test** —— ① 读 `len+1` 拍且末拍 `last=1`、逐拍 `id` 回显 ② 写收至 `last` 后发**单笔**保持型 `wr_resp` ③ `ready=0` 时响应保持 `valid`+payload ④ 注入 `(Okay, corrupt=1)` ⇒ 上层观测到 `corrupt=1` ⑤ 未知 opcode ⇒ 默认 `SlaveErr`（注入规则优先）⑥ 复位后字节存储内容**保留**。

- [ ] **Step 2: Run test to verify it fails** —— Expected: 失败。

- [ ] **Step 3: Write minimal implementation** —— `step()` 消费请求并产生应答 + `inject_error_rule` / `inject_error` + `notify_reset()`（清在途 / 保留存储）。

- [ ] **Step 4: Run test to verify it passes** —— Expected: 6 条 PASS。

- [ ] **Step 5: Defer commit**

### Task 8: 记分板（分方向 FIFO + 逐笔 id 断言）（V5/V7）

**Files:**
- Create: `include/ch-verif/ch_verif_scenario.h`
- Create: `tests/test_ch_verif_scenario.cpp`

- [ ] **Step 1: Write the failing test** —— ① 记分板按（BFM 实例 × 方向）各一 FIFO ⇒ 两个 Driver 同 `id` 不串配 ② 同 Driver 读写同 `id` 并行不串配 ③ 同方向乱序 ⇒ 判失败 ④ 写数据拍（无 `id`）按所属写上下文 + 已握手拍计数配对。

- [ ] **Step 2: Run test to verify it fails** —— Expected: 编译失败（`Scoreboard` 未定义）。

- [ ] **Step 3: Write minimal implementation** —— `Scoreboard`（每方向 FIFO + 逐笔 `id` 断言 + 计数）。

- [ ] **Step 4: Run test to verify it passes** —— Expected: 4 条 PASS。

- [ ] **Step 5: Defer commit**

### Task 9: 场景机制（V13）

**Files:**
- Modify: `include/ch-verif/ch_verif_scenario.h`
- Modify: `tests/test_ch_verif_scenario.cpp`

- [ ] **Step 1: Write the failing test** —— ① 步骤顺序执行 ② 失败即停且异常消息含**步骤号 + 端口名**（`REQUIRE_THROWS_WITH`）③ `Scenario::run()` 完成 ⇒ 正常返回；超时 ⇒ `timeout_error` ④ 并发用例走 Scheduler + 句柄 API（不受顺序 DSL 限制）。

- [ ] **Step 2: Run test to verify it fails** —— Expected: 失败。

- [ ] **Step 3: Write minimal implementation** —— `Scenario` / `ScenarioStep`（`read` / `write` / `expect` / `inject_error_rule` / `ready_script`）+ 失败诊断。

- [ ] **Step 4: Run test to verify it passes** —— Expected: 4 条 PASS。

- [ ] **Step 5: Defer commit**

### Task 10: 依赖边界护栏 + FABRIC_DENY（V10）

**Files:**
- Create: `scripts/verify_ch_verif_no_forbidden_dep.sh`
- Modify: `scripts/verify_interconnect_fabric_boundary.sh`（`FABRIC_DENY` 增项 + `--self-test` 投毒）
- Modify: `.github/workflows/ci.yml`
- Modify: `.rddf/checks/guard-reachability.md`
- Modify: `tests/CMakeLists.txt`（纯库编译目标：源码仅 include `ch-verif/**` 公共头）

- [ ] **Step 1: Write the failing test** —— 护栏 `--self-test` 的 4 条投毒/正例（C1 白名单外目录必红 · C2 生产库反向 include 必红 · C3 `.d` 闭包含禁项必红 · 标准库头 `<vector>`/`<stdexcept>` **不误报**）。

- [ ] **Step 2: Run test to verify it fails** —— Run: `bash scripts/verify_ch_verif_no_forbidden_dep.sh --self-test` → Expected: 脚本不存在。

- [ ] **Step 3: Write minimal implementation** —— 三判据实现（C1 只扫 `include/ch-verif/**` + `<...>` 豁免 · C2 扫 `include/**`（除自身）+ `src/**` · C3 匹配 `CMakeFiles/<target>.dir/` 路径段的 `.d`）+ `FABRIC_DENY` 增 `("ch-verif", …)` + 其投毒。

- [ ] **Step 4: Run test to verify it passes** —— Run: 两个护栏的 `--self-test` 均绿；`bash scripts/verify_guard_reachability.sh` 绿。

- [ ] **Step 5: Defer commit**

### Task 11: 期望白名单 + 业务魔数护栏 + 登记面 + ODR 目标（V6/V9/V10/V11）

**Files:**
- Create: `scripts/verify_ch_verif_oracle_whitelist.sh`
- Modify: `.rddf/checks/example-only-headers.tsv`（+1 行）+ `scripts/verify_example_only_headers.sh`（`EXPECTED` 70 → 71）
- Create: `tests/odr/test_ch_verif_odr_a.cpp`, `tests/odr/test_ch_verif_odr_b.cpp` + `tests/CMakeLists.txt`（2-TU 链接目标）
- Create: `tests/test_ch_verif_guards.cpp`

- [ ] **Step 1: Write the failing test** —— 护栏 `--self-test`：① 缺 `// @expect-source:` 必红 ② 期望赋值右值含 `get_port_value(` 必红 ③ 注入 `0x8000_1234` 必红 ④ 合法 `0`/`SW`/`DW` 常量 + 完整登记注释集**不误报**。

- [ ] **Step 2: Run test to verify it fails** —— Expected: 脚本不存在。

- [ ] **Step 3: Write minimal implementation** —— 三条判据 + 正反 fixture；登记 1 条 + `EXPECTED` 71；2-TU ODR 链接目标（两个 TU 都 include `ch-verif` 头并链接 `cpphdl`）。

- [ ] **Step 4: Run test to verify it passes** —— Run: `bash scripts/verify_ch_verif_oracle_whitelist.sh --self-test` · `bash scripts/verify_example_only_headers.sh` · `ctest -R test_ch_verif_odr` → Expected: 全绿。

- [ ] **Step 5: Defer commit**

### Task 12: 三个具名 DUT 的行为用例 + 多主争用 + 边界用例（V7）

**Files:**
- Modify: `tests/test_ch_verif_driver.cpp`, `tests/test_ch_verif_responder.cpp`, `tests/test_ch_verif_scenario.cpp`

- [ ] **Step 1: Write the failing test** —— ① RAM：写后读回 == 手推期望；非法 `size/len/burst/opcode` ⇒ **返回** `SlaveErr`；`id` 回显 ② RegBlock：RO 写回 `Okay` 且值不变；W1C 写 1 清位 ③ cache（**同一实例** `up` Driver + `down` Responder）：冷 miss 4 笔下游读 · 温命中 0 笔 · `corrupt=1` ⇒ 行失效并重发同址读 ④ bridge：`fabric` 注入 `(Okay, corrupt=1)` ⇒ CPU 侧 `R.status == SlaveErr`；对照 `corrupt=0` ⇒ `Okay` ⑤ ≥2 Driver 争用同一 Core：最终都被服务 · 同从口不并发 · 异从口可并发 ⑥ 边界 B-1..B-10（复位中止 · `len=0↔len>0` 切换 · `wstrb=0`/窄传/超 `size` · 非对齐 · `len=255` · 地址回绕 · W 先于 AW · 同 `id` 不串配 · 重复绑定抛错 · 拍间 gap 不超时）。

- [ ] **Step 2: Run test to verify it fails** —— Expected: 失败（行为未实现或期望未达成）。

- [ ] **Step 3: Write minimal implementation** —— 补齐缺口（不改既有期望口径）。

- [ ] **Step 4: Run test to verify it passes** —— Run: `ctest -R 'test_ch_verif_(driver|responder|scenario)'` → Expected: 全绿（含双后端两遍）。

- [ ] **Step 5: Defer commit**

### Task 13: examples 端到端业务场景 + 器件真值表（V7）

**Files:**
- Create: `examples/ch-riscv-soc-common/tests/ch_verif_dev_truth_table.h`
- Create: `examples/ch-riscv-soc-common/tests/test_ch_verif_soc_scenario.cpp`
- Modify: `examples/ch-riscv-soc-common/CMakeLists.txt`（同款 `set_tests_properties`：`LABELS base;verilator_e2e` + `RESOURCE_LOCK verilator_backend` + PATH env + `TIMEOUT`）

- [ ] **Step 1: Write the failing test** —— 场景「写 s1 MMIO 寄存器 → 读回 → 触发 s0 RAM 写 → 读回比对」+ 一条错误路径（窗口外访问 ⇒ `SlaveErr`）；**期望值来自 `ch_verif_dev_truth_table.h` 的同一张表**（同一张表同时生成激励与期望）。

- [ ] **Step 2: Run test to verify it fails** —— Expected: 编译失败（场景与真值表未定义）。

- [ ] **Step 3: Write minimal implementation** —— 真值表头文件 + 场景用例 + 注册。

- [ ] **Step 4: Run test to verify it passes** —— Run: `ctest -R test_ch_verif_soc_scenario` → Expected: PASS。

- [ ] **Step 5: Defer commit**

### Task 14: 治理面同步 + 锚点 + 全量护栏 + 双后端真实执行证据（V8/V11/V12/V-A-Amends）

**Files:**
- Modify: `docs/adr/ADR-098-*.md`（§2.6 D6 dated 段）· `docs/adr/ADR-101-*.md`（§2.5 D5 dated 段）· `include/AGENTS.md`（分类表具名例外行 + `STRUCTURE` 目录树）· `docs/architecture/generic-interconnect-architecture.md`（§10 表行）· 根 `AGENTS.md`（**五个** CI 锚点数字，**只原地改数字**）· `.rddf/checks/`（一行变更记录）
- Modify: `openspec/changes/ch-verif-traffic-library-2026-12/tasks.md`（勾选进度）

- [ ] **Step 1: Write the failing test** —— 判据实跑：① `git diff --stat` 文件集 == V-A-Amends 的「文件 × 改动点」并集，且两个 ADR 文件的 hunk 仅覆盖 dated 段 ② 根 `AGENTS.md` 五个锚点 == `ctest -N` 实测 ③ 双后端 marker `DUAL_BACKEND: verilator=RAN` 在 `ctest -L verilator_e2e` 输出中可 grep 到。

- [ ] **Step 2: Run test to verify it fails** —— Expected: 锚点未同步 ⇒ 红。

- [ ] **Step 3: Write minimal implementation** —— dated 段 + 分类表 + §10 同步 + 锚点数字 + `.rddf/checks/` 变更记录 + V8 的 sha256 前后比对用例（绑定 BFM 前后扁平 Verilog 逐字节相同 + 一次 `ch_reg` 投毒证明必红）。

- [ ] **Step 4: Run test to verify it passes** —— Run: `ctest -L verilator_e2e -R 'ch_verif'`（marker 可见）+ 13 个既有护栏逐条实跑（命令 + 退出码记入验收报告）+ `wc -c AGENTS.md` ≤ 73,728。

- [ ] **Step 5: Defer commit**

---

## Self-Review（写完后对照 spec 自查）

1. **Spec 覆盖**：delta 的 10 条 Requirement 全部有对应 task —— req-roles→T1/T2 · req-binding→T2 · req-timing→T3/T4 · req-transaction→T4/T5 · req-errors→T1/T4 · req-responder→T6/T7 · req-oracle→T11 · req-dependency→T10 · req-not-hardware→T1/T14 · req-coverage-form→T9/T12/T13。V1–V13 + V-A-Amends 全部落到 task（T1–T14）⇒ 无空缺。
2. **占位符扫描**：无 TBD / TODO / implement later / 「Similar to Task N」/「Write tests for the above」；每步给出实际签名、断言与命令。
3. **类型一致性**：`MemMappedDriver` / `MemMappedResponder` / `MemMappedScheduler` / `MemMappedResp` / `MemMappedReadResult` / `MemMappedWrBeatSpec` / `Scoreboard` / `Scenario` 的名字与签名在 T1–T9 与 design.md §2 一致；异常类型 `protocol_error` / `timeout_error` / `reset_abort_error` / `binding_error` 在 T1 定义、T4/T7/T9 使用一致。
