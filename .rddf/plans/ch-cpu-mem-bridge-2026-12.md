# ChCpuMemBridge Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 新增 `ChCpuMemBridge<AW, IDW, DW, SW, kWriteCapable>` 组件（`include/ch-cpu/core/mem_bridge.h`）：把 ch-cpu 的 CPU-profile PacketChannel（A / DW / R）映射到 canonical MemMapped（`rd_req` / `rd_beat` / `wr_addr` / `wr_beat` / `wr_resp`），是 ADR-098 D2 的唯一放开点（ADR-093 V8 的真实消费者）。

**Architecture:** 单组件 + 6 态 FSM（`kIdle → kWaitDw / kSendRd / kSendWrAddr / kSendWrBeat → kWaitR`）。CPU 侧 = flat stream 端口（`StreamInPorts<PA>` / `StreamOutPorts<PR>`，与 `ChCpuCoreT` 的 `d_a` / `d_dw` / `d_r` 同形）；fabric 侧 = `canonical::MemMappedSlavePorts`（置于宿主 `__io`，ADR-092 D1）。桥是 CPU profile 的**从端**：A/DW 可同拍或先后（early-DW 1 深槽）；违例帧本地消费（不发起事务、不等 R）并寄存单拍 `opcode_err`；读/写响应合流为单一 R（固定优先级 `rd_beat` 优先 + `wr_resp` 1 深保持）；`R.tag` 由桥锁存的 CPU 请求 tag 回填（不依赖下游 id）。

**Tech Stack:** C++23 · header-only 组件（`ch::Component` + `__io`）· `ch_reg` / `select` / `ch_uint` / `ch_bool` · `ch_cpu_pack` / `ch_cpu_unpack`（`include/ch-cpu/core/payload_codec.h`）· Catch2 v3.7（`tests/`）· 双后端（interpreter + Verilator，`add_dual_backend_test`）。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/ch-cpu/core/mem_bridge.h`（新） | `ChCpuMemBridge` 组件模板：CPU-profile ↔ canonical MemMapped 单拍桥（映射表 / `norm`·`bad` / tag 回填 / 从端契约 / 响应合流 / 共享复位前提）；含 `ChCpuBridgeDwPort` 条件端口组（I 腿无 DW 口） |
| `include/ch-cpu/AGENTS.md`（改） | STRUCTURE 表加 `core/mem_bridge.h` 行；新增「bridge 段」（端口面 / 映射 / 从端契约 / 复位 / 非承诺） |

### Tests

| File | Responsibility |
|---|---|
| `tests/test_ch_cpu_mem_bridge.cpp`（新） | 组件级判据：映射逐字段 / `norm`·`bad` 恒等 / tag 回填（含 IDW=1 回绕）/ CPU-profile 从端契约（early-DW / 孤儿 DW / mask 一致性 / opcode_err 三类）/ 响应合流仲裁 / `rd_beat.last!=1` 失败形态 / 复位行为 / I 腿只读特化；双后端 parity |
| `tests/compile_fail/ch_cpu_mem_bridge_*.cpp`（新 ×N） | 模板宽度负例 TU（固定诊断 token）+ 正例对照 |
| `tests/CMakeLists.txt`（改） | 注册新 test target（双后端）+ 编译负例/正例对照 ctest 条目 |

### Registration / Docs

| File | Responsibility |
|---|---|
| `.rddf/checks/interconnect-adapter-field-contracts.md`（改） | `core:ch_cpu` 新增 bridge 行（转接 / 生成 / tie / 拒收），每条绑定真实 Catch2 捕获测试名 |
| `.rddf/checks/input-port-required-registry.md`（改） | bridge 的 `rst_n` 行 + 判别性用例指针 |
| `openspec/changes/ch-cpu-mem-bridge-2026-12/specs/ch-cpu-mem-bridge/spec.md`（新） | change-local spec delta（`## ADDED Requirements`）⇒ 归档时并入主 spec `openspec/specs/ch-cpu-mem-bridge/spec.md` |
| `AGENTS.md`（改） | 计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*`） |

---

### Task 1: 组件骨架 + 条件端口面 + 编译期守卫

**Files:**
- Create: `include/ch-cpu/core/mem_bridge.h`
- Create: `tests/compile_fail/ch_cpu_mem_bridge_dw_mismatch.cpp`
- Create: `tests/compile_fail/ch_cpu_mem_bridge_sw_non_pow2.cpp`
- Create: `tests/compile_fail/ch_cpu_mem_bridge_idw_zero.cpp`
- Create: `tests/compile_fail/ch_cpu_mem_bridge_positive_control.cpp`
- Modify: `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

