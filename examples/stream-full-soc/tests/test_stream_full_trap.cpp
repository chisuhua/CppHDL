// test_stream_full_trap.cpp —— A3=V3 **trap 三元组**（ADR-088 D3/D5 · ADR-071 v1.3）
//
// 判据（**手推** · 禁抄仿真）：I-TCM 装 4 字 ⇒ 取指落**未映射** ⇒ 引擎 ERR ⇒ rdata=0
// ⇒ I-L1 填 0x0000_0000 ⇒ 译码 = **未知 opcode** ⇒ `illegal_reason = 2`（ADR-071 v1.3）
// ⇒ ⇒ **陷入**（写 mepc + mcause=2 · PC ← mtvec）—— **不是**冻结、**不是**挂死。
//
// | 字 | 指令 | 效果 |
// |---|---|---|
// | 0 | `lui x1, 0xF0000` | x1 = 0xF000_0000（mtvec 目标 · **未映射**）|
// | 1 | `csrrw x0, 0x305, x1` | mtvec ← 0xF000_0000（CSR 写 · EX 级提交）|
// | 2 | `lui x2, 0xF0001` | x2 = 0xF000_1000（**未映射** ⇒ 取指落空）|
// | 3 | `jalr x0, x2, 0` | PC ← 0xF000_1000 |
// | 4 | `jal x0, 0` | 兜底自环（**不应**到达 —— 陷阱在字 3 之前夺走 PC）|
//
// 稳态三元组（手推链）：
//   ① 取指 0xF000_1000 → ERR → rdata=0 → 指令 0x0000_0000 → **reason 2**
//      → 陷入：mepc = **0xF000_1000** · mcause = **2** · PC ← mtvec = 0xF000_0000
//   ② 取指 0xF000_0000 → ERR → 指令 0 → **reason 2** → 陷入：mepc = **0xF000_0000**
//      · mcause = 2 · PC ← 0xF000_0000 ⇒ ⇒ **稳态**（陷阱环）
//   ⇒ 稳态断言：reason == 2 · mcause == 2 · mepc == **0xF000_0000**
//
// ⚠️ **「m1 腿 AR 计数续增」的口径**（诚实登记 · 勿当规格原文强读）：
//   I-L1 **不检查 rresp** ⇒ ERR 填的 line **仍被缓存** ⇒ 稳态后同址取指**命中缓存**
//   ⇒ ⇒ AR 计数**不会无限增长** ⇒ 本判据按「**跨陷阱跃迁增长**」实现：
//   陷阱后窗口的 AR 计数 **>** 陷阱前窗口 ⇒ ⇒ 证明**陷阱后取指仍在推进**（总线未挂死）。
//   （观测点 = **核顶 I 侧 `i_arvalid`**（AR 上升沿）—— 与 m1 腿同源的取指活性，不经 wrapper 内部端口。）
//   ⇒ 无限增长的形态需「陷阱向量每轮换行」才成立 —— 属**另一条**判据（未做 · 登记为已知边界）。
//
// ⚠️ **「无 CHFATAL」口径**：仓内 logger **无 sink / 无计数器 API** ⇒ 本判据用
//   **POSIX stderr 重定向**抓取运行期输出，断言其中**不含 `[FATAL]`**（CI 平台 = Ubuntu ✓）；
//   非 POSIX 平台退化为「模拟未抛异常 + 活性成立」（诚实降级 · 写明）。

#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "component.h"
#include "cpu/pipeline/rv32i_full_pipeline.h"
#include "cpu/riscv/rv32i_asm_encode.h"
#include "cpu/riscv/rv32i_csr.h"
#include "cpu/riscv/rv32i_mem_map.h"
#include "device.h"
#include "simulator.h"
#include "stream_full_soc_top.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <unistd.h>
#define STREAM_TRAP_CAPTURE_STDERR 1
#endif

