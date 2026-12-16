// examples/stream-full-core/tests/test_stream_full_core.cpp —— StreamFullCoreTop / StreamFullCoreIc
// 的**唯一 Catch2 判据源**（ADR-090 · change `stream-full-core-ip-form-2026-12` · A1–A4）
//
// 判据（全部手推 · 禁抄仿真输出）：
//   S1  结构面：根端口面 67 自有（23 输入 / 44 输出）· 无 d_*/i_*/line_id/store_count/
//       writeback_count 根口；`StreamFullCoreTop` 源码仅一处 `!io().ext_rst` 且同表达式
//       喂 StreamFullCoreIc.rst_n + 两个 TCM 从口 rst_n
//   T1  路由 + 写落点：手推固件（D-TCM 写→延时→读回→终值）· 取指经 I 腿 → s0、写经
//       D 腿 → s1；测试侧总线监视（核 d_awaddr/d_wdata）为写出落点首选证据；obs_* 行为
//   T2  DMA 写路径：`dma_*` 非零 aw_id 多 beat burst 写 I-TCM ⇒ 落点成立（执行出终值）+
//       `dma_b_id == dma_aw_id` + `bready` 反压时 B 保持
//   T3  wrapper（StreamFullCoreIc）映射写/读非零 ID 回显 + arlen 直通（s 侧 R 拍数）
//   T4  wrapper 在途复位 + B 代际（复位释放后首拍不得泄漏旧 B）+ 复位后新事务可工作
//   T5  未映射 DECERR（经 wrapper 真实腿）：4-beat 读逐拍 DECERR + 末拍 rlast + ID 回显 ·
//       单拍读同样 DECERR · 写末 W 后保持型 B（bready=0 期间不丢）· MMIO 地址直驱同走
//       ERR（不经核 pre-cache）
//   T6  取指未映射 trap 三元组（mtvec=0xF000_0000 / 跳 0xF000_1000 / 稳态 mepc=0xF000_0000
//       · mcause=2 · reason=2）+ 活性（m1 取指 AR 计数跨陷阱跃迁增长）+ 无 `[FATAL]`
//   T7  `prog_*` 字索引 + 高位截断回绕 · prog_we 优先于 AXI 写 · prog_* 不写 D-TCM
//   T8  构造初值：`itcm_init` 非空 · `dtcm_init` 非空（短/默认零/末字/超长截断）
//   T9  静态输入边界：TB 源码 `axil_*` 8 输入 + `dma_*` 11 输入均显式 tie 0（机械核对）
//   T10 DMA 跨 TCM 窗边界 burst：dma_* 从 kItcm 末字起 2-beat 写 ⇒ beat0 落末字、beat1 回绕到 word0
//       （TCM 从口取低位回绕 · ADR-090 §4 继承边界）+ 写出落点行为证据（x4=末字哨兵 / x5=回绕 word0 数据）
//
// ⚠️ `verify_rst_n_wiring.sh` 纪律：每个提及/模拟 `StreamFullCoreIc` 的 TEST_CASE
//    MUST 调用 quiet_ic(...)（文件作用域 helper · 内含 `set_input_value(io.rst_n, 1u)`）。
// ⚠️ 注释不提 `TcmAxiSlave` 类名（后者由脚本文本判据扫描 · 只说「TCM 从口」）。
#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "core/context.h"
#include "cpu/pipeline/rv32i_full_pipeline.h"
#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_csr.h"
#include "cpu/riscv/rv32i_mem_map.h"
#include "device.h"
#include "simulator.h"
#include "stream_full_core_top.h"
#include "stream_full_core_corpus.h"

#include <cstdint>
#include <fstream>
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <unistd.h>
#define STREAM_FULL_CORE_CAPTURE_STDERR 1
#endif

using namespace ch;

namespace {

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

constexpr std::uint64_t kDecerr = 3u;
constexpr std::uint64_t kPcBase = 0x80000000ull;
constexpr std::uint64_t kItcmLimit = 0x80001000ull;

template <typename T>
std::shared_ptr<T> find_child(const ch::Component &parent, const std::string &local) {
    for (const auto &c : parent.children()) {
        if (c->local_name() != local) continue;
        if (auto p = std::dynamic_pointer_cast<T>(c)) return p;
    }
    return nullptr;
}

using Top = stream_full_core::StreamFullCoreTop;

// ── StreamFullCoreTop 输入 tie（全部输入显式驱动：未驱动输入 = 未定义值）──
void tie_top(Top::io_type &io, Simulator &sim) {
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.prog_addr, 0u);
    sim.set_input_value(io.prog_data, 0u);
    sim.set_input_value(io.axil_awready, 0u);
    sim.set_input_value(io.axil_wready, 0u);
    sim.set_input_value(io.axil_bresp, 0u);
    sim.set_input_value(io.axil_bvalid, 0u);
    sim.set_input_value(io.axil_arready, 0u);
    sim.set_input_value(io.axil_rdata, 0u);
    sim.set_input_value(io.axil_rresp, 0u);
    sim.set_input_value(io.axil_rvalid, 0u);
    sim.set_input_value(io.dma_aw_addr, 0u);
    sim.set_input_value(io.dma_aw_id, 0u);
    sim.set_input_value(io.dma_aw_len, 0u);
    sim.set_input_value(io.dma_aw_size, 0u);
    sim.set_input_value(io.dma_aw_burst, 0u);
    sim.set_input_value(io.dma_aw_valid, 0u);
    sim.set_input_value(io.dma_w_data, 0u);
    sim.set_input_value(io.dma_w_strb, 0u);
    sim.set_input_value(io.dma_w_last, 0u);
    sim.set_input_value(io.dma_w_valid, 0u);
    sim.set_input_value(io.dma_b_ready, 0u);
}

/// 装载固件（字索引 · `ext_rst` 保持 1）；随后释放复位
void load_fw_top(Top::io_type &io, Simulator &sim, const std::vector<std::uint32_t> &fw) {
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < fw.size(); ++i) {
        sim.set_input_value(io.prog_addr, static_cast<std::uint64_t>(i));
        sim.set_input_value(io.prog_data, fw[i]);
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.tick(1);
    sim.set_input_value(io.ext_rst, 0u);
}

