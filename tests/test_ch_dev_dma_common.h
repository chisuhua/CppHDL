// tests/test_ch_dev_dma_common.h
//
// ch-dev DMA（ChDma）判据共用助手：
//   · 复用 `test_ch_dev_periph_common.h` 的 `up` 面驱动（bus_read_ok / bus_write_ok / reset）
//   · 直连 `down` harness（测试侧从端应答模型 · 手推期望 · 单 outstanding）
// ⚠ 测试注释不写带 `rst_n` 的组件类名（用「DMA 本体」角色名）以避免护栏文本误判。

#pragma once

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"
#include "dual_backend_fixture.h"
#include "test_ch_dev_periph_common.h"
#include "ch-dev/peripherals/ch_dma.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"

#include <cstdint>
#include <map>
#include <vector>

namespace ch_test_dma {

using namespace ch::core;
using namespace ch::interconnect::canonical;
using ch_test_periph::pv;

inline constexpr unsigned kAW = 32;
inline constexpr unsigned kIDW = 4;
inline constexpr unsigned kDW = 32;
inline constexpr unsigned kSW = 4;
inline constexpr uint64_t kBase = 0x4000'0000ull;
inline constexpr unsigned kSize = 0x1000;
inline constexpr unsigned kMBL = 4;

// STATUS 位（`{27'b0, irq, error, done, busy}`）
inline constexpr uint64_t kStBusy = 0x1;
inline constexpr uint64_t kStDone = 0x2;
inline constexpr uint64_t kStError = 0x4;
inline constexpr uint64_t kStIrq = 0x8;

using Dma = ch::ch_dev::ChDma<kAW, kIDW, kDW, kSW, kMBL, kBase, kSize>;
using DmaMbl1 = ch::ch_dev::ChDma<kAW, kIDW, kDW, kSW, 1, kBase, kSize>;
using DmaMbl3 = ch::ch_dev::ChDma<kAW, kIDW, kDW, kSW, 3, kBase, kSize>;
using DmaMbl16 = ch::ch_dev::ChDma<kAW, kIDW, kDW, kSW, 16, kBase, kSize>;

/// 直连 `down` 端口的一次拍事件记录
struct DownBeat {
    bool rd_req_fire = false;
    uint64_t rd_addr = 0, rd_opcode = 0, rd_size = 0, rd_len = 0, rd_burst = 0,
             rd_id = 0;
    bool wr_addr_fire = false;
    uint64_t wr_addr = 0, wr_opcode = 0, wr_size = 0, wr_len = 0,
             wr_burst = 0, wr_id = 0;
    bool wr_beat_fire = false;
    uint64_t wr_data = 0, wr_wstrb = 0;
    bool wr_last = false;
    bool rd_beat_fire = false;
    bool wr_resp_fire = false;
    bool rd_req_valid = false;
    bool wr_addr_valid = false;
    bool wr_beat_valid = false;
    uint64_t rd_req_addr = 0, wr_addr_addr = 0;
};

/// 直连 `down` 从端应答模型（测试侧 · 不新增库 helper）
template <typename IoT>
struct DownSlave {
    ch::Simulator &sim;
    IoT &io;

    // ── 可调旋钮（逐用例设定）────────────────────────────────────────────
    bool rd_req_ready = true;
    bool wr_addr_ready = true;
    bool wr_beat_ready = true;
    int rd_req_delay = 0;  // 接受 rd_req 前 loss of ready 的拍数
    int wr_addr_delay = 0;
    int wr_beat_delay = 0;
    int rd_beat_delay = 0;  // 发出 rd_beat 前等待拍数
    int wr_resp_delay = 0;

    // 读响应默认值（被 per-address 规则覆盖）
    uint64_t rd_resp = kRespOkay;
    bool rd_corrupt = false;
    uint64_t rd_resp_id = 0;
    // 写响应默认值
    uint64_t wr_resp = kRespOkay;
    bool wr_corrupt = false;
    uint64_t wr_resp_id = 0;

    struct Rule {
        uint64_t addr = 0;
        uint64_t resp = kRespOkay;
        bool corrupt = false;
        uint64_t id = 0;
        bool last = true;
        bool last0_then_last1 = false;  // 先给 last=0 异常拍再续发 last=1
        bool consume = true;
        bool used = false;
    };
    std::vector<Rule> rd_rules;
    std::vector<Rule> wr_rules;

