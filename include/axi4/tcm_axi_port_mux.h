/**
 * @file tcm_axi_port_mux.h
 * @brief 共享 AXI4 从口的 **2:1 单事务串行 mux**（ADR-084 D1 = B / D2 合同）
 *
 * ## 为什么需要它
 * I-TCM 被**取指**（`ICacheSync` 的 AXI4-full 读通道）与 **DMA**（boot 装载）共用
 * ⇒ ⇒ 两笔事务**天然串行**（ADR-084 Q2 = 不需要并发）⇒ ⇒ 用最小形态：2:1 串行 mux。
 * ⚠️ ID 路由（ADR-084 A 案）**无收益**：下游 `TcmAxiSlave` 单 outstanding ⇒ 内存侧没有路由对象。
 *
 * ## 合同（ADR-084 §2.3 · 五条，逐条可测）
 * 1. **grant 区间 = 首个有效握手 → 完成握手**：读 = `r_valid & r_ready & r_last`；
 *    写 = `bvalid & bready`。⚠️ **MUST NOT** 用 `w_last` 当代替完成条件
 *    （会在 B 响应前释放 ⇒ 另一侧插队 ⇒ 丢响应 / `bid` 中途变化）。
 * 2. **未授予侧双向 mask**：不转发其 `*_valid`，也不回送共享侧 `*_ready`
 *    （单向 mask ⇒ 双 master 幻影握手）。
 * 3. `rst_n`（低有效 · **在时钟沿生效**）+ 全部状态寄存器复位 pattern。
 * 4. **每 burst 轮转**：完成握手后 grant 转向另一侧（若其有请求）⇒ 不饿死任一侧。
 * 5. **停摆上界 = 1 个 burst**：grant 持到完成 ⇒ 被饿死的一侧最多等对面一个完整 burst；
 *    **不依赖 watchdog**（仓内无该设施 ⇒ 上界由 burst 长度有限保证，见 `design.md` §2.4）。
 *
 * ## 额外约束（本实现为了让「串行」**可判定**而加，`design.md` §2.5 登记）
 * - **地址通道只在整个 mux 空闲时接新请求**（`busy == false`）。在途期间不接第二笔 ——
 *   下游 `TcmAxiSlave` 本就单 outstanding / 读写串行，接了也只能排队。
 *   这同时消掉了「同一 master 在途期再发 AR 穿透到共享侧」这一类歧义。
 * - **同一 master 同拍发 AW 与 AR ⇒ 写优先**（`ar_valid_m1 = m1_ar_valid & !m1_aw_valid`）。
 *   DMA 是**单事务启动器**（不会同拍读+写），该规则只用于让「误用」有确定行为。
 *
 * ## 端口面
 * - **m0**（fetch）：**只读**（AR/R）—— 与 `ICacheSync` 的 11 根一一对应；
 * - **m1**（DMA）：**五通道**齐全（AW/W/B/AR/R）；
 * - **s**（shared）：五通道齐（fetch 不用写侧 ⇒ mux 只在授予 m1 且处于写模式时驱动）。
 */

#pragma once

#include "ch.hpp"
#include "component.h"

