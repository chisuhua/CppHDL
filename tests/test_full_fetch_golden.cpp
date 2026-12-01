/**
 * @file test_full_fetch_golden.cpp
 * @brief `ICacheSync`（形态 ε）的**逐拍 golden**（AC-5 · design.md §7.3 的 A5-1..A5-7）
 *
 * 判据源 = `openspec/changes/rv32i-full-fetch-bus-2026-11/design.md`：
 *   §1（拍约定：`data = ready + 1`）· §2.3（命中流式拍表）· §3.1–§3.3（miss 窗）·
 *   §5.1–§5.2（AR 断言拍锁存 / flush 优先）。
 *
 * ⚠️ **§7.1 硬约束**：`addr` MUST 由 **`ch_reg`** 驱动（TB 直驱 ⇒ 沿前值 == 沿后值
 *    ⇒ 0 拍与 1 拍不可判别 ⇒ 恒绿）⇒ 本文件用 `AddrRegCache` wrapper 把 `addr_in`
 *    打一拍后再喂给 cache。AXI 的 `r_*` / `ar_ready` 仍由 TB 直驱（它们本来就是
 *    组合反压输入，无 0/1 拍歧义）。
 * ⚠️ **期望值 MUST 手推**（禁抄仿真输出）；每个用例注明由哪张拍表推出。
 * ⚠️ **无并发写**：本测试只连 ICache，从端是测试自己的**只读**内存模型。
 * ⚠️ 拍序照既有已验证的 `examples/riscv-mini/tests/test_cache_smoke.cpp` 形态：
 *    ① 冷读（`ar_ready=0`）⇒ 断言 miss/ar_valid；② 握手一拍；③ 4 个 beat 时 **`req=0`**
 *    （否则 F+1 时若 `hit` 未可见会重新发 AR）；④ beat 跑完即 F+1，此时断言 ready/data。
 */

#include "catch_amalgamated.hpp"
#include <cstdint>
#include <map>

#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"
#include "cpu/cache/i_cache_sync.h"
#include "dual_backend_fixture.h"

using namespace ch::core;

namespace {

/// `addr` 的 **ch_reg** 驱动 wrapper（§7.1 的可观测性前提）+ AXI 端直通
class AddrRegCache : public ch::Component {
public:
    __io(
        ch_in<ch_uint<32>>  addr_in;
        ch_in<ch_bool>      req;
        ch_in<ch_bool>      ar_ready;
        ch_in<ch_uint<32>>  r_data;
        ch_in<ch_uint<2>>   r_resp;
        ch_in<ch_bool>      r_last;
        ch_in<ch_bool>      r_valid;

        ch_out<ch_uint<32>> data;
        ch_out<ch_bool>     ready;
        ch_out<ch_bool>     miss;

        ch_out<ch_uint<32>> ar_addr;
        ch_out<ch_bool>     ar_valid;
        ch_out<ch_bool>     r_ready;
    )

    explicit AddrRegCache(ch::Component* parent = nullptr,
                          const std::string& name = "addr_reg_cache")
        : ch::Component(parent, name) {}

    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch_reg<ch_uint<32>> addr_r{0_d, "addr_r"};
        addr_r->next = io().addr_in;          // ⚠️ §7.1：ch_reg 驱动 `addr`

        ch::ch_module<chlib::ICacheSync> cache{"cache"};
        cache.io().addr      <<= addr_r;
        cache.io().req       <<= io().req;
        cache.io().ar_ready  <<= io().ar_ready;
        cache.io().r_data    <<= io().r_data;
        cache.io().r_resp    <<= io().r_resp;
        cache.io().r_last    <<= io().r_last;
        cache.io().r_valid   <<= io().r_valid;

        io().data     <<= cache.io().data;
        io().ready    <<= cache.io().ready;
        io().miss     <<= cache.io().miss;
        io().ar_addr  <<= cache.io().ar_addr;
        io().ar_valid <<= cache.io().ar_valid;
        io().r_ready  <<= cache.io().r_ready;
    }
};

std::uint64_t u64(const auto& v) { return static_cast<std::uint64_t>(v); }

// 常量放在宏**外**：`DUAL_BACKEND_TEST_PAIR` 的参数里不能出现裸逗号（花括号不保护）
const std::uint32_t kLineA       = 0x80000000u;
const std::uint32_t kLineB       = 0x80000010u;
const std::uint32_t kLaneOffs[4] = {0x0u, 0x4u, 0x8u, 0xCu};
const std::uint32_t kLineAWords[4] = {0xA0000000u, 0xA0000001u, 0xA0000002u, 0xA0000003u};
const std::uint32_t kLineBWords[4] = {0xB0000000u, 0xB0000001u, 0xB0000002u, 0xB0000003u};

}  // namespace

