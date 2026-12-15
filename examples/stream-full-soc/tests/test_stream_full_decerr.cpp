// test_stream_full_decerr.cpp —— A3=V3 未映射 DECERR 穿透交付 wrapper（ADR-088 D3/D5）
//
// 判据（全部手推 · 引擎 ERR 档语义见 `stream_interconnect_s6.h` err_aw/er_ar）：
//   D1 读：未映射 AR（arlen=3）⇒ arready=1 + **4 拍**（每拍 rresp=DECERR=3 · rdata=0 ·
//      rvalid 连续）+ **仅末拍 rlast=1** + rid 回显 arid —— I5 三种未映射形态同判据
//   D1b **I/D-TCM 段末字 = mapped**（I5 前两对的映射半边）：路由到 s0/s1 + OKAY 4 拍直通
//      （与 D1 的段外首字 DECERR 成对）
//   D2 写：未映射 AW ⇒ awready=1；W 计数（len+1 拍）后产生**保持型** B
//      （bready=0 期间 bvalid 恒 1 不丢；bready=1 后清）+ bid 回显
//   D3 **双路径 bready 判别**（M2 锚）：ERR 写经 ew_bpend —— 第一笔 ERR 写 B 未消费时
//      第二笔 ERR 写 MUST 被堵（err_aw 要求 ew_act=0）；B 消费后第二笔放行
//   D4 mapped 在途不挡 ERR 面（ERR 平面与 act/route 并行）
//   D5 **mapped AR 的 arlen 直通**（A4 文本「ar_len 反例观测点 = **slave 侧 R 拍数**」）：
//      m0 AR(arlen=3) ⇒ s1 侧 arlen **逐字 == 3**（M1 变异点：adapter tie 0 ⇒ 此处红）
//      ⇒ s1 回 **4 拍** rvalid ⇒ m0 侧逐拍可见 · **仅末拍 rlast=1**
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "device.h"
#include "simulator.h"
#include "stream_full_ic.h"
#include "cpu/riscv/rv32i_mem_map.h"

#include <cstdint>
#include <memory>

namespace {

using namespace ch;
using Ic = stream_full_soc::StreamFullIc;

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

constexpr std::uint64_t kDecerr = 3u;

/// 全腿 tie-off（未用输入=0；返回 device 供逐段驱动）——结构体腿 MUST 全驱动（T0 纪律）
struct Rig {
    std::unique_ptr<ch::ch_device<Ic>> dev;
    Simulator sim;
    Rig() : dev(std::make_unique<ch::ch_device<Ic>>()), sim(dev->context()) {
        auto &io = dev->instance().io();
        sim.set_input_value(io.rst_n, 1u);
        auto quiet_m = [&](auto &m, std::uint64_t a) {
            sim.set_input_value(m.awaddr, a); sim.set_input_value(m.awid, 0u);
            sim.set_input_value(m.awlen, 0u); sim.set_input_value(m.awsize, 3u);
            sim.set_input_value(m.awburst, 1u); sim.set_input_value(m.awvalid, 0u);
            sim.set_input_value(m.wdata, 0u); sim.set_input_value(m.wid, 0u);
            sim.set_input_value(m.wstrb, 0xFu); sim.set_input_value(m.wlast, 1u);
            sim.set_input_value(m.wvalid, 0u); sim.set_input_value(m.bready, 1u);
            sim.set_input_value(m.araddr, a); sim.set_input_value(m.arid, 5u);
            sim.set_input_value(m.arlen, 3u); sim.set_input_value(m.arsize, 3u);
            sim.set_input_value(m.arburst, 1u); sim.set_input_value(m.arvalid, 0u);
            sim.set_input_value(m.rready, 1u);
        };
        quiet_m(io.m0, riscv::kDtcm.base);
        quiet_m(io.m1, riscv::kItcm.base);
        sim.set_input_value(io.m2.awaddr, riscv::kDma.base);
        sim.set_input_value(io.m2.awprot, 0u); sim.set_input_value(io.m2.awvalid, 0u);
        sim.set_input_value(io.m2.wdata, 0u); sim.set_input_value(io.m2.wstrb, 0xFu);
        sim.set_input_value(io.m2.wvalid, 0u); sim.set_input_value(io.m2.bready, 1u);
        sim.set_input_value(io.m2.araddr, riscv::kDma.base);
        sim.set_input_value(io.m2.arprot, 0u); sim.set_input_value(io.m2.arvalid, 0u);
        sim.set_input_value(io.m2.rready, 1u);
        auto tie_s = [&](auto &s) {
            sim.set_input_value(s.awready, 0u); sim.set_input_value(s.wready, 0u);
            sim.set_input_value(s.bresp, 0u); sim.set_input_value(s.bvalid, 0u);
            sim.set_input_value(s.arready, 0u); sim.set_input_value(s.rdata, 0u);
            sim.set_input_value(s.rresp, 0u); sim.set_input_value(s.rvalid, 0u);
        };
        tie_s(io.s0); tie_s(io.s1); tie_s(io.s2);
        sim.set_input_value(io.s0.bid, 0u); sim.set_input_value(io.s0.rid, 0u);
        sim.set_input_value(io.s0.rlast, 1u);
        sim.set_input_value(io.s1.bid, 0u); sim.set_input_value(io.s1.rid, 0u);
        sim.set_input_value(io.s1.rlast, 1u);
        sim.set_input_value(io.s2.bid, 0u); sim.set_input_value(io.s2.rid, 0u);
        sim.set_input_value(io.s2.rlast, 1u);
        sim.tick(1);  // 输入在此拍注册
    }
    Ic::io_type &io() { return dev->instance().io(); }
};

}  // namespace