/// StreamFullCoreIc 全腿 tie-off（含 `rst_n` = 1 ⇒ 已释放复位）
void quiet_ic(stream_full_core::StreamFullCoreIc::io_type &io, Simulator &sim) {
    sim.set_input_value(io.rst_n, 1u);
    auto quiet_m = [&](auto &m, std::uint64_t a) {
        sim.set_input_value(m.awaddr, a); sim.set_input_value(m.awid, 0u);
        sim.set_input_value(m.awlen, 0u); sim.set_input_value(m.awsize, 3u);
        sim.set_input_value(m.awburst, 1u); sim.set_input_value(m.awvalid, 0u);
        sim.set_input_value(m.wdata, 0u); sim.set_input_value(m.wid, 0u);
        sim.set_input_value(m.wstrb, 0xFu); sim.set_input_value(m.wlast, 1u);
        sim.set_input_value(m.wvalid, 0u); sim.set_input_value(m.bready, 1u);
        sim.set_input_value(m.araddr, a); sim.set_input_value(m.arid, 5u);
        sim.set_input_value(m.arlen, 3u); sim.set_input_value(m.arsize, 3u);
        sim.set_input_value(m.arburst, 1u); sim.set_input_value(m.arvalid, 0u);
        sim.set_input_value(m.rready, 1u);
    };
    quiet_m(io.m0, riscv::kDtcm.base);
    quiet_m(io.m1, riscv::kItcm.base);
    auto quiet_s = [&](auto &s, std::uint64_t a) {
        sim.set_input_value(s.awready, 0u); sim.set_input_value(s.wready, 0u);
        sim.set_input_value(s.bid, 0u); sim.set_input_value(s.bresp, 0u);
        sim.set_input_value(s.bvalid, 0u);
        sim.set_input_value(s.arready, 0u); sim.set_input_value(s.rdata, a);
        sim.set_input_value(s.rid, 0u); sim.set_input_value(s.rresp, 0u);
        sim.set_input_value(s.rlast, 1u); sim.set_input_value(s.rvalid, 0u);
    };
    quiet_s(io.itcm, 0u);
    quiet_s(io.dtcm, 0u);
    sim.tick(1);  // 输入在此拍注册
}

#ifdef STREAM_FULL_CORE_CAPTURE_STDERR
/// 运行期 stderr 抓取（POSIX）—— 断言输出中无 `[FATAL]`
class StderrCapture {
public:
    StderrCapture() {
        const char *base = std::getenv("TMPDIR");
        if (!base || !*base) base = "/tmp";
        const std::string tmpl = std::string(base) + "/stream_full_core_stderr_XXXXXX";
        std::vector<char> buf(tmpl.begin(), tmpl.end());
        buf.push_back('\0');
        fd_ = mkstemp(buf.data());
        path_.assign(buf.data());
        if (fd_ < 0) return;
        saved_ = dup(STDERR_FILENO);
        fflush(stderr);
        dup2(fd_, STDERR_FILENO);
    }
    ~StderrCapture() {
        if (fd_ < 0) return;
        fflush(stderr);
        dup2(saved_, STDERR_FILENO);
        close(saved_);
        close(fd_);
        ::remove(path_.c_str());
    }
    std::string content() const {
        if (fd_ < 0) return {};
        std::string out;
        FILE *f = std::fopen(path_.c_str(), "rb");
        if (!f) return out;
        char buf[4096];
        std::size_t n;
        while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
        std::fclose(f);
        return out;
    }

private:
    int fd_ = -1, saved_ = -1;
    std::string path_;
};
#endif

/// 从源码提取 `__io(...)` 块的端口（名, 方向）集合
std::set<std::string> root_port_decls(const std::string &path) {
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
        out.insert(std::string((*it)[3]) + ":" + std::string((*it)[1]));
    }
    return out;
}

}  // namespace

// ===========================================================================
// S1 结构面：端口面 67（23 输入 / 44 输出）+ 无禁用根口 + 复位单次取反同窗
// ===========================================================================
TEST_CASE("S1 root port surface (67 = 23 in + 44 out), reset single-inversion fanout",
          "[stream][full-core][struct]") {
    auto decls = root_port_decls("examples/stream-full-core/src/stream_full_core_top.h");
    CHECK(decls.size() == 67u);
    std::size_t ins = 0, outs = 0;
    for (const auto &d : decls) {
        const auto pos = d.find(':');
        const std::string name = d.substr(0, pos);
        const std::string dir = d.substr(pos + 1);
        if (dir == "in") ++ins; else ++outs;
        // A1：无 d_*/i_*/line_id/store_count/writeback_count 根口
        CHECK(name.rfind("d_", 0) != 0);
        CHECK(name.rfind("i_", 0) != 0);
        CHECK(name != "line_id");
        CHECK(name != "store_count");
        CHECK(name != "writeback_count");
    }
    CHECK(ins == 23u);
    CHECK(outs == 44u);

    // A4 结构：顶层仅一处 `!io().ext_rst`，同一 `rst_n` 表达式喂 ic + 两 TCM 从口
    std::ifstream f("examples/stream-full-core/src/stream_full_core_top.h");
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string s = ss.str();
    std::regex neg(R"(!io\(\)\.ext_rst)");
    const auto n_neg = static_cast<std::size_t>(
        std::distance(std::sregex_iterator(s.begin(), s.end(), neg), std::sregex_iterator()));
    CHECK(n_neg == 1u);
    CHECK(std::regex_search(s, std::regex(R"(ic\.io\(\)\.rst_n\s*<<=\s*rst_n;)")));
    CHECK(std::regex_search(s, std::regex(R"(itcm_slave\.io\(\)\.rst_n\s*<<=\s*rst_n;)")));
    CHECK(std::regex_search(s, std::regex(R"(dtcm_slave\.io\(\)\.rst_n\s*<<=\s*rst_n;)")));
}

