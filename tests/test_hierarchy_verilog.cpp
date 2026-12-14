// tests/test_hierarchy_verilog.cpp
//
// 层次化 RTL 输出 · T3-④（层次发射）的判据。
//
// 判据面（本文件覆盖的部分，逐条对应 change 的 Acceptance）：
//   · 三层设计 ⇒ **3 个 module + 2 条实例化语句**；
//   · RTL 顶层 module 的端口表 MUST 与扁平产物**逐字逐序相同**；
//   · 非根 module 的端口 ⊇ 自身 `ch_in` ∪ `ch_out`（且**已由父层驱动也算**）；
//   · 零跨 module `assign`（父层只用实例端口映射）；
//   · clock / reset **分开判**（纯 RAM 写 module 只要 clock）；
//   · 产物**确定性**（两次生成逐字节相同）；
//   · 错误模型：校验失败 ⇒ `ok == false` + 无新文件；
//   · **G1 命名序号**（ADR-060 v1.12 §2.3）：同类型多实例的 module 名按**实例路径的
//     字节字典序**编号（与组件创建顺序无关）· 同 base **不同类型** ⇒ 编号前拒绝。

#include "catch_amalgamated.hpp"

#include "ch.hpp"
#include "bundle/stream_bundle.h"
#include "codegen_naming.h"
#include "codegen_verilog.h"
#include "device.h"
#include "hierarchy_verilog.h"
#include "module.h"

// ⚠️ **内部**判据（G2 的机械形态）：`expected ⊆ actual` + 名字唯一
//    ⇒ ⇒ 单测**直接**喂构造好的端口表（否则「缺端口」这条路径在正确实现下不可达）
#include "../src/hierarchy_port_check.h"

// ⚠️ **内部**判据（映射表的内在一致性 · ADR-058 §2.2 · B1）
//    ⇒ ⇒ 发射器与单测**共用同一份**检查器（否则单测只能证明「自己和自己一致」）
#include "../src/hierarchy_signal_map_check.h"

// ⚠️ **内部**判据（顶层端口集合的两条精确判据 · ADR-058 §2.2 ②③ · B2）
#include "../src/hierarchy_port_set_check.h"

#include <algorithm>
#include <cstdio>
#include <sys/stat.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

// 探针矩阵的「证据 tag 真实存在」校验需要本文件路径（CMake 注入；
// 未注入时为空字符串 ⇒ 该判据 fail-closed 转红，而不是静默跳过）。
#ifndef HIER_TEST_SOURCE
#define HIER_TEST_SOURCE ""
#endif

using namespace ch;
using namespace ch::core;

namespace {

/// 层次化产物的输出目录。
///
/// ⚠️ **本目录 MUST 由测试自己创建**（既有缺陷的修复 · 2026-11-07 · P8 实施期发现）：
///    原实现是 `const char *kOutDir = "/tmp/opencode/hieremit";` ⇒ ⇒ **从不创建**
///    ⇒ ⇒ 干净机器上 `toVerilogHierarchical` 打不开 `<path>.tmp` ⇒ ⇒
///    **26 条断言全红**（实测：`git stash` 到 HEAD 后**同样复现** ⇒ ⇒ 证实是
///    **既有缺陷**，**不是** P8 引入的）⇒ ⇒ 而 CI **不创建**该目录（`ci.yml` 零命中）
///    ⇒ ⇒ 即「全新 runner 上本 target 必然红」⇒ ⇒ 本 fix 让判据**自足**。
std::string kOutDir() {
    static const std::string dir = [] {
        const std::string d = "/tmp/opencode/hieremit";
        // ⚠️ **MUST 逐级建**（★ critic SHOULD_FIX-1）：`mkdir` 是**单层**的 ⇒
        //    ⇒ 全新 runner 上 `/tmp/opencode` **不存在** ⇒ ⇒ 单层 mkdir **仍失败**
        //    ⇒ ⇒ 「判据自足」就成了空话。逐段建 ⇒ ⇒ 每一级已存在时 EEXIST 无害。
        ::mkdir("/tmp", 0755);
        ::mkdir("/tmp/opencode", 0755);
        ::mkdir(d.c_str(), 0755);
        return d;
    }();
    return dir;
}

std::string read_file(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool file_exists(const std::string &path) {
    std::ifstream in(path, std::ios::binary);
    return in.good();
}

/// 该文件里某个 module 的文本（`module <name> (...)` 到下一个 `module ` 之前）
std::string module_text(const std::string &all, const std::string &name) {
    const std::string head = "module " + name + " (";
    const auto at = all.find(head);
    if (at == std::string::npos) {
        return {};
    }
    const auto next = all.find("\nmodule ", at + head.size());
    return all.substr(at, next == std::string::npos ? std::string::npos : next - at);
}

/// ★ **剥掉「合成物」的产物注释行**（ADR-060 §2.4.1.1 的 `// CppHDL-synth: …`）。
///
/// ⚠️ **为什么需要**：产物注释**合法地含**合成物的名字 ⇒ ⇒ 「端口表内该名字出现几次」
/// **不再**等于「声明几次」⇒ ⇒ 计数类判据 MUST 在**剥掉注释**的文本上做
/// ⇒ ⇒ 否则会把**合规**的注释误判成「重复声明」。
std::string strip_synth_comments(const std::string &text) {
    std::string out;
    out.reserve(text.size());
    std::size_t pos = 0;
    while (pos <= text.size()) {
        const std::size_t nl = text.find('\n', pos);
        const std::string line =
            text.substr(pos, (nl == std::string::npos ? text.size() : nl) - pos);
        if (line.find("// CppHDL-synth:") == std::string::npos) {
            out += line;
            if (nl != std::string::npos) {
                out += '\n';
            }
        }
        if (nl == std::string::npos) {
            break;
        }
        pos = nl + 1;
    }
    return out;
}

std::size_t count_occurrences(const std::string &haystack, const std::string &needle) {
    std::size_t n = 0;
    for (auto at = haystack.find(needle); at != std::string::npos;
         at = haystack.find(needle, at + needle.size())) {
        ++n;
    }
    return n;
}

/// ★ `// CppHDL-synth: <kind> ` 的出现次数（`kind` = `implicit port` / `net`）。
///
/// ⚠️ **两类 MUST 分别计数**（R3.3）：1 条边常合成 k 个**端口** + 1 根**网**
///    ⇒ ⇒ 「两类之和 == 边数」是**假**判据 ⇒ ⇒ 两个计数各自有自己的期望值。
std::size_t count_synth_comments(const std::string &text, const std::string &kind) {
    return count_occurrences(text, "// CppHDL-synth: " + kind + " ");
}

/// ★ 诊断里 `[n]` 编号的行数（`^\s*\[<digits>\]` · 不含 `[<非数字>]`）
std::size_t count_indexed_lines(const std::string &text) {
    std::size_t n = 0;
    std::size_t pos = 0;
    while (pos <= text.size()) {
        const std::size_t nl = text.find('\n', pos);
        const std::string line =
            text.substr(pos, (nl == std::string::npos ? text.size() : nl) - pos);
        std::size_t i = line.find_first_not_of(" \t");
        if (i != std::string::npos && line[i] == '[') {
            const std::size_t rb = line.find(']', i);
            if (rb != std::string::npos && rb > i + 1) {
                bool digits = true;
                for (std::size_t k = i + 1; k < rb; ++k) {
                    if (line[k] < '0' || line[k] > '9') {
                        digits = false;
                        break;
                    }
                }
                if (digits) {
                    ++n;
                }
            }
        }
        if (nl == std::string::npos) {
            break;
        }
        pos = nl + 1;
    }
    return n;
}

/// ★ 取 `marker` **紧前面**那个整数（`… <N><marker> …`；允许中间有空格）
///    · 找不到 ⇒ `-1`（⇒ ⇒ 调用方的 `==` 断言自然转红 ⇒ ⇒ **不**静默通过）
///    ⚠️ 「首行计数 == 实际列出的条目数」是用户可见判据（R3.1 ③）
///    ⇒ ⇒ MUST 从**诊断文本**里解析，而不是拿一个常量去比（否则计数写死也能绿）
long count_before(const std::string &text, const std::string &marker) {
    const auto at = text.find(marker);
    if (at == std::string::npos) {
        return -1;
    }
    std::size_t end = at;
    while (end > 0 && text[end - 1] == ' ') {
        --end;
    }
    std::size_t beg = end;
    while (beg > 0 && text[beg - 1] >= '0' && text[beg - 1] <= '9') {
        --beg;
    }
    if (beg == end) {
        return -1;
    }
    return std::stol(text.substr(beg, end - beg));
}

// ── DUT ①：三层（全部成层）───────────────────────────────────────────────
class L3 : public ch::Component {
public:
    CH_HIERARCHY_LAYER("l3_unit");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch_reg<ch_uint<8>> r{0_d};   // ⇒ 需要 clock + reset
    L3(ch::Component *p = nullptr, const std::string &n = "leaf") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        r->next = io().din;
        io().dout <<= r;
    }
};

class M3 : public ch::Component {
public:
    CH_HIERARCHY_LAYER("m3_unit");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<L3> leaf{"leaf"};
    M3(ch::Component *p = nullptr, const std::string &n = "mid") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= leaf.io().dout;
    }
};

class T3 : public ch::Component {
public:
    CH_HIERARCHY_LAYER("t3_unit");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<M3> mid{"mid"};
    T3(ch::Component *p = nullptr, const std::string &n = "top") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        mid.io().din <<= io().din;
        io().dout <<= mid.io().dout;
    }
};

// ── DUT ②：只有 mem 写端口的成层子模块（⇒ 要 clock，**不要** reset）────────
class RamWriter : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ram_writer");
    __io(ch_in<ch_uint<4>> addr; ch_in<ch_uint<8>> wdata; ch_in<ch_bool> we;)
    ch_mem<ch_uint<8>, 16> mem{"mem"};
    RamWriter(ch::Component *p = nullptr, const std::string &n = "wr") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { mem.write(io().addr, io().wdata, io().we); }
};

class RamTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ram_top");
    __io(ch_in<ch_uint<4>> addr; ch_in<ch_uint<8>> wdata; ch_in<ch_bool> we;)
    ch::ch_module<RamWriter> wr{"wr"};
    RamTop(ch::Component *p = nullptr, const std::string &n = "top") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        wr.io().addr <<= io().addr;
        wr.io().wdata <<= io().wdata;
        wr.io().we <<= io().we;
    }
};

// ── DUT ②b：**全 inline**（三个组件都不声明成层）⇒ 单 module ⇒ 与扁平逐字节相同
class IA : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch_reg<ch_uint<8>> r{0_d};
    IA(ch::Component *p = nullptr, const std::string &n = "a") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        r->next = io().din;
        io().dout <<= r;
    }
};

class IB : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<IA> a{"a"};
    IB(ch::Component *p = nullptr, const std::string &n = "b") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        a.io().din <<= io().din;
        io().dout <<= a.io().dout;
    }
};

class IInline : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<IB> b{"b"};
    IInline(ch::Component *p = nullptr, const std::string &n = "top") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        b.io().din <<= io().din;
        io().dout <<= b.io().dout;
    }
};

// ── DUT ④：**两条**兄弟边（⇒ ⇒ 两条「需要隐式端口合成」的边）────────────
//    ⇒ ⇒ 用例 MUST 有**两条** ⇒ ⇒ 否则「报全部」与「报第一条」不可区分
class SibLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("sib_leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    SibLeaf(ch::Component *p = nullptr, const std::string &n = "leaf") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class TwoSiblingTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("two_sibling_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<SibLeaf> a{"a"};
    ch::ch_module<SibLeaf> b{"b"};
    ch::ch_module<SibLeaf> c{"c"};
    ch::ch_module<SibLeaf> d{"d"};
    TwoSiblingTop(ch::Component *p = nullptr, const std::string &n = "top") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        a.io().din <<= io().din;
        b.io().din <<= a.io().dout;    // ⚠️ 兄弟边 ①
        c.io().din <<= io().din;
        d.io().din <<= c.io().dout;    // ⚠️ 兄弟边 ②
        io().dout <<= b.io().dout;
    }
};

// ── DUT ⑤：**父层读子成员的内部寄存器** ⇒ ⇒ ADR-060 §2.1 **行 2** ───────
//    （子侧端点**不是**子端口 ⇒ ⇒ 必须合成**子侧 output** 端口）
class InnerRow2 : public ch::Component {
public:
    CH_HIERARCHY_LAYER("inner_row2");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch_reg<ch_uint<8>> acc{0_d};    // ⚠️ 内部寄存器（**不是**端口）
    InnerRow2(ch::Component *p = nullptr, const std::string &n = "inner")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        acc->next = io().din;
        io().dout <<= acc;
    }
};

class OuterRow2 : public ch::Component {
public:
    CH_HIERARCHY_LAYER("outer_row2");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<InnerRow2> inner{"inner"};
    OuterRow2(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        inner.io().din <<= io().din;
        // ⚠️⚠️ 父层读**子成员的内部寄存器** ⇒ ⇒ 行 2 的典型形态
        io().dout <<= inner.instance().acc;
    }
};

// ── DUT ⑤b：**可合成**样本（**端口 + 网** · N = 2 条边）──────────────────
//    R3.2b 的四约束：① 矩阵内可合成 ② **N ≥ 2** 条可合成边 ③ 含**端口 + 网**
//    ④ 无悬空 `ch_in`。
//    ⚠️ 仓内既有的四个候选**各缺一条**（实测选定过程）：
//      · `TwoSiblingTop`（2 边）⇒ ⇒ 只有**网**，无端口
//      · `OuterRow2` / `OuterRow1` / `SibLeaf` 单例（1 边）⇒ ⇒ N < 2
//      · `sibling_wire` 的样本 = `TwoSiblingTop` ⇒ ⇒ 同第一条
//    ⇒ ⇒ 故新增本样本 = **行 2（合成端口）+ 兄弟边（合成网）各一条**。
//    ⚠️ 行 2 用的是既有 `InnerRow2`（`acc` 是**子内部寄存器** ⇒ ⇒ 不是子端口）。
class MixRow2SiblingTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mix_row2_sibling_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<InnerRow2> inner{"inner"};
    ch::ch_module<SibLeaf> a{"a"};
    ch::ch_module<SibLeaf> b{"b"};
    MixRow2SiblingTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        inner.io().din <<= io().din;
        a.io().din <<= io().din;
        b.io().din <<= a.io().dout;          // ⚠️ 兄弟边 ⇒ ⇒ 共同祖先内的**中转网**
        io().dout <<= inner.instance().acc;  // ⚠️ 行 2 ⇒ ⇒ 子侧**合成 output 端口**
    }
};

// ── DUT ⑩：**兄弟边 + 父 `output` 端口消费同一子输出**（ADR-070 §4.2 ④ · R21-A 负向对照 c）
//    = RV32I 21–23 条（`dtcm.unnamed_output` 既喂兄弟 `pipeline` 又被 `obs_data_rdata` 观测）
//    的**最小形态** ⇒ ⇒ H-B 登记落点网后：`.dout(<wire>)` **一次** + `assign dout = <wire>;`
class MixLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mix_leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    MixLeaf(ch::Component *p = nullptr, const std::string &n = "leaf") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class MixSharedConsumerTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mix_shared_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MixLeaf> a{"a"};
    ch::ch_module<MixLeaf> b{"b"};
    MixSharedConsumerTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        a.io().din <<= io().din;
        b.io().din <<= a.io().dout;   // ⚠️ 兄弟边 ⇒ 共同祖先内的中转网
        io().dout <<= a.io().dout;    // ⚠️ 父 **output 端口** 消费同一个子输出
    }
};

// ═════════════════════════════════════════════════════════════════════════
// ★ A1（2026-12-13 · 裁决记录 §2.8 · M19 闭合的**整类缺失**）的最小复现形态
// ═════════════════════════════════════════════════════════════════════════
// ⚠️ **形态**：「**成层**子 module 的 `ch_out` 驱动**父侧 inline** 的 `ch_in`」
//    · `prod`（`MixLeaf`）**成层** ⇒ 它的 `ch_out` 在**子 module** 内；
//    · `icons`（**不**声明成层 ⇒ inline）⇒ 它的 `ch_in` 是**父 module 的体内节点**；
//    ⇒ ⇒ 二者相接 = A1 形态（修复前：父侧 inline `ch_in` **零驱动** ⇒ 读 0）。
// ⚠️ **为什么要单独建 fixture**：mini 线的实测缺陷在**产品规模**上（19 条）
//    ⇒ ⇒ 产品级判据抓不到「某一类连接整体缺失」的**根因** ⇒ ⇒ MUST 有最小形态。
class A1InlineConsumer : public ch::Component {
public:
    // ⚠️ **不**写 `CH_HIERARCHY_LAYER` ⇒ inline ⇒ 其 `ch_in` 是**父 module 的体内节点**
    // ⚠️ **第二个输出 `dout2`**（2026-12-14 · 上游提案 P3-①）：用**非交换**算子 `-`
    //    ⇒ ⇒ 「两条输入连线**互换**」在**值**上可判别（`^` 可交换 ⇒ 不可判别）。
    __io(ch_in<ch_uint<8>> din; ch_in<ch_uint<8>> din2; ch_out<ch_uint<8>> dout;
         ch_out<ch_uint<8>> dout2;)
    A1InlineConsumer(ch::Component *p = nullptr, const std::string &n = "ic")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        io().dout <<= io().din ^ io().din2;
        io().dout2 <<= io().din - io().din2;
    }
};

// ── A1 的**阳性对照** producer（inline · 不成层）⇒ 其 `ch_out` 是**父体内**节点 ──
class A1InlineProducer : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    A1InlineProducer(ch::Component *p = nullptr, const std::string &n = "ip")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

// ── A1 的**阳性对照** consumer（成层）⇒ 其 `ch_in` 是**子 module 的端口** ──
class A1LayeredConsumer : public ch::Component {
public:
    CH_HIERARCHY_LAYER("a1_layered_consumer");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    A1LayeredConsumer(ch::Component *p = nullptr, const std::string &n = "lc")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class A1InlineInputTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("a1_inline_input_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout; ch_out<ch_uint<8>> dout2;)
    ch::ch_module<MixLeaf> prod{"prod"};                // **成层** producer
    ch::ch_module<A1InlineProducer> iprod{"iprod"};     // **inline** producer
    ch::ch_module<A1LayeredConsumer> lcons{"lcons"};    // **成层** consumer
    ch::ch_module<A1InlineConsumer> icons{"icons"};     // **inline** consumer（双输入）
    A1InlineInputTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        prod.io().din <<= io().din;
        iprod.io().din <<= io().din;
        // ⚠️ **阳性对照**：inline producer 的 `ch_out` → **成层** `ch_in`
        //    （= 父 → 子方向 · 修复前后都成立 ⇒ ⇒ 判据不空转）
        lcons.io().din <<= iprod.io().dout;
        // ★ **A1 形态**：**成层** `ch_out` → 父侧 inline `ch_in`（修复前零驱动）
        icons.io().din <<= prod.io().dout;
        // 父侧 inline `ch_in` 的**第二条**驱动（父自身驱动 ⇒ 同 module ⇒ 非 A1 形态）
        icons.io().din2 <<= io().din;
        io().dout <<= icons.io().dout;
        io().dout2 <<= icons.io().dout2;     // ★ 第二个根输出
    }
};

// ── DUT ⑫（A1 · **多消费者扇出**）：**同一个成层输出**驱动**两个**父侧 inline `ch_in` ──
//    ⚠️ **为什么要有这个形态**（提案 `stream-soc-integration-gate-2026-12` 的 AC ⑤ ②）：
//      A1 的修复是「**按驱动端点**豁免」⇒ ⇒ 「一个驱动端点 · 多个消费者」时
//      **每个**消费者都 MUST 被驱动 ⇒ ⇒ 且 ADR-066 决策 ⑤ 要求「同一输出 MUST 扇出**同一根**网」
//      ⇒ ⇒ 这两条**同时**成立 ⇒ ⇒ 单消费者的 fixture **证不了**它。
class A1FanoutTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("a1_fanout_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout; ch_out<ch_uint<8>> dout2;)
    ch::ch_module<MixLeaf> prod{"prod"};                // **成层** producer（单一驱动端点）
    ch::ch_module<A1InlineConsumer> c1{"c1"};           // **inline** consumer ①
    ch::ch_module<A1InlineConsumer> c2{"c2"};           // **inline** consumer ②（**同一**输出）
    A1FanoutTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        prod.io().din <<= io().din;
        // ★ **同一成层输出 → 两个父侧 inline `ch_in`**（扇出）
        c1.io().din <<= prod.io().dout;
        c2.io().din <<= prod.io().dout;
        // 第二个输入各由父自身驱动（⇒ 同 module ⇒ 非 A1 形态 · 避免与扇出判据混在一起）
        c1.io().din2 <<= io().din;
        c2.io().din2 <<= io().din;
        io().dout <<= c1.io().dout ^ c2.io().dout;
        io().dout2 <<= c1.io().dout2 ^ c2.io().dout2;   // ★ 第二个根输出（扇出同样覆盖）
    }
};

// ── DUT ⑪：同一子输出被**不同 LCA** 的两个兄弟消费（R21-A 负向对照 b）
//    `mid.a.dout` 既喂 `mid.d`（LCA = `mid`）又喂 `top.b`（LCA 应是 `top`）
//    ⇒ ⇒ 后者**不是**「同一父的两个直接子」⇒ ⇒ MUST **仍 fail-closed** 且消息点名
class FanLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("fan_leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    FanLeaf(ch::Component *p = nullptr, const std::string &n = "leaf") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class FanMid : public ch::Component {
public:
    CH_HIERARCHY_LAYER("fan_mid");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<FanLeaf> a{"a"};
    ch::ch_module<FanLeaf> d{"d"};
    FanMid(ch::Component *p = nullptr, const std::string &n = "mid") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        a.io().din <<= io().din;
        d.io().din <<= a.io().dout;   // LCA = mid
        io().dout <<= d.io().dout;
    }
};

class FanAcrossLcaTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("fan_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<FanMid> mid{"mid"};
    ch::ch_module<FanLeaf> b{"b"};
    FanAcrossLcaTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        mid.io().din <<= io().din;
        // ⚠️ `mid.a.dout` 的第二个消费者在**另一个** LCA（top）下
        b.io().din <<= mid.instance().a.io().dout;
        io().dout <<= b.io().dout;
    }
};

// ── DUT ⑥：**父层直接改子层寄存器的 next** ⇒ ⇒ ADR-060 §2.1 **行 1** ─────
//    （子侧端点**不是**子端口 ⇒ ⇒ 必须合成**子侧 input** 端口 + 驱动重定向）
class InnerRow1 : public ch::Component {
public:
    CH_HIERARCHY_LAYER("inner_row1");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch_reg<ch_uint<8>> acc{0_d};    // ⚠️ 内部寄存器（父层直接改它的 next）
    InnerRow1(ch::Component *p = nullptr, const std::string &n = "inner")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= acc; }
};