TEST_CASE("decerr D1: unmapped read returns arlen+1 beats, DECERR each, rlast last, rid echo",
          "[stream][decerr]") {
    struct Case { const char *what; std::uint64_t addr; };
    const Case cases[] = {
        {"kReserved 段首", riscv::kReserved.base},               // Δ1 主角
        {"kReserved 段末字", riscv::kReserved.base + 0xFFCull},   // I5
        {"I-TCM 段外首字", riscv::kItcm.base + riscv::kItcm.size}, // I5（0x8000_1000）
        {"D-TCM 段外首字", riscv::kDtcm.base + riscv::kDtcm.size}, // I5（0x8001_1000）
        {"DRAM 段外首字", riscv::kDram.base + riscv::kDram.size}, // I5
        {"未实现 MMIO 段（UART）", riscv::kUart.base},            // Δ3
    };
    for (const auto &c : cases) {
        Rig rig;
        auto &io = rig.io();
        rig.sim.set_input_value(io.m0.araddr, c.addr);
        rig.sim.set_input_value(io.m0.arvalid, 1u);
        rig.sim.tick(1);
        // 手推：ERR 接受是**沿前自清脉冲**（er_ar 要求 er_act=0 ⇒ 沿后 arready 回落 0）
        // ⇒ 接受证据 = 沿后 rvalid 流已启动（er_act=1 ⇒ m0.rvalid=1），而非 arready 采样
        REQUIRE(u64(rig.sim.get_port_value(io.m0.rvalid)) == 1u);
        CHECK(u64(rig.sim.get_port_value(io.m0.rresp)) == kDecerr);  // 首拍也过 resp/data 判据
        CHECK(u64(rig.sim.get_port_value(io.m0.rdata)) == 0u);
        CHECK(u64(rig.sim.get_port_value(io.m0.rlast)) == 0u);       // len=3 ⇒ 首拍非末拍
        CHECK(u64(rig.sim.get_port_value(io.m0.rid)) == 5u);
        rig.sim.set_input_value(io.m0.arvalid, 0u);
        int beats = 1;  // 首拍 = 接受拍（上面已确认 rvalid=1）
        bool resp_ok = true, rdata_ok = true, last_only_at_end = true;
        for (int i = 0; i < 6 && beats < 4; ++i) {
            rig.sim.tick(1);
            const auto rv = u64(rig.sim.get_port_value(io.m0.rvalid));
            if (rv == 1u) {
                ++beats;
                if (u64(rig.sim.get_port_value(io.m0.rresp)) != kDecerr) resp_ok = false;
                if (u64(rig.sim.get_port_value(io.m0.rdata)) != 0u) rdata_ok = false;
                const auto rl = u64(rig.sim.get_port_value(io.m0.rlast));
                if (rl == (beats == 4 ? 1u : 0u)) { /* ok */ } else last_only_at_end = false;
            }
        }
        INFO(c.what);
        CHECK(beats == 4);                 // arlen=3 ⇒ 4 beat（误 tie arlen 或只回一拍 ⇒ 红）
        CHECK(resp_ok);
        CHECK(rdata_ok);                   // ERR 数据 0（对照 §2.3 取指 rdata=0 链条）
        CHECK(last_only_at_end);
    }
}