`tests/compile_fail/ch_cpu_mem_bridge_dw_mismatch.cpp`：

```cpp
#include "ch-cpu/core/mem_bridge.h"
// 负例：DW != 8*SW ⇒ 固定诊断 token ch_cpu_dw_width_violation
using Bad = ch::ch_cpu::ChCpuMemBridge<32, 4, 16, 4, true>;
```

`tests/compile_fail/ch_cpu_mem_bridge_positive_control.cpp`：

```cpp
#include "ch-cpu/core/mem_bridge.h"
// 正例对照：合法宽度可实例化
using Ok = ch::ch_cpu::ChCpuMemBridge<32, 4, 32, 4, true>;
using OkRO = ch::ch_cpu::ChCpuMemBridge<32, 4, 32, 4, false>;
static_assert(sizeof(Ok) > 0, "ok");
```

- [x] **Step 2: Run test to verify it fails**

Run:
```bash
cmake -S . -B build >/dev/null && cmake --build build --target cpphdl -j"$($HOME/.config/opencode/scripts/build-budget.sh)"
```
Expected: 编译失败（`ch-cpu/core/mem_bridge.h` 不存在 ⇒ `fatal error: ch-cpu/core/mem_bridge.h: No such file or directory`）。

- [x] **Step 3: Write minimal implementation**

`include/ch-cpu/core/mem_bridge.h` 骨架（端口面 + 编译期守卫；FSM 在 Task 2–5 补齐）：

```cpp
#pragma once
// include/ch-cpu/core/mem_bridge.h —— CPU-profile ↔ canonical MemMapped 单拍桥
//
// ADR-098 D2（bridge 归 include/ch-cpu；ch-cache 不认识 CPU profile）· ADR-096 D2/D7
//   · CPU 侧 = flat stream 端口（与 ChCpuCoreT 的 d_a / d_dw / d_r 同形）
//   · fabric 侧 = canonical::MemMappedSlavePorts（宿主 __io 内 · ADR-092 D1）
//   · 桥是 CPU profile 的**从端**：违例帧本地消费（不发起事务 · 不等 R）
//   · I 腿（kWriteCapable=false）**不暴露 DW 输入**
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/operators.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "ch-cpu/core/channel_profile.h"
#include "ch-cpu/core/payload_codec.h"
#include "ch-cpu/core/stream_ports.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_out;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

// ── 条件端口组：DW 输入仅 D 腿存在（ADR-098 D2「I 腿只暴露 A 输入 + R 输出」）──
template <bool kWriteCapable, typename PDW>
struct ChCpuBridgeDwPort {
    // kWriteCapable == false ⇒ I 腿**无 DW 端口**（成员为空 ⇒ 端口面不含 DW）
};

template <typename PDW>
struct ChCpuBridgeDwPort<true, PDW> {
    StreamInPorts<PDW> dw_in{"dw_in_"};
};

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW, bool kWriteCapable>
class ChCpuMemBridge : public ch::Component {
    static_assert((SW & (SW - 1)) == 0, "ch_cpu_sw_pow2_violation: SW MUST be a power of two");
    static_assert(SW > 0, "ch_cpu_sw_pow2_violation: SW MUST be non-zero");
    static_assert(DW == 8 * SW, "ch_cpu_dw_width_violation: DW MUST equal 8*SW");
    static_assert(IDW >= 1, "ch_cpu_idw_violation: IDW MUST be >= 1");

    using PA = ChCpuAddrPayload<AW, IDW, SW>;
    using PDW = ChCpuDataPayload<DW, SW, IDW>;
    using PR = ChCpuRspPayload<DW, SW, IDW>;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        StreamInPorts<PA> a_in{"a_in_"};
        ChCpuBridgeDwPort<kWriteCapable, PDW> dw;
        StreamOutPorts<PR> r_out{"r_out_"};
        canonical::MemMappedSlavePorts<AW, IDW, DW, SW> fabric{"fabric_"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
    )

    ChCpuMemBridge(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_mem_bridge")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        // FSM 在 Task 2–5 补齐；本任务只落端口面 + 守卫
        io().opcode_err <<= ch_bool(false);
        io().fabric.rd_req_valid <<= ch_bool(false);
        io().fabric.wr_addr_valid <<= ch_bool(false);
        io().fabric.wr_beat_valid <<= ch_bool(false);
    }
};

} // namespace ch::ch_cpu
```

