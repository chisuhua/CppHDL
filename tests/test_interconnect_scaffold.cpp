// tests/test_interconnect_scaffold.cpp
//
// P0a 脚手架判据：中立窗口描述符 + 共享向量夹具 + 与 axi4 侧 helper 双跑一致。
// 手推期望（窗口语义）：
//   - kAdjacent  : 0x1000..0x1FFF 与 0x2000..0x2FFF 相邻 ⇒ non-overlapping == true
//   - kOverlap   : 0x1000..0x2FFF 与 0x2000..0x2FFF 相交 ⇒ false
//   - kUnaligned : base 0x1001 size 0x1000 非法 ⇒ window_is_valid == false
//   - kZeroSize  : size 0 非法 ⇒ false
//   - kTopBoundary: 0xFFFF..F000 + 0x1000 与 0x0 不相交（溢出安全）⇒ true

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "interconnect.h"
#include "interconnect_window_vectors.h"
#include "simulator.h"

#include <array>
#include <cstdint>

#include "axi4/interconnect_common.h"

using namespace ch;
using namespace ch::core;
using namespace ch::interconnect;
using namespace ch_test::interconnect::window_vectors;

namespace {

// 中立 WindowDesc ↔ axi4 AxiAddrWindow 的同源向量（同一份 base/size）
template <unsigned N>
constexpr std::array<WindowDesc, N> to_neutral(const RawWindow (&raw)[N]) {
    std::array<WindowDesc, N> out{};
    for (unsigned i = 0; i < N; ++i) out[i] = WindowDesc{raw[i].base, raw[i].size};
    return out;
}

template <unsigned N>
constexpr std::array<axi4::AxiAddrWindow, N> to_axi(const RawWindow (&raw)[N]) {
    std::array<axi4::AxiAddrWindow, N> out{};
    for (unsigned i = 0; i < N; ++i) out[i] = axi4::AxiAddrWindow{raw[i].base, raw[i].size};
    return out;
}

// 稀疏窗口表（非默认；DECERR/未命中可触发；identity target）
struct SparseMap {
    static constexpr RoutedWindowDesc windows[2] = {
        {0x0000'1000ull, 0x1000ull, 0u},
        {0x0000'4000ull, 0x1000ull, 1u},
    };
};
using SparseTable = WindowTable<SparseMap, 2>;

// 非恒等 + kErr（N=3, S=2）：w[0]→1 · w[1]→kErr · w[2]→0
struct NonIdentityErrMap {
    static constexpr RoutedWindowDesc windows[3] = {
        {0x0000'1000ull, 0x1000ull, 1u},
        {0x0000'2000ull, 0x1000ull, kErr},
        {0x0000'3000ull, 0x1000ull, 0u},
    };
};
using NonIdentityErrTable = WindowTable<NonIdentityErrMap, 2>;

// N < S（N=2, S=3）：未命中 MUST 返回 S=3（≠ N=2）
struct LessWindowThanSlaveMap {
    static constexpr RoutedWindowDesc windows[2] = {
        {0x0000'1000ull, 0x1000ull, 0u},
        {0x0000'2000ull, 0x1000ull, 2u},
    };
};
using LessWindowThanSlaveTable = WindowTable<LessWindowThanSlaveMap, 3>;

// 多窗口同 target（两不重叠窗都指向从口 1）
struct SharedTargetMap {
    static constexpr RoutedWindowDesc windows[3] = {
        {0x0000'1000ull, 0x1000ull, 1u},
        {0x0000'2000ull, 0x1000ull, 1u},
        {0x0000'3000ull, 0x1000ull, 0u},
    };
};
using SharedTargetTable = WindowTable<SharedTargetMap, 2>;

template <typename TableT>
class WindowDecodeDutT : public ch::Component {
public:
    __io(ch_in<ch_uint<32>> addr;
         ch_out<ch_uint<32>> hit;)

    WindowDecodeDutT(ch::Component *parent = nullptr,
                     const std::string &name = "window_decode_dut_t")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        TableT tbl;
        io().hit = tbl.decode(ch_uint<32>(io().addr.impl()));
    }
};

using WindowDecodeDut = WindowDecodeDutT<SparseTable>;

} // namespace

TEST_CASE("Interconnect scaffold - window descriptor vectors", "[interconnect][window]") {
    using namespace ch_test::interconnect::window_vectors;
    const auto adj = to_neutral(kAdjacent);
    const auto ovl = to_neutral(kOverlap);
    const auto una = to_neutral(kUnaligned);
    const auto zer = to_neutral(kZeroSize);
    const auto top = to_neutral(kTopBoundary);
    constexpr axi4::AxiAddrWindow axi_adj[2] = {
        {kAdjacent[0].base, kAdjacent[0].size},
        {kAdjacent[1].base, kAdjacent[1].size},
    };
    constexpr axi4::AxiAddrWindow axi_ovl[2] = {
        {kOverlap[0].base, kOverlap[0].size},
        {kOverlap[1].base, kOverlap[1].size},
    };
    constexpr axi4::AxiAddrWindow axi_top[2] = {
        {kTopBoundary[0].base, kTopBoundary[0].size},
        {kTopBoundary[1].base, kTopBoundary[1].size},
    };

    // 中立侧手推期望
    REQUIRE(windows_non_overlapping(adj));
    REQUIRE_FALSE(windows_non_overlapping(ovl));
    REQUIRE_FALSE(window_is_valid(una[0]));
    REQUIRE_FALSE(window_is_valid(zer[0]));
    REQUIRE(windows_non_overlapping(top));
    REQUIRE(window_is_valid(adj[0]));
    REQUIRE(window_fits(adj[1], 32));

    // 与 axi4 侧 helper 双跑一致（同一组向量两侧判定 MUST 相同）
    REQUIRE(windows_non_overlapping(adj) == axi4::axi_windows_non_overlapping(axi_adj));
    REQUIRE(windows_non_overlapping(ovl) == axi4::axi_windows_non_overlapping(axi_ovl));
    REQUIRE(windows_non_overlapping(top) == axi4::axi_windows_non_overlapping(axi_top));
    REQUIRE(window_overlap(adj[0], adj[1]) == axi4::axi_window_overlap(axi_adj[0], axi_adj[1]));
    REQUIRE(window_overlap(ovl[0], ovl[1]) == axi4::axi_window_overlap(axi_ovl[0], axi_ovl[1]));
}

TEST_CASE("Interconnect scaffold - WindowTable static guard + decode", "[interconnect][window]") {
    STATIC_REQUIRE(SparseTable::N == 2);

    ch::ch_device<WindowDecodeDut> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // 手推：0x1000→s0(0)，0x4ABC→s1(1)，0x2000/0x0000→未映射(2)
    sim.set_input_value(io.addr, 0x0000'1000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 0u);

    sim.set_input_value(io.addr, 0x0000'4ABCu);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 1u);

    sim.set_input_value(io.addr, 0x0000'2000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 2u);

    sim.set_input_value(io.addr, 0x0000'0000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 2u);
}

TEST_CASE("Interconnect scaffold - non-identity target + kErr decode (ADR-103)",
          "[interconnect][window]") {
    STATIC_REQUIRE(NonIdentityErrTable::N == 3);
    ch::ch_device<WindowDecodeDutT<NonIdentityErrTable>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // 手推：w[0]→1 · w[1]→kErr⇒S=2 · w[2]→0 · 未命中⇒S=2
    sim.set_input_value(io.addr, 0x0000'1000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 1u);

    sim.set_input_value(io.addr, 0x0000'2ABCu);
    sim.tick();
    const uint64_t err_hit = static_cast<uint64_t>(sim.get_port_value(io.hit));
    REQUIRE(err_hit == 2u);
    REQUIRE(err_hit != 0xFFFF'FFFFu);

    sim.set_input_value(io.addr, 0x0000'3000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 0u);

    sim.set_input_value(io.addr, 0x0000'0000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 2u);
}

TEST_CASE("Interconnect scaffold - N < S miss returns S (not N)",
          "[interconnect][window]") {
    STATIC_REQUIRE(LessWindowThanSlaveTable::N == 2);
    ch::ch_device<WindowDecodeDutT<LessWindowThanSlaveTable>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // 手推：0x1000⇒0 · 0x2000⇒2 · 未命中⇒3（=S，≠ N=2）
    sim.set_input_value(io.addr, 0x0000'1000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 0u);

    sim.set_input_value(io.addr, 0x0000'2000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 2u);

    sim.set_input_value(io.addr, 0x0000'5000u);
    sim.tick();
    const uint64_t miss = static_cast<uint64_t>(sim.get_port_value(io.hit));
    REQUIRE(miss == 3u);
    REQUIRE(miss != 2u);
}

TEST_CASE("Interconnect scaffold - multiple windows map to same target",
          "[interconnect][window]") {
    STATIC_REQUIRE(SharedTargetTable::N == 3);
    ch::ch_device<WindowDecodeDutT<SharedTargetTable>> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // 手推：0x1000⇒1 · 0x2000⇒1（两窗同 target）· 0x3000⇒0 · 未命中⇒2
    sim.set_input_value(io.addr, 0x0000'1000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 1u);

    sim.set_input_value(io.addr, 0x0000'2000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 1u);

    sim.set_input_value(io.addr, 0x0000'3000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 0u);

    sim.set_input_value(io.addr, 0x0000'4000u);
    sim.tick();
    REQUIRE(static_cast<uint64_t>(sim.get_port_value(io.hit)) == 2u);
}

TEST_CASE("Interconnect scaffold - aggregate header + fields constants", "[interconnect][scaffold]") {
    // 规范字段宽度/编码常量（手推值）
    STATIC_REQUIRE(canonical::kOpcodeWidth == 4);
    STATIC_REQUIRE(canonical::kRespWidth == 3);
    STATIC_REQUIRE(canonical::kBurstWidth == 2);
    STATIC_REQUIRE(canonical::kOpGet == 0);
    STATIC_REQUIRE(canonical::kOpPutFull == 1);
    STATIC_REQUIRE(canonical::kOpPutPartial == 2);
    STATIC_REQUIRE(canonical::kRespOkay == 0);
    STATIC_REQUIRE(canonical::kRespDecErr == 3);
    STATIC_REQUIRE(canonical::kBurstIncr == 0);
    STATIC_REQUIRE(canonical::kBurstFixed == 1);
    STATIC_REQUIRE(canonical::kBurstWrap == 2);
}