class OuterRow1 : public ch::Component {
public:
    CH_HIERARCHY_LAYER("outer_row1");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<InnerRow1> inner{"inner"};
    OuterRow1(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        inner.io().din <<= io().din;
        // ⚠️⚠️ 父层直接改**子层寄存器的 next** ⇒ ⇒ 行 1 的典型形态
        inner.instance().acc->next = io().din;
        io().dout <<= inner.io().dout;
    }
};

// ── DUT ⑦：**父层驱动子模块的 bundle 字段**（proxy 子形态 · ADR-060 v1.9 行 1）──
//    ⚠️ 字段节点必须先 `as_master()` 创建，否则 `<<=` 落到「另建 assign 节点」的路径
class InnerProxy : public ch::Component {
public:
    CH_HIERARCHY_LAYER("inner_proxy");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch_stream<ch_uint<8>> strm;
    InnerProxy(ch::Component *p = nullptr, const std::string &n = "inner")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        strm.as_master();
        strm.payload <<= io().din;
        io().dout <<= strm.payload;
    }
};

class OuterProxy : public ch::Component {
public:
    CH_HIERARCHY_LAYER("outer_proxy");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<InnerProxy> inner{"inner"};
    OuterProxy(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        inner.io().din <<= io().din;
        // ⚠️⚠️ 父层驱动**子模块的 bundle 字段** ⇒ ⇒ proxy 子形态
        inner.instance().strm.payload <<= io().din;
        io().dout <<= inner.io().dout;
    }
};

// ── DUT ⑧：**父层改写子模块内部运算节点的操作数**（第七格 ⇒ MUST 拒绝）────
class InnerOp : public ch::Component {
public:
    CH_HIERARCHY_LAYER("inner_op");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch_uint<8> sum;
    InnerOp(ch::Component *p = nullptr, const std::string &n = "inner")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        sum = io().din + ch_uint<8>(1_d);
        io().dout <<= sum;
    }
};

class OuterOp : public ch::Component {
public:
    CH_HIERARCHY_LAYER("outer_op");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<InnerOp> inner{"inner"};
    OuterOp(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        inner.io().din <<= io().din;
        // ⚠️⚠️ 父层改写**子模块内部运算节点的操作数** ⇒ ⇒ 第七格 ⇒ MUST 拒绝
        inner.instance().sum <<= io().din;
        io().dout <<= inner.io().dout;
    }
};

// ── DUT ⑨：**父层驱动子模块的 `ch_out` 端口**（第八格 ⇒ MUST 拒绝）────────
class InnerOutDrv : public ch::Component {
public:
    CH_HIERARCHY_LAYER("inner_outdrv");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    InnerOutDrv(ch::Component *p = nullptr, const std::string &n = "inner")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class OuterOutDrv : public ch::Component {
public:
    CH_HIERARCHY_LAYER("outer_outdrv");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<InnerOutDrv> inner{"inner"};
    OuterOutDrv(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        inner.io().din <<= io().din;
        // ⚠️⚠️ 父层驱动**子模块的 output 端口** ⇒ ⇒ 第八格 ⇒ MUST 拒绝
        //    （合法 Verilog 里实例的 output 只能由实例内部驱动）
        inner.io().dout <<= io().din;
        io().dout <<= inner.io().dout;
    }
};

// ── DUT ⑩：**inline 后代**的 `ch_out` 落在**非顶层**成层 module（F3）────────
//    ⚠️ `F3Leaf` **不**声明 `CH_HIERARCHY_LAYER` ⇒ ⇒ 默认 inline（无 module）
class F3Leaf : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    F3Leaf(ch::Component *p = nullptr, const std::string &n = "leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class F3Mid : public ch::Component {
public:
    CH_HIERARCHY_LAYER("f3_mid");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<F3Leaf> leaf{"leaf"};
    F3Mid(ch::Component *p = nullptr, const std::string &n = "mid")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        // ⚠️ **消费 inline 后代的 `ch_out`** ⇒ ⇒ 它落在 **mid**（非顶层成层）
        io().dout <<= leaf.io().dout;
    }
};

class F3Top : public ch::Component {
public:
    CH_HIERARCHY_LAYER("f3_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<F3Mid> mid{"mid"};
    F3Top(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        mid.io().din <<= io().din;
        io().dout <<= mid.io().dout;
    }
};

// ── DUT ③：已 build 但未 add_child（错误模型）────────────────────────────
class Stray : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    Stray(ch::Component *p = nullptr, const std::string &n = "stray") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class Lonely : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    Lonely(ch::Component *p = nullptr, const std::string &n = "top") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

// ── DUT ⑦：**同类型多实例**（ADR-060 v1.12 §2.3 的 G1）─────────────────────
//    ⚠️ 两个实例的 module 名 MUST 按**实例路径的字典序**编号（`top.a` ⇒ 首名 ·
//       `top.b` ⇒ `_1`）⇒ ⇒ 与**组件创建顺序无关** ⇒ ⇒ 下面 A 版 / B 版的成员
//       声明顺序**相反**（C++ 按声明顺序构造成员）⇒ ⇒ 产出的（module 名 ↔ 实例名）
//       配对 MUST **逐字相同**。
class SeqLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("seq_leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    SeqLeaf(ch::Component *p = nullptr, const std::string &n = "leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class SeqTopAB : public ch::Component {
public:
    CH_HIERARCHY_LAYER("seq_top");
    __io(ch_in<ch_uint<8>> din;)
    ch::ch_module<SeqLeaf> a{"a"};   // 创建顺序 a → b
    ch::ch_module<SeqLeaf> b{"b"};
    SeqTopAB(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        a.io().din <<= io().din;
        b.io().din <<= io().din;
    }
};

class SeqTopBA : public ch::Component {
public:
    CH_HIERARCHY_LAYER("seq_top");
    __io(ch_in<ch_uint<8>> din;)
    ch::ch_module<SeqLeaf> b{"b"};   // 创建顺序 b → a（**相反**）
    ch::ch_module<SeqLeaf> a{"a"};
    SeqTopBA(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        a.io().din <<= io().din;
        b.io().din <<= io().din;
    }
};

// ── DUT ⑧：**同 base 不同类型**（G1 的「编号前判身份」）───────────────────
//    两个**不同**类型声明了**不同**的层名，但 sanitize 后落到**同一个** base
//    （`-` ⇒ `_`）⇒ ⇒ MUST 响亮拒绝（MUST NOT 静默编成 `x` / `x_1`）。
class DashLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("dash-leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    DashLeaf(ch::Component *p = nullptr, const std::string &n = "dash")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class UnderscoreLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("dash_leaf");   // ⚠️ 与 `dash-leaf` sanitize 后**同 base**
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    UnderscoreLeaf(ch::Component *p = nullptr, const std::string &n = "score")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class CollideTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("collide_top");
    __io(ch_in<ch_uint<8>> din;)
    ch::ch_module<DashLeaf> a{"a"};
    ch::ch_module<UnderscoreLeaf> b{"b"};
    CollideTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        a.io().din <<= io().din;
        b.io().din <<= io().din;
    }
};

// ── DUT ⑩：**两条第七格边**（父层改写子内部运算操作数 ⇒ 不可合成）
//    ⇒ ⇒ 用途：诊断**广度**的判据（`Reject` 只报第一条 / 其余报全部）
//    ⚠️ 兄弟边在 B2b-5 之后**可合成** ⇒ 不能再用它当「不可合成」的样本
class TwoOpTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("two_op_top");
    __io(ch_in<ch_uint<8>> din;)
    ch::ch_module<InnerOp> a{"a"};
    ch::ch_module<InnerOp> b{"b"};
    TwoOpTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        a.io().din <<= io().din;
        a.instance().sum <<= io().din;   // 第七格 ①
        b.io().din <<= io().din;
        b.instance().sum <<= io().din;   // 第七格 ②
    }
};

// ── DUT ⑪：**第三轴 · 端口适配器**（driver 在更上层 ⇒ 逐级同名 input 端口）──
//    ⚠️ mid **没有** din 端口：leaf 的 `ch_in` 由**顶层**直接驱动（跳过 mid）
class AxLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ax_leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    AxLeaf(ch::Component *p = nullptr, const std::string &n = "leaf") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class AxMid : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ax_mid");
    __io(ch_out<ch_uint<8>> dout;)
    ch::ch_module<AxLeaf> leaf{"leaf"};
    AxMid(ch::Component *p = nullptr, const std::string &n = "mid") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= leaf.io().dout; }
};

class AxTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ax_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<AxMid> mid{"mid"};
    AxTop(ch::Component *p = nullptr, const std::string &n = "top") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        // ⚠️⚠️ **第三轴**：顶层直接驱动**孙层**的 `ch_in`
        mid.instance().leaf.io().din <<= io().din;
        io().dout <<= mid.io().dout;
    }
};

// ── DUT ⑫：**第三轴 · 节点适配器**（叶端点不是端口 ⇒ 合成端口 + 驱动重定向）──
class AxRegLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ax_reg_leaf");
    __io(ch_out<ch_uint<8>> dout;)
    ch_reg<ch_uint<8>> acc{0_d};
    AxRegLeaf(ch::Component *p = nullptr, const std::string &n = "leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= acc; }
};

class AxRegMid : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ax_reg_mid");
    __io(ch_out<ch_uint<8>> dout;)
    ch::ch_module<AxRegLeaf> leaf{"leaf"};
    AxRegMid(ch::Component *p = nullptr, const std::string &n = "mid") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= leaf.io().dout; }
};

class AxRegTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ax_reg_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<AxRegMid> mid{"mid"};
    AxRegTop(ch::Component *p = nullptr, const std::string &n = "top") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        // ⚠️⚠️ **第三轴 + reg 叶端点**：顶层直接改**孙层寄存器**的 next
        mid.instance().leaf.instance().acc->next = io().din;
        io().dout <<= mid.io().dout;
    }
};

// ── DUT ⑬：**行 1 · 宽度不匹配（9 → 8 截断）· 寄存器 next** ──────────────
//    ⚠️ ADR-060 W1：合成端口宽度只能取子侧 ⇒ 父侧更宽 ⇒ Verilog 静默截断
//    ⇒ ⇒ MUST 在**合成之前**拒绝（产物关掉了 WIDTHTRUNC ⇒ lint 也看不见）
class WidthRegInner : public ch::Component {
public:
    CH_HIERARCHY_LAYER("width_reg_inner");
    __io(ch_out<ch_uint<8>> dout;)
    ch_reg<ch_uint<8>> acc{0_d};
    WidthRegInner(ch::Component *p = nullptr, const std::string &n = "inner")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= acc; }
};

class WidthRegTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("width_row1_reg");
    __io(ch_in<ch_uint<9>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<WidthRegInner> inner{"inner"};
    WidthRegTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        inner.instance().acc->next = io().din;   // ⚠️ 9-bit ⇒ 8-bit
        io().dout <<= inner.io().dout;
    }
};

// ── DUT ⑭：**行 1 · 宽度不匹配 · proxy（bundle 字段）** ─────────────────
class WidthProxyInner : public ch::Component {
public:
    CH_HIERARCHY_LAYER("width_proxy_inner");
    __io(ch_out<ch_uint<8>> dout;)
    ch_stream<ch_uint<8>> strm;
    WidthProxyInner(ch::Component *p = nullptr, const std::string &n = "inner")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        strm.as_master();
        io().dout <<= strm.payload;
    }
};

class WidthProxyTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("width_row1_proxy");
    __io(ch_in<ch_uint<9>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<WidthProxyInner> inner{"inner"};
    WidthProxyTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        inner.instance().strm.payload <<= io().din;   // ⚠️ 9-bit ⇒ 8-bit
        io().dout <<= inner.io().dout;
    }
};

// ── DUT ⑮：**行 2 · 宽度不匹配（8 → 9 扩展）· 子寄存器** ────────────────
class WidthRow2Top : public ch::Component {
public:
    CH_HIERARCHY_LAYER("width_row2_reg");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<9>> dout;)
    ch::ch_module<InnerRow2> inner{"inner"};
    WidthRow2Top(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        inner.io().din <<= io().din;
        io().dout <<= inner.instance().acc;   // ⚠️ 8-bit ⇒ 9-bit
    }
};

// ── DUT ⑯：**行 2 · 宽度不匹配 · 子 proxy（bundle 字段）** ───────────────
class WidthProxyRow2Top : public ch::Component {
public:
    CH_HIERARCHY_LAYER("width_row2_proxy");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<9>> dout;)
    ch::ch_module<WidthProxyInner> inner{"inner"};
    WidthProxyRow2Top(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        inner.instance().strm.payload <<= io().din;
        io().dout <<= inner.instance().strm.payload;   // ⚠️ 8-bit ⇒ 9-bit
    }
};

// ── DUT ⑰：**被重定向的命名 proxy 驱动 inline 子组件的 `ch_in`** ────────
//    ⚠️ 专门为 `print_input` 的 driver walk 而造（R2 的第二条路径）：
//    该 proxy **有名字**（`top_mid_payload`）且**被重定向**（`assign proxy = __if_0;`）
//    ⇒ ⇒ walk MUST **停在它自己**（读本地 wire 名）；若继续穿透到 `src(0)`
//    ⇒ ⇒ 会引用**父层**的 `top_unnamed_input`（本 module 内未声明）⇒ 非法 Verilog 且零告警。
class ProxyDinLeaf : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ProxyDinLeaf(ch::Component *p = nullptr, const std::string &n = "leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class ProxyDinMid : public ch::Component {
public:
    CH_HIERARCHY_LAYER("proxy_din_mid");
    __io(ch_out<ch_uint<8>> dout;)
    ch_stream<ch_uint<8>> strm;
    ch::ch_module<ProxyDinLeaf> leaf{"leaf"};
    ProxyDinMid(ch::Component *p = nullptr, const std::string &n = "mid")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        strm.as_master();
        leaf.io().din <<= strm.payload;   // ⚠️ 命名 proxy 驱动 inline 子组件的输入
        io().dout <<= leaf.io().dout;
    }
};

class ProxyDinTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("proxy_din_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<ProxyDinMid> mid{"mid"};
    ProxyDinTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        mid.instance().strm.payload <<= io().din;   // 父层驱动子 bundle 字段 ⇒ 重定向
        io().dout <<= mid.io().dout;
    }
};

// ── DUT ⑱：**三层 · 叶层的 `ch_in` 悬空**（F2 · 冒泡）────────────────────
//    ⚠️ 中间层**没有** din 端口 ⇒ 叶的 `ch_in` 必须逐级冒泡到顶层
//    ⇒ ⇒ 顶层可驱动 + 每层同名 + **逐跳实连**（G3-2：连接也由分析层生成）
class BubbleLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("bubble_leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    BubbleLeaf(ch::Component *p = nullptr, const std::string &n = "leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class BubbleMid : public ch::Component {
public:
    CH_HIERARCHY_LAYER("bubble_mid");
    __io(ch_out<ch_uint<8>> dout;)
    ch::ch_module<BubbleLeaf> leaf{"leaf"};
    BubbleMid(ch::Component *p = nullptr, const std::string &n = "mid")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= leaf.io().dout; }   // leaf.din 悬空
};

class BubbleTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("bubble_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<BubbleMid> mid{"mid"};
    BubbleTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= mid.io().dout; }
};

// ── DUT ⑲：**两个实例各有一个悬空 `ch_in`**（诊断广度「全部」vs「首条」）──
class BubbleTwoTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("bubble_two_top");
    __io(ch_out<ch_uint<8>> dout;)
    ch::ch_module<BubbleLeaf> a{"a"};
    ch::ch_module<BubbleLeaf> b{"b"};
    BubbleTwoTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= a.io().dout; }   // a/b 的 din 都悬空
};

// ── DUT ⑳a：**根自己的 `ch_in` 悬空**（合法 ⇒ MUST 仍产出）────────────────
//    ⚠️ 根自己的无 driver `ch_in` = 顶层 `input`（**不是**错误）。
class RootOnlyUndriven : public ch::Component {
public:
    CH_HIERARCHY_LAYER("root_only_undriven");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    RootOnlyUndriven(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

// ── DUT ⑳b：**inline 折叠进根的悬空 `ch_in`**（ADR-072 V18 ⇒ MUST 被拒绝）──
class InlineUndriven : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    InlineUndriven(ch::Component *p = nullptr, const std::string &n = "u")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class RootUndrivenTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("root_undriven_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<InlineUndriven> u{"u"};
    RootUndrivenTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= u.io().dout; }
};

// ── DUT（AC17 的**配对正向**）：inline 子组件的 `din` **有** driver ⇒ MUST 可发射 ──
//    ⚠️ 与 `RootUndrivenTop` **同一拓扑**（inline 子组件 + 同样的端口形状）⇒ ⇒ 只差
//    「`din` 有没有 driver」⇒ ⇒ 这一对用例合起来钉住「拒绝的**触发条件** = 没有 driver」，
//    而**不是**「是后代就不许」⇒ ⇒ 否则「拒绝过宽」这类缺陷**测不出来**。
class RootDrivenTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("root_driven_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<InlineUndriven> u{"u"};
    RootDrivenTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        u.io().din <<= io().din;   // ← **有** driver ⇒ 合法
        io().dout <<= u.io().dout;
    }
};

// ── DUT（AC17 的配对正向 · **tie-off**）：父层显式 tie-off ⇒ 该输入**同样有** driver ──
//    ⚠️ 这是发射器 `error` 文本里给用户的**第二条出路**（「接上驱动源，或由父层显式
//    tie-off 常量」）⇒ ⇒ 它 MUST 有**机械**证据（否则下游按提示改完仍然发不出来）。
class RootTiedTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("root_tied_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<InlineUndriven> u{"u"};
    RootTiedTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        u.io().din <<= ch_uint<8>(0_d);   // ← tie-off（**有** driver）⇒ 合法
        io().dout <<= u.io().dout;
    }
};

// ── DUT ㉑：**inline 子组件的悬空 `ch_in` 折进非根成层 module** ────────────
//    ⚠️ 这是**存量缺口**（metis 指出）：原实现只给祖先登记端口，**不生成连接**
//    ⇒ ⇒ 中间层空连接 ⇒ 值传到中途断线且零报错。F2 修复 MUST 一并覆盖它。
class InlineBubbleLeaf : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    InlineBubbleLeaf(ch::Component *p = nullptr, const std::string &n = "u")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class InlineBubbleMid : public ch::Component {
public:
    CH_HIERARCHY_LAYER("inline_bubble_mid");
    __io(ch_out<ch_uint<8>> dout;)
    ch::ch_module<InlineBubbleLeaf> u{"u"};
    InlineBubbleMid(ch::Component *p = nullptr, const std::string &n = "mid")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= u.io().dout; }   // u.din 悬空（inline 折叠）
};

class InlineBubbleTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("inline_bubble_top");
    __io(ch_out<ch_uint<8>> dout;)
    ch::ch_module<InlineBubbleMid> mid{"mid"};
    InlineBubbleTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= mid.io().dout; }
};

// ── DUT ㉒：**向上 pass-through**（顶层读**孙层**的内部寄存器 ⇒ 非直接父子）──
//    ⚠️ 每级合成 **output** 端口（值向上传）· 底端是 node ⇒ 体内 `assign`
//    ⚠️ 端口名 MUST 是**合成名**（用驱动节点名 ⇒ 在驱动端 module 内重复声明）
class UpLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("up_leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch_reg<ch_uint<8>> acc{0_d};
    UpLeaf(ch::Component *p = nullptr, const std::string &n = "leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        acc->next = io().din;
        io().dout <<= acc;
    }
};

class UpMid : public ch::Component {
public:
    CH_HIERARCHY_LAYER("up_mid");
    __io(ch_out<ch_uint<8>> dout;)
    ch::ch_module<UpLeaf> leaf{"leaf"};
    UpMid(ch::Component *p = nullptr, const std::string &n = "mid")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= ch_uint<8>(1_d);
        io().dout <<= leaf.io().dout;
    }
};

class UpTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("up_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<UpMid> mid{"mid"};
    UpTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        // ⚠️⚠️ 顶层读**孙层**的内部寄存器 ⇒ ⇒ 向上 pass-through（非直接父子）
        io().dout <<= mid.instance().leaf.instance().acc;
    }
};

// ── DUT ㉓：**端口来源五类**（provenance）──────────────────────────────────
//    ① Self（kid 的 din / dout）· ② ClockReset（根无条件）· ③ InlineFolded（根读 inline 后代 out）
class InlineOutKid : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    InlineOutKid(ch::Component *p = nullptr, const std::string &n = "kid")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class InlineOutTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("inline_out_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<InlineOutKid> kid{"kid"};
    InlineOutTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        kid.io().din <<= io().din;
        io().dout <<= kid.io().dout;   // ⚠️ 根读 **inline 后代**的 ch_out ⇒ InlineFolded
    }
};

// ── DUT ㉔：**跨模块 `ch_mem`**（父层读子层持有的 mem）⇒ 拒绝 + 两条替代路径 ──
class MemChild : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mem_child");
    __io(ch_in<ch_uint<4>> addr; ch_out<ch_uint<8>> rdata;)
    ch_mem<ch_uint<8>, 16> mem{"mem"};
    MemChild(ch::Component *p = nullptr, const std::string &n = "child")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().rdata <<= mem.aread(io().addr); }
};

class MemParent : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mem_parent");
    __io(ch_in<ch_uint<4>> addr; ch_out<ch_uint<8>> rdata;)
    ch::ch_module<MemChild> child{"child"};
    MemParent(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        child.io().addr <<= io().addr;
        // ⚠️⚠️ 父层读**子层的 ch_mem** ⇒ ⇒ 跨模块 mem ⇒ MUST 拒绝
        io().rdata <<= child.instance().mem.aread(io().addr);
    }
};

// ── DUT ㉕：**成层组件自己驱动自己的 `ch_in`** ⇒ 拒绝（点名端口）──
class SelfDrivenLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("self_driven_leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    SelfDrivenLeaf(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        io().din <<= ch_uint<8>(0x11_h);   // ⚠️ 子 module 内对 input 赋值 = 非法
        io().dout <<= io().din;
    }
};

// ── DUT ㉖–㉟：**探针矩阵补全**（B4 · design.md §「探针矩阵」）──────────────
//    每个 DUT 对应矩阵里的一格；格子清单与三态在 `[matrix]` 用例里枚举
//    （⇒ 表是索引：每格的 `evidence` MUST 是本文件里真实存在的 tag）。
class MatLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch_reg<ch_uint<8>> acc{0_d};         // reg 端点
    ch_stream<ch_uint<8>> strm;          // proxy 端点（bundle 字段）
    ch_uint<8> sum;                      // op 端点（运算节点）
    MatLeaf(ch::Component *p = nullptr, const std::string &n = "leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        acc->next = io().din;
        strm.as_master();
        strm.payload <<= io().din;
        sum = io().din + ch_uint<8>(1_d);
        io().dout <<= acc;
    }
};