    // stray 注入（IDLE 期非预期响应；注入 1 拍后被消费即清）
    int stray_rd_beats = 0;
    int stray_wr_resps = 0;

    // 地址 → 字（读源 / 写落点）
    std::map<uint64_t, uint32_t> mem;

    // 累计计数（每条用例可读）
    uint64_t rd_req_count = 0;
    uint64_t wr_addr_count = 0;
    uint64_t wr_beat_count = 0;
    uint64_t rd_beat_consumed = 0;
    uint64_t wr_resp_consumed = 0;
    std::vector<uint64_t> rd_req_addrs;
    std::vector<uint64_t> wr_addr_addrs;
    std::vector<uint64_t> rd_req_opcodes;
    std::vector<uint64_t> wr_addr_opcodes;
    std::vector<uint64_t> rd_req_sizes;
    std::vector<uint64_t> wr_beat_wstrbs;
    std::vector<bool> wr_beat_lasts;
    std::vector<uint64_t> wr_beat_datas;
    std::vector<uint64_t> rd_beat_resps;
    std::vector<uint64_t> wr_resp_resps;
    std::vector<uint64_t> rd_req_ids;
    std::vector<uint64_t> wr_addr_ids;

    // 内部状态
    bool rd_pending = false;
    uint64_t rd_pending_addr = 0;
    int rd_beat_wait = 0;
    bool rd_second_beat = false;  // last0_then_last1 的第二拍
    bool wr_addr_pending = false;
    bool wr_beat_done = false;
    bool wr_resp_pending = false;
    uint64_t wr_pending_addr = 0;
    int wr_resp_wait = 0;
    int rd_req_wait = 0;
    int wr_addr_wait = 0;
    int wr_beat_wait = 0;

    DownSlave(ch::Simulator &s, IoT &i) : sim(s), io(i) {}

    void add_rd_rule(uint64_t addr, uint64_t resp = kRespSlaveErr,
                     uint64_t id = 0, bool corrupt = false, bool last = true,
                     bool last0_then_last1 = false) {
        Rule r;
        r.addr = addr;
        r.resp = resp;
        r.id = id;
        r.corrupt = corrupt;
        r.last = last;
        r.last0_then_last1 = last0_then_last1;
        rd_rules.push_back(r);
    }

    void add_wr_rule(uint64_t addr, uint64_t resp = kRespSlaveErr,
                     uint64_t id = 0, bool corrupt = false) {
        Rule r;
        r.addr = addr;
        r.resp = resp;
        r.id = id;
        r.corrupt = corrupt;
        wr_rules.push_back(r);
    }

    /// 清除累计计数 / 规则 / 状态（同一 DUT 上跑多条子场景用；不清 `mem`）
    void clear_state() {
        rd_req_count = wr_addr_count = wr_beat_count = 0;
        rd_beat_consumed = wr_resp_consumed = 0;
        rd_req_addrs.clear();
        wr_addr_addrs.clear();
        rd_req_opcodes.clear();
        wr_addr_opcodes.clear();
        rd_req_sizes.clear();
        wr_beat_wstrbs.clear();
        wr_beat_lasts.clear();
        wr_beat_datas.clear();
        rd_beat_resps.clear();
        wr_resp_resps.clear();
        rd_req_ids.clear();
        wr_addr_ids.clear();
        rd_rules.clear();
        wr_rules.clear();
        rd_pending = false;
        rd_second_beat = false;
        wr_addr_pending = false;
        wr_beat_done = false;
        wr_resp_pending = false;
        rd_beat_wait = wr_resp_wait = rd_req_wait = wr_addr_wait = wr_beat_wait = 0;
        rd_rule_now = nullptr;
        wr_rule_now = nullptr;
        rd_req_ready = true;
        wr_addr_ready = true;
        wr_beat_ready = true;
        rd_req_delay = wr_addr_delay = wr_beat_delay = rd_beat_delay = wr_resp_delay = 0;
        rd_resp = kRespOkay;
        rd_corrupt = false;
        rd_resp_id = 0;
        wr_resp = kRespOkay;
        wr_corrupt = false;
        wr_resp_id = 0;
        stray_rd_beats = 0;
        stray_wr_resps = 0;
    }

    uint32_t word_at(uint64_t addr) const {
        auto it = mem.find(addr);
        return it == mem.end() ? uint32_t(0) : it->second;
    }

