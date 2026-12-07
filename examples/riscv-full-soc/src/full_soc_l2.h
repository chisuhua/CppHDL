// examples/riscv-full-soc/src/full_soc_l2.h
//
// **SoC 级 L2**（write-through · 无 dirty · 16 B 行 · 单 outstanding）—— change
// `rv32i-full-l2-dram-2026-12` · **b2/b3** 批 · ADR-086 **D2 / D3**
//
// ## 为什么是**新写**的（ADR-086 D4）
//
// ⚠️ **MUST NOT** 复用核内组件（`ICacheSync` / `DCacheSync`）⇒ ⇒ 本组件是**独立**实现；
// 只用库层 AXI / `ch_mem` / 组合子（ADR-086 D4 的允许清单）⇒ ⇒ 落点 = **example-local**
// （`examples/riscv-full-soc/src/`）⇒ ⇒ **公开面零增长**（与既有的
// `full_soc_interconnect_map.h` / `soc_trace_counter.h` 同型）。
//
// ## 参数（Q3 定案 · `design.md §3.1`）
//
// | 参数 | 值 | 依据 |
// |---|---|---|
// | 行大小 | **16 B**（4 × 32 bit）| ADR-086 **D3**（与 L1 一致 ⇒ L2 侧**不再切 burst**）|
// | L2 数据容量 | **16 KiB**（1024 行）| Q3（= 段大小 ⇒ **段内无冲突** ⇒ 无替换）|
// | 相联度 | **1（直接映射）** | Q3 |
// | 写策略 | **write-through · 无 dirty** | ADR-086 **D3** |
// | 下游 | **私有直连 DRAM**（不经互连 m2/m3）| ADR-086 **D2** |
// | 在途 | **单 outstanding**（写 / 读互斥）| ADR-086 **D2** |
//
// ## ⚠️ **tag 为何被省略**（**派生**结论 · 非新决策）
//
// 设计（`design.md §3.1`）写的是「索引 = 段内偏移[13:4] · tag = `addr[31:14]`」⇒ ⇒ 但
// **段大小 == L2 容量**（都是 16 KiB）⇒ ⇒ 段内**每一行**都**唯一**映射到一个索引
// ⇒ ⇒ `addr[31:14]` 在段内**恒定** ⇒ ⇒ **显式 tag 无判别力** ⇒ ⇒ 实现里只保留
// 「{valid, gen}」两 bit 状态 ⇒ ⇒ **不手写 tag**（禁冗余状态）。
//
// ## 「gen」= 复位代（**陈旧行失效**的唯一机制）
//
// `ch_mem` **无法被复位** ⇒ ⇒ 「行是否有效」**不能**存在 `ch_mem` 里（复位不会清它）
// ⇒ ⇒ 本组件用**复位自增的代计数** `gen`：
//   · `gen` 是寄存器，复位期间（`rst_n = 0`）**每拍自增** ⇒ ⇒ 复位后 `gen` 必变；
//   · 每行的 stamp = `{valid, gen}` ⇒ ⇒ **复位前**写的行，其 `gen` 与当前 `gen` 不等
//     ⇒ ⇒ **自动失效** ⇒ ⇒ 装载期（`ext_rst = 1` ⇒ L2 处于复位）直写 DRAM 记忆体
//     ⇒ ⇒ 装载后**不存在陈旧行**（ADR-086 **D2 / V9**）⇒ ⇒ **无需**「清 tag」的额外端口。
//
// ## 上游 AXI4 语义（**最小正确集**）
//
// · 只支持 **INCR**（`burst = 01`）与 **4 byte**（`size = 2`）——与 RV32I 的 D-L1 一致；
// · **写**：AW 握手后逐拍收 W ⇒ **逐拍写穿**到 DRAM ⇒ ⇒ 末拍被接受后**下一拍**才拉 `bvalid`
//   ⇒ ⇒ **上游应答必在 DRAM 写落定之后**（ADR-086 D2 的「写完成后再应答」）；
// · **读**：AR 握手 ⇒ 命中 ⇒ 直接从缓存行供数；未命中 ⇒ **逐拍**从 DRAM 取回 16 B 行并
//   **填入缓存** ⇒ ⇒ 然后逐拍供数（`r_last` 在末拍）；
// · **单 outstanding**：写 / 读 / B 应答三者互斥 ⇒ ⇒ 响应**一一对应**
//   （ADR-086 D2 / V7）。

