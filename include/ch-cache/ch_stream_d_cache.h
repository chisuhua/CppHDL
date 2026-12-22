#pragma once
// include/ch-cache/ch_stream_d_cache.h —— stream-native D-cache（canonical MemMapped 双边）
//
// ADR-098 D1（独立库 · namespace `ch::ch_cache`）+ D5（几何 / 宽度钉死）；
// 实施形态权威 = `openspec/changes/ch-cache-stream-native-2026-12/design.md`
//   §2 端口面 · §3 位段 · §4 存储模型 · §5 状态机 · §6 策略表 · §7 原子性手推表。
//
// ── 端口方向（design.md §2）────────────────────────────────────────────
//   · `up`   = `canonical::MemMappedMasterPorts` —— cache 作**从端**（收读请求 / 发读应答）
//   · `down` = `canonical::MemMappedSlavePorts`  —— cache 作**主端**（发读请求 / 收读应答）
//   · `rst_n` 留在**根级**（ADR-093 `interconnect-rst-n-in-ports` 口径 · 不入 Ports 结构体）
//
// ── 依赖方向（ADR-098 D1）──────────────────────────────────────────────
//   只依赖 `include/interconnect/canonical/**` · `include/interconnect/window_desc.h` ·
//   `include/core/**` ⇒ ⇒ MUST NOT include `cpu/**` · `ch-cpu/**` ·
//   `interconnect/proto/**` · `include/interconnect.h` 聚合头。
//
// ── 本文件覆盖的范围（change `ch-cache-stream-native-2026-12` · Task 2–5）──
//   读路径：命中（**0 笔**下游读）+ 冷 miss fill（**恰好 `BEATS_PER_LINE` 笔**单拍下游读）
//   + 整行原子提交 + **填充开始即失效 victim** + 窗口外 1:1 旁路（design.md §6 P1·P2·P7）。
//   写路径：窗口内写 ⇒ **write-through**（`wr_addr`（`id`=0）→ `wr_beat`（单拍）
//   → 等 `wr_resp`）⇒ **仅当 `resp == Okay && !corrupt` 且写命中** ⇒ 按 `wstrb` 合并命中行
//   （未选道保持）；**写 miss 不分配**（不填行）；写命中遇错误 ⇒ **失效命中行**
//   （design.md §6 P3·P4·P5·P6）。窗口外写 ⇒ 1:1 原样透传（§6 P7）。
//   窗口内非法请求（`len != 0` / `size != log2(DW/8)` / 非 Get·Put* / `burst != INCR`）⇒
//   按 ADR-094 §6.4 显式失败（读 `len+1` 拍 `SlaveErr` 末拍 `last` · 写排空 `wr_beat` 至
//   `last` 后保持型 `wr_resp` `SlaveErr` · id 回显）（§6 P8）。
//   `ReadOnly = true`（`ChStreamICache` 别名）⇒ 写请求一律按 §6 P9 拒收（**零下游写**）。
//   ⚠️ 尚未实现（Task 6）：中途复位 / stray 排空 / `valid` fanin 判据。
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/mem.h"
#include "core/operators.h"
#include "core/reg.h"
#include "core/uint.h"
#include "interconnect/canonical/fields.h"
#include "interconnect/canonical/mem_mapped.h"
#include "interconnect/window_desc.h"
#include "ch-cache/ch_cache_config.h"

#include <cstdint>
#include <string>

namespace ch::ch_cache {

using ch::core::ch_bool;
using ch::core::ch_in;
using ch::core::ch_mem;
using ch::core::ch_out;
using ch::core::ch_reg;
using ch::core::ch_uint;
using ch::core::select;

namespace canonical = ch::interconnect::canonical;

/// stream-native D-cache（canonical MemMapped 双边 · write-through · 2-way · 16B line）。
///
/// 模板参数：
///   · `WindowT` —— 提供 `static constexpr ch::interconnect::WindowDesc window;` 的窗口类型
///     （单窗口；编译期断言见 `ch_cache_window_ok`）
///   · `AW` 地址位宽 · `IDW` id 位宽 · `DW` 数据位宽 · `SW` 字节道数
///   · `Capacity` 容量（字节）· `Assoc` 相联度 · `LineSize` 行长（字节）
template <typename WindowT, unsigned AW, unsigned IDW, unsigned DW, unsigned SW,
          unsigned Capacity = 4096, unsigned Assoc = 2, unsigned LineSize = 16,
          bool ReadOnly = false>
class ChStreamDCache : public ch::Component {
    using Cfg = ChCacheConfig<AW, IDW, DW, SW, Capacity, Assoc, LineSize>;

    // ── 编译期守卫 ─────────────────────────────────────────────────────
    static_assert(ch_cache_window_ok<WindowT, AW, Cfg::LINE_SIZE>(),
                  "ch_cache_window_violation: cache window MUST be valid "
                  "(window_is_valid && window_fits && size >= LINE_SIZE)");
    static_assert(Cfg::ASSOC == 2,
                  "ch_cache_way_count_violation: 首期存储模型只支持 2-way（ASSOC == 2）");
    static_assert(Cfg::NUM_SETS >= 2,
                  "ch_cache_geometry_violation: NUM_SETS MUST be >= 2");
    static_assert(ch_mem<ch_uint<Cfg::LINE_BITS>, Cfg::NUM_SETS>::addr_width ==
                              Cfg::IDX_BITS,
                  "ch_cache_geometry_violation: ch_mem 地址位宽 MUST 等于 IDX_BITS");
    static_assert(Cfg::LINE_BITS == Cfg::WORDS_PER_LINE * DW,
                  "ch_cache_geometry_violation: LINE_BITS MUST 等于 每行字数 × DW");

    // ── 状态编码（3 bit · design.md §5 + §6 P7/P8/P9）──────────────────
    static constexpr unsigned kIdle = 0;
    static constexpr unsigned kFillRd = 1;
    static constexpr unsigned kBypass = 2;      // 窗口外读旁路（等下游 rd_beat）
    static constexpr unsigned kWriteThru = 3;
    static constexpr unsigned kBypassWr = 4;    // 窗口外写旁路（addr→beat→resp 透传）
    static constexpr unsigned kErrRd = 5;       // 窗口内非法读（len+1 拍 SlaveErr）
    static constexpr unsigned kErrWr = 6;       // 非法/被拒写（排空 beat → 保持型 SlaveErr）

public:
    __io(
        ch_in<ch_bool> rst_n{"rst_n"};
        // 上游（cache 作从端）
        canonical::MemMappedMasterPorts<AW, IDW, DW, SW> up{"up_"};
        // 下游（cache 作主端）
        canonical::MemMappedSlavePorts<AW, IDW, DW, SW> down{"down_"};
    )