    Rule *find_rule(std::vector<Rule> &rules, uint64_t addr) {
        for (auto &r : rules) {
            if (r.used) continue;
            if (r.addr != addr) continue;
            return &r;
        }
        return nullptr;
    }

    // 本拍命中的规则（供握手后 consume）
    Rule *rd_rule_now = nullptr;
    Rule *wr_rule_now = nullptr;

    /// 推进一拍（驱动从端 → eval → 采样 DUT 输出 → tick → 更新状态）
    DownBeat step() {
        auto &d = io.down;

        // ── 本拍从端输出 ─────────────────────────────────────────────────
        const bool rd_ready_now = rd_req_ready && rd_req_wait <= 0;
        sim.set_input_value(d.rd_req_ready, rd_ready_now ? 1 : 0);
        const bool wr_addr_ready_now = wr_addr_ready && wr_addr_wait <= 0;
        sim.set_input_value(d.wr_addr_ready, wr_addr_ready_now ? 1 : 0);
        const bool wr_beat_ready_now = wr_beat_ready && wr_beat_wait <= 0;
        sim.set_input_value(d.wr_beat_ready, wr_beat_ready_now ? 1 : 0);

        // 读响应
        bool beat_valid_now = false;
        uint64_t beat_data = 0, beat_resp = kRespOkay, beat_id = 0;
        bool beat_corrupt = false, beat_last = true;
        if (rd_pending && rd_beat_wait <= 0) {
            beat_valid_now = true;
            beat_data = word_at(rd_pending_addr);
            beat_resp = rd_resp;
            beat_id = rd_resp_id;
            beat_corrupt = rd_corrupt;
            beat_last = true;
            rd_rule_now = find_rule(rd_rules, rd_pending_addr);
            if (rd_rule_now != nullptr) {
                beat_resp = rd_rule_now->resp;
                beat_corrupt = rd_rule_now->corrupt;
                beat_id = rd_rule_now->id;
                beat_last = rd_rule_now->last;
                if (rd_rule_now->last0_then_last1) {
                    beat_last = rd_second_beat;
                }
            }
        } else if (!rd_pending && stray_rd_beats > 0) {
            beat_valid_now = true;
            beat_data = 0xDEADu;
            beat_resp = kRespOkay;
            beat_last = true;
        }
        sim.set_input_value(d.rd_beat_valid, beat_valid_now ? 1 : 0);
        sim.set_input_value(d.rd_beat_data, beat_data);
        sim.set_input_value(d.rd_beat_resp, beat_resp);
        sim.set_input_value(d.rd_beat_corrupt, beat_corrupt ? 1 : 0);
        sim.set_input_value(d.rd_beat_id, beat_id);
        sim.set_input_value(d.rd_beat_last, beat_last ? 1 : 0);

        // 写响应
        bool wr_resp_valid_now = false;
        uint64_t wr_resp_code = wr_resp, wr_resp_id_v = wr_resp_id;
        bool wr_resp_corrupt_v = wr_corrupt;
        if (wr_resp_pending && wr_resp_wait <= 0) {
            wr_resp_valid_now = true;
            wr_rule_now = find_rule(wr_rules, wr_pending_addr);
            if (wr_rule_now != nullptr) {
                wr_resp_code = wr_rule_now->resp;
                wr_resp_corrupt_v = wr_rule_now->corrupt;
                wr_resp_id_v = wr_rule_now->id;
            }
        } else if (!wr_resp_pending && stray_wr_resps > 0) {
            wr_resp_valid_now = true;
            wr_resp_code = kRespOkay;
        }
        sim.set_input_value(d.wr_resp_valid, wr_resp_valid_now ? 1 : 0);
        sim.set_input_value(d.wr_resp_resp, wr_resp_code);
        sim.set_input_value(d.wr_resp_corrupt, wr_resp_corrupt_v ? 1 : 0);
        sim.set_input_value(d.wr_resp_id, wr_resp_id_v);

        sim.eval_combinational();

        // ── 采样 DUT 输出（沿前）────────────────────────────────────────
        DownBeat ev;
        ev.rd_req_valid = pv(sim, d.rd_req_valid) == 1;
        ev.rd_req_addr = pv(sim, d.rd_req_addr);
        ev.rd_req_fire = ev.rd_req_valid && rd_ready_now;
        ev.rd_addr = pv(sim, d.rd_req_addr);
        ev.rd_opcode = pv(sim, d.rd_req_opcode);
        ev.rd_size = pv(sim, d.rd_req_size);
        ev.rd_len = pv(sim, d.rd_req_len);
        ev.rd_burst = pv(sim, d.rd_req_burst);
        ev.rd_id = pv(sim, d.rd_req_id);

        ev.wr_addr_valid = pv(sim, d.wr_addr_valid) == 1;
        ev.wr_addr_addr = pv(sim, d.wr_addr_addr);
        ev.wr_addr_fire = ev.wr_addr_valid && wr_addr_ready_now;
        ev.wr_addr = pv(sim, d.wr_addr_addr);
        ev.wr_opcode = pv(sim, d.wr_addr_opcode);
        ev.wr_size = pv(sim, d.wr_addr_size);
        ev.wr_len = pv(sim, d.wr_addr_len);
        ev.wr_burst = pv(sim, d.wr_addr_burst);
        ev.wr_id = pv(sim, d.wr_addr_id);

        ev.wr_beat_valid = pv(sim, d.wr_beat_valid) == 1;
        ev.wr_beat_fire = ev.wr_beat_valid && wr_beat_ready_now;
        ev.wr_data = pv(sim, d.wr_beat_data);
        ev.wr_wstrb = pv(sim, d.wr_beat_wstrb);
        ev.wr_last = pv(sim, d.wr_beat_last) == 1;

        ev.rd_beat_fire = beat_valid_now && pv(sim, d.rd_beat_ready) == 1;
        ev.wr_resp_fire = wr_resp_valid_now && pv(sim, d.wr_resp_ready) == 1;

        // ── 状态更新 ─────────────────────────────────────────────────────
        if (rd_req_wait > 0) --rd_req_wait;
        if (wr_addr_wait > 0) --wr_addr_wait;
        if (wr_beat_wait > 0) --wr_beat_wait;
        if (rd_beat_wait > 0) --rd_beat_wait;
        if (wr_resp_wait > 0) --wr_resp_wait;

        if (ev.rd_req_fire) {
            ++rd_req_count;
            rd_req_addrs.push_back(ev.rd_addr);
            rd_req_opcodes.push_back(ev.rd_opcode);
            rd_req_sizes.push_back(ev.rd_size);
            rd_req_ids.push_back(ev.rd_id);
            rd_pending = true;
            rd_pending_addr = ev.rd_addr;
            rd_beat_wait = rd_beat_delay;
            rd_second_beat = false;
            rd_req_wait = rd_req_delay;
        }
        if (ev.rd_beat_fire) {
            ++rd_beat_consumed;
            rd_beat_resps.push_back(beat_resp);
            if (rd_pending) {
                // 若该拍不是 last（last0_then_last1 第一拍）⇒ 保持 pending 发第二拍
                if (!beat_last) {
                    rd_second_beat = true;
                    rd_beat_wait = rd_beat_delay;
                } else {
                    rd_pending = false;
                    rd_second_beat = false;
                    if (rd_rule_now != nullptr) {
                        if (rd_rule_now->consume) rd_rule_now->used = true;
                        rd_rule_now = nullptr;
                    }
                }
            } else if (stray_rd_beats > 0) {
                --stray_rd_beats;
            }
        }
        if (ev.wr_addr_fire) {
            ++wr_addr_count;
            wr_addr_addrs.push_back(ev.wr_addr);
            wr_addr_opcodes.push_back(ev.wr_opcode);
            wr_addr_ids.push_back(ev.wr_id);
            wr_addr_pending = true;
            wr_beat_done = false;
            wr_pending_addr = ev.wr_addr;
            wr_beat_wait = wr_beat_delay;
            wr_addr_wait = wr_addr_delay;
        }
        if (ev.wr_beat_fire) {
            ++wr_beat_count;
            wr_beat_datas.push_back(ev.wr_data);
            wr_beat_wstrbs.push_back(ev.wr_wstrb);
            wr_beat_lasts.push_back(ev.wr_last);
            if (ev.wr_last) {
                mem[ev.wr_addr] = static_cast<uint32_t>(ev.wr_data);
                wr_addr_pending = false;
                wr_beat_done = true;
                wr_resp_pending = true;
                wr_resp_wait = wr_resp_delay;
            }
        }
        if (ev.wr_resp_fire) {
            ++wr_resp_consumed;
            wr_resp_resps.push_back(wr_resp_code);
            if (wr_resp_pending) {
                wr_resp_pending = false;
                if (wr_rule_now != nullptr) {
                    if (wr_rule_now->consume) wr_rule_now->used = true;
                    wr_rule_now = nullptr;
                }
            } else if (stray_wr_resps > 0) {
                --stray_wr_resps;
            }
        }

        sim.tick();
        return ev;
    }