#pragma once

#include "ch.hpp"
#include "component.h"

#include "cpu/riscv/rv32i_mem_map.h"

#include <cstdint>
#include <string>
#include <vector>

namespace riscv_full_soc {

using namespace ch::core;

/// **SoC 级 L2**（write-through · 无 dirty · 16 B 行 · 单 outstanding）
class FullSocL2 : public ch::Component {
public:
    // ── 参数（Q3 定案）──
    static constexpr unsigned kLineBytes = 16;                        ///< 行 16 B（ADR-086 D3）
    static constexpr unsigned kBeatsPerLine = kLineBytes / 4;          ///< 4 × 32 bit
    static constexpr unsigned kOffsetBits = 14;                        ///< 段内字节偏移（16 KiB）
    static constexpr unsigned kLines = 1u << 10;                       ///< 1024 行
    static constexpr unsigned kIndexBits = 10;
    static constexpr unsigned kCacheWords = kLines * kBeatsPerLine;     ///< 4096 字（16 KiB）
    static constexpr unsigned kGenBits = 15;                           ///< 复位代位宽
    static constexpr unsigned kStampWords = kLines;

    // ── 等容不变量（ADR-086 D1 · §6 ⑧）──
    // 段大小 == DRAM 容量 == L2 容量 ⇒ 无 tag 直接映射不截断 / 不别名。
    // 三者不等容 ⇒ MUST 编译期拒绝（不得只靠字面量与 `kDramBytes` 人工一致）。
    static_assert(kCacheWords * 4u == riscv::kDramBytes,
                  "L2 容量 MUST == DRAM 段容量（ADR-086 D1 等容不变量 · §6 ⑧）");
    static_assert((1u << kOffsetBits) == riscv::kDramBytes,
                  "段内偏移位宽 MUST 覆盖整个 DRAM 段（ADR-086 D1 等容不变量 · §6 ⑧）");

    __io(
        // ── AXI4 从口（上侧 · 接互连的 s3）──
        ch_in<ch_uint<32>>  aw_addr{"aw_addr"};
        ch_in<ch_uint<4>>   aw_id{"aw_id"};
        ch_in<ch_uint<4>>   aw_len{"aw_len"};
        ch_in<ch_uint<3>>   aw_size{"aw_size"};
        ch_in<ch_uint<2>>   aw_burst{"aw_burst"};
        ch_in<ch_bool>      aw_valid{"aw_valid"};
        ch_out<ch_bool>     aw_ready{"aw_ready"};

        ch_in<ch_uint<32>>  w_data{"w_data"};
        ch_in<ch_uint<4>>   w_strb{"w_strb"};
        ch_in<ch_bool>      w_last{"w_last"};
        ch_in<ch_bool>      w_valid{"w_valid"};
        ch_out<ch_bool>     w_ready{"w_ready"};

        ch_out<ch_uint<4>>  bid{"bid"};
        ch_out<ch_uint<2>>  bresp{"bresp"};
        ch_out<ch_bool>     bvalid{"bvalid"};
        ch_in<ch_bool>      bready{"bready"};

        ch_in<ch_uint<32>>  ar_addr{"ar_addr"};
        ch_in<ch_uint<4>>   ar_id{"ar_id"};
        ch_in<ch_uint<4>>   ar_len{"ar_len"};
        ch_in<ch_uint<3>>   ar_size{"ar_size"};
        ch_in<ch_uint<2>>   ar_burst{"ar_burst"};
        ch_in<ch_bool>      ar_valid{"ar_valid"};
        ch_out<ch_bool>     ar_ready{"ar_ready"};

        ch_out<ch_uint<32>> r_data{"r_data"};
        ch_out<ch_uint<4>>  r_id{"r_id"};
        ch_out<ch_uint<2>>  r_resp{"r_resp"};
        ch_out<ch_bool>     r_last{"r_last"};
        ch_out<ch_bool>     r_valid{"r_valid"};
        ch_in<ch_bool>      r_ready{"r_ready"};

        /// **复位（低有效 · 与 DRAM / 互连同窗口 · ADR-086 D2）**
        ch_in<ch_bool>      rst_n{"rst_n"};

        // ── 下游：**私有** DRAM 链路（**非** AXI · 不经互连 m2/m3 · ADR-086 D2）──
        /// 段内**字节**偏移（14 bit · = 全局地址 − 段基址）
        ch_out<ch_uint<kOffsetBits>> mem_addr{"mem_addr"};
        ch_out<ch_uint<32>>          mem_wdata{"mem_wdata"};
        ch_out<ch_uint<4>>           mem_wstrb{"mem_wstrb"};
        /// 1 = 本拍是**写**请求（0 = 读请求）
        ch_out<ch_bool>              mem_we{"mem_we"};
        /// 1 = 本拍有请求（写或读）
        ch_out<ch_bool>              mem_req{"mem_req"};
        /// 读数据（**组合**返回 · DRAM 侧用 `aread` ⇒ 0 拍）
        ch_in<ch_uint<32>>           mem_rdata{"mem_rdata"};
    )

