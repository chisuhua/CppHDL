#pragma once
// include/ch-verif/ch_verif_stream.h —— ch-verif 边界流族（ADR-105）
//
// **单通道**传输角色 + **纯端口叶映射**面语义 traits + **并列**流族记分板。
//
// ⚠️ 三条纪律（ADR-105 · 契约详文 §10）：
//   ① **traits = 纯端口叶映射**：只把「面」映射为 payload / valid / ready 三叶；
//      traits 方法 **不持 `Simulator&`**、**不接收数值 payload**、**不返回硬件节点类型**
//      ⇒ 库内**无** payload 编解码（宿主编解码在测试侧）。
//   ② **库内核不读业务控制面**（如 mux 的 `select`）⇒ 控制面由测试侧纯值脚本给定。
//   ③ **期望与观测分通道**：期望由不持 `Simulator&` 的纯 C++ 函数算出；观测读 DUT 输出端口。
//
// 公开名：`StreamProducer` · `StreamConsumer` · `StreamScoreboard`
// （头名**刻意避开 `ch_stream` 子串** ⇒ 词法护栏不自撞）。
#include "ch-verif/ch_verif_mem_mapped.h"

#include "core/direction.h"
#include "core/io.h"
#include "core/traits.h"
#include "core/types.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace ch::ch_verif {

// ── 固定 token（V5：五个 token 两两互不包含 ⇒ 子串匹配互不污染）────────────
inline constexpr const char *kStreamTokenHold = "stream-hold";
inline constexpr const char *kStreamTokenXchan = "stream-xchan";
inline constexpr const char *kStreamTokenReorder = "stream-reorder";
inline constexpr const char *kStreamTokenCount = "stream-count";
inline constexpr const char *kStreamTokenValue = "stream-value";
inline constexpr const char *kStreamTokenUnexpected = "stream-unexpected";

// ── quiescence 窗口（ADR-105 D3 · 契约详文 §10 · 默认 K=4 拍无新握手）────────
inline constexpr unsigned kStreamQuiescenceDefault = 4;

/// quiescence 判定器（**纯值** ⇒ 不持 `Simulator&`）：
/// 连续 K 拍握手指标不变 ⇒ 窗口成立；窗口内出现新握手 ⇒ 窗口重置（笔数判定**延后**）。
/// K 可调（默认 `kStreamQuiescenceDefault`）。
class StreamQuiescence {
public:
    explicit StreamQuiescence(unsigned k = kStreamQuiescenceDefault)
        : k_(k == 0 ? 1u : k) {}

    /// 每拍调一次；`handshake_count` = 单调握手计数（新握手 ⇒ 值变化）。
    /// 返回本拍之后 quiescence 窗口是否成立。
    bool observe(std::size_t handshake_count) {
        if (handshake_count == last_) {
            ++quiet_;
        } else {
            quiet_ = 0;
            last_ = handshake_count;
        }
        return quiescent();
    }

    bool quiescent() const { return quiet_ >= k_; }
    unsigned k() const { return k_; }

private:
    unsigned k_;
    std::size_t last_ = 0;
    unsigned quiet_ = 0;
};

// ── 面 traits（纯端口叶映射）──────────────────────────────────────────
// **形状**：面类型 MUST 有 `payload` / `valid` / `ready` 三个成员（**引用**语义）。
// **方向**由**端口类型**决定（不是由面类型决定）⇒
//   · producer：payload / valid 是 **输入**端口（TB 驱动 · DUT 输入侧），
//               ready 是**输出**端口（DUT 驱动 · DUT 输出侧的反压指示）。
//   · consumer：payload / valid 是**输出**端口（DUT 驱动），
//               ready 是**输入**端口（TB 驱动 · 对 DUT 输出侧施加反压）。
// ⇒ **误绑方向**（拿 DUT 输出侧绑 producer 等）⇒ 编译期失败（固定 token）。
template <typename PayloadP, typename ValidP, typename ReadyP>
struct StreamFace {
    PayloadP &payload;
    ValidP &valid;
    ReadyP &ready;
};

