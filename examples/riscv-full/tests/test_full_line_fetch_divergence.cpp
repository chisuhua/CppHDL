// examples/riscv-full/tests/test_full_line_fetch_divergence.cpp
//
// **两线取指行为分叉的可观测性**（improvement `rv32i-full-fetch-bus-2026-11` 的
// **AC-S4c1b-10** · ADR-078 R3「**本 ADR 不声称两线取指时序等价**」· ADR-079 D1）
//
// ## 为什么要有这个用例
//
// 两条产品线**共用** `include/cpu/**` 的流水线（ADR-078 D14 的 fork 口径）⇒ ⇒
// 若两线的取指时序**恰好**相同，则共享件的改动会**同时**改两条线 ⇒ ⇒ 分叉看不见；
// 反之若分叉**可观测**，则「共享件只落在一条线」的漂移（R3）就有了**物证**。
//
// ⚠️ **期望值手推**（禁抄仿真输出 —— 抄输出 = 把实现的缺陷固化成期望）：
//
// | 线 | 取指路径 | 推论 |
// |---|---|---|
// | **mini** | **TCM 直连**（`InstrTCM` 组合读 ⇒ **零反压**） | 取指**不产生停顿** ⇒ ⇒ 流水线灌满后 `dbg_id_valid` **恒 1** ⇒ ⇒ **首个 valid 很早**出现 |
// | **full** | **AXI4-full 总线**（`ICacheSync` ⇒ 必有 **miss** ⇒ AR/R burst ⇒ 反压） | miss 期间取指**停顿** ⇒ ⇒ `dbg_id_valid` 在 miss 完成前恒 0 ⇒ ⇒ **首个 valid 严格晚于 mini** |
//
// ⇒ ⇒ ⇒ **可观测的分叉**（本用例的判据）：
//   ① 存在某一拍：**mini 的 `dbg_id_valid` == 1 而 full 的 == 0**
//      （mini 已经取到、full 还在 miss）⇒ ⇒ 分叉**逐拍可见**。
//   ② full 的**首个 valid** 严格晚于 mini 的 ⇒ ⇒ 「**停顿拍数不同**」。
//   ③ 两者**一旦开始**就**连续为 1**（此后不再分叉）⇒ ⇒ 分叉**只发生在取指启动段**。
//   ④ **同一固件 ⇒ 同一指令流**（两侧取到的都是 NOP）⇒ ⇒ 分叉在**时序**、不在**语义**。
//
// ⚠️ **「PC 冻结」这一半不在本用例**：miss 期间冻结的是 **IF 级**的 PC（b1 的
// `test_full_fetch_backpressure` A4-1 在 **IF stage 级**判它）⇒ ⇒ SoC / 核顶层的
// `dbg_id_pc` 是 **ID 级**的 PC ⇒ ⇒ 本用例**不**据此断言（如实登记）。

#include "catch_amalgamated.hpp"
#include "ch.hpp"
#include "component.h"
#include "device.h"
#include "simulator.h"

#include "full_core_harness.h"   // 核 + SoC 级 I/D-TCM（核已零 TCM）
// ⚠️ **跨线引用**（唯一一处）：本用例要**对比**两条线 ⇒ ⇒ 必须同时看到两个核顶层
//   ⇒ ⇒ mini 的核顶层用**相对路径**引入（与 SoC 顶层复用 `SocTraceCounter` 同型
//   ⇒ ⇒ 不建跨线 `-I` 耦合；仅本 target 额外注入 mini 的 `src/` 以满足它的
//   `#include "axil_mmio_master.h"`）。
#include "../../riscv-mini/src/rv32i_core_top.h"

#include "cpu/riscv/rv32i_asm_encode.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace {

using riscv::NOP;

/// I-TCM 装载字数（G1 纪律：I-TCM 初值 0 ⇒ 未知 opcode ⇒ MUST 填满 NOP）
constexpr std::size_t kFillWords = 64;

/// 观测窗口（拍）—— 手推：full 的 **一条 line** = 4 条指令 + 一次 miss（≈ 8 拍）
///   ⇒ ⇒ 60 拍 ≈ **5 条 line** ⇒ ⇒ 窗口内含 **≥ 4 个** line 边界 ⇒ ⇒
///   「停顿是**周期性**的」这一断言有余量（要求 ≥ 2 个间隙）。
constexpr std::size_t kCycles = 60;

std::uint64_t u64(const auto &v) { return static_cast<std::uint64_t>(v); }

