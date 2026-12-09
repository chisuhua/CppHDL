// test_full_adapter_fields.cpp —— ADR-088 · 设计 §3.0 FullAdapter 逐字段契约判据
//
// 判据（手推期望 · 禁抄仿真）：
//   F1 完整腿 input 侧：len/size/burst/ID **转接**（给 3 得 3；实现误 tie 0 ⇒ 红 = M1 锚点）
//   F2 缩形 D 腿（22 根镜像）：缺 id/bready ⇒ 契约 tie（ids=0 · bready=1）；存在的字段仍转接
//   F3 prot 无来源 ⇒ tie 0
//   F4 Full slave 腿 bid/rid **回显转接**（对照 LiteAdapter 恒 0 —— full 侧易错面）
//   F5 output 侧驱动可观测（master_out/slave_out；缩形腿缺字段 = 守卫跳过 ⇒ M4 变异锚点）
//   F6 kM/kS 编译期纯常量 = 模板参数（N==S 断言的 S 派生源）
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "axi4/stream_interconnect.h"
#include "axi4/stream_interconnect_full.h"
#include "axi4/stream_interconnect_s6.h"
#include "core/context.h"
#include "device.h"
#include "simulator.h"

using namespace ch;
using namespace ch::core;
using namespace axi4;

namespace {

constexpr unsigned AW = 32, IDW = 4, DW = 32, NB = 4;
using FMS = FullMasterSignals<AW, IDW, DW, NB>;
using FSS = FullSlaveSignals<AW, IDW, DW, NB>;
using MP = FullMasterPorts<AW, IDW, DW, NB>;
using SP = FullSlavePorts<AW, IDW, DW, NB>;

// ── F6：kM/kS 编译门 ────────────────────────────────────────────────
struct Map1 {
    static constexpr AxiAddrWindow windows[1] = { {0x8000'0000ull, 0x1000ull} };
};
using Eng11 = EngineMS<1, 1, AW, IDW, DW, NB, FullWindowDesc<Map1>>;
using Eng23 = EngineMS<2, 3, AW, IDW, DW, NB, FullWindowDesc<Map1>>;
static_assert(Eng11::kM == 1 && Eng11::kS == 1, "kM/kS MUST == 模板参数");
static_assert(Eng23::kM == 2 && Eng23::kS == 3, "kM/kS MUST == 模板参数（写反 ⇒ 此处红）");

// ── 完整腿探针（input 侧 F1/F3 + output 侧 F5）─────────────────────
struct ProbeMaster : public Component {
    __io(MP m0{"m0_"};
         ch_out<ch_uint<4>> p_arlen{"p_arlen"};  ch_out<ch_uint<4>> p_awlen{"p_awlen"};
         ch_out<ch_uint<4>> p_arid{"p_arid"};    ch_out<ch_uint<2>> p_arburst{"p_arburst"};
         ch_out<ch_bool> p_bready{"p_bready"};   ch_out<ch_uint<3>> p_awprot{"p_awprot"};
         ch_out<ch_uint<3>> p_arsize{"p_arsize"};)
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        FMS fs{};
        FullAdapter<AW, IDW, DW, NB>::master_in(io().m0, fs);
        io().p_arlen <<= ch_uint<4>(fs.arlen.impl());
        io().p_awlen <<= ch_uint<4>(fs.awlen.impl());
        io().p_arid <<= ch_uint<4>(fs.arid.impl());
        io().p_arburst <<= ch_uint<2>(fs.arburst.impl());
        io().p_bready <<= ch_bool(fs.bready.impl());
        io().p_awprot <<= ch_uint<3>(fs.awprot.impl());
        io().p_arsize <<= ch_uint<3>(fs.arsize.impl());

        // F5：output 侧 —— 手动 rebind signals（等价 build 后引擎输出），再绑回腿
        fs.rdata = ch_uint<DW>(0x77_h);
        fs.bid = ch_uint<IDW>(4_d);
        fs.awready = ch_bool(true);
        FullAdapter<AW, IDW, DW, NB>::master_out(io().m0, fs);
    }
    ProbeMaster(ch::Component *p = nullptr, const std::string &n = "pm") : Component(p, n) {}
};

// ── 缩形 D 腿镜像（22 根 · 无 awid/arid/wid/bid/bresp/bvalid/bready/rid）──
struct DLeg {
    ch_out<ch_uint<32>> awaddr;
    ch_out<ch_uint<4>> awlen;
    ch_out<ch_uint<3>> awsize;
    ch_out<ch_uint<2>> awburst;
    ch_out<ch_bool> awvalid;
    ch_in<ch_bool> awready;
    ch_out<ch_uint<32>> wdata;
    ch_out<ch_uint<4>> wstrb;
    ch_out<ch_bool> wlast;
    ch_out<ch_bool> wvalid;
    ch_in<ch_bool> wready;
    ch_out<ch_uint<32>> araddr;
    ch_out<ch_uint<4>> arlen;
    ch_out<ch_uint<3>> arsize;
    ch_out<ch_uint<2>> arburst;
    ch_out<ch_bool> arvalid;
    ch_in<ch_bool> arready;
    ch_in<ch_uint<32>> rdata;
    ch_in<ch_uint<2>> rresp;
    ch_in<ch_bool> rlast;
    ch_in<ch_bool> rvalid;
    ch_out<ch_bool> rready;
    explicit DLeg(const std::string &p)
        : awaddr{p + "awaddr"}, awlen{p + "awlen"}, awsize{p + "awsize"},
          awburst{p + "awburst"}, awvalid{p + "awvalid"}, awready{p + "awready"},
          wdata{p + "wdata"}, wstrb{p + "wstrb"}, wlast{p + "wlast"}, wvalid{p + "wvalid"},
          wready{p + "wready"}, araddr{p + "araddr"}, arlen{p + "arlen"},
          arsize{p + "arsize"}, arburst{p + "arburst"}, arvalid{p + "arvalid"},
          arready{p + "arready"}, rdata{p + "rdata"}, rresp{p + "rresp"},
          rlast{p + "rlast"}, rvalid{p + "rvalid"}, rready{p + "rready"} {}
};

struct ProbeDLeg : public Component {
    __io(DLeg d{"d_"};
         ch_in<ch_uint<4>> din_arlen{"din_arlen"};  ch_in<ch_uint<4>> din_awlen{"din_awlen"};
         ch_in<ch_uint<3>> din_arsize{"din_arsize"}; ch_in<ch_uint<2>> din_arburst{"din_arburst"};
         ch_out<ch_uint<4>> p_arlen{"p_arlen"};     ch_out<ch_uint<4>> p_awlen{"p_awlen"};
         ch_out<ch_uint<3>> p_arsize{"p_arsize"};   ch_out<ch_uint<2>> p_arburst{"p_arburst"};
         ch_out<ch_uint<4>> p_awid{"p_awid"};       ch_out<ch_uint<4>> p_arid{"p_arid"};
         ch_out<ch_uint<4>> p_wid{"p_wid"};         ch_out<ch_bool> p_bready{"p_bready"};
         ch_out<ch_bool> p_awready{"p_awready"};)
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        io().d.arlen <<= io().din_arlen;
        io().d.awlen <<= io().din_awlen;
        io().d.arsize <<= io().din_arsize;
        io().d.arburst <<= io().din_arburst;
        FMS fs{};
        FullAdapter<AW, IDW, DW, NB>::master_in(io().d, fs);
        io().p_arlen <<= ch_uint<4>(fs.arlen.impl());
        io().p_awlen <<= ch_uint<4>(fs.awlen.impl());
        io().p_arsize <<= ch_uint<3>(fs.arsize.impl());
        io().p_arburst <<= ch_uint<2>(fs.arburst.impl());
        io().p_awid <<= ch_uint<4>(fs.awid.impl());
        io().p_arid <<= ch_uint<4>(fs.arid.impl());
        io().p_wid <<= ch_uint<4>(fs.wid.impl());
        io().p_bready <<= ch_bool(fs.bready.impl());
        // F5b：缩形腿 master_out 编译成立 = 守卫跳过缺字段；响应子集回绑可观测
        fs.awready = ch_bool(true);
        FullAdapter<AW, IDW, DW, NB>::master_out(io().d, fs);
        io().p_awready <<= ch_bool(io().d.awready.impl());
    }
    ProbeDLeg(ch::Component *p = nullptr, const std::string &n = "pd") : Component(p, n) {}
} ;

// ── slave 腿探针（F4 回显 + F5 slave_out）──────────────────────────
struct ProbeSlave : public Component {
    __io(SP s0{"s0_"};
         ch_out<ch_uint<4>> p_bid{"p_bid"};   ch_out<ch_uint<4>> p_rid{"p_rid"};
         ch_out<ch_uint<32>> p_rdata{"p_rdata"}; ch_out<ch_bool> p_arready{"p_arready"};)
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        FSS fs{};
        FullAdapter<AW, IDW, DW, NB>::slave_in(io().s0, fs);
        io().p_bid <<= ch_uint<4>(fs.bid.impl());
        io().p_rid <<= ch_uint<4>(fs.rid.impl());
        io().p_rdata <<= ch_uint<32>(fs.rdata.impl());
        io().p_arready <<= ch_bool(fs.arready.impl());
        // F5：引擎→slave 输出侧（手动 rebind 代“build 后”）
        fs.awaddr = ch_uint<AW>(0x1234_h);
        fs.awid = ch_uint<IDW>(3_d);
        fs.arlen = ch_uint<4>(2_d);
        FullAdapter<AW, IDW, DW, NB>::slave_out(io().s0, fs);
    }
    ProbeSlave(ch::Component *p = nullptr, const std::string &n = "ps") : Component(p, n) {}
};