namespace detail {

/// 端口方向探测（非端口类型 ⇒ `is_port=false`）
template <typename T> struct stream_port_dir {
    static constexpr bool is_port = false;
    static constexpr bool is_input = false;
};
template <typename T, typename Dir> struct stream_port_dir<ch::core::port<T, Dir>> {
    static constexpr bool is_port = true;
    static constexpr bool is_input = ch::core::is_input_v<Dir>;
};

/// 面形状探测（三个成员齐 ⇒ true）
template <typename T, typename = void> struct is_stream_face : std::false_type {};
template <typename T>
struct is_stream_face<T, std::void_t<decltype(std::declval<T &>().payload),
                                       decltype(std::declval<T &>().valid),
                                       decltype(std::declval<T &>().ready)>> : std::true_type {};

/// 面信息（形状不成立时，方向 / 位宽信息**占位为「通过」** ⇒ 只让**一条** static_assert 触发）
template <typename FaceT, bool ShapeOk> struct stream_face_info;

template <typename FaceT> struct stream_face_info<FaceT, true> {
    using payload_t = std::remove_cvref_t<decltype(std::declval<FaceT &>().payload)>;
    using valid_t = std::remove_cvref_t<decltype(std::declval<FaceT &>().valid)>;
    using ready_t = std::remove_cvref_t<decltype(std::declval<FaceT &>().ready)>;
    static constexpr bool payload_is_input = stream_port_dir<payload_t>::is_input;
    static constexpr bool valid_is_input = stream_port_dir<valid_t>::is_input;
    static constexpr bool ready_is_input = stream_port_dir<ready_t>::is_input;
    static constexpr unsigned payload_width = ch::core::ch_width_v<payload_t>;
    static constexpr unsigned valid_width = ch::core::ch_width_v<valid_t>;
    static constexpr unsigned ready_width = ch::core::ch_width_v<ready_t>;
    static constexpr bool all_ports = stream_port_dir<payload_t>::is_port &&
                                       stream_port_dir<valid_t>::is_port &&
                                       stream_port_dir<ready_t>::is_port;
};

template <typename FaceT> struct stream_face_info<FaceT, false> {
    static constexpr bool payload_is_input = true;
    static constexpr bool valid_is_input = true;
    static constexpr bool ready_is_input = true;
    static constexpr unsigned payload_width = 1;
    static constexpr unsigned valid_width = 1;
    static constexpr unsigned ready_width = 1;
    static constexpr bool all_ports = false;
};

}  // namespace detail

// ── 并列流族记分板（**不改**既有 MemMapped `Scoreboard`）─────────────────
//
// 记分板**携带通道句柄** ⇒ 可判别「观测源通道 ≠ 期望通道」（token `stream-xchan`）。
// 期望按通道各一条 FIFO ⇒ 出队序 == 入队序（**有序**）；**允许合法重复 payload**
// （判据不含「值互不相同」）。
class StreamScoreboard {
public:
    using channel_t = const void *;

    /// 登记一笔期望（**只在测试提交激励时**调用 ⇒ 期望值 = TB 纯 C++ 值）
    void expect(channel_t ch, std::uint64_t payload) {
        if (ch == nullptr) {
            throw protocol_error("ch-verif-stream-scoreboard: null channel | expect | "
                                "channel handle MUST NOT be null");
        }
        chan(ch).queue.push_back(payload);
    }

    /// 观测完成一笔（`expected_ch` = 期望所在通道 · `observed_src_ch` = 观测源通道）
    void on_complete(channel_t expected_ch, channel_t observed_src_ch, std::uint64_t value) {
        if (observed_src_ch != expected_ch) {
            throw protocol_error(std::string("ch-verif-stream-scoreboard: ") + kStreamTokenXchan +
                                " | on_complete | expected_channel != observed_source_channel");
        }
        auto it = chans_.find(expected_ch);
        if (it == chans_.end() || it->second.queue.empty()) {
            throw protocol_error(std::string("ch-verif-stream-scoreboard: ") +
                                kStreamTokenUnexpected +
                                " | on_complete | no expectation pending on this channel");
        }
        auto &q = it->second.queue;
        if (q.front() == value) {
            q.pop_front();  // 队首命中 ⇒ 按序交付
            return;
        }
        // 值与队首不同：若它出现在队中**更后面** ⇒ 乱序完成；否则值不匹配
        for (auto i = q.begin() + 1; i != q.end(); ++i) {
            if (*i == value) {
                throw protocol_error(std::string("ch-verif-stream-scoreboard: ") +
                                    kStreamTokenReorder +
                                    " | on_complete | value delivered out of FIFO order");
            }
        }
        throw protocol_error(std::string("ch-verif-stream-scoreboard: ") + kStreamTokenValue +
                            " | on_complete | delivered value matches no pending expectation");
    }

