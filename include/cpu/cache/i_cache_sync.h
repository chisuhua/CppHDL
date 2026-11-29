/**
 * @file i_cache_sync.h
 * @brief 4KB 指令缓存 (1-cycle sread) — RV32I L1 imem 默认实现
 *
 * 规格:
 * - 容量: 4KB (4096 bytes)
 * - 组相联: 2-way set associative
 * - 行大小: 16 bytes
 * - Sets: 128 (4KB / 2 / 16B)
 * - 替换策略: LRU (简化: fill 优先选 invalid way, 两路都 valid 时填 way0)
 * - 读延迟: **1 cycle (sread, registered)**
 *
 * 地址格式 (32-bit):
 * [31:11] Tag (21 bits)
 * [10:4]  Index (7 bits) - 128 sets
 * [3:0]   Offset (4 bits) - 16 bytes per line
 * [3:2]   Lane (2 bits) - 16 B line 内的 4 个 32-bit word 之一
 *
 * 实现: 基于 ch_mem 原语 (commit bfb3960 ADR-039 §2 决策)
 * - SRAM: ch_mem<T, NUM_SETS> per way (独立命名避免数组 runtime index)
 * - hit-path 用 sread (1-cycle registered) — 对齐 imem 必须 sread 的项目约定
 *   (root AGENTS.md MEM READ PORT + verilator-e2e-coverage spec §R1 invariant 3)
 * - miss-fill 用 ch_mem::write (1-cycle registered)
 * - fill 路径用 enable 信号 (per cache-complete-doa-note §6.1 R3 hard-gate)
 *
 * 与 i_cache_async.h 的区别: hit latency 1 cycle (本类) vs 0 cycle (async)
 *
 * ⚠️ **2026-11-28 · S4c-1a（ADR-078 D7）—— AXI 侧 AXI4-full 化 + 修「假 line」**：
 *   ① **AXI 侧**：5 根简化握手 → **AXI4-full 读通道**（`ar_*` 6 根 + `r_*` 5 根）
 *      ⇒ ⇒ **只读 ⇒ 无写通道**（AW/W/B）⇒ ⇒ 与标准 AXI4-full 从设备对接。
 *      形态参照 `d_cache_sync.h`（S3 · `81097dc`）。
 *   ② **fill 路径**：单拍 `zext<128>(axi_data)` → **4-beat burst fill**
 *      （`ARLEN=3` / `ARSIZE=2` / `ARBURST=INCR`）⇒ ⇒ 整行 4 个 lane 各自落位。
 *   ③ **读路径**：`tag`/`valid` 走 **`aread`**（组合 · 与当拍 `addr` 同快照）；
 *      `line` 仍走 **`sread`**（大阵列保 BRAM）；`lane` 与 line **同源**。
 *      **控制信号**（`hit` / `hit_way1` / `lane_sel`）寄存一拍 ⇒ T+1 用它们选 T 的 line
 *      ⇒ ⇒ `data` 是 state-derived（不是按当拍 `addr` 的活 mux）。
 *      ⚠️ **2026-11-29 · ADR-080 D1/D2**：这条同时修掉「跨 line 边界假命中」
 *      （原 `sread` 判定 × 当拍 `tag` 的交叉比较）。
 *   ④ **`ready` 语义 = 「本拍呈现的请求已被接受」**（**2026-11-29 订正** ·
 *      ADR-080 D3 · 反转 X-1）：`ready` 为高的那一拍 = **接受拍**，`data` 在
 *      **下一拍**交付 ⇒ ⇒ **恒有 `data` = `ready` + 1**（hit 与 miss 同相位）。
 *      以「地址呈现拍 T」为参照：hit ⇒ `ready`@T / `data`@T+1；
 *      miss ⇒ `ready`@F / `data`@F+1（F = fill 完成拍）。
 *      ⚠️ **不**是「`data` 与 `ready` 同拍」—— 那是 `sread` 判定的旧形态，
 *      且在跨 line 边界会**假命中**（相邻 line 的 `tag` 恒相等）。
 *      ⚠️ 对齐靠流水线侧的 `fetch_pc_reg`（ADR-048 既有结构），**不是**靠 `ready` 同拍。
 *   ⑤ **命中延迟不变**（1 拍 `sread`）⇒ ⇒ `i_cache_async.h` **零 diff**
 *      ⇒ ⇒ ADR-041 的变体族（命中延迟维度）不扩张。
 *
 * ⚠️ **调用方契约（ADR-079 §6 · ADR-080 OQ-4）**：`req` 有效且 `ready=0` 期间 MUST
 *   保持 `addr` 不变；**重定向**（flush / trap）MUST 先撤 `req` 再改地址。
 *   在途 AR **不可取消**（VALID 拉起后地址已锁存，握手前不回退）⇒ 该 fill 仍会跑完
 *   ⇒ ⇒ 上层 MUST 容忍「被重定向的旧行填完」（带宽浪费 + 缓存多一条有效行，无害）。
 *   `miss ≡ req & ¬ready`（本拍请求未完成）—— **不**是「`hit` 的反相」。
 *
 * 作者: build-agent (cache-complete-rewrite Session B, ADR-041)
 * 日期: 2026-10-19 · 2026-11-28 S4c-1a
 */