    ChStreamDCache(ch::Component *parent = nullptr,
                   const std::string &name = "ch_stream_d_cache")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // ══ 存储模型（design.md §4）════════════════════════════════════
        // 数据行 / 标签：每 way 一块整行（`ch_mem` 组合读 `aread` ⇒ 命中判定与当拍地址对齐）
        ch_mem<ch_uint<Cfg::LINE_BITS>, Cfg::NUM_SETS> data_m0{"data_m0"};
        ch_mem<ch_uint<Cfg::LINE_BITS>, Cfg::NUM_SETS> data_m1{"data_m1"};
        ch_mem<ch_uint<Cfg::TAG_BITS>, Cfg::NUM_SETS> tag_m0{"tag_m0"};
        ch_mem<ch_uint<Cfg::TAG_BITS>, Cfg::NUM_SETS> tag_m1{"tag_m1"};

        // ══ 状态与锁存 ═════════════════════════════════════════════════
        ch_reg<ch_uint<3>> st{ch_uint<3>(kIdle), "st"};
        ch_reg<ch_uint<IDW>> req_id{ch_uint<IDW>(0_d), "req_id"};        // 上游 id 锁存
        ch_reg<ch_uint<Cfg::WORD_SEL_BITS>> req_word{
            ch_uint<Cfg::WORD_SEL_BITS>(0_d), "req_word"};               // 上游字选锁存
        ch_reg<ch_uint<AW>> fill_base{ch_uint<AW>(0_d), "fill_base"};   // 填充行基址
        ch_reg<ch_uint<Cfg::IDX_BITS>> fill_index{
            ch_uint<Cfg::IDX_BITS>(0_d), "fill_index"};                 // victim 组号
        ch_reg<ch_bool> fill_way1{false, "fill_way1"};                  // victim = way1？
        ch_reg<ch_uint<Cfg::TAG_BITS>> fill_tag{
            ch_uint<Cfg::TAG_BITS>(0_d), "fill_tag"};                   // victim 标签
        ch_reg<ch_uint<Cfg::WORD_SEL_BITS>> fill_beat{
            ch_uint<Cfg::WORD_SEL_BITS>(0_d), "fill_beat"};             // 当前等待的 beat 序号
        ch_reg<ch_bool> fill_pending{false, "fill_pending"};            // 下游读请求在途
        ch_reg<ch_uint<Cfg::LINE_BITS>> fill_buf{
            ch_uint<Cfg::LINE_BITS>(0_d), "fill_buf"};                  // 整行缓冲（原子提交源）
        ch_reg<ch_bool> repl_ptr{false, "repl_ptr"};                    // 替换指针（1 bit）
        // ⚠️ 有效位向量 MUST 是**可复位**寄存器（`ch_mem` 无复位 ⇒ 复位不清 ⇒ 命中残留）
        ch_reg<ch_uint<Cfg::VALID_BITS>> valid_r{
            ch_uint<Cfg::VALID_BITS>(0_d), "valid_r"};

        // ══ 写穿（write-through）锁存（design.md §5 / §6 P3·P4·P6）════════
        ch_reg<ch_uint<AW>> wr_addr_r{ch_uint<AW>(0_d), "wr_addr_r"};
        ch_reg<ch_uint<canonical::kOpcodeWidth>> wr_opcode_r{
            ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull), "wr_opcode_r"};
        ch_reg<ch_uint<IDW>> wr_id_r{ch_uint<IDW>(0_d), "wr_id_r"};      // 上游写 id
        ch_reg<ch_uint<Cfg::WORD_SEL_BITS>> wr_word_r{
            ch_uint<Cfg::WORD_SEL_BITS>(0_d), "wr_word_r"};              // 写目标字选
        ch_reg<ch_uint<Cfg::IDX_BITS>> wr_index_r{
            ch_uint<Cfg::IDX_BITS>(0_d), "wr_index_r"};                 // 写组号
        ch_reg<ch_uint<Cfg::TAG_BITS>> wr_tag_r{
            ch_uint<Cfg::TAG_BITS>(0_d), "wr_tag_r"};                   // 写标签
        ch_reg<ch_uint<DW>> wr_data_r{ch_uint<DW>(0_d), "wr_data_r"};
        ch_reg<ch_uint<Cfg::STRB_W>> wr_wstrb_r{
            ch_uint<Cfg::STRB_W>(0_d), "wr_wstrb_r"};
        ch_reg<ch_bool> wr_beat_got{false, "wr_beat_got"};              // 上游写数据已收
        ch_reg<ch_uint<2>> wr_phase{ch_uint<2>(0_d), "wr_phase"};       // 0=发addr 1=发beat 2=等resp

        // ══ 旁路写 / 错误应答锁存（§6 P7·P8·P9）════════════════════════
        ch_reg<ch_bool> bwr_beat_done{false, "bwr_beat_done"};          // 旁路写已收到 last beat
        ch_reg<ch_uint<IDW>> err_rd_id{ch_uint<IDW>(0_d), "err_rd_id"};
        ch_reg<ch_uint<canonical::kLenWidth>> err_rd_rem{
            ch_uint<canonical::kLenWidth>(0_d), "err_rd_rem"};          // 剩余 SlaveErr 拍数
        ch_reg<ch_uint<IDW>> err_wr_id{ch_uint<IDW>(0_d), "err_wr_id"};
        ch_reg<ch_bool> err_wr_beat_done{false, "err_wr_beat_done"};    // 已排空至 wr_beat.last

        // ══ 上游应答寄存器（design.md §5「寄存器式上游应答」）═══════════
        ch_reg<ch_bool> rsp_valid{false, "rsp_valid"};
        ch_reg<ch_uint<DW>> rsp_data{ch_uint<DW>(0_d), "rsp_data"};
        ch_reg<ch_uint<canonical::kRespWidth>> rsp_resp{
            ch_uint<canonical::kRespWidth>(canonical::kRespOkay), "rsp_resp"};
        ch_reg<ch_bool> rsp_corrupt{false, "rsp_corrupt"};
        ch_reg<ch_uint<IDW>> rsp_id{ch_uint<IDW>(0_d), "rsp_id"};
        ch_reg<ch_bool> rsp_last{false, "rsp_last"};
        ch_reg<ch_bool> wrsp_valid{false, "wrsp_valid"};
        ch_reg<ch_uint<canonical::kRespWidth>> wrsp_resp{
            ch_uint<canonical::kRespWidth>(canonical::kRespOkay), "wrsp_resp"};
        ch_reg<ch_bool> wrsp_corrupt{false, "wrsp_corrupt"};
        ch_reg<ch_uint<IDW>> wrsp_id{ch_uint<IDW>(0_d), "wrsp_id"};