// ===========================================================================
// T1 路由 + 写出落点（两次 store）+ 读回 + obs_* 直通 + axil 恒不活跃
// ===========================================================================
TEST_CASE("T1 D-TCM roundtrip on StreamFullCoreTop: routing, bus-level store evidence, terminal",
          "[stream][full-core][top]") {
    auto dev = std::make_unique<ch::ch_device<Top>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();
    tie_top(io, sim);
    auto core = find_child<riscv_full::Rv32iFullCoreTop>(dev->instance(), "core");
    REQUIRE(core != nullptr);

    const auto fw = stream_full_core_test::program_dtcm_roundtrip();
    load_fw_top(io, sim, fw);

    bool saw_bus_aw0 = false;     // 核 d 腿 AW 地址 kDtcm.base（首选写出落点证据 · AW 拍）
    bool saw_bus_aw1 = false;     // 第二次写：核 d 腿 AW 地址 kDtcm.base+4
    bool saw_bus_w = false;       // 核 d 腿 W 数据（DCacheSync write-through：W 在 AW 后一拍）
    bool bus_store_ok = true;
    std::uint64_t obs_store_events = 0;
    bool obs_store_ok = true;
    bool saw_wb_x4_ok = false;    // 读回：写回 rd=4 data=kSentinel
    bool seen_first_pc = false;
    std::uint64_t first_pc = 0;
    bool fetch_in_window = true;
    bool illegal_ever = false;
    bool axil_active_ever = false;
    std::uint64_t last_wb_rd = 0, last_wb_data = 0;
    bool settled = false;
    int stable_seen = 0;
    bool seen_wb = false;
    for (std::size_t c = 0; c < 600; ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.dbg_id_valid)) == 1u) {
            const auto pc = u64(sim.get_port_value(io.dbg_id_pc));
            if (!seen_first_pc) { seen_first_pc = true; first_pc = pc; }
            if (pc < kPcBase || pc >= kItcmLimit) fetch_in_window = false;
        }
        if (u64(sim.get_port_value(io.dbg_illegal_reason)) != 0u) illegal_ever = true;
        if (u64(sim.get_port_value(io.axil_awvalid)) != 0u ||
            u64(sim.get_port_value(io.axil_wvalid)) != 0u ||
            u64(sim.get_port_value(io.axil_arvalid)) != 0u)
            axil_active_ever = true;
        // 写出落点监视（核 d 腿输出口 = ic m0 上游）：DCacheSync write-through ⇒
        // AW 握手拍锁存数据、W 在下一拍发出 ⇒ AW 与 W **分拍**观测
        if (u64(sim.get_port_value(core->io().d_awvalid)) == 1u) {
            const auto awaddr = u64(sim.get_port_value(core->io().d_awaddr));
            if (awaddr == riscv::kDtcm.base) saw_bus_aw0 = true;
            else if (awaddr == riscv::kDtcm.base + 4ull) saw_bus_aw1 = true;
            else if (awaddr >= riscv::kDtcm.base &&
                     awaddr < riscv::kDtcm.base + riscv::kDtcm.size)
                bus_store_ok = false;
        }
        if (u64(sim.get_port_value(core->io().d_wvalid)) == 1u) {
            const auto wdata = u64(sim.get_port_value(core->io().d_wdata));
            if (wdata == stream_full_core_test::kSentinel) saw_bus_w = true;
            else bus_store_ok = false;
        }
        if (u64(sim.get_port_value(io.obs_data_write_en)) == 1u) {
            ++obs_store_events;
            const auto a = u64(sim.get_port_value(io.obs_data_addr));
            if ((a != riscv::kDtcm.base && a != riscv::kDtcm.base + 4ull) ||
                u64(sim.get_port_value(io.obs_data_write_data)) !=
                    stream_full_core_test::kSentinel)
                obs_store_ok = false;
        }
        if (u64(sim.get_port_value(io.dbg_wb_write_en)) == 1u) {
            last_wb_rd = u64(sim.get_port_value(io.dbg_wb_rd_addr));
            last_wb_data = u64(sim.get_port_value(io.dbg_wb_write_data));
            if (last_wb_rd == 4u && last_wb_data == stream_full_core_test::kSentinel)
                saw_wb_x4_ok = true;
            seen_wb = true;
            stable_seen = 0;
        } else if (seen_wb) {
            ++stable_seen;
            if (stable_seen >= 60) { settled = true; break; }
        }
        sim.tick(1);
    }

    CHECK(seen_first_pc);
    CHECK(first_pc == kPcBase);
    CHECK(fetch_in_window);
    CHECK(saw_bus_aw0);
    CHECK(saw_bus_aw1);
    CHECK(saw_bus_w);
    CHECK(bus_store_ok);
    CHECK(saw_wb_x4_ok);
    CHECK(obs_store_events == 2u);
    CHECK(obs_store_ok);
    CHECK(seen_wb);
    CHECK(last_wb_rd == 10u);
    CHECK(last_wb_data == 42u);
    CHECK(settled);
    CHECK(!illegal_ever);
    CHECK(!axil_active_ever);
    // obs_perf_* 直通有行为证据（非零且退休数 ≥ 13 条指令）
    CHECK(u64(sim.get_port_value(io.obs_perf_cycles)) > 0u);
    CHECK(u64(sim.get_port_value(io.obs_perf_instructions)) >= 13u);
}

// ===========================================================================
// T2 DMA 写路径 + dma_b_id 回显 + B 保持（反压）
// ===========================================================================
TEST_CASE("T2 DMA burst write into I-TCM lands and executes; b_id echoes; B held under backpressure",
          "[stream][full-core][dma]") {
    auto dev = std::make_unique<ch::ch_device<Top>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();
    tie_top(io, sim);
    // 预填延时循环 + 跳 word40 固件（字索引）；释放复位后深入循环，
    // DMA 在循环运行期间写 word40/word41（核心内部共口 mux 由 !ext_rst 复位 ⇒
    // DMA 写路径 MUST 在 ext_rst=0 期间使用 · A3 已知边界）
    load_fw_top(io, sim, stream_full_core_test::program_delay_to_word40());
    sim.tick(1);

    // 手推编码：
    //   word40 = `addi x10, x0, 55` = 0x03700513
    //   word41 = `jal  x0, 0`       = 0x0000006F
    constexpr std::uint32_t kWord40 = 0x03700513u;
    constexpr std::uint32_t kWord41 = 0x0000006Fu;
    constexpr std::uint64_t kDmaId = 0x5u;
    const std::uint64_t kWord40Addr = riscv::kItcm.base + 40ull * 4ull;

    // ── AW（2-beat burst · aw_id 非零 · 写 word40/word41）──
    sim.set_input_value(io.dma_aw_addr, kWord40Addr);
    sim.set_input_value(io.dma_aw_id, kDmaId);
    sim.set_input_value(io.dma_aw_len, 1u);
    sim.set_input_value(io.dma_aw_size, 2u);
    sim.set_input_value(io.dma_aw_burst, 1u);
    sim.set_input_value(io.dma_aw_valid, 1u);
    bool aw_done = false;
    for (int c = 0; c < 500 && !aw_done; ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.dma_aw_ready)) == 1u) aw_done = true;
        sim.tick(1);
    }
    sim.set_input_value(io.dma_aw_valid, 0u);
    REQUIRE(aw_done);

    // ── W beat 0 / beat 1（W 紧跟 AW；先握手后才换 beat）──
    auto send_w = [&](std::uint32_t data, bool last) -> bool {
        sim.set_input_value(io.dma_w_data, data);
        sim.set_input_value(io.dma_w_strb, 0xFu);
        sim.set_input_value(io.dma_w_last, last ? 1u : 0u);
        sim.set_input_value(io.dma_w_valid, 1u);
        int guard = 0;
        bool done = false;
        while (!done && guard < 500) {
            sim.eval_combinational();
            done = u64(sim.get_port_value(io.dma_w_ready)) == 1u;
            sim.tick(1);
            ++guard;
        }
        sim.set_input_value(io.dma_w_valid, 0u);
        return done;
    };
    REQUIRE(send_w(kWord40, false));
    REQUIRE(send_w(kWord41, true));

    // ── B：bready=0 期间保持（bvalid 恒 1 且 id 回显）──
    sim.set_input_value(io.dma_b_ready, 0u);
    bool b_seen = false;
    for (int c = 0; c < 500 && !b_seen; ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.dma_b_valid)) == 1u) b_seen = true;
        sim.tick(1);
    }
    INFO("b_seen=" << b_seen);
    REQUIRE(b_seen);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.dma_b_resp)) == 0u);
    CHECK(u64(sim.get_port_value(io.dma_b_id)) == kDmaId);   // 非零 ID 回显
    sim.tick(1);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.dma_b_valid)) == 1u);    // 反压下保持
    sim.set_input_value(io.dma_b_ready, 1u);
    sim.tick(1);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.dma_b_valid)) == 0u);

    // ── 循环结束跳 word40 ⇒ 执行 DMA 写入指令 ⇒ 末写回 x10 = 55 ──
    std::uint64_t last_rd = 0, last_data = 0;
    bool seen_rd10 = false;
    int quiet_after = 0;
    for (std::size_t c = 0; c < 1200; ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.dbg_wb_write_en)) == 1u) {
            last_rd = u64(sim.get_port_value(io.dbg_wb_rd_addr));
            last_data = u64(sim.get_port_value(io.dbg_wb_write_data));
            if (last_rd == 10u) seen_rd10 = true;
            quiet_after = 0;
        } else if (seen_rd10 && ++quiet_after >= 30) {
            break;
        }
        sim.tick(1);
    }
    CHECK(seen_rd10);
    CHECK(last_rd == 10u);
    CHECK(last_data == 55u);
    CHECK(u64(sim.get_port_value(io.dbg_illegal_reason)) == 0u);
}