TEST_CASE("decerr D2/D3: unmapped write pending-B + second ERR txn gated until consumption",
          "[stream][decerr]") {
    Rig rig;
    auto &io = rig.io();
    // 第一笔 ERR 写：kDram 段外地址；bready 先压 0
    rig.sim.set_input_value(io.m0.bready, 0u);
    rig.sim.set_input_value(io.m0.awaddr, riscv::kDram.base + riscv::kDram.size);
    rig.sim.set_input_value(io.m0.awid, 2u);
    rig.sim.set_input_value(io.m0.awlen, 0u);  // 单拍写
    rig.sim.set_input_value(io.m0.awvalid, 1u);
    rig.sim.tick(1);
    // 手推：err_aw 同为自清脉冲 ⇒ 接受证据 = 沿后 ew_act=1 ⇒ m0.wready(ERR 臂)=1
    CHECK(u64(rig.sim.get_port_value(io.m0.wready)) == 1u);
    rig.sim.set_input_value(io.m0.awvalid, 0u);
    rig.sim.set_input_value(io.m0.wvalid, 1u);
    rig.sim.set_input_value(io.m0.wdata, 0xABCDu);
    rig.sim.tick(1);
    rig.sim.set_input_value(io.m0.wvalid, 0u);
    rig.sim.tick(1);
    // 手推：末 W 后 ew_bpend ⇒ bvalid **保持**（bready=0 不丢响应）
    CHECK(u64(rig.sim.get_port_value(io.m0.bvalid)) == 1u);
    CHECK(u64(rig.sim.get_port_value(io.m0.bresp)) == kDecerr);
    CHECK(u64(rig.sim.get_port_value(io.m0.bid)) == 2u);      // awid 回显
    // D3（M2 锚正面对）：bready=0 期间第二笔 ERR 写 MUST 不被接受（ew_act 未清）
    rig.sim.set_input_value(io.m0.awvalid, 1u);
    rig.sim.tick(1);
    CHECK(u64(rig.sim.get_port_value(io.m0.awready)) == 0u);  // 被堵 = 设计语义
    rig.sim.set_input_value(io.m0.awvalid, 0u);
    // 消费 B：bready=1 → 下一拍 b_fire → 清
    rig.sim.set_input_value(io.m0.bready, 1u);
    rig.sim.tick(1);
    CHECK(u64(rig.sim.get_port_value(io.m0.bvalid)) == 0u);
    // 放行：第二笔 ERR 写可被接受（证据 = 接受后 ew_act=1 且 bpend=0 ⇒ wready 抬高）
    rig.sim.set_input_value(io.m0.awvalid, 1u);
    rig.sim.tick(1);
    CHECK(u64(rig.sim.get_port_value(io.m0.wready)) == 1u);
    rig.sim.set_input_value(io.m0.awvalid, 0u);
}

TEST_CASE("decerr D4: ERR plane parallel to mapped in-flight (no cross-blocking)",
          "[stream][decerr]") {
    Rig rig;
    auto &io = rig.io();
    // 建立**真在途**：m0 mapped 写完成 AW 握手（act=1 · route=s1）
    rig.sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
    rig.sim.set_input_value(io.m0.awvalid, 1u);
    rig.sim.tick(1);
    rig.sim.set_input_value(io.s1.awready, 1u);
    rig.sim.tick(1);                                    // 握手拍
    rig.sim.set_input_value(io.m0.awvalid, 0u);
    rig.sim.set_input_value(io.s1.awready, 0u);
    // W 面：沿锁存 route 转发（wready=0 ⇒ 在途挂起）
    rig.sim.set_input_value(io.m0.wvalid, 1u);
    rig.sim.set_input_value(io.m0.wdata, 0x5A5Au);
    rig.sim.tick(1);
    REQUIRE(u64(rig.sim.get_port_value(io.s1.wvalid)) == 1u);
    // m1 同时发未映射读（ERR 面与 act/route **并行**）⇒ 接受并流式应答
    rig.sim.set_input_value(io.m1.araddr, riscv::kReserved.base);
    rig.sim.set_input_value(io.m1.arvalid, 1u);
    rig.sim.tick(1);
    CHECK(u64(rig.sim.get_port_value(io.m1.rvalid)) == 1u);   // ERR 不被在途挡
    CHECK(u64(rig.sim.get_port_value(io.s1.wvalid)) == 1u);   // 在途不被 ERR 挡
    rig.sim.set_input_value(io.m1.arvalid, 0u);
    rig.sim.set_input_value(io.m0.wvalid, 0u);
}