namespace axi4 {

using namespace ch::core;

template <unsigned ADDR_WIDTH = 32, unsigned DATA_WIDTH = 32, unsigned ID_WIDTH = 4>
class TcmAxiPortMux : public ch::Component {
public:
    __io(
        // ---- m0：fetch 侧（**只读**）----
        ch_in<ch_uint<ADDR_WIDTH>>  m0_ar_addr{"m0_ar_addr"};
        ch_in<ch_uint<ID_WIDTH>>    m0_ar_id{"m0_ar_id"};
        ch_in<ch_uint<4>>           m0_ar_len{"m0_ar_len"};
        ch_in<ch_uint<3>>           m0_ar_size{"m0_ar_size"};
        ch_in<ch_uint<2>>           m0_ar_burst{"m0_ar_burst"};
        ch_in<ch_bool>              m0_ar_valid{"m0_ar_valid"};
        ch_out<ch_bool>             m0_ar_ready{"m0_ar_ready"};
        ch_out<ch_uint<ID_WIDTH>>   m0_r_id{"m0_r_id"};
        ch_out<ch_uint<DATA_WIDTH>> m0_r_data{"m0_r_data"};
        ch_out<ch_uint<2>>          m0_r_resp{"m0_r_resp"};
        ch_out<ch_bool>             m0_r_last{"m0_r_last"};
        ch_out<ch_bool>             m0_r_valid{"m0_r_valid"};
        ch_in<ch_bool>              m0_r_ready{"m0_r_ready"};

        // ---- m1：DMA 侧（**五通道**）----
        ch_in<ch_uint<ADDR_WIDTH>>  m1_aw_addr{"m1_aw_addr"};
        ch_in<ch_uint<ID_WIDTH>>    m1_aw_id{"m1_aw_id"};
        ch_in<ch_uint<4>>           m1_aw_len{"m1_aw_len"};
        ch_in<ch_uint<3>>           m1_aw_size{"m1_aw_size"};
        ch_in<ch_uint<2>>           m1_aw_burst{"m1_aw_burst"};
        ch_in<ch_bool>              m1_aw_valid{"m1_aw_valid"};
        ch_out<ch_bool>             m1_aw_ready{"m1_aw_ready"};

        ch_in<ch_uint<DATA_WIDTH>>     m1_w_data{"m1_w_data"};
        ch_in<ch_uint<DATA_WIDTH / 8>> m1_w_strb{"m1_w_strb"};
        ch_in<ch_bool>                 m1_w_last{"m1_w_last"};
        ch_in<ch_bool>                 m1_w_valid{"m1_w_valid"};
        ch_out<ch_bool>                m1_w_ready{"m1_w_ready"};

        ch_out<ch_uint<ID_WIDTH>>   m1_b_id{"m1_b_id"};
        ch_out<ch_uint<2>>          m1_b_resp{"m1_b_resp"};
        ch_out<ch_bool>             m1_b_valid{"m1_b_valid"};
        ch_in<ch_bool>              m1_b_ready{"m1_b_ready"};

        ch_in<ch_uint<ADDR_WIDTH>>  m1_ar_addr{"m1_ar_addr"};
        ch_in<ch_uint<ID_WIDTH>>    m1_ar_id{"m1_ar_id"};
        ch_in<ch_uint<4>>           m1_ar_len{"m1_ar_len"};
        ch_in<ch_uint<3>>           m1_ar_size{"m1_ar_size"};
        ch_in<ch_uint<2>>           m1_ar_burst{"m1_ar_burst"};
        ch_in<ch_bool>              m1_ar_valid{"m1_ar_valid"};
        ch_out<ch_bool>             m1_ar_ready{"m1_ar_ready"};
        ch_out<ch_uint<ID_WIDTH>>   m1_r_id{"m1_r_id"};
        ch_out<ch_uint<DATA_WIDTH>> m1_r_data{"m1_r_data"};
        ch_out<ch_uint<2>>          m1_r_resp{"m1_r_resp"};
        ch_out<ch_bool>             m1_r_last{"m1_r_last"};
        ch_out<ch_bool>             m1_r_valid{"m1_r_valid"};
        ch_in<ch_bool>              m1_r_ready{"m1_r_ready"};

        // ---- s：共享侧（→ 下游 TcmAxiSlave）----
        ch_out<ch_uint<ADDR_WIDTH>>     s_aw_addr{"s_aw_addr"};
        ch_out<ch_uint<ID_WIDTH>>       s_aw_id{"s_aw_id"};
        ch_out<ch_uint<4>>              s_aw_len{"s_aw_len"};
        ch_out<ch_uint<3>>              s_aw_size{"s_aw_size"};
        ch_out<ch_uint<2>>              s_aw_burst{"s_aw_burst"};
        ch_out<ch_bool>                 s_aw_valid{"s_aw_valid"};
        ch_in<ch_bool>                  s_aw_ready{"s_aw_ready"};

        ch_out<ch_uint<DATA_WIDTH>>     s_w_data{"s_w_data"};
        ch_out<ch_uint<DATA_WIDTH / 8>> s_w_strb{"s_w_strb"};
        ch_out<ch_bool>                 s_w_last{"s_w_last"};
        ch_out<ch_bool>                 s_w_valid{"s_w_valid"};
        ch_in<ch_bool>                  s_w_ready{"s_w_ready"};

        ch_in<ch_uint<ID_WIDTH>>    s_b_id{"s_b_id"};
        ch_in<ch_uint<2>>           s_b_resp{"s_b_resp"};
        ch_in<ch_bool>              s_b_valid{"s_b_valid"};
        ch_out<ch_bool>             s_b_ready{"s_b_ready"};

        ch_out<ch_uint<ADDR_WIDTH>> s_ar_addr{"s_ar_addr"};
        ch_out<ch_uint<ID_WIDTH>>   s_ar_id{"s_ar_id"};
        ch_out<ch_uint<4>>          s_ar_len{"s_ar_len"};
        ch_out<ch_uint<3>>          s_ar_size{"s_ar_size"};
        ch_out<ch_uint<2>>          s_ar_burst{"s_ar_burst"};
        ch_out<ch_bool>             s_ar_valid{"s_ar_valid"};
        ch_in<ch_bool>              s_ar_ready{"s_ar_ready"};

        ch_in<ch_uint<ID_WIDTH>>    s_r_id{"s_r_id"};
        ch_in<ch_uint<DATA_WIDTH>>  s_r_data{"s_r_data"};
        ch_in<ch_uint<2>>           s_r_resp{"s_r_resp"};
        ch_in<ch_bool>              s_r_last{"s_r_last"};
        ch_in<ch_bool>              s_r_valid{"s_r_valid"};
        ch_out<ch_bool>             s_r_ready{"s_r_ready"};

        // ---- 复位（低有效 · 时钟沿生效）----
        // ⚠️ MUST 与下游 slave **同窗口**（ADR-084 §2.2）；未接线 = 读 0 = 永久复位
        ch_in<ch_bool>              rst_n{"rst_n"};
    )