`tests/CMakeLists.txt` 追加（沿用既有 `ch-cpu` 段的 `foreach(_cf ...)` 范式）：

```cmake
foreach(_cf
        "ch_cpu_mem_bridge_sw_non_pow2:ch_cpu_sw_pow2_violation"
        "ch_cpu_mem_bridge_dw_mismatch:ch_cpu_dw_width_violation"
        "ch_cpu_mem_bridge_idw_zero:ch_cpu_idw_violation")
    string(REPLACE ":" ";" _parts "${_cf}")
    list(GET _parts 0 _src)
    list(GET _parts 1 _tok)
    add_test(NAME test_${_src}_compile_fail
        COMMAND ${CMAKE_COMMAND}
            -DCXX=${CMAKE_CXX_COMPILER}
            "-DINC_DIRS=${_stream_gap_inc}"
            -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/${_src}.cpp
            "-DTOKEN=${_tok}"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/chlib/compile_fail/expect_compile_failure.cmake)
    set_tests_properties(test_${_src}_compile_fail PROPERTIES LABELS "base" TIMEOUT 120)
endforeach()
add_test(NAME test_ch_cpu_mem_bridge_positive_control_compile_ok
    COMMAND ${CMAKE_COMMAND}
        -DCXX=${CMAKE_CXX_COMPILER}
        "-DINC_DIRS=${_stream_gap_inc}"
        -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/compile_fail/ch_cpu_mem_bridge_positive_control.cpp
        -P ${CMAKE_CURRENT_SOURCE_DIR}/chlib/compile_fail/expect_compile_success.cmake)
set_tests_properties(test_ch_cpu_mem_bridge_positive_control_compile_ok PROPERTIES LABELS "base" TIMEOUT 120)
```

- [x] **Step 4: Run test to verify it passes**

Run:
```bash
cmake -S . -B build >/dev/null && cmake --build build --target cpphdl -j"$($HOME/.config/opencode/scripts/build-budget.sh)" && ctest --test-dir build -R "ch_cpu_mem_bridge" --output-on-failure
```
Expected: 3 个 compile_fail + 1 个 positive_control 全绿（`ch_cpu_mem_bridge_*`）。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 2: 读路径（Get → rd_req → rd_beat → R）+ 映射真值表 + tag 回填

**Files:**
- Modify: `include/ch-cpu/core/mem_bridge.h`
- Create: `tests/test_ch_cpu_mem_bridge.cpp`

- [x] **Step 1: Write the failing test**

`tests/test_ch_cpu_mem_bridge.cpp` 起步（DUT + 读路径用例）：

