// examples/riscv-full-soc/tests/test_full_interconnect.cpp
//
// **full 互连的判据**（change `rv32i-full-interconnect-2026-12` · **a2 判据批**）
//
// ## 判的是什么
//
// a1 批把 SoC 的 D 侧 / I 侧都搬到了 **full 互连**后面 ⇒ ⇒ 于是「**地址怎么落到
// 哪个从口**」成为**产品的行为**（不再是「从口内部只看低 12 位」的别名）⇒ ⇒
// 这条行为 MUST 有机械判据 ⇒ ⇒ 本文件承担它。
//
// | 用例 | 判据 | 为什么必须有 |
// |---|---|---|
// | **U1** | `kItcm.base` 的读 ⇒ **s0** 被选中（其余三路**恒不**被选中） | 取指与 DMA 写的落点 |
// | **U2** | `kDtcm.base` 的读 ⇒ **s1** 被选中 | D 侧数据的落点 |
// | **U3** | `kDtcm.base` 的写 ⇒ **s1** 被选中（AW 面） | D 侧 store 的落点 |
// | **U4** | **MMIO 段**（`0x8010_0000`）的读 ⇒ **四路都不被选中** + 主口收到 **DECERR**（`rresp = 2'b11`）+ **ID 回显** | MMIO **继续挂 Lite 互联**（用户裁决⑤）⇒ ⇒ 在 full 互连上必须**未映射** |
// | **U5** | **MMIO 段**的写 ⇒ **四路都不被选中** + 主口收到 **DECERR**（`bresp = 2'b11`）+ **ID 回显** | 同上（写面） |
// | **U6** | **b 批预留窗口**（`0xF000_0000`）⇒ **s2** 被选中且**无任何响应**（**不是** DECERR） | 预留窗口**在表里** ⇒ ⇒ 后果是「挂死」而非 DECERR ⇒ ⇒ MUST 钉死，免得后人误以为它会 DECERR |
// | **U7** | D 侧「**store → load 同一地址**」⇒ 读到的值 == 刚写的值 | 探测 `design.md §9.1` 的 **R1**（TCM 从口的 AR/W 并发窗口）**可达性** |
// | **U8** | **主存段**（`0xF001_0000` · `riscv::kDram`）⇒ **s3** 被选中且**无任何响应**（**不是** DECERR） | change `rv32i-full-l2-dram-2026-12` **b1 批的中间态**（w3 已在表里 · L2 在 b2/b3 批才接上 ⇒ s3 仍 tie 0）⇒ ⇒ 后果是「挂死」而非 DECERR ⇒ ⇒ MUST 钉死 |
//
// ## 期望值手推（**禁**从仿真输出转录）
//
// · **U1 / U2 / U6 / U8**：「哪一路被选中」= 窗口表的**下标**（`AxiAddrWindow` **没有
//   `target` 字段** ⇒ ⇒ **窗口下标 == 从口下标**）⇒ ⇒ 手推 = 库层地址表
//   `kItcm` / `kDtcm` / `kReserved`（`0xF000_0000`）/ `kDram`（`0xF001_0000`）的**下标**
//   （0 / 1 / 2 / 3）。
// · **U4 / U5**：未映射 ⇒ ⇒ 互连**自带 error responder** ⇒ ⇒ AXI 响应码
//   **DECERR = `2'b11`**（`include/axi4/axi_resp.h` 是唯一权威）⇒ ⇒ 期望 `rresp` /
//   `bresp` == `2'b11`；**ID 回显** = 请求里带的 `arid` / `awid`（本用例固定用
//   `0x5` / `0x7` ⇒ ⇒ 期望值**可判**）。
// · **U7**：store 写进 D-TCM 的值 = 42 ⇒ ⇒ 紧接着的 load MUST 读回 **42**
//   （若 store 丢了 ⇒ 读回 0 ⇒ 红）。
//
// ## 判据的层次（**诚实声明**）
//
// · U1–U6 / U8 落在**互连层**（test-only 探针 `full_interconnect_probe.h`）⇒ ⇒ 因为
//   SoC 的**根端口面只有 9**（ADR-072 D1 ⇒ 后代信号不得成为顶层端口）⇒ ⇒ SoC 级
//   **看不到**互连内部 ⇒ ⇒ 判据 MUST 落在互连层（**窗口表与产品同源** ⇒ ⇒ 改表即改判据）。
// · U7 落在**核级装配**（`examples/riscv-full/tests/full_core_harness.h`）⇒ ⇒ 因为
//   SoC 级看不到 D-TCM 的内容 ⇒ ⇒ 用核级装配（核 + SoC 级 TCM 从口）观测读回值。
//   ⚠️ **它不是 SoC 的等价物**：harness 的 TCM 从口**直连**（无互连）⇒ ⇒ 它的
//   AR/W 窗口比 SoC **更紧** ⇒ ⇒ 它是 R1 的**保守探针**（若它绿 ⇒ SoC 侧更不可能红）。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "device.h"
#include "simulator.h"