// 行 2 × proxy：父层读子层的 bundle 字段
class MatRow2Proxy : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_row2_proxy");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatLeaf> leaf{"leaf"};
    MatRow2Proxy(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= leaf.instance().strm.payload;
    }
};

// 行 2 × op：父层读子层的运算节点
class MatRow2Op : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_row2_op");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatLeaf> leaf{"leaf"};
    MatRow2Op(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= leaf.instance().sum;
    }
};

// ── 新 site `row2_expr`：父读子端点 **且父侧带运算** ───────────────────────
//    ⚠️ 与 `row2`（子→父·直接）的区别：`row2` 的父侧使用是**直通**；本组父侧
//       对子端点的使用**带运算 / 表达式** ⇒ ⇒ 「父侧带运算」这一维在原矩阵里
//       **不可表达**（⇒ 矩阵缺一轴）。
//    ⚠️ 现状实测（2026-11-08 · probe_row2expr）：**只有子侧端点是 `ch_out` 端口
//       的那一格被拒**（父侧端点不是父 output 端口）⇒ ⇒ reg/proxy/op 三格**合法**
//       （子侧非端口端点 ⇒ 走「合成子侧 output 隐式端口」路径）⇒ ⇒ 这就是
//       台账行 16「族 ①/③」的**精确边界**。
//    ⚠️ **同宽运算**：父侧运算 MUST 与子端点**同宽**（`|` 是同宽按位或；`+` 会
//       进位成 9-bit ⇒ ⇒ 撞上 ADR-060 W1 的宽度检查 ⇒ ⇒ 测的就不是「父侧带运算」了）。
class MatRow2ExprOut : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_row2_expr_out");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatLeaf> leaf{"leaf"};
    MatRow2ExprOut(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        // ★ 复刻真实站点写法（`include/cpu/pipeline/rv32i_pipeline.h:398`
        //   `exmem_valid <<= select(exmem_en, id_stage.io().valid_out, …)`）
        io().dout <<= select(leaf.io().dout > ch_uint<8>(3_d), leaf.io().dout,
                             ch_uint<8>(0_d));
    }
};

// `row2_expr` × ch_reg：父读子成员的 `ch_reg` + 父侧**同宽**运算
//   ⚠️ 父侧运算 MUST 与子端点**同宽**（`|` 是同宽按位或；`+` 会进位成 9-bit ⇒ ⇒ 撞上
//   ADR-060 W1 的宽度检查 ⇒ ⇒ 测的就不是「父侧带运算」了）。
class MatRow2ExprReg : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_row2_expr_reg");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatLeaf> leaf{"leaf"};
    MatRow2ExprReg(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= leaf.instance().acc | ch_uint<8>(1_d);
    }
};

// `row2_expr` × ch_proxy：父读子成员的 bundle 字段（proxy）+ 父侧同宽运算
class MatRow2ExprProxy : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_row2_expr_proxy");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatLeaf> leaf{"leaf"};
    MatRow2ExprProxy(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= leaf.instance().strm.payload | ch_uint<8>(1_d);
    }
};

// `row2_expr` × op：父读子成员的运算节点 + 父侧同宽运算
class MatRow2ExprOp : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_row2_expr_op");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatLeaf> leaf{"leaf"};
    MatRow2ExprOp(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= leaf.instance().sum | ch_uint<8>(1_d);
    }
};

// ── 粒度**负向对照**：父子**都不**声明成层 ⇒ ⇒ 默认粒度（`RespectDeclarations`）
//    ⇒ ⇒ 全 inline ⇒ ⇒ 产出**单 module** ⇒ ⇒ 跨层形态**根本不出现**。
//    ⇒ ⇒ 这条把「`row2_expr` 的用例到底在测什么」钉死（否则默认粒度下
//       「全 inline ⇒ 与扁平逐字节一致」会让这些用例**恒绿**）。
class MatInlineLeaf : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    MatInlineLeaf(ch::Component *p = nullptr, const std::string &n = "leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class MatInlineCtl : public ch::Component {
public:
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatInlineLeaf> leaf{"leaf"};
    MatInlineCtl(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= select(leaf.io().dout > ch_uint<8>(3_d), leaf.io().dout,
                             ch_uint<8>(0_d));
    }
};

// 第三轴夹具（Top → Mid → Leaf，驱动端在 Top）
class MatMid : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_mid");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatLeaf> leaf{"leaf"};
    MatMid(ch::Component *p = nullptr, const std::string &n = "mid")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= leaf.io().dout;
    }
};

// 第三轴 × ch_out：顶层驱动孙层的 **output 端口** ⇒ 拒绝（第八格）
class MatThirdOut : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_third_out");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatMid> mid{"mid"};
    MatThirdOut(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        mid.io().din <<= io().din;
        mid.instance().leaf.io().dout <<= io().din;
        io().dout <<= mid.io().dout;
    }
};

// 第三轴 × proxy：顶层驱动孙层的 bundle 字段 ⇒ 合成
class MatThirdProxy : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_third_proxy");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatMid> mid{"mid"};
    MatThirdProxy(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        mid.io().din <<= io().din;
        mid.instance().leaf.instance().strm.payload <<= io().din;
        io().dout <<= mid.io().dout;
    }
};

// 第三轴 × op：顶层驱动孙层的运算节点 ⇒ 拒绝
class MatThirdOp : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_third_op");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatMid> mid{"mid"};
    MatThirdOp(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        mid.io().din <<= io().din;
        mid.instance().leaf.instance().sum <<= io().din;
        io().dout <<= mid.io().dout;
    }
};

// 向上 pass-through × reg 目标（顶层寄存器被孙层节点驱动）
class MatUpReg : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_up_reg");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatMid> mid{"mid"};
    ch_reg<ch_uint<8>> acc{0_d};
    MatUpReg(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        mid.io().din <<= io().din;
        acc->next = mid.instance().leaf.instance().acc;
        io().dout <<= acc;
    }
};

// 向上 pass-through × proxy 目标
class MatUpProxy : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_up_proxy");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatMid> mid{"mid"};
    ch_stream<ch_uint<8>> strm;
    MatUpProxy(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        strm.as_master();
        mid.io().din <<= io().din;
        strm.payload <<= mid.instance().leaf.instance().acc;
        io().dout <<= strm.payload;
    }
};

// 向上 pass-through × op 目标（目标已有自己的 assign ⇒ 双驱动 ⇒ 拒绝）
class MatUpOp : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_up_op");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatMid> mid{"mid"};
    ch_uint<8> acc;
    MatUpOp(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        mid.io().din <<= io().din;
        acc = ch_uint<8>(1_d) + ch_uint<8>(2_d);
        acc <<= mid.instance().leaf.instance().acc;
        io().dout <<= acc;
    }
};

// 向上 pass-through × ch_in 目标（驱动输入的 assign 非法 ⇒ 拒绝）
class MatUpIn : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_up_in");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatMid> mid{"mid"};
    MatUpIn(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        mid.io().din <<= io().din;
        io().din <<= mid.instance().leaf.instance().acc;
        io().dout <<= mid.io().dout;
    }
};

// 兄弟边夹具：驱动端是**非端口**节点 ⇒ 拒绝
class MatSibAProxy : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_sib_a_proxy");
    __io(ch_out<ch_uint<8>> dout;)
    ch_stream<ch_uint<8>> strm;
    MatSibAProxy(ch::Component *p = nullptr, const std::string &n = "a")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        strm.as_master();
        strm.payload <<= ch_uint<8>(1_d);
        io().dout <<= strm.payload;
    }
};

class MatSibAOp : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_sib_a_op");
    __io(ch_out<ch_uint<8>> dout;)
    ch_uint<8> sum;
    MatSibAOp(ch::Component *p = nullptr, const std::string &n = "a")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        sum = ch_uint<8>(1_d) + ch_uint<8>(2_d);
        io().dout <<= sum;
    }
};

class MatSibB : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_sib_b");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    MatSibB(ch::Component *p = nullptr, const std::string &n = "b") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class MatSibAReg : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_sib_a_reg");
    __io(ch_out<ch_uint<8>> dout;)
    ch_reg<ch_uint<8>> acc{0_d};
    MatSibAReg(ch::Component *p = nullptr, const std::string &n = "a") : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        acc->next = ch_uint<8>(1_d);
        io().dout <<= acc;
    }
};

class MatSibRegTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_sib_reg_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatSibAReg> a{"a"};
    ch::ch_module<MatSibB> b{"b"};
    MatSibRegTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        b.io().din <<= a.instance().acc;   // 兄弟边 × reg
        io().dout <<= b.io().dout;
    }
};

class MatSibProxyTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_sib_proxy_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatSibAProxy> a{"a"};
    ch::ch_module<MatSibB> b{"b"};
    MatSibProxyTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        b.io().din <<= a.instance().strm.payload;   // 兄弟边 × proxy
        io().dout <<= b.io().dout;
    }
};

class MatSibOpTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("mat_sib_op_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<MatSibAOp> a{"a"};
    ch::ch_module<MatSibB> b{"b"};
    MatSibOpTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        b.io().din <<= a.instance().sum;   // 兄弟边 × op
        io().dout <<= b.io().dout;
    }
};

}   // namespace

// ═════════════════════════════════════════════════════════════════════════
// 策略枚举的**单一权威**（ADR-060 §2.4）+ 粒度作用域（ADR-061 v1.6.3）
// ═════════════════════════════════════════════════════════════════════════

// ⚠️ 编译期判据：层次化发射的选项结构 MUST 用 `ch::PortPolicy` / `ch::UndrivenPolicy`
//    （`include/component.h` 的**唯一定义**）⇒ ⇒ **不存在第二份副本**。
static_assert(std::is_same_v<decltype(HierarchyEmitOptions{}.port_policy), ch::PortPolicy>,
              "port_policy MUST use the single authoritative ch::PortPolicy");
static_assert(std::is_same_v<decltype(HierarchyEmitOptions{}.undriven_policy), ch::UndrivenPolicy>,
              "undriven_policy MUST use the single authoritative ch::UndrivenPolicy");
static_assert(HierarchyEmitOptions{}.port_policy == ch::PortPolicy::SynthesizeWarn,
              "default port policy MUST be SynthesizeWarn (ADR-060 §2.4)");
static_assert(HierarchyEmitOptions{}.undriven_policy == ch::UndrivenPolicy::Reject,
              "undriven policy MUST be Reject (ADR-072 D1-h: bubbling retired)");

TEST_CASE("hierarchical emission: granularity scope covers construction and emission",
          "[hierarchy][emit][granularity]") {
    // ① **半生效**（负向）：scope **只**包构造、发射在 scope 之外
    //    ⇒ ⇒ 发射时全局粒度已复原 ⇒ ⇒ 产物 MUST = `RespectDeclarations` 形态。
    //    ⚠️ T3 的三个组件都**有**类级声明 ⇒ ⇒ `ForceInline` 与 `RespectDeclarations`
    //    **可区分**（否则判据退化为恒真 —— metis 的要求）。
    {
        std::unique_ptr<ch::ch_device<T3>> dev;
        {
            ch::Component::GranularityScope scope(ch::Granularity::ForceInline);
            dev = std::make_unique<ch::ch_device<T3>>();   // 构造在 scope 内
        }   // scope 析构 ⇒ 粒度复原 ⇒ **发射在 scope 之外**
        const std::string path = kOutDir() + "/gran_half_applied.v";
        auto r = ch::toVerilogHierarchical(path, dev->instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        const std::string all = read_file(path);
        REQUIRE(count_occurrences(all, "module ") == 3);          // ⇒ RespectDeclarations
        REQUIRE(all.find("module m3_unit (") != std::string::npos);
        REQUIRE(all.find("module l3_unit (") != std::string::npos);
    }

    // ② **正向**：scope **同时覆盖构造与发射** + `ForceInline`
    //    ⇒ ⇒ 产物 MUST 是**单 module**（全部 inline）。
    {
        const std::string path = kOutDir() + "/gran_force_inline.v";
        std::string all;
        {
            ch::Component::GranularityScope scope(ch::Granularity::ForceInline);
            ch::ch_device<T3> dev;
            auto r = ch::toVerilogHierarchical(path, dev.instance());
            INFO("error: " << r.error);
            REQUIRE(r.ok);
            all = read_file(path);
        }
        REQUIRE(count_occurrences(all, "module ") == 1);
        REQUIRE(all.find("module m3_unit (") == std::string::npos);
    }

    // ③ **正向**：`ForceLayer` 覆盖构造与发射 ⇒ ⇒ 每个组件都成层
    //    （DUT 用**全 inline** 的 `IInline` ⇒ 否则与 `RespectDeclarations` 恒等 ⇒ 判据空转）。
    {
        const std::string path = kOutDir() + "/gran_force_layer.v";
        std::string all;
        {
            ch::Component::GranularityScope scope(ch::Granularity::ForceLayer);
            ch::ch_device<IInline> dev;
            auto r = ch::toVerilogHierarchical(path, dev.instance());
            INFO("error: " << r.error);
            REQUIRE(r.ok);
            all = read_file(path);
        }
        REQUIRE(count_occurrences(all, "module ") == 3);
    }
}

// ═════════════════════════════════════════════════════════════════════════
// 三层：3 个 module + 2 条实例化语句 · 顶层端口 = 扁平端口
// ═════════════════════════════════════════════════════════════════════════
TEST_CASE("hierarchical emission: port policy decides the diagnostic breadth",
          "[hierarchy][emit][policy]") {
    // ⚠️ 样本 = **两条第七格边**（父层改写子内部运算操作数 ⇒ **不可合成**）
    //    （兄弟边在 B2b-5 之后可合成 ⇒ 不能再用它当「不可合成」的样本）
    ch::ch_device<TwoOpTop> dev;

    // ① `Reject` ⇒ 只报**第一条**（ADR-060 §2.4.1）
    {
        HierarchyEmitOptions opts;
        opts.port_policy = PortPolicy::Reject;
        const std::string path = kOutDir() + "/policy_reject.v";
        auto r = ch::toVerilogHierarchical(path, dev.instance(), opts);
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("[1]") != std::string::npos);
        REQUIRE(r.error.find("[2]") == std::string::npos);
        REQUIRE_FALSE(file_exists(path));   // ⇒ fail-closed：不留产物
    }

    // ② `SynthesizeFatal` ⇒ 报**全部**（⇒ ⇒ 诊断 MUST 含每一条被合成的边）
    {
        HierarchyEmitOptions opts;
        opts.port_policy = PortPolicy::SynthesizeFatal;
        const std::string path = kOutDir() + "/policy_fatal.v";
        auto r = ch::toVerilogHierarchical(path, dev.instance(), opts);
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("[1]") != std::string::npos);
        REQUIRE(r.error.find("[2]") != std::string::npos);
        REQUIRE_FALSE(file_exists(path));
    }

    // ③ `SynthesizeWarn`（**默认**）⇒ 同样报全部
    //    ⚠️ **中间态**：隐式端口**合成本身**属 B2b ⇒ ⇒ 本批一律 fail-closed
    //    ⇒ ⇒ 差异**只在诊断广度**（B2b 之后 `SynthesizeWarn` 才会真的「合成 + 产出」）。
    {
        const std::string path = kOutDir() + "/policy_warn.v";
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("[1]") != std::string::npos);
        REQUIRE(r.error.find("[2]") != std::string::npos);
        REQUIRE_FALSE(file_exists(path));
    }
}

// ═════════════════════════════════════════════════════════════════════════
// R3.2b：**成功路径**的三档元组 = (产物是否存在, 边级诊断条数, 产物注释是否存在)
//   ⚠️ 样本 MUST **可合成**且含**端口 + 网**（N = 2 条边）⇒ ⇒ 否则三元组不可观测。
//   ⚠️ 上面「`TwoOpTop`」那条用例**保留**：它测的是**失败路径**（矩阵外形态）的
//      诊断广度 —— 与这里**不是同一个分支**，删掉会丢覆盖。
// ═════════════════════════════════════════════════════════════════════════
TEST_CASE("hierarchical emission: port policy tuple on synthesizable edges",
          "[hierarchy][emit][policy][tuple]") {
    ch::ch_device<MixRow2SiblingTop> dev;
    const std::string path = kOutDir() + "/policy_tuple.v";

    // ═══ ① `SynthesizeWarn`（默认）⇒ (true, 2, 有) ═══
    {
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        REQUIRE(file_exists(path));

        // ⚠️ **只数 `result.warnings`** 里含「synthesized」的行 ⇒ ⇒ **不抓 stderr**
        //    （R3.2a：`CHWARN` 只进日志 ⇒ ⇒ 抓 stderr 的判据脆；载体 = 已存在的字段）
        std::size_t synth_lines = 0;
        for (const auto &w : r.warnings) {
            synth_lines += (w.find("synthesized") != std::string::npos) ? 1 : 0;
        }
        REQUIRE(synth_lines == 2);

        // 边级记录 MUST 点名**边**（`from <node> (<module>) -> to <node> (<module>)`）
        // ⚠️ 箭头用 **ASCII** `->`（诊断全 ASCII · 与既有 `desc` 一致）
        std::size_t row2_seen = 0;
        std::size_t sibling_seen = 0;
        for (const auto &w : r.warnings) {
            if (w.find("synthesized") == std::string::npos) {
                continue;
            }
            REQUIRE(w.find(" -> to ") != std::string::npos);
            // ⚠️ `(<module>)` = **实例路径**（`HierarchyModule::key`），不是 module **类型名**
            //    ⇒ ⇒ `sib_leaf` 的两个实例分别是 `top.a` / `top.b`
            if (w.find("output port '__x_0'") != std::string::npos) {
                ++row2_seen;
                REQUIRE(w.find("(top.inner) -> to ") != std::string::npos);
                REQUIRE(w.find(" (top)") != std::string::npos);
            } else if (w.find("net '") != std::string::npos) {
                ++sibling_seen;
                REQUIRE(w.find("(top.a) -> to ") != std::string::npos);
                REQUIRE(w.find(" (top.b)") != std::string::npos);
            }
        }
        REQUIRE(row2_seen == 1);      // 行 2 ⇒ 合成**端口**
        REQUIRE(sibling_seen == 1);   // 兄弟边 ⇒ 合成**网**

        // 产物注释 MUST 存在，且 **`implicit port` / `net` 分别计数**（R3.3）
        //    ⚠️ 1 条边 ⇒ k 端口 + 1 网 ⇒ ⇒ 「两类的和 == 边数」是**假**判据
        const std::string product = read_file(path);
        REQUIRE(count_synth_comments(product, "implicit port") == 1);
        REQUIRE(count_synth_comments(product, "net") == 1);
    }

    // ═══ ② `SynthesizeFatal` ⇒ (false, 2, —) · 端口名 MUST 仍在 ═══
    {
        // ⚠️ **这是判据的一部分**（R3.2b）：Fatal 在落盘前 `return` ⇒ ⇒ 磁盘上是①的产物
        //    ⇒ ⇒ 「先删残留」不是保险措施；删除**成功**本身就证明①确实落过盘
        REQUIRE(std::filesystem::remove(path));
        REQUIRE_FALSE(file_exists(path));

        HierarchyEmitOptions opts;
        opts.port_policy = PortPolicy::SynthesizeFatal;
        auto r = ch::toVerilogHierarchical(path, dev.instance(), opts);
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE_FALSE(file_exists(path));   // ⇒ **不产出**

        // 列出的条目数 = 2 条**边**（不是合成物数）· 首行计数与之一致（R3.1 ③）
        REQUIRE(count_indexed_lines(r.error) == 2);
        REQUIRE(count_before(r.error, "cross-module edge(s) were synthesized") == 2);
        // ⚠️ 端口名 MUST 仍在（ADR-060 v1.7：Fatal 列**全部边 + 端口名**）
        //    （负向：把 `objects` 一并删掉 ⇒ ⇒ 本条转红）
        REQUIRE(r.error.find("__x_0") != std::string::npos);
        REQUIRE(r.error.find("net '") != std::string::npos);
    }

    // ═══ ③ `Reject` ⇒ (false, 1, —) · **不含**合成端口名 · 1 条边级记录 ═══
    {
        // ⚠️ 重新造残留（②已把①的产物删掉且未写回）
        REQUIRE(ch::toVerilogHierarchical(path, dev.instance()).ok);
        REQUIRE(std::filesystem::remove(path));

        HierarchyEmitOptions opts;
        opts.port_policy = PortPolicy::Reject;
        auto r = ch::toVerilogHierarchical(path, dev.instance(), opts);
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE_FALSE(file_exists(path));

        // ① **不含合成端口名 / 合成物名**（本档不合成 ⇒ ⇒ ADR-060 §2.4.1）
        //    ⚠️ 三条**各自**必要：`__x_`/`__if_` 只覆盖合成端口名，`port '`/`net '` 才覆盖
        //    「产物名」这一整类（本样本的**第一条**边恰好只合成**网** ⇒ ⇒ 少了 `net '`
        //    这条，把产物名塞进 `Reject` 的诊断**不会转红** —— 实测 M2 恒绿）
        REQUIRE(r.error.find("__x_") == std::string::npos);
        REQUIRE(r.error.find("__if_") == std::string::npos);
        REQUIRE(r.error.find("implicit port") == std::string::npos);
        REQUIRE(r.error.find("port '") == std::string::npos);
        REQUIRE(r.error.find("net '") == std::string::npos);
        // ② 含**1 条边级记录**
        REQUIRE(count_indexed_lines(r.error) == 1);
        REQUIRE(r.error.find("from ") != std::string::npos);
        REQUIRE(r.error.find(" -> to ") != std::string::npos);
        // ③ 首行计数 == 实际列出的条目数（R3.1 ③）· 总数另行给出（避免「只有 1 条」的误导）
        const long total = count_before(r.error, " cross-module edge(s)");
        REQUIRE(total == 2);
        const long listed =
            count_before(r.error, " of " + std::to_string(total) + " cross-module edge(s)");
        REQUIRE(listed == 1);
        REQUIRE(listed == static_cast<long>(count_indexed_lines(r.error)));
        // ④ 元组第 2 项 = 1（本档只在 `warnings` 里报**第一条**边）
        //    ⚠️ 措辞 MUST 是**条件式**「would be synthesized」—— 本档**不合成**
        //    ⇒ ⇒ 声称「已合成」是假陈述 ⇒ ⇒ 断言过去式短语 `synthesized cross-module`
        //    （`Warn` / `Fatal` 两档的措辞）不出现
        std::size_t synth_lines = 0;
        for (const auto &w : r.warnings) {
            if (w.find("synthesized") == std::string::npos) {
                continue;
            }
            ++synth_lines;
            REQUIRE(w.find("synthesized cross-module") == std::string::npos);
            REQUIRE(w.find("would be synthesized") != std::string::npos);
            // 本档**不带**产物名（ADR-060 §2.4.1）
            REQUIRE(w.find("__x_") == std::string::npos);
            REQUIRE(w.find("net '") == std::string::npos);
        }
        REQUIRE(synth_lines == 1);
    }
}