#pragma once

#include "ch.hpp"
#include "component.h"
#include "chlib/stream.h"

namespace chlib {

using namespace ch::core;

/**
 * @brief I-Cache 配置参数 (与异步版本共享)
 */
struct ICacheConfig {
    static constexpr unsigned CAPACITY = 4096;        // 4KB
    static constexpr unsigned ASSOCIATIVITY = 2;      // 2-way
    static constexpr unsigned LINE_SIZE = 16;         // 16 bytes per line
    static constexpr unsigned NUM_SETS = CAPACITY / (ASSOCIATIVITY * LINE_SIZE); // 128
    static constexpr unsigned INDEX_BITS = 7;         // log2(128)
    static constexpr unsigned OFFSET_BITS = 4;        // log2(16)
    static constexpr unsigned TAG_BITS = 32 - INDEX_BITS - OFFSET_BITS; // 21
    static constexpr unsigned DATA_WIDTH = 128;       // 16 bytes = 128 bits
};

/**
 * @brief I-Cache 同步版 (1-cycle sread) — RV32I L1 imem 默认
 *
 * hit: 判定 **组合**（`aread`，拍 T = 接受拍）⇒ `data` 在 T+1（`sread` 的 line + 锁存的 lane）
 * miss: AR 握手 → 4 个 R beat → 整行写回 ⇒ F 拍 `ready`=1（只给 `index`/`tag` 匹配的请求）
 *   ⇒ `data` 在 F+1 ⇒ ⇒ **恒有 `data` = `ready` + 1**
 *
 * ⚠️ `ready` 比 `data` **早一拍**（`ready` = 接受拍）⇒ ⇒ 「1 拍」是
 *   **地址 → 数据**的延迟；`ready` → `data` 另有 1 拍。
 * 注: `data` 相对**呈现拍**的延迟 = 1 拍（hit）。RV32I 集成时对齐由
 *   `IfStage` 的 `fetch_pc_reg`（ADR-048 既有）承担 —— **不是**「无需额外对齐 logic」。
 */
class ICacheSync : public ch::Component {
public:
    __io(
        // CPU 请求接口
        ch_in<ch_uint<32>> addr;          // 请求地址
        ch_in<ch_bool> req;               // 请求有效

        // 数据输出
        ch_out<ch_uint<32>> data;         // 读出指令
        ch_out<ch_bool> ready;            // 就绪（= 本拍请求已被接受；`data` 在下一拍）
        ch_out<ch_bool> miss;             // 未命中信号

        // ---- AXI4 full 主口 · AR（**只读** ⇒ 无 AW/W/B 写通道）----
        ch_out<ch_uint<32>> ar_addr{"ar_addr"};
        ch_out<ch_uint<4>>  ar_len{"ar_len"};
        ch_out<ch_uint<3>>  ar_size{"ar_size"};
        ch_out<ch_uint<2>>  ar_burst{"ar_burst"};
        ch_out<ch_bool>     ar_valid{"ar_valid"};
        ch_in<ch_bool>      ar_ready{"ar_ready"};

        // ---- AXI4 full 主口 · R ----
        ch_in<ch_uint<32>>  r_data{"r_data"};
        ch_in<ch_uint<2>>   r_resp{"r_resp"};
        ch_in<ch_bool>      r_last{"r_last"};
        ch_in<ch_bool>      r_valid{"r_valid"};
        ch_out<ch_bool>     r_ready{"r_ready"};
    )

    ICacheSync(ch::Component* parent = nullptr,
               const std::string& name = "icache_sync")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        // =====================================================================
        // SRAM 阵列 (ch_mem-based, ADR-039 §2 决策)
        // =====================================================================

