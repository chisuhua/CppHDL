// include/ch-verif/ch_verif_mem_mapped.h
//
// canonical MemMapped 家族的**测试侧**激励设施（ADR-104 · Accepted 2026-12-30）。
//
// ── 两个角色（canonical 端口束按「对端视角」命名 ⇒ 角色名与端口束名正好对调）──
//   `MemMappedDriver`    绑 `MemMappedMasterPorts` 面 ⇒ 扮演**总线主端**
//                        （驱动 20 个 `ch_in` / 消费 13 个 `ch_out`）
//   `MemMappedResponder` 绑 `MemMappedSlavePorts` 面 ⇒ 扮演**总线从端**
//                        （驱动 13 个 `ch_in` / 消费 20 个 `ch_out`）
//
// ── 一拍微步（契约详文 §1 · ADR-104 §2.5 D5）──────────────────────────────
//   ① `drive_phase()`  各 BFM 写本拍要驱动的 `ch_in`
//   ② `eval_combinational()`  **仅调度器**
//   ③ `sample_phase()` 各 BFM 采样**沿前**的 valid/ready/payload
//   ④ `tick()`                 **仅调度器**
//   ⑤ `update_phase()` 各 BFM 用**沿前快照**更新状态
//   ⇒ **任何 BFM 方法都不得调用 `sim.tick()`**。
//
// ── 依赖白名单（护栏 C1 · scripts/verify_ch_verif_no_forbidden_dep.sh）──
//   只依赖 `interconnect/canonical/**` · `core/**` · `utils/**` · `simulator.h`
//   · `ch-verif/**`；**系统 / 标准库头 `#include <...>` 豁免**。
//   ⇒ 本库**不产生硬件节点**（无 `__io(` / `ch_reg<` / `ch_mem<` / `ch_module<`）。
#pragma once

#include "interconnect/canonical/mem_mapped.h"
#include "simulator.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace ch::ch_verif {

// ── 异常类型（ADR-104 §2.5 D5 · design.md §2.5）────────────────────────────
// ⚠️ 消息构造的局部变量**勿命名 `msg`**（`CHERROR` 宏同名变量陷阱 · 根 AGENTS.md）。

/// 协议违例基类（`last` 位置 / `id` 回显 / 总拍数 / `resp` 不符 …）
struct MemMappedError : std::runtime_error {
    using std::runtime_error::runtime_error;
};
/// 协议违例：`last` 位置错 / 总拍数 ≠ `len+1` / `id` 回显不符 / 逐拍 `resp` 不符
struct protocol_error : MemMappedError { using MemMappedError::MemMappedError; };
/// 超过 `max_cycles` 上界仍未完成
struct timeout_error : MemMappedError { using MemMappedError::MemMappedError; };
/// 复位中止了在途事务
struct reset_abort_error : MemMappedError { using MemMappedError::MemMappedError; };
/// 绑定校验失败（内部驱动口 / node id 不存在 / 同一叶被重复绑定）
struct binding_error : std::logic_error { using std::logic_error::logic_error; };

// ── 位宽静态边界（ADR-104 §2.2 D2 · V1）────────────────────────────────────
// ⚠️ canonical 的端口束模板**没有**这些约束 ⇒ 本库自己补上（超宽必须编译期拒收，
//   不得静默截断 —— 值通道走 `set_input_value(port, uint64_t)`；Verilator 端口
//   访问表硬上限 64 bit）。
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
struct WidthGuard {
    static_assert(DW == 8 * SW, "ch-verif-width-mismatch: DW MUST == 8*SW");
    static_assert(SW <= 8, "ch-verif-sw-too-wide: SW MUST <= 8");
    static_assert(AW <= 64 && IDW <= 64, "ch-verif-port-too-wide: 端口宽度 MUST <= 64");
    static constexpr bool ok = true;
};

// ── 单笔写事务的逐拍规格（契约细化项 C-1）─────────────────────────────────
struct MemMappedWrBeatSpec {
    std::uint64_t data = 0;
    std::uint8_t wstrb = 0;
    bool last = true;
};

/// 原始字段直写入口（绕过任何「合法化」包装 —— 用于构造保留 opcode / `kBurstWrap` /
/// 超 `size` 等非法编码）。
struct MemMappedWrAddrRaw {
    std::uint64_t addr = 0;
    std::uint64_t opcode = 0;
    std::uint64_t size_log2 = 0;
    std::uint64_t len = 0;
    std::uint64_t burst = 0;
    std::uint64_t id = 0;
};
struct MemMappedWrBeatRaw {
    std::uint64_t data = 0;
    std::uint8_t wstrb = 0;
    bool last = true;
};

// ── 结果类型 ───────────────────────────────────────────────────────────────
/// 单笔事务的应答摘要（`resp` / `corrupt` / `id` 回显）
struct MemMappedResp {
    std::uint64_t resp = 0;
    bool corrupt = false;
    std::uint64_t id = 0;
};

/// 读事务结果：逐拍数据 + 逐拍 `resp`/`corrupt`（**中间拍错误不得被末拍掩盖**）
/// `resp.resp` = 最后一拍首个非 Okay 的 resp（全 Okay ⇒ 末拍 resp）；
/// `resp.corrupt` = 所有拍 corrupt 的按位或；`resp.id` = 末拍 id（已逐拍断言一致）。
struct MemMappedReadResult {
    std::vector<std::uint64_t> beats;
    std::vector<std::uint64_t> beat_resps;
    std::vector<bool> beat_corrupts;
    std::vector<std::uint64_t> beat_ids;
    MemMappedResp resp;
    bool last_seen = false;
};

// ── 句柄（非阻塞 API 的票据）───────────────────────────────────────────────
struct MemMappedTicket {
    std::uint64_t id = 0;
    bool valid() const { return id != 0; }
};