// ═════════════════════════════════════════════════════════════════════════
// R21-A 的**负向对照**（ADR-070 D1 · 「放宽过头」的防护）
//   ⚠️ 「真双驱动」的两个合成驱动争**同一个子 input pin** 在 IR 层**结构性不可达**
//      （`ch_in` 的 `set_driver` 是 **last-wins** ⇒ ⇒ 一个 pin 只可能有**一个** IR 驱动
//      ⇒ ⇒ 分析层不会同时产出两条 `into_child == true` 的边）
//      ⇒ ⇒ 该负向对照**无法**用真实 DUT 构造 ⇒ ⇒ 它的保障载体 = **代码不变量**
//      （`add_conn` 只跳过 `!c.into_child` 的行 · 见源码注释）+ capability 的反向
//      Requirement ⇒ ⇒ **不作假绿**：本文件不写「已覆盖」。
//   ⚠️ 可构造的两条（b / c）**必须**有。
// ═════════════════════════════════════════════════════════════════════════

TEST_CASE("hierarchical emission: child output shared by a sibling and a parent output port",
          "[hierarchy][emit][policy][rewire]") {
    // (c) 形态 = RV32I 21–23 条的**最小复现**：子 output 的一个消费者是兄弟子模块，
    //     另一个是**父 `output` 端口** ⇒ ⇒ H-B 登记落点网后：
    //       · 实例语句里 `.dout(<wire>)` **恰好一次**（分析层的旧行被丢弃）
    //       · 父 `output` 端口由**显式 `assign`** 取值（决策⑤：不丢连接）
    //       · `rewired_pins`（**结构化字段** · 不是 CHWARN）点名该 pin
    ch::ch_device<MixSharedConsumerTop> dev;
    const std::string path = kOutDir() + "/shared_consumer.v";
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);

    const std::string all = strip_synth_comments(read_file(path));
    const std::string top = module_text(all, "top");
    REQUIRE_FALSE(top.empty());

    // ① 中转网**声明**在 top 内
    REQUIRE(top.find("logic [7:0] top_a_unnamed_output;") != std::string::npos);
    // ② 驱动端 pin **恰好一次**（旧行 + 新行并存 ⇒ Verilator `Duplicate pin connection`）
    REQUIRE(count_occurrences(top, ".top_a_unnamed_output(") == 1);
    // ③ 父 `output` 端口由 `assign` 取该网的值（**不丢连接**）
    {
        // ⚠️ MUST 拆开写（Catch2 的 `||` 重载会把 `a != npos || b != npos` 判成
        //    **链式比较** ⇒ 编译期 static_assert 失败）
        // ⚠️ 端口名 = 该节点的 **ctx 级全局名**（`top_unnamed_output` · 与扁平产物逐字相同）
        const bool assign_from_wire =
            top.find("assign top_unnamed_output = top_a_unnamed_output;") != std::string::npos;
        REQUIRE(assign_from_wire);
    }
    // ④ **结构化字段**（不是 CHWARN）点名该 pin ⇒ ⇒ `warnings` 的语义不被稀释
    const bool named = std::any_of(r.rewired_pins.begin(), r.rewired_pins.end(),
                                  [](const std::string &p) {
                                      return p.find("top:a.top_a_unnamed_output -> "
                                                    "top_a_unnamed_output") != std::string::npos;
                                  });
    REQUIRE(named);
}

TEST_CASE("hierarchical emission: fan-out across different LCAs stays fail-closed",
          "[hierarchy][emit][policy][negative]") {
    // (b) 同一子输出被**不同 LCA** 下的两个兄弟消费 ⇒ ⇒ 兄弟边机制**不支持**
    //     ⇒ ⇒ MUST **仍 fail-closed** 且消息**点名**（不许静默放过 ⇒ 那会造出双驱动产物）
    ch::ch_device<FanAcrossLcaTop> dev;
    const std::string path = kOutDir() + "/fan_across_lca.v";
    std::remove(path.c_str());
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE_FALSE(r.ok);
    REQUIRE_FALSE(file_exists(path));
    // 消息 MUST 点名涉及的边（不是只有计数）
    REQUIRE(r.error.find("top_mid_a_unnamed_output") != std::string::npos);
    REQUIRE(r.error.find("sibling edge") != std::string::npos);
}

TEST_CASE("hierarchical emission: sibling edges go through a parent-module wire",
          "[hierarchy][emit][implicit][sibling]") {
    // ⚠️ 兄弟边（design §7.2.3）：共同祖先内一根**中转线** + 两处实例端口映射
    //    ⇒ ⇒ **零**隐式端口（兄弟之间本来就不该有端口）
    ch::ch_device<TwoSiblingTop> dev;
    const std::string path = kOutDir() + "/sibling_wire.v";

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    // ⚠️ **本批之前**：这是 fail-closed ⇒ ⇒ 「能产出」本身就是判别力
    REQUIRE(r.ok);

    const std::string all = read_file(path);
    const std::string top = module_text(all, "top");
    REQUIRE_FALSE(top.empty());

    // ① 两条兄弟边 ⇒ **恰好两根**中转线（每根**只声明一次**）
    REQUIRE(count_occurrences(top, "logic [7:0] top_a_unnamed_output;") == 1);
    REQUIRE(count_occurrences(top, "logic [7:0] top_c_unnamed_output;") == 1);
    // ② 驱动端（子 **output** 端口）接上该线
    REQUIRE(top.find(".top_a_unnamed_output(top_a_unnamed_output)") != std::string::npos);
    REQUIRE(top.find(".top_c_unnamed_output(top_c_unnamed_output)") != std::string::npos);
    // ③ 被驱动端（子 **input** 端口）从该线取
    REQUIRE(top.find(".top_b_unnamed_input(top_a_unnamed_output)") != std::string::npos);
    REQUIRE(top.find(".top_d_unnamed_input(top_c_unnamed_output)") != std::string::npos);
    // ④ 兄弟边**不**合成隐式端口（`__if_` / `__x_` 一个都不该出现）
    REQUIRE(top.find("__if_") == std::string::npos);
    REQUIRE(top.find("__x_") == std::string::npos);
    // ⑤ 顶层端口表不变（不因兄弟边多出任何端口）
    const std::string top_header = top.substr(0, top.find(");"));
    REQUIRE(top_header.find("__if_") == std::string::npos);
    REQUIRE(top_header.find("__x_") == std::string::npos);
}

TEST_CASE("hierarchical emission: third-axis pass-through uses port adapter",
          "[hierarchy][emit][implicit][third_axis]") {
    // ⚠️ 第三轴（ADR-060 §2.1）：driver 在**更上层** ⇒ 沿祖先链**逐级同名** input 端口
    //    ⇒ ⇒ 每一级的端口名 = 驱动节点的 **ctx 级全局名**（⇒ 顶层与扁平产物**逐字相同**）
    ch::ch_device<AxTop> dev;
    const std::string path = kOutDir() + "/third_axis_port.v";

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    // ⚠️ **本批之前**：fail-closed ⇒ ⇒ 「能产出」本身就是判别力
    REQUIRE(r.ok);

    const std::string all = read_file(path);
    const std::string mid = module_text(all, "ax_mid");
    const std::string leaf = module_text(all, "ax_leaf");
    const std::string top = module_text(all, "top");
    REQUIRE_FALSE(mid.empty());
    REQUIRE_FALSE(leaf.empty());
    REQUIRE_FALSE(top.empty());

    // ① 中间层有**同名** pass-through input 端口（名字 = 驱动节点的 ctx 级全局名）
    REQUIRE(mid.find("input [7:0] top_unnamed_input") != std::string::npos);
    // ② 顶层把自己的**同名端口**接进去（⇒ 顶层端口表 = 扁平 ⇒ 外部在同一处驱动）
    REQUIRE(top.find(".top_unnamed_input(top_unnamed_input)") != std::string::npos);
    // ③ 叶层：**port adapter** ⇒ mid 用同名端口驱动 leaf **自己的** input 端口
    REQUIRE(mid.find(".top_mid_leaf_unnamed_input(top_unnamed_input)") != std::string::npos);
    // ④ 叶 module 体内**不**引用父层信号（零跨 module 引用）
    REQUIRE(leaf.find("top_unnamed_input") == std::string::npos);
    // ⑤ 顶层端口表**不**多出框架端口
    const std::string top_header = top.substr(0, top.find(");"));
    REQUIRE(top_header.find("__if_") == std::string::npos);
    REQUIRE(top_header.find("__x_") == std::string::npos);

    // ⑥ **确定性**（同一设计两次生成逐字节相同）
    const std::string path2 = kOutDir() + "/third_axis_port_2.v";
    auto r2 = ch::toVerilogHierarchical(path2, dev.instance());
    REQUIRE(r2.ok);
    REQUIRE(read_file(path2) == all);
}

TEST_CASE("hierarchical emission: third-axis pass-through uses node adapter",
          "[hierarchy][emit][implicit][third_axis]") {
    // ⚠️ 第三轴 + **reg 叶端点**（叶端点不是端口 ⇒ 合成端口 + **驱动重定向**）
    //    ⇒ ⇒ 不重定向 ⇒ 该寄存器退化成「保持」⇒ ⇒ **静默丢驱动**
    ch::ch_device<AxRegTop> dev;
    const std::string path = kOutDir() + "/third_axis_reg.v";

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);

    const std::string all = read_file(path);
    const std::string mid = module_text(all, "ax_reg_mid");
    const std::string leaf = module_text(all, "ax_reg_leaf");
    const std::string top = module_text(all, "top");
    REQUIRE_FALSE(mid.empty());
    REQUIRE_FALSE(leaf.empty());
    REQUIRE_FALSE(top.empty());

    // ① 叶层有**同名** input 端口（node adapter 在叶层合成）
    REQUIRE(leaf.find("input [7:0] top_unnamed_input") != std::string::npos);
    // ② ⭐ **驱动重定向**：寄存器 next 改由该合成端口提供
    REQUIRE(leaf.find("top_mid_leaf_reg <= top_unnamed_input;") != std::string::npos);
    REQUIRE(leaf.find("Register update (no next)") == std::string::npos);
    // ③ 中间层同样有同名端口，并由上一层驱动
    REQUIRE(mid.find("input [7:0] top_unnamed_input") != std::string::npos);
    REQUIRE(mid.find(".top_unnamed_input(top_unnamed_input)") != std::string::npos);
    // ④ 顶层接自己的同名端口
    REQUIRE(top.find(".top_unnamed_input(top_unnamed_input)") != std::string::npos);
}

TEST_CASE("hierarchical emission: driver walk stops at the redirected named proxy",
          "[hierarchy][emit][implicit][walk]") {
    // ⚠️ R2 的第二条 `src(0)` 路径（`print_input` 的 driver walk）：
    //    守卫 = 「只穿透**未命名** proxy」⇒ 被重定向的 proxy **有名字** ⇒ 天然停下。
    //    ⚠️ 若不守：穿透到 `src(0)` ⇒ 父层信号名 ⇒ 本 module 内**未声明** ⇒ 非法 Verilog。
    ch::ch_device<ProxyDinTop> dev;
    const std::string path = kOutDir() + "/walk_named_proxy.v";
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);

    const std::string all = read_file(path);
    const std::string mid = module_text(all, "proxy_din_mid");
    REQUIRE_FALSE(mid.empty());

    // ① 重定向本身生效：命名 proxy 由合成端口驱动（本地 wire）
    REQUIRE(mid.find("assign top_mid_payload = __if_0;") != std::string::npos);
    // ② ⭐ inline 子组件的输入**读该 proxy 的本地 wire 名**
    REQUIRE(mid.find("assign top_mid_leaf_unnamed_input = top_mid_payload;") !=
            std::string::npos);
    // ③ 负向：MUST NOT 穿透到父层节点（`top_unnamed_input` 在本 module 内未声明）
    REQUIRE(mid.find("top_unnamed_input") == std::string::npos);
}

TEST_CASE("hierarchical emission: cross-module width mismatch is rejected before synthesis",
          "[hierarchy][emit][width]") {
    // ⚠️ **W1**（ADR-060 v1.10 · v1.13 覆盖**全部**合成 site）：
    //    合成端口宽度只能取**子侧** ⇒ 两端不一致 ⇒ Verilog 静默扩展/截断
    //    ⇒ ⇒ MUST 在**合成之前**拒绝，且诊断点名两端与两个宽度 + 给出可行动修法。
    //    ⚠️ 四条路径**各一**：行 1 / 行 2 × {寄存器, proxy}，双向（截断 9→8 / 扩展 8→9）。
    struct Case {
        const char *name;
        const char *expect;
        std::function<ch::HierarchyEmitResult(const std::string &)> run;
    };
    const std::vector<Case> cases = {
        {"width_row1_reg", "9-bit driver -> 8-bit target",
         [](const std::string &p) {
             ch::ch_device<WidthRegTop> d;
             return ch::toVerilogHierarchical(p, d.instance());
         }},
        {"width_row1_proxy", "9-bit driver -> 8-bit target",
         [](const std::string &p) {
             ch::ch_device<WidthProxyTop> d;
             return ch::toVerilogHierarchical(p, d.instance());
         }},
        {"width_row2_reg", "8-bit driver -> 9-bit target",
         [](const std::string &p) {
             ch::ch_device<WidthRow2Top> d;
             return ch::toVerilogHierarchical(p, d.instance());
         }},
        {"width_row2_proxy", "8-bit driver -> 9-bit target",
         [](const std::string &p) {
             ch::ch_device<WidthProxyRow2Top> d;
             return ch::toVerilogHierarchical(p, d.instance());
         }},
    };
    for (const auto &c : cases) {
        const std::string path = kOutDir() + "/" + c.name + ".v";
        std::remove(path.c_str());   // ⚠️ 判据依赖「失败不留文件」⇒ 先清掉上一轮（含变异轮）的残留
        auto r = c.run(path);
        INFO("case: " << c.name << " · error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE_FALSE(file_exists(path));   // ⇒ fail-closed：不留产物
        REQUIRE(r.error.find("width mismatch") != std::string::npos);
        REQUIRE(r.error.find(c.expect) != std::string::npos);
        REQUIRE(r.error.find("Remedy:") != std::string::npos);
    }
}

TEST_CASE("hierarchical emission: undriven layered descendant input is rejected",
          "[hierarchy][emit][undriven]") {
    // ⚠️ ADR-072 **D1-f / D1-h**：悬空**后代**输入 MUST 使发射 fail-closed
    //    ⇒ ⇒ ① `ok == false` · ② `error` 点名端口 + module + 层级（全部）· ③ 不留产物
    ch::ch_device<BubbleTop> dev;
    const std::string path = kOutDir() + "/undriven_layered.v";
    std::remove(path.c_str());
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE_FALSE(r.ok);
    // ① 点名端口（名字 = ctx 级全局名）
    REQUIRE(r.error.find("top_mid_leaf_unnamed_input") != std::string::npos);
    // ② 点名 module + 层级链（`top.mid.leaf -> top.mid -> top`）
    REQUIRE(r.error.find("top.mid.leaf") != std::string::npos);
    REQUIRE(r.error.find("top.mid.leaf -> top.mid -> top") != std::string::npos);
    // ③ fail-closed：不留任何产物
    REQUIRE(r.files.empty());
    REQUIRE_FALSE(file_exists(path));
}

TEST_CASE("hierarchical emission: inline descendant's dangling input is rejected (AC17)",
          "[hierarchy][emit][undriven][inline]") {
    // ⚠️ ADR-072 **V18**：**inline 折叠进根**的悬空 `ch_in` **同样** MUST 被拒
    //    ⇒ ⇒ 它**不在**根自有 `__io` 里 ⇒ 不是合法的顶层 input。
    //    ⚠️ 旧行为（把该用例断言成 `REQUIRE(r.ok)` = 「拒绝它们等于拒绝合法设计」）
    //       已**翻转**。
    ch::ch_device<RootUndrivenTop> dev;
    const std::string path = kOutDir() + "/undriven_inline_root.v";
    std::remove(path.c_str());
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE_FALSE(r.ok);
    // 点名端口（inline 子组件的未驱动 `din`）+ 其 module 路径 + 组件路径
    REQUIRE(r.error.find("top_u_unnamed_input") != std::string::npos);
    REQUIRE(r.error.find("component 'top.u'") != std::string::npos);
    REQUIRE(r.files.empty());
    REQUIRE_FALSE(file_exists(path));
}

// ============================================================================
// AC17 的**配对正向**判据：同一拓扑，**只因有无 driver** ⇒ 一拒一放
// ============================================================================
// ⚠️ **为什么必须有这一条（判别力的另一半）**：AC17 的负向用例只证明
//    「未驱动 ⇒ 被拒」⇒ ⇒ 它**证明不了**「拒绝没有过宽」⇒ ⇒ 若实现退化成
//    「inline 子组件的 input **一律**不许」（哪怕它有 driver）⇒ ⇒ 负向用例**仍绿**
//    ⇒ ⇒ 零判别力。⇒ ⇒ 本用例用**同一个拓扑**（inline 子组件 + 同样的端口）
//    只改**一件事**：给子组件的 `din` 接上 driver ⇒ ⇒ MUST 可发射成功。
//    ⇒ ⇒ 这对用例合起来钉住「拒绝的**触发条件**是「没有 driver」，不是「是后代」。
TEST_CASE("hierarchical emission: inline descendant's input WITH a driver is accepted "
          "(AC17 的配对正向)",
          "[hierarchy][emit][undriven][inline]") {
    ch::ch_device<RootDrivenTop> dev;
    const std::string path = kOutDir() + "/driven_inline_root.v";
    std::remove(path.c_str());
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);
    REQUIRE(r.error.empty());
    REQUIRE(r.files.size() == 1);
    REQUIRE(file_exists(path));
}

TEST_CASE("hierarchical emission: inline descendant's input tied off by the parent is accepted "
          "(AC17 的配对正向 · tie-off)",
          "[hierarchy][emit][undriven][inline]") {
    // ⚠️ **tie-off 是合法的第二条出路**（ADR-072 D1-f 的错误文本自带这条提示）：
    //    父层显式给常量 ⇒ ⇒ 该输入**有** driver ⇒ ⇒ **不**触发拒绝。
    //    ⇒ ⇒ 与上一条一起，证明「拒绝只看 driver 有无」，不看「是后代与否」。
    ch::ch_device<RootTiedTop> dev;
    const std::string path = kOutDir() + "/tied_inline_root.v";
    std::remove(path.c_str());
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);
    REQUIRE(r.error.empty());
    REQUIRE(r.files.size() == 1);
    REQUIRE(file_exists(path));
}

TEST_CASE("hierarchical emission: upward pass-through synthesizes output ports on each level",
          "[hierarchy][emit][upward]") {
    // ⚠️ ADR-060 v1.13 G3 / G0：有 driver 的**向上** pass-through（子 → 祖先，非直接父子）
    //    ⇒ ⇒ 每级合成 **output** 端口（值向上传），与冒泡**同一套链**（方向相反）。
    ch::ch_device<UpTop> dev;
    const std::string path = kOutDir() + "/upward.v";
    std::remove(path.c_str());
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);

    const std::string all = read_file(path);
    const std::string top = module_text(all, "top");
    const std::string mid = module_text(all, "up_mid");
    const std::string leaf = module_text(all, "up_leaf");
    REQUIRE_FALSE(top.empty());
    REQUIRE_FALSE(mid.empty());
    REQUIRE_FALSE(leaf.empty());

    // ① 叶层：合成 **output** 端口 `__up_0` + 体内由驱动节点赋值
    REQUIRE(leaf.find("output [7:0] __up_0") != std::string::npos);
    REQUIRE(leaf.find("assign __up_0 = top_mid_leaf__reg;") != std::string::npos);
    // ② 中间层：同名 output 端口，由**子实例**驱动（⚠️ MUST NOT 出现 `assign X = ;`）
    REQUIRE(mid.find("output [7:0] __up_0") != std::string::npos);
    REQUIRE(mid.find(".__up_0(__up_0)") != std::string::npos);
    REQUIRE(all.find("assign __up_0 = ;") == std::string::npos);
    // ③ 顶层：孙层寄存器**直连**顶层 output（值向上贯通，零跨 module assign）
    REQUIRE(top.find(".__up_0(top_unnamed_output)") != std::string::npos);
    // ④ 叶 module 体内 MUST NOT 引用顶层信号名
    REQUIRE(leaf.find("top_unnamed_output") == std::string::npos);
}

TEST_CASE("hierarchical emission: undriven rejection lists every dangling input",
          "[hierarchy][emit][undriven][policy]") {
    // ⚠️ ADR-072 D1-f：拒绝 MUST 列出**全部**悬空后代输入（不是首条）
    //    ⇒ ⇒ 诊断广度用例 MUST 含**两个**实例（否则「全部」与「首条」不可区分）
    {
        ch::ch_device<BubbleTwoTop> dev;
        const std::string path = kOutDir() + "/undriven_reject_two.v";
        std::remove(path.c_str());
        HierarchyEmitOptions opts;
        opts.undriven_policy = UndrivenPolicy::Reject;
        auto r = ch::toVerilogHierarchical(path, dev.instance(), opts);
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("top_a_unnamed_input") != std::string::npos);
        REQUIRE(r.error.find("top_b_unnamed_input") != std::string::npos);
        // 层级链（点名「属于哪几层」）
        REQUIRE(r.error.find("top.a -> top") != std::string::npos);
        REQUIRE(r.error.find("top.b -> top") != std::string::npos);
        REQUIRE_FALSE(file_exists(path));   // fail-closed：不留产物
    }
    // ⚠️ **不误拒**：**根自己**的悬空 `ch_in` MUST 仍产出（它就是顶层 input）
    {
        ch::ch_device<RootOnlyUndriven> dev;
        const std::string path = kOutDir() + "/undriven_reject_root_own.v";
        std::remove(path.c_str());
        HierarchyEmitOptions opts;
        opts.undriven_policy = UndrivenPolicy::Reject;
        auto r = ch::toVerilogHierarchical(path, dev.instance(), opts);
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        REQUIRE(file_exists(path));
        const std::string top = module_text(read_file(path), "top");
        REQUIRE(top.find("input [7:0] top_unnamed_input") != std::string::npos);
    }
}

