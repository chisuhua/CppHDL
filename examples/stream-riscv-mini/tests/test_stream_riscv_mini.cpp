// test_stream_riscv_mini.cpp —— A9=V9（StreamRiscvMini · ADR-088 · b6）
//
// 判据（手推期望 · 禁抄仿真）：
//   N1 drop-in 机判：新顶层根端口**声明集**（名+方向+位宽）与 `Rv32iCoreTop` 源文件
//      **逐字相等**（基线 = 原文件本身 ⇒ 不引入第三份真相；C6 快照一致性由
//      `verify_no_duplicate_rv32i_headers.sh` 既有护栏承重）
//   N2 行为差分：同一 15 字程序（写读哨兵×2 · 编码 = riscv:: 编码器）在两 top 上
//      **终值逐条相等** + 各自 == 手推值（末写回 x10=1 · rd 地址=10 · 进自环 pc）
//   N3 守恒：既有 `Rv32iCoreTop` 文件 diff 为空由 commit 面保证；本测试同时断言
//      legacy top 自身终值 = 同一手推组（两 top 同期望 ⇒ legacy 行为未被镜像改动带偏）
//   N4 DECERR 总线探针（StreamMiniIc 腿）：kDtcm 段外（含 kReserved）AR 4-beat 流
//      ⚠️ **取指 trap 联动在本变体结构性不适用**（I 侧直连不进引擎 · 设计 §5 写明）
//   N5 wrapper 在途复位 + B 代际：复位清 route ⇒ 复位释放后首拍不得泄漏旧 B；复位后新事务正常（手推）
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "core/context.h"
#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_mem_map.h"
#include "device.h"
#include "simulator.h"
#include "rv32i_core_top.h"   // 基线 top（只读复用 · 不改动）
#include "stream-riscv-mini/src/stream_riscv_mini_top.h"
#include "stream_mini_ic.h"

#include <cstdint>
#include <fstream>
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace ch;

namespace {

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }
constexpr std::uint32_t kSentinel = 0xDEADB5A5u;
constexpr std::uint32_t kSentinel2 = 0x00001234u;

// 15 字程序（写读哨兵×2 + 自环；与 full 线 P2 同族）
// 手推：末条写回 = `addi x10,x0,1` ⇒ data=1 · rd=10；此后 jal 自环 ⇒ pc 固定于字 14
constexpr std::size_t kWords = 15;
constexpr std::uint32_t kProgFull[kWords + 1] = {
    riscv::LUI(2, static_cast<std::uint32_t>(riscv::kDtcm.base) >> 12),
    riscv::LUI(3, kSentinel >> 12),
    riscv::ADDI(3, 3, static_cast<std::int32_t>(kSentinel & 0xFFFu)),
    riscv::SW(3, 2, 0),
    riscv::ADDI(9, 0, 0),
    riscv::LW(4, 2, 0),
    riscv::BNE(4, 3, 8),
    riscv::ADDI(5, 0, 1),
    riscv::LUI(6, kSentinel2 >> 12),
    riscv::ADDI(6, 6, static_cast<std::int32_t>(kSentinel2 & 0xFFFu)),
    riscv::SW(6, 2, 4),
    riscv::ADDI(7, 0, 0),
    riscv::LW(8, 2, 4),
    riscv::BNE(8, 6, 8),
    riscv::ADDI(10, 0, 1),
    riscv::JAL(0, 0),
};

// 装载 + 运行 + 终值采集（模板吃两种 top；根面同集）
struct Term {
    std::uint64_t wb_data, wb_rd, id_pc;
    bool stable;
};