/// 采样结果：逐拍 `dbg_id_valid` + 逐拍 `dbg_id_instr`（仅在 valid 时有意义）
struct Trace {
    std::vector<std::uint64_t> valid;
    std::vector<std::uint64_t> instr;
};

/// 装载 + 释放复位 + 采样（**两条线同型** ⇒ 同一段代码 ⇒ 差异只来自设计）
template <typename Dev, typename Prepare>
Trace run_core(Dev &dev, Prepare prepare) {
    Simulator sim(dev.context());
    auto &io = dev.instance().io();

    // ⚠️ **全部 `ch_in` 显式驱动**（未驱动的输入读到未定义值 ⇒ 期望值会「碰巧」
    //   通过 ⇒ ⇒ 那是**恒绿判据**）⇒ ⇒ full 线无额外输入；mini 线 MUST tie
    //   那 8 根 AXI4-Lite 输入（核级没有 MMIO 从设备）。
    // ⚠️ **驱动方式 MUST 用 `sim.set_input_value(port, <纯整数>)`**：`<<=` 会给端口
    //   装上**内部驱动** ⇒ ⇒ 它不再是「外部驱动的输入」⇒ ⇒ 判据失真。
    prepare(sim, io);

    // ── 装载 NOP（`ext_rst` 保持 1 ⇒ 核在复位 ⇒ 不产生事件）──
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kFillWords; ++i) {
        sim.set_input_value(io.prog_addr, static_cast<std::uint64_t>(i));
        sim.set_input_value(io.prog_data, static_cast<std::uint64_t>(NOP));
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);

    // ── 释放复位 ──
    sim.set_input_value(io.ext_rst, 0u);

    Trace t;
    t.valid.reserve(kCycles);
    t.instr.reserve(kCycles);
    for (std::size_t c = 0; c < kCycles; ++c) {
        sim.tick(1);
        t.valid.push_back(u64(sim.get_port_value(io.dbg_id_valid)));
        t.instr.push_back(u64(sim.get_port_value(io.dbg_id_instr)));
    }
    return t;
}

/// **首个 valid** 的拍号（未出现 ⇒ 返回 `kCycles`（= 窗口内没出现））
std::size_t first_valid(const Trace &t) {
    for (std::size_t i = 0; i < t.valid.size(); ++i) {
        if (t.valid[i] != 0u) return i;
    }
    return t.valid.size();
}

/// 「首个 valid 之后是否**连续**为 1」
bool continuous_after_first(const Trace &t) {
    const std::size_t f = first_valid(t);
    for (std::size_t i = f; i < t.valid.size(); ++i) {
        if (t.valid[i] == 0u) return false;
    }
    return f < t.valid.size();
}

}  // namespace

// ----------------------------------------------------------------------------
// D1：存在某一拍 —— mini 已取到（valid == 1）而 full 还在 miss（valid == 0）
// ----------------------------------------------------------------------------
// ⚠️ **手推依据**：mini 的取指是 TCM 直连 ⇒ ⇒ 首个 valid 只受流水线灌满限制；
//   full 的取指必经 I-L1 miss ⇒ ⇒ 首个 valid 之前恒 0 ⇒ ⇒ 两者的「首个 valid
//   拍号」必然不同 ⇒ ⇒ **在 mini 已 valid 的那些拍里，full 必然还是 0**。
TEST_CASE("full-vs-mini: D1 取指停顿拍数不同 ⇒ 存在 mini 已取到而 full 仍在 miss 的拍",
          "[riscv-full][divergence][fetch]") {
    auto full_dev = std::make_unique<ch::ch_device<full_test::FullCoreHarness>>();
    auto mini_dev = std::make_unique<ch::ch_device<Rv32iCoreTop>>();

    const Trace full_t = run_core(*full_dev, [](auto &, auto &) {});
    const Trace mini_t = run_core(*mini_dev, [](auto &sim, auto &io) {
        // ⚠️ mini 的 8 根 AXI4-Lite 输入 MUST 显式 tie 0（无 MMIO 从设备）
        sim.set_input_value(io.axil_awready, 0u);
        sim.set_input_value(io.axil_wready, 0u);
        sim.set_input_value(io.axil_bresp, 0u);
        sim.set_input_value(io.axil_bvalid, 0u);
        sim.set_input_value(io.axil_arready, 0u);
        sim.set_input_value(io.axil_rdata, 0u);
        sim.set_input_value(io.axil_rresp, 0u);
        sim.set_input_value(io.axil_rvalid, 0u);
    });

    const std::size_t f_full = first_valid(full_t);
    const std::size_t f_mini = first_valid(mini_t);
    INFO("首个 valid 拍号：mini=" << f_mini << " full=" << f_full);

    // ⚠️ **反向判据**：若两线的首个 valid 拍号**相同** ⇒ ⇒ 分叉消失 ⇒ ⇒ 必红
    //   （那意味着「full 的 miss 停顿」被消掉了 ⇒ ⇒ 两线行为**不再**分叉）。
    REQUIRE(f_mini < f_full);

    // ⇒ ⇒ 至少存在一拍：mini 已 valid 而 full 尚未 valid
    bool found = false;
    for (std::size_t c = 0; c < f_full && c < mini_t.valid.size(); ++c) {
        if (mini_t.valid[c] != 0u && full_t.valid[c] == 0u) {
            found = true;
            break;
        }
    }
    REQUIRE(found);
}