TEST_CASE("hierarchical emission: port provenance covers the three remaining origins",
          "[hierarchy][emit][provenance]") {
    // ⚠️ G2（ADR-058 v1.12 §2.3）：端口清单 = **value-only**，
    //    且每个条目 MUST 能在产物里找到（expected ⊆ actual 的外部可观测形态）。
    //    ⚠️ ADR-072 **D1-h**：来源只剩**三类**（`Self` / `ClockReset` / `Synthesized`）
    //       —— 「inline 折叠」与「冒泡」两类已退役。
    auto width_text = [](std::uint32_t w) {
        return w <= 1 ? std::string() : ("[" + std::to_string(w - 1) + ":0] ");
    };
    auto check_entries = [&](const ch::HierarchyEmitResult &r, const std::string &path) {
        const std::string all = read_file(path);
        REQUIRE_FALSE(all.empty());
        for (const auto &p : r.port_provenance) {
            const std::string mod = module_text(all, p.module);
            INFO("entry: " << p.module << " / " << p.port << " / " << p.width);
            REQUIRE_FALSE(mod.empty());
            const std::string decl =
                std::string(p.is_input ? "input " : "output ") + width_text(p.width) + p.port;
            REQUIRE(mod.find(decl) != std::string::npos);
        }
    };
    auto origins_of = [](const ch::HierarchyEmitResult &r) {
        std::set<ch::PortProvenanceOrigin> s;
        for (const auto &p : r.port_provenance) {
            s.insert(p.origin);
        }
        return s;
    };

    // ① 自身 + clock/reset（inline 后代的 `ch_out` 已**不再**是端口）
    {
        ch::ch_device<InlineOutTop> dev;
        const std::string path = kOutDir() + "/prov_inline.v";
        const std::string path2 = kOutDir() + "/prov_inline_2.v";
        std::remove(path.c_str());
        std::remove(path2.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        auto r2 = ch::toVerilogHierarchical(path2, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        REQUIRE(r2.ok);
        const auto o = origins_of(r);
        REQUIRE(o.size() == 2);   // ⚠️ 顶层**只允许** Self / ClockReset
        REQUIRE(o.count(ch::PortProvenanceOrigin::Self) == 1);
        REQUIRE(o.count(ch::PortProvenanceOrigin::ClockReset) == 1);
        // 后代 `ch_out` MUST NOT 出现在**任何** module 的端口清单里
        for (const auto &p : r.port_provenance) {
            INFO("port: " << p.module << " / " << p.port);
            REQUIRE(p.port.find("kid_") == std::string::npos);
        }
        // 确定性：两次生成的清单逐项相同（顺序也相同）
        REQUIRE(r.port_provenance.size() == r2.port_provenance.size());
        for (std::size_t i = 0; i < r.port_provenance.size(); ++i) {
            REQUIRE(r.port_provenance[i].module == r2.port_provenance[i].module);
            REQUIRE(r.port_provenance[i].port == r2.port_provenance[i].port);
            REQUIRE(r.port_provenance[i].is_input == r2.port_provenance[i].is_input);
            REQUIRE(r.port_provenance[i].width == r2.port_provenance[i].width);
            REQUIRE(r.port_provenance[i].origin == r2.port_provenance[i].origin);
        }
        check_entries(r, path);
    }

    // ② 合成端口（行 1 的 `__if_<n>`）
    {
        ch::ch_device<OuterRow1> dev;
        const std::string path = kOutDir() + "/prov_synth.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        REQUIRE(origins_of(r).count(ch::PortProvenanceOrigin::Synthesized) == 1);
        bool named = false;
        for (const auto &p : r.port_provenance) {
            if (p.origin == ch::PortProvenanceOrigin::Synthesized) {
                REQUIRE(p.port.rfind("__if_", 0) == 0);
                named = true;
            }
        }
        REQUIRE(named);
        check_entries(r, path);
    }
}

TEST_CASE("hierarchical emission: port table guard rejects missing/duplicate/mismatched ports",
          "[hierarchy][emit][provenance][guard]") {
    // ⚠️ G2 的**机械判据**单测：正确实现下「缺端口」这条路径从公开 API 不可达
    //    ⇒ ⇒ 直接喂构造好的端口表（否则判据无法证明守卫本身有判别力）
    using ch::PortProvenance;
    using ch::PortProvenanceOrigin;
    const PortProvenance a{"m", "a", true, 8, PortProvenanceOrigin::Self};
    REQUIRE(ch::detail::check_port_table({a}, {a}).empty());
    // ① 缺端口 ⇒ 点名 module + 端口
    const auto missing = ch::detail::check_port_table({a}, {});
    REQUIRE(missing.find("'a'") != std::string::npos);
    REQUIRE(missing.find("'m'") != std::string::npos);
    REQUIRE(missing.find("missing") != std::string::npos);
    // ② 方向 / 宽度不一致 ⇒ 不是「名字对上就算」
    REQUIRE(ch::detail::check_port_table(
                {a}, {PortProvenance{"m", "a", false, 8, PortProvenanceOrigin::Self}})
                .find("inconsistent") != std::string::npos);
    REQUIRE(ch::detail::check_port_table(
                {a}, {PortProvenance{"m", "a", true, 9, PortProvenanceOrigin::Self}})
                .find("inconsistent") != std::string::npos);
    // ③ 同 module 内重名 ⇒ 拒绝
    REQUIRE(ch::detail::check_port_table({a, a}, {a, a}).find("duplicate") != std::string::npos);
}

TEST_CASE("hierarchical emission: interface whitelist decision table",
          "[hierarchy][emit][whitelist]") {
    // ⚠️ ADR-062 §2.6：接口 MUST 限于 `ch_uint` / `ch_bool`（+ 框架供给的 clock/reset）
    //    ⇒ ⇒ 端口节点类型 MUST ∈ {input, output, clock, reset}，其余一律拒绝。
    using ch::core::lnodetype;
    for (auto ty : {lnodetype::type_input, lnodetype::type_output, lnodetype::type_clock,
                    lnodetype::type_reset}) {
        REQUIRE(ch::detail::is_whitelisted_port_node(ty));
    }
    for (auto ty : {lnodetype::type_none, lnodetype::type_lit, lnodetype::type_proxy,
                    lnodetype::type_op, lnodetype::type_reg, lnodetype::type_mem,
                    lnodetype::type_mux, lnodetype::type_mem_read_port,
                    lnodetype::type_mem_write_port, lnodetype::type_bitsupdate}) {
        INFO("type: " << static_cast<int>(ty));
        REQUIRE_FALSE(ch::detail::is_whitelisted_port_node(ty));
    }
    // 拒绝 MUST 点名 module + 端口（ADR-062 §2.6）
    const auto err = ch::detail::check_interface_whitelist(
        "m", {{"bad", lnodetype::type_mem_read_port}});
    REQUIRE_FALSE(err.empty());
    REQUIRE(err.find("'bad'") != std::string::npos);
    REQUIRE(err.find("'m'") != std::string::npos);
    REQUIRE(err.find("ADR-062") != std::string::npos);
}

TEST_CASE("hierarchical emission: rejection diagnostics name the offending module and port",
          "[hierarchy][emit][reject][naming]") {
    // ⚠️ B3b：每条拒绝 MUST 在 `HierarchyEmitResult.error` 里**点名**（不是只打 stderr）
    //    ① 跨模块 `ch_mem` ⇒ 点名两端 module + 给出两条「mem 与使用者同层」的替代路径
    {
        ch::ch_device<MemParent> dev;
        const std::string path = kOutDir() + "/reject_mem.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("cross-module ch_mem") != std::string::npos);
        // 诊断点名两端 **module key**（= 组件路径；不是 module_type_name）
        REQUIRE(r.error.find("'top.child'") != std::string::npos);
        REQUIRE(r.error.find("'top'") != std::string::npos);
        REQUIRE(r.error.find("(1)") != std::string::npos);
        REQUIRE(r.error.find("(2)") != std::string::npos);
        REQUIRE_FALSE(file_exists(path));
    }
    // ② 成层组件自驱动 `ch_in` ⇒ 点名端口
    {
        ch::ch_device<SelfDrivenLeaf> dev;
        const std::string path = kOutDir() + "/reject_selfdrv.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("drives its own") != std::string::npos);
        REQUIRE(r.error.find("unnamed_input") != std::string::npos);
        REQUIRE_FALSE(file_exists(path));
    }
}

TEST_CASE("hierarchical emission: row-2 implicit output port is synthesized",
          "[hierarchy][emit][implicit]") {
    ch::ch_device<OuterRow2> dev;
    const std::string path = kOutDir() + "/row2_implicit.v";

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    // ⚠️ **本批之前**：这类形态是 fail-closed（响亮拒绝）⇒ ⇒ 「能产出」本身就是判别力
    REQUIRE(r.ok);
    REQUIRE(r.files.size() == 1);

    const std::string all = read_file(path);
    REQUIRE_FALSE(all.empty());

    const std::string child = module_text(all, "inner_row2");
    const std::string parent = module_text(all, "top");
    REQUIRE_FALSE(child.empty());
    REQUIRE_FALSE(parent.empty());

    // ① 子 module 有一个**合成 output 端口** `__x_0`（ADR-060 §2.2：合成名只在非顶层）
    REQUIRE(child.find("output [7:0] __x_0") != std::string::npos);
    // ② 子 module 体内：合成端口由**子侧节点**驱动
    REQUIRE(child.find("assign __x_0 = ") != std::string::npos);
    // ③ 父 module 的实例端口映射接上它（值由实例端口映射提供 ⇒ 不是跨 module assign）
    REQUIRE(parent.find(".__x_0(") != std::string::npos);
    // ④ **零跨 module assign**：父层不得引用子 module 的**内部信号**
    //    （⚠️ 端口名 `top_inner_unnamed_input` 出现在实例映射里是**合法**的 ⇒ ⇒ 只查内部信号）
    REQUIRE(parent.find("top_inner_reg") == std::string::npos);
    REQUIRE(parent.find("top_inner__reg") == std::string::npos);
    // ⑤ 合成名**只**出现在非顶层 module（顶层端口名 MUST NOT 带框架前缀）
    //    ⚠️ 合成名**合法地**出现在父层的**实例映射**里（`. __x_0(...)` ⇒ ⇒ 那是子端口名）
    //    ⇒ ⇒ 判据 MUST 只查父层的**端口声明**（module 头）⇒ ⇒ 不查 body
    const std::string parent_header = parent.substr(0, parent.find(");"));
    REQUIRE(parent_header.find("__x_") == std::string::npos);
    REQUIRE(parent_header.find("__if_") == std::string::npos);
    // ⑥ 未被子层消费的 output 端口 MUST 以**空连接**出现（`.port()`）
    //    （否则 Verilator 报 PINMISSING ⇒ ⇒ lint 失败）
    REQUIRE(parent.find(".top_inner_unnamed_output()") != std::string::npos);
}

TEST_CASE("hierarchical emission: row-1 implicit input port is synthesized",
          "[hierarchy][emit][implicit]") {
    ch::ch_device<OuterRow1> dev;
    const std::string path = kOutDir() + "/row1_implicit.v";

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    // ⚠️ **本批之前**：这类形态是 fail-closed ⇒ ⇒ 「能产出」本身就是判别力
    REQUIRE(r.ok);

    const std::string all = read_file(path);
    const std::string child = module_text(all, "inner_row1");
    const std::string parent = module_text(all, "top");
    REQUIRE_FALSE(child.empty());
    REQUIRE_FALSE(parent.empty());

    // ① 子 module 有一个**合成 input 端口** `__if_0`（值由父层提供）
    REQUIRE(child.find("input [7:0] __if_0") != std::string::npos);
    // ② ⭐ **驱动重定向**：子内的寄存器 next **改由该端口驱动**
    //    （⚠️ 不重定向 ⇒ ⇒ 该寄存器退化成「保持」⇒ ⇒ **静默丢驱动**）
    REQUIRE(child.find("__if_0;") != std::string::npos);
    REQUIRE(child.find("Register update (no next)") == std::string::npos);
    // ③ 父 module 的实例端口映射把**父层驱动**接到它
    REQUIRE(parent.find(".__if_0(") != std::string::npos);
    // ④ 子 module 内**不**出现父层的驱动信号（零跨 module 引用）
    REQUIRE(child.find("top_unnamed_input") == std::string::npos);
    // ⑤ 合成名**只**出现在非顶层 module 的**端口声明**里
    const std::string parent_header = parent.substr(0, parent.find(");"));
    REQUIRE(parent_header.find("__if_") == std::string::npos);
    REQUIRE(parent_header.find("__x_") == std::string::npos);
}

TEST_CASE("hierarchical emission: row-1 proxy sub-form is synthesized",
          "[hierarchy][emit][implicit]") {
    ch::ch_device<OuterProxy> dev;
    const std::string path = kOutDir() + "/proxy_implicit.v";

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    // ⚠️ **本批之前**：proxy 子形态是 fail-closed ⇒ ⇒ 「能产出」本身就是判别力
    REQUIRE(r.ok);

    const std::string all = read_file(path);
    const std::string child = module_text(all, "inner_proxy");
    const std::string parent = module_text(all, "top");
    REQUIRE_FALSE(child.empty());
    REQUIRE_FALSE(parent.empty());

    // ① 子 module 有**合成 input 端口**（值由父层提供）
    REQUIRE(child.find("input [7:0] __if_0") != std::string::npos);
    // ② ⭐ **proxy 的驱动改由合成端口提供** —— 这是 oracle 指出的「漏接 ⇒ 静默读 X」
    //    的失败模式：默认 warning 集**不查** `UNDRIVEN` ⇒ lint **看不见**漏接
    //    ⇒ ⇒ 这条结构断言是本形态的**唯一**本地判别力
    REQUIRE(child.find("= __if_0;") != std::string::npos);
    // ③ 该 proxy **有 `logic` 声明**（否则 `assign` 引用未声明信号 ⇒ 非法的 Verilog）
    REQUIRE(child.find("logic [7:0] top_inner_payload") != std::string::npos);
    // ④ 父 module 的实例端口映射接上它
    REQUIRE(parent.find(".__if_0(") != std::string::npos);
    // ⑤ 子 module 内**不**出现父层的驱动信号（零跨 module 引用）
    REQUIRE(child.find("top_unnamed_input") == std::string::npos);
    // ⑥ 合成名只在非顶层 module 的**端口声明**里
    const std::string parent_header = parent.substr(0, parent.find(");"));
    REQUIRE(parent_header.find("__if_") == std::string::npos);
    REQUIRE(parent_header.find("__x_") == std::string::npos);
}

TEST_CASE("hierarchical emission: matrix-out forms are rejected loudly",
          "[hierarchy][emit][implicit][reject]") {
    // ⚠️ **第七格**（父层改写子内部运算操作数）⇒ ⇒ **MUST 拒绝**（不是静默产出错产物）
    {
        ch::ch_device<OuterOp> dev;
        auto r = ch::toVerilogHierarchical(kOutDir() + "/op_implicit.v",
                                           dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        // 诊断 MUST 点名该形态（否则用户无法定位）
        // ⚠️ **归因订正（ADR-066 决策 ④ · A5）**：诊断 MUST NOT 再说「需要隐式端口合成 /
        //   发射器无法合成」⇒ ⇒ 那是**假**归因（该能力 2026-11-05 已全部落地）⇒ ⇒
        //   MUST 改成「可映射性」措辞 + **可执行改法**（`hint:`）。
        REQUIRE(r.error.find("cannot be mapped onto module ports") != std::string::npos);
        REQUIRE(r.error.find("hint:") != std::string::npos);
        REQUIRE(r.error.find("implicit-port synthesis") == std::string::npos);
        // ⚠️ B3b：点名**节点 + module key**（MUST NOT 只抓 stderr）
        REQUIRE(r.error.find("top_inner_bits") != std::string::npos);
        REQUIRE(r.error.find("'top.inner'") != std::string::npos);
    }
    // ⚠️ **第八格**（父层驱动子 `ch_out`）⇒ ⇒ **MUST 拒绝**
    //    （合法 Verilog 里实例的 output 只能由实例内部驱动）
    {
        ch::ch_device<OuterOutDrv> dev;
        auto r = ch::toVerilogHierarchical(kOutDir() + "/outdrv_implicit.v",
                                           dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("cannot be mapped onto module ports") != std::string::npos);
        REQUIRE(r.error.find("hint:") != std::string::npos);
        REQUIRE(r.error.find("implicit-port synthesis") == std::string::npos);
        // ⚠️ B3b：点名**子侧 output 端口 + module key**
        REQUIRE(r.error.find("top_inner_unnamed_output") != std::string::npos);
        REQUIRE(r.error.find("'top.inner'") != std::string::npos);
    }
}

TEST_CASE("hierarchical emission: synthesized names never collide with user nodes",
          "[hierarchy][emit][implicit][naming]") {
    // ⚠️ 合成名 `__if_<n>` / `__x_<n>` **不经过**全局命名表的去重
    //    ⇒ ⇒ 用户节点恰好同名 ⇒ **重复声明** ⇒ ⇒ 发射前 MUST 顺延
    //    （本判据用「产物里没有重复声明」+「端口名唯一」来观测）
    ch::ch_device<OuterProxy> dev;
    const std::string path = kOutDir() + "/proxy_implicit.v";
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    REQUIRE(r.ok);
    const std::string all = read_file(path);
    const std::string child = module_text(all, "inner_proxy");
    // 端口声明里的合成名**只出现一次**（不重复声明）
    const std::string child_header =
        strip_synth_comments(child.substr(0, child.find(");")));
    // ⚠️ **2026-11-10 口径精确化**（P7 产物注释落地后）：合成物**现在带一行注释**
    //   （`// CppHDL-synth: implicit port <name> (ADR-060 2.4.1)` · ADR-060 §2.4.1.1 ③
    //   要求「端口表内、该条目**正上方单独成行**」）⇒ ⇒ 注释行**含**该名字
    //   ⇒ ⇒ 「子串出现次数」不再等于「声明次数」⇒ ⇒ **本判据的意图**（**不重复声明**）
    //   **未变** ⇒ ⇒ 口径从「子串出现次数」精确为「**声明**次数」（与下一条**同口径**）
    //   ⇒ ⇒ 故「**端口表内**该名字只出现 1 次」与 §2.4.1.1 ③ **冲突**（注释行合法地含该名字）
    //   ⇒ ⇒ 本判据按**声明**口径精确化 ⇒ ⇒ **意图（不重复声明）完全不变**
    REQUIRE(count_occurrences(child_header, "input [7:0] __if_0") == 1);
    // 且产物里没有「同名两次声明」的迹象：端口表里每个 `__if_` 名字唯一
    REQUIRE(count_occurrences(child_header, "__if_") ==
            count_occurrences(child_header, "input [7:0] __if_"));
}

TEST_CASE("hierarchical emission: inline descendant output is a body wire "
          "in a non-top module", "[hierarchy][emit][scope]") {
    ch::ch_device<F3Top> dev;
    const std::string path = kOutDir() + "/f3_scope.v";

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);

    const std::string all = read_file(path);
    const std::string mid = module_text(all, "f3_mid");
    const std::string top = module_text(all, "top");
    REQUIRE_FALSE(mid.empty());
    REQUIRE_FALSE(top.empty());
    const std::string mid_header = mid.substr(0, mid.find(");"));

    // ① ⚭� **mid（非顶层成层 module）的端口表 MUST NOT 含 inline 后代的 `ch_out`**
    //    （ADR-061 决策② 两作用域表 · 下格 ⇒ 它是**体内普通信号**）
    REQUIRE(mid_header.find("_leaf_unnamed_output") == std::string::npos);
    // ② 但它**在 mid 体内** ⇒ 有 `logic` 声明 + `assign`
    //    （⚠️ 缺声明 ⇒ `assign` 引用未声明信号 ⇒ Verilator 报 undeclared ⇒ lint 失败）
    REQUIRE(mid.find("logic [7:0] top_mid_leaf_unnamed_output;") != std::string::npos);
    // ⚠️ **必须断具体的 assign 行**（断「体内出现该名字」**太弱** ⇒ ⇒ 缺 assign 也不会红）
    REQUIRE(mid.find("assign top_mid_leaf_unnamed_output = ") != std::string::npos);
    // ③ mid **自身**的 `ch_out` 仍是端口（角色① 不受影响）
    REQUIRE(mid_header.find("output [7:0] top_mid_unnamed_output") != std::string::npos);
    // ⑤ ⭐ **产物确定性**（同一设计两次生成**逐字节相同**）
    //    ⚠️ 这是**常驻防线**：实施期曾观察到一次「同源码、跨 build 的两次运行产物不同」
    //    （缺 `assign top_mid_leaf_unnamed_output = …`）⇒ ⇒ **未能复现**
    //    ⇒ ⇒ 根因未定位 ⇒ ⇒ 故 MUST 有这条判据盯着（若它再出现 ⇒ ⇒ 转红）
    {
        const std::string path2 = kOutDir() + "/f3_scope_2.v";
        auto r2 = ch::toVerilogHierarchical(path2, dev.instance());
        REQUIRE(r2.ok);
        REQUIRE(read_file(path2) == all);
    }
    // ④ 顶层端口表含 **top 自身**的 `ch_out`（顶层作用域不受影响）
    //    （⚠️ mid 的 `ch_out` 是 **mid 的**端口 ⇒ 经实例端口映射接到顶层信号
    //      ⇒ ⇒ **不在**顶层端口表里）
    REQUIRE(top.find("output [7:0] top_unnamed_output") != std::string::npos);
    REQUIRE(top.find(".top_mid_unnamed_output(top_unnamed_output)") != std::string::npos);
}

TEST_CASE("hierarchical emission: probe matrix is complete and every cell is decided",
          "[hierarchy][emit][matrix]") {
    // ── 探针矩阵（B4 补全 · design.md §「探针矩阵」）──────────────────────
    //   **有上界** ⇒ 「补全」可判定：两个轴各 6 个取值 + 新增 `row2_expr` ⇒ **42 格**。
    //     轴 A（site）：行1 父→子 · 行2 子→父 · 第三轴 · 向上 pass-through ·
    //                   兄弟边 · 冒泡（无跨层边 = 悬空输入）· **row2_expr（父侧带运算）**
    //     轴 B（端点节点类型）：ch_in · ch_out · ch_reg · ch_proxy（bundle 字段）·
    //                   op/mux（运算节点）· ch_mem（含 read/write 端口）
    //   三态：`Ok` 正确处理 · `Reject` 响亮拒绝 · `Na` 结构性无此形态（⇒ 必须写理由）
    //   ⚠️ **第四态 `Broken` 已按 ADR-066 移除**（2026-11-08）：决策 ①/② 落地后
    //      「放行但产物不可编译」不再是合法状态 ⇒ ⇒ 该形态 MUST 产出**可编译**的产物
    //      ⇒ ⇒ ⇒ **`Broken` 的永久替代 = A19 的 lint 集合**（四格产物 MUST 过 lint）
    //      ⇒ ⇒ ⚠️ **MUST NOT** 只删态而不补 lint 覆盖（那会让未来同类缺陷静默记成 `Ok`
    //      —— 本文件**一次 verilator 都不调用**）。
    // ⚠️ 表是**索引**：`Ok` / `Reject` / `Broken` 格的 `evidence` MUST 是本文件里**真实存在**的
    //    tag ⇒ 删掉对应测试会在这里转红（矩阵不会静默缩水）。
    enum class State { Ok, Reject, Na };
    struct Cell {
        const char *site;
        const char *type;
        State state;
        const char *evidence;   // Ok/Reject ⇒ tag（含引号）；Na ⇒ 理由
    };
    const std::vector<Cell> cells = {
        // ── 行 1（父 → 子 · 直接）──
        {"row1", "ch_in", State::Ok, "\"[hierarchy][emit]\""},
        {"row1", "ch_out", State::Reject, "\"[hierarchy][emit][implicit][reject]\""},
        {"row1", "ch_reg", State::Ok, "\"[hierarchy][emit][implicit]\""},
        {"row1", "ch_proxy", State::Ok, "\"[hierarchy][emit][implicit]\""},
        {"row1", "op", State::Reject, "\"[hierarchy][emit][implicit][reject]\""},
        {"row1", "mem", State::Reject, "\"[hierarchy][emit][reject][naming]\""},
        // ── 行 2（子 → 父 · 直接）──
        {"row2", "ch_in", State::Reject, "\"[hierarchy][emit][reject][naming]\""},
        {"row2", "ch_out", State::Ok, "\"[hierarchy][emit]\""},
        {"row2", "ch_reg", State::Ok, "\"[hierarchy][emit][implicit]\""},
        {"row2", "ch_proxy", State::Ok, "\"[hierarchy][emit][matrix]\""},
        {"row2", "op", State::Ok, "\"[hierarchy][emit][matrix]\""},
        {"row2", "mem", State::Reject, "\"[hierarchy][emit][reject][naming]\""},
        // ── 第三轴（父 → 非直接子）──
        {"third_axis", "ch_in", State::Ok, "\"[hierarchy][emit][implicit][third_axis]\""},
        {"third_axis", "ch_out", State::Reject, "\"[hierarchy][emit][matrix]\""},
        {"third_axis", "ch_reg", State::Ok, "\"[hierarchy][emit][implicit][third_axis]\""},
        {"third_axis", "ch_proxy", State::Ok, "\"[hierarchy][emit][matrix]\""},
        {"third_axis", "op", State::Reject, "\"[hierarchy][emit][matrix]\""},
        {"third_axis", "mem", State::Reject, "\"[hierarchy][emit][reject][naming]\""},
        // ── 向上 pass-through（子 → 非直接父）──
        {"upward", "ch_in", State::Reject, "\"[hierarchy][emit][matrix]\""},
        {"upward", "ch_out", State::Ok, "\"[hierarchy][emit][upward]\""},
        {"upward", "ch_reg", State::Ok, "\"[hierarchy][emit][matrix]\""},
        {"upward", "ch_proxy", State::Ok, "\"[hierarchy][emit][matrix]\""},
        {"upward", "op", State::Reject, "\"[hierarchy][emit][matrix]\""},
        {"upward", "mem", State::Reject, "\"[hierarchy][emit][reject][naming]\""},
        // ── 兄弟边（共同祖先内一根中转线）──
        {"sibling", "ch_in", State::Ok, "\"[hierarchy][emit][implicit][sibling]\""},
        {"sibling", "ch_out", State::Ok, "\"[hierarchy][emit][implicit][sibling]\""},
        {"sibling", "ch_reg", State::Reject, "\"[hierarchy][emit][matrix]\""},
        {"sibling", "ch_proxy", State::Reject, "\"[hierarchy][emit][matrix]\""},
        {"sibling", "op", State::Reject, "\"[hierarchy][emit][matrix]\""},
        {"sibling", "mem", State::Reject, "\"[hierarchy][emit][reject][naming]\""},
        // ── 未驱动后代输入（无跨层边）⇒ **MUST 被拒**（ADR-072 D1-f：冒泡已退役）──
        {"undriven", "ch_in", State::Reject, "\"[hierarchy][emit][undriven]\""},
        {"undriven", "ch_out", State::Na,
         "ch_out 不存在「悬空」形态：无人消费时以空连接 .port() 出现（ADR-061 决策②）"},
        {"undriven", "ch_reg", State::Na, "寄存器没有「悬空」形态：next 恒有驱动或保持"},
        {"undriven", "ch_proxy", State::Na,
         "bundle 字段不是端口 ⇒ 不参与未驱动判定（合成端口由跨层边触发）"},
        {"undriven", "op", State::Na, "运算节点是体内逻辑 ⇒ 没有端口身份"},
        {"undriven", "mem", State::Na, "跨模块 mem 更早被拒 ⇒ 到不了该路径"},
        // ── `row2_expr`（父读子端点 **且父侧带运算**）──
        //   ⚠️ **本矩阵是活的现状快照**：它记的是「**今天**发射器怎么判」。
        //   ⚠️ `row2_expr × ch_out` = 台账行 16 的「族 ①/③」（父侧端点不是父 output
        //      端口 ⇒ 拒绝）⇒ ⇒ **行 16 若实施（Q1 裁 B），该格 MUST 从 Reject 改成 Ok**
        //      ⇒ ⇒ 那时的转红是**预期的可见变更**（不是静默语义漂移）。
        {"row2_expr", "ch_out", State::Ok, "\"[hierarchy][emit][parent-side]\""},
        {"row2_expr", "ch_reg", State::Ok, "\"[hierarchy][emit][parent-side]\""},
        {"row2_expr", "ch_proxy", State::Ok, "\"[hierarchy][emit][parent-side]\""},
        {"row2_expr", "op", State::Ok, "\"[hierarchy][emit][parent-side]\""},
        {"row2_expr", "ch_in", State::Na,
         "ch_in 是输入方向：父层不能「读」子成员的输入端口 ⇒ 结构性无此形态"},
        {"row2_expr", "mem", State::Reject, "\"[hierarchy][emit][reject][naming]\""},
    };

    // 规模 MUST 显式（否则「补全」不可判定）
    REQUIRE(cells.size() == 42);
    std::size_t n_ok = 0, n_reject = 0, n_na = 0;
    for (const auto &c : cells) {
        switch (c.state) {
        case State::Ok: ++n_ok; break;
        case State::Reject: ++n_reject; break;
        case State::Na: ++n_na; break;
        }
    }
    INFO("ok=" << n_ok << " reject=" << n_reject << " na=" << n_na);
    REQUIRE(n_ok == 19);
    REQUIRE(n_reject == 17);
    REQUIRE(n_na == 6);

    // 每一格的证据/理由 MUST 成立：Ok/Reject ⇒ tag 真实存在；Na ⇒ 有理由且不是 tag
    const std::string src = read_file(HIER_TEST_SOURCE);
    REQUIRE_FALSE(src.empty());
    for (const auto &c : cells) {
        INFO("cell: " << c.site << " x " << c.type);
        if (c.state == State::Na) {
            REQUIRE(c.evidence[0] != '"');
            REQUIRE(std::string(c.evidence).size() > 10);
        } else {
            REQUIRE(c.evidence[0] == '"');
            REQUIRE(src.find(c.evidence) != std::string::npos);
        }
    }

    // ── 行为断言：证据 = `[matrix]` 的格子（其余格的断言在各自用例里）──────
    // ① 行 2 × proxy ⇒ 子侧合成 output `__x_0` + 体内 assign
    {
        ch::ch_device<MatRow2Proxy> dev;
        const std::string path = kOutDir() + "/matrix_row2_proxy.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        const std::string all = read_file(path);
        const std::string leaf = module_text(all, "mat_leaf");
        REQUIRE(leaf.find("output [7:0] __x_0") != std::string::npos);
        REQUIRE(leaf.find("assign __x_0 = top_leaf_payload;") != std::string::npos);
        REQUIRE(all.find(".__x_0(") != std::string::npos);
    }
    // ② 行 2 × op ⇒ 同上（端点是运算节点 ⇒ 体内 assign 发它的名字）
    {
        ch::ch_device<MatRow2Op> dev;
        const std::string path = kOutDir() + "/matrix_row2_op.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        const std::string all = read_file(path);
        const std::string leaf = module_text(all, "mat_leaf");
        REQUIRE(leaf.find("output [7:0] __x_0") != std::string::npos);
        REQUIRE(leaf.find("assign __x_0 = top_leaf_") != std::string::npos);
        REQUIRE(all.find(".__x_0(") != std::string::npos);
    }
    // ③ 第三轴 × proxy ⇒ 逐级同名 input + 体内 assign 到该 proxy
    {
        ch::ch_device<MatThirdProxy> dev;
        const std::string path = kOutDir() + "/matrix_third_proxy.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        const std::string all = read_file(path);
        const std::string leaf = module_text(all, "mat_leaf");
        REQUIRE(leaf.find("input [7:0] top_unnamed_input") != std::string::npos);
        REQUIRE(leaf.find("assign top_mid_leaf_payload = top_unnamed_input;") !=
                std::string::npos);
    }
    // ④ 第三轴 × ch_out ⇒ 拒绝（第八格的第三轴变体）
    {
        ch::ch_device<MatThirdOut> dev;
        const std::string path = kOutDir() + "/matrix_third_out.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("third-axis leaf is an output port") != std::string::npos);
        REQUIRE_FALSE(file_exists(path));
    }
    // ⑤ 第三轴 × op ⇒ 拒绝（叶端点既非端口也非可重定向节点）
    {
        ch::ch_device<MatThirdOp> dev;
        const std::string path = kOutDir() + "/matrix_third_op.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("neither a port nor a redirectable reg/proxy") !=
                std::string::npos);
        REQUIRE_FALSE(file_exists(path));
    }
    // ⑥ 向上 × reg ⇒ 体内 wire + 驱动重定向（MUST NOT 引用深层信号名）
    {
        ch::ch_device<MatUpReg> dev;
        const std::string path = kOutDir() + "/matrix_up_reg.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        const std::string all = read_file(path);
        const std::string leaf = module_text(all, "mat_leaf");
        const std::string top = module_text(all, "top");
        REQUIRE(leaf.find("output [7:0] __up_0") != std::string::npos);
        REQUIRE(top.find("logic [7:0] __up_0;") != std::string::npos);
        REQUIRE(top.find("top_reg <= __up_0;") != std::string::npos);   // 驱动重定向
        REQUIRE(top.find("top_mid_leaf__reg") == std::string::npos);    // 零深层引用
    }
    // ⑦ 向上 × proxy ⇒ 同上（redirect 到体内 wire，不是 proxy 自己的 src）
    {
        ch::ch_device<MatUpProxy> dev;
        const std::string path = kOutDir() + "/matrix_up_proxy.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        const std::string all = read_file(path);
        const std::string top = module_text(all, "top");
        REQUIRE(top.find("assign top_payload = __up_0;") != std::string::npos);
        REQUIRE(top.find("top_mid_leaf__reg") == std::string::npos);
    }
    // ⑧ 向上 × op ⇒ 拒绝（目标已有自己的 assign ⇒ 双驱动）
    {
        ch::ch_device<MatUpOp> dev;
        const std::string path = kOutDir() + "/matrix_up_op.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("upward pass-through target is neither a plain wire / output "
                             "port nor a redirectable reg/proxy") != std::string::npos);
        REQUIRE_FALSE(file_exists(path));
    }
    // ⑨ 向上 × ch_in ⇒ 拒绝（对 ch_in 赋值非法）
    {
        ch::ch_device<MatUpIn> dev;
        const std::string path = kOutDir() + "/matrix_up_in.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("would drive an input port of the target module") !=
                std::string::npos);
        REQUIRE_FALSE(file_exists(path));
    }
    // ⑩ 兄弟边 × {reg, proxy, op} ⇒ 拒绝（驱动端 MUST 是 ch_out 端口）
    auto sibling_rejects = [&](auto &dev, const std::string &name) {
        const std::string path = kOutDir() + "/" + name;
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO(name << " error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE(r.error.find("sibling edge requires") != std::string::npos);
        REQUIRE_FALSE(file_exists(path));
    };
    {
        ch::ch_device<MatSibRegTop> dev;
        sibling_rejects(dev, "matrix_sib_reg.v");
    }
    {
        ch::ch_device<MatSibProxyTop> dev;
        sibling_rejects(dev, "matrix_sib_proxy.v");
    }
    {
        ch::ch_device<MatSibOpTop> dev;
        sibling_rejects(dev, "matrix_sib_op.v");
    }

    // ── ⑪ `row2_expr`（父读子端点 **且父侧带运算**）────────────────────────
    //   ⚠️ 这一组是「父侧带运算」这一维的**唯一落点** ⇒ ⇒ 它把「族 ①/③ 的边界」
    //   精确刻画出来：**子侧端点是 `ch_out` 端口** ⇒ ⇒ 被拒（父侧端点不是父 output
    //   端口 ⇒ 行 16 的缺口）；**子侧端点是非端口端点**（reg/proxy/op）⇒ ⇒ 放行
    //   ⇒ ⇒ 但产物**坏**（见 ⑫）。
    // ⑬ 粒度**负向对照**：父子**都不**成层 ⇒ ⇒ 默认粒度（`RespectDeclarations`）下
    //     全 inline ⇒ ⇒ 产出**单 module** ⇒ ⇒ 跨层形态**根本不出现**
    //     ⇒ ⇒ 这条把「`row2_expr` 的用例到底在测什么」钉死（否则默认粒度下
    //     「全 inline ⇒ 与扁平逐字节一致」会让这些用例**恒绿** ⇒ 零判别力）。
    {
        ch::ch_device<MatInlineCtl> dev;
        const std::string path = kOutDir() + "/matrix_inline_ctl.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        const std::string all = read_file(path);
        REQUIRE(count_occurrences(all, "module ") == 1);   // ⇒ 单 module
        REQUIRE(all.find("module mat_inline_leaf") == std::string::npos);
    }
}