    FullSocL2(ch::Component *parent = nullptr,
              const std::string &name = "full_soc_l2")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ── 存储体 ──
        //   ⚠️ **stamp 的初值显式给零**：无初值的 `ch_mem` 在 Verilog 侧**没有** `initial` 块
        //   ⇒ ⇒ 复位前的 stamp 内容是 X ⇒ ⇒ 比较结果不可判 ⇒ ⇒ MUST 显式给零。
        std::vector<std::uint32_t> zero_stamp(kStampWords, 0u);
        ch_mem<ch_uint<16>, kStampWords> stamp{zero_stamp, "l2_stamp"};
        //   ⚠️ 缓存**数据**体不需要初值（读 miss 时必先填）⇒ ⇒ 无初值（省一份 initial 块）。
        ch_mem<ch_uint<32>, kCacheWords> cache{"l2_cache"};

        // ── 状态寄存器（**全部**带复位 pattern：`select(!rst_n, <init>, <正常>)`）──
        ch_reg<ch_uint<kGenBits>> gen{0_d, "gen"};      ///< 复位代（复位期间自增 ⇒ 陈旧行全失效）
        ch_reg<ch_bool>     w_active{false, "w_active"};  ///< AW 已握手 · W 在途
        ch_reg<ch_uint<32>> w_addr{0_d, "w_addr"};        ///< **下一个**将被接受的 beat 的段内字节偏移
        ch_reg<ch_uint<4>>  w_id{0_d, "w_id"};
        ch_reg<ch_bool>     b_valid{false, "b_valid"};    ///< 上游 B 应答待发
        ch_reg<ch_uint<4>>  b_id{0_d, "b_id"};
        ch_reg<ch_bool>     r_active{false, "r_active"};  ///< 读事务在途
        ch_reg<ch_bool>     r_send{false, "r_send"};      ///< 可以供 R beat
        ch_reg<ch_bool>     filling{false, "filling"};    ///< 正在从 DRAM 取行
        ch_reg<ch_uint<3>>  fill_beat{0_d, "fill_beat"};
        ch_reg<ch_uint<kIndexBits>> r_index{0_d, "r_index"};
        ch_reg<ch_uint<kOffsetBits>> r_off{0_d, "r_off"}; ///< 行基址（段内**字节**偏移 · 16 B 对齐）
        ch_reg<ch_uint<4>>  r_id{0_d, "r_id"};
        ch_reg<ch_uint<4>>  r_left{0_d, "r_left"};        ///< 待发 beat 数
        ch_reg<ch_uint<3>>  r_beat{0_d, "r_beat"};
        ch_reg<ch_uint<2>>  r_lane{0_d, "r_lane"};        ///< 读起点行内字偏移（`ar_off[3:2]` · §6 ⑨）