        // ══ 常量 ═══════════════════════════════════════════════════════
        constexpr uint64_t kWinBase = WindowT::window.base;
        constexpr uint64_t kWinSize = WindowT::window.size;
        const uint64_t kWinMask = ~static_cast<uint64_t>(kWinSize - 1);
        const uint64_t kLineMask = ~static_cast<uint64_t>(Cfg::LINE_SIZE - 1);
        constexpr unsigned kWordLsb = Cfg::OFF_BITS - Cfg::WORD_SEL_BITS;
        constexpr unsigned kBeatBytes = DW / 8;   // 每 beat 字节数（= STRB_W）

        const ch_bool rst_n = ch_bool(io().rst_n.impl());

        // ══ 上游读请求（当拍）═══════════════════════════════════════════
        const ch_uint<AW> cur_addr = ch_uint<AW>(io().up.rd_req_addr.impl());
        const ch_uint<canonical::kOpcodeWidth> cur_opcode =
            ch_uint<canonical::kOpcodeWidth>(io().up.rd_req_opcode.impl());
        const ch_uint<canonical::kSizeWidth> cur_size =
            ch_uint<canonical::kSizeWidth>(io().up.rd_req_size.impl());
        const ch_uint<canonical::kLenWidth> cur_len =
            ch_uint<canonical::kLenWidth>(io().up.rd_req_len.impl());
        const ch_uint<canonical::kBurstWidth> cur_burst =
            ch_uint<canonical::kBurstWidth>(io().up.rd_req_burst.impl());
        const ch_uint<IDW> cur_id = ch_uint<IDW>(io().up.rd_req_id.impl());
        const ch_bool cur_valid = ch_bool(io().up.rd_req_valid.impl());

        // ══ 上游写请求（当拍 · `wr_addr` 先于 `wr_beat` · canonical 硬约束）══
        const ch_uint<AW> cur_wr_addr = ch_uint<AW>(io().up.wr_addr_addr.impl());
        const ch_uint<canonical::kOpcodeWidth> cur_wr_opcode =
            ch_uint<canonical::kOpcodeWidth>(io().up.wr_addr_opcode.impl());
        const ch_uint<canonical::kSizeWidth> cur_wr_size =
            ch_uint<canonical::kSizeWidth>(io().up.wr_addr_size.impl());
        const ch_uint<canonical::kLenWidth> cur_wr_len =
            ch_uint<canonical::kLenWidth>(io().up.wr_addr_len.impl());
        const ch_uint<canonical::kBurstWidth> cur_wr_burst =
            ch_uint<canonical::kBurstWidth>(io().up.wr_addr_burst.impl());
        const ch_uint<IDW> cur_wr_id = ch_uint<IDW>(io().up.wr_addr_id.impl());
        const ch_bool cur_wr_valid = ch_bool(io().up.wr_addr_valid.impl());
        const ch_uint<DW> cur_wr_data = ch_uint<DW>(io().up.wr_beat_data.impl());
        const ch_uint<Cfg::STRB_W> cur_wr_wstrb =
            ch_uint<Cfg::STRB_W>(io().up.wr_beat_wstrb.impl());
        const ch_bool cur_wr_beat_last = ch_bool(io().up.wr_beat_last.impl());
        const ch_bool cur_wr_beat_valid = ch_bool(io().up.wr_beat_valid.impl());

        // ══ 窗口判定（单窗口 · 边界常量）═══════════════════════════════
        const ch_bool in_window =
            ((cur_addr & ch_uint<AW>(kWinMask)) == ch_uint<AW>(kWinBase));
        const ch_bool wr_in_window =
            ((cur_wr_addr & ch_uint<AW>(kWinMask)) == ch_uint<AW>(kWinBase));

        // ══ 地址位段（design.md §3）════════════════════════════════════
        const ch_uint<Cfg::IDX_BITS> cur_index =
            bits<Cfg::IDX_BITS>(cur_addr, Cfg::OFF_BITS);
        const ch_uint<Cfg::TAG_BITS> cur_tag =
            bits<Cfg::TAG_BITS>(cur_addr, Cfg::OFF_BITS + Cfg::IDX_BITS);
        const ch_uint<Cfg::WORD_SEL_BITS> cur_word =
            bits<Cfg::WORD_SEL_BITS>(cur_addr, kWordLsb);
        const ch_uint<Cfg::IDX_BITS> wr_cur_index =
            bits<Cfg::IDX_BITS>(cur_wr_addr, Cfg::OFF_BITS);
        const ch_uint<Cfg::TAG_BITS> wr_cur_tag =
            bits<Cfg::TAG_BITS>(cur_wr_addr, Cfg::OFF_BITS + Cfg::IDX_BITS);
        const ch_uint<Cfg::WORD_SEL_BITS> wr_cur_word =
            bits<Cfg::WORD_SEL_BITS>(cur_wr_addr, kWordLsb);

        // ══ 状态解码（`lookup_*` 需在命中判定前 = `st` 寄存器）═══════════
        const ch_bool st_idle = (st == ch_uint<3>(kIdle));
        const ch_bool st_fill = (st == ch_uint<3>(kFillRd));
        const ch_bool st_bypass = (st == ch_uint<3>(kBypass));
        const ch_bool st_write = (st == ch_uint<3>(kWriteThru));
        const ch_bool st_bypass_wr = (st == ch_uint<3>(kBypassWr));
        const ch_bool st_err_rd = (st == ch_uint<3>(kErrRd));
        const ch_bool st_err_wr = (st == ch_uint<3>(kErrWr));

        // 查找地址：空闲 / 读填充用**当拍上游请求**；写穿期间用**锁存的写地址**
        // （`ch_mem` 每块只有一个 `aread` 口 ⇒ 两路复用同一查找地址）
        const ch_uint<Cfg::IDX_BITS> lookup_index =
            select(st_write, wr_index_r, cur_index);
        const ch_uint<Cfg::TAG_BITS> lookup_tag =
            select(st_write, wr_tag_r, cur_tag);
        const ch_uint<Cfg::WORD_SEL_BITS> lookup_word =
            select(st_write, wr_word_r, cur_word);

        // ══ 命中判定（组合 · `aread` 与查找地址对齐）════════════════════
        const ch_uint<Cfg::TAG_BITS> tag_w0(tag_m0.aread(lookup_index).impl());
        const ch_uint<Cfg::TAG_BITS> tag_w1(tag_m1.aread(lookup_index).impl());
        const ch_uint<Cfg::LINE_BITS> line_w0(data_m0.aread(lookup_index).impl());
        const ch_uint<Cfg::LINE_BITS> line_w1(data_m1.aread(lookup_index).impl());