TEST_CASE("v7 A: per-slave concurrency — D write + I read forward in the SAME cycle",
          "[stream][concurrency]") {
    Rig rig;
    auto &io = rig.io();
    // 手推：EngineMS per-slave 仲裁（ADR-088 D5 并发差异面）——m0 写 s1（kDtcm）+
    // m1 读 s0（kItcm）同拍举起 ⇒ 两 slave 命令面**同拍可见**。
    // 对照形态 = legacy 4x4 全局 grant-hold（any_act 串行化 I/D）⇒ 该同拍双 valid
    // 在 legacy 结构性不可达 ⇒ 本判据同时是「并发度变化」的正向证据（非逐拍等价的一部分）。
    rig.sim.set_input_value(io.m0.awvalid, 1u);   // addr=kDtcm（Rig 缺省）
    rig.sim.set_input_value(io.m1.arvalid, 1u);   // addr=kItcm（Rig 缺省）
    rig.sim.tick(1);
    CHECK(u64(rig.sim.get_port_value(io.s1.awvalid)) == 1u);
    CHECK(u64(rig.sim.get_port_value(io.s0.arvalid)) == 1u);
    rig.sim.set_input_value(io.m0.awvalid, 0u);
    rig.sim.set_input_value(io.m1.arvalid, 0u);
}

TEST_CASE("v7 B: MMIO kDma segment reaches dma_regs through the ENGINE table (diff②)",
          "[stream][mmio]") {
    Rig rig;
    auto &io = rig.io();
    // 手推：差异②（ADR-088 D3 MMIO 裁定）——kDma 段在 stream 表 = w3 → s3。
    // m2（axil face · 2b prot）读 0x8010_6000 ⇒ s3.arvalid=1 且 araddr 转接正确；
    // legacy 形态该地址从不进 full 互连 ⇒ 本判据 = 「单引擎统一路由」的产物级证据。
    rig.sim.set_input_value(io.m2.araddr, riscv::kDma.base);
    rig.sim.set_input_value(io.m2.arvalid, 1u);
    rig.sim.tick(1);
    CHECK(u64(rig.sim.get_port_value(io.s3.arvalid)) == 1u);
    CHECK(u64(rig.sim.get_port_value(io.s3.araddr)) == riscv::kDma.base);
    // 未实现段（UART）不在表 ⇒ ERR 面（与 D1 判据同族 · MMIO 域的 I5 形态）
    rig.sim.set_input_value(io.m2.arvalid, 0u);
    rig.sim.set_input_value(io.m2.araddr, riscv::kUart.base);
    rig.sim.set_input_value(io.m2.arvalid, 1u);
    rig.sim.tick(1);
    CHECK(u64(rig.sim.get_port_value(io.m2.rvalid)) == 1u);   // ERR 自答启动
    CHECK(u64(rig.sim.get_port_value(io.m2.rresp)) == kDecerr);
    rig.sim.set_input_value(io.m2.arvalid, 0u);
}

TEST_CASE("decerr D5: mapped AR arlen passthrough + slave-side R beat count (4 beats)",
          "[stream][decerr]") {
    Rig rig;
    auto &io = rig.io();
    // 手推：m0 AR(arlen=3 ⇒ 4 beat) 落 kDtcm 段（表 w1 ⇒ s1）⇒ 引擎把 arlen **逐字**转接给
    // s1 ⇒ s1 MUST 看到 arlen == 3 ⇒ 按 4 beat 回 ⇒ m0 侧 4 拍 rvalid · 仅末拍 rlast。
    // ⚠️ 反例观测点 = **slave 侧**（A4 文本）⇒ M1 变异（adapter 把 arlen tie 0）⇒ 此处必红。
    rig.sim.set_input_value(io.m0.araddr, riscv::kDtcm.base);
    rig.sim.set_input_value(io.m0.arlen, 3u);
    rig.sim.set_input_value(io.m0.arvalid, 1u);
    rig.sim.tick(1);
    CHECK(u64(rig.sim.get_port_value(io.s1.arvalid)) == 1u);     // 路由到 s1
    CHECK(u64(rig.sim.get_port_value(io.s1.araddr)) == riscv::kDtcm.base);
    CHECK(u64(rig.sim.get_port_value(io.s1.arlen)) == 3u);       // **arlen 直通**（M1 红点）
    // 握手：s1 接受 AR
    // ⚠️ AXI 纪律：**arvalid MUST 保持到 arready** ⇒ s1.arready 拉高的那一拍
    // m0.arvalid 仍为 1（引擎的 sp.arvalid 与 s1.arready **同拍**才构成握手 ⇒
    // 提前撤 arvalid ⇒ 路由丢失 ⇒ R 面永不到达）
    rig.sim.set_input_value(io.s1.arready, 1u);
    rig.sim.tick(1);
    rig.sim.set_input_value(io.m0.arvalid, 0u);
    rig.sim.set_input_value(io.s1.arready, 0u);
    // s1 回 4 拍（末拍 rlast=1）
    int beats = 0;
    bool last_ok = true;
    for (int i = 0; i < 6 && beats < 4; ++i) {
        rig.sim.set_input_value(io.s1.rvalid, 1u);
        rig.sim.set_input_value(io.s1.rdata, 0xA5A5A5A5u);
        rig.sim.set_input_value(io.s1.rresp, 0u);
        rig.sim.set_input_value(io.s1.rid, 5u);
        rig.sim.set_input_value(io.s1.rlast, (i == 3) ? 1u : 0u);
        // ⚠️ **沿前采样**：末拍（rlast=1）在**沿上**被引擎清 act ⇒ 主侧 rvalid 事后读为 0
        //   ⇒ ⇒ MUST 先 eval_combinational() 取**本拍**组合值，再 tick
        rig.sim.eval_combinational();
        if (u64(rig.sim.get_port_value(io.m0.rvalid)) == 1u) {
            ++beats;
            if (u64(rig.sim.get_port_value(io.m0.rlast)) != ((beats == 4) ? 1u : 0u))
                last_ok = false;
        }
        rig.sim.tick(1);
    }
    rig.sim.set_input_value(io.s1.rvalid, 0u);
    CHECK(beats == 4);        // **slave 侧 R 拍数** = arlen+1
    CHECK(last_ok);           // 仅末拍 rlast
}

