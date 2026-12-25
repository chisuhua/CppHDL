# stream-component-library-2026-12 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 新建 `include/ch-stream/` 库（ns `ch::ch_stream_component`），交付 **pilot 组件 `ChStreamMux<N, T>`** —— 一个 `ch::Component` 子类，把 `chlib::stream_mux` 的 ready/valid 语义**原样**包成**平铺具名端口**（端口名与 C++ 成员同名同形），供仓外 C++ 用户用 `ch::ch_module<>` 装配。

**Architecture:** 薄适配器（零算法）—— 行为/握手/时序的唯一持有者是 `chlib::stream_mux`，本库只做「端口构造 + ready 链接线」。零算法由三层证据承担：① 依赖护栏（denylist-primary，只证分层）② **行为调用白名单**（机判：对 `chlib` 的行为调用符号只允许 `stream_mux`）③ 手推 golden + 针对性变异（兜底）。**公开契约先锁、表示机制后定**：路数支持集 `{2,3,4,8}`（含非 2 次幂 `N=3` ⇒ 越界编码可测）+ 平铺访问面已由 ADR-100 锁定；`__io` 内数组成员的端口注册语义仓内零先例 ⇒ 由 Task 1 的可失败探针在实现期选形态（A：能生成同名平铺成员的参数化结构 / B：模板特化 + 显式平铺成员），**回退不改公开契约**。

**Tech Stack:** C++23 · Catch2 v3.7（`add_dual_backend_test` 双后端：interpreter + Verilator）· CMake · `chlib` stream 组合子族 · 仓内护栏脚本范式（`verify_ch_dev_no_forbidden_dep.sh` 同形）

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/ch-stream/ch_stream_mux.h` | `ChStreamMuxPorts<N,T>`（平铺具名端口结构体）+ `ChStreamMux<N,T>`（`ch::Component` 子类：几何守卫 / `T` trait 守卫 / `describe()` 的委托与 ready 链） |
| `include/ch-stream/AGENTS.md` | 两张依赖表（表 1 本库正向允许/禁止 · 表 2 反向禁止）+ 端口方向表 + 几何表 + 命名判据 + 「薄适配器、零算法」纪律 + 与 `chlib`/`ch-cache`/`ch-cpu`/`ch-dev`/`interconnect` 的边界分工 |
| `include/ch-stream.h` | 仓外聚合入口（顶层公共头 ⇒ MUST 登记进公开 API 活账「登记清单」） |
| `scripts/verify_ch_stream_no_forbidden_dep.sh` | 专属护栏：denylist-primary + **行为调用白名单** + 反向同守 + `.d` 闭包 + `--self-test` 投毒自证 |

### Tests

| File | Responsibility |
|---|---|
| `tests/test_ch_stream_mux.cpp` | 端口面（平铺 + 无 `unnamed_*`）· 与 `chlib::stream_mux` 逐拍等价 · 越界（`N=3`）· 背压保持（前提成立）· **stall 改 select ⇒ 按组合语义改选**（判别用例）· `N=2/3/4/8` 各 1 个 `DUAL_BACKEND_TEST_PAIR` |
| `tests/compile_fail/ch_stream_n_violation.cpp` | 负例 1：`N=1` ⇒ token `ch_stream_component_n_violation` |
| `tests/compile_fail/ch_stream_n_set_violation.cpp` | 负例 2：`N=5` ⇒ 同 token（支持集守卫） |
| `tests/compile_fail/ch_stream_payload_violation.cpp` | 负例 3：`T=int` ⇒ 显式 trait / `static_assert` token `ch_stream_component_payload_violation` |
| `tests/compile_fail/ch_stream_positive_control.cpp` | 正例对照 TU（`N=4` + `T=ch_uint<8>` 编译通过） |
| `tests/fixtures/ch_stream_ports/` | Task 1 的形态 A 可行性探针 fixture（端口名逐根 + C++ 访问写法） |

---

### Task 1: 形态 A 可行性探针（**决定实现形态，不改公开契约**）

**Files:**
- Create: `tests/fixtures/ch_stream_ports/ch_stream_ports_probe.h`
- Create: `tests/test_ch_stream_mux.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: 写失败测试** —— 在 `tests/test_ch_stream_mux.cpp` 里加一个 TEST_CASE，用**候选形态 A**（`std::array<StreamPorts<T>, N>` 装在 `__io` 内）构造一个 2 路探针组件，断言产物端口表里出现 `in0_payload` / `in0_valid` / `in0_ready` / `in1_payload` / `in1_valid` / `in1_ready` / `out_payload` / `out_valid` / `out_ready` / `select` 且**无** `unnamed_input_N` / `unnamed_output_N`：

