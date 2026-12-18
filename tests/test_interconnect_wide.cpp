// tests/test_interconnect_wide.cpp
//
// P0e-A2d：宽 payload 判据
//   - 内部 payload 宽度分类 <64 / =64 / >64（规范 bundle 静态宽度）
//   - 顶层 >64 拆分/重组（stream_width_adapter 只用于无内联头纯数据 beat）：
//     narrow(64)×2 → wide(128) → 顶层两路 64 位观测口（lo/hi），双后端 parity
//   - 产物面：emit-rtl 生成 Verilog + Verilator lint（WIDTHEXPAND 等宽度告警默认致命）

#include "catch_amalgamated.hpp"
#include "dual_backend_fixture.h"

#include "ch.hpp"
#include "chlib/stream_width_adapter.h"
#include "codegen_verilog.h"
#include "component.h"
#include "device.h"
#include "interconnect/canonical/mem_mapped.h"
#include "simulator.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect::canonical;

namespace {

// 内部 payload 宽度分类（手推）：MemMappedRdBeat<DW,IDW=4> = data + resp3 + corrupt1 + id4 + last1
static_assert(get_bundle_width<MemMappedRdBeat<32, 4>>() == 32 + 3 + 1 + 4 + 1);
static_assert(get_bundle_width<MemMappedRdBeat<32, 4>>() < 64);
static_assert(ch_width_v<ch_uint<64>> == 64);
// 内部恰好 64 位的规范 payload bundle（55 + resp3 + corrupt1 + id4 + last1 = 64）
static_assert(get_bundle_width<MemMappedRdBeat<55, 4>>() == 64);
static_assert(get_bundle_width<MemMappedRdBeat<64, 4>>() > 64);
static_assert(get_bundle_width<MemMappedRdBeat<128, 4>>() > 64);

class WideDut : public ch::Component {
public:
    __io(ch_in<ch_uint<64>> in_payload{"in_payload"};
         ch_in<ch_bool> in_valid{"in_valid"};
         ch_in<ch_bool> out_ready{"out_ready"};
         ch_out<ch_bool> in_ready{"in_ready"};
         ch_out<ch_bool> out_valid{"out_valid"};
         ch_out<ch_uint<64>> out_lo{"out_lo"};
         ch_out<ch_uint<64>> out_hi{"out_hi"};)

    WideDut(ch::Component *parent = nullptr, const std::string &name = "wide_dut")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_stream<ch_uint<64>> in;
        in.as_master();
        in.payload = io().in_payload;
        in.valid = ch_bool(io().in_valid.impl());
        auto wide = chlib::stream_narrow_to_wide<ch_uint<128>, ch_uint<64>>(in);
        wide.ready <<= ch_bool(io().out_ready.impl());
        io().in_ready = in.ready;
        io().out_valid = wide.valid;
        io().out_lo = bits<63, 0>(wide.payload);
        io().out_hi = bits<127, 64>(wide.payload);
    }
};

template <typename SimT, typename P> inline uint64_t pv(SimT &sim, const P &port) {
    return static_cast<uint64_t>(sim.get_port_value(port));
}

} // namespace

DUAL_BACKEND_TEST_PAIR(
    WideDut,
    "wide payload: 64x2 narrow -> 128 wide -> top-level 64-bit split (lo/hi) parity",
    "[interconnect][wide][dual]", [&]() {
        auto &io = dev.instance().io();
        sim.set_input_value(io.in_payload, 0);
        sim.set_input_value(io.in_valid, 0);
        sim.set_input_value(io.out_ready, 0);
        sim.tick();

        // beat0 = low 64 位（LOWER_FIRST：首拍放低位）
        const uint64_t LO = 0x1111'2222'3333'4444ull;
        const uint64_t HI = 0x5555'6666'7777'8888ull;
        sim.set_input_value(io.in_payload, LO);
        sim.set_input_value(io.in_valid, 1);
        sim.set_input_value(io.out_ready, 1);
        sim.tick();
        // 仅 1 拍后未成组 => out_valid=0
        REQUIRE(pv(sim, io.out_valid) == 0);

        // beat1 = high 64 位
        sim.set_input_value(io.in_payload, HI);
        sim.tick();
        REQUIRE(pv(sim, io.out_valid) == 1);
        REQUIRE(pv(sim, io.out_lo) == LO);
        REQUIRE(pv(sim, io.out_hi) == HI);

        sim.set_input_value(io.in_valid, 0);
        sim.tick();
        REQUIRE(pv(sim, io.out_valid) == 0);
    });

TEST_CASE("wide payload - emit-rtl + verilator lint (WIDTHEXPAND capture)",
          "[interconnect][wide][emit]") {
    ch::ch_device<WideDut> dev;
    const std::string dir = "/tmp/opencode";
    std::filesystem::create_directories(dir);
    const std::string vpath = dir + "/interconnect_wide_top.v";
    ch::toVerilog(vpath, dev.instance());
    REQUIRE(std::filesystem::exists(vpath));
    const std::string lint_path = dir + "/interconnect_wide_top_lint.v";

    // 产物顶层端口名/宽度存在（拆分观测口 lo/hi，全部 ≤64 位）
    {
        std::ifstream in(vpath);
        std::string text((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
        REQUIRE(text.find("out_lo") != std::string::npos);
        REQUIRE(text.find("out_hi") != std::string::npos);
        // 顶层端口表 MUST 无 >64 位端口（内部 128 位寄存器不在此限）
        const auto header_end = text.find(");");
        REQUIRE(header_end != std::string::npos);
        REQUIRE(text.substr(0, header_end).find("[127:0]") == std::string::npos);
        // 去掉 blanket `lint_off WIDTHEXPAND`（默认发射器带它）⇒ lint 真正检查
        // 宽度提升告警（WIDTHEXPAND 捕获）；WIDTHTRUNC 仍保留 lint_off。
        std::string stripped;
        std::size_t pos = 0;
        while (pos < text.size()) {
            auto nl = text.find('\n', pos);
            std::string line = text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
            if (line.find("lint_off WIDTHEXPAND") == std::string::npos) {
                stripped += line;
                stripped += '\n';
            }
            if (nl == std::string::npos) break;
            pos = nl + 1;
        }
        std::ofstream out(lint_path);
        out << stripped;
    }

    // 若 verilator 在 PATH（dual 测试的 _vl_path_env 或本机 PATH）⇒ lint；
    // 默认告警致命 ⇒ 宽度不匹配（WIDTHEXPAND 等）会直接失败。
    if (std::system("command -v verilator >/dev/null 2>&1") == 0) {
        const std::string cmd =
            "verilator --lint-only -Wno-DECLFILENAME -Wno-UNUSEDSIGNAL " + lint_path +
            " >/tmp/opencode/interconnect_wide_lint.log 2>&1";
        int rc = std::system(cmd.c_str());
        INFO("verilator lint rc=" << rc);
        REQUIRE(rc == 0);
    } else {
        WARN("verilator not in PATH — skip lint half (dual target still runs interpreter)");
    }
}