// ── 绑定校验辅助（V2）──────────────────────────────────────────────────────
// ⚠️ 重复绑定登记表按 **Simulator 指针**分桶（node id 是 context 内的 ⇒ 不同
//   Simulator 之间会复用同一 id ⇒ 全局表会误报跨测试的「重复绑定」）。
// ⚠️ 每个 BFM 析构时**注销**自己登记的叶（否则栈上 Simulator 地址复用会造成
//   跨 TEST_CASE 的误报）。
namespace detail {
/// `log2`（仅用于 2 的幂；`v` 非 2 的幂时给 floor 值由调用方保证）
inline constexpr unsigned log2_exact(unsigned v) {
    return v <= 1 ? 0 : (1 + log2_exact(v / 2));
}

inline std::map<const ch::Simulator *, std::set<std::uint32_t>> &binding_registry() {
    static std::map<const ch::Simulator *, std::set<std::uint32_t>> reg;
    return reg;
}

template <typename PortT>
inline std::uint32_t require_bindable(ch::Simulator &sim, const PortT &port, const char *role) {
    auto *node = port.impl();
    if (node == nullptr) {
        throw binding_error(std::string("ch-verif-bind-null: ") + role +
                            " 的端口 impl 为空（端口未正确初始化）");
    }
    if (node->num_srcs() != 0) {
        throw binding_error(std::string("ch-verif-bind-internal-driver: ") + role +
                            " 的端口已有内部 driver（num_srcs>0）⇒ TB 驱动会被静默吞掉");
    }
    if (sim.data_map().find(node->id()) == sim.data_map().end()) {
        throw binding_error(std::string("ch-verif-bind-not-in-datamap: ") + role +
                            " 的端口 node id 不在 Simulator 的 data_map 中");
    }
    auto &bucket = binding_registry()[&sim];
    if (!bucket.insert(node->id()).second) {
        throw binding_error(std::string("ch-verif-bind-duplicate: ") + role +
                            " 的端口已被另一个 BFM 绑定（同一叶只允许一个 BFM）");
    }
    return node->id();
}

inline void unregister_bound(ch::Simulator &sim, const std::vector<std::uint32_t> &ids) {
    auto it = binding_registry().find(&sim);
    if (it == binding_registry().end()) return;
    for (auto id : ids) it->second.erase(id);
    if (it->second.empty()) binding_registry().erase(it);
}

inline std::string hex_u64(std::uint64_t v) {
    static const char digits[] = "0123456789abcdef";
    std::string out(16, '0');
    for (int i = 15; i >= 0; --i) {
        out[static_cast<std::size_t>(i)] = digits[v & 0xF];
        v >>= 4;
    }
    return "0x" + out;
}
} // namespace detail

// ── BFM 抽象基类（供调度器统一驱动）──────────────────────────────────────
class MemMappedBfm {
public:
    virtual ~MemMappedBfm() = default;
    /// 调度器在 drive 之前告知本拍是否处于复位（复位期间不新发请求）
    virtual void set_reset_state(bool active) = 0;
    /// ① 驱动本拍要写入的 `ch_in`
    virtual void drive_phase() = 0;
    /// ③ 采样**沿前**的握手与 payload
    virtual void sample_phase() = 0;
    /// ⑤ 用沿前快照更新内部状态
    virtual void update_phase() = 0;
    /// 复位沿通知（清在途 / 清期望队列；Responder 保留字节存储）
    virtual void notify_reset() = 0;
    /// 是否无在途事务（`Scheduler::run` 的完成判据）
    virtual bool idle() const = 0;
};

// ── 调度器（唯一推进时钟者）────────────────────────────────────────────────
class MemMappedScheduler {
public:
    explicit MemMappedScheduler(ch::Simulator &sim) : sim_(sim) {}

    void register_bfm(MemMappedBfm *bfm) { bfms_.push_back(bfm); }

    /// 复位源（`rst_n` 不在 Ports 内 ⇒ 由场景 harness 驱动、此处采样）
    void set_reset_source(const ch::core::ch_in<ch::core::ch_bool> *port) { reset_port_ = port; }

    /// 推进**一拍**（五阶段微步）
    void step_once() {
        const bool in_reset = reset_port_ != nullptr &&
                              static_cast<std::uint64_t>(sim_.get_port_value(*reset_port_)) == 0;
        if (in_reset && !reset_active_) {
            reset_active_ = true;
            for (auto *b : bfms_) b->notify_reset();
        } else if (!in_reset) {
            reset_active_ = false;
        }
        for (auto *b : bfms_) b->set_reset_state(in_reset);
        for (auto *b : bfms_) b->drive_phase();
        sim_.eval_combinational();
        for (auto *b : bfms_) b->sample_phase();
        sim_.tick();
        if (!in_reset) {
            for (auto *b : bfms_) b->update_phase();
        }
    }

    /// 循环推进直到 `done()` 为真；到 `max_cycles` 仍未完成 ⇒ `timeout_error`
    /// `max_cycles == 0` 且 `done()` 已真 ⇒ 正常返回。
    void run_until(const std::function<bool()> &done, unsigned max_cycles,
                   const char *what = "transaction") {
        for (unsigned i = 0; i < max_cycles; ++i) {
            if (done()) return;
            step_once();
        }
        if (done()) return;
        throw timeout_error(std::string("ch-verif-timeout: ") + what +
                           " | expected=done actual=timeout max_cycles=" +
                           std::to_string(max_cycles));
    }

    /// 循环推进直到全部已注册 BFM 的空闲判定为真
    bool all_idle() const {
        for (const auto *b : bfms_) {
            if (!b->idle()) return false;
        }
        return true;
    }
    void run(unsigned max_cycles, const char *what = "transactions") {
        run_until([this] { return all_idle(); }, max_cycles, what);
    }

    ch::Simulator &sim() { return sim_; }
    bool reset_active() const { return reset_active_; }

private:
    ch::Simulator &sim_;
    std::vector<MemMappedBfm *> bfms_;
    const ch::core::ch_in<ch::core::ch_bool> *reset_port_ = nullptr;
    bool reset_active_ = false;
};