        // Data RAM: 独立命名 per way (避免 ch_mem 数组 C-style runtime index 问题)
        ch_mem<ch_uint<ICacheConfig::DATA_WIDTH>, ICacheConfig::NUM_SETS> data_mem_way0;
        ch_mem<ch_uint<ICacheConfig::DATA_WIDTH>, ICacheConfig::NUM_SETS> data_mem_way1;

        // Tag RAM: 独立命名 per way
        ch_mem<ch_uint<ICacheConfig::TAG_BITS>, ICacheConfig::NUM_SETS> tag_mem_way0;
        ch_mem<ch_uint<ICacheConfig::TAG_BITS>, ICacheConfig::NUM_SETS> tag_mem_way1;

        // Valid 位: 独立命名 per way (ch_uint<1> 避免 ch_mem<ch_bool> 初始 X 问题)
        ch_mem<ch_uint<1>, ICacheConfig::NUM_SETS> valid_mem_way0;
        ch_mem<ch_uint<1>, ICacheConfig::NUM_SETS> valid_mem_way1;

        // LRU 位: 1 个 ch_mem (shared, 1-bit per set)
        ch_mem<ch_bool, ICacheConfig::NUM_SETS> lru_mem;

        // =====================================================================
        // 地址解析 (no redundant ch_uint<32>(port) wrap, ADR-039 §2 fix)
        // =====================================================================
        auto index = bits<ICacheConfig::OFFSET_BITS + ICacheConfig::INDEX_BITS - 1,
                           ICacheConfig::OFFSET_BITS>(io().addr);
        auto tag = bits<31, ICacheConfig::OFFSET_BITS + ICacheConfig::INDEX_BITS>(io().addr);
        // lane 选择 = addr[3:2]（16 B line 内的 4 个 word 之一）—— **修「假 line」**
        auto lane_sel = bits<3, 2>(io().addr);

        // =====================================================================
        // Hit 检测 (**aread** · 组合 · 与当拍 `addr` 同快照)
        // ADR-080 D1：tag/valid 走 aread ⇒ 相邻 line 的 tag 恒相等不再导致假命中
        // =====================================================================

        ch_uint<ICacheConfig::TAG_BITS> tag_way0(tag_mem_way0.aread(index).impl());
        ch_uint<ICacheConfig::TAG_BITS> tag_way1(tag_mem_way1.aread(index).impl());
        ch_uint<1> valid_way0_raw(valid_mem_way0.aread(index).impl());
        ch_uint<1> valid_way1_raw(valid_mem_way1.aread(index).impl());
        ch_bool valid_way0 = valid_way0_raw != ch_uint<1>(0_d);
        ch_bool valid_way1 = valid_way1_raw != ch_uint<1>(0_d);

        // Hit 检测: tag 匹配且 valid=1
        ch_bool hit_way0 = valid_way0 & (tag_way0 == tag);
        ch_bool hit_way1 = valid_way1 & (tag_way1 == tag);
        ch_bool hit = hit_way0 | hit_way1;

        // =====================================================================
        // 数据输出 (sread 1-cycle registered)
        // =====================================================================

        ch_uint<ICacheConfig::DATA_WIDTH> data_way0(data_mem_way0.sread(index).impl());
        ch_uint<ICacheConfig::DATA_WIDTH> data_way1(data_mem_way1.sread(index).impl());

        // =====================================================================
        // AXI4-full 读通道：AR 请求 + 4-beat burst fill 状态机
        // =====================================================================

        // 4 个 beat **各自命名**（CppHDL 不支持 ch_reg 数组）
        ch_reg<ch_uint<32>> beat0{0_d, "beat0"};
        ch_reg<ch_uint<32>> beat1{0_d, "beat1"};
        ch_reg<ch_uint<32>> beat2{0_d, "beat2"};
        ch_reg<ch_uint<32>> beat3{0_d, "beat3"};
        ch_reg<ch_uint<2>>  beat_idx{0_d, "beat_idx"};
        ch_reg<ch_bool>     fill_active{false, "fill_active"};
        // AR 载荷锁存（断言拍锁存 ⇒ VALID 期间地址/行身份稳定 · AXI 合规）
        ch_reg<ch_uint<ICacheConfig::INDEX_BITS>> fill_index{0_d, "fill_index"};
        ch_reg<ch_uint<ICacheConfig::TAG_BITS>>   fill_tag{0_d, "fill_tag"};
        ch_reg<ch_bool>     fill_way1{false, "fill_way1"};
        ch_reg<ch_uint<2>>  fill_lane{0_d, "fill_lane"};
        ch_reg<ch_uint<32>> fill_target{0_d, "fill_target"};
        ch_reg<ch_uint<32>> ar_addr_r{0_d, "ar_addr_r"};
        ch_reg<ch_bool>     ar_active{false, "ar_active"};
        // 填充完成后的数据（⇒ 与 hit 路径统一为「接受拍 + 1」）
        ch_reg<ch_uint<32>> miss_data_r{0_d, "miss_data_r"};

