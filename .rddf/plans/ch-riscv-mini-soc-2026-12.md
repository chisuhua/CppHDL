# ch-riscv-mini-soc-2026-12 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 交付 **mini 档（无 cache）ch-riscv SoC**：唯一一份共享 SoC core（`examples/ch-riscv-soc-common/`）+ 2 个协议薄 wrapper（AXI4-Lite 产品面 / APB 组件级）+ mini SoC 顶层与激励驱动（`examples/ch-riscv-mini-soc/`），拓扑固定 `MemMappedCore<M=2, S=3>`（s0 片上 RAM / s1 片上 MMIO 寄存器块 / s2 对外扩展窗口）。

**Architecture:** 核 `ChCpuCoreT` → 每腿 `ChCpuMemBridge` → **cache 接缝组件实例**（mini = `ChSocDirectPath` 字段逐字直通）→ 协议无关 `MemMappedCore` → 三个从口（s0/s1 为片上 `ch-dev` 器件，s2 出共享 core 的 canonical 主端侧接口 → 协议薄 wrapper → 顶层 `Axi4LiteSlavePorts`）。固件装载走根端口 `prog_*`（绝对字节地址 · 4B 对齐 · 仅 `rst_n==0` 有效），tohost 与三个粘滞错误口是**装配层自有的根观测量**（非核内信号直通）。

**Tech Stack:** C++23 · CppHDL（`ch::Component` / `ch::ch_module` / `ch_device` / `Simulator`）· canonical MemMapped profile（`include/interconnect/canonical/**`）· `MemMappedCore`（`include/interconnect/core/`）· L2 适配器（`include/interconnect/proto/{axi4_lite,apb}/`）· `ch-cpu`（`ChCpuCoreT` / `ChCpuMemBridge`）· `ch-dev`（`ChMemMappedRamSlave` / `ChMemMappedRegBlock`）· Catch2 v3（`tests/catch_amalgamated.cpp`）· CMake。

**权威**：`openspec/changes/ch-riscv-mini-soc-2026-12/{proposal.md,design.md}` + `docs/adr/ADR-099-*.md` D1/D2/D3/D5/D6/D7 + `docs/adr/ADR-098-*.md` D2/D3/D6/D7。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `examples/ch-riscv-soc-common/ch_soc_direct_path.h` | `ChSocDirectPath<AW,IDW,DW,SW>`：cache 接缝的 mini 变体（字段逐字直通 · 端口面与 `ChStream*Cache` 同型） |
| `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h` | `ChRiscvSocWinMap`：三窗口描述（s0/s1/s2）+ `N == S == 3` 静态校验 |
| `examples/ch-riscv-soc-common/ch_riscv_soc_ip_block.h` | ip_block helper：`ChCpuCoreT` + 每腿一个 `ChCpuMemBridge` + `opcode_err` 汇总（**非产品** ⇒ 不进 ADR-077 D4′ 枚举） |
| `examples/ch-riscv-soc-common/ch_riscv_soc_core.h` | **全仓唯一**共享 SoC core：`ChRiscvSocCore<ILegSeam, DLegSeam>`（接缝 + fabric + s0/s1 器件实例 + s2 canonical 边界 + 根观测聚合） |
| `examples/ch-riscv-soc-common/ch_riscv_soc_axi4_lite_wrapper.h` | AXI4-Lite 薄 wrapper（产品面）：`Axi4LiteAdapter` + `MemMappedSlaveErrGate` + 顶层 `Axi4LiteSlavePorts` |
| `examples/ch-riscv-soc-common/ch_riscv_soc_apb_wrapper.h` | APB 薄 wrapper（组件级变体）：`ApbAdapter` + `MemMappedSlaveErrGate` + 顶层 `ApbSlavePorts` |
| `examples/ch-riscv-soc-common/CMakeLists.txt` | `test_ch_riscv_soc_protocols` 判据 target（注册 CTest · 双后端标签） |
| `examples/ch-riscv-mini-soc/ch_riscv_mini_soc_top.h` | `ChRiscvMiniSocTop`：SoC 根（32 根 `__io`）+ 派生逻辑（装载门控 / tohost 判定 / 退休差分 / 粘滞错误） |
| `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp` | 激励驱动（**含 main**）：镜像装载 + 官方镜像 12 子集 + 手推微程序 + 负向对照 |
| `examples/ch-riscv-mini-soc/CMakeLists.txt` | `tb_ch_riscv_mini_soc` 产品级可执行（进 `CH_TRACKED_EXAMPLE_TARGETS`） |
| `scripts/verify_ch_riscv_soc_structure.sh` | **结构护栏（唯一 owner）**：6 条断言 + `--self-test` 投毒 |

### Tests

| File | Responsibility |
|---|---|
| `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp` | 组件级判据：直通接缝逐字段透传 · AXI4-Lite / APB 薄 wrapper 单读写 smoke + `SB`/`SH` 读回 + 邻字节保持 + `IDW=1` 回绕（**双后端**） |
| `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp` | SoC 级端到端：官方镜像 12 子集（片上 RAM 路径）+ 手推微程序 + 装载/tohost/观测/复位契约判据（输出 `RESULT: checks=N fails=0`） |

### 修改面（登记 / 护栏 / 文档）

| File | Responsibility |
|---|---|
| `examples/CMakeLists.txt` | `add_subdirectory(ch-riscv-soc-common)` + `add_subdirectory(ch-riscv-mini-soc)` + `CH_TRACKED_EXAMPLE_TARGETS` 增 `tb_ch_riscv_mini_soc` |
| `examples/.non-product-lines` | 增 `examples/ch-riscv-soc-common` / `examples/ch-riscv-mini-soc` 两行 |
| `.rddf/checks/examples-rtl-sim-targets.tsv` | `kind=soc` 桶增 `ChRiscvMiniSocTop` 一行（`REGISTERED_SOC` 2 → 4） |
| `.rddf/checks/runtime-budget-registry.tsv` | 官方镜像子集 guard-example 实测行 |
| `scripts/verify_ch_cpu_no_cpu_dep.sh` | 扫描面扩至两个新示例目录 + 新 `.d` 目标（含 `--self-test`） |
| `scripts/verify_examples_ch_cpu_emit.sh` | emit smoke 登记表 + TB 列表扩展（含 `--self-test`） |
| `docs/adr/ADR-098-*.md` | dated 修订：Amends ②③④⑤（D2 组装顺序 / D3 拓扑句 / D6 保护面 / V4 观察口 / V5 端到端面） |
| `docs/adr/ADR-077-*.md` | dated 修订：D4′ SoC 级根枚举增 `ChRiscvMiniSocTop` |
| 根 `AGENTS.md` | 计数锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` / `examples 的 main() 程序`）+ 护栏索引 |

---

### Task 1 (A1/A5): 骨架目录 + `ChSocDirectPath` 直通接缝

**Files:**
- Create: `examples/ch-riscv-soc-common/ch_soc_direct_path.h`
- Create: `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`
- Create: `examples/ch-riscv-soc-common/CMakeLists.txt`
- Modify: `examples/CMakeLists.txt`（`add_subdirectory(ch-riscv-soc-common)`）
- Modify: `examples/.non-product-lines`（增 `examples/ch-riscv-soc-common`）

- [ ] **Step 1: 写失败测试**（`examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`）

```cpp
// examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp
//
// `ch-riscv-soc-common` 的组件级判据（change `ch-riscv-mini-soc-2026-12`）。
// 根 tests **不得** include examples（C3）⇒ 本文件住 examples 侧。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"