// ===========================================================================
// T10 DMA 跨 TCM 窗边界 burst（末字 → 回绕 word0）
// ===========================================================================
TEST_CASE("T10 DMA burst crossing I-TCM window end wraps to word0 (low-bit wrap boundary)",
          "[stream][full-core][dma]") {
    auto dev = std::make_unique<ch::ch_device<Top>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();
    tie_top(io, sim);

    // 手推程序（16 字）：
    //   w0  初值 NOP（DMA beat1 回绕写入 `addi x10, x0, 55` = 0x03700513 · 本测试经 D 侧读回，不执行它）
    //   w1  ADDI x1, x0, 16     ⇒ 延时计数
    //   w2  ADDI x1, x1, -1
    //   w3  BNE  x1, x0, -4     ⇒ 回 w2
    //   w4  JAL  x0, 24         ⇒ PC = w4 + 24 = w10
    //   w10 LUI  x2, 0x80004    ⇒ x2 = 0x8000_4000（kItcm 窗尾后一字）
    //   w11 ADDI x2, x2, -4     ⇒ x2 = 0x8000_3FFC（kItcm 末字）
    //   w12 LW   x4, 0(x2)      ⇒ 读回末字（D-L1 4-beat line fill · 地址仍在窗内）
    //   w13 LUI  x2, 0x80000    ⇒ x2 = 0x8000_0000（kItcm word0）
    //   w14 LW   x5, 0(x2)      ⇒ 读回回绕落点（beat1 写的 word0）
    //   w15 JAL  x0, -56        ⇒ 回 w1（重复延时 + 读回，直到 DMA 完成即可观测）
    std::vector<std::uint32_t> fw(16, riscv::NOP);
    fw[1] = riscv::ADDI(1, 0, 16);
    fw[2] = riscv::ADDI(1, 1, -1);
    fw[3] = riscv::BNE(1, 0, -4);
    fw[4] = riscv::JAL(0, 24);
    fw[10] = riscv::LUI(2, 0x80004u);
    fw[11] = riscv::ADDI(2, 2, -4);
    fw[12] = riscv::LW(4, 2, 0);
    fw[13] = riscv::LUI(2, 0x80000u);
    fw[14] = riscv::LW(5, 2, 0);
    fw[15] = riscv::JAL(0, -56);
    load_fw_top(io, sim, fw);
    sim.tick(1);

    // 手推：beat0 写 kItcm 末字；beat1 地址 +4 = 窗尾（0x8000_4000）经 TCM 从口
    // `bits<TCM_AW-1,0>(>>2)` 回绕到 word0（ADR-090 §4 继承边界）。
    constexpr std::uint32_t kLastWordData = 0xDEADBEEFu;
    constexpr std::uint32_t kWrappedInstr = 0x03700513u;  // addi x10, x0, 55
    constexpr std::uint64_t kDmaId = 0x6u;
    const std::uint64_t kLastWordAddr = riscv::kItcm.base + riscv::kItcm.size - 4ull;

    sim.set_input_value(io.dma_aw_addr, kLastWordAddr);
    sim.set_input_value(io.dma_aw_id, kDmaId);
    sim.set_input_value(io.dma_aw_len, 1u);  // 2 beat
    sim.set_input_value(io.dma_aw_size, 2u);
    sim.set_input_value(io.dma_aw_burst, 1u);
    sim.set_input_value(io.dma_aw_valid, 1u);
    bool aw_done = false;
    for (int c = 0; c < 500 && !aw_done; ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.dma_aw_ready)) == 1u) aw_done = true;
        sim.tick(1);
    }
    sim.set_input_value(io.dma_aw_valid, 0u);
    REQUIRE(aw_done);

    auto send_w = [&](std::uint32_t data, bool last) -> bool {
        sim.set_input_value(io.dma_w_data, data);
        sim.set_input_value(io.dma_w_strb, 0xFu);
        sim.set_input_value(io.dma_w_last, last ? 1u : 0u);
        sim.set_input_value(io.dma_w_valid, 1u);
        int guard = 0;
        bool done = false;
        while (!done && guard < 500) {
            sim.eval_combinational();
            done = u64(sim.get_port_value(io.dma_w_ready)) == 1u;
            sim.tick(1);
            ++guard;
        }
        sim.set_input_value(io.dma_w_valid, 0u);
        return done;
    };
    REQUIRE(send_w(kLastWordData, false));   // beat0 → kItcm 末字
    REQUIRE(send_w(kWrappedInstr, true));    // beat1 → 回绕 word0

    // B：非零 ID 回显 + OKAY；b_ready=1 消费
    bool b_seen = false;
    for (int c = 0; c < 500 && !b_seen; ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.dma_b_valid)) == 1u) b_seen = true;
        sim.tick(1);
    }
    INFO("b_seen=" << b_seen);
    REQUIRE(b_seen);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.dma_b_resp)) == 0u);
    CHECK(u64(sim.get_port_value(io.dma_b_id)) == kDmaId);
    sim.set_input_value(io.dma_b_ready, 1u);
    sim.tick(1);

    // 行为证据（落点）：x4 = 末字哨兵（beat0 落点）；x5 = 回绕 word0 的 4 字节（beat1 落点）
    bool saw_x4 = false, saw_x5 = false, illegal_ever = false;
    for (std::size_t c = 0; c < 4000 && !(saw_x4 && saw_x5); ++c) {
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.dbg_illegal_reason)) != 0u) illegal_ever = true;
        if (u64(sim.get_port_value(io.dbg_wb_write_en)) == 1u) {
            const auto rd = u64(sim.get_port_value(io.dbg_wb_rd_addr));
            const auto data = u64(sim.get_port_value(io.dbg_wb_write_data));
            if (rd == 4u && data == kLastWordData) saw_x4 = true;
            if (rd == 5u && data == kWrappedInstr) saw_x5 = true;
        }
        sim.tick(1);
    }
    CHECK(saw_x4);
    CHECK(saw_x5);
    CHECK_FALSE(illegal_ever);
}