```cpp
TEST_CASE("ch-stream ports probe: flat member names are registered as IO", "[ch-stream][probe]") {
    // 探针组件：__io 内用 std::array 装 2 路 StreamPorts，构造期注入 "in0_"/"in1_" 前缀
    // 断言：端口表含 in0_payload..in1_ready / out_payload / out_valid / out_ready / select
    //      且不含任何 unnamed_input_N / unnamed_output_N
    REQUIRE(ports.size() == 10);
    for (const auto &name : ports) {
        REQUIRE(name.find("unnamed_") == std::string::npos);
        REQUIRE(name.rfind("in0_", 0) == 0 || name.rfind("in1_", 0) == 0 ||
                name == "out_payload" || name == "out_valid" || name == "out_ready" || name == "select");
    }
}
```

- [ ] **Step 2: 跑测试确认失败** —— `cmake --build build --target test_ch_stream_mux -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` ⇒ 预期 FAIL（探针组件尚不存在 ⇒ 编译错误或断言不满足）。
- [ ] **Step 3: 写最小实现** —— 只写**探针**用的最小组件（`tests/fixtures/ch_stream_ports/ch_stream_ports_probe.h`）：`__io` 内一个 `std::array<StreamPorts<T>, 2>` + 一个 `out` + 一个 `select`；`StreamPorts<T>` 持 3 根 `ch_in/ch_out` 成员 + 构造期前缀参数。**不写** `ChStreamMux` 本体。
- [ ] **Step 4: 跑测试确认通过** —— 同 Step 2 的命令 ⇒ 预期 PASS（形态 A 可行）或 FAIL（形态 A 不可行 ⇒ **记录结论**并转形态 B）。
- [ ] **Step 5: 记录结论并回写 ADR** —— 探针结论写进 `openspec/changes/stream-component-library-2026-12/design.md`（新建）：「形态 A 可行 / 不可行」+ 逐根端口名 + C++ 访问写法；**若不可行** ⇒ 实现形态改用 **B（模板特化 + 显式平铺成员）**，**公开支持集 `{2,3,4,8}` 与平铺访问面保持不变** ⇒ 并在 ADR-100 的「表示机制」处回写结论（不改公开契约）。

---

### Task 2: `ChStreamMuxPorts` + `ChStreamMux` 骨架（Component + 平铺端口）

**Files:**
- Create: `include/ch-stream/ch_stream_mux.h`
- Modify: `tests/test_ch_stream_mux.cpp`

- [ ] **Step 1: 写失败测试** —— 断言 `ChStreamMux<4, ch_uint<8>>` 是 `ch::Component` 子类、`__io` 持有端口结构体、成员**平铺具名**（`in0_payload` … `in3_ready` · `select` · `out_payload` · `out_valid` · `out_ready`），且**不存在** `in[i].payload` 这类索引访问（编译期不可用 ⇒ 用 `static_assert`/概念探测证明）。
- [ ] **Step 2: 跑测试确认失败** —— `cmake --build build --target test_ch_stream_mux -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` ⇒ 预期 FAIL（`ChStreamMux` 未定义）。
- [ ] **Step 3: 写最小实现** —— `include/ch-stream/ch_stream_mux.h`：

