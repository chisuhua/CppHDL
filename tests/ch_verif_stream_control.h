#pragma once
// tests/ch_verif_stream_control.h —— ADR-105 边界流族 · **控制面测试侧**设施（S3）
//
// 形态（design.md §5）：
//   · `PrevScriptState` —— 四字段（上拍计划值 + 握手状态 · **非**仿真回读）
//   · `SelectScript`     —— 纯值回调 `(cycle, PrevScriptState&) -> uint32_t`（只返回整数值）
//   · `SelectDriver`     —— `MemMappedBfm` 子类：`drive_phase()` 内调 `SelectScript` 并写 `select`
//
// ⚠️ 库内核**不接触 `select`**（ADR-105 D2）⇒ 本设施在**测试侧**。
// ⚠️ `SelectDriver` 只写 `select`（本角色唯一驱动的 `ch_in` 叶）⇒ 结构上不可能改 valid/payload。
#include "ch-verif/ch_verif_mem_mapped.h"

#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

namespace ch_verif_test {

/// 上拍的计划值与握手状态（**无** `Simulator&` ⇒ 脚本结构上无法回读仿真值）
struct PrevScriptState {
    std::uint64_t cycle = 0;
    std::uint32_t select_plan = 0;
    bool out_valid_prev = false;
    bool out_ready_prev = false;
};

/// 纯值回调：只返回整数值（本拍 select 计划值）
using SelectScript = std::function<std::uint32_t(std::uint64_t, const PrevScriptState &)>;

/// `select` 驱动者（测试侧 `MemMappedBfm` 子类 · 注册进同一 `MemMappedScheduler`）
template <typename SelectPortT>
class SelectDriver : public ch::ch_verif::MemMappedBfm {
public:
    /// `initial_plan` = 复位期与首拍的初值（design.md §5「初值 MUST 有定义」）
    SelectDriver(ch::Simulator &sim, SelectPortT &select_port, SelectScript script,
                 std::uint32_t initial_plan)
        : sim_(sim), select_port_(select_port), script_(std::move(script)), initial_(initial_plan) {
        try {
            bound_ids_.push_back(ch::ch_verif::detail::require_bindable(sim_, select_port_,
                                                                       "SelectDriver.select"));
            sim_.set_input_value(select_port_, initial_);
        } catch (...) {
            release_binding();
            throw;
        }
    }

    ~SelectDriver() override { release_binding(); }

    SelectDriver(const SelectDriver &) = delete;
    SelectDriver &operator=(const SelectDriver &) = delete;

    /// 上拍握手状态的两个**观测**入口（DUT `out_valid` / `out_ready`）；缺省 ⇒ 恒 false
    void set_handshake_observers(std::function<bool()> read_out_valid,
                                 std::function<bool()> read_out_ready) {
        read_out_valid_ = std::move(read_out_valid);
        read_out_ready_ = std::move(read_out_ready);
    }

    // ── BFM 相位 ────────────────────────────────────────────────────────
    void set_reset_state(bool active) override { in_reset_ = active; }

    void drive_phase() override {
        std::uint32_t v = initial_;
        if (!in_reset_ && script_) {
            v = script_(cycle_, prev_);
        }
        plan_next_ = v;
        sim_.set_input_value(select_port_, v);
    }

    void sample_phase() override {
        // 沿前采样（观测 DUT 输出侧握手状态 ⇒ 进 PrevScriptState）
        out_valid_now_ = read_out_valid_ ? read_out_valid_() : false;
        out_ready_now_ = read_out_ready_ ? read_out_ready_() : false;
    }

    void update_phase() override {
        ++cycle_;
        prev_.cycle = cycle_;
        prev_.select_plan = plan_next_;
        prev_.out_valid_prev = out_valid_now_;
        prev_.out_ready_prev = out_ready_now_;
    }

    void notify_reset() override {
        cycle_ = 0;
        prev_ = PrevScriptState{};
        plan_next_ = initial_;
        out_valid_now_ = false;
        out_ready_now_ = false;
    }

    bool idle() const override { return true; }

private:
    void release_binding() { ch::ch_verif::detail::unregister_bound(sim_, bound_ids_); }

    ch::Simulator &sim_;
    SelectPortT &select_port_;
    SelectScript script_;
    std::vector<std::uint32_t> bound_ids_;
    PrevScriptState prev_;
    std::uint32_t initial_ = 0;
    std::uint32_t plan_next_ = 0;
    std::uint64_t cycle_ = 0;
    bool in_reset_ = false;
    bool out_valid_now_ = false;
    bool out_ready_now_ = false;
    std::function<bool()> read_out_valid_;
    std::function<bool()> read_out_ready_;
};

}  // namespace ch_verif_test