#include "full_interconnect_probe.h"
#include "../../riscv-full/tests/full_core_harness.h"

#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using full_probe::InterconnectProbe;

/// AXI 响应码（`include/axi4/axi_resp.h` 是唯一权威 ⇒ 此处只做**断言用**的常量）
constexpr std::uint64_t kDecerr = 0x3ull;   // `2'b11`

/// 观测窗口（拍）—— 手推：互连的地址译码是**组合**的 ⇒ ⇒ 请求当拍即被选中；
/// DECERR 的应答需要 error responder 的寄存器 ⇒ ⇒ 2–3 拍足够 ⇒ 留 8 拍余量。
constexpr std::size_t kProbeCycles = 8;

/// 本用例用的**请求 ID**（固定值 ⇒ 「ID 回显」可判）
constexpr std::uint64_t kArId = 0x5ull;
constexpr std::uint64_t kAwId = 0x7ull;

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

/// **一次读探测**的结果
struct ReadProbe {
    bool saw_slave_valid[4] = {false, false, false, false};  ///< 哪一路的 `arvalid` 出现过
    bool saw_rvalid = false;        ///< 主口是否收到过读响应
    std::uint64_t rresp = 0;        ///< 读响应码（最后一次有效响应的值）
    std::uint64_t rid = 0;          ///< 读响应 ID（**回显**）
    bool saw_rlast = false;         ///< 是否收到过 `rlast`
};

/// 驱动一次 AR 并采集观测（**不**依赖任何具体时序 ⇒ 逐拍累加 ⇒ 抗抖动）
ReadProbe probe_read(InterconnectProbe &p, Simulator &sim, std::uint64_t addr) {
    ReadProbe r;
    sim.set_input_value(p.io().m0_araddr, addr);
    sim.set_input_value(p.io().m0_arid, kArId);
    sim.set_input_value(p.io().m0_arlen, 0u);
    sim.set_input_value(p.io().m0_arsize, 2u);   // 4 字节
    sim.set_input_value(p.io().m0_arburst, 1u);  // INCR
    sim.set_input_value(p.io().m0_arvalid, 1u);
    sim.set_input_value(p.io().m0_rready, 1u);
    for (std::size_t c = 0; c < kProbeCycles; ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(p.io().s0_arvalid))) r.saw_slave_valid[0] = true;
        if (u64(sim.get_port_value(p.io().s1_arvalid))) r.saw_slave_valid[1] = true;
        if (u64(sim.get_port_value(p.io().s2_arvalid))) r.saw_slave_valid[2] = true;
        if (u64(sim.get_port_value(p.io().s3_arvalid))) r.saw_slave_valid[3] = true;
        if (u64(sim.get_port_value(p.io().m0_rvalid))) {
            r.saw_rvalid = true;
            r.rresp = u64(sim.get_port_value(p.io().m0_rresp));
            r.rid = u64(sim.get_port_value(p.io().m0_rid));
            if (u64(sim.get_port_value(p.io().m0_rlast))) r.saw_rlast = true;
        }
        sim.tick(1);
    }
    sim.set_input_value(p.io().m0_arvalid, 0u);
    return r;
}