```cpp
#pragma once
// include/ch-stream/ch_stream_mux.h —— ChStreamMux：chlib::stream_mux 的薄 Component 包装
//   · 行为/握手/时序的唯一持有者 = chlib::stream_mux（零行为重实现）
//   · 公开契约（ADR-100）：路数支持集 {2,3,4,8}；端口与 C++ 成员**平铺同名**；无 rst_n
//   · 形态由探针结论决定（A 参数化结构 / B 模板特化），公开契约不变
#include "ch.hpp"
#include "chlib/stream.h"
#include "component.h"
#include <string>

namespace ch::ch_stream_component {

template <unsigned N, typename T>
class ChStreamMux;

// 平铺端口结构体：每路 3 根 + 下游 3 根 + select
template <unsigned N, typename T>
struct ChStreamMuxPorts;

template <unsigned N, typename T>
class ChStreamMux : public ch::Component {
public:
    __io(/* 平铺成员：in0_payload..in{N-1}_ready · select · out_payload · out_valid · out_ready */);

    ChStreamMux(ch::Component *parent = nullptr, const std::string &name = "ch_stream_mux")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }
    void describe() override;
};

} // namespace ch::ch_stream_component
```

⚠️ `__io` 内必须是**平铺具名**成员（形态 A 用生成式写法时也 MUST 产出 `in{i}_payload` 这类**同名**成员 ⇒ 若形态 A 只能产出索引访问 ⇒ 形态 A **不合格** ⇒ 转形态 B）。
- [ ] **Step 4: 跑测试确认通过** —— 同 Step 2 ⇒ 预期 PASS。
- [ ] **Step 5: 延后 commit** —— 按仓内约定，execute 阶段不逐任务 commit（archive 阶段统一提交）。

---

### Task 3: 行为委托 `chlib::stream_mux` + ready 链（ADR-054 形态 E）

**Files:**
- Modify: `include/ch-stream/ch_stream_mux.h`
- Modify: `tests/test_ch_stream_mux.cpp`

- [ ] **Step 1: 写失败测试** —— 用**手推**期望断言 mux 语义：`in[i].ready == (select == i) & out_ready`；`out_valid == in[select].valid`；`out_payload == in[select].payload`（含 `select` 越界 ⇒ `out_valid == 0` 且全部 `in[i].ready == 0`，取 `N=3` 用例）。
- [ ] **Step 2: 跑测试确认失败** —— 预期 FAIL（`describe()` 未接线 ⇒ ready 恒 0 / valid 恒 0）。
- [ ] **Step 3: 写最小实现** —— `describe()` 内按 `chlib-stream-ready-ownership` 契约接线（**先** `as_master()` 建字段节点 ⇒ **再**传组合子；ready 链**必须**用 `<<=`，MUST NOT 用 `operator=` 重绑定）：

```cpp
void describe() override {
    std::array<ch_stream<T>, N> inputs;
    for (auto &s : inputs) { s.as_master(); }          // MUST 先建字段节点
    for (unsigned i = 0; i < N; ++i) {
        inputs[i].payload = ch_uint<TW>(io().in_payload[i].impl());  // 形态 B 写法
        inputs[i].valid   = ch_bool(io().in_valid[i].impl());
    }
    auto mux = chlib::stream_mux<N, T>(inputs, ch_uint<compute_idx_width(N)>(io().select.impl()));
    for (unsigned i = 0; i < N; ++i) {
        io().in_ready[i] <<= mux.input_streams[i].ready;   // MUST 用 <<=
    }
    io().out_payload <<= mux.output_stream.payload;
    io().out_valid   <<= mux.output_stream.valid;
    mux.output_stream.ready <<= io().out_ready;            // 形态 E：覆盖默认恒就绪
}
```

⚠️ `T` 的位宽取法：若 `T` 不是 `ch_uint<W>`/`ch_bool` ⇒ 由 Task 4 的 trait 守卫在编译期拒收（不靠本步的隐式转换）。
- [ ] **Step 4: 跑测试确认通过** —— 同 Step 2 ⇒ 预期 PASS（interpreter 路径）。
- [ ] **Step 5: 延后 commit**。

---

### Task 4: 几何守卫 + `T` 支持包络（编译期 token）