#include "ch_soc_direct_path.h"

#include <cstdint>

using ch::core::ch_bool;
using ch::core::ch_uint;
using ch::interconnect::canonical::MemMappedMasterPorts;
using ch::interconnect::canonical::MemMappedSlavePorts;

namespace {

// 接缝 DUT：`up` = 从端侧（请求入 / 应答出）· `down` = 主端侧（请求出 / 应答入）。
using Seam = ch::ch_riscv_soc::ChSocDirectPath<32, 1, 32, 4>;

} // namespace

TEST_CASE("ChSocDirectPath 逐字段透传请求面", "[ch-riscv-soc][seam]") {
    ch::ch_device<Seam> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.up.rd_req_addr, 0x8000_1234u);
    sim.set_input_value(io.up.rd_req_opcode, 0u);
    sim.set_input_value(io.up.rd_req_size, 2u);
    sim.set_input_value(io.up.rd_req_len, 0u);
    sim.set_input_value(io.up.rd_req_burst, 1u);
    sim.set_input_value(io.up.rd_req_id, 0u);
    sim.set_input_value(io.up.rd_req_valid, 1u);
    sim.set_input_value(io.up.rd_beat_ready, 1u);
    sim.set_input_value(io.up.wr_addr_addr, 0x8000_5678u);
    sim.set_input_value(io.up.wr_addr_valid, 1u);
    sim.set_input_value(io.up.wr_beat_data, 0xA5A5_1234u);
    sim.set_input_value(io.up.wr_beat_wstrb, 0xFu);
    sim.set_input_value(io.up.wr_beat_last, 1u);
    sim.set_input_value(io.up.wr_beat_valid, 1u);
    sim.tick();

    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.rd_req_addr)) == 0x8000_1234u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.rd_req_size)) == 2u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.rd_req_valid)) == 1u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.wr_addr_addr)) == 0x8000_5678u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.wr_beat_data)) == 0xA5A5_1234u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.wr_beat_wstrb)) == 0xFu);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.down.wr_beat_valid)) == 1u);
}
```

- [ ] **Step 2: 跑测试验证失败**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_riscv_soc_protocols
```
Expected: 编译失败（`ch_soc_direct_path.h` 不存在 / `ChSocDirectPath` 未定义）。

- [ ] **Step 3: 写最小实现**（`examples/ch-riscv-soc-common/ch_soc_direct_path.h`）

```cpp
#pragma once
// examples/ch-riscv-soc-common/ch_soc_direct_path.h
//
// cache 接缝的 **mini 变体**（ADR-099 D3）：字段逐字直通组件。
// 端口面与 `include/ch-cache/ch_stream_d_cache.h:94-100` **逐字同型**
// （`rst_n` + `up` = MemMappedMasterPorts + `down` = MemMappedSlavePorts）。
// ⚠ 不得命名为 shim / passthrough_stub（ADR-098 D4）。
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "interconnect/canonical/mem_mapped.h"

#include <string>

namespace ch::ch_riscv_soc {

using ch::core::ch_bool;
using ch::core::ch_uint;

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class ChSocDirectPath : public ch::Component {
    using UpPorts = ch::interconnect::canonical::MemMappedMasterPorts<AW, IDW, DW, SW>;
    using DownPorts = ch::interconnect::canonical::MemMappedSlavePorts<AW, IDW, DW, SW>;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        UpPorts up{"up_"};        // 从端侧：收请求 / 发应答
        DownPorts down{"down_"};  // 主端侧：发请求 / 收应答
    )

    ChSocDirectPath(ch::Component *parent = nullptr,
                     const std::string &name = "ch_soc_direct_path")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // 字段逐字直通（请求面 up→down · 应答面 down→up）
        io().down.rd_req_addr <<= ch_uint<AW>(io().up.rd_req_addr.impl());
        io().down.rd_req_opcode <<= ch_uint<4>(io().up.rd_req_opcode.impl());
        io().down.rd_req_size <<= ch_uint<3>(io().up.rd_req_size.impl());
        io().down.rd_req_len <<= ch_uint<4>(io().up.rd_req_len.impl());
        io().down.rd_req_burst <<= ch_uint<2>(io().up.rd_req_burst.impl());
        io().down.rd_req_id <<= ch_uint<IDW>(io().up.rd_req_id.impl());
        io().down.rd_req_valid <<= ch_bool(io().up.rd_req_valid.impl());
        io().up.rd_req_ready <<= ch_bool(io().down.rd_req_ready.impl());

        io().up.rd_beat_data <<= ch_uint<DW>(io().down.rd_beat_data.impl());
        io().up.rd_beat_resp <<= ch_uint<3>(io().down.rd_beat_resp.impl());
        io().up.rd_beat_corrupt <<= ch_bool(io().down.rd_beat_corrupt.impl());
        io().up.rd_beat_id <<= ch_uint<IDW>(io().down.rd_beat_id.impl());
        io().up.rd_beat_last <<= ch_bool(io().down.rd_beat_last.impl());
        io().up.rd_beat_valid <<= ch_bool(io().down.rd_beat_valid.impl());
        io().down.rd_beat_ready <<= ch_bool(io().up.rd_beat_ready.impl());

        io().down.wr_addr_addr <<= ch_uint<AW>(io().up.wr_addr_addr.impl());
        io().down.wr_addr_opcode <<= ch_uint<4>(io().up.wr_addr_opcode.impl());
        io().down.wr_addr_size <<= ch_uint<3>(io().up.wr_addr_size.impl());
        io().down.wr_addr_len <<= ch_uint<4>(io().up.wr_addr_len.impl());
        io().down.wr_addr_burst <<= ch_uint<2>(io().up.wr_addr_burst.impl());
        io().down.wr_addr_id <<= ch_uint<IDW>(io().up.wr_addr_id.impl());
        io().down.wr_addr_valid <<= ch_bool(io().up.wr_addr_valid.impl());
        io().up.wr_addr_ready <<= ch_bool(io().down.wr_addr_ready.impl());

        io().down.wr_beat_data <<= ch_uint<DW>(io().up.wr_beat_data.impl());
        io().down.wr_beat_wstrb <<= ch_uint<SW>(io().up.wr_beat_wstrb.impl());
        io().down.wr_beat_last <<= ch_bool(io().up.wr_beat_last.impl());
        io().down.wr_beat_valid <<= ch_bool(io().up.wr_beat_valid.impl());
        io().up.wr_beat_ready <<= ch_bool(io().down.wr_beat_ready.impl());

        io().up.wr_resp_resp <<= ch_uint<3>(io().down.wr_resp_resp.impl());
        io().up.wr_resp_corrupt <<= ch_bool(io().down.wr_resp_corrupt.impl());
        io().up.wr_resp_id <<= ch_uint<IDW>(io().down.wr_resp_id.impl());
        io().up.wr_resp_valid <<= ch_bool(io().down.wr_resp_valid.impl());
        io().down.wr_resp_ready <<= ch_bool(io().up.wr_resp_ready.impl());
    }
};

} // namespace ch::ch_riscv_soc
```