/// **一次写探测**的结果
struct WriteProbe {
    bool saw_slave_awvalid[4] = {false, false, false, false};  ///< 哪一路的 `awvalid` 出现过
    bool saw_bvalid = false;        ///< 主口是否收到过写响应
    std::uint64_t bresp = 0;        ///< 写响应码
    std::uint64_t bid = 0;          ///< 写响应 ID（**回显**）
};

/// 驱动一次 AW + W 并采集观测
WriteProbe probe_write(InterconnectProbe &p, Simulator &sim, std::uint64_t addr) {
    WriteProbe w;
    sim.set_input_value(p.io().m0_awaddr, addr);
    sim.set_input_value(p.io().m0_awid, kAwId);
    sim.set_input_value(p.io().m0_awlen, 0u);
    sim.set_input_value(p.io().m0_awsize, 2u);
    sim.set_input_value(p.io().m0_awburst, 1u);
    sim.set_input_value(p.io().m0_wdata, 0xDEAD'BEEFu);
    sim.set_input_value(p.io().m0_wid, kAwId);
    sim.set_input_value(p.io().m0_wstrb, 0xFu);
    sim.set_input_value(p.io().m0_wlast, 1u);
    sim.set_input_value(p.io().m0_bready, 1u);
    sim.set_input_value(p.io().m0_awvalid, 1u);
    sim.set_input_value(p.io().m0_wvalid, 1u);
    for (std::size_t c = 0; c < kProbeCycles; ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(p.io().s0_awvalid))) w.saw_slave_awvalid[0] = true;
        if (u64(sim.get_port_value(p.io().s1_awvalid))) w.saw_slave_awvalid[1] = true;
        if (u64(sim.get_port_value(p.io().s2_awvalid))) w.saw_slave_awvalid[2] = true;
        if (u64(sim.get_port_value(p.io().s3_awvalid))) w.saw_slave_awvalid[3] = true;
        if (u64(sim.get_port_value(p.io().m0_bvalid))) {
            w.saw_bvalid = true;
            w.bresp = u64(sim.get_port_value(p.io().m0_bresp));
            w.bid = u64(sim.get_port_value(p.io().m0_bid));
        }
        sim.tick(1);
    }
    sim.set_input_value(p.io().m0_awvalid, 0u);
    sim.set_input_value(p.io().m0_wvalid, 0u);
    return w;
}

/// 探针的公共初始化（**全部输入显式驱动** ⇒ 未驱动的输入读到未定义值 ⇒ 判据失真）
void init_probe(InterconnectProbe &p, Simulator &sim) {
    sim.set_input_value(p.io().m0_awaddr, 0u);
    sim.set_input_value(p.io().m0_awid, 0u);
    sim.set_input_value(p.io().m0_awlen, 0u);
    sim.set_input_value(p.io().m0_awsize, 0u);
    sim.set_input_value(p.io().m0_awburst, 0u);
    sim.set_input_value(p.io().m0_awvalid, 0u);
    sim.set_input_value(p.io().m0_wdata, 0u);
    sim.set_input_value(p.io().m0_wid, 0u);
    sim.set_input_value(p.io().m0_wstrb, 0u);
    sim.set_input_value(p.io().m0_wlast, 0u);
    sim.set_input_value(p.io().m0_wvalid, 0u);
    sim.set_input_value(p.io().m0_bready, 0u);
    sim.set_input_value(p.io().m0_araddr, 0u);
    sim.set_input_value(p.io().m0_arid, 0u);
    sim.set_input_value(p.io().m0_arlen, 0u);
    sim.set_input_value(p.io().m0_arsize, 0u);
    sim.set_input_value(p.io().m0_arburst, 0u);
    sim.set_input_value(p.io().m0_arvalid, 0u);
    sim.set_input_value(p.io().m0_rready, 0u);
}

}  // namespace