    /// 反压保持判据（**DUT 输出侧**：上拍 valid && !ready ⇒ 本拍 (valid, payload) MUST 不变）
    void check_hold(channel_t ch, bool prev_valid, bool prev_ready, std::uint64_t prev_payload,
                    bool cur_valid, std::uint64_t cur_payload, bool in_reset) {
        if (in_reset) {
            return;  // 复位期豁免（跨复位释放边界不得误报）
        }
        if (prev_valid && !prev_ready) {
            if (!cur_valid || cur_payload != prev_payload) {
                throw protocol_error(std::string("ch-verif-stream-scoreboard: ") + kStreamTokenHold +
                                    " | backpressure hold | payload/valid changed while ready was low");
            }
        }
        (void)ch;
    }

    /// 收尾判笔数（**drain + quiescence 窗口之后**调用 ⇒ 期望队 MUST 为空）
    void finalize() {
        std::size_t left = pending_total();
        if (left != 0) {
            throw protocol_error(std::string("ch-verif-stream-scoreboard: ") + kStreamTokenCount +
                                " | finalize | pending expectations = " + std::to_string(left));
        }
    }

    std::size_t pending(channel_t ch) const {
        auto it = chans_.find(ch);
        return (it == chans_.end()) ? 0 : it->second.queue.size();
    }

    std::size_t pending_total() const {
        std::size_t n = 0;
        for (const auto &kv : chans_) {
            n += kv.second.queue.size();
        }
        return n;
    }

private:
    struct Chan {
        std::deque<std::uint64_t> queue;
    };

    Chan &chan(channel_t ch) { return chans_[ch]; }

    std::map<channel_t, Chan> chans_;
};

// ── 生产者（面向 DUT **输入**侧：驱动 payload / valid · 采样 ready）──────
template <typename FaceT>
class StreamProducer : public MemMappedBfm {
    using info = detail::stream_face_info<FaceT, detail::is_stream_face<std::remove_cvref_t<FaceT>>::value>;

    // ① 面形状（成员齐）② 角色方向 ③ 叶位宽 —— **三条互斥**（形状不成立时后两条占位通过）
    static_assert(detail::is_stream_face<std::remove_cvref_t<FaceT>>::value,
                  "ch-verif-stream-face-shape");
    static_assert(!info::all_ports || (info::payload_is_input && info::valid_is_input &&
                                       !info::ready_is_input),
                  "ch-verif-stream-role-dir");
    static_assert(!info::all_ports || (info::payload_width <= 64 && info::valid_width == 1 &&
                                       info::ready_width == 1),
                  "ch-verif-stream-leaf-width");

public:
    using channel_t = const void *;

    explicit StreamProducer(ch::Simulator &sim, FaceT &face) : sim_(sim), face_(face) {
        try {
            bind_and_init();
        } catch (...) {
            release_binding();
            throw;
        }
    }

    ~StreamProducer() override { release_binding(); }

    StreamProducer(const StreamProducer &) = delete;
    StreamProducer &operator=(const StreamProducer &) = delete;

    /// 提交一笔（**非阻塞** ⇒ 排队；握手后自动出队）
    void submit(std::uint64_t payload) { queue_.push_back(payload); }

    std::size_t queued() const { return queue_.size(); }
    std::uint64_t accepted() const { return accepted_count_; }

    // ── BFM 相位 ────────────────────────────────────────────────────────
    void set_reset_state(bool active) override { in_reset_ = active; }

    void drive_phase() override {
        if (in_reset_) {
            // 复位期驱动值（ADR-105 §4.4 / R-1）：payload=0 · valid=0
            sim_.set_input_value(face_.payload, 0);
            sim_.set_input_value(face_.valid, 0);
            return;
        }
        if (accepted_) {
            // 上拍已握手 ⇒ 换下一笔（valid 保持到握手 ⇒ 不早撤）
            accepted_ = false;
            have_current_ = false;
        }
        if (!have_current_ && !queue_.empty()) {
            current_ = queue_.front();
            queue_.pop_front();
            have_current_ = true;
        }
        if (have_current_) {
            sim_.set_input_value(face_.payload, current_);
            sim_.set_input_value(face_.valid, 1);
        } else {
            sim_.set_input_value(face_.valid, 0);
        }
    }