TEST_CASE("hierarchical emission: three layers", "[hierarchy][emit]") {
    ch::ch_device<T3> dev;
    const std::string path = kOutDir() + "/three_layers.v";

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);
    REQUIRE(r.files.size() == 1);

    const std::string all = read_file(path);
    REQUIRE_FALSE(all.empty());

    // 3 个 module（名字 = <type>_<序号>；根 = top）
    const std::size_t module_count = count_occurrences(all, "module ");
    REQUIRE(module_count == 3);
    REQUIRE_FALSE(module_text(all, "top").empty());
    REQUIRE(all.find("module t3_unit") == std::string::npos);   // 根用 top 这个名字
    REQUIRE(all.find("module m3_unit (") != std::string::npos);
    REQUIRE(all.find("module l3_unit (") != std::string::npos);

    // 2 条实例化语句（父 → 子）
    REQUIRE(all.find("m3_unit mid (") != std::string::npos);
    REQUIRE(all.find("l3_unit leaf (") != std::string::npos);

    // ⭐ RTL 顶层端口表：clock → reset → 无 driver 的 input → 顶层自己的 ch_out
    //    ⚠️ **成层**设计下顶层端口是扁平端口的**子集**（边界情形 #7：子输出无人消费
    //    ⇒ 它留在**子 module** 的端口上，不上 RTL 顶）⇒ ⇒ 「等于扁平」只在**全 inline** 时成立
    const std::string top_mod = module_text(all, "top");
    REQUIRE(top_mod.find("input default_clock") != std::string::npos);
    REQUIRE(top_mod.find("input default_reset") != std::string::npos);
    REQUIRE(top_mod.find("top_unnamed_input") != std::string::npos);
    REQUIRE(top_mod.find("top_unnamed_output") != std::string::npos);
    // 子模块的输出 MUST NOT 出现在顶层端口里（它是子 module 的 output）
    REQUIRE(top_mod.find("top_mid_leaf_unnamed_output") == std::string::npos);

    // ⭐ 非根 module 的端口 ⊇ 自身 ch_in ∪ ch_out
    const std::string mid_mod = module_text(all, "m3_unit");
    REQUIRE(mid_mod.find("input ") != std::string::npos);
    REQUIRE(mid_mod.find("output ") != std::string::npos);

    // ⭐ 零跨 module assign：父层只用**实例端口映射**（`.port(net)`）
    REQUIRE(top_mod.find(".top_mid_unnamed_input(top_unnamed_input)") != std::string::npos);
    // ⚠️ 「**不造网**」（子 output 直接接父 output 端口）在此处是**合法形态**
    //    （Verilog 的隐式连续赋值 ⇒ 逐拍等价实测全等）⇒ ⇒ capability
    //    `rtl-hierarchical-output` 的「父层消费子输出 MUST 有连接网」Scenario 将按
    //    **Q2** 收窄为「消费点**不是**父 output 端口时才 MUST 造网」
    //    ⇒ ⇒ 本断言**钉住该形态**（⇒ 收窄后它是契约目标，不是缺陷）。
    REQUIRE(top_mod.find(".top_mid_unnamed_output(top_unnamed_output)") != std::string::npos);
    // ⚠️ 子 module 的信号名 MUST NOT 出现在父 module 的 body 里（= 未声明信号）
    REQUIRE(top_mod.find("top_mid_unnamed_input =") == std::string::npos);
    REQUIRE(top_mod.find("top_mid_unnamed_output =") == std::string::npos);

    // ⭐ 确定性：再生成一次 ⇒ 逐字节相同
    auto r2 = ch::toVerilogHierarchical(kOutDir() + "/three_layers_2.v",
                                        dev.instance());
    REQUIRE(r2.ok);
    REQUIRE(read_file(kOutDir() + "/three_layers_2.v") == all);
}

// ═════════════════════════════════════════════════════════════════════════
// clock / reset **分开判**：纯 RAM 写的子 module 只有 clock
// ═════════════════════════════════════════════════════════════════════════
TEST_CASE("hierarchical emission: ram-only module gets clock but no reset",
          "[hierarchy][emit][clock]") {
    ch::ch_device<RamTop> dev;
    const std::string path = kOutDir() + "/ram_write.v";

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);

    const std::string all = read_file(path);
    const std::string wr = module_text(all, "ram_writer");
    REQUIRE_FALSE(wr.empty());

    // clock：mem 写端口的 `always_ff` 用到它 ⇒ MUST 是端口
    REQUIRE(wr.find("input default_clock") != std::string::npos);
    // reset：mem 写端口的 `always_ff` **没有** reset 分支 ⇒ MUST NOT 是端口
    REQUIRE(wr.find("input default_reset") == std::string::npos);
    // 根 module 无条件带 clock + reset
    const std::string top = module_text(all, "top");
    REQUIRE(top.find("input default_clock") != std::string::npos);
    REQUIRE(top.find("input default_reset") != std::string::npos);
}

// ═════════════════════════════════════════════════════════════════════════
// 错误模型：校验失败 ⇒ `ok == false` + **不留下任何新文件**
// ═════════════════════════════════════════════════════════════════════════
TEST_CASE("hierarchical emission: validation failure leaves no file",
          "[hierarchy][emit][error]") {
    const std::string path = kOutDir() + "/should_not_exist.v";
    std::remove(path.c_str());
    REQUIRE_FALSE(file_exists(path));

    ch::core::context ctx("stray_ctx");
    std::unique_ptr<Lonely> top;
    std::unique_ptr<Stray> stray;
    {
        ch::core::ctx_swap swap(&ctx);
        ch::Component::ConstructionFrame frame;
        top = std::make_unique<Lonely>(nullptr, "top");
        stray = std::make_unique<Stray>(nullptr, "top.stray");
    }
    top->build(&ctx);
    stray->build(&ctx);   // ⚠️ 从不 add_child

    auto r = ch::toVerilogHierarchical(path, *top);
    REQUIRE_FALSE(r.ok);
    REQUIRE_FALSE(r.error.empty());
    INFO("error: " << r.error);
    REQUIRE(r.error.find("NOT registered") != std::string::npos);

    // 校验先于 I/O ⇒ 没有留下任何文件（连 .tmp 都没有）
    REQUIRE_FALSE(file_exists(path));
    REQUIRE_FALSE(file_exists(path + ".tmp"));
}

// ═════════════════════════════════════════════════════════════════════════
// 全 inline ⇒ 单 module，且与扁平产物**逐字节相同**（ADR-061 决策② 的「零变化」面）
// ═════════════════════════════════════════════════════════════════════════
TEST_CASE("hierarchical emission: all-inline design equals the flat output",
          "[hierarchy][emit][inline]") {
    ch::ch_device<IInline> dev;
    const std::string path = kOutDir() + "/all_inline.v";

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);

    const std::string hier = read_file(path);
    // 只有 1 个 module
    REQUIRE(count_occurrences(hier, "module ") == 1);
    // 没有任何实例化语句
    REQUIRE(hier.find("_unit ") == std::string::npos);

    std::ostringstream flat;
    // ⚠️ **ADR-072 D1**：「扁平产物」= **产品（带根）**入口 —— ctx-only 入口是
    //    非产品**遗留**路径（它仍把后代 `ch_out` 当顶层端口 ⇒ 与层次化侧不同）。
    ch::verilogwriter w(dev.instance());
    w.print(flat);
    // ⚠️ 层次化文件多了「module 归属注释」前缀 ⇒ 去掉后再逐字节比
    const auto at = hier.find("/* verilator lint_off WIDTHEXPAND */");
    REQUIRE(at != std::string::npos);
    REQUIRE(hier.substr(at) == flat.str());
}

// ═════════════════════════════════════════════════════════════════════════
// G1（ADR-060 v1.12 §2.3）：同类型多实例的序号按**实例路径的字典序**
// ═════════════════════════════════════════════════════════════════════════
TEST_CASE("hierarchical emission: same-type multi-instance numbering follows instance path order",
          "[hierarchy][emit][naming][g1]") {
    // ⚠️ 编号约定（既有 · 与 G1 正交）：组内**首份**用 `<type>`、其后 `<type>_<k>`
    //    （见 `src/hierarchy_verilog.cpp` 的 `numbered_name`）
    const std::string path_ab = kOutDir() + "/seq_ab.v";
    const std::string path_ba = kOutDir() + "/seq_ba.v";

    ch::ch_device<SeqTopAB> ab;
    auto r_ab = ch::toVerilogHierarchical(path_ab, ab.instance());
    INFO("error (a→b): " << r_ab.error);
    REQUIRE(r_ab.ok);

    ch::ch_device<SeqTopBA> ba;
    auto r_ba = ch::toVerilogHierarchical(path_ba, ba.instance());
    INFO("error (b→a): " << r_ba.error);
    REQUIRE(r_ba.ok);

    const std::string all_ab = read_file(path_ab);
    const std::string all_ba = read_file(path_ba);

    // ① 两个同类型实例**各发一份** module（2 个 leaf + root）
    REQUIRE(count_occurrences(all_ab, "module ") == 3);
    REQUIRE_FALSE(module_text(all_ab, "seq_leaf").empty());
    REQUIRE_FALSE(module_text(all_ab, "seq_leaf_1").empty());

    // ② 名字 ↔ 实例的绑定按**实例路径**：`top.a` ⇒ `seq_leaf` · `top.b` ⇒ `seq_leaf_1`
    const std::string top_ab = module_text(all_ab, "top");
    REQUIRE(top_ab.find("seq_leaf a (") != std::string::npos);
    REQUIRE(top_ab.find("seq_leaf_1 b (") != std::string::npos);

    // ③ ⭐ **交换组件创建顺序 MUST NOT 改变这两个名字**
    //    （⚠️ 判据要害：按「analysis.modules 的遍历序 = 创建顺序」编号的实现
    //      ⇒ ⇒ B 版会把 `seq_leaf` 给 b ⇒ ⇒ 这两条转红）
    const std::string top_ba = module_text(all_ba, "top");
    REQUIRE(top_ba.find("seq_leaf a (") != std::string::npos);
    REQUIRE(top_ba.find("seq_leaf_1 b (") != std::string::npos);
    REQUIRE(top_ba.find("seq_leaf b (") == std::string::npos);

    // ④ 两份产物的**实例化语句**（module 名 ↔ 实例名）逐字相同 ⇒ ⇒ 名字只由**路径**决定
    auto inst_line = [](const std::string &all, const std::string &inst) {
        const auto at = all.find(inst);
        if (at == std::string::npos) {
            return std::string("<missing>");
        }
        const auto nl = all.rfind('\n', at);
        const std::size_t from = (nl == std::string::npos) ? 0 : nl + 1;
        const auto end = all.find('\n', at);
        return all.substr(from, end - from);
    };
    REQUIRE(inst_line(all_ab, " a (") == inst_line(all_ba, " a ("));
    REQUIRE(inst_line(all_ab, " b (") == inst_line(all_ba, " b ("));
}