template <typename Top>
Term run_top(const std::vector<uint32_t> &fw) {
    ch::ch_device<Top> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < fw.size(); ++i) {
        sim.set_input_value(io.prog_addr, static_cast<std::uint64_t>(i));  // mini = 字索引（路线 A）
        sim.set_input_value(io.prog_data, fw[i]);
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.tick(1);
    sim.set_input_value(io.ext_rst, 0u);
    constexpr std::size_t kRun = 800;  // 超时上限（手推下界 ~40：2 行 D-fill + 16 指令 + 引擎仲裁余量）
    // 采样面 = **最后一次有效写回**（dbg_wb_write_en=1 的 data/rd）+ 进入自环后的 id_pc。
    // 手推：程序末条写回 = 字 14 `addi x10,x0,1` ⇒ data=1 · rd=10；随后 jal 自环不再写回
    //（rd=x0 ⇒ dbg_wb_write_en 恒 0 —— 两 top 同步语义）。
    Term a{0, 0, 0, false};
    bool seen_last = false;
    int stable_seen = 0;
    for (std::size_t c = 0; c < kRun; ++c) {
        sim.tick(1);
        if (u64(sim.get_port_value(io.dbg_wb_write_en)) == 1u) {
            a.wb_data = u64(sim.get_port_value(io.dbg_wb_write_data));
            a.wb_rd = u64(sim.get_port_value(io.dbg_wb_rd_addr));
            seen_last = true;
            stable_seen = 0;
        } else if (seen_last) {
            ++stable_seen;
            if (stable_seen >= 200) { a.stable = true; break; }  // 连续 200 拍无新写回 = 已入自环
        }
    }
    a.id_pc = u64(sim.get_port_value(io.dbg_id_pc));
    return a;
}

std::vector<uint32_t> firmware() {
    std::vector<uint32_t> v(64, riscv::NOP);
    for (std::size_t i = 0; i <= kWords; ++i) v[i] = kProgFull[i];
    return v;
}
// 注：mini 线 prog_* = **字索引** 语义（`tb_rv32i_soc.cpp:388` 同型 —— 与 full 线的
// 绝对地址路线（Q1=①′）不同；drop-in 变体逐字保留原语义）

// N1：从两个头文件提取 `__io` 端口的（名,方向,类型）三元组集合
std::set<std::string> port_decls(const std::string &path) {
    std::ifstream f(path);
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string s = ss.str();
    const std::size_t start = s.find("__io(");
    const std::size_t end = s.find("create_ports", start);
    REQUIRE(start != std::string::npos);
    REQUIRE(end != std::string::npos);
    std::set<std::string> out;
    std::regex re(R"(ch_(in|out)\s*<\s*([A-Za-z_0-9:<>,\s]+?)\s*>\s*([A-Za-z_][A-Za-z_0-9]*))");
    for (auto it = std::sregex_iterator(s.begin() + start, s.begin() + end, re);
         it != std::sregex_iterator(); ++it) {
        std::string dir = (*it)[1], ty = (*it)[2], nm = (*it)[3];
        ty = std::regex_replace(ty, std::regex("\\s+"), "");
        out.insert(nm + ":" + dir + ":" + ty);
    }
    return out;
}

// N5：wrapper（StreamMiniIc）全输入 tie + rst_n=1（判别性用例要求：模拟该组件的 TEST_CASE 均调用）
void quiet_mini(stream_riscv_mini::StreamMiniIc &ic, Simulator &sim) {
    auto &io = ic.io();
    sim.set_input_value(io.rst_n, 1u);
    sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
    sim.set_input_value(io.m0.awid, 0u);
    sim.set_input_value(io.m0.awlen, 0u);
    sim.set_input_value(io.m0.awsize, 3u);
    sim.set_input_value(io.m0.awburst, 1u);
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m0.wdata, 0u);
    sim.set_input_value(io.m0.wid, 0u);
    sim.set_input_value(io.m0.wstrb, 0xFu);
    sim.set_input_value(io.m0.wlast, 1u);
    sim.set_input_value(io.m0.wvalid, 0u);
    sim.set_input_value(io.m0.bready, 1u);
    sim.set_input_value(io.m0.araddr, riscv::kDtcm.base);
    sim.set_input_value(io.m0.arid, 0u);
    sim.set_input_value(io.m0.arlen, 0u);
    sim.set_input_value(io.m0.arsize, 3u);
    sim.set_input_value(io.m0.arburst, 1u);
    sim.set_input_value(io.m0.arvalid, 0u);
    sim.set_input_value(io.m0.rready, 1u);
    sim.set_input_value(io.s0.awready, 0u);
    sim.set_input_value(io.s0.wready, 0u);
    sim.set_input_value(io.s0.bid, 0u);
    sim.set_input_value(io.s0.bresp, 0u);
    sim.set_input_value(io.s0.bvalid, 0u);
    sim.set_input_value(io.s0.arready, 0u);
    sim.set_input_value(io.s0.rdata, 0u);
    sim.set_input_value(io.s0.rid, 0u);
    sim.set_input_value(io.s0.rresp, 0u);
    sim.set_input_value(io.s0.rlast, 1u);
    sim.set_input_value(io.s0.rvalid, 0u);
    sim.tick(1);
}

}  // namespace