**Files:**
- Modify: `include/ch-stream/ch_stream_mux.h`
- Create: `tests/compile_fail/ch_stream_n_violation.cpp`
- Create: `tests/compile_fail/ch_stream_n_set_violation.cpp`
- Create: `tests/compile_fail/ch_stream_payload_violation.cpp`
- Create: `tests/compile_fail/ch_stream_positive_control.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: 写失败测试** —— 注册 **3 个独立编译负例 CTest**（仓内机制：`tests/chlib/compile_fail/expect_compile_failure.cmake` 每次只接 **1 个 `SRC` + 1 个 `TOKEN`**）：

```cmake
add_compile_failure_test(ch_stream_n_violation
    SOURCES ch_stream_n_violation.cpp
    TOKEN ch_stream_component_n_violation)
add_compile_failure_test(ch_stream_n_set_violation
    SOURCES ch_stream_n_set_violation.cpp
    TOKEN ch_stream_component_n_violation)
add_compile_failure_test(ch_stream_payload_violation
    SOURCES ch_stream_payload_violation.cpp
    TOKEN ch_stream_component_payload_violation)
```
- [ ] **Step 2: 跑测试确认失败** —— `ctest --test-dir build -R "ch_stream_.*violation" --output-on-failure` ⇒ 预期 FAIL（守卫未实现 ⇒ 负例**编译通过** ⇒ 守卫 token 缺失）。
- [ ] **Step 3: 写最小实现** —— 在 `ChStreamMux` 内加类作用域守卫：

```cpp
static_assert(N >= 2, "ch_stream_component_n_violation: N MUST be >= 2");
static_assert(N == 2 || N == 3 || N == 4 || N == 8,
              "ch_stream_component_n_violation: N MUST be one of {2,3,4,8}");