```cpp
#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"
#include "ch-cpu/core/mem_bridge.h"
#include "interconnect/canonical/mem_mapped.h"

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::ch_cpu;

namespace {

constexpr unsigned kAW = 32, kIDW = 4, kDW = 32, kSW = 4;

// ── DUT：flat CPU 侧（可注入非法帧）+ fabric 侧 canonical 端口 ──────────
class BridgeDut : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_uint<kAW>> a_addr{"a_addr"};
        ch_in<ch_uint<3>> a_size{"a_size"};
        ch_in<ch_uint<8>> a_len{"a_len"};
        ch_in<ch_uint<kSW>> a_mask{"a_mask"};
        ch_in<ch_uint<kIDW>> a_tag{"a_tag"};
        ch_in<ch_uint<4>> a_opcode{"a_opcode"};
        ch_in<ch_uint<4>> a_dst{"a_dst"};
        ch_in<ch_bool> a_last{"a_last"};
        ch_in<ch_bool> a_valid{"a_valid"};
        ch_out<ch_bool> a_ready{"a_ready"};
        ch_in<ch_uint<kDW>> dw_data{"dw_data"};
        ch_in<ch_uint<kSW>> dw_mask{"dw_mask"};
        ch_in<ch_uint<kIDW>> dw_tag{"dw_tag"};
        ch_in<ch_bool> dw_last{"dw_last"};
        ch_in<ch_bool> dw_valid{"dw_valid"};
        ch_out<ch_bool> dw_ready{"dw_ready"};
        ch_out<ch_uint<kDW>> r_data{"r_data"};
        ch_out<ch_uint<kSW>> r_mask{"r_mask"};
        ch_out<ch_uint<3>> r_status{"r_status"};
        ch_out<ch_uint<kIDW>> r_tag{"r_tag"};
        ch_out<ch_bool> r_bad{"r_bad"};
        ch_out<ch_bool> r_valid{"r_valid"};
        ch_in<ch_bool> r_ready{"r_ready"};
        MemMappedSlavePorts<kAW, kIDW, kDW, kSW> fabric{"fabric_"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
    )
    BridgeDut(ch::Component *parent = nullptr, const std::string &name = "bridge_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override;
};

void BridgeDut::describe() {
    ch::ch_module<ChCpuMemBridge<kAW, kIDW, kDW, kSW, true>> bridge{"bridge"};
    bridge.io().rst_n <<= ch_bool(io().rst_n.impl());

    // CPU 侧 flat → CPU profile payload（bundle 布局为唯一真源）
    ChCpuAddrPayload<kAW, kIDW, kSW> pa;
    pa.fields.addr = ch_uint<kAW>(io().a_addr.impl());
    pa.fields.size = ch_uint<3>(io().a_size.impl());
    pa.fields.len = ch_uint<8>(io().a_len.impl());
    pa.fields.mask = ch_uint<kSW>(io().a_mask.impl());
    pa.fields.tag = ch_uint<kIDW>(io().a_tag.impl());
    pa.dst = ch_uint<4>(io().a_dst.impl());
    pa.opcode = ch_uint<4>(io().a_opcode.impl());
    pa.last = ch_bool(io().a_last.impl());
    bridge.io().a_in.payload <<= ch_cpu_pack(pa);
    bridge.io().a_in.valid <<= ch_bool(io().a_valid.impl());
    io().a_ready <<= ch_bool(bridge.io().a_in.ready.impl());

    ChCpuDataPayload<kDW, kSW, kIDW> pdw;
    pdw.fields.data = ch_uint<kDW>(io().dw_data.impl());
    pdw.fields.mask = ch_uint<kSW>(io().dw_mask.impl());
    pdw.fields.tag = ch_uint<kIDW>(io().dw_tag.impl());
    pdw.dst = ch_uint<4>(io().a_dst.impl());
    pdw.opcode = ch_uint<4>(io().a_opcode.impl());
    pdw.last = ch_bool(io().dw_last.impl());
    bridge.io().dw.dw_in.payload <<= ch_cpu_pack(pdw);
    bridge.io().dw.dw_in.valid <<= ch_bool(io().dw_valid.impl());
    io().dw_ready <<= ch_bool(bridge.io().dw.dw_in.ready.impl());

    // R：bridge 流 → flat
    const auto pr = ch_cpu_unpack<ChCpuRspPayload<kDW, kSW, kIDW>>(
        ch_uint<get_bundle_width<ChCpuRspPayload<kDW, kSW, kIDW>>>(bridge.io().r_out.payload.impl()));
    io().r_data <<= ch_uint<kDW>(pr.fields.data.impl());
    io().r_mask <<= ch_uint<kSW>(pr.fields.mask.impl());
    io().r_status <<= ch_uint<3>(pr.fields.status.impl());
    io().r_tag <<= ch_uint<kIDW>(pr.fields.tag.impl());
    io().r_bad <<= ch_bool(pr.fields.bad.impl());
    io().r_valid <<= ch_bool(bridge.io().r_out.valid.impl());
    bridge.io().r_out.ready <<= ch_bool(io().r_ready.impl());

    // fabric 侧：bridge ↔ DUT（逐叶直连）
    bridge.io().fabric.rd_req_addr <<= io().fabric.rd_req_addr;
    // …（其余 29 叶，见 Task 6 完整清单）
}
} // namespace

TEST_CASE("ch-cpu mem bridge read path: Get → rd_req → rd_beat → R", "[ch-cpu][bridge]") {
    ch::ch_device<BridgeDut> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1);
    // A：Get · addr=0x1000 · tag=5
    sim.set_input_value(io.a_addr, 0x1000);
    sim.set_input_value(io.a_size, 2);
    sim.set_input_value(io.a_len, 0);
    sim.set_input_value(io.a_mask, 0xF);
    sim.set_input_value(io.a_tag, 5);
    sim.set_input_value(io.a_opcode, 0);   // kOpGet
    sim.set_input_value(io.a_dst, 0);
    sim.set_input_value(io.a_last, 1);
    sim.set_input_value(io.a_valid, 1);
    sim.set_input_value(io.fabric.rd_req_ready, 1);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.fabric.rd_req_addr)) == 0x1000u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.fabric.rd_req_opcode)) == 0u); // kOpGet
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.fabric.rd_req_len)) == 0u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.fabric.rd_req_burst)) == 0u); // INCR
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.fabric.rd_req_id)) == 5u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.fabric.rd_req_size)) == 2u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.fabric.rd_req_valid)) == 1u);
}
```