// ===========================================================================
// T3 wrapper 映射写/读非零 ID 回显 + arlen 直通
// ===========================================================================
TEST_CASE("T3 wrapper mapped write/read: non-zero ID echo + arlen passthrough",
          "[stream][full-core][ic]") {
    ch::ch_device<stream_full_core::StreamFullCoreIc> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    quiet_ic(io, sim);

    // ── A. 映射写 m0 → dtcm：awid=7 回显 bid=7，bready=0 期间保持 ──
    sim.set_input_value(io.m0.bready, 0u);
    sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
    sim.set_input_value(io.m0.awid, 7u);
    sim.set_input_value(io.m0.awlen, 0u);
    sim.set_input_value(io.m0.wdata, 0xDEADu);
    sim.set_input_value(io.m0.wstrb, 0xFu);
    sim.set_input_value(io.m0.wlast, 1u);
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.set_input_value(io.m0.wvalid, 1u);
    sim.set_input_value(io.dtcm.awready, 0u);
    sim.set_input_value(io.dtcm.wready, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.dtcm.awvalid)) == 1u);
    CHECK(u64(sim.get_port_value(io.dtcm.awid)) == 7u);       // ID 直通
    sim.set_input_value(io.dtcm.awready, 1u);
    sim.tick(1);
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m0.wvalid, 0u);
    sim.set_input_value(io.dtcm.awready, 0u);
    sim.set_input_value(io.dtcm.wready, 0u);
    sim.set_input_value(io.dtcm.bvalid, 1u);
    sim.set_input_value(io.dtcm.bresp, 0u);
    sim.set_input_value(io.dtcm.bid, 7u);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 1u);
    CHECK(u64(sim.get_port_value(io.m0.bid)) == 7u);          // 真回显（非 0 tie）
    CHECK(u64(sim.get_port_value(io.m0.bresp)) == 0u);
    sim.tick(1);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 1u);       // bready=0 ⇒ 保持
    sim.set_input_value(io.m0.bready, 1u);
    sim.tick(1);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 0u);
    sim.set_input_value(io.dtcm.bvalid, 0u);

    // ── B. 映射读 m1 → itcm：arid=0xC 直通 + arlen=3 直通 + s0 侧 4 拍 R 末拍 rlast ──
    sim.set_input_value(io.m1.araddr, riscv::kItcm.base);
    sim.set_input_value(io.m1.arid, 0xCu);
    sim.set_input_value(io.m1.arlen, 3u);
    sim.set_input_value(io.m1.arvalid, 1u);
    sim.set_input_value(io.itcm.arready, 0u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.itcm.arvalid)) == 1u);
    CHECK(u64(sim.get_port_value(io.itcm.araddr)) == riscv::kItcm.base);
    CHECK(u64(sim.get_port_value(io.itcm.arid)) == 0xCu);     // ID 直通
    CHECK(u64(sim.get_port_value(io.itcm.arlen)) == 3u);      // arlen 直通（误 tie ⇒ 红）
    sim.set_input_value(io.itcm.arready, 1u);
    sim.tick(1);
    sim.set_input_value(io.m1.arvalid, 0u);
    sim.set_input_value(io.itcm.arready, 0u);
    int beats = 0;
    bool id_ok = true, last_ok = true, resp_ok = true;
    for (int i = 0; i < 6 && beats < 4; ++i) {
        sim.set_input_value(io.itcm.rvalid, 1u);
        sim.set_input_value(io.itcm.rdata, 0xBEEFu);
        sim.set_input_value(io.itcm.rresp, 0u);
        sim.set_input_value(io.itcm.rid, 0xCu);
        sim.set_input_value(io.itcm.rlast, (i == 3) ? 1u : 0u);
        sim.eval_combinational();
        if (u64(sim.get_port_value(io.m1.rvalid)) == 1u) {
            ++beats;
            if (u64(sim.get_port_value(io.m1.rid)) != 0xCu) id_ok = false;
            if (u64(sim.get_port_value(io.m1.rresp)) != 0u) resp_ok = false;
            if (u64(sim.get_port_value(io.m1.rlast)) != ((beats == 4) ? 1u : 0u))
                last_ok = false;
        }
        sim.tick(1);
    }
    sim.set_input_value(io.itcm.rvalid, 0u);
    CHECK(beats == 4);
    CHECK(id_ok);
    CHECK(resp_ok);
    CHECK(last_ok);
}

// ===========================================================================
// T4 wrapper 在途复位 + B 代际（复位释放后首拍不得泄漏旧 B）
// ===========================================================================
TEST_CASE("T4 wrapper in-flight reset: stale B does not leak; new txn works after reset",
          "[stream][full-core][rst_n]") {
    ch::ch_device<stream_full_core::StreamFullCoreIc> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    quiet_ic(io, sim);
    sim.set_input_value(io.m0.bready, 0u);   // 压住 B 消费 ⇒ 旧 B 悬置跨复位窗口
    sim.tick(1);

    // 前置：m0 写路由 dtcm（kDtcm）⇒ AW 握手（act=1 · route=1）
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.set_input_value(io.m0.awaddr, riscv::kDtcm.base);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.dtcm.awvalid)) == 1u);
    sim.set_input_value(io.dtcm.awready, 1u);
    sim.tick(1);  // AW 握手
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.dtcm.awready, 0u);
    sim.set_input_value(io.dtcm.bvalid, 1u);  // 旧事务 B 挂起
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 1u);
    sim.tick(1);

    // 复位一拍：act/route 清零；dtcm.bvalid 悬置不动
    sim.set_input_value(io.rst_n, 0u);
    sim.tick(1);
    sim.set_input_value(io.rst_n, 1u);
    sim.tick(1);
    sim.eval_combinational();
    // 代际主判据：route 若残留/act 未清 ⇒ m0.bvalid 会镜像旧 B ⇒ 红
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 0u);

    // 复位后新事务（m0 → itcm 段）走通
    sim.set_input_value(io.m0.awaddr, riscv::kItcm.base);
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.itcm.awvalid)) == 1u);
    sim.set_input_value(io.itcm.awready, 1u);
    sim.tick(1);
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.itcm.awready, 0u);
    sim.set_input_value(io.itcm.bvalid, 1u);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 1u);
    sim.set_input_value(io.m0.bready, 1u);
    sim.tick(1);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 0u);
    sim.set_input_value(io.itcm.bvalid, 0u);
    sim.set_input_value(io.dtcm.bvalid, 0u);
    // 在途门控已释放：新 AW 可再次路由
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.itcm.awvalid)) == 1u);
    sim.set_input_value(io.m0.awvalid, 0u);
}