// T 支持包络（本 pilot 的设计范围）：ch_uint<W> / ch_bool；>64 位与 bundle 不支持
```
⚠️ `>64` 的理由是**顶层 Verilator 端口 ≤64 位**（不是内部流普遍限制）· bundle 拒绝的理由是**顶层不用 bundle struct** ⇒ 两条拒绝路径都走**显式 trait + `static_assert`**（token `ch_stream_component_payload_violation`），**不**依赖模板实例化的偶然报错。
- [ ] **Step 4: 跑测试确认通过** —— 同 Step 2 ⇒ 预期 PASS（3 个负例各按 token 命中）+ 正例对照 TU 编译通过。
- [ ] **Step 5: 延后 commit**。

---

### Task 5: 越界 + 背压 + **stall 改 select 判别用例**

**Files:**
- Modify: `tests/test_ch_stream_mux.cpp`

- [ ] **Step 1: 写失败测试** —— 三组用例：(a) **越界**（`N=3`）：`select=3` ⇒ `out_valid==0` **且** 全部 `in[i].ready==0`；(b) **背压保持**（前提成立：调用方在 `out_valid && !out_ready` 期间保持 `select` 与被选中上游稳定）⇒ payload/valid 保持；(c) **判别用例**：stall 期**改变** `select` ⇒ 输出**按组合语义改选**（⇒ ⇒ 若实现偷偷加了 select 锁存，本用例观察不到改选 ⇒ **判红**）。
- [ ] **Step 2: 跑测试确认失败** —— 预期 FAIL（(a)(c) 在未接线的实现下 ready/valid 恒 0 ⇒ 语义不符）。
- [ ] **Step 3: 写最小实现** —— 若 Task 3 的接线已正确 ⇒ 本步**只**补测试所需的 `DUAL_BACKEND_TEST_PAIR` 封装与 `N=3` 几何实例化；**不得**为此新增任何 select 锁存（那会违反 ADR-100 的「不得擅自加锁存」）。
- [ ] **Step 4: 跑测试确认通过** —— `ctest --test-dir build -R test_ch_stream_mux --output-on-failure` **且** `ctest --test-dir build -L verilator_e2e -R ch_stream_mux --output-on-failure` ⇒ 预期 PASS（interpreter + Verilator 双后端）。
- [ ] **Step 5: 延后 commit**。

---

### Task 6: 专属护栏（denylist + **行为调用白名单** + 反向 + `--self-test`）

**Files:**
- Create: `scripts/verify_ch_stream_no_forbidden_dep.sh`
- Modify: `ci.yml`
- Modify: `.rddf/checks/guard-reachability.md`
- Modify: `AGENTS.md`（护栏索引）

- [ ] **Step 1: 写失败测试** —— 先写护栏的 `--self-test` fixture：把 `stream_demux` 与一段手写 ready 归约塞进临时 TU ⇒ 脚本 MUST 判红；只含 `stream_mux` + 端口接线的 TU ⇒ MUST 判绿。
- [ ] **Step 2: 跑脚本确认失败** —— `bash scripts/verify_ch_stream_no_forbidden_dep.sh --self-test` ⇒ 预期 FAIL（脚本不存在）。
- [ ] **Step 3: 写最小实现** —— 照 `scripts/verify_ch_dev_no_forbidden_dep.sh` 同形：① **denylist**（闭包不得含 `axi4/` · `interconnect/`（含 `interconnect.h`）· `cpu/` · `ch-cpu/` · `ch-cache/` · `ch-dev/`）② **行为调用白名单**（剥注释后对 `chlib` 的行为调用符号**只允许** `stream_mux`；**显式禁止** `stream_fork` / `stream_demux` / `stream_arbiter` / `stream_mux_with_select` / `mux<`）③ **反向同守**（表 2 所列库均不得 include `ch-stream/`，含 `chlib/**` · `ast/**` · `lnode/**`）④ `.d` 闭包 ⑤ `--self-test` 投毒必红 + 还原复绿。
- [ ] **Step 4: 跑脚本确认通过** —— 同 Step 2 ⇒ 预期 PASS；再跑 `bash scripts/verify_header_self_contained.sh` ⇒ 绿（两个新头各自单编译通过 ⇒ `inline` MUST 保留）。
- [ ] **Step 5: 延后 commit**。

---

### Task 7: 公开面登记 + 计数锚点

**Files:**
- Modify: `.rddf/checks/public-api-surface.md`
- Modify: `.rddf/checks/example-only-headers.tsv`
- Modify: `scripts/verify_example_only_headers.sh`
- Modify: `AGENTS.md`（4 个计数锚点）
- Modify: `docs/CHANGELOG.md`

- [ ] **Step 1: 写失败测试** —— 跑 `bash scripts/verify_public_api_visibility.sh` 与 `bash scripts/verify_example_only_headers.sh` ⇒ 预期 FAIL（顶层头 `include/ch-stream.h` 未登记「登记清单」；新头若被判违规却未登记 ⇒ 红）。
- [ ] **Step 2: 跑护栏确认失败** —— 同 Step 1。
- [ ] **Step 3: 写最小实现** —— ① `include/ch-stream.h` 登记进活账「登记清单」（顶层 `include/*.h` 扫描面）② `ChStreamMux` / `ChStreamMuxPorts` 登记「新增公开符号」③ example-only **按实际被判违规的新头逐条登记**（⚠️ 被 aggregator 消费的 leaf **不**登记 ⇒ 否则触发 R5；**豁免不构成移除/退役许可**）④ 脚本锚点 `EXPECTED` 同步 ⑤ `docs/CHANGELOG.md` 新增 `## 2026-12-25` 段。
- [ ] **Step 4: 跑护栏确认通过** —— 同 Step 2 ⇒ 预期 PASS；再 `ctest --test-dir build -N` 与 `ctest --test-dir build -N -L verilator_e2e` 取实测值，同步根 `AGENTS.md` 的 4 个锚点：`CTEST_TOTAL` lib **+5**（主测试 1 + 编译负例 3 + 正例 1；**探针不注册** ctest ⇒ 不计入）· `VERILATOR_E2E_TOTAL` lib **+1** · `DUAL_BACKEND_PARITY_TOTAL` **+1** · `DUAL_BACKEND_PARITY_PAIRS` **+4**（`N=2/3/4/8` 各 1 对）。
- [ ] **Step 5: 延后 commit**。

---

### Task 8: 仓外安装面可消费（真实嵌套装配）

**Files:**
- Create: `tests/fixtures/ch_stream_ports/consumer_tu.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: 写失败测试** —— 写一个 consumer TU：`#include "ch-stream.h"` + 在**父 `Component::describe()` 内**用 `ch::ch_module<ChStreamMux<4, ch_uint<8>>>` 接线 + 一次 RTL emit / 链接 / 运行。
- [ ] **Step 2: 跑测试确认失败** —— 预期 FAIL（安装树里还没有 `ch-stream.h` ⇒ 编译失败）。
- [ ] **Step 3: 写最小实现** —— 本步**不改产品代码**：只把 consumer TU 接入验证脚本（`cmake --install build --prefix /tmp/opencode/cpphdl-install` ⇒ 用**仅** `-I/tmp/opencode/cpphdl-install/include/cpp-hdl` 编译 + 运行 consumer TU）。
- [ ] **Step 4: 跑测试确认通过** —— `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` ⇒ `cmake --install build --prefix /tmp/opencode/cpphdl-install` ⇒ `c++ -std=c++23 -I/tmp/opencode/cpphdl-install/include/cpp-hdl <consumer TU>` ⇒ 预期 PASS（安装树含 `ch-stream.h` + `ch-stream/ch_stream_mux.h` + 闭包头）。
- [ ] **Step 5: 延后 commit**。

---

### Task 9: 文档同步 + 全量回归

**Files:**
- Create: `include/ch-stream/AGENTS.md`
- Modify: `include/AGENTS.md`
- Modify: `docs/usage_guide/`

- [ ] **Step 1: 写失败测试** —— 跑 `bash scripts/verify_docs_links.sh` 与 `bash scripts/verify_agents_size.sh` ⇒ 预期 FAIL（新文档未写 / 链接未登记）。
- [ ] **Step 2: 跑护栏确认失败** —— 同 Step 1。
- [ ] **Step 3: 写最小实现** —— `include/ch-stream/AGENTS.md`（两张依赖表 + 端口方向表 + 几何表 + 命名判据 + 零算法纪律）+ `include/AGENTS.md` STRUCTURE 加一行 + `docs/usage_guide/` 加一节（仓外用法：include 什么、怎么接端口、**普通 select 的调用方义务**）。
- [ ] **Step 4: 跑全量回归确认通过** —— `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`（**ctest 不自动重建 ⇒ 必须先全量重建**）⇒ `ctest --test-dir build --output-on-failure` ⇒ `cmake --build build --target all-examples -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` ⇒ `./run_all_ported_tests.sh` ⇒ `bash scripts/run_all_samples.sh` ⇒ 全部绿；护栏面 `verify_docs_links` / `verify_header_self_contained` / `verify_header_odr` / `verify_public_api_visibility` / `verify_example_only_headers` / `verify_test_counts` / `verify_hierarchical_p8` / `verify_rst_n_wiring` / `verify_guard_reachability` 全绿。
- [ ] **Step 5: 延后 commit** —— archive 阶段统一提交。

---

## 自检记录

1. **Spec 覆盖**：ADR-100 的 D1–D7 + proposal 的 10 个 AC 全部落到 Task 1–9 —— D3 探针⇒T1 · D1 落点/命名⇒T2/T9 · D4 端口契约 + `select` + 越界 + 守卫 + `T` 包络⇒T2–T5 · D2/D5 边界与白名单⇒T6 · D7 登记与仓外可消费⇒T7/T8 · D6 与既有三库边界⇒T9 文档。
2. **占位符扫描**：无 TBD / TODO / 「类似 Task N」/「写测试覆盖上述」；每个 Step 均给出实际命令或代码骨架。
3. **类型一致性**：`ChStreamMuxPorts<N,T>` / `ChStreamMux<N,T>` 在 T2 定义、T3–T5 引用一致；守卫 token `ch_stream_component_n_violation` / `ch_stream_component_payload_violation` 在 T4 定义并在 AC 里逐字一致；端口成员名 `in{i}_payload` 等在 T2/T3/T5/AC 一致。