        // ═══ 复位代：复位期间**每拍自增** ⇒ ⇒ 复位前的 stamp 全部失配 ═══
        // ⚠️ **硬件值参与 select**（不是 C++ `if`）⇒ ⇒ 复位是**运行期**行为。
        gen->next = select(!io().rst_n, gen + ch_uint<kGenBits>(1_d), gen);

        // ═══ 写通路 ═══
        // ⚠️ **单 outstanding** ⇒ 写 / 读 / B 应答三者互斥（ADR-086 D2）。
        const ch_bool busy = w_active | b_valid | r_active;
        io().aw_ready <<= !busy;
        // ⚠️ **同拍 AW + W 必须能接第一个 W beat**（AXI 允许两者同拍 ⇒ ⇒ 若 `w_ready`
        //   只看 `w_active`（AW 下一拍才置位）⇒ ⇒ 第一个 beat 会被**延后一拍**用到
        //   `w_addr` 的复位值（= 段内偏移 0）⇒ ⇒ 写落到错误地址（实测缺陷）。
        //   ⇒ ⇒ `w_ready` MUST 含 `aw_fire`（本拍 AW 被接受 ⇒ 本拍即可收 W）。
        // ⚠️⚠️ **`w_ready` 只解决「能不能收 W」，不解决「W 写到哪」** ⇒ ⇒ AW 偏移
        //   **必须另外锁存进状态**（见 `w_addr->next` 的不变量）⇒ ⇒ 否则**异拍**形态
        //   （= 生产形态 · D-L1 的 `w_hold` ⇒ W 晚一拍）下 `w_beat_off` 取陈旧值。
        const ch_bool aw_fire = io().aw_valid & io().aw_ready;
        io().w_ready <<= (w_active | aw_fire) & !b_valid;

        const ch_bool w_fire = io().w_valid & io().w_ready;
        const ch_bool w_last_fire = w_fire & io().w_last;

        // AW 的段内偏移（**全局地址 − 段基址** ⇒ 低 14 bit 即段内偏移 · 基址 16 KiB 对齐）
        const auto aw_off = bits<kOffsetBits - 1, 0>(
            io().aw_addr - ch_uint<32>(riscv::kDram.base));
        // 同拍 AW + W ⇒ ⇒ 用 **AW** 的地址（否则该 beat 会用上一笔的地址 ⇒ 写错位置）
        const auto w_beat_off = select(aw_fire, aw_off, w_addr);

        w_active->next = select(!io().rst_n, ch_bool(false),
                                select(w_last_fire, ch_bool(false),
                                       select(aw_fire, ch_bool(true), w_active)));
        // ⚠️ **AW 偏移 MUST 在 `aw_fire` 时锁存进状态**（否则**异拍**形态下 `w_beat_off`
        //   取**陈旧** `w_addr` ⇒ ⇒ 写落到**段首** + 作废**错误的行** ⇒ ⇒ 真陈旧读）。
        //   ⇒ ⇒ 本寄存器的语义 =「**下一个**将被接受的 beat 的段内字节偏移」：
        //     · `aw_fire` 时 = 本事务的 AW 偏移（**同拍**再收一个 beat ⇒ +4）
        //     · `w_fire` 时  = 当前 beat 偏移 + 4（= 下一个 beat）
        //   ⇒ ⇒ 不变量「`w_beat_off` == 本事务 AW 偏移 + 4 × 已接受 beat 数」对
        //     「同拍 / 异拍 / 单 beat / 多 beat」**同时**成立（ADR-086 D3 写穿语义）。
        w_addr->next = select(!io().rst_n, ch_uint<32>(0_d),
                              select(aw_fire,
                                     aw_off + select(w_fire, ch_uint<32>(4_d),
                                                     ch_uint<32>(0_d)),
                                     select(w_fire, w_beat_off + ch_uint<32>(4_d),
                                            w_addr)));
        w_id->next = select(!io().rst_n, ch_uint<4>(0_d),
                            select(aw_fire, io().aw_id, w_id));

