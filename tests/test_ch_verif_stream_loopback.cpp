// tests/test_ch_verif_stream_loopback.cpp
//
// ADR-105 边界流族 · **1:1 直通夹具**（L1 通道局部 + L2 拓扑匹配的第一类）
// + 流族记分板的**单元级**判别力自证（M3 跨通道 / M4 乱序 / M5 漏记 / M6 值篡改）。
//
// ⚠️ 期望全部**手推**（禁抄仿真输出）⇒ 两后端一致 **≠** 正确。
#include "catch_amalgamated.hpp"
#include "ch_verif_test_support.h"

#include "ch-verif/ch_verif_stream.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace ch;
using namespace ch::core;
using namespace ch::ch_verif;
using namespace ch_verif_test;

namespace {

/// 1:1 直通 DUT（组合）：payload / valid 直传 · ready 直连
class LoopbackDut : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> in_payload{"in_payload"};
         ch_in<ch_bool> in_valid{"in_valid"};
         ch_out<ch_bool> in_ready{"in_ready"};
         ch_out<ch_uint<8>> out_payload{"out_payload"};
         ch_out<ch_bool> out_valid{"out_valid"};
         ch_in<ch_bool> out_ready{"out_ready"};)

    LoopbackDut(ch::Component *parent = nullptr, const std::string &name = "loopback_dut")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        io().out_payload <<= io().in_payload;
        io().out_valid <<= io().in_valid;
        io().in_ready <<= io().out_ready;
    }
};

/// 生产者面（payload / valid = DUT 输入口 · ready = DUT 输出口）
struct InFace {
    ch_in<ch_uint<8>> &payload;
    ch_in<ch_bool> &valid;
    ch_out<ch_bool> &ready;
};

/// 消费者面（payload / valid = DUT 输出口 · ready = DUT 输入口）
struct OutFace {
    ch_out<ch_uint<8>> &payload;
    ch_out<ch_bool> &valid;
    ch_in<ch_bool> &ready;
};

inline InFace in_face_of(LoopbackDut &dut) {
    return InFace{dut.io().in_payload, dut.io().in_valid, dut.io().in_ready};
}

inline OutFace out_face_of(LoopbackDut &dut) {
    return OutFace{dut.io().out_payload, dut.io().out_valid, dut.io().out_ready};
}

/// 通道句柄（测试侧令牌对象 ⇒ 生命周期限于本 TEST_CASE）
struct ChannelToken {
    int id = 0;
};

/// 直通载荷序列（**手推**）
/// ⚠️ 声明在命名空间作用域（**不**在 `DUAL_BACKEND_TEST_PAIR` 的 lambda 体内）：
///    宏参数按**顶层逗号**切分 ⇒ lambda 体内的花括号初始化列表会切裂实参。
inline const std::vector<std::uint64_t> &loopback_payloads() {
    static const std::vector<std::uint64_t> kPayloads = {0x11, 0x22, 0x33};
    return kPayloads;
}

}  // namespace