        // 有效位向量（`NUM_SETS × ASSOC` bit · 索引 = `index * ASSOC + way`）
        const ch_uint<Cfg::IDX_BITS + 1> vidx0 =
            ch_uint<Cfg::IDX_BITS + 1>(lookup_index << ch_uint<1>(1));
        const ch_uint<Cfg::IDX_BITS + 1> vidx1 =
            ch_uint<Cfg::IDX_BITS + 1>(vidx0 + ch_uint<1>(1_d));
        const ch_bool valid_w0 = (bit_select(valid_r, vidx0) != ch_uint<1>(0_d));
        const ch_bool valid_w1 = (bit_select(valid_r, vidx1) != ch_uint<1>(0_d));
        const ch_bool hit_w0 = valid_w0 & (tag_w0 == lookup_tag);
        const ch_bool hit_w1 = valid_w1 & (tag_w1 == lookup_tag);
        const ch_bool hit = hit_w0 | hit_w1;

        // 行内字选（`WORDS_PER_LINE` 路 mux · 默认几何 = 4 路）
        auto pick_word = [&](const ch_uint<Cfg::WORD_SEL_BITS> &wsel,
                             const ch_uint<Cfg::LINE_BITS> &line) {
            ch_uint<DW> out =
                ch_uint<DW>(bits<DW>(line, (Cfg::WORDS_PER_LINE - 1) * DW));
            for (unsigned w = 0; w + 1 < Cfg::WORDS_PER_LINE; ++w) {
                out = select(wsel == ch_uint<Cfg::WORD_SEL_BITS>(w),
                             ch_uint<DW>(bits<DW>(line, w * DW)), out);
            }
            return out;
        };
        const ch_uint<DW> hit_word =
            pick_word(lookup_word, select(hit_w1, line_w1, line_w0));

        // ══ victim 选择（invalid 优先 · way0 优先 · 都 valid 用 1-bit 指针）══
        const ch_bool cur_victim_way1 =
            select(!valid_w0, ch_bool(false),
                   select(!valid_w1, ch_bool(true), ch_bool(repl_ptr)));
        const ch_uint<Cfg::IDX_BITS + 1> cur_vidx =
            select(cur_victim_way1, vidx1, vidx0);