// ===========================================================================
// T5 DECERR（wrapper 真实腿）：4-beat 读 / 单拍读 / 保持型 B / MMIO 地址直驱
// ===========================================================================
TEST_CASE("T5 DECERR through wrapper legs: 4-beat read, single-beat read, held B, MMIO direct",
          "[stream][full-core][decerr]") {
    ch::ch_device<stream_full_core::StreamFullCoreIc> dev;
    Simulator sim(dev.context());
    auto &io = dev.instance().io();
    quiet_ic(io, sim);

    // ── A. 4-beat 未映射读（m0 · kReserved 段首 · arid=0xB · arlen=3）──
    sim.set_input_value(io.m0.araddr, riscv::kReserved.base);
    sim.set_input_value(io.m0.arid, 0xBu);
    sim.set_input_value(io.m0.arlen, 3u);
    sim.set_input_value(io.m0.arvalid, 1u);
    sim.tick(1);
    // 首拍（接受拍）即 rvalid=1（ERR 自答）
    CHECK(u64(sim.get_port_value(io.m0.rvalid)) == 1u);
    CHECK(u64(sim.get_port_value(io.m0.rresp)) == kDecerr);
    CHECK(u64(sim.get_port_value(io.m0.rdata)) == 0u);
    CHECK(u64(sim.get_port_value(io.m0.rlast)) == 0u);
    CHECK(u64(sim.get_port_value(io.m0.rid)) == 0xBu);
    sim.set_input_value(io.m0.arvalid, 0u);
    int beats = 1;
    bool resp_ok = true, rdata_ok = true, last_ok = true, rid_ok = true;
    for (int i = 0; i < 6 && beats < 4; ++i) {
        sim.tick(1);
        if (u64(sim.get_port_value(io.m0.rvalid)) == 1u) {
            ++beats;
            if (u64(sim.get_port_value(io.m0.rresp)) != kDecerr) resp_ok = false;
            if (u64(sim.get_port_value(io.m0.rdata)) != 0u) rdata_ok = false;
            if (u64(sim.get_port_value(io.m0.rlast)) != ((beats == 4) ? 1u : 0u))
                last_ok = false;
            if (u64(sim.get_port_value(io.m0.rid)) != 0xBu) rid_ok = false;
        }
    }
    CHECK(beats == 4);
    CHECK(resp_ok);
    CHECK(rdata_ok);
    CHECK(last_ok);
    CHECK(rid_ok);

    // ── B. 单拍未映射读（m1 · kDram 段首 · arid=9 · arlen=0）──
    sim.set_input_value(io.m1.araddr, riscv::kDram.base);
    sim.set_input_value(io.m1.arid, 9u);
    sim.set_input_value(io.m1.arlen, 0u);
    sim.set_input_value(io.m1.arvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.m1.rvalid)) == 1u);
    CHECK(u64(sim.get_port_value(io.m1.rresp)) == kDecerr);
    CHECK(u64(sim.get_port_value(io.m1.rlast)) == 1u);
    CHECK(u64(sim.get_port_value(io.m1.rid)) == 9u);
    sim.set_input_value(io.m1.arvalid, 0u);
    sim.tick(1);

    // ── C. 未映射写（m0 · kDram 段外 · awid=3）：末 W 后保持型 B ──
    sim.set_input_value(io.m0.bready, 0u);
    sim.set_input_value(io.m0.awaddr, riscv::kDram.base + riscv::kDram.size);
    sim.set_input_value(io.m0.awid, 3u);
    sim.set_input_value(io.m0.awlen, 0u);
    sim.set_input_value(io.m0.awvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.m0.wready)) == 1u);
    sim.set_input_value(io.m0.awvalid, 0u);
    sim.set_input_value(io.m0.wvalid, 1u);
    sim.set_input_value(io.m0.wdata, 0xABCDu);
    sim.tick(1);
    sim.set_input_value(io.m0.wvalid, 0u);
    sim.tick(1);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 1u);
    CHECK(u64(sim.get_port_value(io.m0.bresp)) == kDecerr);
    CHECK(u64(sim.get_port_value(io.m0.bid)) == 3u);
    sim.tick(1);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 1u);   // bready=0 ⇒ 保持
    sim.set_input_value(io.m0.bready, 1u);
    sim.tick(1);
    sim.eval_combinational();
    CHECK(u64(sim.get_port_value(io.m0.bvalid)) == 0u);

    // ── D. wrapper 腿部直驱 MMIO 地址 ⇒ 同走 ERR ⇒ DECERR（不经核 pre-cache）──
    sim.set_input_value(io.m1.araddr, riscv::kUart.base);
    sim.set_input_value(io.m1.arid, 0x2u);
    sim.set_input_value(io.m1.arlen, 0u);
    sim.set_input_value(io.m1.arvalid, 1u);
    sim.tick(1);
    CHECK(u64(sim.get_port_value(io.m1.rvalid)) == 1u);
    CHECK(u64(sim.get_port_value(io.m1.rresp)) == kDecerr);
    CHECK(u64(sim.get_port_value(io.m1.rid)) == 0x2u);
    sim.set_input_value(io.m1.arvalid, 0u);
    sim.tick(1);
}

// ===========================================================================
// T6 取指未映射 ⇒ trap 三元组 + 活性 + 无 [FATAL]
// ===========================================================================
TEST_CASE("T6 unmapped fetch trap triplet (reason=2, mcause=2, mepc=0xF0000000) + liveness",
          "[stream][full-core][trap]") {
    auto dev = std::make_unique<ch::ch_device<Top>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();
    tie_top(io, sim);
    auto core = find_child<riscv_full::Rv32iFullCoreTop>(dev->instance(), "core");
    REQUIRE(core != nullptr);
    auto pipeline = find_child<riscv::Rv32iFullPipeline>(*core, "pipeline");
    REQUIRE(pipeline != nullptr);
    auto csr = find_child<riscv::CsrBank>(*pipeline, "csr_bank");
    REQUIRE(csr != nullptr);

#ifdef STREAM_FULL_CORE_CAPTURE_STDERR
    StderrCapture capture;
#endif
    // 装载：64 字 NOP 填充 + 5 字 trap 程序（覆盖字索引 0..4）
    std::vector<std::uint32_t> fw = stream_full_core_test::fill_nop();
    const auto prog = stream_full_core_test::program_trap();
    for (std::size_t i = 0; i < prog.size(); ++i) fw[i] = prog[i];
    load_fw_top(io, sim, fw);

    std::uint64_t ar_total = 0, ar_before_trap = 0;
    bool trap_seen = false, ar_prev = false;
    for (std::size_t c = 0; c < 700; ++c) {
        sim.tick(1);
        const std::uint64_t reason = u64(sim.get_port_value(core->io().dbg_illegal_reason));
        if (!trap_seen && reason != 0) {
            trap_seen = true;
            ar_before_trap = ar_total;
        }
        const bool ar = u64(sim.get_port_value(core->io().i_arvalid)) == 1u;
        if (ar && !ar_prev) ++ar_total;
        ar_prev = ar;
    }

    CHECK(trap_seen);
    CHECK(u64(sim.get_port_value(core->io().dbg_illegal_reason)) ==
          stream_full_core_test::kReasonUnknownOpcode);
    CHECK(u64(sim.get_port_value(csr->io().mcause_value)) ==
          stream_full_core_test::kMcauseIllegal);
    CHECK(u64(sim.get_port_value(csr->io().mepc_value)) ==
          stream_full_core_test::kMtvecValue);
    CHECK(u64(sim.get_port_value(csr->io().mtvec_value)) ==
          stream_full_core_test::kMtvecValue);
    CHECK(ar_total > ar_before_trap);   // 陷阱后取指仍在推进（总线未挂死）
    CHECK(ar_total >= 2u);
    CHECK(u64(sim.get_port_value(pipeline->io().dbg_id_pc)) !=
          stream_full_core_test::kTrapTarget);
#ifdef STREAM_FULL_CORE_CAPTURE_STDERR
    const std::string err = capture.content();
    CHECK(err.find("[FATAL]") == std::string::npos);
#endif
}