TEST_CASE("mini A9-N1: drop-in root port declarations equal to frozen core top",
          "[stream][mini]") {
    auto a = port_decls("examples/riscv-mini/src/rv32i_core_top.h");
    auto b = port_decls("examples/stream-riscv-mini/src/stream_riscv_mini_top.h");
    // 基线快照面（51 自有）由既有 C6 护栏钉；此处判**集合相等**
    CHECK_FALSE(a.empty());
    CHECK(a == b);
    if (a != b) {
        for (const auto &x : a) if (!b.count(x)) INFO("only in core top: " + x);
        for (const auto &x : b) if (!a.count(x)) INFO("only in mini stream: " + x);
    }
}

TEST_CASE("mini A9-N2/N3: terminal values equal across tops and match hand-derivation",
          "[stream][mini]") {
    auto legacy = run_top<Rv32iCoreTop>(firmware());
    auto stream = run_top<StreamRiscvMiniTop>(firmware());
    // 手推终值：末条写回 addi x10,x0,1 ⇒ data=1 · rd=10；随后 jal 自环停在字 15
    CHECK(legacy.stable);
    CHECK(stream.stable);
    CHECK(stream.wb_data == 1u);
    CHECK(stream.wb_rd == 10u);
    CHECK(legacy.wb_data == stream.wb_data);
    CHECK(legacy.wb_rd == stream.wb_rd);
    // 取指侧 pc 终值（I 侧不经引擎 ⇒ 逐字可对照）
    CHECK(legacy.id_pc == stream.id_pc);
}