// ----------------------------------------------------------------------------
// A5-4 + A5-6 + A5-5：冷 miss 填 line ⇒ F+1 的 ready/data；随后同 line 各 lane 全 hit
// ----------------------------------------------------------------------------
// 手推（design.md §3.3 + §2.3；`addr` 经 `ch_reg` ⇒ 拍序比直驱多 1 拍装载）：
//   t0  (addr_in=A, req=0)          : `addr_r` 沿后 = A（**不拉 req** ⇒ 不会在旧地址上断言 AR）
//   t1  (req=1, ar_ready=0)         : 冷 ⇒ miss=1 · ready=0 · ar_valid=1（**断言拍**，锁存 ar_addr=A）
//   t2  (ar_ready=1)                : AR 握手 ⇒ 沿后 fill_active=1 · ar_valid=0
//   t3..t6 (req=0, 4 beats)         : beat0..3 装载；第 4 个 beat 的沿上 fill_complete
//   t6 后 = **F+1**                 : ready=1（F 拍已接受）· data=miss_data_r=请求 lane 的字
//   ⇒ 随后同 line 4 个 lane ⇒ hit（各自返回自己的字）
DUAL_BACKEND_TEST_PAIR(
    AddrRegCache,
    "ICacheSync eps - A5-4/5/6 cold miss fills the line, ready+1 data, then per-lane hits",
    "[cache][full][golden][dual]",
    [&]() {
        auto& io = dev.instance().io();

        // ---- 冷 miss ----
        sim.set_input_value(io.addr_in, kLineA);
        sim.set_input_value(io.req, false);
        sim.set_input_value(io.ar_ready, false);
        sim.set_input_value(io.r_valid, false);
        sim.set_input_value(io.r_data, 0u);
        sim.set_input_value(io.r_resp, 0u);
        sim.set_input_value(io.r_last, false);
        sim.tick();                                     // t0：addr 装载

        sim.set_input_value(io.req, true);
        sim.tick();                                     // t1：判定拍
        REQUIRE(u64(sim.get_port_value(io.miss)) == 1u);
        REQUIRE(u64(sim.get_port_value(io.ready)) == 0u);
        REQUIRE(u64(sim.get_port_value(io.ar_valid)) == 1u);
        REQUIRE(u64(sim.get_port_value(io.ar_addr)) == kLineA);

        sim.set_input_value(io.ar_ready, true);
        sim.tick();                                     // t2：AR 握手
        REQUIRE(u64(sim.get_port_value(io.ar_valid)) == 0u);

        // t3..t6：4 个 beat（`req=0` ⇒ F+1 不会重新发 AR）
        sim.set_input_value(io.req, false);
        sim.set_input_value(io.ar_ready, false);
        for (int b = 0; b < 4; ++b) {
            sim.set_input_value(io.r_valid, true);
            sim.set_input_value(io.r_data, kLineAWords[b]);
            sim.set_input_value(io.r_last, b == 3);
            sim.tick();
        }
        sim.set_input_value(io.r_valid, false);
        sim.set_input_value(io.r_last, false);
        sim.set_input_value(io.r_data, 0u);

        // F+1：`miss = req & !ready` ⇒ 0；`data` = 请求 lane（lane 0）
        REQUIRE(u64(sim.get_port_value(io.ready)) == 1u);
        REQUIRE(u64(sim.get_port_value(io.miss)) == 0u);
        REQUIRE(u64(sim.get_port_value(io.data)) == kLineAWords[0]);

        // ---- A5-5：同 line 4 个 lane 全 hit ----
        for (int lane = 0; lane < 4; ++lane) {
            sim.set_input_value(io.addr_in, kLineA + kLaneOffs[lane]);
            sim.set_input_value(io.req, true);
            sim.tick();                                 // addr_r 沿后生效
            REQUIRE(u64(sim.get_port_value(io.ready)) == 1u);      // hit ⇒ 组合 ready
            REQUIRE(u64(sim.get_port_value(io.miss)) == 0u);
            sim.set_input_value(io.req, false);
            sim.tick();                                 // data = ready + 1
            REQUIRE(u64(sim.get_port_value(io.data)) == kLineAWords[lane]);
        }
    });