    explicit TcmAxiPortMux(ch::Component* parent = nullptr,
                           const std::string& name = "tcm_axi_port_mux")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // =====================================================================
        // 仲裁状态（ADR-084 §2.3 ①③④）
        // =====================================================================
        ch_reg<ch_bool> busy{false, "mux_busy"};      // 有 burst 在途（grant 已给出）
        ch_reg<ch_bool> holder{false, "mux_holder"};  // busy 时 holder：0 = m0(fetch) · 1 = m1(DMA)
        ch_reg<ch_bool> wr_mode{false, "mux_wr"};     // 在途 burst 是写（= 首笔握手走 AW）
        // 轮转指针：= 「**上一笔**由谁完成」。初值 true（= 「上次是 m1」）⇒ **首笔优先 fetch**
        // （取指是延迟敏感路径；DMA 的 boot 装载本就是批处理，等一拍无代价）。
        ch_reg<ch_bool> last_m1{true, "mux_last_m1"};

        // ---- 各 master 本拍的「想要」----
        ch_bool ar_v_m0(io().m0_ar_valid.impl());
        // 同一 master 同拍 AW+AR ⇒ 写优先（见文件头「额外约束」）
        ch_bool ar_v_m1 = io().m1_ar_valid & !io().m1_aw_valid;
        ch_bool aw_v_m1(io().m1_aw_valid.impl());
        ch_bool want_m0 = ar_v_m0;
        ch_bool want_m1 = aw_v_m1 | ar_v_m1;

        // ---- 轮转：上一笔是谁，就让**另一侧**先得 ----
        // ⚠️ 只需算 pick_m1：空闲时 g1 = pick_m1，g0 = !g1（两侧互斥且至少一侧被选中）
        ch_bool prefer_m1 = !last_m1;
        ch_bool pick_m1 = !busy & want_m1 & (prefer_m1 | !want_m0);

        // busy 期间 grant 由 holder 决定（**不随 pick 漂移**）
        ch_bool g1 = select(busy, holder, pick_m1);
        ch_bool g0 = !g1;

        // =====================================================================
        // 转发（**双向 mask**）
        //   valid：只有授予侧能到达共享侧
        //   ready：只有授予侧能收到共享侧的 ready
        //   地址通道额外门控 `!busy`（在途期不接第二笔 —— 见文件头「额外约束」）
        // =====================================================================
        // ---- AR ----
        io().s_ar_valid <<= !busy & ((g0 & ar_v_m0) | (g1 & ar_v_m1));
        io().s_ar_addr  <<= select(g1, io().m1_ar_addr, io().m0_ar_addr);
        io().s_ar_id    <<= select(g1, io().m1_ar_id,   io().m0_ar_id);
        io().s_ar_len   <<= select(g1, io().m1_ar_len,  io().m0_ar_len);
        io().s_ar_size  <<= select(g1, io().m1_ar_size, io().m0_ar_size);
        io().s_ar_burst <<= select(g1, io().m1_ar_burst, io().m0_ar_burst);
        io().m0_ar_ready <<= !busy & g0 & io().s_ar_ready;
        io().m1_ar_ready <<= !busy & g1 & io().s_ar_ready;

        // ---- AW ----
        io().s_aw_valid <<= !busy & g1 & aw_v_m1;
        io().s_aw_addr  <<= io().m1_aw_addr;
        io().s_aw_id    <<= io().m1_aw_id;
        io().s_aw_len   <<= io().m1_aw_len;
        io().s_aw_size  <<= io().m1_aw_size;
        io().s_aw_burst <<= io().m1_aw_burst;
        io().m1_aw_ready <<= !busy & g1 & io().s_aw_ready;