// ----------------------------------------------------------------------------
// D2：full 的首个 valid **严格晚于** mini 的 ⇒ ⇒ 「停顿拍数不同」
// ----------------------------------------------------------------------------
// ⚠️ 与 D1 的关系：D1 是「逐拍可见」（存在分叉拍），D2 是「**量**上的不同」
//   （停顿时长严格更长）⇒ ⇒ 两条判据**不同侧面** ⇒ ⇒ 缺一条就漏一半。
TEST_CASE("full-vs-mini: D2 full 的首个 valid 严格晚于 mini（停顿拍数不同）",
          "[riscv-full][divergence][fetch]") {
    auto full_dev = std::make_unique<ch::ch_device<full_test::FullCoreHarness>>();
    auto mini_dev = std::make_unique<ch::ch_device<Rv32iCoreTop>>();

    const Trace full_t = run_core(*full_dev, [](auto &, auto &) {});
    const Trace mini_t = run_core(*mini_dev, [](auto &sim, auto &io) {
        sim.set_input_value(io.axil_awready, 0u);
        sim.set_input_value(io.axil_wready, 0u);
        sim.set_input_value(io.axil_bresp, 0u);
        sim.set_input_value(io.axil_bvalid, 0u);
        sim.set_input_value(io.axil_arready, 0u);
        sim.set_input_value(io.axil_rdata, 0u);
        sim.set_input_value(io.axil_rresp, 0u);
        sim.set_input_value(io.axil_rvalid, 0u);
    });

    const std::size_t f_full = first_valid(full_t);
    const std::size_t f_mini = first_valid(mini_t);
    INFO("首个 valid 拍号：mini=" << f_mini << " full=" << f_full);
    REQUIRE(f_mini < f_full);
    // ⚠️ 两者都**必须**在窗口内出现（否则「full 恒不取到」这种更严重的缺陷会被
    //   「严格晚于」掩盖 ⇒ ⇒ 显式断言 full 在窗口内**确实**取到了）。
    REQUIRE(f_full < kCycles);
    REQUIRE(f_mini < kCycles);
}

