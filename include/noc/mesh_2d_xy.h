#pragma once
// ────────────────────────────────────────────────────────────────
// noc/mesh_2d_xy.h —— pilot Mesh2DXY<W,H>（ADR-102 D3）
//
// 约定：
//   · node_id(x,y) = y*W + x，地址空间 [0, W*H)
//   · DEG=5：0=本地(Local) 1=E 2=W 3=N 4=S
//   · XY 维序：dst_x>self.x→E；<→W；否则 dst_y>self.y→N；<→S；否则 Local
//   · 边界不 wrap；dst==本节点→Local；越界(dst>=W*H)→Drop
//   · kDstWidth = compute_idx_width(W*H)（1×1 => 1）
// ────────────────────────────────────────────────────────────────
#include "interconnect/canonical/packet_channel.h"
#include "noc/route.h"

#include <cstdint>

namespace ch::noc {

template <unsigned W, unsigned H>
struct Mesh2DXY {
    static_assert(W >= 1 && H >= 1, "noc-mesh: W>=1 && H>=1");

    static constexpr unsigned kW = W;
    static constexpr unsigned kH = H;
    static constexpr unsigned kNodeCount = W * H;
    static constexpr unsigned kDEG = 5;
    static constexpr unsigned kLocalPort = 0;
    static constexpr unsigned kDropPort = kDEG; // 合法下标 [0,kDEG) 之外
    static constexpr unsigned kDstWidth = compute_idx_width(kNodeCount);
    static constexpr unsigned kSelW = compute_idx_width(kDEG + 1);

    template <typename Payload>
    using Ports = RoutePorts<Payload, kDEG>;

    static_assert(kDEG == 5, "noc-mesh: DEG must be 5");
    static_assert(kDropPort == kDEG, "noc-mesh: kDropPort == kDEG");
    static_assert(kLocalPort < kDEG, "noc-mesh: kLocalPort < kDEG");
    static_assert(kDstWidth >= 1 && kDstWidth < 64, "noc-mesh: kDstWidth range");
    static_assert(static_cast<uint64_t>(kNodeCount) <= (uint64_t(1) << kDstWidth),
                  "NODE_COUNT_EXCEEDS_DST_W: kNodeCount must fit in kDstWidth");

    // node_id(x,y) = y*W+x
    static constexpr unsigned node_id_of(unsigned x, unsigned y) {
        return y * W + x;
    }
    static constexpr unsigned x_of(unsigned node_id) { return node_id % W; }
    static constexpr unsigned y_of(unsigned node_id) { return node_id / W; }

    // 宿主标量参考（纯整数 constexpr）
    static constexpr unsigned route_port(uint32_t node_id, unsigned /*in_port*/,
                                         uint64_t dst) {
        if (dst >= static_cast<uint64_t>(kNodeCount)) {
            return kDropPort;
        }
        const unsigned d = static_cast<unsigned>(dst);
        const unsigned sx = x_of(static_cast<unsigned>(node_id));
        const unsigned sy = y_of(static_cast<unsigned>(node_id));
        const unsigned dx = x_of(d);
        const unsigned dy = y_of(d);
        if (dx > sx) {
            return (sx + 1 < W) ? 1u : kDropPort; // E
        }
        if (dx < sx) {
            return (sx > 0) ? 2u : kDropPort; // W
        }
        if (dy > sy) {
            return (sy + 1 < H) ? 3u : kDropPort; // N
        }
        if (dy < sy) {
            return (sy > 0) ? 4u : kDropPort; // S
        }
        return kLocalPort; // 本节点
    }