DUAL_BACKEND_TEST_PAIR(
    LoopbackDut,
    "ch-verif stream: 1:1 loopback delivers in order and holds under backpressure",
    "[ch-verif][stream][loopback][dual]", [&]() {
        mark_verilator_ran();
        auto &io = dev.instance().io();

        ChannelToken chan;
        StreamScoreboard sb;

        InFace in_face = in_face_of(dev.instance());
        OutFace out_face = out_face_of(dev.instance());
        StreamProducer<InFace> prod(sim, in_face);
        StreamConsumer<OutFace> cons(sim, out_face);
        prod.attach_scoreboard(&sb, &chan);
        cons.attach_scoreboard(&sb, &chan);

        MemMappedScheduler sched(sim);
        sched.register_bfm(&prod);
        sched.register_bfm(&cons);

        // 反压脚本（**纯值回调**：只返回 ready 位 · 不持 sim · 不改 valid）
        // ⇒ 每 3 拍里拉低 1 拍（覆盖「stall 期 payload / valid 保持」）。
        unsigned cycle = 0;
        cons.set_stall_script([&cycle](std::uint64_t) -> bool { return (cycle++ % 3) != 0; });

        // ── 期望登记（**TB 纯 C++ 值** ⇒ 与 submit 同源）─────────────────
        const std::vector<std::uint64_t> &kPayloads = loopback_payloads();
        for (std::uint64_t p : kPayloads) {
            sb.expect(&chan, p);
            prod.submit(p);
        }

        // ── 推进到全部交付（drain + quiescence 窗口 · K 可调默认 4）───────
        run_until_quiescent(
            sched, [&]() { return cons.observed_count() == kPayloads.size(); },
            [&]() { return cons.observed_count(); }, /*max_cycles=*/200, "loopback:out");

        // @expect-source: hand-derived
        // @observe: out_payload / out_valid
        REQUIRE(cons.observed() == kPayloads);
        REQUIRE(prod.accepted() == kPayloads.size());
        REQUIRE(sb.pending_total() == 0u);
        sb.finalize();  // 期望队列空 ⇒ 笔数判据成立

        // ── 记分板单元级判别力（M3 / M4 / M5 / M6）──────────────────────
        ChannelToken chan_a;
        ChannelToken chan_b;

        StreamScoreboard sb_x;
        sb_x.expect(&chan_a, 0x11);
        REQUIRE_THROWS_WITH(
            sb_x.on_complete(&chan_a, &chan_b, 0x11),  // 观测源通道 ≠ 期望通道
            Catch::Matchers::ContainsSubstring(kStreamTokenXchan));

        StreamScoreboard sb_r;
        sb_r.expect(&chan_a, 0x11);
        sb_r.expect(&chan_a, 0x22);
        REQUIRE_THROWS_WITH(
            sb_r.on_complete(&chan_a, &chan_a, 0x22),  // 乱序完成（队首是 0x11）
            Catch::Matchers::ContainsSubstring(kStreamTokenReorder));

        StreamScoreboard sb_v;
        sb_v.expect(&chan_a, 0x11);
        REQUIRE_THROWS_WITH(
            sb_v.on_complete(&chan_a, &chan_a, 0x99),  // 值不匹配任何待交付期望
            Catch::Matchers::ContainsSubstring(kStreamTokenValue));

        StreamScoreboard sb_c;
        sb_c.expect(&chan_a, 0x11);
        sb_c.expect(&chan_a, 0x22);
        sb_c.on_complete(&chan_a, &chan_a, 0x11);  // 只交付了第 1 笔 ⇒ 第 2 笔漏记
        REQUIRE_THROWS_WITH(sb_c.finalize(), Catch::Matchers::ContainsSubstring(kStreamTokenCount));

        // 期望为空时收到握手 ⇒ unexpected（**先于** idle 判定）
        StreamScoreboard sb_u;
        REQUIRE_THROWS_WITH(
            sb_u.on_complete(&chan_a, &chan_a, 0x11),
            Catch::Matchers::ContainsSubstring(kStreamTokenUnexpected));

        // ── 复位期豁免：保持判据在复位期 MUST NOT 误报 ──────────────────
        StreamScoreboard sb_h;
        sb_h.check_hold(&chan_a, /*prev_valid=*/true, /*prev_ready=*/false, /*prev_payload=*/0x11,
                        /*cur_valid=*/false, /*cur_payload=*/0, /*in_reset=*/true);
        // 非复位期的保持违规 ⇒ 必红
        REQUIRE_THROWS_WITH(
            sb_h.check_hold(&chan_a, true, false, 0x11, false, 0, false),
            Catch::Matchers::ContainsSubstring(kStreamTokenHold));

        // ── R-2：复位释放后第一拍不误报保持违规（notify_reset 清 prev 游标）─────
        sb_h.check_hold(&chan_a, /*prev_valid=*/false, /*prev_ready=*/false, 0,
                        /*cur_valid=*/true, 0x22, /*in_reset=*/false);

        // ── R-6：quiescence K 拍窗口（连续 K 拍无新握手 ⇒ 成立；新握手 ⇒ 延后）──
        StreamQuiescence q(/*k=*/2);
        REQUIRE(q.k() == 2u);
        REQUIRE_FALSE(q.observe(0));
        REQUIRE(q.observe(0));
        REQUIRE_FALSE(q.observe(1));
        REQUIRE_FALSE(q.observe(1));
        REQUIRE(q.observe(1));
        REQUIRE(StreamQuiescence().k() == 4u);

        // ── R-5：max_cycles 到界 ⇒ 抛具名超时异常（消息含通道名）────────────
        std::string tmsg;
        try {
            run_until_quiescent(
                sched, []() { return false; }, [&]() { return cons.observed_count(); },
                /*max_cycles=*/3, "loopback:out");
        } catch (const timeout_error &e) {
            tmsg = e.what();
        }
        REQUIRE_THAT(tmsg, Catch::Matchers::ContainsSubstring("loopback:out"));
        REQUIRE_THAT(tmsg, Catch::Matchers::ContainsSubstring("max_cycles=3"));

        // ── R-1：复位期驱动值（producer payload=0·valid=0；consumer ready=1）──
        prod.set_reset_state(true);
        prod.submit(0x5Aull);
        prod.drive_phase();
        REQUIRE(pv(sim, io.in_payload) == 0u);
        REQUIRE(pv(sim, io.in_valid) == 0u);
        cons.set_stall_script([](std::uint64_t) { return false; });
        cons.set_reset_state(true);
        cons.drive_phase();
        REQUIRE(pv(sim, io.out_ready) == 1u);
        // 非复位期对照：producer 正常驱动该笔 · consumer 按 stall 脚本拉低 ready
        prod.set_reset_state(false);
        prod.drive_phase();
        REQUIRE(pv(sim, io.in_valid) == 1u);
        REQUIRE(pv(sim, io.in_payload) == 0x5Aull);
        cons.set_reset_state(false);
        cons.drive_phase();
        REQUIRE(pv(sim, io.out_ready) == 0u);

        // ── R-3：notify_reset 清在途（queue）与握手游标 ⇒ 复位后无残留期望 ──
        prod.notify_reset();
        REQUIRE(prod.queued() == 0u);
        REQUIRE(prod.idle());
        prod.submit(0x77ull);
        REQUIRE(prod.queued() == 1u);
        prod.notify_reset();
        REQUIRE(prod.queued() == 0u);
        REQUIRE(prod.idle());
    });