TEST_CASE("hierarchical emission: same-base different-type modules are rejected before numbering",
          "[hierarchy][emit][naming][g1][error]") {
    // ⚠️ 两个**不同类型**的层名分别是 `dash-leaf` / `dash_leaf` ⇒ ⇒ sanitize 后**同 base**
    //    ⇒ ⇒ 现状（只查**生成后**重名）会静默编成 `dash_leaf` / `dash_leaf_1`
    //    ⇒ ⇒ 本判据要求**编号前**判身份 ⇒ ⇒ 响亮拒绝并点名两端
    ch::ch_device<CollideTop> dev;
    const std::string path = kOutDir() + "/collide.v";
    std::remove(path.c_str());

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.find("dash_leaf") != std::string::npos);
    // 诊断 MUST 点名**两个** module key（否则用户无法定位是哪两个实例）
    REQUIRE(r.error.find("top.a") != std::string::npos);
    REQUIRE(r.error.find("top.b") != std::string::npos);
    // 校验先于 I/O ⇒ 不留文件
    REQUIRE_FALSE(file_exists(path));
    REQUIRE_FALSE(file_exists(path + ".tmp"));
}

// ─────────────────────────────────────────────────────────────────────────
// T3-⑤ · B1：**信号映射表**（ADR-058 §2.2 的四元组）
//   「node_id → 设计级信号名 → 扁平位置 → 层次化位置集合」
//
// ⚠️ 本组的三条判据：
//   ① 表 MUST 覆盖**顶层可观测**的每个信号，且每个位置在产物里**真的存在**；
//   ② 两次 emit（**同一 ctx**）⇒ 表**逐项相同**（顺序也相同）；
//   ③ **负向对照**：破坏表 ⇒ 内置检查器 MUST 转红（否则判据空转）。
// ─────────────────────────────────────────────────────────────────────────

namespace {

/// 根 module 的端口名（= 扁平产物的顶层端口表 · 权威视图 = `port_provenance`）
std::vector<std::string> top_ports_of(const ch::HierarchyEmitResult &r,
                                       const std::string &root_module) {
    std::vector<std::string> ports;
    for (const auto &p : r.port_provenance) {
        if (p.module == root_module) {
            ports.push_back(p.port);
        }
    }
    return ports;
}

}   // namespace

TEST_CASE("hierarchical emission: signal map locates every observable signal",
          "[hierarchy][emit][map]") {
    ch::ch_device<T3> dev;
    const std::string path = kOutDir() + "/map_l3.v";
    std::remove(path.c_str());

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);
    REQUIRE_FALSE(r.signal_map.empty());

    const std::string all = read_file(path);
    REQUIRE_FALSE(all.empty());

    // ⚠️ ctx 级命名表（**与发射器同一份实现** ⇒ 名字可逐字核对）
    const auto name_table = ch::build_verilog_name_table(dev.context()->get_eval_list());
    std::map<std::uint32_t, const ch::core::lnodeimpl *> node_by_id;
    for (const auto &kv : name_table) {
        node_by_id[kv.first->id()] = kv.first;
    }

    const auto top_ports = top_ports_of(r, "top");
    REQUIRE_FALSE(top_ports.empty());

    std::set<std::uint32_t> seen_ids;
    bool saw_moved_out_of_top = false;
    for (const auto &e : r.signal_map) {
        INFO("signal: " << e.signal << " (id " << e.node_id << ")");
        // ① `node_id` 可反查 ⇒ 且「设计级信号名」与命名表**逐字相同**
        const auto it = node_by_id.find(e.node_id);
        REQUIRE(it != node_by_id.end());
        REQUIRE(e.signal == name_table.at(it->second));
        REQUIRE(seen_ids.insert(e.node_id).second);
        // ② 扁平位置：module = 扁平产物的真名，名字 = 设计级信号名
        REQUIRE(e.flat.module == "top");
        REQUIRE(e.flat.name == e.signal);
        // ③ 「扁平侧是顶层端口」⇔「层次化顶层可见」
        REQUIRE(e.flat.is_port == !e.hier_top_port_name.empty());
        if (!e.hier_top_port_name.empty()) {
            REQUIRE(std::find(top_ports.begin(), top_ports.end(), e.hier_top_port_name) !=
                    top_ports.end());
        } else {
            // ⚠️ 被移出顶层的那批 `ch_out` ⇒ 顶层**观测不到**（ADR-058 §4 风险 6）
            saw_moved_out_of_top = true;
        }
        // ④ 层次化位置非空，且每个位置在**产物里真的存在**
        REQUIRE_FALSE(e.hier.empty());
        for (const auto &loc : e.hier) {
            INFO("location: " << loc.module << "." << loc.name);
            const std::string mod = module_text(all, loc.module);
            REQUIRE_FALSE(mod.empty());
            REQUIRE(mod.find(loc.name) != std::string::npos);
        }
    }

    // ⑤ **顶层端口全覆盖**：顶层可观测的信号一个都不能漏
    for (const auto &p : top_ports) {
        INFO("top port: " << p);
        bool covered = false;
        for (const auto &e : r.signal_map) {
            if (e.hier_top_port_name == p) {
                covered = true;
                break;
            }
        }
        REQUIRE(covered);
    }
    // ⚠️ 本 DUT MUST 真的出现「被移出顶层」的信号 ⇒ 否则「空顶层端口名」这条分支
    //    在本用例里是**不可达**的（⇒ 判据空转）
    REQUIRE(saw_moved_out_of_top);
}

TEST_CASE("hierarchical emission: signal map is deterministic within one ctx",
          "[hierarchy][emit][map]") {
    ch::ch_device<T3> dev;
    const std::string p1 = kOutDir() + "/map_det_1.v";
    const std::string p2 = kOutDir() + "/map_det_2.v";
    std::remove(p1.c_str());
    std::remove(p2.c_str());

    auto r1 = ch::toVerilogHierarchical(p1, dev.instance());
    auto r2 = ch::toVerilogHierarchical(p2, dev.instance());
    INFO("error: " << r1.error << " / " << r2.error);
    REQUIRE(r1.ok);
    REQUIRE(r2.ok);

    // ⚠️ **逐项**比对（不是「集合相等」⇒ 顺序漂移也会被抓）
    REQUIRE(r1.signal_map.size() == r2.signal_map.size());
    for (std::size_t i = 0; i < r1.signal_map.size(); ++i) {
        const auto &a = r1.signal_map[i];
        const auto &b = r2.signal_map[i];
        INFO("entry " << i << ": " << a.signal);
        REQUIRE(a.node_id == b.node_id);
        REQUIRE(a.signal == b.signal);
        REQUIRE(a.flat.module == b.flat.module);
        REQUIRE(a.flat.name == b.flat.name);
        REQUIRE(a.flat.is_port == b.flat.is_port);
        REQUIRE(a.hier_top_port_name == b.hier_top_port_name);
        REQUIRE(a.hier.size() == b.hier.size());
        for (std::size_t k = 0; k < a.hier.size(); ++k) {
            REQUIRE(a.hier[k].module == b.hier[k].module);
            REQUIRE(a.hier[k].name == b.hier[k].name);
            REQUIRE(a.hier[k].is_port == b.hier[k].is_port);
        }
    }
}

TEST_CASE("hierarchical emission: signal map check rejects broken tables",
          "[hierarchy][emit][map][negative]") {
    ch::ch_device<T3> dev;
    const std::string path = kOutDir() + "/map_neg.v";
    std::remove(path.c_str());

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);
    const auto top_ports = top_ports_of(r, "top");
    REQUIRE_FALSE(top_ports.empty());

    // 正向：真实表 MUST 通过（否则下面的负向对照毫无意义）
    REQUIRE(ch::detail::check_signal_map(r.signal_map, top_ports, "top").empty());

    // 负向 ①：**删掉一个顶层端口的条目** ⇒ MUST 被抓到
    //        （这正是「映射表缺一项 ⇒ 转红」这条判据的可执行形态）
    {
        auto broken = r.signal_map;
        bool removed = false;
        for (std::size_t i = 0; i < broken.size(); ++i) {
            if (broken[i].hier_top_port_name == top_ports.front()) {
                broken.erase(broken.begin() + static_cast<std::ptrdiff_t>(i));
                removed = true;
                break;
            }
        }
        REQUIRE(removed);
        REQUIRE_FALSE(ch::detail::check_signal_map(broken, top_ports, "top").empty());
    }
    // 负向 ②：把一个顶层端口的 `hier_top_port_name` 清空 ⇒ MUST 被抓到
    {
        auto broken = r.signal_map;
        bool hit = false;
        for (auto &e : broken) {
            if (e.hier_top_port_name == top_ports.front()) {
                e.hier_top_port_name.clear();
                hit = true;
                break;
            }
        }
        REQUIRE(hit);
        REQUIRE_FALSE(ch::detail::check_signal_map(broken, top_ports, "top").empty());
    }
    // 负向 ③：给一个**非顶层端口**的条目编一个顶层端口名 ⇒ MUST 被抓到
    {
        auto broken = r.signal_map;
        bool hit = false;
        for (auto &e : broken) {
            if (e.hier_top_port_name.empty()) {
                e.hier_top_port_name = "not_a_real_port";
                hit = true;
                break;
            }
        }
        REQUIRE(hit);
        REQUIRE_FALSE(ch::detail::check_signal_map(broken, top_ports, "top").empty());
    }
    // 负向 ④：重复 `node_id` ⇒ MUST 被抓到
    {
        auto broken = r.signal_map;
        REQUIRE(broken.size() >= 2);
        broken[1].node_id = broken[0].node_id;
        REQUIRE_FALSE(ch::detail::check_signal_map(broken, top_ports, "top").empty());
    }
    // 负向 ⑤：清空某个条目的层次化位置 ⇒ MUST 被抓到
    {
        auto broken = r.signal_map;
        broken[0].hier.clear();
        REQUIRE_FALSE(ch::detail::check_signal_map(broken, top_ports, "top").empty());
    }
    // 负向 ⑥：**声称在顶层却查不到那个位置** ⇒ MUST 被抓到
    //        （这正是实现侧变异「漏记某个顶层端口的位置」被抓到的那条判据）
    {
        auto broken = r.signal_map;
        bool hit = false;
        for (auto &e : broken) {
            if (e.hier_top_port_name.empty()) {
                continue;
            }
            for (auto it = e.hier.begin(); it != e.hier.end(); ++it) {
                if (it->module == "top" && it->name == e.hier_top_port_name && it->is_port) {
                    e.hier.erase(it);
                    hit = true;
                    break;
                }
            }
            if (hit) {
                break;
            }
        }
        REQUIRE(hit);
        REQUIRE_FALSE(ch::detail::check_signal_map(broken, top_ports, "top").empty());
    }
    // 负向 ⑦：**实际在顶层却把顶层端口名写成空** ⇒ MUST 被抓到
    //        （区分「合法空」与「意外空」）
    {
        auto broken = r.signal_map;
        bool hit = false;
        for (auto &e : broken) {
            if (!e.hier_top_port_name.empty()) {
                continue;
            }
            e.hier.push_back(ch::SignalLocation{"top", "some_top_port", true});
            hit = true;
            break;
        }
        REQUIRE(hit);
        REQUIRE_FALSE(ch::detail::check_signal_map(broken, top_ports, "top").empty());
    }
}

// ─────────────────────────────────────────────────────────────────────────
// T3-⑤ · B2：**顶层端口集合**的两条精确判据（ADR-058 §2.2 ②③）
//
//   ② 输入端口集合 MUST **相等**（名字 + 宽度逐项配对 · 双向）
//   ③ 输出端口集合 MUST **等于**「扁平输出集 − 被移出顶层的那批」
//
// ⚠️ **为什么期望集必须手推**：`moved_out` 若从层次化产物反推 ⇒ 变成
//    「实际集 − 实际集」的**循环定义** ⇒ 恒真 ⇒ 「不减法」这类缺陷抓不住。
// ⚠️ **扁平侧取自扁平发射器自己的视图**（`make_flat_module_view`）⇒ 与层次化侧
//    是**不同代码路径** ⇒ ⇒ 「归属 / 层判定」类缺陷对它**盲**（= 有判别力）。
// ─────────────────────────────────────────────────────────────────────────

namespace {

/// 扁平产物的顶层端口表（**扁平发射器自己的视图**）。
/// ⚠️ 扁平侧**全部** `ch_out` 都是顶层端口（全部 inline ⇒ 没有成层子树）
///    ⇒ ⇒ 这正是 ADR-058 §2.2 ③ 里「扁平输出集」的含义。
std::vector<ch::detail::PortSetEntry> flat_top_ports(ch::core::context *ctx) {
    const auto view = ch::make_flat_module_view(ctx);
    std::vector<ch::detail::PortSetEntry> out;
    for (auto *n : view.ports) {
        const auto nit = view.names.find(n);
        if (nit == view.names.end()) {
            continue;
        }
        const auto ty = n->type();
        ch::detail::PortSetEntry e;
        e.name = nit->second;
        e.is_input = ty == ch::core::lnodetype::type_input ||
                     ty == ch::core::lnodetype::type_clock ||
                     ty == ch::core::lnodetype::type_reset;
        e.width = n->size();
        out.push_back(e);
    }
    return out;
}

/// 层次化**顶层** module 的端口表（来自 emitter 的 `port_provenance`）。
std::vector<ch::detail::PortSetEntry> hier_top_ports(const ch::HierarchyEmitResult &r,
                                                      const std::string &root_module) {
    std::vector<ch::detail::PortSetEntry> out;
    for (const auto &p : r.port_provenance) {
        if (p.module != root_module) {
            continue;
        }
        out.push_back(ch::detail::PortSetEntry{p.port, p.is_input, p.width});
    }
    return out;
}

/// 按名字取一条（找不到 ⇒ 返回 nullptr）
const ch::detail::PortSetEntry *find_port(const std::vector<ch::detail::PortSetEntry> &v,
                                          const std::string &name) {
    for (const auto &e : v) {
        if (e.name == name) {
            return &e;
        }
    }
    return nullptr;
}

}   // namespace

TEST_CASE("hierarchical emission: top-level port sets equal the flat ones exactly",
          "[hierarchy][emit][portset]") {
    ch::ch_device<T3> dev;
    const std::string path = kOutDir() + "/portset_l3.v";
    std::remove(path.c_str());

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);

    const auto flat = flat_top_ports(dev.context());
    const auto hier = hier_top_ports(r, "top");
    REQUIRE_FALSE(flat.empty());
    REQUIRE_FALSE(hier.empty());

    // ⚠️ **手推**的「被移出顶层」期望集（T3 = 三层：T3 → M3 → L3，全部成层）
    //    · `T3.dout`  归**根**自己        ⇒ ⇒ 留在顶层
    //    · `M3.dout`  最近成层祖先 ≠ 根 ⇒ ⇒ **移出**顶层（降级为 m3_unit 的 output 端口）
    //    · `L3.dout`  最近成层祖先 ≠ 根 ⇒ ⇒ **移出**顶层（降级为 l3_unit 的 output 端口）
    //    ⚠️ 名字 = ctx 级全局名（`sanitize` 后）⇒ 与产物逐字相同
    const std::vector<ch::detail::PortSetEntry> moved_out = {
        ch::detail::PortSetEntry{"top_mid_unnamed_output", false, 8},
        ch::detail::PortSetEntry{"top_mid_leaf_unnamed_output", false, 8},
    };

    // 判据 ②：输入端口集合**相等**（双向）
    REQUIRE(ch::detail::check_input_port_sets(flat, hier).empty());

    // 判据 ③：输出端口集合 == 精确期望集（双向）
    REQUIRE(ch::detail::check_output_port_set(flat, hier, moved_out).empty());

    // ⚠️ 期望集必须是「减过」的 ⇒ 否则「不减法」的缺陷会蒙混过关
    //    （这里显式断言期望集确实比扁平输出集少两个）
    std::size_t flat_outputs = 0;
    for (const auto &e : flat) {
        if (!e.is_input) {
            ++flat_outputs;
        }
    }
    REQUIRE(flat_outputs == 3);   // T3.dout + M3.dout + L3.dout
    std::size_t hier_outputs = 0;
    for (const auto &e : hier) {
        if (!e.is_input) {
            ++hier_outputs;
        }
    }
    REQUIRE(hier_outputs == 1);   // 只剩 T3.dout
}

TEST_CASE("hierarchical emission: port set checks reject a broken port table",
          "[hierarchy][emit][portset][negative]") {
    ch::ch_device<T3> dev;
    const std::string path = kOutDir() + "/portset_neg.v";
    std::remove(path.c_str());

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);

    const auto flat = flat_top_ports(dev.context());
    const auto hier = hier_top_ports(r, "top");
    const std::vector<ch::detail::PortSetEntry> moved_out = {
        ch::detail::PortSetEntry{"top_mid_unnamed_output", false, 8},
        ch::detail::PortSetEntry{"top_mid_leaf_unnamed_output", false, 8},
    };
    // 正向：真实端口表 MUST 通过（否则下面的负向对照毫无意义）
    REQUIRE(ch::detail::check_input_port_sets(flat, hier).empty());
    REQUIRE(ch::detail::check_output_port_set(flat, hier, moved_out).empty());

    // 负向 ①：**漏发一个输入端口** ⇒ MUST 被抓到（`⊆` 方向的老陷阱）
    {
        auto broken = hier;
        for (std::size_t i = 0; i < broken.size(); ++i) {
            if (broken[i].is_input && broken[i].name != "default_clock" &&
                broken[i].name != "default_reset") {
                broken.erase(broken.begin() + static_cast<std::ptrdiff_t>(i));
                break;
            }
        }
        REQUIRE(broken.size() < hier.size());
        REQUIRE_FALSE(ch::detail::check_input_port_sets(flat, broken).empty());
    }
    // 负向 ②：**不减法**（把被移出顶层的那批输出留在顶层）⇒ MUST 被抓到
    {
        auto broken = hier;
        broken.push_back(ch::detail::PortSetEntry{"top_mid_unnamed_output", false, 8});
        REQUIRE_FALSE(ch::detail::check_output_port_set(flat, broken, moved_out).empty());
    }
    // 负向 ③：**漏减期望集**（`moved_out` 少给一个）⇒ 期望集变大 ⇒ 正确实现必红
    //        （这正是 ADR-058 §2.2 ③ 的「漏减 ⇒ 正确实现必红」）
    {
        std::vector<ch::detail::PortSetEntry> partial = {
            ch::detail::PortSetEntry{"top_mid_unnamed_output", false, 8},
        };
        REQUIRE_FALSE(ch::detail::check_output_port_set(flat, hier, partial).empty());
    }
    // 负向 ④：**对调两个端口的名字** ⇒ MUST 被抓到（MUST NOT 只比集合交集）
    {
        auto broken = hier;
        const auto *a = find_port(broken, "top_unnamed_input");
        const auto *b = find_port(broken, "top_unnamed_output");
        REQUIRE(a != nullptr);
        REQUIRE(b != nullptr);
        const std::string a_name = a->name;
        const std::string b_name = b->name;
        for (auto &e : broken) {
            if (e.name == a_name) {
                e.name = b_name;
            } else if (e.name == b_name) {
                e.name = a_name;
            }
        }
        REQUIRE_FALSE(ch::detail::check_input_port_sets(flat, broken).empty());
    }
    // 负向 ⑤：**宽度对不上** ⇒ MUST 被抓到
    {
        auto broken = hier;
        for (auto &e : broken) {
            if (e.name == "top_unnamed_input") {
                e.width = 16;
                break;
            }
        }
        REQUIRE_FALSE(ch::detail::check_input_port_sets(flat, broken).empty());
    }
}