    // 硬件选择（纯 select/==/位选；禁 if(dst...) 控制流与整数强转）
    static ch_uint<kSelW> select_port(uint32_t node_id_u32, unsigned /*in_port*/,
                                      ch_uint<kDstWidth> dst) {
        const ch_uint<kDstWidth> node =
            ch_uint<kDstWidth>(static_cast<uint64_t>(node_id_u32));

        // sx = node % W, sy = node / W, dx = dst % W, dy = dst / W
        // 用纯比较/减法实现坐标分解（W/H 为小编译期常量；展开为比较链避免 / % 硬件算子陷阱）
        ch_uint<kDstWidth> sx = ch_uint<kDstWidth>(0_d);
        ch_uint<kDstWidth> sy = ch_uint<kDstWidth>(0_d);
        ch_uint<kDstWidth> dx = ch_uint<kDstWidth>(0_d);
        ch_uint<kDstWidth> dy = ch_uint<kDstWidth>(0_d);
        // 计算 sx,sy,dx,dy via constexpr-unrolled select 链（节点/目标均 < W*H）
        for (unsigned yy = 0; yy < H; ++yy) {
            for (unsigned xx = 0; xx < W; ++xx) {
                const unsigned id = yy * W + xx;
                const ch_bool is_self = (node == ch_uint<kDstWidth>(static_cast<uint64_t>(id)));
                const ch_bool is_dst = (dst == ch_uint<kDstWidth>(static_cast<uint64_t>(id)));
                sx = select(is_self, ch_uint<kDstWidth>(static_cast<uint64_t>(xx)), sx);
                sy = select(is_self, ch_uint<kDstWidth>(static_cast<uint64_t>(yy)), sy);
                dx = select(is_dst, ch_uint<kDstWidth>(static_cast<uint64_t>(xx)), dx);
                dy = select(is_dst, ch_uint<kDstWidth>(static_cast<uint64_t>(yy)), dy);
            }
        }

        // 2 幂节点数时 kNodeCount == 2^kDstWidth，编码常量会被截断成 0 ⇒
        // 该情形全部编码合法（oob 恒 false），必须按编译期分支取常量。
        const ch_bool oob =
            (kNodeCount == (1u << kDstWidth))
                ? ch_bool(false)
                : (dst >= ch_uint<kDstWidth>(static_cast<uint64_t>(kNodeCount)));
        const unsigned self_x = x_of(node_id_u32);
        const unsigned self_y = y_of(node_id_u32);
        const ch_bool eq_x = (dx == sx);
        // 本节点坐标是宿主常量（node_id）⇒ 边界方向上的比较恒假，直接用字面 false
        // （避免 Verilator UNSIGNED / CMPCONST 常量比较警告）。
        const ch_bool gt_x = (self_x + 1 < W) ? (dx > sx) : ch_bool(false);
        const ch_bool lt_x = (self_x > 0) ? (dx < sx) : ch_bool(false);
        const ch_bool gt_y = (self_y + 1 < H) ? (dy > sy) : ch_bool(false);
        const ch_bool lt_y = (self_y > 0) ? (dy < sy) : ch_bool(false);

        const ch_bool has_e = ch_bool((self_x + 1) < W);
        const ch_bool has_w = ch_bool(self_x > 0);
        const ch_bool has_n = ch_bool((self_y + 1) < H);
        const ch_bool has_s = ch_bool(self_y > 0);

        const ch_uint<kSelW> p_local = ch_uint<kSelW>(static_cast<uint64_t>(kLocalPort));
        const ch_uint<kSelW> p_e = ch_uint<kSelW>(1_d);
        const ch_uint<kSelW> p_w = ch_uint<kSelW>(2_d);
        const ch_uint<kSelW> p_n = ch_uint<kSelW>(3_d);
        const ch_uint<kSelW> p_s = ch_uint<kSelW>(4_d);
        const ch_uint<kSelW> p_drop = ch_uint<kSelW>(static_cast<uint64_t>(kDropPort));

        // XY 维序：先 X 再 Y 再 local
        ch_uint<kSelW> r = p_local;
        r = select(eq_x & lt_y, select(has_s, p_s, p_drop), r);
        r = select(eq_x & gt_y, select(has_n, p_n, p_drop), r);
        r = select(lt_x, select(has_w, p_w, p_drop), r);
        r = select(gt_x, select(has_e, p_e, p_drop), r);
        r = select(oob, p_drop, r);
        return r;
    }
};

} // namespace ch::noc