// ── 主端角色：MemMappedDriver ─────────────────────────────────────────────
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class MemMappedDriver : public MemMappedBfm {
    static_assert(WidthGuard<AW, IDW, DW, SW>::ok, "ch-verif-width-guard: 见 WidthGuard");

public:
    using Face = ch::interconnect::canonical::MemMappedMasterPorts<AW, IDW, DW, SW>;
    using Scheduler = MemMappedScheduler;

    explicit MemMappedDriver(ch::Simulator &sim, Face &face) : sim_(sim), face_(face) {
        try {
            bind_and_init();
        } catch (...) {
            release_binding();
            throw;
        }
    }

    /// 误绑编译期失败（误传 MemMappedSlavePorts 等）
    template <typename OtherFace>
    explicit MemMappedDriver(ch::Simulator &, OtherFace &) {
        static_assert(std::is_same_v<OtherFace, Face>,
                      "ch-verif-bind-wrong-ports: MemMappedDriver 只接受 MemMappedMasterPorts 面");
    }

    ~MemMappedDriver() override { release_binding(); }

    MemMappedDriver(const MemMappedDriver &) = delete;
    MemMappedDriver &operator=(const MemMappedDriver &) = delete;

    /// 阻塞式 API 需要调度器（推进时钟的唯一 owner）
    void attach(Scheduler &sched) { sched_ = &sched; }

    // ── 非阻塞 API（句柄式）────────────────────────────────────────────────
    MemMappedTicket submit_read(std::uint64_t addr, std::uint64_t opcode,
                                std::uint64_t size_log2, std::uint64_t burst,
                                std::uint64_t id, std::uint64_t len = 0) {
        ReadSlot slot;
        slot.ticket = ++next_read_ticket_;
        slot.order = next_order_++;
        slot.addr = addr;
        slot.opcode = opcode;
        slot.size_log2 = size_log2;
        slot.burst = burst;
        slot.id = id;
        slot.len = len;
        read_queue_.push_back(std::move(slot));
        return MemMappedTicket{next_read_ticket_};
    }

    MemMappedTicket submit_write(std::uint64_t addr, std::vector<MemMappedWrBeatSpec> beats,
                                 std::uint64_t opcode, std::uint64_t size_log2,
                                 std::uint64_t burst, std::uint64_t id, std::uint64_t len) {
        WriteSlot slot;
        slot.ticket = ++next_write_ticket_;
        slot.order = next_order_++;
        slot.addr = addr;
        slot.opcode = opcode;
        slot.size_log2 = size_log2;
        slot.burst = burst;
        slot.id = id;
        slot.len = len;
        slot.beats = std::move(beats);
        write_queue_.push_back(std::move(slot));
        return MemMappedTicket{next_write_ticket_};
    }

    bool read_done(MemMappedTicket t) const { return read_done_.count(t.id) != 0; }
    bool write_done(MemMappedTicket t) const { return write_done_.count(t.id) != 0; }
    MemMappedReadResult read_result(MemMappedTicket t) const {
        if (read_aborted_.count(t.id) != 0) {
            throw reset_abort_error("ch-verif-read-reset-abort: MemMappedDriver.rd_beat | read(id=" +
                                    std::to_string(t.id) + ") | aborted by reset");
        }
        auto it = read_results_.find(t.id);
        if (it == read_results_.end()) {
            throw MemMappedError("ch-verif-read-not-complete: MemMappedDriver.rd_beat | read(id=" +
                                 std::to_string(t.id) + ") | not complete");
        }
        return it->second;
    }
    MemMappedResp write_result(MemMappedTicket t) const {
        if (write_aborted_.count(t.id) != 0) {
            throw reset_abort_error("ch-verif-write-reset-abort: MemMappedDriver.wr_resp | write(id=" +
                                    std::to_string(t.id) + ") | aborted by reset");
        }
        auto it = write_results_.find(t.id);
        if (it == write_results_.end()) {
            throw MemMappedError("ch-verif-write-not-complete: MemMappedDriver.wr_resp | write(id=" +
                                 std::to_string(t.id) + ") | not complete");
        }
        return it->second;
    }

    /// 全部已提交句柄是否都已完成
    bool all_done() const { return read_queue_.empty() && write_queue_.empty(); }
    bool idle() const override { return all_done(); }

    // ── 阻塞式 API（便利包装：请求调度器推进直到该句柄完成）──────────────
    MemMappedReadResult read(std::uint64_t addr, std::uint64_t opcode,
                             std::uint64_t size_log2, std::uint64_t burst,
                             std::uint64_t id, std::uint64_t len = 0,
                             unsigned max_cycles = 256) {
        require_scheduler();
        const auto t = submit_read(addr, opcode, size_log2, burst, id, len);
        const std::string what = "MemMappedDriver.rd_beat | read(addr=" +
                                 detail::hex_u64(addr) + ", id=" + std::to_string(id) +
                                 ", len=" + std::to_string(len) + ")";
        sched_->run_until([this, t] { return read_done(t); }, max_cycles, what.c_str());
        return read_result(t);
    }

    MemMappedResp write(std::uint64_t addr, std::uint64_t data, std::uint8_t wstrb,
                        std::uint64_t opcode, std::uint64_t size_log2,
                        std::uint64_t burst, std::uint64_t id, std::uint64_t len = 0,
                        unsigned max_cycles = 256) {
        std::vector<MemMappedWrBeatSpec> beats{MemMappedWrBeatSpec{data, wstrb, len == 0}};
        return write_beats(addr, std::move(beats), opcode, size_log2, burst, id, len,
                            max_cycles);
    }

    MemMappedResp write_beats(std::uint64_t addr, std::vector<MemMappedWrBeatSpec> beats,
                              std::uint64_t opcode, std::uint64_t size_log2,
                              std::uint64_t burst, std::uint64_t id, std::uint64_t len,
                              unsigned max_cycles = 256) {
        require_scheduler();
        const auto t = submit_write(addr, std::move(beats), opcode, size_log2, burst, id, len);
        const std::string what = "MemMappedDriver.wr_resp | write(addr=" +
                                 detail::hex_u64(addr) + ", id=" + std::to_string(id) +
                                 ", len=" + std::to_string(len) + ")";
        sched_->run_until([this, t] { return write_done(t); }, max_cycles, what.c_str());
        return write_result(t);
    }

    /// 低层原始入口：字段原样发送（可构造保留 opcode / `kBurstWrap` / 超 `size`）
    MemMappedResp write_raw(const MemMappedWrAddrRaw &addr, const MemMappedWrBeatRaw &beat,
                             unsigned max_cycles = 256) {
        std::vector<MemMappedWrBeatSpec> beats{MemMappedWrBeatSpec{beat.data, beat.wstrb, beat.last}};
        return write_beats(addr.addr, std::move(beats), addr.opcode, addr.size_log2, addr.burst,
                           addr.id, addr.len, max_cycles);
    }

    /// 场景显式开启「读 + 写合计单 outstanding」（对齐 ch-dev 契约；默认关闭）
    void set_total_single_outstanding(bool on) { total_single_outstanding_ = on; }

    /// 消费者侧 ready 控制（默认 1；false 用于测试对端保持响应）
    void set_rd_beat_ready(bool on) { rd_beat_ready_ = on; }
    void set_wr_resp_ready(bool on) { wr_resp_ready_ = on; }
    /// 每拍调用 `fn(cycle)`；返回 false 时把两个 `*_ready` 拉低（B-10 反压脚本）
    void set_ready_script(std::function<bool(unsigned)> fn) { ready_script_ = std::move(fn); }
    unsigned cycle() const { return cycle_; }

    // ── BFM 接口 ──────────────────────────────────────────────────────────
    void set_reset_state(bool active) override { in_reset_ = active; }
    void drive_phase() override;
    void sample_phase() override;
    void update_phase() override;
    void notify_reset() override;

private:
    struct ReadSlot {
        std::uint64_t ticket = 0;
        std::uint64_t order = 0;
        std::uint64_t addr = 0, opcode = 0, size_log2 = 0, burst = 0, id = 0, len = 0;
        bool req_accepted = false;
        std::vector<std::uint64_t> beats;
        std::vector<std::uint64_t> resps;
        std::vector<bool> corrupts;
        std::vector<std::uint64_t> ids;
        bool last_seen = false;
    };
    struct WriteSlot {
        std::uint64_t ticket = 0;
        std::uint64_t order = 0;
        std::uint64_t addr = 0, opcode = 0, size_log2 = 0, burst = 0, id = 0, len = 0;
        std::vector<MemMappedWrBeatSpec> beats;
        std::size_t beat_idx = 0;
        bool addr_accepted = false;
        bool beats_done = false;
        bool resp_done = false;
    };

    void bind_and_init();
    void release_binding();
    void require_scheduler() const {
        if (sched_ == nullptr) {
            throw binding_error("ch-verif-no-scheduler: 阻塞式 API 需要先 attach(scheduler)");
        }
    }

    ch::Simulator &sim_;
    Face &face_;
    Scheduler *sched_ = nullptr;
    bool total_single_outstanding_ = false;
    bool in_reset_ = false;
    bool rd_beat_ready_ = true;
    bool wr_resp_ready_ = true;
    std::function<bool(unsigned)> ready_script_;
    unsigned cycle_ = 0;

    std::deque<ReadSlot> read_queue_;
    std::deque<WriteSlot> write_queue_;
    std::set<std::uint64_t> read_done_;
    std::set<std::uint64_t> write_done_;
    std::set<std::uint64_t> read_aborted_;
    std::set<std::uint64_t> write_aborted_;
    std::map<std::uint64_t, MemMappedReadResult> read_results_;
    std::map<std::uint64_t, MemMappedResp> write_results_;
    std::uint64_t next_read_ticket_ = 0;
    std::uint64_t next_write_ticket_ = 0;
    std::uint64_t next_order_ = 0;
    std::vector<std::uint32_t> bound_ids_;

    // 本拍实际驱动的值（供 update 使用 · 不依赖读回自己写的槽位）
    bool driven_rd_req_valid_ = false;
    bool driven_rd_beat_ready_ = true;
    bool driven_wr_addr_valid_ = false;
    bool driven_wr_beat_valid_ = false;
    bool driven_wr_resp_ready_ = true;

    // 沿前快照（③ 采样 / ⑤ 使用）
    bool s_rd_req_ready_ = false;
    bool s_rd_beat_valid_ = false;
    std::uint64_t s_rd_beat_data_ = 0, s_rd_beat_resp_ = 0, s_rd_beat_id_ = 0;
    bool s_rd_beat_corrupt_ = false, s_rd_beat_last_ = false;
    bool s_wr_addr_ready_ = false, s_wr_beat_ready_ = false;
    bool s_wr_resp_valid_ = false;
    std::uint64_t s_wr_resp_resp_ = 0, s_wr_resp_id_ = 0;
    bool s_wr_resp_corrupt_ = false;
};