        // ---- W（只有 m1 有；只在「授予 m1 且在写模式」时驱动）----
        // ⚠️ MUST 用**寄存态** `holder`（不是组合 grant `g1`）—— 见下方 R 通道的
        //    「组合环」说明（同一理由）。
        ch_bool w_grant = busy & wr_mode & holder;
        io().s_w_valid <<= w_grant & io().m1_w_valid;
        io().s_w_data  <<= io().m1_w_data;
        io().s_w_strb  <<= io().m1_w_strb;
        io().s_w_last  <<= io().m1_w_last;
        io().m1_w_ready <<= w_grant & io().s_w_ready;

        // ---- B ----
        io().m1_b_id    <<= io().s_b_id;
        io().m1_b_resp  <<= io().s_b_resp;
        io().m1_b_valid <<= w_grant & io().s_b_valid;
        io().s_b_ready  <<= w_grant & io().m1_b_ready;

        // ---- R（只有「授予方且在读模式」能收到）----
        // ⚠️⚠️ **MUST 用寄存态 `holder`，MUST NOT 用组合 grant `g0`/`g1`** ——
        //    否则**结构上**成环（拓扑排序直接报 `Cycle detected in IR graph`）：
        //      `ar_valid → pick_m1 → g1 → r_valid(mask) → r_fire → fill_complete
        //       → ready_now → miss_now → ar_issue → ar_valid`
        //    ⇒ 即：master 的 `r_valid` 若被组合 grant 门控 ⇒ ⇒ master 自己的
        //    「miss 判定」就经由 grant 回到自己的 `ar_valid` ⇒ ⇒ 环。
        //    ⇒ 而**地址通道**（AR/AW）用组合 grant 是**安全**的：master 的
        //    `ar_valid` → AR 握手只喂**寄存器**（`ar_active->next`）⇒ 不成环。
        //    ⇒ 语义等价性：`busy = 1` 时 `g1 == holder` ⇒ ⇒ 行为与改前**逐拍相同**。
        ch_bool r_grant_m0 = busy & !wr_mode & !holder;
        ch_bool r_grant_m1 = busy & !wr_mode & holder;
        io().m0_r_id    <<= io().s_r_id;
        io().m0_r_data  <<= io().s_r_data;
        io().m0_r_resp  <<= io().s_r_resp;
        io().m0_r_last  <<= io().s_r_last;
        io().m0_r_valid <<= r_grant_m0 & io().s_r_valid;
        io().m1_r_id    <<= io().s_r_id;
        io().m1_r_data  <<= io().s_r_data;
        io().m1_r_resp  <<= io().s_r_resp;
        io().m1_r_last  <<= io().s_r_last;
        io().m1_r_valid <<= r_grant_m1 & io().s_r_valid;
        io().s_r_ready  <<= (r_grant_m0 & io().m0_r_ready) |
                            (r_grant_m1 & io().m1_r_ready);

        // =====================================================================
        // grant 迁移（ADR-084 §2.3 ①④）
        // =====================================================================
        // 首个有效握手 = 共享侧确实收下了第一条地址通道（地址通道只因 !busy 而有效）
        ch_bool start = !busy & ((io().s_ar_valid & io().s_ar_ready) |
                                 (io().s_aw_valid & io().s_aw_ready));

        // 完成握手：读 = `r_valid & r_ready & r_last`；
        //           写 = `bvalid & bready`（**MUST NOT** 用 `w_last`）
        // ⚠️ 与上面的转发门控一致：只有被授予方确实在收 R/B 时，其 ready 才会到达 `s_*_ready`
        ch_bool rd_done = io().s_r_valid & io().s_r_ready & io().s_r_last;
        ch_bool wr_done = io().s_b_valid & io().s_b_ready;
        ch_bool done = busy & (rd_done | wr_done);

        // ⚠️ 复位**最外层**（否则 mid-burst 复位会被 start/done 压过）
        busy->next = select(!io().rst_n, ch_bool(false),
                            select(done, ch_bool(false),
                                   select(start, ch_bool(true), busy)));
        holder->next = select(!io().rst_n, ch_bool(false),
                              select(start, g1, holder));
        // 写模式 = 首笔握手走的是 AW（s_aw_valid 已被 g1 门控 ⇒ 等价于「授予 m1 且 AW 有效」）
        wr_mode->next = select(!io().rst_n, ch_bool(false),
                               select(start, g1 & io().s_aw_valid, wr_mode));
        // done 那一拍把「谁刚完成」写入轮转指针 ⇒ 下一笔（空闲拍）优先另一侧
        last_m1->next = select(!io().rst_n, ch_bool(true),
                               select(done, holder, last_m1));
    }
};

}  // namespace axi4