- [x] **Step 2: Run test to verify it fails**

Run: `cmake --build build --target test_ch_cpu_mem_bridge -j"$($HOME/.config/opencode/scripts/build-budget.sh)" && ./build/tests/test_ch_cpu_mem_bridge`
Expected: FAIL（`rd_req_valid` 恒 0 ⇒ 组件尚未实现读路径）。

- [x] **Step 3: Write minimal implementation**

`describe()` 内补读路径（FSM 骨架 + 读请求发出 + 读响应捕获 + R 驱动）：

```cpp
// 状态：kIdle=0 · kSendRd=1 · kWaitR=2
ch_reg<ch_uint<3>> st(ch_uint<3>(0_d), "st");
ch_reg<ch_uint<kAW>> req_addr(ch_uint<kAW>(0_d), "req_addr");
ch_reg<ch_uint<3>> req_size(ch_uint<3>(0_d), "req_size");
ch_reg<ch_uint<kIDW>> req_tag(ch_uint<kIDW>(0_d), "req_tag");
ch_reg<ch_bool> rd_rsp_valid(false, "rd_rsp_valid");
ch_reg<ch_uint<kDW>> rd_rsp_data(ch_uint<kDW>(0_d), "rd_rsp_data");
ch_reg<ch_uint<3>> rd_rsp_status(ch_uint<3>(0_d), "rd_rsp_status");
ch_reg<ch_uint<kIDW>> rd_rsp_tag(ch_uint<kIDW>(0_d), "rd_rsp_tag");

const ch_bool rst_n = ch_bool(io().rst_n.impl());
const auto pa = ch_cpu_unpack<ChCpuAddrPayload<kAW, kIDW, kSW>>(
    ch_uint<get_bundle_width<ChCpuAddrPayload<kAW, kIDW, kSW>>>(io().a_in.payload.impl()));

// 读请求字段（显式映射 · 禁按值透传）
io().fabric.rd_req_addr <<= req_addr;
io().fabric.rd_req_opcode <<= ch_uint<4>(canonical::kOpGet);
io().fabric.rd_req_size <<= req_size;
io().fabric.rd_req_len <<= ch_uint<8>(0_d);
io().fabric.rd_req_burst <<= ch_uint<2>(canonical::kBurstIncr);
io().fabric.rd_req_id <<= req_tag;
io().fabric.rd_req_valid <<= (st == ch_uint<3>(1_d));

// 读响应捕获（norm：Okay && corrupt ⇒ SlaveErr）
const ch_bool rd_fire = ch_bool(io().fabric.rd_beat_valid.impl()) & ch_bool(io().fabric.rd_beat_ready.impl());
const ch_uint<3> rd_resp = ch_uint<3>(io().fabric.rd_beat_resp.impl());
const ch_bool rd_corrupt = ch_bool(io().fabric.rd_beat_corrupt.impl());
const ch_bool corrupt_ok = (rd_resp == ch_uint<3>(canonical::kRespOkay)) & rd_corrupt;
const ch_uint<3> rd_norm = select(corrupt_ok, ch_uint<3>(canonical::kRespSlaveErr), rd_resp);
io().fabric.rd_beat_ready <<= !rd_rsp_valid;

// R 输出（读优先）
io().r_out.valid <<= rd_rsp_valid;
```