// ===========================================================================
// T7 prog_* 边界：字索引（高位截断回绕）· 优先于 AXI 写 · 不写 D-TCM
// ===========================================================================
TEST_CASE("T7 prog_* word-index wrap, priority over AXI write, D-TCM untouched",
          "[stream][full-core][prog]") {
    // ── A. 字索引 + 高位截断回绕：经 (1<<kTcmAddrWidth)+i 写入 word i ──
    {
        auto dev = std::make_unique<ch::ch_device<Top>>();
        Simulator sim(dev->context());
        auto &io = dev->instance().io();
        tie_top(io, sim);
        sim.tick(1);
        const auto fw = stream_full_core_test::program_jump_word5();
        sim.set_input_value(io.prog_we, 1u);
        for (std::size_t i = 0; i < fw.size(); ++i) {
            sim.set_input_value(io.prog_addr,
                                (1ull << riscv::kTcmAddrWidth) + i);  // 高位截断回绕
            sim.set_input_value(io.prog_data, fw[i]);
            sim.tick(1);
        }
        sim.set_input_value(io.prog_we, 0u);
        sim.tick(1);
        sim.set_input_value(io.ext_rst, 0u);
        std::uint64_t last_rd = 0, last_data = 0;
        bool seen_wb = false, settled = false;
        int stable = 0;
        for (std::size_t c = 0; c < 500; ++c) {
            sim.eval_combinational();
            if (u64(sim.get_port_value(io.dbg_wb_write_en)) == 1u) {
                last_rd = u64(sim.get_port_value(io.dbg_wb_rd_addr));
                last_data = u64(sim.get_port_value(io.dbg_wb_write_data));
                seen_wb = true;
                stable = 0;
            } else if (seen_wb && ++stable >= 60) {
                settled = true;
                break;
            }
            sim.tick(1);
        }
        CHECK(seen_wb);
        CHECK(settled);
        CHECK(last_rd == 10u);
        CHECK(last_data == 42u);
        CHECK(u64(sim.get_port_value(io.dbg_illegal_reason)) == 0u);
    }

    // ── B. prog_we 不写 D-TCM：I-TCM 装载的程序读 D-TCM word0 得 0（初值）──
    {
        auto dev = std::make_unique<ch::ch_device<Top>>();
        Simulator sim(dev->context());
        auto &io = dev->instance().io();
        tie_top(io, sim);
        sim.tick(1);
        const auto fw = stream_full_core_test::program_dtcm_read();
        // 写 word0 的指令字（若 prog_* 误写 D-TCM，则 D-TCM word0 == 该指令字）
        load_fw_top(io, sim, fw);
        std::uint64_t last_rd = 0, last_data = 0;
        bool seen_wb = false;
        for (std::size_t c = 0; c < 500; ++c) {
            sim.eval_combinational();
            if (u64(sim.get_port_value(io.dbg_wb_write_en)) == 1u) {
                last_rd = u64(sim.get_port_value(io.dbg_wb_rd_addr));
                last_data = u64(sim.get_port_value(io.dbg_wb_write_data));
                seen_wb = true;
            }
            sim.tick(1);
            if (seen_wb && last_rd == 10u) break;
        }
        CHECK(seen_wb);
        CHECK(last_rd == 10u);
        CHECK(last_data == 0u);   // D-TCM 未被 prog_* 改写
    }

    // ── C. prog_we 优先于 AXI 写（DMA 写 I-TCM word40 同期 prog_we 写同字）──
    {
        auto dev = std::make_unique<ch::ch_device<Top>>();
        Simulator sim(dev->context());
        auto &io = dev->instance().io();
        tie_top(io, sim);
        load_fw_top(io, sim, stream_full_core_test::program_delay_to_word40());
        sim.tick(1);

        const std::uint64_t kWord40Addr = riscv::kItcm.base + 40ull * 4ull;
        // DMA 数据面 A = `addi x10, x0, 99`；prog 数据面 B = `addi x10, x0, 55`
        constexpr std::uint32_t kDmaWord = 0x06300513u;
        constexpr std::uint32_t kProgWord = 0x03700513u;

        sim.set_input_value(io.dma_aw_addr, kWord40Addr);
        sim.set_input_value(io.dma_aw_id, 1u);
        sim.set_input_value(io.dma_aw_len, 0u);
        sim.set_input_value(io.dma_aw_size, 2u);
        sim.set_input_value(io.dma_aw_burst, 1u);
        sim.set_input_value(io.dma_aw_valid, 1u);
        bool aw_done = false;
        for (int c = 0; c < 500 && !aw_done; ++c) {
            sim.eval_combinational();
            aw_done = u64(sim.get_port_value(io.dma_aw_ready)) == 1u;
            sim.tick(1);
        }
        sim.set_input_value(io.dma_aw_valid, 0u);
        REQUIRE(aw_done);
        // W beat 与 prog_we 同拍（prog_addr = word40 字索引）：等待期保持 prog_we=1
        sim.set_input_value(io.dma_w_data, kDmaWord);
        sim.set_input_value(io.dma_w_strb, 0xFu);
        sim.set_input_value(io.dma_w_last, 1u);
        sim.set_input_value(io.dma_w_valid, 1u);
        sim.set_input_value(io.prog_we, 1u);
        sim.set_input_value(io.prog_addr, 40u);
        sim.set_input_value(io.prog_data, kProgWord);
        bool w_done = false;
        for (int c = 0; c < 500 && !w_done; ++c) {
            sim.eval_combinational();
            if (u64(sim.get_port_value(io.dma_w_ready)) == 1u) {
                w_done = true;
                sim.tick(1);  // W 握手拍：TCM 写被 prog_we 覆盖（prog_data = B）
                break;
            }
            sim.tick(1);
        }
        REQUIRE(w_done);
        sim.set_input_value(io.dma_w_valid, 0u);
        sim.set_input_value(io.prog_we, 0u);
        // 等 B 出现（确认 W 已落）
        bool b_seen = false;
        for (int c = 0; c < 500 && !b_seen; ++c) {
            sim.eval_combinational();
            if (u64(sim.get_port_value(io.dma_b_valid)) == 1u) b_seen = true;
            sim.tick(1);
        }
        REQUIRE(b_seen);
        sim.set_input_value(io.dma_b_ready, 1u);
        sim.tick(1);
        sim.set_input_value(io.dma_b_ready, 0u);

        // 延时循环结束跳 word40 ⇒ 执行 word40：prog 值 B=55（若 AXI 覆盖 ⇒ 99 ⇒ 红）
        std::uint64_t last_rd = 0, last_data = 0;
        bool seen_rd10 = false;
        int quiet_after = 0;
        for (std::size_t c = 0; c < 1200; ++c) {
            sim.eval_combinational();
            if (u64(sim.get_port_value(io.dbg_wb_write_en)) == 1u) {
                last_rd = u64(sim.get_port_value(io.dbg_wb_rd_addr));
                last_data = u64(sim.get_port_value(io.dbg_wb_write_data));
                if (last_rd == 10u) seen_rd10 = true;
                quiet_after = 0;
            } else if (seen_rd10 && ++quiet_after >= 30) {
                break;
            }
            sim.tick(1);
        }
        CHECK(seen_rd10);
        CHECK(last_rd == 10u);
        CHECK(last_data == 55u);
    }
}