    void sample_phase() override {
        const bool ready = (sim_.get_port_value(face_.ready) != 0);
        // L1-2 源端自检保持（**BFM 自检** ⇒ 不计入 DUT 功能证据）
        if (sb_ != nullptr) {
            sb_->check_hold(ch_, prev_valid_, prev_ready_, prev_payload_, have_current_, current_,
                            in_reset_);
        }
        prev_valid_ = have_current_;
        prev_ready_ = ready;
        prev_payload_ = current_;
        if (have_current_ && ready) {
            accepted_ = true;
            ++accepted_count_;
        }
    }

    void update_phase() override {}

    void notify_reset() override {
        // 复位清**在途**期望与握手游标；**测试侧尚未 submit 的 pending 不清**
        queue_.clear();
        have_current_ = false;
        accepted_ = false;
        prev_valid_ = false;
        prev_ready_ = false;
        prev_payload_ = 0;
    }

    bool idle() const override { return !have_current_ && queue_.empty(); }

    /// 绑定记分板 + 通道句柄（**可选** ⇒ 只做期望侧登记与保持自检）
    void attach_scoreboard(StreamScoreboard *sb, channel_t ch) {
        sb_ = sb;
        ch_ = ch;
    }

private:
    void bind_and_init() {
        bound_ids_.push_back(detail::require_bindable(sim_, face_.payload, "StreamProducer.payload"));
        bound_ids_.push_back(detail::require_bindable(sim_, face_.valid, "StreamProducer.valid"));
        // 空闲值（逐叶表定常量）：valid=0 · payload=0
        sim_.set_input_value(face_.payload, 0);
        sim_.set_input_value(face_.valid, 0);
    }

    void release_binding() { detail::unregister_bound(sim_, bound_ids_); }

    ch::Simulator &sim_;
    FaceT &face_;
    std::deque<std::uint64_t> queue_;
    std::vector<std::uint32_t> bound_ids_;
    StreamScoreboard *sb_ = nullptr;
    channel_t ch_ = nullptr;
    std::uint64_t current_ = 0;
    std::uint64_t accepted_count_ = 0;
    bool have_current_ = false;
    bool accepted_ = false;
    bool in_reset_ = false;
    bool prev_valid_ = false;
    bool prev_ready_ = false;
    std::uint64_t prev_payload_ = 0;
};

// ── 消费者（面向 DUT **输出**侧：采样 payload / valid · 驱动 ready）──────
template <typename FaceT>
class StreamConsumer : public MemMappedBfm {
    using info = detail::stream_face_info<FaceT, detail::is_stream_face<std::remove_cvref_t<FaceT>>::value>;

    static_assert(detail::is_stream_face<std::remove_cvref_t<FaceT>>::value,
                  "ch-verif-stream-face-shape");
    static_assert(!info::all_ports || (!info::payload_is_input && !info::valid_is_input &&
                                       info::ready_is_input),
                  "ch-verif-stream-role-dir");
    static_assert(!info::all_ports || (info::payload_width <= 64 && info::valid_width == 1 &&
                                       info::ready_width == 1),
                  "ch-verif-stream-leaf-width");

public:
    using channel_t = const void *;

    explicit StreamConsumer(ch::Simulator &sim, FaceT &face) : sim_(sim), face_(face) {
        try {
            bind_and_init();
        } catch (...) {
            release_binding();
            throw;
        }
    }

    ~StreamConsumer() override { release_binding(); }

    StreamConsumer(const StreamConsumer &) = delete;
    StreamConsumer &operator=(const StreamConsumer &) = delete;

    /// 反压脚本（**纯值回调**：(cycle) -> bool ⇒ 只返回 ready 位）
    /// ⚠️ MUST NOT 持 `Simulator&` · MUST NOT 改 `valid` ⇒ 结构上不可能碰 select / payload。
    void set_stall_script(std::function<bool(std::uint64_t)> stall) { stall_ = std::move(stall); }

    /// 观测到的 payload 序列（沿前握手时采样）
    const std::vector<std::uint64_t> &observed() const { return observed_; }

    std::uint64_t observed_count() const { return observed_count_; }

    // ── BFM 相位 ────────────────────────────────────────────────────────
    void set_reset_state(bool active) override { in_reset_ = active; }