        // ⚠️ **写失效**：写穿 ⇒ ⇒ 缓存副本不可信 ⇒ ⇒ **作废**该行（不复用）
        //   ⇒ ⇒ 这是「**无 dirty**」的直接后果（ADR-086 D3）⇒ ⇒ 下一拍读必**回 DRAM** 取新值。
        const auto w_index = bits<kIndexBits - 1, 0>(bits<kOffsetBits - 1, 4>(w_beat_off));
        stamp.write(w_index, ch_uint<16>(0_d), w_fire);

        // ⚠️ **应答时序**：末拍被接受 ⇒ ⇒ **下一拍**才 `bvalid` ⇒ ⇒ DRAM 写（末拍那拍转发）
        //   在两拍之间的**时钟沿**落定 ⇒ ⇒ **上游应答必在写完成之后**（ADR-086 D2）。
        b_valid->next = select(!io().rst_n, ch_bool(false),
                               select(w_last_fire, ch_bool(true),
                                      select(io().bvalid & io().bready, ch_bool(false),
                                             b_valid)));
        b_id->next = select(!io().rst_n, ch_uint<4>(0_d),
                            select(aw_fire, io().aw_id, b_id));
        io().bvalid <<= b_valid;
        io().bid <<= b_id;
        io().bresp <<= ch_uint<2>(0_d);   // OKAY

        // ═══ 读通路 ═══
        // ⚠️ **接受互斥**（ADR-086 D2 · BLOCKER-2）：同拍**至多接受一笔**上游事务 ⇒ ⇒ 读侧
        //   `ar_ready` 必须排除「本拍 AW 已握手」（`aw_fire`）的情形 ⇒ ⇒ 否则 `busy=0` 的拍上
        //   `aw_ready` 与 `ar_ready` 同高 ⇒ 下一拍 `w_active` 与填充态同真 ⇒ `mem_addr` 写优先
        //   ⇒ 填充 beat 被静默丢弃（N1 · §6 ⑥）⇒ ⇒ 缓存行静默损坏。
        io().ar_ready <<= !busy & !aw_fire;
        const ch_bool ar_fire = io().ar_valid & io().ar_ready;

        const auto ar_off = bits<kOffsetBits - 1, 0>(
            io().ar_addr - ch_uint<32>(riscv::kDram.base));
        const auto ar_index = bits<kIndexBits - 1, 0>(bits<kOffsetBits - 1, 4>(ar_off));

        // 命中判定：stamp = {valid, gen} ⇒ ⇒ **gen 失配** ⇒ 视为未命中（陈旧行自动失效）
        const auto stamp_now = stamp.aread(ar_index);
        //   stamp 布局 = {valid = bit15, gen = bits[14:0]}（**手推**布局 ⇒ 禁改位宽而不改此处）
        const ch_bool stamp_valid = bits<15, 15>(stamp_now) == ch_uint<1>(1_d);
        const ch_bool stamp_gen_eq = bits<kGenBits - 1, 0>(stamp_now) == gen;
        const ch_bool hit = stamp_valid & stamp_gen_eq;

        // 填充：从 DRAM **逐拍**取 1 字（4 拍取满 16 B 行）
        const ch_bool fill_active = filling;
        const ch_bool fill_done = fill_active & (fill_beat == ch_uint<3>(3_d));