uint64_t val(Simulator &s, auto &p) { return static_cast<uint64_t>(s.get_port_value(p)); }

}  // namespace

TEST_CASE("FullAdapter F1/F3: full master leg passes len/size/burst/id; prot tied", "[stream][adapter][full]") {
    ch::ch_device<ProbeMaster> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.m0.arlen, 3u);
    sim.set_input_value(io.m0.awlen, 2u);   // 非零：证明转接而非 tie 默认 0
    sim.set_input_value(io.m0.arid, 5u);
    sim.set_input_value(io.m0.arburst, 2u); // 非 INCR：证明转接
    sim.set_input_value(io.m0.bready, 0u);  // 字段存在 ⇒ 原样 0（不得被「补 tie」翻成 1）
    sim.tick(1);
    // 手推：全部转接；awprot 无来源 ⇒ 0
    CHECK(val(sim, io.p_arlen) == 3);
    CHECK(val(sim, io.p_awlen) == 2);
    CHECK(val(sim, io.p_arid) == 5);
    CHECK(val(sim, io.p_arburst) == 2);
    CHECK(val(sim, io.p_bready) == 0);
    CHECK(val(sim, io.p_awprot) == 0);
    // F5：master_out 回绑
    CHECK(val(sim, io.m0.rdata) == 0x77);
    CHECK(val(sim, io.m0.bid) == 4);
    CHECK(val(sim, io.m0.awready) == 1);
}