        // ---- 命中路径的**控制信号**锁存（ADR-080 D2/D3）----
        // ⚠️ 只寄存控制，**不**寄存 32-bit word：`sread` 的输出在 T+1 整拍保持
        //    mem[index(T)] ⇒ T+1 读 data_way 拿到的就是 T 拍那条 line
        ch_reg<ch_bool>     hit_r{false, "hit_r"};
        ch_reg<ch_bool>     hit_way1_r{false, "hit_way1_r"};
        ch_reg<ch_uint<2>>  lane_sel_r{0_d, "lane_sel_r"};

        // R：本 cache 无 R 缓冲 ⇒ 恒可收
        ch_bool r_fire = io().r_valid & io().r_ready;
        io().r_ready <<= ch_bool(true);

        auto beat0_en = r_fire & fill_active & (beat_idx == ch_uint<2>(0_d));
        auto beat1_en = r_fire & fill_active & (beat_idx == ch_uint<2>(1_d));
        auto beat2_en = r_fire & fill_active & (beat_idx == ch_uint<2>(2_d));
        auto beat3_en = r_fire & fill_active & (beat_idx == ch_uint<2>(3_d));
        beat0->next = select(beat0_en, io().r_data, beat0);
        beat1->next = select(beat1_en, io().r_data, beat1);
        beat2->next = select(beat2_en, io().r_data, beat2);
        beat3->next = select(beat3_en, io().r_data, beat3);

        ch_bool fill_complete = r_fire & fill_active & io().r_last;

        // 目标 lane 的数据（**锁存的请求 lane** ⇒ flush 期间 addr 变化也不串 lane）
        ch_bool lane_hit = (fill_lane == beat_idx);
        auto target_now = select(lane_hit, io().r_data, fill_target);
        fill_target->next = select(r_fire & fill_active, target_now, fill_target);

        // =====================================================================
        // 相位（ADR-080 D1/D3）：ready 组合 · data = ready + 1 · hit 与 miss 同相位
        // =====================================================================

        // F 拍只给「确实还是那个请求」的调用方（flush 后不给 phantom ready）
        ch_bool fill_match = (index == fill_index) & (tag == fill_tag);
        // ⚠️ F 拍 `fill_active` 仍为 1 ⇒ hit 分支天然被屏蔽（D1 末条）
        ch_bool ready_now = (fill_complete & fill_match) | (!fill_active & hit);
        ch_bool miss_now  = io().req & !ready_now;
        ch_bool ar_issue  = miss_now & !fill_active & !fill_complete;
        ch_bool ar_assert = ar_issue & !ar_active;
        ch_bool ar_fire   = (ar_active | ar_issue) & io().ar_ready;

        // AR：向 line 基址发 4-beat INCR burst
        // ⚠️ `ar_valid` MUST NOT 依赖 `ar_ready`（AXI：VALID 不得等 READY）
        // ⚠️ VALID 拉起后地址 MUST 稳定 ⇒ 断言拍锁存，之后一律用锁存值
        auto ar_addr_now = io().addr & ch_uint<32>(0xFFFFFFF0_h);
        io().ar_valid <<= ar_active | ar_issue;
        io().ar_addr  <<= select(ar_assert, ar_addr_now, ar_addr_r);
        io().ar_len   <<= ch_uint<4>(3_d);   // 4 beats
        io().ar_size  <<= ch_uint<3>(2_d);   // 4 bytes / beat
        io().ar_burst <<= ch_uint<2>(1_d);   // INCR

        ar_addr_r->next = select(ar_assert, ar_addr_now, ar_addr_r);
        ar_active->next = select(ar_fire, ch_bool(false),
                                 select(ar_issue, ch_bool(true), ar_active));

        beat_idx->next = select(fill_complete, ch_uint<2>(0_d),
                                select(r_fire & fill_active,
                                       beat_idx + ch_uint<2>(1_d), beat_idx));
        fill_active->next = select(fill_complete, ch_bool(false),
                                   select(ar_fire, ch_bool(true), fill_active));