// ── 从端角色：MemMappedResponder ───────────────────────────────────────────
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
class MemMappedResponder : public MemMappedBfm {
    static_assert(WidthGuard<AW, IDW, DW, SW>::ok, "ch-verif-width-guard: 见 WidthGuard");

public:
    using Face = ch::interconnect::canonical::MemMappedSlavePorts<AW, IDW, DW, SW>;

    /// 错误注入规则（按条件匹配 ⇒ 返回指定 `resp` / `corrupt`）
    struct ErrorRule {
        std::uint64_t lo = 0;          ///< 地址下界（含）
        std::uint64_t hi = 0;          ///< 地址上界（含）
        std::uint64_t resp = 0;        ///< 返回的 resp 码
        bool corrupt = false;          ///< 是否置 `corrupt`
        bool has_opcode = false;
        std::uint64_t opcode = 0;
        bool has_len = false;
        std::uint64_t len = 0;
        bool has_size = false;
        std::uint64_t size_log2 = 0;
        bool has_burst = false;
        std::uint64_t burst = 0;
        bool has_id = false;
        std::uint64_t id = 0;
    };

    explicit MemMappedResponder(ch::Simulator &sim, Face &face) : sim_(sim), face_(face) {
        try {
            bind_and_init();
        } catch (...) {
            release_binding();
            throw;
        }
    }

    /// 误绑编译期失败（误传 MemMappedMasterPorts 等）
    template <typename OtherFace>
    explicit MemMappedResponder(ch::Simulator &, OtherFace &) {
        static_assert(std::is_same_v<OtherFace, Face>,
                      "ch-verif-bind-wrong-ports: MemMappedResponder 只接受 MemMappedSlavePorts 面");
    }

    ~MemMappedResponder() override { release_binding(); }

    MemMappedResponder(const MemMappedResponder &) = delete;
    MemMappedResponder &operator=(const MemMappedResponder &) = delete;

    // ── 字节存储（TB 参数化 · 稀疏 · 默认读 0 · 越界自动扩展）────────────
    void preload(std::uint64_t addr, const std::vector<std::uint8_t> &bytes) {
        for (std::size_t i = 0; i < bytes.size(); ++i) {
            storage_[addr + i] = bytes[i];
        }
    }
    std::uint8_t peek(std::uint64_t addr) const {
        auto it = storage_.find(addr);
        return it == storage_.end() ? std::uint8_t{0} : it->second;
    }
    std::vector<std::uint8_t> peek(std::uint64_t addr, std::size_t n) const {
        std::vector<std::uint8_t> out;
        out.reserve(n);
        for (std::size_t i = 0; i < n; ++i) out.push_back(peek(addr + i));
        return out;
    }

    // ── 错误注入 ──────────────────────────────────────────────────────────
    void inject_error_rule(ErrorRule rule) { rules_.push_back(std::move(rule)); }
    void inject_error(std::uint64_t addr, std::uint64_t resp, bool corrupt) {
        ErrorRule r;
        r.lo = addr;
        r.hi = addr;
        r.resp = resp;
        r.corrupt = corrupt;
        rules_.push_back(r);
    }

    // ── ready 控制（默认 1；false 用于反压测试）────────────────────────────
    void set_rd_req_ready(bool on) { rd_req_ready_ = on; }
    void set_wr_addr_ready(bool on) { wr_addr_ready_ = on; }
    void set_wr_beat_ready(bool on) { wr_beat_ready_ = on; }
    void set_ready_script(std::function<bool(unsigned)> fn) { ready_script_ = std::move(fn); }
    unsigned cycle() const { return cycle_; }
    bool idle() const override { return true; }

    // ── BFM 接口 ──────────────────────────────────────────────────────────
    void set_reset_state(bool active) override { in_reset_ = active; }
    void drive_phase() override;
    void sample_phase() override;
    void update_phase() override;
    void notify_reset() override;

private:
    struct WriteBeatRec {
        std::uint64_t data = 0;
        std::uint8_t wstrb = 0;
        bool last = false;
    };
    struct PendingWrite {
        std::uint64_t addr = 0, opcode = 0, size_log2 = 0, burst = 0, id = 0, len = 0;
        bool have_addr = false;
        bool beats_complete = false;
        std::vector<WriteBeatRec> beats;
    };

    void bind_and_init();
    void release_binding();
    std::uint64_t beat_addr(std::uint64_t addr0, std::uint64_t k, std::uint64_t burst,
                            std::uint64_t size_log2) const;
    std::uint64_t byte_addr(std::uint64_t beat_base, std::size_t lane) const;
    bool default_serviceable(bool is_write, std::uint64_t opcode, std::uint64_t burst,
                             std::uint64_t size_log2, std::uint64_t len) const;
    bool match_rule(std::uint64_t addr, std::uint64_t opcode, std::uint64_t burst,
                    std::uint64_t size_log2, std::uint64_t len, std::uint64_t id,
                    ErrorRule &out) const;
    std::uint64_t read_word(std::uint64_t addr) const;

    ch::Simulator &sim_;
    Face &face_;
    std::map<std::uint64_t, std::uint8_t> storage_;
    std::vector<ErrorRule> rules_;
    std::vector<std::uint32_t> bound_ids_;

    bool in_reset_ = false;
    bool rd_req_ready_ = true;
    bool wr_addr_ready_ = true;
    bool wr_beat_ready_ = true;
    std::function<bool(unsigned)> ready_script_;
    unsigned cycle_ = 0;
    bool driven_rd_req_ready_ = true;
    bool driven_wr_addr_ready_ = true;
    bool driven_wr_beat_ready_ = true;