    void drive_phase() override {
        if (in_reset_) {
            // 复位期驱动值（ADR-105 §4.4 / R-1）：ready=1（默认值 · 忽略反压脚本）
            ready_now_ = true;
            sim_.set_input_value(face_.ready, 1);
            return;
        }
        const bool ready = stall_ ? stall_(cycle_) : true;
        ready_now_ = ready;
        sim_.set_input_value(face_.ready, ready ? 1 : 0);
    }

    void sample_phase() override {
        const bool valid = (sim_.get_port_value(face_.valid) != 0);
        const std::uint64_t payload =
            static_cast<std::uint64_t>(sim_.get_port_value(face_.payload));
        // L1-1 DUT 输出反压保持（**DUT 行为证据**）
        if (sb_ != nullptr) {
            sb_->check_hold(ch_, prev_valid_, prev_ready_, prev_payload_, valid, payload, in_reset_);
        }
        prev_valid_ = valid;
        prev_ready_ = ready_now_;
        prev_payload_ = payload;
        if (valid && ready_now_) {
            observed_.push_back(payload);
            ++observed_count_;
            if (sb_ != nullptr) {
                sb_->on_complete(ch_, ch_, payload);
            }
        }
    }

    void update_phase() override { ++cycle_; }

    void notify_reset() override {
        // 复位清在途观测与握手游标（`StreamScoreboard` 持有的**期望队列**不做
        // 复位清：跨复位期望登记是合法场景 ⇒ 由测试侧显式管理）
        observed_.clear();
        observed_count_ = 0;
        prev_valid_ = false;
        prev_ready_ = false;
        prev_payload_ = 0;
    }

    /// 消费者无「在途事务」概念（`observed_` 是历史观测记录）⇒ 恒 idle
    bool idle() const override { return true; }

    /// 绑定记分板 + 通道句柄
    void attach_scoreboard(StreamScoreboard *sb, channel_t ch) {
        sb_ = sb;
        ch_ = ch;
    }

private:
    void bind_and_init() {
        // 绑定校验**只**校验本角色自己驱动的 `ch_in` 叶（consumer 只驱动 ready）
        bound_ids_.push_back(detail::require_bindable(sim_, face_.ready, "StreamConsumer.ready"));
        sim_.set_input_value(face_.ready, 1);  // 空闲值：ready = 1
    }

    void release_binding() { detail::unregister_bound(sim_, bound_ids_); }

    ch::Simulator &sim_;
    FaceT &face_;
    std::vector<std::uint32_t> bound_ids_;
    std::vector<std::uint64_t> observed_;
    std::function<bool(std::uint64_t)> stall_;
    StreamScoreboard *sb_ = nullptr;
    channel_t ch_ = nullptr;
    std::uint64_t observed_count_ = 0;
    std::uint64_t cycle_ = 0;
    bool ready_now_ = true;
    bool in_reset_ = false;
    bool prev_valid_ = false;
    bool prev_ready_ = false;
    std::uint64_t prev_payload_ = 0;
};

// ── drain + quiescence 收尾（ADR-105 D3 / §4.4 · R-5 / R-6）────────────────
//
// 推进 `MemMappedScheduler` 直到 `done()` 成立且 `progress()` 连续 `k_quiescence`
// 拍不变（无新握手）⇒ quiescence 窗口成立；窗口内 `progress()` 变化 ⇒ 窗口重置
// （笔数判定延后）。到 `max_cycles` 仍未静默 ⇒ 抛具名 `timeout_error`
// （沿用 ADR-104 D5；消息含 `what` 端口/通道名 + max_cycles）。
template <typename DoneFn, typename ProgressFn>
inline void run_until_quiescent(MemMappedScheduler &sched, DoneFn &&done, ProgressFn &&progress,
                                unsigned max_cycles, const char *what = "stream",
                                unsigned k_quiescence = kStreamQuiescenceDefault) {
    StreamQuiescence q(k_quiescence);
    for (unsigned i = 0; i < max_cycles; ++i) {
        if (done() && q.quiescent()) {
            return;
        }
        sched.step_once();
        q.observe(progress());
    }
    if (done() && q.quiescent()) {
        return;
    }
    throw timeout_error(std::string("ch-verif-timeout: ") + what +
                        " | expected=quiescence actual=timeout max_cycles=" +
                        std::to_string(max_cycles));
}

}  // namespace ch::ch_verif