TEST_CASE("FullAdapter F2: reduced D-leg ties ids/bready, passes len/size/burst", "[stream][adapter][full]") {
    ch::ch_device<ProbeDLeg> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.din_arlen, 3u);   // D-L1 真值（4 beat）
    sim.set_input_value(io.din_awlen, 2u);   // 非默认值 ⇒ 转接证据
    sim.set_input_value(io.din_arsize, 1u);  // 非全宽 ⇒ 转接证据（默认会是 kSizeFull=2）
    sim.set_input_value(io.din_arburst, 2u); // 非 INCR ⇒ 转接证据
    sim.tick(1);
    CHECK(val(sim, io.p_arlen) == 3);    // M1 锚点：误 tie 0 ⇒ 红
    CHECK(val(sim, io.p_awlen) == 2);
    CHECK(val(sim, io.p_arsize) == 1);
    CHECK(val(sim, io.p_arburst) == 2);
    // 契约 tie：缺字段路径
    CHECK(val(sim, io.p_awid) == 0);
    CHECK(val(sim, io.p_arid) == 0);
    CHECK(val(sim, io.p_wid) == 0);
    CHECK(val(sim, io.p_bready) == 1);   // tie 1（s6.h:197 b_fire 义务）
    CHECK(val(sim, io.p_awready) == 1);  // F5b：master_out 回绑（守卫跳过缺字段的同调证据）
}

TEST_CASE("FullAdapter F4/F5: full slave leg echoes bid/rid; slave_out drives addr/id/len", "[stream][adapter][full]") {
    ch::ch_device<ProbeSlave> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.s0.bid, 6u);
    sim.set_input_value(io.s0.rid, 9u);
    sim.set_input_value(io.s0.rdata, 0xABCDu);
    sim.set_input_value(io.s0.arready, 1u);
    sim.tick(1);
    CHECK(val(sim, io.p_bid) == 6);       // Full 回显（LiteAdapter 恒 0 —— 勿抄错）
    CHECK(val(sim, io.p_rid) == 9);
    CHECK(val(sim, io.p_rdata) == 0xABCD);
    CHECK(val(sim, io.p_arready) == 1);
    // slave_out（build 后引擎输出 → slave 输入）
    CHECK(val(sim, io.s0.awaddr) == 0x1234);
    CHECK(val(sim, io.s0.awid) == 3);
    CHECK(val(sim, io.s0.arlen) == 2);
}