    PendingWrite pend_{};
    bool have_addr_ = false;
    bool beats_complete_ = false;
    std::vector<WriteBeatRec> pending_beats_;

    // 待发读响应（反压时保持 `valid` + payload）
    bool rd_valid_ = false;
    std::uint64_t rd_addr_ = 0, rd_opcode_ = 0, rd_size_log2_ = 0, rd_burst_ = 0;
    std::uint64_t rd_id_ = 0, rd_len_ = 0;
    std::uint64_t rd_beat_idx_ = 0;
    // 待发写响应（保持型）
    bool wr_resp_valid_ = false;
    std::uint64_t wr_resp_resp_ = 0, wr_resp_id_ = 0;
    bool wr_resp_corrupt_ = false;

    // 沿前快照
    bool s_rd_req_valid_ = false;
    std::uint64_t s_rd_req_addr_ = 0, s_rd_req_opcode_ = 0, s_rd_req_size_ = 0;
    std::uint64_t s_rd_req_len_ = 0, s_rd_req_burst_ = 0, s_rd_req_id_ = 0;
    bool s_rd_beat_ready_ = false;
    bool s_wr_addr_valid_ = false;
    std::uint64_t s_wr_addr_addr_ = 0, s_wr_addr_opcode_ = 0, s_wr_addr_size_ = 0;
    std::uint64_t s_wr_addr_len_ = 0, s_wr_addr_burst_ = 0, s_wr_addr_id_ = 0;
    bool s_wr_beat_valid_ = false;
    std::uint64_t s_wr_beat_data_ = 0;
    std::uint8_t s_wr_beat_wstrb_ = 0;
    bool s_wr_beat_last_ = false;
    bool s_wr_resp_ready_ = false;
};

// ═══════════════════════════════════════════════════════════════════════════
// 实现体
// ═══════════════════════════════════════════════════════════════════════════