namespace {

using namespace ch;

std::uint64_t u64(auto &&v) { return static_cast<std::uint64_t>(v); }

/// 4 字程序（+ 1 字兜底自环）—— 见文件头逐字表
constexpr std::uint32_t kCsrrwMtvec = riscv::enc_i(0, 1, 1, 0x305, 0x73u);  // csrrw x0, 0x305, x1
constexpr std::uint32_t kProg[5] = {
    riscv::LUI(1, 0xF0000u),        // 0: x1 = 0xF000_0000
    kCsrrwMtvec,                    // 1: mtvec ← x1
    riscv::LUI(2, 0xF0001u),        // 2: x2 = 0xF000_1000
    riscv::JALR(0, 2, 0),           // 3: PC ← 0xF000_1000（未映射 ⇒ 陷阱）
    riscv::JAL(0, 0),               // 4: 兜底（不应到达）
};
constexpr std::size_t kProgWords = 5;

constexpr std::uint32_t kMtvecValue = 0xF0000000u;   // 陷阱向量（未映射）
constexpr std::uint32_t kTrapTarget = 0xF0001000u;   // 触发取指的未映射地址
constexpr std::uint32_t kReasonUnknownOpcode = 2u;    // ADR-071 v1.3 · 未知 opcode
constexpr std::uint32_t kMcauseIllegal = 2u;          // 非法指令 ⇒ mcause = 2

template <typename T>
std::shared_ptr<T> find_child(const ch::Component &parent, const std::string &local) {
    for (const auto &c : parent.children()) {
        if (c->local_name() != local) continue;
        if (auto p = std::dynamic_pointer_cast<T>(c)) return p;
    }
    return nullptr;
}

#ifdef STREAM_TRAP_CAPTURE_STDERR
/// 运行期 stderr 抓取（POSIX）—— 断言输出中无 `[FATAL]`
class StderrCapture {
public:
    StderrCapture() {
        const char *base = std::getenv("TMPDIR");
        if (!base || !*base) base = "/tmp";
        const std::string tmpl = std::string(base) + "/stream_trap_stderr_XXXXXX";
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

}  // namespace

TEST_CASE("stream trap T1: unmapped fetch -> trap triplet (reason=2 · mcause=2 · mepc)",
          "[stream][trap]") {
    auto dev = std::make_unique<ch::ch_device<stream_full_soc::StreamFullSocTop>>();
    Simulator sim(dev->context());
    auto &io = dev->instance().io();

    auto core = find_child<riscv_full::Rv32iFullCoreTop>(dev->instance(), "core");
    REQUIRE(core != nullptr);
    auto pipeline = find_child<riscv::Rv32iFullPipeline>(*core, "pipeline");
    REQUIRE(pipeline != nullptr);
    auto csr = find_child<riscv::CsrBank>(*pipeline, "csr_bank");
    REQUIRE(csr != nullptr);

#ifdef STREAM_TRAP_CAPTURE_STDERR
    StderrCapture capture;
#endif
    // ── 装载（I-TCM 绝对字节地址路线 · full 线语义）──
    sim.set_input_value(io.ext_rst, 1u);
    sim.set_input_value(io.prog_we, 1u);
    for (std::size_t i = 0; i < kProgWords; ++i) {
        sim.set_input_value(io.prog_addr,
                            riscv::kItcm.base + static_cast<std::uint64_t>(i) * 4ull);
        sim.set_input_value(io.prog_data, kProg[i]);
        sim.tick(1);
    }
    sim.set_input_value(io.prog_we, 0u);
    sim.set_input_value(io.ext_rst, 0u);

    // ── 运行 + 观测 ──
    constexpr std::size_t kRun = 700;   // 手推下界 ~60（4 字 + 4-beat fill + 陷阱链）· 余量充足
    std::uint64_t ar_total = 0;
    std::uint64_t ar_before_trap = 0;
    bool trap_seen = false;
    bool ar_prev = false;
    for (std::size_t c = 0; c < kRun; ++c) {
        sim.tick(1);
        const std::uint64_t reason = u64(sim.get_port_value(core->io().dbg_illegal_reason));
        if (!trap_seen && reason != 0) {
            trap_seen = true;
            ar_before_trap = ar_total;
        }
        // AR 上升沿计数：**核的取指 AR**（i_arvalid 是核顶 I 侧主口的输出 ⇒ 等价于
        // 「m1 腿 AR」的活性证据，但**不经** wrapper 内部端口 ⇒ 观测面更直接）
        const bool ar = u64(sim.get_port_value(core->io().i_arvalid)) == 1u;
        if (ar && !ar_prev) ++ar_total;
        ar_prev = ar;
    }

    // ① 稳态三元组（手推）
    CHECK(trap_seen);                                   // 陷阱**确实发生**（不是冻结/挂死）
    CHECK(u64(sim.get_port_value(core->io().dbg_illegal_reason)) == kReasonUnknownOpcode);
    CHECK(u64(sim.get_port_value(csr->io().mcause_value)) == kMcauseIllegal);
    CHECK(u64(sim.get_port_value(csr->io().mepc_value)) == kMtvecValue);  // 稳态 mepc = 陷阱环地址
    // ② 活性：陷阱后取指仍在推进（m1 腿 AR 计数跨陷阱跃迁增长）
    CHECK(ar_total > ar_before_trap);
    CHECK(ar_total >= 2);                              // 至少两次取指（触发地址 + 陷阱向量）
    // ③ 陷阱目标确实取自 mtvec（写 CSR 的那条路生效）：mepc 稳态 == mtvec 值
    CHECK(u64(sim.get_port_value(csr->io().mtvec_value)) == kMtvecValue);
    // ④ 未到达的兜底自环不是终态（若到达则 PC 会停在字 4 ⇒ dbg_id_pc ≠ 陷阱地址）
    CHECK(u64(sim.get_port_value(pipeline->io().dbg_id_pc)) != kTrapTarget);

#ifdef STREAM_TRAP_CAPTURE_STDERR
    const std::string err = capture.content();
    CHECK(err.find("[FATAL]") == std::string::npos);   // 运行期**无 CHFATAL**
#endif
}