        // ══ 请求合法性（design.md §6 P8 支持集）═════════════════════════
        // 窗口内支持集：读 Get / 写 PutFull·PutPartial；size == log2(DW/8)；
        // len == 0；burst == INCR。其余 ⇒ 显式失败（ADR-094 §6.4）。
        const ch_bool rd_legal =
            (cur_opcode == ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet)) &
            (cur_size == ch_uint<canonical::kSizeWidth>(Cfg::STRB_LOG2)) &
            (cur_len == ch_uint<canonical::kLenWidth>(0_d)) &
            (cur_burst == ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr));
        const ch_bool wr_legal =
            ((cur_wr_opcode ==
              ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull)) |
             (cur_wr_opcode ==
              ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutPartial))) &
            (cur_wr_size == ch_uint<canonical::kSizeWidth>(Cfg::STRB_LOG2)) &
            (cur_wr_len == ch_uint<canonical::kLenWidth>(0_d)) &
            (cur_wr_burst ==
             ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr));

        // ══ 上游请求接受 ═══════════════════════════════════════════════
        // 命中 / miss / 非法 ⇒ 立即接受；窗口外读旁路 ⇒ 跟随下游 `rd_req_ready`
        const ch_bool rsp_busy = ch_bool(rsp_valid) | ch_bool(wrsp_valid);
        const ch_bool can_accept = st_idle & !rsp_busy;
        const ch_bool down_rd_req_ready =
            ch_bool(io().down.rd_req_ready.impl());
        const ch_bool up_ready =
            can_accept & (in_window | down_rd_req_ready);
        io().up.rd_req_ready <<= up_ready;
        const ch_bool up_fire = up_ready & cur_valid;

        // 窗口内合法读 ⇒ 命中 / miss；窗口内非法读 ⇒ 显式失败；窗口外 ⇒ 旁路
        const ch_bool hit_accept = up_fire & in_window & rd_legal & hit;
        const ch_bool miss_accept = up_fire & in_window & rd_legal & !hit;
        const ch_bool illegal_rd_accept = up_fire & in_window & !rd_legal;
        const ch_bool bypass_accept = up_fire & !in_window;
        const ch_bool bypass_fwd = can_accept & !in_window;
        const ch_bool bypass_rd_fwd = bypass_fwd & cur_valid;

        // 上游写请求接受（读请求同拍存在时读优先）
        //   · D-cache 窗口内合法 ⇒ write-through（写 miss 不分配）
        //   · D-cache 窗口内非法 / ReadOnly（I-cache）任何写 ⇒ 显式失败（kErrWr）
        //   · D-cache 窗口外写 ⇒ 旁路（1:1 透传 · ready 跟下游 `wr_addr_ready`）
        const ch_bool wr_idle_ok = can_accept & !cur_valid;
        const ch_bool wr_err_any = ReadOnly ? ch_bool(true)
                                            : (wr_in_window & !wr_legal);
        const ch_bool wr_accept_err = wr_idle_ok & cur_wr_valid & wr_err_any;
        const ch_bool wr_accept_ok =
            wr_idle_ok & cur_wr_valid & !wr_err_any & wr_in_window & wr_legal;
        const ch_bool wr_bypass_fwd =
            wr_idle_ok & ch_bool(!ReadOnly) & !wr_in_window;
        const ch_bool down_wr_addr_ready =
            ch_bool(io().down.wr_addr_ready.impl());
        io().up.wr_addr_ready <<= select(
            wr_err_any, wr_idle_ok,
            select(wr_bypass_fwd, wr_idle_ok & down_wr_addr_ready, wr_idle_ok));
        const ch_bool wr_bypass_fire =
            wr_bypass_fwd & cur_wr_valid & down_wr_addr_ready;

        // 上游写数据（wr_beat）ready：write-through 收单拍 / 错误写排空至 last /
        // 旁路写 1:1 透传（跟随下游 `wr_beat_ready`）
        const ch_bool bwr_beat_phase = st_bypass_wr & !bwr_beat_done;
        const ch_bool errwr_drain_phase = st_err_wr & !err_wr_beat_done;
        const ch_bool down_wr_beat_ready_in =
            ch_bool(io().down.wr_beat_ready.impl());
        const ch_bool up_wr_beat_ready =
            (st_write & !wr_beat_got) | errwr_drain_phase |
            (bwr_beat_phase & down_wr_beat_ready_in);
        io().up.wr_beat_ready <<= up_wr_beat_ready;

        // ══ 下游读请求 ═════════════════════════════════════════════════
        // fill：每行 `BEATS_PER_LINE` 笔**单拍**读（`len=0` · `burst=INCR` ·
        //       `size=log2(DW/8)` · `opcode=Get` · 地址 = 行基址 + k*(DW/8)）
        const ch_bool fill_issue = st_fill & !fill_pending;
        // 旁路：请求字段逐字透传（`id` 保持上游值）
        io().down.rd_req_valid <<= bypass_rd_fwd | fill_issue;

        // 填充地址 = 行基址 + beat 偏移（beat 序号是运行期寄存器 ⇒ 按序号 mux）
        ch_uint<AW> fill_addr = ch_uint<AW>(
            fill_base + ch_uint<AW>((Cfg::BEATS_PER_LINE - 1) * kBeatBytes));
        for (unsigned w = 0; w + 1 < Cfg::BEATS_PER_LINE; ++w) {
            fill_addr = select(fill_beat == ch_uint<Cfg::WORD_SEL_BITS>(w),
                               ch_uint<AW>(fill_base +
                                           ch_uint<AW>(w * kBeatBytes)),
                               fill_addr);
        }

        io().down.rd_req_addr <<= select(bypass_fwd, cur_addr, fill_addr);
        io().down.rd_req_opcode <<=
            select(bypass_fwd, cur_opcode,
                   ch_uint<canonical::kOpcodeWidth>(canonical::kOpGet));
        io().down.rd_req_size <<=
            select(bypass_fwd, cur_size,
                   ch_uint<canonical::kSizeWidth>(Cfg::STRB_LOG2));
        io().down.rd_req_len <<=
            select(bypass_fwd, cur_len, ch_uint<canonical::kLenWidth>(0_d));
        io().down.rd_req_burst <<=
            select(bypass_fwd, cur_burst,
                   ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr));
        // cache **自发**事务的下行 id 恒 0（design.md §8）；旁路透传上游 id
        io().down.rd_req_id <<= select(bypass_fwd, cur_id, ch_uint<IDW>(0_d));

        const ch_bool down_fire = ch_bool(io().down.rd_req_valid.impl()) &
                                  ch_bool(io().down.rd_req_ready.impl());
        const ch_bool fill_issue_fire = down_fire & fill_issue;

        // ══ 下游读应答捕获 ═════════════════════════════════════════════
        // `rd_beat_ready` 只在「确实在等一个应答」时拉高；空闲期（且无旁路请求在飞）
        // 拉高以**排空 stray 响应**（不上送 · 不卡死下游 · design.md §8）。
        const ch_bool fill_wait = st_fill & fill_pending;
        const ch_bool bypass_wait = st_bypass & !rsp_busy;
        // 空闲期拉高 `rd_beat_ready` 以**排空 stray 响应**（不上送 · 不卡死下游）
        // —— 仅在**当拍确实在转发旁路读请求**时压低（避免吞掉零延迟应答）。
        io().down.rd_beat_ready <<=
            fill_wait | bypass_wait | (st_idle & !bypass_rd_fwd);
        const ch_bool rd_beat_fire = ch_bool(io().down.rd_beat_valid.impl()) &
                                     ch_bool(io().down.rd_beat_ready.impl());
        const ch_bool bypass_capture = bypass_wait & rd_beat_fire;

        const ch_uint<canonical::kRespWidth> beat_resp =
            ch_uint<canonical::kRespWidth>(io().down.rd_beat_resp.impl());
        const ch_bool beat_corrupt = ch_bool(io().down.rd_beat_corrupt.impl());
        const ch_uint<DW> beat_data = ch_uint<DW>(io().down.rd_beat_data.impl());
        // cache 的「错误」= `(resp != Okay) || corrupt`（design.md §8）
        const ch_bool beat_ok =
            (beat_resp == ch_uint<canonical::kRespWidth>(canonical::kRespOkay)) &
            !beat_corrupt;
        const ch_bool last_beat =
            (fill_beat == ch_uint<Cfg::WORD_SEL_BITS>(Cfg::BEATS_PER_LINE - 1));

        // ══ 整行缓冲累计（beat 序号是运行期值 ⇒ 按序号 mux）══════════════
        ch_uint<Cfg::LINE_BITS> fill_buf_next = fill_buf;
        for (unsigned w = 0; w < Cfg::BEATS_PER_LINE; ++w) {
            const ch_uint<Cfg::LINE_BITS> upd = ch_uint<Cfg::LINE_BITS>(
                bits_update<DW>(fill_buf, beat_data, w * DW));
            fill_buf_next = select(fill_beat == ch_uint<Cfg::WORD_SEL_BITS>(w),
                                   upd, fill_buf_next);
        }
        // 填充完成后的命中字（从整行缓冲按**锁存**的字选取）
        const ch_uint<DW> fill_word = pick_word(req_word, fill_buf_next);

        // 末拍成功 ⇒ 整行原子提交；任一拍失败 ⇒ 不提交 + 错误回上游
        const ch_bool commit = fill_wait & rd_beat_fire & beat_ok & last_beat;
        const ch_bool fill_error = fill_wait & rd_beat_fire & !beat_ok;
        const ch_bool fill_done = commit | fill_error;

        // ══ 写穿（write-through · design.md §5 kWriteThru / §6 P3·P4·P6）══
        // 下游顺序：wr_addr → wr_beat → wr_resp（canonical：写地址先于写数据）
        const ch_bool wr_addr_phase = st_write & (wr_phase == ch_uint<2>(0));
        const ch_bool wr_beat_phase = st_write & (wr_phase == ch_uint<2>(1));
        const ch_bool wr_resp_phase = st_write & (wr_phase == ch_uint<2>(2));
        const ch_bool wr_thru_beat_fire =
            (st_write & !wr_beat_got) & cur_wr_beat_valid;

        // 下游 wr_addr：写穿（锁存值 · id 恒 0）或旁路透传（上游字段逐字保留）
        io().down.wr_addr_valid <<= wr_addr_phase | (wr_bypass_fwd & cur_wr_valid);
        io().down.wr_addr_addr <<= select(wr_bypass_fwd, cur_wr_addr, wr_addr_r);
        io().down.wr_addr_opcode <<=
            select(wr_bypass_fwd, cur_wr_opcode, wr_opcode_r);
        io().down.wr_addr_size <<=
            select(wr_bypass_fwd, cur_wr_size,
                   ch_uint<canonical::kSizeWidth>(Cfg::STRB_LOG2));
        io().down.wr_addr_len <<=
            select(wr_bypass_fwd, cur_wr_len,
                   ch_uint<canonical::kLenWidth>(0_d));
        io().down.wr_addr_burst <<=
            select(wr_bypass_fwd, cur_wr_burst,
                   ch_uint<canonical::kBurstWidth>(canonical::kBurstIncr));
        io().down.wr_addr_id <<=
            select(wr_bypass_fwd, cur_wr_id, ch_uint<IDW>(0_d));
        // 下游 wr_beat：写穿（锁存的单拍）或旁路透传（上游 data/wstrb/last）
        io().down.wr_beat_valid <<= (wr_beat_phase & wr_beat_got) |
                                     (bwr_beat_phase & cur_wr_beat_valid);
        io().down.wr_beat_data <<=
            select(bwr_beat_phase, cur_wr_data, wr_data_r);
        io().down.wr_beat_wstrb <<=
            select(bwr_beat_phase, cur_wr_wstrb, wr_wstrb_r);
        io().down.wr_beat_last <<=
            select(bwr_beat_phase, cur_wr_beat_last, ch_bool(true));
        const ch_bool up_wr_resp_ready = ch_bool(io().up.wr_resp_ready.impl());
        const ch_bool down_wr_resp_valid_in =
            ch_bool(io().down.wr_resp_valid.impl());
        const ch_bool bwr_resp_phase = st_bypass_wr & bwr_beat_done;
        // 空闲期也拉高 `wr_resp_ready`（排空 stray 写响应 · 不上送 · 不卡死下游）
        io().down.wr_resp_ready <<=
            wr_resp_phase | (bwr_resp_phase & up_wr_resp_ready) | st_idle;

        const ch_bool down_wr_addr_fire =
            wr_addr_phase & down_wr_addr_ready;
        const ch_bool down_wr_beat_fire =
            wr_beat_phase & wr_beat_got & down_wr_beat_ready_in;
        const ch_bool down_wr_resp_fire = wr_resp_phase & down_wr_resp_valid_in;

        const ch_uint<canonical::kRespWidth> wr_resp_val =
            ch_uint<canonical::kRespWidth>(io().down.wr_resp_resp.impl());
        const ch_bool wr_resp_corrupt = ch_bool(io().down.wr_resp_corrupt.impl());
        const ch_uint<IDW> wr_resp_id_in = ch_uint<IDW>(io().down.wr_resp_id.impl());
        // cache 的「错误」= `(resp != Okay) || corrupt`（design.md §8）
        const ch_bool wr_resp_ok =
            (wr_resp_val == ch_uint<canonical::kRespWidth>(canonical::kRespOkay)) &
            !wr_resp_corrupt;

        // ══ 旁路写（§6 P7：wr_addr → wr_beat → wr_resp 1:1 透传）══════════
        const ch_bool bwr_beat_fire =
            bwr_beat_phase & cur_wr_beat_valid & down_wr_beat_ready_in;
        const ch_bool bwr_resp_fire =
            bwr_resp_phase & down_wr_resp_valid_in & up_wr_resp_ready;

        // ══ 错误读 / 错误写（§6 P8·P9 · ADR-094 §6.4 显式失败）═══════════
        const ch_bool up_beat_ready = ch_bool(io().up.rd_beat_ready.impl());
        const ch_bool err_rd_phase = st_err_rd;
        const ch_bool err_rd_last =
            (err_rd_rem == ch_uint<canonical::kLenWidth>(0_d));
        const ch_bool err_rd_done =
            err_rd_phase & up_beat_ready & err_rd_last;
        const ch_bool err_wr_resp_phase = st_err_wr & err_wr_beat_done;
        const ch_bool err_wr_resp_fire = err_wr_resp_phase & up_wr_resp_ready;
        const ch_bool err_wr_drain_fire =
            errwr_drain_phase & cur_wr_beat_valid;

        // 写命中合并（仅当 `resp == Okay && !corrupt` · 未选道保持）
        auto merge_lanes = [&](const ch_uint<DW> &old_word) {
            ch_uint<DW> out = old_word;
            for (unsigned b = 0; b < Cfg::STRB_W; ++b) {
                const ch_bool lane_en =
                    (bit_select(wr_wstrb_r, b) != ch_uint<1>(0_d));
                const ch_uint<8> lane_val =
                    ch_uint<8>(bits<8>(wr_data_r, b * 8));
                out = select(lane_en,
                             ch_uint<DW>(bits_update<8>(out, lane_val, b * 8)),
                             out);
            }
            return out;
        };
        const ch_uint<Cfg::LINE_BITS> hit_line =
            select(hit_w1, line_w1, line_w0);
        ch_uint<Cfg::LINE_BITS> merged_line = hit_line;
        for (unsigned w = 0; w < Cfg::WORDS_PER_LINE; ++w) {
            const ch_uint<DW> old_w = ch_uint<DW>(bits<DW>(hit_line, w * DW));
            const ch_uint<Cfg::LINE_BITS> cand = ch_uint<Cfg::LINE_BITS>(
                bits_update<DW>(hit_line, merge_lanes(old_w), w * DW));
            merged_line = select(wr_word_r == ch_uint<Cfg::WORD_SEL_BITS>(w),
                                 cand, merged_line);
        }
        // 写命中 + 响应正常 ⇒ 合并更新命中行；写 miss 不分配（不写 tag/valid）
        const ch_bool wr_merge_w0 = down_wr_resp_fire & wr_resp_ok & hit_w0;
        const ch_bool wr_merge_w1 = down_wr_resp_fire & wr_resp_ok & hit_w1;
        // 写命中遇 `resp != Okay || corrupt` ⇒ **必须失效命中行**（不更新数据）
        // ⇒ 错误后重读同址不得温命中旧值（design.md §6 P5）
        const ch_bool wr_error = down_wr_resp_fire & !wr_resp_ok;
        const ch_bool wr_inval_any = wr_error & hit;
        const ch_uint<Cfg::IDX_BITS + 1> hit_vidx =
            select(hit_w1, vidx1, vidx0);
        const ch_uint<Cfg::VALID_BITS> wr_inval_mask = ch_uint<Cfg::VALID_BITS>(
            ch_uint<Cfg::VALID_BITS>(1_d) << hit_vidx);
        const ch_uint<Cfg::VALID_BITS> valid_clear_wr =
            valid_r ^ (valid_r & wr_inval_mask);

        // ══ 整行写回（fill 原子提交 / 写命中合并 · 每块单写口 ⇒ 地址与数据复用）══
        const ch_bool fill_w0 = commit & !fill_way1;
        const ch_bool fill_w1 = commit & fill_way1;
        data_m0.write(select(wr_merge_w0, wr_index_r, fill_index),
                      select(wr_merge_w0, merged_line, fill_buf_next),
                      fill_w0 | wr_merge_w0);
        data_m1.write(select(wr_merge_w1, wr_index_r, fill_index),
                      select(wr_merge_w1, merged_line, fill_buf_next),
                      fill_w1 | wr_merge_w1);
        tag_m0.write(fill_index, fill_tag, fill_w0);
        tag_m1.write(fill_index, fill_tag, fill_w1);

        // ══ 有效位向量更新 ═════════════════════════════════════════════
        //  · 填充开始即把 victim 置 invalid（design.md §7 F0）
        //  · 全部 beat 成功才置 valid（design.md §7 Fn）
        const ch_uint<Cfg::IDX_BITS + 1> fidx0 =
            ch_uint<Cfg::IDX_BITS + 1>(fill_index << ch_uint<1>(1));
        const ch_uint<Cfg::IDX_BITS + 1> fidx1 =
            ch_uint<Cfg::IDX_BITS + 1>(fidx0 + ch_uint<1>(1_d));
        const ch_uint<Cfg::IDX_BITS + 1> vidx_fill =
            select(fill_way1, fidx1, fidx0);
        const ch_uint<Cfg::VALID_BITS> fill_bit_mask = ch_uint<Cfg::VALID_BITS>(
            ch_uint<Cfg::VALID_BITS>(1_d) << vidx_fill);
        const ch_uint<Cfg::VALID_BITS> cur_bit_mask = ch_uint<Cfg::VALID_BITS>(
            ch_uint<Cfg::VALID_BITS>(1_d) << cur_vidx);
        const ch_uint<Cfg::VALID_BITS> valid_clear_cur =
            valid_r ^ (valid_r & cur_bit_mask);
        const ch_uint<Cfg::VALID_BITS> valid_set_fill =
            (valid_r ^ (valid_r & fill_bit_mask)) | fill_bit_mask;
        valid_r->next =
            select(!rst_n, ch_uint<Cfg::VALID_BITS>(0_d),
                   select(commit, valid_set_fill,
                          select(miss_accept, valid_clear_cur,
                                 select(wr_inval_any, valid_clear_wr, valid_r))));

        // 替换指针：每次 fill 提交后翻转（design.md §4）
        repl_ptr->next = select(!rst_n, ch_bool(false),
                                select(commit, !ch_bool(repl_ptr), repl_ptr));

        // ══ 上游应答（寄存器式 · `valid` 不组合依赖 `ready`）════════════
        // 非法读（`kErrRd`）= 组合自状态 + `err_rd_rem`：`len+1` 拍 SlaveErr，
        // 末拍 `last=1`，id 回显（ADR-094 §6.4）。
        const ch_bool resp_capture = hit_accept | commit | fill_error | bypass_capture;
        io().up.rd_beat_valid <<= rsp_valid | err_rd_phase;
        io().up.rd_beat_data <<=
            select(err_rd_phase, ch_uint<DW>(0_d), rsp_data);
        io().up.rd_beat_resp <<=
            select(err_rd_phase,
                   ch_uint<canonical::kRespWidth>(canonical::kRespSlaveErr),
                   rsp_resp);
        io().up.rd_beat_corrupt <<=
            select(err_rd_phase, ch_bool(false), rsp_corrupt);
        io().up.rd_beat_id <<= select(err_rd_phase, err_rd_id, rsp_id);
        io().up.rd_beat_last <<= select(err_rd_phase, err_rd_last, rsp_last);

        rsp_valid->next =
            select(!rst_n, ch_bool(false),
                   select(resp_capture, ch_bool(true),
                          select(ch_bool(rsp_valid) & up_beat_ready, ch_bool(false),
                                 rsp_valid)));
        // 命中数据：接受拍捕获（组合值 · 与当拍地址对齐）
        rsp_data->next =
            select(!rst_n, ch_uint<DW>(0_d),
                   select(hit_accept, hit_word,
                          select(commit, fill_word,
                                 select(bypass_capture, beat_data,
                                        select(fill_error, ch_uint<DW>(0_d),
                                               rsp_data)))));
        rsp_resp->next =
            select(!rst_n, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                   select(hit_accept,
                          ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                          select(commit, beat_resp,
                                 select(fill_error, beat_resp,
                                        select(bypass_capture, beat_resp,
                                               rsp_resp)))));
        rsp_corrupt->next =
            select(!rst_n, ch_bool(false),
                   select(hit_accept, ch_bool(false),
                          select(commit, beat_corrupt,
                                 select(fill_error, beat_corrupt,
                                        select(bypass_capture, beat_corrupt,
                                               rsp_corrupt)))));
        // ⚠️ 命中路径的应答与 `req_id` 锁存**同沿** ⇒ 此时 `req_id` 还是旧值
        // ⇒ ⇒ 命中必须用**当拍** `cur_id`；fill / 旁路的应答在后续拍 ⇒ 用锁存值。
        rsp_id->next = select(!rst_n, ch_uint<IDW>(0_d),
                              select(resp_capture,
                                     select(hit_accept, cur_id, req_id),
                                     rsp_id));
        rsp_last->next = select(!rst_n, ch_bool(false),
                                select(resp_capture, ch_bool(true), rsp_last));

        // ══ 锁存 ═══════════════════════════════════════════════════════
        req_id->next = select(!rst_n, ch_uint<IDW>(0_d),
                              select(up_fire, cur_id, req_id));
        req_word->next =
            select(!rst_n, ch_uint<Cfg::WORD_SEL_BITS>(0_d),
                   select(up_fire & in_window, cur_word, req_word));
        fill_base->next = select(
            !rst_n, ch_uint<AW>(0_d),
            select(miss_accept,
                   ch_uint<AW>(cur_addr & ch_uint<AW>(kLineMask)), fill_base));
        fill_index->next = select(!rst_n, ch_uint<Cfg::IDX_BITS>(0_d),
                                  select(miss_accept, cur_index, fill_index));
        fill_way1->next = select(!rst_n, ch_bool(false),
                                 select(miss_accept, cur_victim_way1, fill_way1));
        fill_tag->next = select(!rst_n, ch_uint<Cfg::TAG_BITS>(0_d),
                                select(miss_accept, cur_tag, fill_tag));
        fill_beat->next =
            select(!rst_n, ch_uint<Cfg::WORD_SEL_BITS>(0_d),
                   select(miss_accept, ch_uint<Cfg::WORD_SEL_BITS>(0_d),
                          select(fill_wait & rd_beat_fire & !last_beat,
                                 ch_uint<Cfg::WORD_SEL_BITS>(
                                     fill_beat + ch_uint<1>(1_d)),
                                 fill_beat)));
        fill_pending->next =
            select(!rst_n, ch_bool(false),
                   select(fill_issue_fire, ch_bool(true),
                          select(fill_wait & rd_beat_fire, ch_bool(false),
                                 fill_pending)));
        fill_buf->next = select(!rst_n, ch_uint<Cfg::LINE_BITS>(0_d),
                                select(miss_accept, ch_uint<Cfg::LINE_BITS>(0_d),
                                       select(fill_wait & rd_beat_fire,
                                              fill_buf_next, fill_buf)));

        // ══ 上游写应答（寄存器式 / 旁路透传 / 错误应答三选一）═══════════
        //  · 写穿：`wrsp_valid` 寄存器（等 `wr_resp` 捕获后保持到上游消费）
        //  · 旁路：下游 `wr_resp` 原样透传（1:1）
        //  · 非法/被拒写：保持型 SlaveErr（`err_wr_phase & err_wr_beat_done`）
        const ch_bool bwr_resp_valid = bwr_resp_phase & down_wr_resp_valid_in;
        io().up.wr_resp_valid <<=
            wrsp_valid | bwr_resp_valid | err_wr_resp_phase;
        io().up.wr_resp_resp <<=
            select(wrsp_valid,
                   wrsp_resp,
                   select(bwr_resp_valid,
                          wr_resp_val,
                          select(err_wr_resp_phase,
                                 ch_uint<canonical::kRespWidth>(
                                     canonical::kRespSlaveErr),
                                 wrsp_resp)));
        io().up.wr_resp_corrupt <<=
            select(wrsp_valid,
                   wrsp_corrupt,
                   select(bwr_resp_valid,
                          wr_resp_corrupt,
                          select(err_wr_resp_phase, ch_bool(false),
                                 wrsp_corrupt)));
        io().up.wr_resp_id <<=
            select(wrsp_valid,
                   wrsp_id,
                   select(bwr_resp_valid,
                          wr_resp_id_in,
                          select(err_wr_resp_phase, err_wr_id, wrsp_id)));
        wrsp_valid->next =
            select(!rst_n, ch_bool(false),
                   select(down_wr_resp_fire, ch_bool(true),
                          select(ch_bool(wrsp_valid) & up_wr_resp_ready,
                                 ch_bool(false), wrsp_valid)));
        wrsp_resp->next =
            select(!rst_n, ch_uint<canonical::kRespWidth>(canonical::kRespOkay),
                   select(down_wr_resp_fire, wr_resp_val, wrsp_resp));
        wrsp_corrupt->next =
            select(!rst_n, ch_bool(false),
                   select(down_wr_resp_fire, wr_resp_corrupt, wrsp_corrupt));
        wrsp_id->next =
            select(!rst_n, ch_uint<IDW>(0_d),
                   select(down_wr_resp_fire, wr_id_r, wrsp_id));

        // ══ 写穿锁存 ═══════════════════════════════════════════════════
        wr_addr_r->next =
            select(!rst_n, ch_uint<AW>(0_d),
                   select(wr_accept_ok, cur_wr_addr, wr_addr_r));
        wr_opcode_r->next =
            select(!rst_n,
                   ch_uint<canonical::kOpcodeWidth>(canonical::kOpPutFull),
                   select(wr_accept_ok, cur_wr_opcode, wr_opcode_r));
        wr_id_r->next = select(!rst_n, ch_uint<IDW>(0_d),
                               select(wr_accept_ok, cur_wr_id, wr_id_r));
        wr_word_r->next =
            select(!rst_n, ch_uint<Cfg::WORD_SEL_BITS>(0_d),
                   select(wr_accept_ok, wr_cur_word, wr_word_r));
        wr_index_r->next =
            select(!rst_n, ch_uint<Cfg::IDX_BITS>(0_d),
                   select(wr_accept_ok, wr_cur_index, wr_index_r));
        wr_tag_r->next =
            select(!rst_n, ch_uint<Cfg::TAG_BITS>(0_d),
                   select(wr_accept_ok, wr_cur_tag, wr_tag_r));
        wr_data_r->next = select(!rst_n, ch_uint<DW>(0_d),
                                 select(wr_thru_beat_fire, cur_wr_data, wr_data_r));
        wr_wstrb_r->next =
            select(!rst_n, ch_uint<Cfg::STRB_W>(0_d),
                   select(wr_thru_beat_fire, cur_wr_wstrb, wr_wstrb_r));
        wr_beat_got->next =
            select(!rst_n, ch_bool(false),
                   select(wr_accept_ok, ch_bool(false),
                          select(wr_thru_beat_fire, ch_bool(true),
                                 select(down_wr_resp_fire, ch_bool(false),
                                        wr_beat_got))));
        wr_phase->next =
            select(!rst_n, ch_uint<2>(0_d),
                   select(wr_accept_ok, ch_uint<2>(0_d),
                          select(down_wr_addr_fire, ch_uint<2>(1_d),
                                 select(down_wr_beat_fire, ch_uint<2>(2_d),
                                        select(down_wr_resp_fire,
                                               ch_uint<2>(0_d), wr_phase)))));

        // ══ 旁路写 / 错误应答锁存更新 ══════════════════════════════════
        bwr_beat_done->next =
            select(!rst_n, ch_bool(false),
                   select(wr_bypass_fire, ch_bool(false),
                          select(bwr_beat_fire & cur_wr_beat_last,
                                 ch_bool(true),
                                 select(bwr_resp_fire, ch_bool(false),
                                        bwr_beat_done))));
        err_rd_id->next =
            select(!rst_n, ch_uint<IDW>(0_d),
                   select(illegal_rd_accept, cur_id, err_rd_id));
        err_rd_rem->next =
            select(!rst_n, ch_uint<canonical::kLenWidth>(0_d),
                   select(illegal_rd_accept, cur_len,
                          select(err_rd_phase & up_beat_ready & !err_rd_last,
                                 ch_uint<canonical::kLenWidth>(
                                     err_rd_rem - ch_uint<1>(1_d)),
                                 err_rd_rem)));
        err_wr_id->next =
            select(!rst_n, ch_uint<IDW>(0_d),
                   select(wr_accept_err, cur_wr_id, err_wr_id));
        err_wr_beat_done->next =
            select(!rst_n, ch_bool(false),
                   select(wr_accept_err, ch_bool(false),
                          select(err_wr_drain_fire & cur_wr_beat_last,
                                 ch_bool(true),
                                 select(err_wr_resp_fire, ch_bool(false),
                                        err_wr_beat_done))));

        // ══ 状态推进 ═══════════════════════════════════════════════════
        ch_uint<3> st_next = st;
        st_next = select(miss_accept, ch_uint<3>(kFillRd), st_next);
        st_next = select(bypass_accept, ch_uint<3>(kBypass), st_next);
        st_next = select(illegal_rd_accept, ch_uint<3>(kErrRd), st_next);
        st_next = select(fill_done, ch_uint<3>(kIdle), st_next);
        st_next = select(ch_bool(rsp_valid) & up_beat_ready & st_bypass,
                         ch_uint<3>(kIdle), st_next);
        st_next = select(err_rd_done, ch_uint<3>(kIdle), st_next);
        st_next = select(wr_accept_ok, ch_uint<3>(kWriteThru), st_next);
        st_next = select(down_wr_resp_fire, ch_uint<3>(kIdle), st_next);
        st_next = select(wr_bypass_fire, ch_uint<3>(kBypassWr), st_next);
        st_next = select(bwr_resp_fire, ch_uint<3>(kIdle), st_next);
        st_next = select(wr_accept_err, ch_uint<3>(kErrWr), st_next);
        st_next = select(err_wr_resp_fire, ch_uint<3>(kIdle), st_next);
        st->next = select(!rst_n, ch_uint<3>(kIdle), st_next);
    }
};

} // namespace ch::ch_cache
