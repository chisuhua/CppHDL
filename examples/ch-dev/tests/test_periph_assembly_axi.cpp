// examples/ch-dev/tests/test_periph_assembly_axi.cpp
//
// ADR-106 V9：装配级链路（双后端）—— **AXI 腿**（`Axi4LiteAdapter` ingress，`IDW=1`）。
// - 链路 = Axi4LiteMasterPorts → adapter.master_in → WSkid → MasterErrGate
//   → MemMappedCore<1,2,…> → GPIO / UART（canonical `up` 从端）。
// - 载体分离依据 = ADR-106 dated addendum（2027-01-01 · V9 两腿载体分离）：
//   AXI 腿必然 include `interconnect/proto/**` ⇒ 落 examples 侧（不入 ADR-099 D7 ⑥
//   护栏 `verify_ch_dev_no_forbidden_dep.sh` 的扫描面）。
// 注释用角色名，不写具体带 rst_n 的组件类名。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "codegen_verilog.h"
#include "component.h"
#include "device.h"
#include "simulator.h"
#include "dual_backend_fixture.h"

#include "ch-dev/peripherals/ch_gpio.h"
#include "ch-dev/peripherals/ch_uart.h"
#include "ch-dev/ch_dev_slave_core.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/core/mem_mapped_core.h"
#include "interconnect/l2_err_gate.h"
#include "interconnect/window_desc.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/proto/axi4_lite/axi4_lite_ports.h"
#include "rtl_emit/manifest.h"
#include "external_tool_helpers.h"

#include "test_ch_dev_periph_common.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>

using namespace ch_test_periph;
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;

namespace {

constexpr uint64_t kGpioBase = 0x1000'0000ull;
constexpr unsigned kGpioSize = 0x1000;
constexpr uint64_t kUartBase = 0x1000'1000ull;
constexpr unsigned kUartSize = 0x1000;
constexpr uint64_t kErrBase = 0x3000'0000ull;
constexpr unsigned kErrSize = 0x1000;

// 路由窗口：GPIO / UART 两代表 IP + 一个 fabric 显式 `kErr` 窗口
// （`kErrBase` 与未路由地址 0x2000'0000 分离 ⇒ 两条错误来源各自可判）。
struct Map3 {
    static constexpr RoutedWindowDesc windows[3] = {
        {kGpioBase, kGpioSize, 0u},
        {kUartBase, kUartSize, 1u},
        {kErrBase, kErrSize, kErr},
    };
};

// ── AXI 腿 harness：Axi4LiteAdapter ingress（IDW=1）··························
// 链路 = Axi4LiteMasterPorts → adapter.master_in → WSkid → MasterErrGate
//        → MemMappedCore<1,2,…> → GPIO / UART（canonical `up` 从端）。
using AxiGpio = ch::ch_dev::ChGpio<kAW, 1, kDW, kSW, kGpioBase, kGpioSize, 8>;
using AxiUart = ch::ch_dev::ChUart<kAW, 1, kDW, kSW, kUartBase, kUartSize, 16>;
using AxiLiteMP = ch::interconnect::proto::Axi4LiteMasterPorts<kAW, kDW, kSW>;
using AxiLiteAdapterT = ch::interconnect::proto::Axi4LiteAdapter<kAW, kDW, kSW>;
using AxiMSig = MemMappedMasterSignals<kAW, 1, kDW, kSW>;
using AxiSSig = MemMappedSlaveSignals<kAW, 1, kDW, kSW>;

class AxiLegHarness : public ch::Component {
public:
    __io(ch_in<ch_bool> rst_n{"rst_n"};
         AxiLiteMP m{"m_"};
         ch_in<ch_uint<8>> gpio_in{"gpio_in"};
         ch_out<ch_uint<8>> gpio_out{"gpio_out"};
         ch_out<ch_uint<8>> gpio_dir{"gpio_dir"};
         ch_out<ch_bool> uart_tx{"uart_tx"};
         ch_in<ch_bool> uart_rx{"uart_rx"};
         ch_out<ch_bool> dbg_gpio_req{"dbg_gpio_req"};
         ch_out<ch_bool> dbg_uart_req{"dbg_uart_req"};)
    AxiLegHarness(ch::Component *parent = nullptr, const std::string &name = "axi_leg")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        ch::ch_module<AxiGpio> gpio{"gpio"};
        ch::ch_module<AxiUart> uart{"uart"};
        gpio.io().rst_n <<= io().rst_n;
        uart.io().rst_n <<= io().rst_n;
        gpio.io().gpio_in <<= ch_uint<8>(io().gpio_in.impl());
        uart.io().uart_rx <<= ch_bool(io().uart_rx.impl());