// ----------------------------------------------------------------------------
// U1 / U2：**窗口下标 == 从口下标**
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: full 互连的窗口路由（kItcm → s0 · kDtcm → s1）",
          "[riscv-full-soc][interconnect][routing]") {
    auto dev = std::make_unique<ch::ch_device<InterconnectProbe>>();
    Simulator sim(dev->context());
    auto &p = dev->instance();
    init_probe(p, sim);

    // ---- U1：I-TCM 段 ⇒ **s0** ----
    {
        const ReadProbe r = probe_read(p, sim, riscv::kItcm.base);
        INFO("s0_arvalid=" << r.saw_slave_valid[0] << " s1=" << r.saw_slave_valid[1]
                            << " s2=" << r.saw_slave_valid[2] << " s3=" << r.saw_slave_valid[3]);
        REQUIRE(r.saw_slave_valid[0]);
        REQUIRE_FALSE(r.saw_slave_valid[1]);
        REQUIRE_FALSE(r.saw_slave_valid[2]);
        REQUIRE_FALSE(r.saw_slave_valid[3]);
        // ⚠️ 从口**不模拟** ⇒ ⇒ 已映射 ⇒ 无响应（**不是** DECERR）
        REQUIRE_FALSE(r.saw_rvalid);
    }

    // ---- U2：D-TCM 段 ⇒ **s1** ----
    {
        const ReadProbe r = probe_read(p, sim, riscv::kDtcm.base);
        INFO("s0_arvalid=" << r.saw_slave_valid[0] << " s1=" << r.saw_slave_valid[1]);
        REQUIRE_FALSE(r.saw_slave_valid[0]);
        REQUIRE(r.saw_slave_valid[1]);
        REQUIRE_FALSE(r.saw_slave_valid[2]);
        REQUIRE_FALSE(r.saw_slave_valid[3]);
        REQUIRE_FALSE(r.saw_rvalid);
    }

    // ---- U3：D-TCM 段的**写** ⇒ **s1**（AW 面）----
    {
        const WriteProbe w = probe_write(p, sim, riscv::kDtcm.base);
        INFO("s0_awvalid=" << w.saw_slave_awvalid[0] << " s1=" << w.saw_slave_awvalid[1]);
        REQUIRE_FALSE(w.saw_slave_awvalid[0]);
        REQUIRE(w.saw_slave_awvalid[1]);
        REQUIRE_FALSE(w.saw_slave_awvalid[2]);
        REQUIRE_FALSE(w.saw_slave_awvalid[3]);
        REQUIRE_FALSE(w.saw_bvalid);   // 从口不应答 ⇒ 无 B 响应
    }
}

// ----------------------------------------------------------------------------
// U4 / U5：**未映射（MMIO 段）⇒ DECERR + ID 回显**
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: 未映射地址（MMIO 段）⇒ DECERR + ID 回显",
          "[riscv-full-soc][interconnect][decerr]") {
    auto dev = std::make_unique<ch::ch_device<InterconnectProbe>>();
    Simulator sim(dev->context());
    auto &p = dev->instance();
    init_probe(p, sim);

    const std::uint64_t kMmio = riscv::kMmioBase;   // 0x8010_0000（**库层表** ⇒ 不手写）

    // ---- U4：读 ----
    {
        const ReadProbe r = probe_read(p, sim, kMmio);
        INFO("rvalid=" << r.saw_rvalid << " rresp=" << r.rresp << " rid=" << r.rid);
        // ⚠️ **四路都 MUST 不被选中**（MMIO 继续挂 Lite 互联 ⇒ 不得被 full 互连吞掉）
        REQUIRE_FALSE(r.saw_slave_valid[0]);
        REQUIRE_FALSE(r.saw_slave_valid[1]);
        REQUIRE_FALSE(r.saw_slave_valid[2]);
        REQUIRE_FALSE(r.saw_slave_valid[3]);
        // ⚠️ MUST 是「**有响应且是 DECERR**」（不是「没有响应」⇒ 否则挂死而非报错）
        REQUIRE(r.saw_rvalid);
        REQUIRE(r.rresp == kDecerr);
        REQUIRE(r.rid == kArId);       // **ID 回显**
        REQUIRE(r.saw_rlast);
    }

    // ---- U5：写 ----
    {
        const WriteProbe w = probe_write(p, sim, kMmio);
        INFO("bvalid=" << w.saw_bvalid << " bresp=" << w.bresp << " bid=" << w.bid);
        REQUIRE_FALSE(w.saw_slave_awvalid[0]);
        REQUIRE_FALSE(w.saw_slave_awvalid[1]);
        REQUIRE_FALSE(w.saw_slave_awvalid[2]);
        REQUIRE_FALSE(w.saw_slave_awvalid[3]);
        REQUIRE(w.saw_bvalid);
        REQUIRE(w.bresp == kDecerr);
        REQUIRE(w.bid == kAwId);       // **ID 回显**
    }
}