同时写 `examples/ch-riscv-soc-common/CMakeLists.txt`（**target 名与测试源同行** —— 护栏
`verify_example_test_wiring.sh` 的 MAP 解析逐行取「`fn(` 首个实参 = target」+「**最后一个** `.cpp` 实参 = 源」）：

```cmake
add_executable(test_ch_riscv_soc_protocols tests/test_ch_riscv_soc_protocols.cpp)
target_sources(test_ch_riscv_soc_protocols PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../tests/catch_amalgamated.cpp)
target_link_libraries(test_ch_riscv_soc_protocols PRIVATE cpphdl)
target_include_directories(test_ch_riscv_soc_protocols PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tests
)
set_target_properties(test_ch_riscv_soc_protocols PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
add_test(NAME test_ch_riscv_soc_protocols COMMAND test_ch_riscv_soc_protocols)
set_tests_properties(test_ch_riscv_soc_protocols PROPERTIES LABELS "base" TIMEOUT 300)
```

并在 `examples/CMakeLists.txt` 加 `add_subdirectory(ch-riscv-soc-common)`（与既有
`add_subdirectory(ch-riscv-mini)` 同段）。

- [ ] **Step 4: 跑测试验证通过**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_riscv_soc_protocols
./build/examples/ch-riscv-soc-common/test_ch_riscv_soc_protocols
```
Expected: 全部用例 PASS（Catch2 退出码 0）。

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更在 archive 阶段统一提交。

---

### Task 2 (A1/A5): 窗口表 + ip_block + 共享 SoC core（组件层）

**Files:**
- Create: `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`
- Create: `examples/ch-riscv-soc-common/ch_riscv_soc_ip_block.h`
- Create: `examples/ch-riscv-soc-common/ch_riscv_soc_core.h`
- Modify: `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`（加装配用例）

- [ ] **Step 1: 写失败测试**（追加到 `test_ch_riscv_soc_protocols.cpp`）

```cpp
#include "ch_riscv_soc_core.h"

TEST_CASE("共享 SoC core 装配后三窗口可路由", "[ch-riscv-soc][core]") {
    using Core = ch::ch_riscv_soc::ChRiscvSocCore<
        ch::ch_riscv_soc::ChSocDirectPath, ch::ch_riscv_soc::ChSocDirectPath>;
    ch::ch_device<Core> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.rst_n, 1u);
    // s0 窗口内的读请求 ⇒ 应答面出现（RAM 从端在 1 拍后回读）
    io.s2.rd_req_addr <<= ch_uint<32>(0x8000_0000u);
    io.s2.rd_req_valid <<= ch_bool(true);
    io.s2.rd_req_size <<= ch_uint<3>(2u);
    io.s2.rd_req_len <<= ch_uint<4>(0u);
    io.s2.rd_req_burst <<= ch_uint<2>(1u);
    io.s2.rd_req_id <<= ch_uint<1>(0u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.s2.rd_req_ready)) == 1u);
}
```

- [ ] **Step 2: 跑测试验证失败**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_riscv_soc_protocols
```
Expected: 编译失败（`ch_riscv_soc_core.h` 未定义 `ChRiscvSocCore`）。

- [ ] **Step 3: 写最小实现**

`ch_riscv_soc_win_map.h`（三窗口 + `N == S == 3` 静态校验）：

```cpp
#pragma once
#include "interconnect/window_desc.h"
#include <cstdint>

namespace ch::ch_riscv_soc {

/// mini SoC 的三窗口（ADR-099 D1 钉死 · base/size 逐字）。
struct ChRiscvSocWinMap {
    static constexpr ch::interconnect::WindowDesc windows[3] = {
        {0x8000'0000ull, 0x0002'0000ull},  // s0 片上 RAM
        {0x1000'0000ull, 0x0000'1000ull},  // s1 片上 MMIO 寄存器块
        {0x4000'0000ull, 0x1000'0000ull},  // s2 对外扩展窗口
    };
};

} // namespace ch::ch_riscv_soc
```

`ch_riscv_soc_ip_block.h`（核 + 每腿一桥 + `opcode_err` 汇总）：

```cpp
#pragma once
// examples/ch-riscv-soc-common/ch_riscv_soc_ip_block.h
//
// ip_block helper（**内部件 · 不是产品** ⇒ 不进 ADR-077 D4′ 枚举）。
#include "ch.hpp"
#include "component.h"
#include "ch-cpu/core/mem_bridge.h"
#include "ch-cpu/core/pipeline_core.h"
#include "ch-cpu/riscv/rv32i_isa.h"

namespace ch::ch_riscv_soc {

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class ChRiscvSocIpBlock : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_out<ch_bool> opcode_err{"opcode_err"};
        ch_out<ch_uint<32>> obs_instret{"obs_instret"};
        ch_out<ch_bool> fetch_err{"fetch_err"};
        ch_out<ch_bool> data_err{"data_err"};
    )
    ChRiscvSocIpBlock(ch::Component *parent = nullptr,
                       const std::string &name = "ch_riscv_soc_ip_block")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override;
};

} // namespace ch::ch_riscv_soc
```

（`describe()` 内实例化 `ch::ch_module<ChCpuCoreT<Rv32iIsa, AW, IDW, DW, SW>>` + 两个
`ch::ch_module<ChCpuMemBridge<AW, IDW, DW, SW, /*kWriteCapable=*/false/true>>`，
把 `i_a/i_r/d_a/d_dw/d_r` 分别接到两桥的 `a_in/dw.dw_in/r_out`；`opcode_err` = 核
`opcode_err` OR 两桥 `opcode_err`。）

`ch_riscv_soc_core.h`（**全仓唯一**共享 SoC core）：