        const ch_bool rst = ch_bool(io().rst_n.impl());

        AxiMSig raw, core, out;
        AxiLiteAdapterT::master_in(io().m, raw);
        AxiLiteAdapterT::WSkid<1> wskid(io().m, rst);
        wskid.drive_core_in(raw);
        MemMappedMasterErrGate<kAW, 1, kDW, kSW> mgate(rst);
        const ch_bool bad_rd = AxiLiteAdapterT::bad_rd(raw);
        const ch_bool bad_wr = AxiLiteAdapterT::bad_wr(raw);
        mgate.gate_in(raw, core, bad_rd, bad_wr);

        AxiSSig ss0, ss1;
        ch::ch_dev::read_ssig_from_up(ss0, gpio.io().up);
        ch::ch_dev::read_ssig_from_up(ss1, uart.io().up);
        std::array<AxiMSig *, 1> ma = {&core};
        std::array<AxiSSig *, 2> sa = {&ss0, &ss1};
        MemMappedCore<1, 2, kAW, 1, kDW, kSW, Map3>::build(ma, sa, Map3{}, rst);

        mgate.gate_out(raw, core, out);
        AxiLiteAdapterT::master_out(io().m, out);
        AxiMSig skid_view;
        skid_view.wr_beat_ready = mgate.skid_ready(core);
        wskid.connect_core_ready(io().m, skid_view);

        ch::ch_dev::drive_up_from_ssig(ss0, gpio.io().up);
        ch::ch_dev::drive_up_from_ssig(ss1, uart.io().up);
        io().gpio_out <<= ch_uint<8>(gpio.io().gpio_out.impl());
        io().gpio_dir <<= ch_uint<8>(gpio.io().gpio_dir.impl());
        io().uart_tx <<= ch_bool(uart.io().uart_tx.impl());
        // 设备请求面探针：该拍设备 `up` 收到请求（址/数据 valid 任一为 1）
        io().dbg_gpio_req <<= (ch_bool(gpio.io().up.rd_req_valid.impl()) |
                               ch_bool(gpio.io().up.wr_addr_valid.impl()));
        io().dbg_uart_req <<= (ch_bool(uart.io().up.rd_req_valid.impl()) |
                               ch_bool(uart.io().up.wr_addr_valid.impl()));
    }
};

// ── AXI4-Lite 主端驱动助手（逐拍采样设备请求计数）──────────────────────────
struct AxiLegProbe {
    unsigned gpio_req = 0;  // 设备收到请求的采样拍数
    unsigned uart_req = 0;
};

template <typename IoT>
void axi_idle(ch::Simulator &sim, IoT &io) {
    sim.set_input_value(io.rst_n, 1);
    sim.set_input_value(io.m.awaddr, 0);
    sim.set_input_value(io.m.awsize, 2);
    sim.set_input_value(io.m.awprot, 0);
    sim.set_input_value(io.m.awvalid, 0);
    sim.set_input_value(io.m.wdata, 0);
    sim.set_input_value(io.m.wstrb, 0);
    sim.set_input_value(io.m.wvalid, 0);
    sim.set_input_value(io.m.bready, 0);
    sim.set_input_value(io.m.araddr, 0);
    sim.set_input_value(io.m.arsize, 2);
    sim.set_input_value(io.m.arprot, 0);
    sim.set_input_value(io.m.arvalid, 0);
    sim.set_input_value(io.m.rready, 0);
    sim.set_input_value(io.gpio_in, 0);
    sim.set_input_value(io.uart_rx, 1);
}

template <typename IoT>
void axi_eval_count(ch::Simulator &sim, IoT &io, AxiLegProbe *probe) {
    sim.eval_combinational();
    if (probe != nullptr) {
        if (pv(sim, io.dbg_gpio_req) != 0) ++probe->gpio_req;
        if (pv(sim, io.dbg_uart_req) != 0) ++probe->uart_req;
    }
}