// ----------------------------------------------------------------------------
// D3：两线的**停顿形态**不同 —— mini **零停顿**；full **每个 line 边界必有 miss**
// ----------------------------------------------------------------------------
// ⚠️ 手推（**逐条从源码推**，不抄输出）：
//   · **mini**：取指 = **TCM 直连**（`InstrTCM` 组合读）⇒ ⇒ **零反压**
//     ⇒ ⇒ 流水线灌满后 `dbg_id_valid` **恒 1**（无间隙）。
//   · **full**：取指 = **I-L1**（`ICacheSync`）⇒ ⇒ line = **16 B = 4 条指令**
//     （`LINE_SIZE = 16` · lane = `addr[3:2]` ⇒ 4 个 word / line）；
//     且 set index = `addr[10:4]`（128 sets）⇒ ⇒ **顺序取指时每条 line 落在
//     不同的 set** ⇒ ⇒ 每条 line 都是该 set 的**首次访问** ⇒ ⇒ **必然 miss**
//     ⇒ ⇒ 每取 **4 条指令**就有一次停顿 ⇒ ⇒ `dbg_id_valid` **周期性**出现 0。
//   ⇒ ⇒ ⇒ 观测形态：**mini 连续** vs **full 周期性间隙** ⇒ ⇒ 分叉**形态**可辨。
TEST_CASE("full-vs-mini: D3 mini 零停顿而 full 每个 line 边界必有 miss 停顿",
          "[riscv-full][divergence][fetch]") {
    auto full_dev = std::make_unique<ch::ch_device<full_test::FullCoreHarness>>();
    auto mini_dev = std::make_unique<ch::ch_device<Rv32iCoreTop>>();

    const Trace full_t = run_core(*full_dev, [](auto &, auto &) {});
    const Trace mini_t = run_core(*mini_dev, [](auto &sim, auto &io) {
        sim.set_input_value(io.axil_awready, 0u);
        sim.set_input_value(io.axil_wready, 0u);
        sim.set_input_value(io.axil_bresp, 0u);
        sim.set_input_value(io.axil_bvalid, 0u);
        sim.set_input_value(io.axil_arready, 0u);
        sim.set_input_value(io.axil_rdata, 0u);
        sim.set_input_value(io.axil_rresp, 0u);
        sim.set_input_value(io.axil_rvalid, 0u);
    });

    std::string fpat, mpat;
    for (auto v : full_t.valid) { fpat += (v ? '1' : '0'); }
    for (auto v : mini_t.valid) { mpat += (v ? '1' : '0'); }
    INFO("首个 valid 拍号：mini=" << first_valid(mini_t)
                                << " full=" << first_valid(full_t));
    INFO("full  valid 模式：" << fpat);
    INFO("mini  valid 模式：" << mpat);
    CAPTURE(fpat, mpat);

    // ── mini：零反压 ⇒ 灌满后**连续** ──
    REQUIRE(continuous_after_first(mini_t));

    // ── full：**反向判据** —— 若它也连续 ⇒ ⇒ 「line 边界必 miss」被消掉 ⇒ ⇒ 必红 ──
    const std::size_t f_full = first_valid(full_t);
    std::size_t gaps = 0;
    for (std::size_t c = f_full + 1; c < full_t.valid.size(); ++c) {
        if (full_t.valid[c] == 0u) ++gaps;
    }
    INFO("full 在首个 valid 之后的间隙数：" << gaps);
    REQUIRE(gaps >= 2u);
}

// ----------------------------------------------------------------------------
// D4：**同一固件 ⇒ 同一指令流** ⇒ ⇒ 分叉在**时序**、不在**语义**
// ----------------------------------------------------------------------------
// ⚠️ 手推：两侧取的都是 I-TCM 里那份 NOP 镜像 ⇒ ⇒ 任何一拍的 `dbg_id_instr`
//   在 valid 时 MUST == NOP（`0x00000013`）⇒ ⇒ 这是「同一固件」的可观测证据。
TEST_CASE("full-vs-mini: D4 同一固件 ⇒ 两线取到的指令流相同（分叉在时序不在语义）",
          "[riscv-full][divergence][fetch]") {
    auto full_dev = std::make_unique<ch::ch_device<full_test::FullCoreHarness>>();
    auto mini_dev = std::make_unique<ch::ch_device<Rv32iCoreTop>>();

    const Trace full_t = run_core(*full_dev, [](auto &, auto &) {});
    const Trace mini_t = run_core(*mini_dev, [](auto &sim, auto &io) {
        sim.set_input_value(io.axil_awready, 0u);
        sim.set_input_value(io.axil_wready, 0u);
        sim.set_input_value(io.axil_bresp, 0u);
        sim.set_input_value(io.axil_bvalid, 0u);
        sim.set_input_value(io.axil_arready, 0u);
        sim.set_input_value(io.axil_rdata, 0u);
        sim.set_input_value(io.axil_rresp, 0u);
        sim.set_input_value(io.axil_rvalid, 0u);
    });

    std::size_t n_valid = 0;
    for (std::size_t c = 0; c < kCycles; ++c) {
        if (mini_t.valid[c] != 0u) {
            ++n_valid;
            INFO("mini 第 " << c << " 拍 instr=" << mini_t.instr[c]);
            REQUIRE(mini_t.instr[c] == static_cast<std::uint64_t>(NOP));
        }
        if (full_t.valid[c] != 0u) {
            INFO("full 第 " << c << " 拍 instr=" << full_t.instr[c]);
            REQUIRE(full_t.instr[c] == static_cast<std::uint64_t>(NOP));
        }
    }
    // ⇒ ⇒ 两侧都**必须**取到过指令（否则「都没取到」会让上面的循环空转 ⇒ 恒绿）
    REQUIRE(n_valid > 0);
    REQUIRE(first_valid(mini_t) < kCycles);
    REQUIRE(first_valid(full_t) < kCycles);
}