// ===========================================================================
// T8 构造初值：itcm_init / dtcm_init 各自非空 + 默认空 / 短 / 末字 / 超长截断
// ===========================================================================
TEST_CASE("T8 constructor init paths: itcm_init, dtcm_init (short/default/last-word/oversize)",
          "[stream][full-core][init]") {
    using Vec = std::vector<std::uint32_t>;
    auto run_prog = [](const Vec &itcm_init, const Vec &dtcm_init, std::size_t cycles) {
        auto dev = std::make_unique<ch::ch_device<Top, const Vec &, const Vec &>>(
            itcm_init, dtcm_init);
        Simulator sim(dev->context());
        auto &io = dev->instance().io();
        tie_top(io, sim);
        sim.set_input_value(io.ext_rst, 1u);
        sim.tick(1);
        sim.set_input_value(io.ext_rst, 0u);
        std::uint64_t last_rd = 0, last_data = 0;
        bool seen_wb = false;
        for (std::size_t c = 0; c < cycles; ++c) {
            sim.eval_combinational();
            if (u64(sim.get_port_value(io.dbg_wb_write_en)) == 1u) {
                last_rd = u64(sim.get_port_value(io.dbg_wb_rd_addr));
                last_data = u64(sim.get_port_value(io.dbg_wb_write_data));
                seen_wb = true;
            }
            sim.tick(1);
            if (seen_wb && last_rd == 10u) break;
        }
        return std::make_pair(last_rd, last_data);
    };

    // ── A. itcm_init 非空：程序直接取自初值（word0 = addi x10,x0,7）──
    {
        const Vec itcm = stream_full_core_test::program_itcm_init();
        const auto r = run_prog(itcm, Vec{}, 400);
        CHECK(r.first == 10u);
        CHECK(r.second == 7u);
    }
    // ── B. dtcm_init 非空：程序读 D-TCM word0 = 0x12345678 ──
    {
        const Vec itcm = stream_full_core_test::program_dtcm_read();
        const Vec dtcm{0x12345678u};
        const auto r = run_prog(itcm, dtcm, 500);
        CHECK(r.first == 10u);
        CHECK(r.second == 0x12345678u);
    }
    // ── C. 默认空 = 零变化：同程序读 D-TCM word0 = 0 ──
    {
        const Vec itcm = stream_full_core_test::program_dtcm_read();
        const auto r = run_prog(itcm, Vec{}, 500);
        CHECK(r.first == 10u);
        CHECK(r.second == 0u);
    }
    // ── D. 末字边界 + 超长截断：vector 长度 4096+8，仅 index 4095 = 0xCAFEBABE ──
    {
        Vec itcm = stream_full_core_test::fill_nop();
        // w0 LUI x2, 0x80014 ⇒ 0x8001_4000；w1 ADDI x2, x2, -4 ⇒ 0x8001_3FFC（D-TCM 末字）
        itcm[0] = riscv::LUI(2, 0x80014u);
        itcm[1] = riscv::ADDI(2, 2, -4);
        itcm[2] = riscv::LW(4, 2, 0);
        itcm[3] = riscv::ADDI(10, 4, 0);
        itcm[4] = riscv::JAL(0, 0);
        Vec dtcm(1u << riscv::kTcmAddrWidth, 0u);
        dtcm[dtcm.size() - 1] = 0xCAFEBABEu;
        dtcm.push_back(0xDEAD0001u);   // 超出容量的尾巴：MUST 被截断（无害）
        dtcm.push_back(0xDEAD0002u);
        const auto r = run_prog(itcm, dtcm, 500);
        CHECK(r.first == 10u);
        CHECK(r.second == 0xCAFEBABEu);
    }
}

// ===========================================================================
// T9 静态输入边界（源码机械核对）：TB 显式 tie 全部 axil/dma 输入
// ===========================================================================
TEST_CASE("T9 TB source ties all 8 axil inputs and all 11 dma inputs explicitly",
          "[stream][full-core][struct]") {
    std::ifstream f("examples/stream-full-core/tb_stream_full_core.cpp");
    REQUIRE(f.good());
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string s = ss.str();
    const char *axil_in[] = {"axil_awready", "axil_wready", "axil_bresp", "axil_bvalid",
                             "axil_arready", "axil_rdata",  "axil_rresp", "axil_rvalid"};
    const char *dma_in[] = {"dma_aw_addr", "dma_aw_id",   "dma_aw_len",   "dma_aw_size",
                            "dma_aw_burst", "dma_aw_valid", "dma_w_data",  "dma_w_strb",
                            "dma_w_last",  "dma_w_valid",  "dma_b_ready"};
    for (const char *name : axil_in) {
        const std::string pat = "set_input_value(io." + std::string(name) + ", 0u)";
        INFO(pat);
        CHECK(s.find(pat) != std::string::npos);
    }
    for (const char *name : dma_in) {
        const std::string pat = "set_input_value(io." + std::string(name) + ", 0u)";
        INFO(pat);
        CHECK(s.find(pat) != std::string::npos);
    }
}