// ----------------------------------------------------------------------------
// U6：**b 批预留窗口 ⇒ 路由到 s2 且无响应**（**不是** DECERR）
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: b 批预留窗口（0xF000_0000）⇒ 路由到 s2 且无响应（不是 DECERR）",
          "[riscv-full-soc][interconnect][reserved]") {
    auto dev = std::make_unique<ch::ch_device<InterconnectProbe>>();
    Simulator sim(dev->context());
    auto &p = dev->instance();
    init_probe(p, sim);

    const ReadProbe r = probe_read(p, sim, 0xF000'0000ull);
    INFO("s0=" << r.saw_slave_valid[0] << " s1=" << r.saw_slave_valid[1]
               << " s2=" << r.saw_slave_valid[2] << " s3=" << r.saw_slave_valid[3]
               << " rvalid=" << r.saw_rvalid);
    // ⚠️ **预留窗口在表里** ⇒ ⇒ 被路由到 s2（tie 0 ⇒ 无应答）
    REQUIRE(r.saw_slave_valid[2]);
    REQUIRE_FALSE(r.saw_slave_valid[0]);
    REQUIRE_FALSE(r.saw_slave_valid[1]);
    REQUIRE_FALSE(r.saw_slave_valid[3]);
    // ⇒ ⇒ **不是** DECERR（那会掩盖「b 批还没接 s2/s3」这个事实）
    REQUIRE_FALSE(r.saw_rvalid);
}

// ----------------------------------------------------------------------------
// U8：**主存段（w3）⇒ 路由到 s3 且无响应**（**不是** DECERR）—— b1 批的**中间态**
// ----------------------------------------------------------------------------
// ⚠️ **中间态登记**（change `rv32i-full-l2-dram-2026-12` · T1.4）：
//   **b1 批**把 w3 从「预留窗（4 KiB）」改成**主存段（16 KiB · Q3）**并**派生自库层表**
//   `riscv::kDram` ⇒ ⇒ 但 **L2 在 b2/b3 批才接上** ⇒ ⇒ 本批 s3 **仍 tie 0**
//   ⇒ ⇒ 访问主存段 = 「**路由到 s3 但无任何响应**」（**不是** DECERR）。
//   ⇒ ⇒ 后果 = 「挂死」⇒ ⇒ MUST 钉死（承 U6 先例）⇒ ⇒ 免得后人误以为它会 DECERR，
//   或误以为「主存段已在表里 ⇒ 已可用」。
TEST_CASE("full-soc: 主存段（0xF001_0000）⇒ 路由到 s3 且无响应（不是 DECERR · b1 中间态）",
          "[riscv-full-soc][interconnect][dram-segment]") {
    auto dev = std::make_unique<ch::ch_device<InterconnectProbe>>();
    Simulator sim(dev->context());
    auto &p = dev->instance();
    init_probe(p, sim);

    // ⚠️ 地址 MUST 取**段基址**（派生自库层表 ⇒ ⇒ 与产品窗口表同源）
    const ReadProbe r = probe_read(p, sim, riscv::kDram.base);
    INFO("s0=" << r.saw_slave_valid[0] << " s1=" << r.saw_slave_valid[1]
               << " s2=" << r.saw_slave_valid[2] << " s3=" << r.saw_slave_valid[3]
               << " rvalid=" << r.saw_rvalid);
    // ⚠️ **主存段在表里** ⇒ ⇒ 被路由到 s3（tie 0 ⇒ 无应答）
    REQUIRE(r.saw_slave_valid[3]);
    REQUIRE_FALSE(r.saw_slave_valid[0]);
    REQUIRE_FALSE(r.saw_slave_valid[1]);
    REQUIRE_FALSE(r.saw_slave_valid[2]);
    // ⇒ ⇒ **不是** DECERR（那会掩盖「b2/b3 批还没把 L2 接上 s3」这个事实）
    REQUIRE_FALSE(r.saw_rvalid);
}

// ----------------------------------------------------------------------------
// U7：D 侧「store → load 同一地址」⇒ 读回刚写的值（探测 R1 的可达性）
// ----------------------------------------------------------------------------
TEST_CASE("full-soc: D 侧读后写序（store → load 同一地址 ⇒ 读到刚写的值）",
          "[riscv-full-soc][interconnect][read-after-write]") {
    ch::ch_device<full_test::FullCoreHarness> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // ⚠️ **全部 `ch_in` 显式驱动**（未驱动的输入读到未定义值 ⇒ 期望值会「碰巧」通过）
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);
    sim.set_input_value(io.axil_awready, 0u);
    sim.set_input_value(io.axil_wready, 0u);
    sim.set_input_value(io.axil_bresp, 0u);
    sim.set_input_value(io.axil_bvalid, 0u);
    sim.set_input_value(io.axil_arready, 0u);
    sim.set_input_value(io.axil_rdata, 0u);
    sim.set_input_value(io.axil_rresp, 0u);
    sim.set_input_value(io.axil_rvalid, 0u);

    // ---- 固件（**手推**）：store 42 到 D-TCM，紧接着 load 回来 ----
    // | 字 | 指令 | 作用 |
    // |---|---|---|
    // | 0 | `lui  x2, 0x80010` | x2 = 0x8001_0000（D-TCM 段基址） |
    // | 1 | `addi x1, x0, 42`  | x1 = 42（store 的数据） |
    // | 2 | `sw   x1, 0(x2)`   | D-TCM[0x8001_0000] = 42 |
    // | 3 | `lw   x3, 0(x2)`   | x3 = 42（**读回** ⇒ 判据的承重点） |
    // | 4 | `jal  x0, 0`       | 自环（x0 不写） |
    const std::vector<std::uint32_t> fw = {
        riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDtcm.base) >> 12),
        riscv::ADDI(1, 0, 42),
        riscv::SW(1, 2, 0),
        riscv::LW(3, 2, 0),
        riscv::JAL(0, 0),
    };
    constexpr std::size_t kFillWords = 64;
    constexpr std::size_t kCycles = 120;

    // ---- 装载（`ext_rst` 保持 1 ⇒ 核在复位 ⇒ 装载不产生事件）----
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kFillWords; ++i) {
        // ⚠️ **本用例的 `prog_addr` = 核级 harness 的「I-TCM 内字索引」**（**不是** SoC 根的
        //    绝对字节地址）⇒ ⇒ **不在** `rv32i-full-l2-dram-2026-12` b1 批的语义变更范围
        //    （change `tasks.md` T1.5 ⑤ 的显式例外：「core 级 harness 的同名 `prog_addr`
        //    **不在**本语义变更范围（harness 自有字索引）」）⇒ ⇒ 改的是 **SoC 根**的装载口。
        sim.set_input_value(io.prog_addr, static_cast<std::uint64_t>(i));
        sim.set_input_value(io.prog_data, i < fw.size() ? fw[i] : riscv::NOP);
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);

    // ---- 释放复位并逐拍观测 D-L1 的读回数据 ----
    sim.set_input_value(io.ext_rst, 0u);
    bool saw_42 = false;
    std::uint64_t last_rdata = 0;
    for (std::size_t c = 0; c < kCycles; ++c) {
        sim.eval_combinational();
        last_rdata = u64(sim.get_port_value(io.obs_data_rdata));
        if (last_rdata == 42u) saw_42 = true;
        sim.tick(1);
    }

    INFO("last obs_data_rdata=" << last_rdata);
    // ⇒ ⇒ **承重**：store 的值 MUST 被 load 读回（store 丢了 ⇒ 读回 0 ⇒ 红）
    REQUIRE(saw_42);
    // ⇒ ⇒ 程序真的跑起来了（退休 ≥ 4 条：lui/addi/sw/lw + 自环）
    REQUIRE(u64(sim.get_port_value(io.obs_perf_instructions)) >= 4u);
    // ⇒ ⇒ 无非法指令（读回值不是「乱执行」出来的）
    REQUIRE(u64(sim.get_port_value(io.dbg_illegal_reason)) == 0u);
}