// ----------------------------------------------------------------------------
// A5-1：连续两次**不同 line** 的 miss ⇒ 两次的拍数**相同**（`fill_done_r` 已删）
// ----------------------------------------------------------------------------
// 手推（design.md §3.1①：删 `fill_done_r` 后第二次及以后的 miss 不再多吞 1 拍）：
//   两次事务各自：t0 装载 addr（req=0）· t1 判定（miss）· t2 握手 · t3..t6 四个 beat
//   ⇒ **7 拍/次**（1 装载 + 1 判定 + 1 握手 + 4 beat）
//   ⇒ 若第二次多 1 拍（`fill_done_r` 未删的形态）⇒ 红
// ⚠️ 本用例把「装载 addr」也算进拍数（两次同构 ⇒ 可比）
DUAL_BACKEND_TEST_PAIR(
    AddrRegCache,
    "ICacheSync eps - A5-1 two misses on different lines take the same number of cycles",
    "[cache][full][golden][dual]",
    [&]() {
        auto& io = dev.instance().io();

        int cycles = 0;
        auto run_miss = [&](std::uint32_t line, const std::uint32_t (&words)[4]) {
            sim.set_input_value(io.addr_in, line);
            sim.set_input_value(io.req, false);
            sim.set_input_value(io.ar_ready, false);
            sim.set_input_value(io.r_valid, false);
            sim.set_input_value(io.r_last, false);
            sim.tick();
            ++cycles;

            sim.set_input_value(io.req, true);
            sim.tick();
            ++cycles;
            REQUIRE(u64(sim.get_port_value(io.miss)) == 1u);
            REQUIRE(u64(sim.get_port_value(io.ar_valid)) == 1u);

            sim.set_input_value(io.ar_ready, true);
            sim.tick();
            ++cycles;

            sim.set_input_value(io.req, false);
            sim.set_input_value(io.ar_ready, false);
            for (int b = 0; b < 4; ++b) {
                sim.set_input_value(io.r_valid, true);
                sim.set_input_value(io.r_data, words[b]);
                sim.set_input_value(io.r_last, b == 3);
                sim.tick();
                ++cycles;
            }
            sim.set_input_value(io.r_valid, false);
            sim.set_input_value(io.r_last, false);
            REQUIRE(u64(sim.get_port_value(io.ready)) == 1u);
        };

        run_miss(kLineA, kLineAWords);
        const int first = cycles;
        run_miss(kLineB, kLineBWords);
        const int second = cycles - first;

        REQUIRE(first == 7);
        REQUIRE(second == 7);
    });

// ----------------------------------------------------------------------------
// A5-2：`ar_ready` 延迟 3 拍 ⇒ `ar_valid` 连续保持 · `ar_addr` 在 VALID 期间不变
// ----------------------------------------------------------------------------
// 手推（design.md §5.1 / OQ-4：AR 载荷在**断言拍**锁存）：
//   t1 起 `req=1` 且 `ar_ready=0` ⇒ `ar_valid` MUST **逐拍保持 1**（AXI：VALID 不等 READY），
//   `ar_addr` MUST 恒为 line base（= A，**不是**活的 `io().addr`）。
DUAL_BACKEND_TEST_PAIR(
    AddrRegCache,
    "ICacheSync eps - A5-2 ar_ready delayed 3 cycles keeps ar_valid and ar_addr stable",
    "[cache][full][golden][dual]",
    [&]() {
        auto& io = dev.instance().io();

        sim.set_input_value(io.addr_in, kLineA);
        sim.set_input_value(io.req, false);
        sim.set_input_value(io.ar_ready, false);
        sim.set_input_value(io.r_valid, false);
        sim.set_input_value(io.r_last, false);
        sim.tick();

        sim.set_input_value(io.req, true);
        for (int i = 0; i < 3; ++i) {
            sim.set_input_value(io.ar_ready, false);
            sim.tick();
            REQUIRE(u64(sim.get_port_value(io.ar_valid)) == 1u);
            REQUIRE(u64(sim.get_port_value(io.ar_addr)) == kLineA);
        }

        // 第 4 拍给 ar_ready ⇒ 握手 ⇒ 4 beat 填充完成
        sim.set_input_value(io.ar_ready, true);
        sim.tick();
        sim.set_input_value(io.req, false);
        sim.set_input_value(io.ar_ready, false);
        for (int b = 0; b < 4; ++b) {
            sim.set_input_value(io.r_valid, true);
            sim.set_input_value(io.r_data, kLineAWords[b]);
            sim.set_input_value(io.r_last, b == 3);
            sim.tick();
        }
        sim.set_input_value(io.r_valid, false);
        sim.set_input_value(io.r_last, false);
        REQUIRE(u64(sim.get_port_value(io.ready)) == 1u);
    });