```cpp
#pragma once
// examples/ch-riscv-soc-common/ch_riscv_soc_core.h
//
// **全仓唯一一份**共享 SoC core（ADR-099 D2 · ADR-098 D3）。
// ⚠ 边界：不含任何 L2 adapter 类型名 · 不 include include/ch-cache/**（mini 档无 cache）。
#include "ch.hpp"
#include "component.h"
#include "ch-dev/ch_mem_mapped_ram_slave.h"
#include "ch-dev/ch_mem_mapped_reg_block.h"
#include "interconnect/core/mem_mapped_core.h"
#include "ch_riscv_soc_win_map.h"

namespace ch::ch_riscv_soc {

template <typename ILegSeam, typename DLegSeam>
class ChRiscvSocCore : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> prog_we{"prog_we"};
        ch_in<ch_uint<32>> prog_addr{"prog_addr"};
        ch_in<ch_uint<32>> prog_data{"prog_data"};
        ch::interconnect::canonical::MemMappedSlavePorts<32, 1, 32, 4> s2{"s2_"};
        ch_out<ch_uint<32>> obs_retire_count{"obs_retire_count"};
        ch_out<ch_bool> obs_fetch_err{"obs_fetch_err"};
        ch_out<ch_bool> obs_data_err{"obs_data_err"};
        ch_out<ch_bool> obs_opcode_err{"obs_opcode_err"};
        ch_out<ch_bool> obs_tohost_valid{"obs_tohost_valid"};
        ch_out<ch_uint<32>> obs_tohost_addr{"obs_tohost_addr"};
        ch_out<ch_uint<32>> obs_tohost_data{"obs_tohost_data"};
    )
    ChRiscvSocCore(ch::Component *parent = nullptr,
                   const std::string &name = "ch_riscv_soc_core")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override;
};

} // namespace ch::ch_riscv_soc
```

（`describe()` 内：`ch::ch_module<ChRiscvSocIpBlock<32,1,32,4>>` + 两个
`ch::ch_module<ILegSeam>` / `ch::ch_module<DLegSeam>`（mini = `ChSocDirectPath`）+
`ch::ch_module<ChMemMappedRamSlave<32,1,32,4, 32768, 0x8000'0000ull, 0x0002'0000ull>>` +
`ch::ch_module<ChMemMappedRegBlock<32,1,32,4, ChDevBasicRegSpec<0x1000'0000ull, 0x1000>>>`；
fabric 用 `MemMappedCore<2, 3, 32, 1, 32, 4, ChRiscvSocWinMap>::build(...)`；
`WindowTable` 校验 `N == S == 3` 走 `static_assert`。）

- [ ] **Step 4: 跑测试验证通过**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_riscv_soc_protocols
./build/examples/ch-riscv-soc-common/test_ch_riscv_soc_protocols
```
Expected: PASS。

- [ ] **Step 5: Defer commit**

---

### Task 3 (A2/A7): AXI4-Lite 协议薄 wrapper（产品面）+ 组件级双后端判据

**Files:**
- Create: `examples/ch-riscv-soc-common/ch_riscv_soc_axi4_lite_wrapper.h`
- Modify: `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`
- Modify: `examples/ch-riscv-soc-common/CMakeLists.txt`（加 `verilator_e2e` 标签 + 资源锁）

- [ ] **Step 1: 写失败测试**（追加到 `test_ch_riscv_soc_protocols.cpp`）

```cpp
#include "ch_riscv_soc_axi4_lite_wrapper.h"
#include "../../tests/dual_backend_fixture.h"

using Axi4LiteWrapper = ch::ch_riscv_soc::ChRiscvSocAxi4LiteWrapper;

DUAL_BACKEND_TEST_PAIR(Axi4LiteWrapper, "AXI4-Lite 薄 wrapper 单次写读回",
                       "[ch-riscv-soc][axi4-lite][dual]", [&]() {
    // 外部从端在 axi 端口上应答（wrapper 作主端 ⇒ 请求 ch_out / 应答 ch_in）
    sim.set_input_value(dev.instance().io().axi.awready, 1u);
    sim.set_input_value(dev.instance().io().axi.wready, 1u);
    sim.set_input_value(dev.instance().io().axi.bresp, 0u);
    sim.set_input_value(dev.instance().io().axi.bvalid, 1u);

    // canonical 侧发起一笔写（wrapper 的 core_side = 请求入）
    dev.instance().io().core_side.wr_addr_addr <<= ch_uint<32>(0x4000_0000u);
    dev.instance().io().core_side.wr_addr_opcode <<= ch_uint<4>(1u);
    dev.instance().io().core_side.wr_addr_size <<= ch_uint<3>(2u);
    dev.instance().io().core_side.wr_addr_len <<= ch_uint<4>(0u);
    dev.instance().io().core_side.wr_addr_burst <<= ch_uint<2>(1u);
    dev.instance().io().core_side.wr_addr_id <<= ch_uint<1>(0u);
    dev.instance().io().core_side.wr_addr_valid <<= ch_bool(true);
    sim.tick();

    // 协议面必须出现 AW + W（SoC 作主端 ⇒ ch_out）
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(dev.instance().io().axi.awvalid)) == 1u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(dev.instance().io().axi.awaddr)) == 0x4000_0000u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(dev.instance().io().axi.wvalid)) == 1u);
});
```

- [ ] **Step 2: 跑测试验证失败**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_riscv_soc_protocols
```
Expected: 编译失败（wrapper 头未定义）。

- [ ] **Step 3: 写最小实现**（`ch_riscv_soc_axi4_lite_wrapper.h`）

```cpp
#pragma once
// examples/ch-riscv-soc-common/ch_riscv_soc_axi4_lite_wrapper.h
//
// AXI4-Lite 协议薄 wrapper（**产品面** · ADR-099 D1/D6）。
// · canonical 侧 = 从端侧接口（请求入 / 应答出）
// · 协议侧     = Axi4LiteSlavePorts（SoC 作主端 ⇒ 请求 ch_out）
// · MUST NOT 实例化核 / fabric / cache
#include "ch.hpp"
#include "component.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"

namespace ch::ch_riscv_soc {

class ChRiscvSocAxi4LiteWrapper : public ch::Component {
    using Adapter = ch::interconnect::proto::Axi4LiteAdapter<32, 32, 4>;
    using SSig = ch::interconnect::canonical::MemMappedSlaveSignals<32, 1, 32, 4>;
    using CorePorts = ch::interconnect::canonical::MemMappedMasterPorts<32, 1, 32, 4>;
    using AxiPorts = ch::interconnect::proto::Axi4LiteSlavePorts<32, 32, 4>;

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        CorePorts core_side{"core_"};
        AxiPorts axi{"axi_"};
    )
    ChRiscvSocAxi4LiteWrapper(ch::Component *parent = nullptr,
                               const std::string &name = "ch_riscv_soc_axi4_lite_wrapper")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override;
};

} // namespace ch::ch_riscv_soc
```

（`describe()` 内：`Adapter::slave_in(io().axi, sraw)` → `MemMappedSlaveErrGate<32,1,32,4>`
→ `sgate.prepare(score, sraw)` → 把 `io().core_side` 的请求面灌入 `score` → `sgate.wire(...)`
→ `sgate.post(score, sout, bad_rd, bad_wr)` → `Adapter::slave_out(io().axi, sout)`；
`io().core_side` 的应答面 ← `sout`。`bad_rd/bad_wr` 取自 `Adapter::slave_bad_rd/slave_bad_wr(score)`。）

