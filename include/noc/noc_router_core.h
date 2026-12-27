#pragma once
// ────────────────────────────────────────────────────────────────
// noc/noc_router_core.h —— NocRouterCore<Payload, Route>（ADR-102 D4/D5）
//
// helper · 非 Component · 承载全部 router 逻辑：
//   · 每输入口 FIFO(2)（打包位向量 ch_uint<W_total> 避开 serialize 截断）
//   · wormhole：头 beat 入 FIFO 后读队首 dst → Route::select_port → 输出口包级锁
//   · framing 锁：next_locked = !last_fire & (locked | out_valid)
//   · hop-local RR：每输出口 ptr[o] 仅 last_fire 推进 (cur_owner+1) % kDEG
//   · pop_en[i] = drop_head[i] | OR_o(out_valid[o] & sel_owner[o]==i & out_ready[o])
//   · dst 越界（sel == kDropPort）⇒ 队首逐 beat drain，不占仲裁/锁/不发错误应答
//   · 复位清空 FIFO/锁/ptr；复位期 out_valid=0、in_ready=0
//   · 全驱动：无效拍 out_valid=0 且 out_payload=0（Route::Ports::drive_out 再清一次）
// ────────────────────────────────────────────────────────────────
#include "ch.hpp"
#include "chlib/stream.h"
#include "core/bool.h"
#include "core/bundle/bundle_layout.h"
#include "core/reg.h"
#include "core/uint.h"
#include "lnode/literal_ext.h"
#include "noc/route.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

namespace ch::noc {

using ch::core::bit_select;
using ch::core::bits;
using ch::core::ch_bool;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::get_bundle_layout;
using ch::core::get_bundle_width;
using ch::core::select;

// 编译期按字段名查 bundle 布局偏移（ADR-102 D4：dst/last 从打包位向量提取）
template <typename BundleT>
inline constexpr unsigned noc_bundle_field_offset(std::string_view name) {
    constexpr auto layout = get_bundle_layout<BundleT>();
    unsigned result = 0;
    bool found = false;
    std::apply(
        [&](const auto &...field_info) {
            (([&] {
                 if (!found && std::string_view(field_info.name) == name) {
                     result = field_info.offset;
                     found = true;
                 }
             }()),
             ...);
        },
        layout);
    return result;
}

template <typename Payload, typename Route>
struct NocRouterCore {
    using PortsT = typename Route::template Ports<Payload>;
    static constexpr unsigned kDEG = Route::kDEG;
    static constexpr unsigned kWTotal = get_bundle_width<Payload>();
    static constexpr unsigned kDstW = payload_dst_width_v<Payload>;
    static constexpr unsigned kSelW = Route::kSelW;
    static constexpr unsigned kDepth = 2;
    using PackT = ch_uint<kWTotal>;
    using FifoRes = chlib::StreamFifoResult<PackT, kDepth>;

    // round-robin 选择：从 ptr 起扫描，返回 sel 与 valid（纯组合 · 不写 ptr）
    template <unsigned N>
    static void rr_pick(const std::array<ch_bool, N> &req, const ch_uint<32> &ptr,
                        ch_uint<32> &sel, ch_bool &valid) {
        ch_bool found = ch_bool(false);
        ch_uint<32> chosen = ch_uint<32>(0_d);
        for (unsigned k = 0; k < N; ++k) {
            ch_uint<32> cand = ptr + ch_uint<32>(static_cast<uint64_t>(k));
            ch_uint<32> idx = select(cand >= ch_uint<32>(static_cast<uint64_t>(N)),
                                     cand - ch_uint<32>(static_cast<uint64_t>(N)),
                                     cand);
            for (unsigned i = 0; i < N; ++i) {
                ch_bool hit = (idx == ch_uint<32>(static_cast<uint64_t>(i))) & req[i];
                ch_bool take = !found & hit;
                chosen = select(take, ch_uint<32>(static_cast<uint64_t>(i)), chosen);
                found = found | take;
            }
        }
        sel = chosen;
        valid = found;
    }

    // 复位优先：next = rs ? init : expr（rst_n 低有效 ⇒ rs = !rst_n）
    template <typename R, typename I, typename E>
    static void setn(R &reg, I init, E expr, const ch_bool &rs) {
        (*reg)->next = select(rs, init, expr);
    }