// ----------------------------------------------------------------------------
// A5-3：连续 3 个不同 line ⇒ `ar_addr` 序列 == 三次请求的 line base
// ----------------------------------------------------------------------------
// 手推（design.md §5.1：`ar_addr` = 锁存的 line base = `addr & ~0xF`）：
//   line A / A+0x10 / A+0x20 ⇒ 三次 `ar_addr` = 0x80000000 / 0x80000010 / 0x80000020
DUAL_BACKEND_TEST_PAIR(
    AddrRegCache,
    "ICacheSync eps - A5-3 three consecutive cold lines produce matching ar_addr sequence",
    "[cache][full][golden][dual]",
    [&]() {
        auto& io = dev.instance().io();

        for (int i = 0; i < 3; ++i) {
            const std::uint32_t line =
                kLineA + static_cast<std::uint32_t>(i) * 0x10u;
            sim.set_input_value(io.addr_in, line + 0x4u);   // 非对齐偏移 ⇒ 仍取 line base
            sim.set_input_value(io.req, false);
            sim.set_input_value(io.ar_ready, false);
            sim.set_input_value(io.r_valid, false);
            sim.set_input_value(io.r_last, false);
            sim.tick();

            sim.set_input_value(io.req, true);
            sim.tick();
            REQUIRE(u64(sim.get_port_value(io.ar_valid)) == 1u);
            REQUIRE(u64(sim.get_port_value(io.ar_addr)) == line);

            // 握手 + 4 beat（用 i 与 lane 区分各 line 的数据）
            sim.set_input_value(io.ar_ready, true);
            sim.tick();
            sim.set_input_value(io.req, false);
            sim.set_input_value(io.ar_ready, false);
            for (int b = 0; b < 4; ++b) {
                sim.set_input_value(io.r_valid, true);
                sim.set_input_value(io.r_data,
                                    0xC0000000u + static_cast<std::uint32_t>(i) * 0x10u +
                                        static_cast<std::uint32_t>(b));
                sim.set_input_value(io.r_last, b == 3);
                sim.tick();
            }
            sim.set_input_value(io.r_valid, false);
            sim.set_input_value(io.r_last, false);
            REQUIRE(u64(sim.get_port_value(io.ready)) == 1u);
        }
    });

// ----------------------------------------------------------------------------
// A5-7：fill 期间换 line（模拟重定向后的新请求）⇒ 旧 fill 完成那拍 **无 phantom ready**
// ----------------------------------------------------------------------------
// 手推（design.md §3.2 的 `fill_match`）：
//   `ready(F) = fill_complete & (index==fill_index & tag==fill_tag)`
//   ⇒ 新请求的 index/tag ≠ 锁存值 ⇒ F 拍 `ready = 0`（否则会交付**上一行**的字）
//   ⇒ 且新请求仍 miss（`miss = req & !ready` ⇒ 1）
DUAL_BACKEND_TEST_PAIR(
    AddrRegCache,
    "ICacheSync eps - A5-7 fill completion after a line switch raises no phantom ready",
    "[cache][full][golden][dual]",
    [&]() {
        auto& io = dev.instance().io();

        // 起 line A 的 miss 并握手（AR 载荷锁存 A）
        sim.set_input_value(io.addr_in, kLineA);
        sim.set_input_value(io.req, false);
        sim.set_input_value(io.ar_ready, false);
        sim.set_input_value(io.r_valid, false);
        sim.set_input_value(io.r_last, false);
        sim.tick();

        sim.set_input_value(io.req, true);
        sim.tick();
        REQUIRE(u64(sim.get_port_value(io.ar_valid)) == 1u);
        REQUIRE(u64(sim.get_port_value(io.ar_addr)) == kLineA);

        sim.set_input_value(io.ar_ready, true);
        sim.tick();                                     // AR 握手 ⇒ fill_active=1
        REQUIRE(u64(sim.get_port_value(io.ar_valid)) == 0u);

        // 转向 line B（新请求）⇒ 与锁存值不匹配
        sim.set_input_value(io.addr_in, kLineB);
        sim.set_input_value(io.req, true);
        sim.set_input_value(io.ar_ready, false);
        sim.tick();

        // 旧 fill 的 4 个 beat（按 A 的数据回）
        for (int b = 0; b < 4; ++b) {
            sim.set_input_value(io.r_valid, true);
            sim.set_input_value(io.r_data, kLineAWords[b]);
            sim.set_input_value(io.r_last, b == 3);
            sim.tick();
        }
        sim.set_input_value(io.r_valid, false);
        sim.set_input_value(io.r_last, false);

        // F+1：不匹配 ⇒ 无 phantom ready；B 仍 miss
        REQUIRE(u64(sim.get_port_value(io.ready)) == 0u);
        REQUIRE(u64(sim.get_port_value(io.miss)) == 1u);
    });