- [ ] **Step 4: 跑测试验证通过**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_riscv_soc_protocols
./build/examples/ch-riscv-soc-common/test_ch_riscv_soc_protocols
```
Expected: PASS（两后端各一遍；verilator 不在 PATH 时只 WARN 跳过该半，interpreter 半仍跑）。

- [ ] **Step 5: Defer commit**

---

### Task 4 (A2): APB 协议薄 wrapper（组件级变体）+ `SB`/`SH` 读回与邻字节保持判据

**Files:**
- Create: `examples/ch-riscv-soc-common/ch_riscv_soc_apb_wrapper.h`
- Modify: `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp`

- [ ] **Step 1: 写失败测试**（追加到 `test_ch_riscv_soc_protocols.cpp`）

```cpp
#include "ch_riscv_soc_apb_wrapper.h"

TEST_CASE("AXI4-Lite 薄 wrapper 字节写读回保持邻字节", "[ch-riscv-soc][axi4-lite]") {
    ch::ch_device<ch::ch_riscv_soc::ChRiscvSocAxi4LiteWrapper> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    sim.set_input_value(io.rst_n, 1u);
    sim.set_input_value(io.axi.awready, 1u);
    sim.set_input_value(io.axi.wready, 1u);
    sim.set_input_value(io.axi.arready, 1u);

    // 写 1 字节（wstrb = 0b0010 ⇒ 覆盖字节道 1）
    io.core_side.wr_addr_addr <<= ch_uint<32>(0x4000_0004u);
    io.core_side.wr_addr_opcode <<= ch_uint<4>(2u);   // PutPartial
    io.core_side.wr_addr_size <<= ch_uint<3>(0u);    // size = 1 字节
    io.core_side.wr_addr_len <<= ch_uint<4>(0u);
    io.core_side.wr_addr_burst <<= ch_uint<2>(1u);
    io.core_side.wr_addr_valid <<= ch_bool(true);
    io.core_side.wr_beat_data <<= ch_uint<32>(0x0000_1200u);
    io.core_side.wr_beat_wstrb <<= ch_uint<4>(0x2u);
    io.core_side.wr_beat_last <<= ch_bool(true);
    io.core_side.wr_beat_valid <<= ch_bool(true);
    sim.tick();

    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.axi.wstrb)) == 0x2u);
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.axi.wdata)) == 0x0000_1200u);
}
```

- [ ] **Step 2: 跑测试验证失败**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_riscv_soc_protocols
```
Expected: 编译失败（APB wrapper 头未定义）。

- [ ] **Step 3: 写最小实现**（`ch_riscv_soc_apb_wrapper.h`）

同 Task 3 结构，把 `Axi4LiteAdapter` / `Axi4LiteSlavePorts` 换成 `ApbAdapter` /
`ApbSlavePorts`（`ApbAdapter` 是**两相**协议：`slave_in/slave_out` + `slave_bad_rd/slave_bad_wr`，
接口形态与 AXI 版一致 ⇒ 复制结构不改语义）。

- [ ] **Step 4: 跑测试验证通过**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_riscv_soc_protocols
./build/examples/ch-riscv-soc-common/test_ch_riscv_soc_protocols
```
Expected: PASS。

- [ ] **Step 5: Defer commit**

---

### Task 5 (A3/A4): mini SoC 顶层 `ChRiscvMiniSocTop`（装配 + 派生逻辑）

**Files:**
- Create: `examples/ch-riscv-mini-soc/ch_riscv_mini_soc_top.h`
- Create: `examples/ch-riscv-mini-soc/CMakeLists.txt`
- Modify: `examples/CMakeLists.txt`（`add_subdirectory(ch-riscv-mini-soc)` + `CH_TRACKED_EXAMPLE_TARGETS`）
- Modify: `examples/.non-product-lines`（增 `examples/ch-riscv-mini-soc`）

- [ ] **Step 1: 写失败测试**

（顶层判据落在 Task 6 的 TB；本 task 的「失败测试」= 编译期判据：**根端口面必须是 32 根**
且**共享 core 只实例化一处** ⇒ 写成 `examples/ch-riscv-mini-soc/tests/test_root_ports.cpp`
里的静态断言 + 端口名检查。）

```cpp
// examples/ch-riscv-mini-soc/tests/test_root_ports.cpp
#include "catch_amalgamated.hpp"
#include "ch_riscv_mini_soc_top.h"

TEST_CASE("mini SoC 根端口面含装载口与根自有观测口", "[ch-riscv-soc][root]") {
    ch::ch_device<ch::ch_riscv_mini_soc::ChRiscvMiniSocTop> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // 复位期间装载一个 word ⇒ 根观测口保持无效（装载不误触发 tohost）
    sim.set_input_value(io.rst_n, 0u);
    sim.set_input_value(io.prog_we, 1u);
    sim.set_input_value(io.prog_addr, 0x8001'0000u);
    sim.set_input_value(io.prog_data, 0x0000'0003u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.obs_tohost_valid)) == 0u);

    // 复位释放后 prog_we 无效果
    sim.set_input_value(io.rst_n, 1u);
    sim.set_input_value(io.prog_we, 1u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.obs_tohost_valid)) == 0u);
}
```

- [ ] **Step 2: 跑测试验证失败**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_riscv_mini_soc_root_ports
```
Expected: 编译失败（顶层头未定义）。

- [ ] **Step 3: 写最小实现**（`ch_riscv_mini_soc_top.h`）

```cpp
#pragma once
// examples/ch-riscv-mini-soc/ch_riscv_mini_soc_top.h
//
// mini 档 ch-riscv SoC 根（ADR-099 D1/D5/D7）。
// · 拓扑 = MemMappedCore<M=2,S=3>（s0 RAM / s1 MMIO / s2 对外扩展窗口）
// · 根自有观测量 = SoC 自有（不是核内 dbg_*/obs_* 直通）
#include "ch.hpp"
#include "component.h"
#include "ch_riscv_soc_core.h"
#include "ch_riscv_soc_axi4_lite_wrapper.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"

namespace ch::ch_riscv_mini_soc {

class ChRiscvMiniSocTop : public ch::Component {
public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        ch_in<ch_bool> prog_we{"prog_we"};
        ch_in<ch_uint<32>> prog_addr{"prog_addr"};
        ch_in<ch_uint<32>> prog_data{"prog_data"};
        ch_out<ch_uint<32>> obs_retire_count{"obs_retire_count"};
        ch_out<ch_bool> obs_fetch_err{"obs_fetch_err"};
        ch_out<ch_bool> obs_data_err{"obs_data_err"};
        ch_out<ch_bool> obs_opcode_err{"obs_opcode_err"};
        ch_out<ch_bool> obs_tohost_valid{"obs_tohost_valid"};
        ch_out<ch_uint<32>> obs_tohost_addr{"obs_tohost_addr"};
        ch_out<ch_uint<32>> obs_tohost_data{"obs_tohost_data"};
        ch::interconnect::proto::Axi4LiteSlavePorts<32, 32, 4> axi{"axi_"};
    )
    ChRiscvMiniSocTop(ch::Component *parent = nullptr,
                      const std::string &name = "ch_riscv_mini_soc_top")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override;
};

} // namespace ch::ch_riscv_mini_soc
```