- [x] **Step 4: Run test to verify it passes**

Run: `cmake --build build --target test_ch_cpu_mem_bridge -j"$($HOME/.config/opencode/scripts/build-budget.sh)" && ./build/tests/test_ch_cpu_mem_bridge`
Expected: PASS。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 3: 写路径（PutFull / PutPartial）+ DW 从端契约 + `wr_addr` → `wr_beat` 顺序

**Files:**
- Modify: `include/ch-cpu/core/mem_bridge.h`
- Modify: `tests/test_ch_cpu_mem_bridge.cpp`

- [x] **Step 1: Write the failing test**

追加用例（写路径 + DW 契约）：

```cpp
TEST_CASE("ch-cpu mem bridge write path: PutFull → wr_addr + wr_beat + wr_resp → R", "[ch-cpu][bridge]") { /* … */ }
TEST_CASE("ch-cpu mem bridge DW contract: early-DW slot + orphan DW drop", "[ch-cpu][bridge]") { /* … */ }
TEST_CASE("ch-cpu mem bridge mask consistency: A.mask vs DW.mask vs PutFull", "[ch-cpu][bridge]") { /* … */ }
```

- [x] **Step 2: Run test to verify it fails**

Run: `cmake --build build --target test_ch_cpu_mem_bridge -j"$($HOME/.config/opencode/scripts/build-budget.sh)" && ./build/tests/test_ch_cpu_mem_bridge`
Expected: FAIL（写路径未实现）。

- [x] **Step 3: Write minimal implementation**

`describe()` 内补写路径（`kWaitDw` / `kSendWrAddr` / `kSendWrBeat` + early-DW 槽 + 孤儿 DW 丢弃 + mask 校验）。

- [x] **Step 4: Run test to verify it passes**

Run: `cmake --build build --target test_ch_cpu_mem_bridge -j"$($HOME/.config/opencode/scripts/build-budget.sh)" && ./build/tests/test_ch_cpu_mem_bridge`
Expected: PASS。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 4: 响应合流仲裁 + `rd_beat.last != 1` 失败形态 + 复位行为

**Files:**
- Modify: `include/ch-cpu/core/mem_bridge.h`
- Modify: `tests/test_ch_cpu_mem_bridge.cpp`

- [x] **Step 1: Write the failing test**

```cpp
TEST_CASE("ch-cpu mem bridge response merge: rd_beat priority + wr_resp 1-deep hold", "[ch-cpu][bridge]") { /* … */ }
TEST_CASE("ch-cpu mem bridge rd_beat.last!=1: explicit SlaveErr + opcode_err", "[ch-cpu][bridge]") { /* … */ }
TEST_CASE("ch-cpu mem bridge reset: rst_n=0 clears state and R valid", "[ch-cpu][bridge]") { /* … */ }
```

- [x] **Step 2: Run test to verify it fails**

Expected: FAIL。

- [x] **Step 3: Write minimal implementation**