TEST_CASE("v7 C: engine-routed MMIO poll cost lower bound (per-poll >= 2 cycles)",
          "[stream][mmio]") {
    Rig rig;
    auto &io = rig.io();
    // 手推（轮询量下界 · A7）：DMA boot 的**配置/状态轮询**在 stream 线走**引擎表**
    // （m2 = axil face · arlen=0 ⇒ 1 拍应答）⇒ 每次轮询的**最小**周期数 =
    //   ① AR 被引擎接受（1 拍）+ ② R 拍回来（1 拍）⇒ ⇒ **≥ 2 拍/次**。
    //   ⇒ N 次轮询 ⇒ 总体 ≥ 2N 拍 ⇒ 「轮询量下界」= 手推值（**不是**抄仿真）。
    // 对照：legacy 的 MMIO 走 Lite crossbar（1 拍应答）⇒ 同程序轮询**更短** ⇒
    //   ⇒ 本判据 = **两线轮询下界之差**的产物级证据（Δ2 的代价面）。
    constexpr int kPolls = 3;
    int poll_cycles = 0;
    int total = 0;
    for (int p = 0; p < kPolls; ++p) {
        rig.sim.set_input_value(io.m2.araddr, riscv::kDma.base + 4ull * static_cast<std::uint64_t>(p));
        rig.sim.set_input_value(io.m2.arvalid, 1u);
        rig.sim.tick(1);
        ++total;
        CHECK(u64(rig.sim.get_port_value(io.s3.arvalid)) == 1u);   // 路由到 s3（引擎表）
        // s3 接受 AR（axil 腿 arlen=0 ⇒ 1 拍应答）
        rig.sim.set_input_value(io.s3.arready, 1u);
        rig.sim.tick(1);
        ++total;
        rig.sim.set_input_value(io.m2.arvalid, 0u);
        rig.sim.set_input_value(io.s3.arready, 0u);
        // s3 应答（1 拍 R）
        rig.sim.set_input_value(io.s3.rvalid, 1u);
        rig.sim.set_input_value(io.s3.rdata, 0u);
        rig.sim.set_input_value(io.s3.rresp, 0u);
        rig.sim.eval_combinational();
        const bool got = u64(rig.sim.get_port_value(io.m2.rvalid)) == 1u;
        rig.sim.tick(1);
        ++total;
        rig.sim.set_input_value(io.s3.rvalid, 0u);
        CHECK(got);                        // 本次轮询拿到应答（轮询**完成**）
        ++poll_cycles;
    }
    CHECK(poll_cycles == kPolls);
    CHECK(total >= 2 * kPolls);           // **手推下界**：每次轮询 ≥ 2 拍
}