（`describe()` 内：`ch::ch_module<ChRiscvSocCore<ChSocDirectPath, ChSocDirectPath>>` +
`ch::ch_module<ChRiscvSocAxi4LiteWrapper>`；逐字段接线 `core.s2` ↔ `wrapper.core_side`；
`prog_*` → 装载门控；`obs_*` 从共享 core 透出到根。）

- [ ] **Step 4: 跑测试验证通过**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target test_ch_riscv_mini_soc_root_ports
./build/examples/ch-riscv-mini-soc/test_ch_riscv_mini_soc_root_ports
```
Expected: PASS。

- [ ] **Step 5: Defer commit**

---

### Task 6 (A3/A4): TB（官方镜像 12 子集 + 手推微程序 + tohost/观测/复位判据）

**Files:**
- Create: `examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp`
- Modify: `examples/ch-riscv-mini-soc/CMakeLists.txt`（`tb_ch_riscv_mini_soc` target）

- [ ] **Step 1: 写失败测试**（TB 本体就是判据；先写「空跑」版本 ⇒ 输出 `checks=0` ⇒ 被脚本判红）

```cpp
// examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.cpp
//
// mini SoC 激励驱动（**含 main** · change `ch-riscv-mini-soc-2026-12`）。
#include "ch.hpp"
#include "device.h"
#include "rtl_emit/cli.h"
#include "simulator.h"

#include "ch_riscv_mini_soc_top.h"

#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_checks = 0;
int g_fails = 0;

void expect_eq(const char *what, uint64_t got, uint64_t want) {
    ++g_checks;
    if (got != want) {
        ++g_fails;
        std::cout << "FAIL " << what << ": got=" << got << " want=" << want << "\n";
    }
}

// 官方 riscv-tests 镜像（固定 12 个 · ADR-099 D5 钉死）
const char *const kOfficialImages[] = {
    "rv32ui-p-simple", "rv32ui-p-add", "rv32ui-p-beq", "rv32ui-p-jal",
    "rv32ui-p-lb",    "rv32ui-p-lh",   "rv32ui-p-lw",  "rv32ui-p-sb",
    "rv32ui-p-sh",    "rv32ui-p-sw",   "rv32ui-p-ld_st", "rv32ui-p-st_ld"};

// 区域基址（与 `tests/ch_cpu_tb.h:54-55` 同口径）
constexpr uint32_t kIBase = 0x8000'0000u;   // 取指区
constexpr uint32_t kDBase = 0x8001'0000u;   // 数据区（**首字 = tohost 槽位**）

} // namespace