    static void build(PortsT &ports, const ch_bool &rst_n_in, uint32_t node_id) {
        const ch_bool rst_n = ch_bool(rst_n_in.impl());
        const ch_bool rs = !rst_n;

        constexpr unsigned kDstOff = noc_bundle_field_offset<Payload>("dst");
        constexpr unsigned kLastOff = noc_bundle_field_offset<Payload>("last");
        static_assert(kDstOff + kDstW <= kWTotal, "noc_router: dst offset out of range");
        static_assert(kLastOff < kWTotal, "noc_router: last offset out of range");

        auto in_streams = ports.bind_in();
        std::array<ch_bool, kDEG> out_ready = ports.out_ready();

        // 1. 输入 FIFO(2)（flush = !rst_n ⇒ 复位清空，复位期 in_ready=0）
        std::vector<std::unique_ptr<FifoRes>> f(kDEG);
        for (unsigned i = 0; i < kDEG; ++i) {
            f[i] = std::make_unique<FifoRes>(
                chlib::stream_fifo<PackT, kDepth>(in_streams[i], rs));
        }

        // 2. 每输入队首解码（dst / last 提取 + Route 硬件选路）
        std::array<ch_bool, kDEG> fifo_valid;
        std::array<PackT, kDEG> head_payload;
        std::array<ch_uint<kDstW>, kDEG> head_dst;
        std::array<ch_bool, kDEG> head_last;
        std::array<ch_uint<kSelW>, kDEG> sel;
        std::array<ch_bool, kDEG> drop_head;
        for (unsigned i = 0; i < kDEG; ++i) {
            head_payload[i] = PackT(f[i]->pop_stream.payload.impl());
            fifo_valid[i] = ch_bool(f[i]->pop_stream.valid.impl());
            head_dst[i] = bits<kDstW>(head_payload[i], kDstOff);
            head_last[i] = ch_bool(bit_select(head_payload[i], kLastOff).impl());
            sel[i] = Route::select_port(node_id, i, head_dst[i]);
            drop_head[i] =
                fifo_valid[i] &
                (sel[i] == ch_uint<kSelW>(static_cast<uint64_t>(Route::kDropPort)));
        }

        // 3. 每输出口请求矩阵
        std::array<std::array<ch_bool, kDEG>, kDEG> req;
        for (unsigned o = 0; o < kDEG; ++o) {
            for (unsigned i = 0; i < kDEG; ++i) {
                req[o][i] = fifo_valid[i] & !drop_head[i] &
                            (sel[i] == ch_uint<kSelW>(static_cast<uint64_t>(o)));
            }
        }

        // 4. 状态寄存器（locked/owner/ptr · 初值 0 · rst_n 同步清零）
        std::vector<std::unique_ptr<ch_reg<ch_bool>>> locked(kDEG);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> owner(kDEG);
        std::vector<std::unique_ptr<ch_reg<ch_uint<32>>>> ptr(kDEG);
        for (unsigned o = 0; o < kDEG; ++o) {
            locked[o] = std::make_unique<ch_reg<ch_bool>>(ch_bool(false));
            owner[o] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
            ptr[o] = std::make_unique<ch_reg<ch_uint<32>>>(ch_uint<32>(0_d));
        }

        // 5. 输出仲裁 / framing 锁 / last_fire（保留环）
        std::array<ch_bool, kDEG> out_valid;
        std::array<PackT, kDEG> out_payload;
        std::array<ch_bool, kDEG> last_fire;
        std::array<ch_bool, kDEG> next_locked;
        std::array<ch_uint<32>, kDEG> cur_owner;
        for (unsigned o = 0; o < kDEG; ++o) {
            ch_uint<32> live_sel;
            ch_bool live_valid;
            rr_pick<kDEG>(req[o], ch_uint<32>((*ptr[o])), live_sel, live_valid);

            const ch_bool locked_o = ch_bool((*locked[o]));
            const ch_uint<32> owner_o = ch_uint<32>((*owner[o]));
            const ch_uint<32> cur = select(locked_o, owner_o, live_sel);
            cur_owner[o] = cur;

            ch_bool held_valid = ch_bool(false);
            ch_bool held_last = ch_bool(false);
            PackT held_payload = PackT(0_d);
            for (unsigned i = 0; i < kDEG; ++i) {
                const ch_bool is_i = (cur == ch_uint<32>(static_cast<uint64_t>(i)));
                held_valid = held_valid | (is_i & fifo_valid[i]);
                held_last = held_last | (is_i & head_last[i]);
                held_payload = select(is_i, head_payload[i], held_payload);
            }

            out_valid[o] = rst_n & select(locked_o, held_valid, live_valid);
            out_payload[o] = select(out_valid[o], held_payload, PackT(0_d));
            last_fire[o] = out_valid[o] & out_ready[o] & held_last;
            next_locked[o] = !last_fire[o] & (locked_o | out_valid[o]);
        }

        // 6. pop_en：drop drain 或本拍真正在该输出口送出的输入（胜者门控）
        std::array<ch_bool, kDEG> pop_en;
        for (unsigned i = 0; i < kDEG; ++i) {
            ch_bool en = drop_head[i];
            for (unsigned o = 0; o < kDEG; ++o) {
                en = en | (out_valid[o] &
                           (cur_owner[o] ==
                            ch_uint<32>(static_cast<uint64_t>(i))) &
                           out_ready[o]);
            }
            pop_en[i] = en;
        }

        // 7. 每 FIFO 恰一次 ready 接线（guard: verify_noc_ready_ownership.sh）
        for (unsigned i = 0; i < kDEG; ++i) {
            chlib::stream_fifo_connect_ready(*f[i], pop_en[i]);
        }

        // 8. 端口驱动（in_ready 仅由 FIFO 寄存 count / rst_n 派生；无效拍清零）
        std::array<ch_bool, kDEG> in_ready;
        for (unsigned i = 0; i < kDEG; ++i) {
            in_ready[i] = ch_bool(f[i]->push_stream.ready.impl());
        }
        ports.drive_in_ready(in_ready);
        ports.drive_out(out_valid, out_payload);

        // 9. 状态更新（仅时钟沿；复位清零）
        for (unsigned o = 0; o < kDEG; ++o) {
            const ch_uint<32> ptr_o = ch_uint<32>((*ptr[o]));
            const ch_uint<32> next_ptr_raw = cur_owner[o] + ch_uint<32>(1_d);
            const ch_uint<32> next_ptr =
                select(next_ptr_raw >= ch_uint<32>(static_cast<uint64_t>(kDEG)),
                       next_ptr_raw - ch_uint<32>(static_cast<uint64_t>(kDEG)),
                       next_ptr_raw);
            setn(locked[o], ch_bool(false), next_locked[o], rs);
            setn(owner[o], ch_uint<32>(0_d), cur_owner[o], rs);
            setn(ptr[o], ch_uint<32>(0_d),
                 select(last_fire[o], next_ptr, ptr_o), rs);
        }
    }
};

} // namespace ch::noc