// ─────────────────────────────────────────────────────────────────────────
// T3-⑤ · B3：**显式端口集合**（ADR-058 §2.3 E1）
//
//   后端消费「外部生成的层次化 Verilog」时，端口集合 MUST 由 **emitter 产物派生**
//   （`ch::backend_port_set`）⇒ ⇒ 调用方**无从手写**（E1 的「单一真相源」）。
//   ⚠️ 缺 clock/reset ⇒ 寄存器永不更新 ⇒ 「逐拍全等」会**恒绿**（最危险的假绿）
//      ⇒ ⇒ 本判据把「⊇ {clock, reset}」钉成**恰一个**。
// ─────────────────────────────────────────────────────────────────────────
TEST_CASE("hierarchical emission: backend port set is derived from the emitter product",
          "[hierarchy][emit][portset]") {
    ch::ch_device<T3> dev;
    const std::string path = kOutDir() + "/b3_portset.v";
    std::remove(path.c_str());

    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);

    const auto ports = ch::backend_port_set(r, "top");
    REQUIRE_FALSE(ports.empty());

    // ① ⊇ {clock, reset} ⇒ **恰一个**（分不开 ⇒ 后端无法做 2-step toggle / pulse_reset）
    int clocks = 0;
    int resets = 0;
    for (const auto &p : ports) {
        if (p.is_clock) {
            ++clocks;
        }
        if (p.is_reset) {
            ++resets;
        }
        if (p.is_clock || p.is_reset) {
            // 时序基础设施位宽恒 1（`node->size()` 对它们不可靠 —— AGENTS.md）
            REQUIRE(p.bitwidth == 1);
        }
    }
    REQUIRE(clocks == 1);
    REQUIRE(resets == 1);

    // ② 覆盖根 module 的**全部**顶层端口（名字 / 方向 / 宽度）
    const auto top = hier_top_ports(r, "top");
    REQUIRE(ports.size() == top.size());
    for (const auto &t : top) {
        bool found = false;
        for (const auto &p : ports) {
            if (p.port_name != t.name) {
                continue;
            }
            REQUIRE(p.is_input == t.is_input);
            const bool infra = (t.name == "default_clock" || t.name == "default_reset");
            if (!infra) {
                REQUIRE(p.bitwidth == t.width);
            }
            found = true;
            break;
        }
        INFO("top port: " << t.name);
        REQUIRE(found);
    }

    // ③ `node_id` 可反查 ⇒ 且与端口名**逐字**相同（同改名 ⇒ 后端会写到错的槽位）
    const auto name_table = ch::build_verilog_name_table(dev.context()->get_eval_list());
    std::map<std::uint32_t, std::string> name_by_id;
    for (const auto &kv : name_table) {
        name_by_id[kv.first->id()] = kv.second;
    }
    for (const auto &p : ports) {
        INFO("port: " << p.port_name << " (id " << p.node_id << ")");
        REQUIRE(name_by_id.count(p.node_id) == 1);
        REQUIRE(name_by_id[p.node_id] == p.port_name);
    }

    // ④ **负向对照**：把某个顶层端口从映射表里抹掉 ⇒ 派生的集合 MUST 少一个
    //    （⇒ 「集合由产物派生」不是装饰：表缺项时集合**跟着缺**）
    {
        auto broken = r;
        for (auto &e : broken.signal_map) {
            if (!e.hier_top_port_name.empty()) {
                e.hier_top_port_name.clear();
                break;
            }
        }
        const auto fewer = ch::backend_port_set(broken, "top");
        REQUIRE(fewer.size() == ports.size() - 1);
    }
}

// ── ★ ADR-066 决策 ⑤（单连接 + ①×④ 重叠）· 排除项 · 1-bit · 直通不造网 ────────
// ①×④ 重叠：同一子 `ch_out` **既**直通父 `output` 端口、**又**参与父侧运算
//    ⇒ ⇒ MUST 扇出**同一根**父侧网（决策 ⑤）⇒ ⇒ 产物 MUST NOT 出现
//    `Duplicate pin connection`。
class OverlapLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ov_leaf");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    OverlapLeaf(ch::Component *p = nullptr, const std::string &n = "leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class OverlapTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ov_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout; ch_out<ch_uint<8>> dout2;)
    ch::ch_module<OverlapLeaf> leaf{"leaf"};
    OverlapTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= leaf.io().dout;                        // ★ 直通（①）
        io().dout2 <<= select(leaf.io().dout > ch_uint<8>(3_d),   // ★ 运算（④）
                              leaf.io().dout, ch_uint<8>(0_d));
    }
};

// **纯直通**：父层只把子 `ch_out` 直通到自己的 `output` 端口（无父侧运算）
class PassThroughTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("pass_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<OverlapLeaf> leaf{"leaf"};
    PassThroughTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= leaf.io().dout;          // ★ 纯直通（决策 ③ ⇒ 不造网）
    }
};

// 1-bit 形态（决策 ① 的宽度面 ⇒ `logic` 声明形态）
class OneBitLeaf : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ob_leaf");
    __io(ch_in<ch_uint<1>> din; ch_out<ch_uint<1>> dout;)
    OneBitLeaf(ch::Component *p = nullptr, const std::string &n = "leaf")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override { io().dout <<= io().din; }
};

class OneBitTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("ob_top");
    __io(ch_in<ch_uint<1>> din; ch_out<ch_uint<1>> dout;)
    ch::ch_module<OneBitLeaf> leaf{"leaf"};
    OneBitTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().dout <<= select(leaf.io().dout > ch_uint<1>(0_d), leaf.io().dout,
                             ch_uint<1>(0_d));
    }
};

// 决策 ① **排除项**：子输出驱动**父 module 的 `input` 端口** ⇒ ⇒ 物理不可行
class ExclTop : public ch::Component {
public:
    CH_HIERARCHY_LAYER("excl_top");
    __io(ch_in<ch_uint<8>> din; ch_out<ch_uint<8>> dout;)
    ch::ch_module<OverlapLeaf> leaf{"leaf"};
    ExclTop(ch::Component *p = nullptr, const std::string &n = "top")
        : ch::Component(p, n) {}
    void create_ports() override { new (io_storage_) io_type; }
    void describe() override {
        leaf.io().din <<= io().din;
        io().din <<= leaf.io().dout;      // ★ 子输出驱动父 `input` 端口 ⇒ 排除项
    }
};

TEST_CASE("hierarchical emission: parent-side landing boundaries (ADR-066)",
          "[hierarchy][emit][parent-side]") {
    // ── ★ `row2_expr` 四格的**行为断言**（矩阵 cells 的 evidence 指向本用例）──
    // ⑪-a `row2_expr × ch_out` ⇒ 拒绝（★ 族 ①/③：台账行 16 的对象）
    {
        ch::ch_device<MatRow2ExprOut> dev;
        const std::string path = kOutDir() + "/matrix_row2_expr_out.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        // ★ ADR-066 决策 ①：该形态 MUST 成功（父侧合成一根网 + 操作数重定向）
        REQUIRE(r.ok);
        REQUIRE(file_exists(path));
        const std::string all = read_file(path);
        const std::string parent = module_text(all, "top");
        REQUIRE_FALSE(parent.empty());
        // 父 module 作用域内 MUST 声明该网（网名 = 驱动端点 ctx 全局名）
        REQUIRE(parent.find("logic [7:0] top_leaf_unnamed_output;") != std::string::npos);
        REQUIRE(parent.find(".top_leaf_unnamed_output(top_leaf_unnamed_output)") !=
                std::string::npos);
    }
    // ⑫ `row2_expr × {ch_reg, ch_proxy, op}` ⇒ **Ok**（ADR-066 决策 ② 落地后）
    //   ⚠️ 正确期望（metis N6）：落点网名 = **端点的 ctx 全局名** ⇒ ⇒ 父 body **构造性地**
    //   含该名字 ⇒ ⇒ **MUST NOT** 断言「产物不含子内部信号名」（那会对**正确实现假红**）。
    //   正确判据 = 父 body 内该名字 MUST **被声明**（`logic [7:0] <name>;`）
    //   ⇒ ⇒ 可编译性交 **A3/A19 的 lint 门**（父作用域未声明 ⇒ Verilator `%Error`）。
    auto row2_expr_ok = [&](auto &dev, const std::string &name,
                            const std::string &endpoint_global_name) {
        const std::string path = kOutDir() + "/" + name;
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO(name << " error: " << r.error);
        REQUIRE(r.ok);                          // ★ 决策 ②：该形态 MUST 成功
        REQUIRE(file_exists(path));
        const std::string all = read_file(path);
        const std::string parent = module_text(all, "top");
        REQUIRE_FALSE(parent.empty());
        // ★ 父 module 作用域内 MUST **声明**该名字（否则产物不可编译）
        REQUIRE(parent.find("logic [7:0] " + endpoint_global_name + ";") != std::string::npos);
    };
    {
        ch::ch_device<MatRow2ExprReg> dev;
        row2_expr_ok(dev, "matrix_row2_expr_reg.v", "top_leaf__reg");
    }
    {
        ch::ch_device<MatRow2ExprProxy> dev;
        row2_expr_ok(dev, "matrix_row2_expr_proxy.v", "top_leaf_payload");
    }
    {
        ch::ch_device<MatRow2ExprOp> dev;
        row2_expr_ok(dev, "matrix_row2_expr_op.v", "top_leaf_bits");
    }

    // ① ★ 决策 ⑤：①×④ 重叠 ⇒ ⇒ 同一子 pin **只连接一次** + 父 `output` 端口
    //    由那根**父侧网**驱动（扇出同一根网）
    {
        ch::ch_device<OverlapTop> dev;
        const std::string path = kOutDir() + "/parent_side_overlap.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        const std::string all = read_file(path);
        const std::string parent = module_text(all, "top");
        REQUIRE_FALSE(parent.empty());
        // ⇒ ⇒ 该子 pin 在实例语句里**只出现一次**（⇒ ⇒ 不会有 Duplicate pin）
        REQUIRE(count_occurrences(parent, ".top_leaf_unnamed_output(") == 1);
        // ⇒ ⇒ 父侧落点网存在（网名 = 驱动端点的 ctx 全局名）
        REQUIRE(parent.find("logic [7:0] top_leaf_unnamed_output;") != std::string::npos);
        // ⇒ ⇒ 父 `output` 端口改由那根网驱动（决策 ⑤：扇出同一根网）
        REQUIRE(parent.find("assign top_unnamed_output = top_leaf_unnamed_output;") !=
                std::string::npos);
    }
    // ② 决策 ③：**直通**（消费点 = 父 `output` 端口）⇒ ⇒ **不造网**
    {
        ch::ch_device<PassThroughTop> dev;
        const std::string path = kOutDir() + "/parent_side_passthrough.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        const std::string all = read_file(path);
        const std::string parent = module_text(all, "top");
        // ⇒ ⇒ 直通的那条连接**直接接父 output 端口**（不经过网）
        REQUIRE(parent.find(".top_leaf_unnamed_output(top_unnamed_output)") !=
                std::string::npos);
        // ⇒ ⇒ 且父侧**不**声明落点网（决策 ③：直通形态 MUST NOT 造网）
        REQUIRE(parent.find("logic [7:0] top_leaf_unnamed_output;") == std::string::npos);
    }
    // ③ ★ 1-bit 形态（决策 ① 的宽度面）⇒ ⇒ 成功 + 父侧声明一根**同宽**网
    {
        ch::ch_device<OneBitTop> dev;
        const std::string path = kOutDir() + "/parent_side_one_bit.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE(r.ok);
        const std::string all = read_file(path);
        const std::string parent = module_text(all, "top");
        // ⇒ ⇒ 1-bit ⇒ 声明形态 = `logic <name>;`（**无** `[0:0]` 范围）
        REQUIRE(parent.find("logic top_leaf_unnamed_output;") != std::string::npos);
        REQUIRE(parent.find("[0:0] top_leaf_unnamed_output") == std::string::npos);
    }
    // ④ ★ 决策 ① **排除项**：消费点是父 `input` 端口 ⇒ ⇒ MUST 被拒 + 诊断非空
    {
        ch::ch_device<ExclTop> dev;
        const std::string path = kOutDir() + "/parent_side_excluded.v";
        std::remove(path.c_str());
        auto r = ch::toVerilogHierarchical(path, dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE_FALSE(r.error.empty());
        REQUIRE_FALSE(file_exists(path));      // ⇒ fail-closed：不落产物
    }
    // ⑤ ★ 决策 ⑥ 边界：跨多层（孙组件）与表亲边 ⇒ ⇒ MUST 仍被拒（拒绝面不萎缩）
    {
        ch::ch_device<MatThirdOp> dev;
        auto r = ch::toVerilogHierarchical(kOutDir() + "/parent_side_third_axis.v",
                                           dev.instance());
        INFO("error: " << r.error);
        REQUIRE_FALSE(r.ok);
        REQUIRE_FALSE(r.error.empty());
    }
}

// ═════════════════════════════════════════════════════════════════════════
// ★ A1（2026-12-13）：「**成层** `ch_out` → **父侧 inline** `ch_in`」整类连接
// ═════════════════════════════════════════════════════════════════════════
// ⚠️ **背景**：裁决记录 §2.8（M19）闭合了「层次化形态下该整类连接**全部缺失**」
//    （mini 线 flat 19 条 / hier 0 条）⇒ ⇒ 修复前父侧 inline 消费者**拿不到**
//    layered 输出 ⇒ ⇒ D 侧 load 挂死（SV TB `checks=8 fails=4`）。
// ⚠️ **判别力**：本用例的 ② 在**修复前 MUST 红**（那根 `assign` 不存在）⇒ ⇒
//    它是「这一类连接缺失」的**根因级**判据（产品级 19 条判据只覆盖症状）。
// ⚠️ **阳性对照**（①）：inline producer → 成层 `ch_in`（父 → 子方向）⇒ ⇒
//    修复前后都成立 ⇒ ⇒ 证明判据不是「碰巧红」。
TEST_CASE("hierarchical emission: a layered output drives a parent-side inline input (A1)",
          "[hierarchy][emit][inline-input][a1]") {
    ch::ch_device<A1InlineInputTop> dev;
    const std::string path = kOutDir() + "/a1_inline_input.v";
    std::remove(path.c_str());
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);
    REQUIRE(file_exists(path));

    const std::string all = strip_synth_comments(read_file(path));
    const std::string top = module_text(all, "top");
    REQUIRE_FALSE(top.empty());

    // ⚠️ ctx 级命名表（**与发射器同一份实现** ⇒ 名字可逐字核对 ⇒ 不手写名字）
    const auto name_table = ch::build_verilog_name_table(dev.context()->get_eval_list());
    auto name_of = [&name_table](const ch::core::lnodeimpl *n) -> std::string {
        const auto it = name_table.find(n);
        REQUIRE(it != name_table.end());
        return it->second;
    };
    A1InlineInputTop &root = dev.instance();
    const std::string prod_out = name_of(root.prod.io().dout.impl());
    const std::string cons_in = name_of(root.icons.io().din.impl());
    const std::string cons_in2 = name_of(root.icons.io().din2.impl());
    const std::string iprod_out = name_of(root.iprod.io().dout.impl());
    const std::string lcons_in = name_of(root.lcons.io().din.impl());
    INFO("prod_out=" << prod_out << " cons_in=" << cons_in << " cons_in2=" << cons_in2
                     << " iprod_out=" << iprod_out << " lcons_in=" << lcons_in);

    // ① **阳性对照**（inline producer → 成层 `ch_in`）：成层子 module 的 input pin
    //    连到**父侧**的 inline 信号 ⇒ ⇒ 该形态**修复前后都成立** ⇒ 判据不空转。
    REQUIRE(top.find("logic [7:0] " + iprod_out + ";") != std::string::npos);
    REQUIRE(top.find("." + lcons_in + "(" + iprod_out + ")") != std::string::npos);

    // ② ★ **A1 形态**（成层 `ch_out` → 父侧 inline `ch_in`）：
    //    父侧落点网（网名 = **驱动端点的 ctx 全局名**）MUST 在**父 module 内**声明
    REQUIRE(top.find("logic [7:0] " + prod_out + ";") != std::string::npos);
    //    子 output pin ⇒ **恰好一次**连到那根网（否则 Verilator 报 Duplicate pin）
    REQUIRE(count_occurrences(top, "." + prod_out + "(") == 1);
    REQUIRE(top.find("." + prod_out + "(" + prod_out + ")") != std::string::npos);
    //    ★ 父侧 inline 输入 MUST **被驱动**（= 本次修复的判据；修复前**无**这条 assign）
    REQUIRE(top.find("assign " + cons_in + " = " + prod_out + ";") != std::string::npos);

    // ③ **每个 inline input 恰好一个驱动**（**不限 RHS** 的 LHS 扫描兜底
    //    ⇒ ⇒ 「零驱动」与「双驱动」都会转红）
    REQUIRE(count_occurrences(top, "assign " + cons_in + " = ") == 1);
    REQUIRE(count_occurrences(top, "assign " + cons_in2 + " = ") == 1);

    // ③′ **第二个根输出**（2026-12-14 · P3-①）⇒ ⇒ 同一 inline consumer 的 `dout2`
    //    ⇒ ⇒ 根端口 MUST **恰好一次**由 consumer 的 `dout2` 驱动（RHS **手推** = 该网名）
    //    ⇒ ⇒ 「未驱动 / 驱动到别处」都转红（⚠️ 只判「有 assign」不够：未驱动时
    //    发射器仍会发一条 RHS 指向**根自己的**占位网的 assign ⇒ 实测恒绿 ⇒ 必须判 RHS）。
    const std::string root_out2 = name_of(root.io().dout2.impl());
    const std::string cons_out2 = name_of(root.icons.io().dout2.impl());
    REQUIRE(top.find("output [7:0] " + root_out2) != std::string::npos);
    REQUIRE(count_occurrences(top, "assign " + root_out2 + " = ") == 1);
    REQUIRE(top.find("assign " + root_out2 + " = " + cons_out2 + ";") != std::string::npos);

    // ④ **驱动 RHS 是手推的落点网**（MUST NOT 是子 module 的内部名）
    //    ⇒ ⇒ 该 RHS 必须在**父 module 内**有 `logic` 声明（= 落点网本身）
    REQUIRE(top.find("logic [7:0] " + prod_out + ";") != std::string::npos);

    // ⑤ ★ **两形态 `(consumer, producer)` 集合差双向为空**
    //    ⇒ ⇒ 扁平侧与层次化侧对这两个 inline 输入的驱动关系 MUST **逐条相同**
    //    （⇒ ⇒ 层次化形态既不「少驱动」也不「多驱动 / 驱动到别处」）
    {
        const std::string flat_path = kOutDir() + "/a1_inline_input_flat.v";
        ch::toVerilog(flat_path, dev.instance());
        const std::string flat_all = read_file(flat_path);
        REQUIRE_FALSE(flat_all.empty());
        auto pairs_of = [](const std::string &text,
                           const std::vector<std::string> &consumers) {
            std::set<std::pair<std::string, std::string>> out;
            for (const auto &c : consumers) {
                const std::string key = "assign " + c + " = ";
                std::size_t pos = 0;
                while ((pos = text.find(key, pos)) != std::string::npos) {
                    const std::size_t e = text.find(';', pos);
                    REQUIRE(e != std::string::npos);
                    out.insert({c, text.substr(pos + key.size(), e - pos - key.size())});
                    pos = e;
                }
            }
            return out;
        };
        const std::vector<std::string> consumers = {cons_in, cons_in2};
        const auto flat_pairs = pairs_of(flat_all, consumers);
        const auto hier_pairs = pairs_of(top, consumers);
        REQUIRE_FALSE(flat_pairs.empty());
        REQUIRE(flat_pairs == hier_pairs);
        for (const auto &p : flat_pairs) {
            INFO("flat pair: " << p.first << " <= " << p.second);
            REQUIRE(hier_pairs.count(p) == 1);
        }
        for (const auto &p : hier_pairs) {
            INFO("hier pair: " << p.first << " <= " << p.second);
            REQUIRE(flat_pairs.count(p) == 1);
        }
    }
}

// ═════════════════════════════════════════════════════════════════════════
// ★ A1 形态的**多消费者扇出**（提案 `stream-soc-integration-gate-2026-12` 的 AC ⑤ ②）
// ═════════════════════════════════════════════════════════════════════════
// ⚠️ **形态**：**同一个成层输出**驱动**两个**父侧 inline `ch_in`
//    ⇒ ⇒ 两条判据**同时**成立：① 每个消费者**恰好一个**驱动（按驱动端点豁免 ⇒ 逐个命中）
//    ② ADR-066 决策 ⑤「同一输出 MUST 扇出**同一根**网」⇒ ⇒ 单消费者 fixture 证不了它。
TEST_CASE("hierarchical emission: one layered output drives two parent-side inline inputs (A1 fanout)",
          "[hierarchy][emit][inline-input][a1][fanout]") {
    ch::ch_device<A1FanoutTop> dev;
    const std::string path = kOutDir() + "/a1_fanout.v";
    std::remove(path.c_str());
    auto r = ch::toVerilogHierarchical(path, dev.instance());
    INFO("error: " << r.error);
    REQUIRE(r.ok);
    REQUIRE(file_exists(path));

    const std::string all = strip_synth_comments(read_file(path));
    const std::string top = module_text(all, "top");
    REQUIRE_FALSE(top.empty());

    // ⚠️ ctx 级命名表（**与发射器同一份实现** ⇒ 名字可逐字核对 ⇒ 不硬编码 `_N` 后缀）
    const auto name_table = ch::build_verilog_name_table(dev.context()->get_eval_list());
    auto name_of = [&name_table](const ch::core::lnodeimpl *n) -> std::string {
        const auto it = name_table.find(n);
        REQUIRE(it != name_table.end());
        return it->second;
    };
    A1FanoutTop &root = dev.instance();
    const std::string prod_out = name_of(root.prod.io().dout.impl());
    const std::string c1_in = name_of(root.c1.io().din.impl());
    const std::string c2_in = name_of(root.c2.io().din.impl());
    INFO("prod_out=" << prod_out << " c1_in=" << c1_in << " c2_in=" << c2_in);

    // ① 每个消费者**恰好一个**驱动（**多重集计数** ⇒ 重复 `assign` 也可见）
    REQUIRE(count_occurrences(top, "assign " + c1_in + " = ") == 1);
    REQUIRE(count_occurrences(top, "assign " + c2_in + " = ") == 1);

    // ② ★ **两条驱动扇出同一根网**（ADR-066 决策 ⑤）⇒ ⇒ RHS **逐字相同**
    //    ⇒ 且那根网 = **驱动端点的 ctx 全局名**（= 父侧落点网）
    REQUIRE(top.find("assign " + c1_in + " = " + prod_out + ";") != std::string::npos);
    REQUIRE(top.find("assign " + c2_in + " = " + prod_out + ";") != std::string::npos);

    // ③ 那根网**只声明一次**（⇒ 真的是「同一根网」⇒ 不是两根同名的网）
    REQUIRE(count_occurrences(top, "logic [7:0] " + prod_out + ";") == 1);

    // ④ 子 output pin **恰好一次**连接（⇒ 不会触发 Verilator 的 Duplicate pin）
    REQUIRE(count_occurrences(top, "." + prod_out + "(") == 1);

    // ⑤ 两形态 `(consumer, producer)` **集合差双向为空**（扇出这一类也要一致）
    {
        const std::string flat_path = kOutDir() + "/a1_fanout_flat.v";
        ch::toVerilog(flat_path, dev.instance());
        const std::string flat_all = read_file(flat_path);
        REQUIRE_FALSE(flat_all.empty());
        auto pairs_of = [](const std::string &text,
                           const std::vector<std::string> &consumers) {
            std::set<std::pair<std::string, std::string>> out;
            for (const auto &c : consumers) {
                const std::string key = "assign " + c + " = ";
                std::size_t pos = 0;
                while ((pos = text.find(key, pos)) != std::string::npos) {
                    const std::size_t e = text.find(';', pos);
                    REQUIRE(e != std::string::npos);
                    out.insert({c, text.substr(pos + key.size(), e - pos - key.size())});
                    pos = e;
                }
            }
            return out;
        };
        const std::vector<std::string> consumers = {c1_in, c2_in};
        const auto flat_pairs = pairs_of(flat_all, consumers);
        const auto hier_pairs = pairs_of(top, consumers);
        REQUIRE(flat_pairs.size() == 2);
        REQUIRE(flat_pairs == hier_pairs);
    }
}