`describe()` 内补 `wr_rsp_*` 保持寄存器 + 读优先仲裁 + `last!=1` 失败应答 + 复位清零。

- [x] **Step 4: Run test to verify it passes**

Expected: PASS。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 5: `opcode_err` 观测（违例三类 + 空闲不误报）

**Files:**
- Modify: `include/ch-cpu/core/mem_bridge.h`
- Modify: `tests/test_ch_cpu_mem_bridge.cpp`

- [x] **Step 1: Write the failing test**

```cpp
TEST_CASE("ch-cpu mem bridge opcode_err: illegal opcode / len!=0 / last!=1 / mask mismatch", "[ch-cpu][bridge]") { /* … */ }
TEST_CASE("ch-cpu mem bridge opcode_err: idle cycles never false-alarm", "[ch-cpu][bridge]") { /* … */ }
```

- [x] **Step 2: Run test to verify it fails**

Expected: FAIL。

- [x] **Step 3: Write minimal implementation**

`describe()` 内补 `err_reg`（寄存单拍）+ `& rst_n` 门控 + 三类违例的本地消费路径。

- [x] **Step 4: Run test to verify it passes**

Expected: PASS。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 6: 双后端 parity + 计数锚点

**Files:**
- Modify: `tests/test_ch_cpu_mem_bridge.cpp`
- Modify: `tests/CMakeLists.txt`
- Modify: `AGENTS.md`

- [x] **Step 1: Write the failing test**

用 `DUAL_BACKEND_TEST_PAIR`（`tests/dual_backend_fixture.h`）把读/写路径用例改为双后端跑。

- [x] **Step 2: Run test to verify it fails**

Expected: `verilator_e2e` 标签缺失 ⇒ `verify_test_counts.sh` 红（锚点未更新）。

- [x] **Step 3: Write minimal implementation**

`tests/CMakeLists.txt` 用 `add_dual_backend_test(test_ch_cpu_mem_bridge ...)` 注册；按实增更新 `AGENTS.md` 的 `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS`。

- [x] **Step 4: Run test to verify it passes**

Run: `bash scripts/verify_test_counts.sh && ctest --test-dir build -R test_ch_cpu_mem_bridge --output-on-failure`
Expected: 绿。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 7: 字段契约表登记（`core:ch_cpu` bridge 行）

**Files:**
- Modify: `.rddf/checks/interconnect-adapter-field-contracts.md`

- [x] **Step 1: Write the failing test**

Run: `bash scripts/verify_interconnect_field_contracts.sh`
Expected: 红（bridge 的 tie / 生成 / 拒收字段未登记 ⇒ 护栏要求逐字段登记）。

- [x] **Step 2: Run test to verify it fails**

Expected: FAIL。

- [x] **Step 3: Write minimal implementation**

在登记表追加 `ChCpuMemBridge.slave` 行（转接 / 生成 / tie / 拒收），每条绑定 `tests/test_ch_cpu_mem_bridge.cpp` 的真实 TEST_CASE 名。

- [x] **Step 4: Run test to verify it passes**

Run: `bash scripts/verify_interconnect_field_contracts.sh` ⇒ 绿。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 8: `rst_n` 必需端口登记

**Files:**
- Modify: `.rddf/checks/input-port-required-registry.md`

- [x] **Step 1: Write the failing test**

Run: `bash scripts/verify_input_port_required_registry.sh && bash scripts/verify_rst_n_wiring.sh`
Expected: 红（bridge 的 `rst_n` 未登记 ⇒ R2 反向判据红）。

- [x] **Step 2: Run test to verify it fails**

Expected: FAIL。

- [x] **Step 3: Write minimal implementation**

登记表追加 `| ChCpuMemBridge | rst_n | 永久复位 | tests/test_ch_cpu_mem_bridge.cpp |`；测试文件内**每个** TEST_CASE 都显式 `sim.set_input_value(io.rst_n, 1)`，且**注释中不得出现组件类名**（`verify_rst_n_wiring.sh` 的文本提及判据）。

- [x] **Step 4: Run test to verify it passes**