        r_active->next = select(!io().rst_n, ch_bool(false),
                                select(io().r_valid & io().r_ready & io().r_last,
                                       ch_bool(false),
                                       select(ar_fire, ch_bool(true), r_active)));
        r_id->next = select(!io().rst_n, ch_uint<4>(0_d),
                            select(ar_fire, io().ar_id, r_id));
        r_left->next = select(!io().rst_n, ch_uint<4>(0_d),
                              select(ar_fire, io().ar_len + ch_uint<4>(1_d),
                                     select(io().r_valid & io().r_ready,
                                            r_left - ch_uint<4>(1_d), r_left)));
        r_beat->next = select(!io().rst_n, ch_uint<3>(0_d),
                              select(ar_fire, ch_uint<3>(0_d),
                                     select(io().r_valid & io().r_ready,
                                            r_beat + ch_uint<3>(1_d), r_beat)));
        r_index->next = select(!io().rst_n, ch_uint<kIndexBits>(0_d),
                               select(ar_fire, ar_index, r_index));
        r_off->next = select(!io().rst_n, ch_uint<kOffsetBits>(0_d),
                             // ⚠️ `r_off` = 行的**字节**基址（16 B 对齐）——不是行号：
                             //   `bits<13,4>(ar_off)` 会右对齐成 `ar_off >> 4`（= 行号）
                             //   ⇒ ⇒ 那样 `mem_addr = r_off + fill_beat*4` 会落到**错误行**
                             //   （实测：0x80 的行会读成 word 2..5 而非 32..35）⇒ ⇒ 用**掩码**
                             //   保留字节基址（低 4 位清零）。
                             select(ar_fire, ar_off & ch_uint<kOffsetBits>(0x3FF0u), r_off));
        // 读起点的**行内字偏移**（`ar_off[3:2]`）⇒ ⇒ 供数时叠加进缓存字下标（§6 ⑨）：
        //   行基址读（`=0`）⇒ 与既有行为逐字相同；偏移读（≠0）⇒ 从该字起供数，不再返回行首字。
        r_lane->next = select(!io().rst_n, ch_uint<2>(0_d),
                              select(ar_fire, bits<3, 2>(ar_off), r_lane));

        cache.write(ch_uint<12>(r_index) * 4_d + ch_uint<12>(fill_beat),
                    io().mem_rdata, fill_active);
        //   填满后写 stamp：{valid = 1, gen = 当前} ⇒ ⇒ 该行此刻有效
        stamp.write(r_index,
                    ch_uint<16>(ch_uint<kGenBits>(gen)) | ch_uint<16>(0x8000u),
                    fill_done);

        filling->next = select(!io().rst_n, ch_bool(false),
                               select(ar_fire & !hit, ch_bool(true),
                                      select(fill_done, ch_bool(false), filling)));
        fill_beat->next = select(!io().rst_n, ch_uint<3>(0_d),
                                 select(ar_fire & !hit, ch_uint<3>(0_d),
                                        select(fill_active & !fill_done,
                                               fill_beat + ch_uint<3>(1_d), fill_beat)));

        // 供数：命中 ⇒ AR 下一拍即可；未命中 ⇒ 填满后
        r_send->next = select(!io().rst_n, ch_bool(false),
                              select(ar_fire & hit, ch_bool(true),
                                     select(fill_done, ch_bool(true),
                                            select(io().r_valid & io().r_ready & io().r_last,
                                                   ch_bool(false), r_send))));
        io().r_valid <<= r_send;
        io().r_id <<= r_id;
        io().r_resp <<= ch_uint<2>(0_d);   // OKAY
        io().r_last <<= r_left == ch_uint<4>(1_d);
        //   供数数据 = 缓存行内当前 beat（命中 / 填充完成后都已在缓存里 ⇒ 同一路径）
        //   §6 ⑨：字下标 = r_index*4 + ((r_lane + r_beat) 的行内 2 bit) ⇒ ⇒ 行基址读（r_lane=0）
        //     与既有行为逐字相同；偏移读从 r_lane 起供数（行内回绕 · 跨行 burst 不支持 ⇒ 见 §6 ⑨）。
        io().r_data <<= cache.aread(ch_uint<12>(r_index) * 4_d +
                                    ch_uint<12>(bits<1, 0>(ch_uint<3>(r_lane) + r_beat)));

        // ═══ 下游（**私有** DRAM 链路）══
        //   ⚠️ 写与填充**互斥**（单 outstanding）⇒ ⇒ `mem_addr` 二选一即可。
        io().mem_addr <<= select(w_fire, w_beat_off,
                                 r_off + ch_uint<kOffsetBits>(fill_beat) * 4_d);
        io().mem_wdata <<= io().w_data;
        io().mem_wstrb <<= io().w_strb;
        io().mem_we <<= w_fire;                 // 1 = 写请求
        io().mem_req <<= w_fire | fill_active;  // 写请求 | 读请求
    }
};

}  // namespace riscv_full_soc