struct AxiReadResult {
    uint64_t data = 0;
    uint64_t resp = 0xFF;  // AXI RRESP: 0=OKAY 2=SLVERR 3=DECERR
};

template <typename IoT>
AxiReadResult axi_read(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t size,
                       AxiLegProbe *probe = nullptr) {
    auto &m = io.m;
    sim.set_input_value(m.araddr, addr);
    sim.set_input_value(m.arsize, size);
    sim.set_input_value(m.arprot, 0);
    sim.set_input_value(m.arvalid, 1);
    sim.set_input_value(m.rready, 1);

    bool ar_ok = false;
    for (int i = 0; i < 64 && !ar_ok; ++i) {
        axi_eval_count(sim, io, probe);
        ar_ok = (pv(sim, m.arready) != 0);
        sim.tick();
        if (ar_ok) sim.set_input_value(m.arvalid, 0);
    }
    REQUIRE(ar_ok);

    AxiReadResult r;
    bool r_ok = false;
    for (int i = 0; i < 64 && !r_ok; ++i) {
        axi_eval_count(sim, io, probe);
        if (pv(sim, m.rvalid) != 0) {
            r.data = pv(sim, m.rdata);
            r.resp = pv(sim, m.rresp);
            r_ok = true;
        }
        sim.tick();
    }
    REQUIRE(r_ok);
    sim.set_input_value(m.rready, 0);
    sim.eval_combinational();
    return r;
}

/// 返回 AXI BRESP（0=OKAY 2=SLVERR 3=DECERR）。
template <typename IoT>
uint64_t axi_write(ch::Simulator &sim, IoT &io, uint64_t addr, uint64_t data,
                   uint64_t strb, uint64_t size,
                   AxiLegProbe *probe = nullptr) {
    auto &m = io.m;
    sim.set_input_value(m.awaddr, addr);
    sim.set_input_value(m.awsize, size);
    sim.set_input_value(m.awprot, 0);
    sim.set_input_value(m.awvalid, 1);
    sim.set_input_value(m.wdata, data);
    sim.set_input_value(m.wstrb, strb);
    sim.set_input_value(m.wvalid, 1);
    sim.set_input_value(m.bready, 0);

    bool aw_ok = false;
    bool w_ok = false;
    for (int i = 0; i < 64 && !(aw_ok && w_ok); ++i) {
        axi_eval_count(sim, io, probe);
        const bool aw_hs = !aw_ok && (pv(sim, m.awready) != 0);
        const bool w_hs = !w_ok && (pv(sim, m.wready) != 0);
        sim.tick();
        if (aw_hs) {
            aw_ok = true;
            sim.set_input_value(m.awvalid, 0);
        }
        if (w_hs) {
            w_ok = true;
            sim.set_input_value(m.wvalid, 0);
        }
    }
    REQUIRE(aw_ok);
    REQUIRE(w_ok);

    uint64_t bresp = 0xFF;  // 哨兵：未观测到 bvalid 即被 REQUIRE 拦住
    bool b_ok = false;
    sim.set_input_value(m.bready, 1);
    for (int i = 0; i < 64 && !b_ok; ++i) {
        axi_eval_count(sim, io, probe);
        if (pv(sim, m.bvalid) != 0) {
            bresp = pv(sim, m.bresp);
            b_ok = true;
        }
        sim.tick();
    }
    REQUIRE(b_ok);
    sim.set_input_value(m.bready, 0);
    sim.eval_combinational();
    return bresp;
}

} // namespace