Run: 两条护栏 ⇒ 绿。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 9: 文档同步（`include/ch-cpu/AGENTS.md` bridge 段）

**Files:**
- Modify: `include/ch-cpu/AGENTS.md`

- [x] **Step 1: Write the failing test**

Run: `bash scripts/verify_docs_links.sh && bash scripts/verify_agents_size.sh`
Expected: 绿（但 bridge 段缺失 ⇒ 文档未同步 ⇒ 由人工 review 判定）。

- [x] **Step 2: Run test to verify it fails**

Expected: 文档面缺口（人工核对）。

- [x] **Step 3: Write minimal implementation**

STRUCTURE 表加 `core/mem_bridge.h` 行；新增「bridge 段」（端口面 / 映射真值表 / 从端契约 / 响应合流 / 复位前提 / 非承诺）。

- [x] **Step 4: Run test to verify it passes**

Run: 两条护栏 ⇒ 绿。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 10: change-local spec delta（`ch-cpu-mem-bridge` capability）

**Files:**
- Create: `openspec/changes/ch-cpu-mem-bridge-2026-12/specs/ch-cpu-mem-bridge/spec.md`

- [x] **Step 1: Write the failing test**

Run: `bash scripts/verify_openspec_delta.sh ch-cpu-mem-bridge-2026-12`
Expected: 红（无 delta ⇒ R3 无内容可判 / 能力未落主 spec）。

- [x] **Step 2: Run test to verify it fails**

Expected: FAIL。

- [x] **Step 3: Write minimal implementation**

写 `## ADDED Requirements`（requirement + scenario；WHEN/THEN 形态），内容 = 本 change 的映射真值表 / 从端契约 / 响应合流 / 复位前提（**不得含 change 名与占位符路径** ⇒ R1/R2）。

- [x] **Step 4: Run test to verify it passes**

Run: `bash scripts/verify_openspec_delta.sh ch-cpu-mem-bridge-2026-12` ⇒ 绿。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 11: 收口（护栏全绿 + 全量构建 + 零回归）

**Files:**
- Modify: `openspec/changes/ch-cpu-mem-bridge-2026-12/tasks.md`（勾选）

- [x] **Step 1: Write the failing test**

Run: `bash scripts/verify_ch_cpu_no_cpu_dep.sh && bash scripts/verify_header_self_contained.sh && bash scripts/verify_component_naming.sh && bash scripts/verify_port_naming.sh`
Expected: 红（任一护栏未过 ⇒ 逐条修）。

- [x] **Step 2: Run test to verify it fails**

Expected: FAIL（逐条修到全绿）。

- [x] **Step 3: Write minimal implementation**

修到全绿 + 全量构建：

```bash
nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"
ctest --test-dir build -L base --output-on-failure
./build/examples/ch-riscv-mini/tb_ch_riscv_mini
```

> ⚠️ **worktree 内 `verilator` 目标的环境限制（非本 change 缺陷）**：worktree 的
> `build/` 是全新的 ⇒ `all` 会顺带构建 vendored verilator（ExternalProject **不是**
> EXCLUDE_FROM_ALL）⇒ 该构建在本机**失败于 bison 的 m4sugar 查找**
> （`/usr/share/bison/m4sugar/m4sugar.m4` 不存在 · 该路径写死在本机 bison 二进制里 ·
> `BISON_PKGDAT` 不被本机 bison 采纳 ⇒ `/usr/share` 不可写 ⇒ 无法就地修）。
> ⇒ ⇒ 本 change 的**项目代码 0 error**（全量构建日志无任何 `error:`），
> 而**双后端判据用的是主仓已构建好的 verilator**（`CPPHDL_VERILATOR_DIR` 指向
> `<主仓>/build/verilator-install` ⇒ 测试进程内 `VerilatorBackend` 真实 dlopen
> `libVtop.so` 并逐拍比对 ⇒ 已在 ctest 输出中取证）⇒ **判别力未受影响**。

- [x] **Step 4: Run test to verify it passes**

Expected: 全绿（既有 `test_ch_cpu*` 零回归 · 示例 `RESULT: checks=N fails=0`）。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。