int main(int argc, char **argv) {
    ch::ch_device<ch::ch_riscv_mini_soc::ChRiscvMiniSocTop> soc;
    ch::Simulator sim(soc.context());
    auto &io = soc.instance().io();

    // ── 装载：.mem 文本（每行一个 32 位十六进制字 · `//` 注释行跳过）──
    auto load_region = [&](const std::string &path, uint32_t base) {
        std::ifstream in(path);
        if (!in) {
            std::cerr << "FATAL: 读不到镜像 " << path << "\n";
            std::exit(2);
        }
        uint32_t addr = base;
        std::string line;
        while (std::getline(in, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (line.empty()) continue;
            if (line.size() > 2 && line[0] == '/' && line[1] == '/') continue;
            uint32_t word = 0;
            try {
                word = static_cast<uint32_t>(std::stoul(line, nullptr, 16));
            } catch (...) {
                std::cerr << "FATAL: 镜像非法十六进制 " << path << "\n";
                std::exit(2);
            }
            // 装载走**根端口 prog_***（绝对字节地址 · 4B 对齐 · 仅 rst_n==0 有效）
            sim.set_input_value(io.prog_addr, addr);
            sim.set_input_value(io.prog_data, word);
            sim.set_input_value(io.prog_we, 1u);
            sim.tick();
            sim.set_input_value(io.prog_we, 0u);
            addr += 4;
        }
    };

    // ── 复位 + 装载 ──
    sim.set_input_value(io.rst_n, 0u);
    load_region("examples/riscv-mini/tests/riscv-tests/images/rv32ui-p-simple/itcm.mem", kIBase);
    load_region("examples/riscv-mini/tests/riscv-tests/images/rv32ui-p-simple/dtcm.mem", kDBase);
    sim.set_input_value(io.rst_n, 1u);

    // ── 跑 ──
    for (int i = 0; i < 20000; ++i) sim.tick();

    expect_eq("obs_retire_count > 0", sim.get_port_value(io.obs_retire_count) > 0 ? 1u : 0u, 1u);

    std::cout << "RESULT: checks=" << g_checks << " fails=" << g_fails << "\n";
    return g_fails == 0 ? 0 : 1;
}
```

- [ ] **Step 2: 跑测试验证失败**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target tb_ch_riscv_mini_soc
./build/examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc
```
Expected: `RESULT: checks=0 fails=1`（`obs_retire_count` 为 0 ⇒ 判红）⇒ 退出码非 0。

- [ ] **Step 3: 写最小实现**（补齐 TB）

- **镜像加载**：镜像**不是 ELF**，而是 `examples/riscv-mini/tests/riscv-tests/images/<name>/`
  下的 `itcm.mem` / `dtcm.mem`（**每行一个 32 位十六进制字**，`//` 开头为注释行）⇒
  `itcm.mem` 按 `0x8000_0000 + 4*i` 装载、`dtcm.mem` 按 `0x8001_0000 + 4*i` 装载
  （D 区**首字就是 tohost 槽位** ⇒ 装载时写 0 ⇒ **direct 写不产生 `wr_obs_*`** ⇒
  不会误触发 tohost）。固定 12 个镜像：`rv32ui-p-simple` / `add` / `beq` / `jal` / `lb` /
  `lh` / `lw` / `sb` / `sh` / `sw` / `ld_st` / `st_ld`（**全部存在**，已核）。
- **tohost 判据**：每个镜像跑到 `obs_tohost_valid` 脉冲 ⇒ 断言 `obs_tohost_addr == 0x8001_0000`
  且 `obs_tohost_data == 1`（**手推**：官方 riscv-tests 成功时 `tohost` 写 1）⇒
  **负向对照**：把期望改成 3 ⇒ 判据 MUST 转红。
- **观测判据**：`obs_retire_count` 单调不减（逐拍记录，禁止下降）；`obs_*_err` 在无错误时恒 0。
- **复位契约用例**：中途 `rst_n` 拉低 ⇒ 在途事务被放弃 ⇒ 复位后首笔新事务得到正确响应
  （外部从端模型在复位后 MUST NOT 补送旧响应）。
- **外部从端模型**：TB 内实现一个最小 AXI4-Lite 从端（`awready=1` / `wready=1` / `bvalid` 应答 +
  `arready=1` / `rvalid` 应答），与 SoC **共接同一 `rst_n`** ⇒ 复位时清空其待应答队列。
- **`--emit-rtl --out <dir>`**：复用 `include/rtl_emit/cli.h` 的 `strip_mode_flags` +
  `require_out_dir` + `run_emit_cli`（缺 `--out` ⇒ exit 2）。

- [ ] **Step 4: 跑测试验证通过**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target tb_ch_riscv_mini_soc
./build/examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc
```
Expected: `RESULT: checks=N fails=0`（N > 0）⇒ 退出码 0。

- [ ] **Step 5: Defer commit**

---

### Task 7 (A1/A5/A8): 结构护栏 `scripts/verify_ch_riscv_soc_structure.sh`（新建 · 唯一 owner）

**Files:**
- Create: `scripts/verify_ch_riscv_soc_structure.sh`
- Modify: `.github/workflows/ci.yml`（主 + `--self-test`）
- Modify: `.rddf/checks/guard-reachability.md`
- Modify: 根 `AGENTS.md`（护栏索引）

- [ ] **Step 1: 写失败测试（自证判别力）**

脚本先以「空实现」落地 ⇒ 跑主检查 MUST 红（缺断言）⇒ 再逐条补断言。

- [ ] **Step 2: 跑测试验证失败**

```bash
bash scripts/verify_ch_riscv_soc_structure.sh
```
Expected: 红（断言缺失）。

- [ ] **Step 3: 写最小实现**

6 条断言（剥注释与字符串后扫描 `examples/ch-riscv-*/**`）：

| # | 判据 | 投毒 |
|---|---|---|
| ① | `MemMappedCore<` 命中总数 == 1 且实参为 `<2,3` | 复制一处实例化 |
| ② | 协议薄 wrapper 内无核 / fabric / cache 的直接实例化 | 加一行 `ch_module<ChCpuCoreT<...>>` |
| ③ | 共享 core 内无 L2 adapter 类型名 | 写 `Axi4LiteAdapter` |
| ④ | 共享 core 头不 include `include/ch-cache/**` | 加一行 include |
| ⑤ | 两个产品顶层头的实例化段差异只落白名单三项，且三窗口 base/size 逐字相同 | 改一个窗口大小 |
| ⑥ | `examples/ch-riscv-soc-common/` 无 `src/` | 建 `src/` |

`--self-test` 模式：逐条投毒 ⇒ MUST 必红 ⇒ 还原 ⇒ MUST 复绿。

- [ ] **Step 4: 跑测试验证通过**

```bash
bash scripts/verify_ch_riscv_soc_structure.sh
bash scripts/verify_ch_riscv_soc_structure.sh --self-test
```
Expected: 主检查绿；`--self-test` 绿（6 条投毒各自必红）。

- [ ] **Step 5: Defer commit**

---

### Task 8 (A8): 既有护栏扫描面扩展（emit smoke + ch-cpu 零依赖）

**Files:**
- Modify: `scripts/verify_examples_ch_cpu_emit.sh`（TB 列表 + 登记表扩展 + `--self-test`）
- Modify: `scripts/verify_ch_cpu_no_cpu_dep.sh`（扫描面扩至 `examples/ch-riscv-soc-common/**` +
  `examples/ch-riscv-mini-soc/**` + 新 `.d` 目标 + `--self-test`）

- [ ] **Step 1: 写失败测试**

```bash
bash scripts/verify_examples_ch_cpu_emit.sh
bash scripts/verify_ch_cpu_no_cpu_dep.sh
```
Expected: 红（新示例不在扫描面 ⇒ 「新目录未被覆盖」告警/红）。

- [ ] **Step 2: 跑测试验证失败** ⇒ 同上。

- [ ] **Step 3: 写最小实现**

- `verify_examples_ch_cpu_emit.sh`：TB 列表增 `tb_ch_riscv_mini_soc`；emit smoke 调用
  `tb_ch_riscv_mini_soc --emit-rtl --out <tmp>`；`--self-test` 加一条投毒。
- `verify_ch_cpu_no_cpu_dep.sh`：`SCAN_ROOTS` 增两个新目录；`.d` 闭包目标增
  `test_ch_riscv_soc_protocols` / `tb_ch_riscv_mini_soc`；`--self-test` 加一条投毒。

- [ ] **Step 4: 跑测试验证通过**

```bash
bash scripts/verify_examples_ch_cpu_emit.sh
bash scripts/verify_examples_ch_cpu_emit.sh --self-test
bash scripts/verify_ch_cpu_no_cpu_dep.sh
bash scripts/verify_ch_cpu_no_cpu_dep.sh --self-test
```
Expected: 全绿。

- [ ] **Step 5: Defer commit**

---

### Task 9 (A6/A7): 登记面 + 计数锚点

**Files:**
- Modify: `.rddf/checks/examples-rtl-sim-targets.tsv`（`kind=soc` 桶 +1 行）
- Modify: `.rddf/checks/runtime-budget-registry.tsv`（官方镜像子集实测行）
- Modify: `examples/CMakeLists.txt`（`CH_TRACKED_EXAMPLE_TARGETS`）
- Modify: 根 `AGENTS.md`（4 个 CI 锚点 + `examples 的 main() 程序` + 护栏索引 + AUTO 块）

- [ ] **Step 1: 写失败测试**

```bash
bash scripts/verify_examples_rtl_sim_coverage.sh
bash scripts/verify_runtime_budget_registry.sh
bash scripts/verify_test_counts.sh
bash scripts/verify_agents_size.sh
```
Expected: 红（登记缺失 / 计数未同步）。

- [ ] **Step 2: 跑测试验证失败** ⇒ 同上。

- [ ] **Step 3: 写最小实现**

- 覆盖表：`kind=soc` 桶增 `ChRiscvMiniSocTop` 一行 ⇒ `REGISTERED_SOC` 2 → 4（**不进**落选表）。
- `CH_TRACKED_EXAMPLE_TARGETS` 增 `tb_ch_riscv_mini_soc`。
- 根 `AGENTS.md`：`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` /
  `EXAMPLES_TEST_SOURCES` / `examples 的 main() 程序` 按**实测**同步（用 `ctest -N` 与
  `ls`/`grep -c` 实测值，**不手估**）。

- [ ] **Step 4: 跑测试验证通过**

```bash
bash scripts/verify_examples_rtl_sim_coverage.sh
bash scripts/verify_runtime_budget_registry.sh
bash scripts/verify_test_counts.sh
bash scripts/verify_agents_size.sh
```
Expected: 全绿。

- [ ] **Step 5: Defer commit**

---

### Task 10 (A8): ADR dated 修订（Amends ②③④⑤ + ADR-077 D4′）

**Files:**
- Modify: `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`（D2 组装顺序 / D3 拓扑句 / D6 保护面 / V4 观察口 / V5 端到端面）
- Modify: `docs/adr/ADR-077-*.md`（D4′ SoC 级根枚举）

- [ ] **Step 1: 写失败测试**

```bash
git diff --name-only origin/main -- include/ src/ examples/riscv-mini examples/riscv-soc examples/riscv-full examples/riscv-full-soc
```
Expected: 空（保护面零改动）⇒ 若非空则**停止**并核对清单。

- [ ] **Step 2: 跑测试验证失败** ⇒ 同上（此时应为空）。

- [ ] **Step 3: 写最小实现**

按 ADR-098 的 dated addendum 形态追加修订段（**含实质变更者不得标「无决策变更」**）：

- **Amends ②**（D2 组装顺序）：`core → bridge → (cache) → fabric → 从口`（cache 接缝在 bridge 与
  fabric 之间）。
- **Amends ③**（D3 拓扑句）：`MemMappedCore<M=2, S=3>` + 三窗口几何（s0/s1/s2）。
- **Amends ④**（D3/V4 观察口）：根自有观测口 = `obs_retire_count`（差分累计）+ 3 个粘滞错误口 +
  3 个 tohost 事件口（**不是** `obs_pc` / `obs_instret` 直通）。
- **Amends ⑤**（V4/V5 端到端面）：官方镜像端到端改跑**片上 RAM 路径**（协议无关）；AXI4-Lite /
  APB 的官方镜像端到端为**显式延后项**。
- **ADR-077 D4′**：SoC 级根枚举增 `ChRiscvMiniSocTop`（与覆盖表**逐字一致**）。

- [ ] **Step 4: 跑测试验证通过**

```bash
bash scripts/verify_docs_links.sh
bash scripts/verify_arch_ledger_residuals.sh
```
Expected: 全绿。

- [ ] **Step 5: Defer commit**

---

### Task 11 (A8): 全量验证批

**Files:**
- Modify: `openspec/changes/ch-riscv-mini-soc-2026-12/tasks.md`（勾选）

- [ ] **Step 1: 全量重建**（改了 `include/` / `src/` ⇒ MUST 先全量重建，否则 ctest 跑旧二进制）

```bash
nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"
```

- [ ] **Step 2: 跑全部测试**

```bash
cd build && ctest --output-on-failure
```
Expected: 全绿（含 `test_ch_riscv_soc_protocols`）。

- [ ] **Step 3: 跑 examples 运行护栏**

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)" --target all-examples
./run_all_ported_tests.sh
```
Expected: 全绿（`tb_ch_riscv_mini_soc` 在跟踪集合内 ⇒ 缺失二进制 = 失败）。

- [ ] **Step 4: 跑护栏批**

```bash
bash scripts/verify_ch_riscv_soc_structure.sh
bash scripts/verify_ch_riscv_soc_structure.sh --self-test
bash scripts/verify_examples_ch_cpu_emit.sh --self-test
bash scripts/verify_ch_cpu_no_cpu_dep.sh --self-test
bash scripts/verify_examples_rtl_sim_coverage.sh
bash scripts/verify_example_test_wiring.sh
bash scripts/verify_product_lines.sh
bash scripts/verify_port_naming.sh
bash scripts/verify_component_naming.sh
bash scripts/verify_rst_n_wiring.sh
bash scripts/verify_input_port_required_registry.sh --self-test
bash scripts/verify_test_counts.sh
bash scripts/verify_runtime_budget_registry.sh
bash scripts/verify_docs_links.sh
bash scripts/verify_openspec_delta.sh ch-riscv-mini-soc-2026-12
bash scripts/verify_agents_size.sh
bash scripts/verify_no_duplicate_rv32i_headers.sh
```
Expected: 全绿。

- [ ] **Step 5: 保护面零 diff 核对 + 更新 tasks.md 勾选**

```bash
git diff --name-only origin/main -- include/cpu include/ch-cpu include/ch-cache include/ch-dev \
    include/interconnect include/axi4 include/chlib include/core include/bundle include/utils src \
    examples/riscv-mini examples/riscv-soc examples/riscv-full examples/riscv-full-soc
```
Expected: 空（保护面零改动）。随后把 `openspec/changes/ch-riscv-mini-soc-2026-12/tasks.md`
的 `- [ ]` 全部勾为 `- [x]`。

---

## Self-Review

**1. Spec 覆盖**（proposal A1–A8 + delta 9 条 Requirement ↔ task）

| AC / Requirement | 覆盖 task |
|---|---|
| A1（共享 core 落点 + 6 条结构判据） | Task 2（落点）+ Task 7（判据） |
| A2（两个协议薄 wrapper + 组件级判据） | Task 3 + Task 4 |
| A3（mini SoC 端到端 + 装载 + 观测 + tohost） | Task 5 + Task 6 |
| A4（D7 系统复位契约含 s2 外部从端） | Task 6（复位用例）+ Task 5（根级 `rst_n` 共接） |
| A5（无额外缓冲 / 无直通壳名号） | Task 1（命名）+ Task 7（⑥ + 命名扫描） |
| A6（示例登记与守恒） | Task 9 |
| A7（双后端 + 残余风险登记） | Task 3（双后端）+ Task 9（锚点） |
| A8（文档 / 护栏 / 保护面） | Task 7 + Task 8 + Task 10 + Task 11 |
| delta Requirement「装载 MUST 仅复位期有效」 | Task 5 + Task 6 |
| delta Requirement「tohost 只由合法总线写命中」 | Task 6（读不触发 / 未对齐不触发 / 部分写触发 三条断言） |
| delta Requirement「退休计数差分累计」 | Task 5（共享 core 派生）+ Task 6（单调不减断言） |
| delta Requirement「粘滞错误口仅复位清除」 | Task 5 + Task 6 |

**2. 占位符扫描**：全 plan 无 `TBD` / `TODO` / `implement later` / 「类似 Task N」类占位符；
镜像装载的**真实格式**已在 Task 6 Step 1 落地为可执行代码（`.mem` 文本 · 每行一个 32 位十六进制
字 · `itcm.mem@0x8000_0000` / `dtcm.mem@0x8001_0000` · 装载走根端口 `prog_*`）。

**3. 类型一致性**：`ChSocDirectPath<AW,IDW,DW,SW>`（Task 1 定义）→ Task 2 的
`ChRiscvSocCore<ILegSeam, DLegSeam>`（Task 2 定义）→ Task 5 的
`ChRiscvMiniSocTop`（Task 5 定义）→ Task 6 的 TB（Task 6 定义）；wrapper 类名
`ChRiscvSocAxi4LiteWrapper` / `ChRiscvSocApbWrapper` 在 Task 3/4 定义、Task 5 引用，命名一致。