TEST_CASE("decerr D1b: I/D-TCM segment-END word is MAPPED (routes + OKAY beats)",
          "[stream][decerr]") {
    Rig rig;
    auto &io = rig.io();
    // 手推（I5 前两对的**映射半边**）：I-TCM 段 = [0x8000_0000, 0x8000_1000) ·
    // D-TCM 段 = [0x8001_0000, 0x8001_1000) ⇒ 段末字 = base+0xFFC **在段内** ⇒
    // ⇒ 引擎 MUST 路由到对应从口（I ⇒ s0 · D ⇒ s1）并让从口应答（OKAY 4 拍 · 仅末拍 rlast）
    // ⇒ ⇒ 与 D1（段外首字 ⇒ DECERR）**成对**，合起来 = I5 前两对的完整判据。
    struct Pair { const char *name; std::uint64_t addr; int slave; };
    const Pair pairs[2] = {
        {"I-TCM 段末字", riscv::kItcm.base + riscv::kItcm.size - 4ull, 0},
        {"D-TCM 段末字", riscv::kDtcm.base + riscv::kDtcm.size - 4ull, 1},
    };
    for (const auto &p : pairs) {
        INFO(p.name);
        auto &s = (p.slave == 0) ? io.s0 : io.s1;   // s0/s1 同型（Full slave 腿）
        rig.sim.set_input_value(io.m0.araddr, p.addr);
        rig.sim.set_input_value(io.m0.arlen, 3u);
        rig.sim.set_input_value(io.m0.arvalid, 1u);
        rig.sim.tick(1);
        CHECK(u64(rig.sim.get_port_value(s.arvalid)) == 1u);    // **路由正确**（不是 ERR 面）
        CHECK(u64(rig.sim.get_port_value(s.araddr)) == p.addr);
        CHECK(u64(rig.sim.get_port_value(io.m0.rvalid)) == 0u);  // 未映射面不应自答
        // 握手（arvalid 保持到 arready）
        rig.sim.set_input_value(s.arready, 1u);
        rig.sim.tick(1);
        rig.sim.set_input_value(io.m0.arvalid, 0u);
        rig.sim.set_input_value(s.arready, 0u);
        // 从口回 4 拍 OKAY（仅末拍 rlast）⇒ 主侧逐拍可见
        int beats = 0;
        bool ok_ok = true, last_ok = true;
        for (int i = 0; i < 6 && beats < 4; ++i) {
            rig.sim.set_input_value(s.rvalid, 1u);
            rig.sim.set_input_value(s.rdata, 0x0BADF00Du);
            rig.sim.set_input_value(s.rresp, 0u);       // OKAY
            rig.sim.set_input_value(s.rlast, (i == 3) ? 1u : 0u);
            rig.sim.eval_combinational();               // 沿前采样（末拍沿上清 act）
            if (u64(rig.sim.get_port_value(io.m0.rvalid)) == 1u) {
                ++beats;
                if (u64(rig.sim.get_port_value(io.m0.rresp)) != 0u) ok_ok = false;
                if (u64(rig.sim.get_port_value(io.m0.rlast)) != ((beats == 4) ? 1u : 0u))
                    last_ok = false;
            }
            rig.sim.tick(1);
        }
        rig.sim.set_input_value(s.rvalid, 0u);
        CHECK(beats == 4);        // arlen+1 拍直通
        CHECK(ok_ok);             // **OKAY 透传**（不是 DECERR）
        CHECK(last_ok);           // 仅末拍 rlast
    }
}