    /// 推进直到条件成立或超过 max_cycles；返回是否成立
    template <typename Fn>
    bool run_until(Fn &&done, int max_cycles = 2000) {
        for (int i = 0; i < max_cycles; ++i) {
            if (done()) return true;
            step();
        }
        return done();
    }
};

template <typename IoT>
DownSlave<IoT> make_down_slave(ch::Simulator &sim, IoT &io) {
    return DownSlave<IoT>(sim, io);
}

// ── `valid` 组合 fanin 判据（沿用 test_ch_cache 的遍历器口径）──────────────
// 从 valid 节点走组合 fanin（`src()`）：
//   · 遇 type_reg / type_mem / type_clock / type_reset / type_lit ⇒ 停
//   · type_input ⇒ 穿透 driver（无 driver = 顶层输入 ⇒ terminal input）
//   · 其它组合节点 ⇒ 继续遍历其 src
inline void collect_comb_inputs(ch::core::lnodeimpl *root,
                                std::vector<ch::core::lnodeimpl *> &inputs) {
    std::vector<ch::core::lnodeimpl *> visited;
    std::vector<ch::core::lnodeimpl *> stack;
    if (root) stack.push_back(root);
    while (!stack.empty()) {
        ch::core::lnodeimpl *n = stack.back();
        stack.pop_back();
        if (!n) continue;
        bool seen = false;
        for (auto *v : visited) {
            if (v == n) {
                seen = true;
                break;
            }
        }
        if (seen) continue;
        visited.push_back(n);
        const auto t = n->type();
        if (t == ch::core::lnodetype::type_reg ||
            t == ch::core::lnodetype::type_mem ||
            t == ch::core::lnodetype::type_clock ||
            t == ch::core::lnodetype::type_reset ||
            t == ch::core::lnodetype::type_lit) {
            continue;
        }
        if (t == ch::core::lnodetype::type_input) {
            auto *inp = dynamic_cast<ch::core::inputimpl *>(n);
            ch::core::lnodeimpl *drv = inp ? inp->driver() : nullptr;
            if (drv) {
                stack.push_back(drv);
            } else {
                inputs.push_back(n);
            }
            continue;
        }
        if (t == ch::core::lnodetype::type_mem_read_port ||
            t == ch::core::lnodetype::type_mem_write_port) {
            continue;
        }
        for (std::uint32_t i = 0; i < n->num_srcs(); ++i) {
            if (auto *s = n->src(i)) stack.push_back(s);
        }
    }
}

inline bool valid_fanin_hits_any(
    ch::core::lnodeimpl *valid,
    const std::vector<ch::core::lnodeimpl *> &ready_nodes) {
    std::vector<ch::core::lnodeimpl *> inputs;
    collect_comb_inputs(valid, inputs);
    for (auto *t : ready_nodes) {
        for (auto *n : inputs) {
            if (n == t) return true;
        }
    }
    return false;
}

/// 把 `up` 与 `down` 输入面都置于空闲确定值（reset 前调用）
template <typename IoT>
void dma_idle(ch::Simulator &sim, IoT &io) {
    ch_test_periph::idle(sim, io);
    auto &d = io.down;
    sim.set_input_value(d.rd_req_ready, 0);
    sim.set_input_value(d.rd_beat_data, 0);
    sim.set_input_value(d.rd_beat_resp, kRespOkay);
    sim.set_input_value(d.rd_beat_corrupt, 0);
    sim.set_input_value(d.rd_beat_id, 0);
    sim.set_input_value(d.rd_beat_last, 0);
    sim.set_input_value(d.rd_beat_valid, 0);
    sim.set_input_value(d.wr_addr_ready, 0);
    sim.set_input_value(d.wr_beat_ready, 0);
    sim.set_input_value(d.wr_resp_resp, kRespOkay);
    sim.set_input_value(d.wr_resp_corrupt, 0);
    sim.set_input_value(d.wr_resp_id, 0);
    sim.set_input_value(d.wr_resp_valid, 0);
}

} // namespace ch_test_dma