        // AR 载荷锁存（**断言拍** · 不是 fire 拍 ⇒ ar_ready 延迟时也稳定）
        fill_index->next = select(ar_assert, index, fill_index);
        fill_tag->next   = select(ar_assert, tag, fill_tag);
        fill_lane->next  = select(ar_assert, lane_sel, fill_lane);
        // way 选择 = 简化 LRU（优先填 invalid 的 way；两路都 valid 则填 way0）
        // ⚠️ 两路都 valid 时**必须**仍选一路写回 —— 否则 fill 完成却不落盘 ⇒
        //    同一 line 永远 miss（活锁）。
        auto choose_way1 = select(!valid_way0, ch_bool(false),
                                  select(!valid_way1, ch_bool(true), ch_bool(false)));
        fill_way1->next  = select(ar_assert, choose_way1, fill_way1);

        // ---- 写回 line（4 beat 拼成 128 bit，一次整行写）----
        // ⚠️ **off-by-one 陷阱**（S3 实测踩中 · `81097dc`）：`fill_complete` 那一拍，
        //    第 4 个 beat 的 `->next` 才在**同一沿**上装载 ⇒ ⇒ 此时读 `beat3` 仍是
        //    旧值（滞后 1 拍）⇒ ⇒ 直接用它拼整行会 **lane 3 恒 0** ⇒ ⇒ 写回那拍
        //    MUST 用**当拍** `r_data`。
        auto beat3_final = select(fill_complete, io().r_data, beat3);
        auto full_line = concat(concat(beat3_final, beat2), concat(beat1, beat0));
        auto fill_w0 = fill_complete & (!fill_way1);
        auto fill_w1 = fill_complete & fill_way1;
        data_mem_way0.write(fill_index, full_line, fill_w0);
        data_mem_way1.write(fill_index, full_line, fill_w1);
        tag_mem_way0.write(fill_index, fill_tag, fill_w0);
        tag_mem_way1.write(fill_index, fill_tag, fill_w1);
        valid_mem_way0.write(fill_index, ch_uint<1>(1_d), fill_w0);
        valid_mem_way1.write(fill_index, ch_uint<1>(1_d), fill_w1);
        // fill 完成后 LRU 指向**另一路**（刚填的那路是最近使用）
        lru_mem.write(fill_index, !fill_way1, fill_complete);

        // miss 路径：填充完成那拍锁存「请求 lane 的字」⇒ 下一拍交付
        miss_data_r->next = select(fill_complete, fill_target, miss_data_r);

        // ---- 控制信号锁存（T 拍判定 → T+1 用）----
        // ⚠️ F 拍 MUST 屏蔽 hit（aread 可能已见写回 ⇒ 该拍 hit 后端相关）
        //    这同时让 F+1 的 data 取 miss_data_r（= F 拍锁存的请求 lane 字）
        hit_r->next      = hit & !fill_complete;
        hit_way1_r->next = hit_way1;
        lane_sel_r->next = lane_sel;

        // =====================================================================
        // Ready / Miss / Data
        // =====================================================================

        // `ready` = 「本拍呈现的请求已被接受」⇒ `data` 在**下一拍**（`data` = `ready` + 1）
        io().ready <<= ready_now;
        io().miss  <<= miss_now;

        // 数据：用**锁存的**控制信号选 `sread` 出来的那条 line（state-derived，非活 mux）
        // ⚠️ 用 `bits<h,l>` 显式函数模板调用, 避免 ch_uint::operator() 核心库 bug
        auto line_now = select(hit_way1_r, data_way1, data_way0);
        auto word_now = select(
            lane_sel_r == ch_uint<2>(0_d), bits<31, 0>(line_now),
            select(lane_sel_r == ch_uint<2>(1_d), bits<63, 32>(line_now),
                   select(lane_sel_r == ch_uint<2>(2_d), bits<95, 64>(line_now),
                          bits<127, 96>(line_now))));
        io().data <<= select(hit_r, word_now, miss_data_r);

        // =====================================================================
        // Hit 时更新 LRU（F 拍屏蔽 · 该拍的 hit 读数后端相关）
        // =====================================================================
        ch_bool do_lru_update = hit & !fill_complete;
        ch_bool new_lru_val = select(hit_way1, ch_bool(false), ch_bool(true));
        lru_mem.write(index, new_lru_val, do_lru_update);
    }
};

} // namespace chlib