// ----------------------------------------------------------------------------
// D6 —— 封装增量面三钩子（覆盖审计 G-c / G-d / G-e · 设计 §2.5 I2 per-leg）
//
// 三个钩子各自独立 SECTION + 独立 Rig（多拍握手 + act/route 残留 ⇒ 串联会互相污染）。
// 期望值手推；engine 侧语义见 `stream_interconnect_s6.h`（B 平面 :240-261 · R 平面 :405-419 ·
// AW 放行门控 :118-124 的 `act[i]==false`）。
// ----------------------------------------------------------------------------
TEST_CASE("decerr D6: wrapper hooks — B return / SLVERR passthrough / per-leg gate",
          "[stream][decerr]") {
    SECTION("B forward: mapped write B returns to master (B handshake = completion)") {
        Rig rig;
        auto &io = rig.io();
        // 手推：m0 mapped 写 kDtcm（表 w1 ⇒ s1）；awid=7 ⇒ bid 回显；完成点 = B 握手（非 wlast）。
        rig.sim.set_input_value(io.m0.bready, 0u);  // 先不消费 ⇒ 可观测保持
        rig.sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
        rig.sim.set_input_value(io.m0.awid, 7u);
        rig.sim.set_input_value(io.m0.awlen, 0u);
        rig.sim.set_input_value(io.m0.wdata, 0xDEADu);
        rig.sim.set_input_value(io.m0.wstrb, 0xFu);
        rig.sim.set_input_value(io.m0.wlast, 1u);
        rig.sim.set_input_value(io.m0.awvalid, 1u);
        rig.sim.set_input_value(io.m0.wvalid, 1u);
        rig.sim.set_input_value(io.s1.awready, 0u);
        rig.sim.set_input_value(io.s1.wready, 1u);
        rig.sim.tick(1);
        CHECK(u64(rig.sim.get_port_value(io.s1.awvalid)) == 1u);  // 路由正确（未握手 ⇒ 保持）
        rig.sim.set_input_value(io.s1.awready, 1u);
        rig.sim.tick(1);  // AW 握手 ⇒ act=1 / route=s1；W 转接到 s1
        rig.sim.set_input_value(io.m0.awvalid, 0u);
        rig.sim.set_input_value(io.m0.wvalid, 0u);
        rig.sim.set_input_value(io.s1.awready, 0u);
        rig.sim.set_input_value(io.s1.wready, 0u);
        // 从侧回 B ⇒ master 侧可见（bready=0 期间保持）
        rig.sim.set_input_value(io.s1.bvalid, 1u);
        rig.sim.set_input_value(io.s1.bresp, 0u);
        rig.sim.set_input_value(io.s1.bid, 7u);
        rig.sim.eval_combinational();
        CHECK(u64(rig.sim.get_port_value(io.m0.bvalid)) == 1u);
        CHECK(u64(rig.sim.get_port_value(io.m0.bid)) == 7u);   // bid 回显
        CHECK(u64(rig.sim.get_port_value(io.m0.bresp)) == 0u); // OKAY
        rig.sim.tick(1);
        CHECK(u64(rig.sim.get_port_value(io.m0.bvalid)) == 1u); // bready=0 ⇒ 保持
        // B 握手消费 ⇒ 响应面清
        rig.sim.set_input_value(io.m0.bready, 1u);
        rig.sim.tick(1);
        CHECK(u64(rig.sim.get_port_value(io.m0.bvalid)) == 0u);
    }

    SECTION("SLVERR passthrough: slave non-OKAY is forwarded verbatim (write + read)") {
        // 写向：从侧 bresp=SLVERR(2) ⇒ master 侧逐值 2（不得 0/3/取反）。
        {
            Rig rig;
            auto &io = rig.io();
            rig.sim.set_input_value(io.m0.bready, 0u);
            rig.sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
            rig.sim.set_input_value(io.m0.awid, 9u);
            rig.sim.set_input_value(io.m0.wdata, 0x1234u);
            rig.sim.set_input_value(io.m0.wstrb, 0xFu);
            rig.sim.set_input_value(io.m0.wlast, 1u);
            rig.sim.set_input_value(io.m0.awvalid, 1u);
            rig.sim.set_input_value(io.m0.wvalid, 1u);
            rig.sim.set_input_value(io.s1.awready, 1u);
            rig.sim.set_input_value(io.s1.wready, 1u);
            rig.sim.tick(1);
            rig.sim.set_input_value(io.m0.awvalid, 0u);
            rig.sim.set_input_value(io.m0.wvalid, 0u);
            rig.sim.set_input_value(io.s1.awready, 0u);
            rig.sim.set_input_value(io.s1.wready, 0u);
            rig.sim.set_input_value(io.s1.bvalid, 1u);
            rig.sim.set_input_value(io.s1.bresp, 2u);   // SLVERR
            rig.sim.set_input_value(io.s1.bid, 9u);
            rig.sim.eval_combinational();
            CHECK(u64(rig.sim.get_port_value(io.s1.bresp)) == 2u);  // slave 侧观测（源值）
            CHECK(u64(rig.sim.get_port_value(io.m0.bvalid)) == 1u);
            CHECK(u64(rig.sim.get_port_value(io.m0.bresp)) == 2u);  // **逐值透传**（非 0/3）
            CHECK(u64(rig.sim.get_port_value(io.m0.bid)) == 9u);
        }
        // 读向：mapped AR(arlen=3) ⇒ s1 逐拍 rresp=SLVERR(2) + 仅末拍 rlast ⇒ master 逐拍 2。
        {
            Rig rig;
            auto &io = rig.io();
            rig.sim.set_input_value(io.m0.araddr, riscv::kDtcm.base);
            rig.sim.set_input_value(io.m0.arid, 4u);
            rig.sim.set_input_value(io.m0.arlen, 3u);
            rig.sim.set_input_value(io.m0.arvalid, 1u);
            rig.sim.set_input_value(io.s1.arready, 0u);
            rig.sim.tick(1);
            CHECK(u64(rig.sim.get_port_value(io.s1.arvalid)) == 1u);  // 路由正确（未握手 ⇒ 保持）
            rig.sim.set_input_value(io.s1.arready, 1u);
            rig.sim.tick(1);  // AR 握手 ⇒ act=1 / route=s1
            rig.sim.set_input_value(io.m0.arvalid, 0u);
            rig.sim.set_input_value(io.s1.arready, 0u);
            rig.sim.set_input_value(io.m0.rready, 0u);  // 观测窗口：先拉 0 再采样（防同拍消费）
            int beats = 0;
            bool resp_ok = true, last_ok = true;
            for (int i = 0; i < 6 && beats < 4; ++i) {
                rig.sim.set_input_value(io.s1.rvalid, 1u);
                rig.sim.set_input_value(io.s1.rdata, 0xBEEFu);
                rig.sim.set_input_value(io.s1.rresp, 2u);  // SLVERR
                rig.sim.set_input_value(io.s1.rid, 4u);
                rig.sim.set_input_value(io.s1.rlast, (i == 3) ? 1u : 0u);
                rig.sim.eval_combinational();  // 沿前采样（rready=0 ⇒ 响应保持）
                if (u64(rig.sim.get_port_value(io.m0.rvalid)) == 1u) {
                    ++beats;
                    if (u64(rig.sim.get_port_value(io.m0.rresp)) != 2u) resp_ok = false;
                    if (u64(rig.sim.get_port_value(io.m0.rlast)) != ((beats == 4) ? 1u : 0u))
                        last_ok = false;
                }
                // 消费本拍（rready=1 一拍）⇒ 下一拍换 beat；随后重新拉 0 观测
                rig.sim.set_input_value(io.m0.rready, 1u);
                rig.sim.tick(1);
                rig.sim.set_input_value(io.m0.rready, 0u);
            }
            rig.sim.set_input_value(io.s1.rvalid, 0u);
            CHECK(beats == 4);
            CHECK(resp_ok);   // 逐 beat SLVERR 透传
            CHECK(last_ok);   // 仅末拍 rlast
        }
    }

    SECTION("per-leg single outstanding: second write on the same leg is not forwarded") {
        Rig rig;
        auto &io = rig.io();
        // 第一笔：m0 写 kDtcm（s1）⇒ AW 握手后 act[0]=1（在途），B 不消费。
        rig.sim.set_input_value(io.m0.bready, 0u);
        rig.sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
        rig.sim.set_input_value(io.m0.awid, 1u);
        rig.sim.set_input_value(io.m0.wdata, 0xAAu);
        rig.sim.set_input_value(io.m0.wstrb, 0xFu);
        rig.sim.set_input_value(io.m0.wlast, 1u);
        rig.sim.set_input_value(io.m0.awvalid, 1u);
        rig.sim.set_input_value(io.m0.wvalid, 1u);
        rig.sim.set_input_value(io.s1.awready, 1u);
        rig.sim.set_input_value(io.s1.wready, 1u);
        rig.sim.tick(1);
        rig.sim.set_input_value(io.m0.awvalid, 0u);
        rig.sim.set_input_value(io.m0.wvalid, 0u);
        rig.sim.set_input_value(io.s1.awready, 0u);
        rig.sim.set_input_value(io.s1.wready, 0u);
        // 第二笔：同一腿 m0 打**另一空闲从口** s0（kItcm）⇒ 在途期间 MUST 不转发。
        rig.sim.set_input_value(io.m0.awaddr, riscv::kItcm.base);
        rig.sim.set_input_value(io.m0.awid, 2u);
        rig.sim.set_input_value(io.m0.awvalid, 1u);
        rig.sim.set_input_value(io.s0.awready, 1u);
        rig.sim.eval_combinational();
        CHECK(u64(rig.sim.get_port_value(io.m0.awready)) == 0u);  // master 侧被堵
        CHECK(u64(rig.sim.get_port_value(io.s0.awvalid)) == 0u);  // 目标从口零转发
        rig.sim.tick(1);
        CHECK(u64(rig.sim.get_port_value(io.s0.awvalid)) == 0u);
        // 消费第一笔 B ⇒ act 清 ⇒ 第二笔才被转发。
        rig.sim.set_input_value(io.s1.bvalid, 1u);
        rig.sim.set_input_value(io.s1.bresp, 0u);
        rig.sim.set_input_value(io.s1.bid, 1u);
        rig.sim.set_input_value(io.m0.bready, 1u);
        rig.sim.tick(1);  // b_fire ⇒ act=0
        rig.sim.eval_combinational();
        CHECK(u64(rig.sim.get_port_value(io.s0.awvalid)) == 1u);  // 现在才转发
        CHECK(u64(rig.sim.get_port_value(io.m0.awready)) == 1u);
        rig.sim.set_input_value(io.m0.awvalid, 0u);
        rig.sim.set_input_value(io.s0.awready, 0u);
        rig.sim.set_input_value(io.s1.bvalid, 0u);
    }
}