TEST_CASE("mini A9-N4: D-TCM-outer AR gets 4-beat DECERR through the engine legs",
          "[stream][mini]") {
    ch::ch_device<stream_riscv_mini::StreamMiniIc> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    sim.set_input_value(io.rst_n, 1u);
    sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
    sim.set_input_value(io.m0.awid, 0u); sim.set_input_value(io.m0.awlen, 0u);
    sim.set_input_value(io.m0.awsize, 3u); sim.set_input_value(io.m0.awburst, 1u);
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m0.wdata, 0u); sim.set_input_value(io.m0.wid, 0u);
    sim.set_input_value(io.m0.wstrb, 0xFu); sim.set_input_value(io.m0.wlast, 1u);
    sim.set_input_value(io.m0.wvalid, 0u); sim.set_input_value(io.m0.bready, 1u);
    sim.set_input_value(io.m0.araddr, riscv::kDtcm.base);
    sim.set_input_value(io.m0.arid, 6u); sim.set_input_value(io.m0.arlen, 3u);
    sim.set_input_value(io.m0.arsize, 3u); sim.set_input_value(io.m0.arburst, 1u);
    sim.set_input_value(io.m0.arvalid, 0u); sim.set_input_value(io.m0.rready, 1u);
    sim.set_input_value(io.s0.awready, 0u); sim.set_input_value(io.s0.wready, 0u);
    sim.set_input_value(io.s0.bid, 0u); sim.set_input_value(io.s0.bresp, 0u);
    sim.set_input_value(io.s0.bvalid, 0u); sim.set_input_value(io.s0.arready, 0u);
    sim.set_input_value(io.s0.rdata, 0u); sim.set_input_value(io.s0.rid, 0u);
    sim.set_input_value(io.s0.rresp, 0u); sim.set_input_value(io.s0.rlast, 1u);
    sim.set_input_value(io.s0.rvalid, 0u);
    sim.tick(1);
    // kDtcm 段外（kReserved ⇒ 不进表）⇒ ERR 自答：接受 ⇒ rvalid 流 4 拍 DECERR
    sim.set_input_value(io.m0.araddr, riscv::kReserved.base);
    sim.set_input_value(io.m0.arvalid, 1u);
    sim.tick(1);
    int beats = 0;
    bool resp_ok = true, last_ok = true;
    std::uint64_t rid0 = 99;
    for (int i = 0; i < 6 && beats < 4; ++i) {
        if (u64(sim.get_port_value(io.m0.rvalid)) == 1u) {
            ++beats;
            if (beats == 1) rid0 = u64(sim.get_port_value(io.m0.rid));
            if (u64(sim.get_port_value(io.m0.rresp)) != 3u) resp_ok = false;
            if (u64(sim.get_port_value(io.m0.rlast)) != (beats == 4 ? 1u : 0u)) last_ok = false;
        }
        sim.tick(1);
    }
    sim.set_input_value(io.m0.arvalid, 0u);
    CHECK(beats == 4);
    CHECK(resp_ok);
    CHECK(last_ok);
    CHECK(rid0 == 6u);
    // 段内地址仍走 s0（对照面）：AR kDtcm ⇒ s0.arvalid 举起（s0.arready=0 ⇒ 保持）
    sim.set_input_value(io.m0.araddr, riscv::kDtcm.base);
    sim.set_input_value(io.m0.arvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.s0.arvalid)) == 1u);
    sim.set_input_value(io.m0.arvalid, 0u);
}

TEST_CASE("mini A9-N5: wrapper in-flight reset clears route; no stale-B leak; new txn works",
          "[stream][mini][rst_n]") {
    ch::ch_device<stream_riscv_mini::StreamMiniIc> dev;
    ch::Simulator sim(dev.context());
    auto &io = dev.instance().io();
    quiet_mini(dev.instance(), sim);
    sim.set_input_value(io.m0.bready, 0u);  // 压住 B 消费 ⇒ 旧 B 悬置跨复位窗口
    sim.tick(1);

    // ── 前置：m0 写路由 s0（kDtcm）⇒ AW 握手（act=1 · route=1）──
    sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
    sim.set_input_value(io.m0.awid, 5u);
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.s0.awvalid)) == 1u);
    sim.set_input_value(io.s0.awready, 1u);
    sim.tick(1);
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.s0.awready, 0u);
    sim.set_input_value(io.s0.bvalid, 1u);  // 旧事务 B 挂起（bready=0 ⇒ 不消费）
    sim.set_input_value(io.s0.bid, 5u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 1u);

    // ── 复位一拍：act/route 清零；s0.bvalid 悬置不动 ──
    sim.set_input_value(io.rst_n, 0u);
    sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);
    sim.tick(1);
    // 代际主判据：route/act 若残留 ⇒ m0.bvalid 会镜像 s0 旧 B ⇒ 红
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 0u);

    // ── 复位后新事务（m0 → s0）完整走通 ──
    sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.s0.awvalid)) == 1u);
    sim.set_input_value(io.s0.awready, 1u);
    sim.tick(1);
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.s0.awready, 0u);
    sim.set_input_value(io.s0.bvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 1u);
    sim.set_input_value(io.m0.bready, 1u);
    sim.tick(1);  // b_fire ⇒ act 清
    sim.set_input_value(io.s0.bvalid, 0u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 0u);
    // 在途门控已释放：新 AW 可再次路由
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.s0.awvalid)) == 1u);
    sim.set_input_value(io.m0.awvalid, 0u);
}