DUAL_BACKEND_TEST_PAIR(
    AxiLegHarness,
    "ch-dev assembly: AXI4-Lite leg (IDW=1) routes GPIO/UART + error layers",
    "[ch_dev][assembly][axi][dual]", [&]() {
        auto &io = dev.instance().io();
        axi_idle(sim, io);
        sim.set_input_value(io.gpio_in, 0xA5);
        sim.set_input_value(io.uart_rx, 1);
        reset(sim, io);

        AxiLegProbe probe;

        // 合法写 GPIO.DATA_OUT = 0x5A（awsize = 2）⇒ BRESP = OKAY(0)
        REQUIRE(axi_write(sim, io, kGpioBase + 0x00, 0x5A, 0xF, 2, &probe) == 0);
        REQUIRE(probe.gpio_req > 0);  // 探针自证：合法请求确实下推到了设备
        REQUIRE(pv(sim, io.gpio_out) == 0x5A);

        // 合法写 GPIO.DIRECTION = 0x0F ⇒ OKAY + gpio_dir 跟随
        REQUIRE(axi_write(sim, io, kGpioBase + 0x08, 0x0F, 0xF, 2, &probe) == 0);
        REQUIRE(pv(sim, io.gpio_dir) == 0x0F);

        // 合法读 GPIO.DATA_OUT ⇒ OKAY + 0x5A
        {
            auto r = axi_read(sim, io, kGpioBase + 0x00, 2, &probe);
            REQUIRE(r.resp == 0);
            REQUIRE(r.data == 0x5A);
        }

        // RO 写 GPIO.DATA_IN（0x04）⇒ BRESP = OKAY(0)，读值仍为 gpio_in（0xA5）
        REQUIRE(axi_write(sim, io, kGpioBase + 0x04, 0xFF, 0xF, 2, &probe) == 0);
        {
            auto r = axi_read(sim, io, kGpioBase + 0x04, 2, &probe);
            REQUIRE(r.resp == 0);
            REQUIRE(r.data == 0xA5);
        }

        // 第二代表 IP（UART）：写 TX_DATA = 0xA5（wstrb[0] 触发 8N1 起始位）⇒ OKAY
        REQUIRE(axi_write(sim, io, kUartBase + 0x00, 0xA5, 0x1, 2, &probe) == 0);
        REQUIRE(probe.uart_req > 0);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.uart_tx) == 0);  // 起始位（BIT_PERIOD=16 拍内保持 0）
        {
            auto r = axi_read(sim, io, kUartBase + 0x00, 2, &probe);
            REQUIRE(r.resp == 0);
            REQUIRE(r.data == 0xA5);
        }

        // 窗口内未命中偏移（GPIO 窗口内但无寄存器）⇒ RRESP = SLVERR(2)
        {
            auto r = axi_read(sim, io, kGpioBase + 0x40, 2, &probe);
            REQUIRE(r.resp == 2);
            REQUIRE(r.data == 0);
        }

        // 未路由地址（fabric 窗口外）⇒ DECERR(3) 且设备请求计数 0（无任何下推）
        {
            const unsigned g0 = probe.gpio_req;
            const unsigned u0 = probe.uart_req;
            auto r = axi_read(sim, io, 0x2000'0000ull, 2, &probe);
            REQUIRE(r.resp == 3);
            REQUIRE(r.data == 0);
            REQUIRE(axi_write(sim, io, 0x2000'0000ull, 0x1234, 0xF, 2, &probe) == 3);
            REQUIRE(probe.gpio_req == g0);
            REQUIRE(probe.uart_req == u0);
        }

        // fabric 显式 `kErr` 窗口 ⇒ DECERR(3) 且设备请求计数 0
        {
            const unsigned g0 = probe.gpio_req;
            const unsigned u0 = probe.uart_req;
            auto r = axi_read(sim, io, kErrBase, 2, &probe);
            REQUIRE(r.resp == 3);
            REQUIRE(r.data == 0);
            REQUIRE(axi_write(sim, io, kErrBase, 0x1234, 0xF, 2, &probe) == 3);
            REQUIRE(probe.gpio_req == g0);
            REQUIRE(probe.uart_req == u0);
        }

        // L2 窄 awsize 拦截：awsize = 1 ⇒ BRESP = SLVERR(2)，设备请求计数 0、DATA_OUT 不变
        {
            const unsigned g0 = probe.gpio_req;
            REQUIRE(axi_write(sim, io, kGpioBase + 0x00, 0x77, 0xF, 1, &probe) == 2);
            REQUIRE(probe.gpio_req == g0);
            auto r = axi_read(sim, io, kGpioBase + 0x00, 2, &probe);
            REQUIRE(r.resp == 0);
            REQUIRE(r.data == 0x5A);
        }
    });

DUAL_BACKEND_TEST_PAIR(
    AxiLegHarness,
    "ch-dev assembly: AXI4-Lite leg shared rst_n mid-transaction recovers (no deadlock)",
    "[ch_dev][assembly][axi][dual]", [&]() {
        auto &io = dev.instance().io();
        axi_idle(sim, io);
        sim.set_input_value(io.gpio_in, 0);
        sim.set_input_value(io.uart_rx, 1);
        reset(sim, io);

        // 起一笔写（AW / W 握手）但不等 B
        sim.set_input_value(io.m.awaddr, kGpioBase + 0x00);
        sim.set_input_value(io.m.awsize, 2);
        sim.set_input_value(io.m.awprot, 0);
        sim.set_input_value(io.m.awvalid, 1);
        sim.set_input_value(io.m.wdata, 0x33);
        sim.set_input_value(io.m.wstrb, 0xF);
        sim.set_input_value(io.m.wvalid, 1);
        sim.set_input_value(io.m.bready, 0);
        bool aw_ok = false;
        bool w_ok = false;
        for (int i = 0; i < 64 && !(aw_ok && w_ok); ++i) {
            sim.eval_combinational();
            const bool aw_hs = !aw_ok && (pv(sim, io.m.awready) != 0);
            const bool w_hs = !w_ok && (pv(sim, io.m.wready) != 0);
            sim.tick();
            if (aw_hs) {
                aw_ok = true;
                sim.set_input_value(io.m.awvalid, 0);
            }
            if (w_hs) {
                w_ok = true;
                sim.set_input_value(io.m.wvalid, 0);
            }
        }
        REQUIRE(aw_ok);
        REQUIRE(w_ok);

        // 共享 rst_n 拉低两拍（adapter WSkid / L2 门 / Core / 两 IP 同一 rst_n）
        sim.set_input_value(io.rst_n, 0);
        sim.tick();
        sim.tick();
        sim.set_input_value(io.rst_n, 1);
        sim.eval_combinational();
        REQUIRE(pv(sim, io.m.bvalid) == 0);  // 无残留 B 应答
        REQUIRE(pv(sim, io.m.rvalid) == 0);

        // 复位后新事务照常完成（无死锁）；被中止写的值不残留
        REQUIRE(axi_write(sim, io, kGpioBase + 0x00, 0x5A, 0xF, 2) == 0);
        REQUIRE(pv(sim, io.gpio_out) == 0x5A);
        auto r = axi_read(sim, io, kGpioBase + 0x00, 2);
        REQUIRE(r.resp == 0);
        REQUIRE(r.data == 0x5A);
    });

TEST_CASE("ch-dev assembly: AXI leg toVerilog + verilator lint (no WIDTHEXPAND/WIDTHTRUNC)",
          "[ch_dev][assembly][axi][emit]") {
    ch::ch_device<AxiLegHarness> dev;
    const auto manifest =
        ch::rtl_emit::build_rtl_manifest(dev.instance(), dev.context());
    REQUIRE(!manifest.port_table.empty());
    for (const auto &pp : manifest.port_table) {
        INFO("top port: " << pp.name << " width=" << pp.width
                          << " role=" << pp.role);
        REQUIRE(pp.width <= 64);  // 顶层端口 ≤ 64 位（Verilator 后端上限）
    }

    const std::string dir = "/tmp/opencode";
    std::filesystem::create_directories(dir);
    const std::string vpath = dir + "/periph_assembly_axi_top.v";
    ch::toVerilog(vpath, dev.instance());
    REQUIRE(std::filesystem::exists(vpath));

    // 默认产物自带 blanket lint_off（`verify_flat_rtl_emit.sh` F1 已登记：真实设计
    // 默认产物必然带宽度告警 —— 如 chlib fifo 计数比较 / 原始 mem sread 复位常量）
    // ⇒ 本判据 = 产物原样 lint 无 %Error / 无宽度告警。
    if (ch_test::tool_available("verilator")) {
        const auto r = ch_test::run_tool(
            "verilator --lint-only --top-module top " + vpath + " 2>&1");
        INFO(r.stdout_out);
        REQUIRE(r.exit_code == 0);
        REQUIRE(r.stdout_out.find("%Error") == std::string::npos);
        REQUIRE(r.stdout_out.find("WIDTHEXPAND") == std::string::npos);
        REQUIRE(r.stdout_out.find("WIDTHTRUNC") == std::string::npos);
    } else {
        WARN("verilator not in PATH — skip lint half");
    }
}