// ── MemMappedDriver ────────────────────────────────────────────────────────
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedDriver<AW, IDW, DW, SW>::bind_and_init() {
    using namespace ch::interconnect::canonical;
    // 绑定校验：只校验**本角色要驱动的** `ch_in` 叶（DUT 内部驱动的 `ch_out` 不误拒）
    auto bind = [this](const auto &port, const char *name) {
        bound_ids_.push_back(detail::require_bindable(sim_, port, name));
    };
    bind(face_.rd_req_addr, "MemMappedDriver.rd_req_addr");
    bind(face_.rd_req_opcode, "MemMappedDriver.rd_req_opcode");
    bind(face_.rd_req_size, "MemMappedDriver.rd_req_size");
    bind(face_.rd_req_len, "MemMappedDriver.rd_req_len");
    bind(face_.rd_req_burst, "MemMappedDriver.rd_req_burst");
    bind(face_.rd_req_id, "MemMappedDriver.rd_req_id");
    bind(face_.rd_req_valid, "MemMappedDriver.rd_req_valid");
    bind(face_.rd_beat_ready, "MemMappedDriver.rd_beat_ready");
    bind(face_.wr_addr_addr, "MemMappedDriver.wr_addr_addr");
    bind(face_.wr_addr_opcode, "MemMappedDriver.wr_addr_opcode");
    bind(face_.wr_addr_size, "MemMappedDriver.wr_addr_size");
    bind(face_.wr_addr_len, "MemMappedDriver.wr_addr_len");
    bind(face_.wr_addr_burst, "MemMappedDriver.wr_addr_burst");
    bind(face_.wr_addr_id, "MemMappedDriver.wr_addr_id");
    bind(face_.wr_addr_valid, "MemMappedDriver.wr_addr_valid");
    bind(face_.wr_beat_data, "MemMappedDriver.wr_beat_data");
    bind(face_.wr_beat_wstrb, "MemMappedDriver.wr_beat_wstrb");
    bind(face_.wr_beat_last, "MemMappedDriver.wr_beat_last");
    bind(face_.wr_beat_valid, "MemMappedDriver.wr_beat_valid");
    bind(face_.wr_resp_ready, "MemMappedDriver.wr_resp_ready");

    // 空闲值（契约详文 §2.3 的 Driver 逐叶表：5 个 *_ready=1 · valid=0 · last=1）
    const std::uint64_t size_log2 = detail::log2_exact(SW);
    sim_.set_input_value(face_.rd_req_addr, 0);
    sim_.set_input_value(face_.rd_req_opcode, kOpGet);
    sim_.set_input_value(face_.rd_req_size, size_log2);
    sim_.set_input_value(face_.rd_req_len, 0);
    sim_.set_input_value(face_.rd_req_burst, kBurstIncr);
    sim_.set_input_value(face_.rd_req_id, 0);
    sim_.set_input_value(face_.rd_req_valid, 0);
    sim_.set_input_value(face_.rd_beat_ready, 1);
    sim_.set_input_value(face_.wr_addr_addr, 0);
    sim_.set_input_value(face_.wr_addr_opcode, kOpPutFull);
    sim_.set_input_value(face_.wr_addr_size, size_log2);
    sim_.set_input_value(face_.wr_addr_len, 0);
    sim_.set_input_value(face_.wr_addr_burst, kBurstIncr);
    sim_.set_input_value(face_.wr_addr_id, 0);
    sim_.set_input_value(face_.wr_addr_valid, 0);
    sim_.set_input_value(face_.wr_beat_data, 0);
    sim_.set_input_value(face_.wr_beat_wstrb, 0);
    sim_.set_input_value(face_.wr_beat_last, 1);
    sim_.set_input_value(face_.wr_beat_valid, 0);
    sim_.set_input_value(face_.wr_resp_ready, 1);
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedDriver<AW, IDW, DW, SW>::release_binding() {
    if (!bound_ids_.empty()) {
        detail::unregister_bound(sim_, bound_ids_);
        bound_ids_.clear();
    }
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedDriver<AW, IDW, DW, SW>::drive_phase() {
    using namespace ch::interconnect::canonical;
    const bool script_ok = !ready_script_ || ready_script_(cycle_);
    const bool beat_ready = rd_beat_ready_ && script_ok;
    const bool resp_ready = wr_resp_ready_ && script_ok;
    driven_rd_beat_ready_ = beat_ready;
    driven_wr_resp_ready_ = resp_ready;
    sim_.set_input_value(face_.rd_beat_ready, beat_ready ? 1 : 0);
    sim_.set_input_value(face_.wr_resp_ready, resp_ready ? 1 : 0);

    // 「合计单 outstanding」仲裁：先提交者优先（两者都不空时只放行一个）
    bool allow_read = !read_queue_.empty();
    bool allow_write = !write_queue_.empty();
    if (total_single_outstanding_ && allow_read && allow_write) {
        if (read_queue_.front().order < write_queue_.front().order) {
            allow_write = false;
        } else {
            allow_read = false;
        }
    }
    if (in_reset_) {
        allow_read = false;
        allow_write = false;
    }

    // 读通道
    bool rd_valid = false;
    if (allow_read) {
        auto &slot = read_queue_.front();
        if (!slot.req_accepted) {
            sim_.set_input_value(face_.rd_req_addr, slot.addr);
            sim_.set_input_value(face_.rd_req_opcode, slot.opcode);
            sim_.set_input_value(face_.rd_req_size, slot.size_log2);
            sim_.set_input_value(face_.rd_req_len, slot.len);
            sim_.set_input_value(face_.rd_req_burst, slot.burst);
            sim_.set_input_value(face_.rd_req_id, slot.id);
            rd_valid = true;
        }
    }
    sim_.set_input_value(face_.rd_req_valid, rd_valid ? 1 : 0);
    driven_rd_req_valid_ = rd_valid;

    // 写通道（`wr_addr_valid` 与 `wr_beat_valid` 各自独立保持到各自 ready 握手）
    bool wr_addr_valid = false;
    bool wr_beat_valid = false;
    if (allow_write) {
        auto &slot = write_queue_.front();
        if (!slot.addr_accepted) {
            sim_.set_input_value(face_.wr_addr_addr, slot.addr);
            sim_.set_input_value(face_.wr_addr_opcode, slot.opcode);
            sim_.set_input_value(face_.wr_addr_size, slot.size_log2);
            sim_.set_input_value(face_.wr_addr_len, slot.len);
            sim_.set_input_value(face_.wr_addr_burst, slot.burst);
            sim_.set_input_value(face_.wr_addr_id, slot.id);
            wr_addr_valid = true;
        }
        if (!slot.beats_done && slot.beat_idx < slot.beats.size()) {
            const auto &b = slot.beats[slot.beat_idx];
            sim_.set_input_value(face_.wr_beat_data, b.data);
            sim_.set_input_value(face_.wr_beat_wstrb, b.wstrb);
            sim_.set_input_value(face_.wr_beat_last, b.last ? 1 : 0);
            wr_beat_valid = true;
        }
    }
    sim_.set_input_value(face_.wr_addr_valid, wr_addr_valid ? 1 : 0);
    sim_.set_input_value(face_.wr_beat_valid, wr_beat_valid ? 1 : 0);
    driven_wr_addr_valid_ = wr_addr_valid;
    driven_wr_beat_valid_ = wr_beat_valid;
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedDriver<AW, IDW, DW, SW>::sample_phase() {
    s_rd_req_ready_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_req_ready)) != 0;
    s_rd_beat_valid_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_beat_valid)) != 0;
    s_rd_beat_data_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_beat_data));
    s_rd_beat_resp_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_beat_resp));
    s_rd_beat_corrupt_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_beat_corrupt)) != 0;
    s_rd_beat_id_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_beat_id));
    s_rd_beat_last_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_beat_last)) != 0;
    s_wr_addr_ready_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_addr_ready)) != 0;
    s_wr_beat_ready_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_beat_ready)) != 0;
    s_wr_resp_valid_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_resp_valid)) != 0;
    s_wr_resp_resp_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_resp_resp));
    s_wr_resp_id_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_resp_id));
    s_wr_resp_corrupt_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_resp_corrupt)) != 0;
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedDriver<AW, IDW, DW, SW>::update_phase() {
    ++cycle_;
    // ── 读 ──
    if (!read_queue_.empty()) {
        ReadSlot &slot = read_queue_.front();
        if (!slot.req_accepted && driven_rd_req_valid_ && s_rd_req_ready_) {
            slot.req_accepted = true;  // 请求在此沿被接受
        }
        if (slot.req_accepted && s_rd_beat_valid_ && driven_rd_beat_ready_) {
            const std::string prefix = "ch-verif-read: MemMappedDriver.rd_beat | read(addr=" +
                                       detail::hex_u64(slot.addr) + ", id=" +
                                       std::to_string(slot.id) + ", beat=" +
                                       std::to_string(slot.beats.size()) + ")";
            if (s_rd_beat_id_ != slot.id) {
                throw protocol_error(prefix + " id-echo | expected=" + std::to_string(slot.id) +
                                     " actual=" + std::to_string(s_rd_beat_id_));
            }
            slot.beats.push_back(s_rd_beat_data_);
            slot.resps.push_back(s_rd_beat_resp_);
            slot.corrupts.push_back(s_rd_beat_corrupt_);
            slot.ids.push_back(s_rd_beat_id_);
            const std::size_t expect = static_cast<std::size_t>(slot.len) + 1;
            if (s_rd_beat_last_) {
                if (slot.beats.size() != expect) {
                    throw protocol_error(prefix +
                                         " beat-count | expected=" + std::to_string(expect) +
                                         " actual=" + std::to_string(slot.beats.size()));
                }
                MemMappedReadResult res;
                res.beats = slot.beats;
                res.beat_resps = slot.resps;
                res.beat_corrupts = slot.corrupts;
                res.beat_ids = slot.ids;
                res.resp.resp = slot.resps.back();
                for (std::size_t i = 0; i < slot.resps.size(); ++i) {
                    if (slot.resps[i] != ch::interconnect::canonical::kRespOkay) {
                        res.resp.resp = slot.resps[i];
                        break;
                    }
                }
                res.resp.corrupt = false;
                for (bool c : slot.corrupts) res.resp.corrupt = res.resp.corrupt || c;
                res.resp.id = slot.ids.back();
                res.last_seen = true;
                const std::uint64_t ticket = slot.ticket;
                read_results_[ticket] = std::move(res);
                read_done_.insert(ticket);
                read_queue_.pop_front();
            } else if (slot.beats.size() >= expect) {
                throw protocol_error(prefix + " last-missing | expected=last at beat " +
                                     std::to_string(expect) + " actual=no-last");
            }
        }
    }

    // ── 写 ──
    if (!write_queue_.empty()) {
        WriteSlot &slot = write_queue_.front();
        if (!slot.addr_accepted && driven_wr_addr_valid_ && s_wr_addr_ready_) {
            slot.addr_accepted = true;  // 地址在此沿被接受
        }
        if (!slot.beats_done && driven_wr_beat_valid_ && s_wr_beat_ready_ &&
            slot.beat_idx < slot.beats.size()) {
            ++slot.beat_idx;
            if (slot.beat_idx == slot.beats.size()) slot.beats_done = true;
        }
        if (slot.beats_done && !slot.resp_done && s_wr_resp_valid_ && driven_wr_resp_ready_) {
            slot.resp_done = true;
            const std::string prefix = "ch-verif-write: MemMappedDriver.wr_resp | write(addr=" +
                                       detail::hex_u64(slot.addr) + ", id=" +
                                       std::to_string(slot.id) + ")";
            if (s_wr_resp_id_ != slot.id) {
                throw protocol_error(prefix + " id-echo | expected=" + std::to_string(slot.id) +
                                     " actual=" + std::to_string(s_wr_resp_id_));
            }
            MemMappedResp r;
            r.resp = s_wr_resp_resp_;
            r.corrupt = s_wr_resp_corrupt_;
            r.id = s_wr_resp_id_;
            const std::uint64_t ticket = slot.ticket;
            write_results_[ticket] = r;
            write_done_.insert(ticket);
            write_queue_.pop_front();
        }
    }
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedDriver<AW, IDW, DW, SW>::notify_reset() {
    // 复位沿：所有在途句柄转 `aborted`（阻塞包装随后抛 reset-abort）· 期望队列清空
    for (const auto &slot : read_queue_) {
        read_done_.insert(slot.ticket);
        read_aborted_.insert(slot.ticket);
    }
    for (const auto &slot : write_queue_) {
        write_done_.insert(slot.ticket);
        write_aborted_.insert(slot.ticket);
    }
    read_queue_.clear();
    write_queue_.clear();
}

// ── MemMappedResponder ────────────────────────────────────────────────────
template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedResponder<AW, IDW, DW, SW>::bind_and_init() {
    using namespace ch::interconnect::canonical;
    auto bind = [this](const auto &port, const char *name) {
        bound_ids_.push_back(detail::require_bindable(sim_, port, name));
    };
    bind(face_.rd_req_ready, "MemMappedResponder.rd_req_ready");
    bind(face_.rd_beat_data, "MemMappedResponder.rd_beat_data");
    bind(face_.rd_beat_resp, "MemMappedResponder.rd_beat_resp");
    bind(face_.rd_beat_corrupt, "MemMappedResponder.rd_beat_corrupt");
    bind(face_.rd_beat_id, "MemMappedResponder.rd_beat_id");
    bind(face_.rd_beat_last, "MemMappedResponder.rd_beat_last");
    bind(face_.rd_beat_valid, "MemMappedResponder.rd_beat_valid");
    bind(face_.wr_addr_ready, "MemMappedResponder.wr_addr_ready");
    bind(face_.wr_beat_ready, "MemMappedResponder.wr_beat_ready");
    bind(face_.wr_resp_resp, "MemMappedResponder.wr_resp_resp");
    bind(face_.wr_resp_corrupt, "MemMappedResponder.wr_resp_corrupt");
    bind(face_.wr_resp_id, "MemMappedResponder.wr_resp_id");
    bind(face_.wr_resp_valid, "MemMappedResponder.wr_resp_valid");

    // 空闲值（契约详文 §2.3 的 Responder 逐叶表：3 个 ready=1 · valid=0）
    sim_.set_input_value(face_.rd_req_ready, 1);
    sim_.set_input_value(face_.rd_beat_data, 0);
    sim_.set_input_value(face_.rd_beat_resp, kRespOkay);
    sim_.set_input_value(face_.rd_beat_corrupt, 0);
    sim_.set_input_value(face_.rd_beat_id, 0);
    sim_.set_input_value(face_.rd_beat_last, 1);
    sim_.set_input_value(face_.rd_beat_valid, 0);
    sim_.set_input_value(face_.wr_addr_ready, 1);
    sim_.set_input_value(face_.wr_beat_ready, 1);
    sim_.set_input_value(face_.wr_resp_resp, kRespOkay);
    sim_.set_input_value(face_.wr_resp_corrupt, 0);
    sim_.set_input_value(face_.wr_resp_id, 0);
    sim_.set_input_value(face_.wr_resp_valid, 0);
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedResponder<AW, IDW, DW, SW>::release_binding() {
    if (!bound_ids_.empty()) {
        detail::unregister_bound(sim_, bound_ids_);
        bound_ids_.clear();
    }
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
std::uint64_t MemMappedResponder<AW, IDW, DW, SW>::beat_addr(std::uint64_t addr0,
                                                              std::uint64_t k,
                                                              std::uint64_t burst,
                                                              std::uint64_t size_log2) const {
    using namespace ch::interconnect::canonical;
    if (burst == kBurstIncr) {
        const std::uint64_t raw = addr0 + k * (std::uint64_t{1} << size_log2);
        if constexpr (AW >= 64) {
            return raw;
        } else {
            return raw & ((std::uint64_t{1} << AW) - 1);
        }
    }
    return addr0;  // FIXED：地址不变
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
std::uint64_t MemMappedResponder<AW, IDW, DW, SW>::byte_addr(std::uint64_t beat_base,
                                                              std::size_t lane) const {
    return (beat_base & ~static_cast<std::uint64_t>(SW - 1)) + static_cast<std::uint64_t>(lane);
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
bool MemMappedResponder<AW, IDW, DW, SW>::default_serviceable(bool is_write,
                                                               std::uint64_t opcode,
                                                               std::uint64_t burst,
                                                               std::uint64_t size_log2,
                                                               std::uint64_t len) const {
    using namespace ch::interconnect::canonical;
    const bool op_ok = is_write ? (opcode == kOpPutFull || opcode == kOpPutPartial)
                                : (opcode == kOpGet);
    const bool burst_ok = (burst == kBurstIncr) || (burst == kBurstFixed);
    // 超总线宽度的 size ⇒ 不可服务（窄传允许：lane 约定 = 调用方已按 addr 低位移位）
    const bool size_ok = size_log2 <= detail::log2_exact(SW);
    const bool len_ok = len < kMaxBeats;
    return op_ok && burst_ok && size_ok && len_ok;
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
bool MemMappedResponder<AW, IDW, DW, SW>::match_rule(std::uint64_t addr, std::uint64_t opcode,
                                                      std::uint64_t burst,
                                                      std::uint64_t size_log2,
                                                      std::uint64_t len, std::uint64_t id,
                                                      ErrorRule &out) const {
    for (const auto &r : rules_) {
        if (addr < r.lo || addr > r.hi) continue;
        if (r.has_opcode && r.opcode != opcode) continue;
        if (r.has_len && r.len != len) continue;
        if (r.has_size && r.size_log2 != size_log2) continue;
        if (r.has_burst && r.burst != burst) continue;
        if (r.has_id && r.id != id) continue;
        out = r;
        return true;
    }
    return false;
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
std::uint64_t MemMappedResponder<AW, IDW, DW, SW>::read_word(std::uint64_t addr) const {
    const std::uint64_t aligned = addr & ~static_cast<std::uint64_t>(SW - 1);
    std::uint64_t word = 0;
    for (std::size_t i = 0; i < SW; ++i) {
        word |= static_cast<std::uint64_t>(peek(aligned + i)) << (8 * i);
    }
    return word;
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedResponder<AW, IDW, DW, SW>::drive_phase() {
    using namespace ch::interconnect::canonical;
    const bool script_ok = !ready_script_ || ready_script_(cycle_);

    // 响应通道（反压时保持 `valid` + payload ⇒ 由 `rd_valid_` / `wr_resp_valid_` 维持）
    if (rd_valid_ && !in_reset_) {
        const std::uint64_t base = beat_addr(rd_addr_, rd_beat_idx_, rd_burst_, rd_size_log2_);
        ErrorRule rule{};
        std::uint64_t resp = kRespOkay;
        bool corrupt = false;
        if (match_rule(base, rd_opcode_, rd_burst_, rd_size_log2_, rd_len_, rd_id_, rule)) {
            resp = rule.resp;
            corrupt = rule.corrupt;
        } else if (!default_serviceable(false, rd_opcode_, rd_burst_, rd_size_log2_, rd_len_)) {
            resp = kRespSlaveErr;
        }
        const std::uint64_t data = (resp == kRespOkay) ? read_word(base) : 0;
        sim_.set_input_value(face_.rd_beat_data, data);
        sim_.set_input_value(face_.rd_beat_resp, resp);
        sim_.set_input_value(face_.rd_beat_corrupt, corrupt ? 1 : 0);
        sim_.set_input_value(face_.rd_beat_id, rd_id_);
        sim_.set_input_value(face_.rd_beat_last, rd_beat_idx_ == rd_len_ ? 1 : 0);
        sim_.set_input_value(face_.rd_beat_valid, 1);
    } else {
        sim_.set_input_value(face_.rd_beat_valid, 0);
    }

    if (wr_resp_valid_ && !in_reset_) {
        sim_.set_input_value(face_.wr_resp_resp, wr_resp_resp_);
        sim_.set_input_value(face_.wr_resp_corrupt, wr_resp_corrupt_ ? 1 : 0);
        sim_.set_input_value(face_.wr_resp_id, wr_resp_id_);
        sim_.set_input_value(face_.wr_resp_valid, 1);
    } else {
        sim_.set_input_value(face_.wr_resp_valid, 0);
    }

    // 请求通道 ready：默认接受；忙（此前一拍正持有待处理上下文/响应）时拉低
    driven_rd_req_ready_ = !in_reset_ && rd_req_ready_ && script_ok && !rd_valid_;
    driven_wr_addr_ready_ = !in_reset_ && wr_addr_ready_ && script_ok && !have_addr_ &&
                            !wr_resp_valid_;
    driven_wr_beat_ready_ = !in_reset_ && wr_beat_ready_ && script_ok && !beats_complete_ &&
                            !wr_resp_valid_;
    sim_.set_input_value(face_.rd_req_ready, driven_rd_req_ready_ ? 1 : 0);
    sim_.set_input_value(face_.wr_addr_ready, driven_wr_addr_ready_ ? 1 : 0);
    sim_.set_input_value(face_.wr_beat_ready, driven_wr_beat_ready_ ? 1 : 0);
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedResponder<AW, IDW, DW, SW>::sample_phase() {
    s_rd_req_valid_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_req_valid)) != 0;
    s_rd_req_addr_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_req_addr));
    s_rd_req_opcode_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_req_opcode));
    s_rd_req_size_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_req_size));
    s_rd_req_len_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_req_len));
    s_rd_req_burst_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_req_burst));
    s_rd_req_id_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_req_id));
    s_wr_addr_valid_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_addr_valid)) != 0;
    s_wr_addr_addr_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_addr_addr));
    s_wr_addr_opcode_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_addr_opcode));
    s_wr_addr_size_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_addr_size));
    s_wr_addr_len_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_addr_len));
    s_wr_addr_burst_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_addr_burst));
    s_wr_addr_id_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_addr_id));
    s_wr_beat_valid_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_beat_valid)) != 0;
    s_wr_beat_data_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_beat_data));
    s_wr_beat_wstrb_ = static_cast<std::uint8_t>(
        static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_beat_wstrb)) & 0xFFu);
    s_wr_beat_last_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_beat_last)) != 0;
    s_rd_beat_ready_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.rd_beat_ready)) != 0;
    s_wr_resp_ready_ = static_cast<std::uint64_t>(sim_.get_port_value(face_.wr_resp_ready)) != 0;
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedResponder<AW, IDW, DW, SW>::update_phase() {
    using namespace ch::interconnect::canonical;
    ++cycle_;

    // ① 先消费**此前已驱动**的响应握手（沿前快照）
    if (rd_valid_ && s_rd_beat_ready_) {
        if (rd_beat_idx_ == rd_len_) {
            rd_valid_ = false;  // 末拍已被接受
        } else {
            ++rd_beat_idx_;
        }
    }
    if (wr_resp_valid_ && s_wr_resp_ready_) {
        wr_resp_valid_ = false;
    }

    // ② 输入请求握手（只认**本拍实际驱动为高**的 ready）
    if (s_rd_req_valid_ && driven_rd_req_ready_ && !rd_valid_) {
        rd_addr_ = s_rd_req_addr_;
        rd_opcode_ = s_rd_req_opcode_;
        rd_size_log2_ = s_rd_req_size_;
        rd_burst_ = s_rd_req_burst_;
        rd_id_ = s_rd_req_id_;
        rd_len_ = s_rd_req_len_;
        rd_beat_idx_ = 0;
        rd_valid_ = true;
    }
    if (s_wr_addr_valid_ && driven_wr_addr_ready_) {
        have_addr_ = true;
        pend_.addr = s_wr_addr_addr_;
        pend_.opcode = s_wr_addr_opcode_;
        pend_.size_log2 = s_wr_addr_size_;
        pend_.burst = s_wr_addr_burst_;
        pend_.id = s_wr_addr_id_;
        pend_.len = s_wr_addr_len_;
    }
    if (s_wr_beat_valid_ && driven_wr_beat_ready_) {
        pending_beats_.push_back(WriteBeatRec{s_wr_beat_data_, s_wr_beat_wstrb_, s_wr_beat_last_});
        if (s_wr_beat_last_) beats_complete_ = true;
    }

    // ③ 写提交：地址与数据拍都齐 ⇒ 落字节 + 产生下一拍发出的保持型应答
    if (have_addr_ && beats_complete_ && !wr_resp_valid_) {
        ErrorRule rule{};
        std::uint64_t resp = kRespOkay;
        bool corrupt = false;
        if (match_rule(pend_.addr, pend_.opcode, pend_.burst, pend_.size_log2, pend_.len,
                       pend_.id, rule)) {
            resp = rule.resp;
            corrupt = rule.corrupt;
        } else if (!default_serviceable(true, pend_.opcode, pend_.burst, pend_.size_log2,
                                        pend_.len)) {
            resp = kRespSlaveErr;
        }
        if (resp == kRespOkay) {
            for (std::size_t k = 0; k < pending_beats_.size(); ++k) {
                const auto &b = pending_beats_[k];
                const std::uint64_t base =
                    beat_addr(pend_.addr, k, pend_.burst, pend_.size_log2);
                for (std::size_t i = 0; i < SW; ++i) {
                    if ((b.wstrb >> i) & 1u) {
                        storage_[byte_addr(base, i)] =
                            static_cast<std::uint8_t>((b.data >> (8 * i)) & 0xFFu);
                    }
                }
            }
        }
        wr_resp_resp_ = resp;
        wr_resp_corrupt_ = corrupt;
        wr_resp_id_ = pend_.id;
        wr_resp_valid_ = true;
        have_addr_ = false;
        beats_complete_ = false;
        pending_beats_.clear();
        pend_ = PendingWrite{};
    }
}

template <unsigned AW, unsigned IDW, unsigned DW, unsigned SW>
void MemMappedResponder<AW, IDW, DW, SW>::notify_reset() {
    // 复位沿：清在途 / 待发响应 / 配对缓冲；**保留字节存储内容**
    have_addr_ = false;
    beats_complete_ = false;
    pending_beats_.clear();
    pend_ = PendingWrite{};
    rd_valid_ = false;
    wr_resp_valid_ = false;
}

} // namespace ch::ch_verif
