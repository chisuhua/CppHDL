#pragma once
// include/ch-cpu/riscv/rv32i_alu.h —— RV32I 组合 ALU + 兼容组件
// ADR-097 D2：ALU 运算编码常量 + 共享组合 helper（ChCpuAlu 与 Rv32iIsa::execute 共用）
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::bits;
using ch::core::select;
using ch::core::zext;
using ch::core::ch_uint;

// ALU op 编码（decoder / hook / ALU 共享）
inline constexpr uint64_t kAluAdd = 0;
inline constexpr uint64_t kAluSub = 1;
inline constexpr uint64_t kAluAnd = 2;
inline constexpr uint64_t kAluOr = 3;
inline constexpr uint64_t kAluXor = 4;
inline constexpr uint64_t kAluSll = 5;
inline constexpr uint64_t kAluSrl = 6;
inline constexpr uint64_t kAluSra = 7;
inline constexpr uint64_t kAluSlt = 8;
inline constexpr uint64_t kAluSltu = 9;
inline constexpr uint64_t kAluPassB = 10;
inline constexpr uint64_t kAluPassA = 11;

struct Rv32iAluResult {
    ch_uint<32> y;
    ch_bool eq;
    ch_bool lt;
    ch_bool lt_u;
};

inline Rv32iAluResult rv32i_alu_comb(ch_uint<4> alu_op, ch_uint<32> a, ch_uint<32> b) {
    const ch_uint<5> shamt = bits<4, 0>(b);

    const ch_uint<32> add_r = a + b;
    const ch_uint<32> sub_r = a - b;
    const ch_uint<32> and_r = a & b;
    const ch_uint<32> or_r = a | b;
    const ch_uint<32> xor_r = a ^ b;
    const ch_uint<32> sll_r = a << shamt;
    const ch_uint<32> srl_r = a >> shamt;

    // SRA 合成（框架无算术右移原语）：符号位填充高位
    const ch_bool a_sign = bits<31, 31>(a) == ch_uint<1>(1_d);
    const ch_bool nonzero_sh = shamt != ch_uint<5>(0_d);
    const ch_uint<32> fill_mask =
        ch_uint<32>(0xFFFFFFFF_h) << (ch_uint<6>(32_d) - ch_uint<6>(zext<6>(shamt)));
    const ch_uint<32> sra_r = select(a_sign & nonzero_sh, srl_r | fill_mask, srl_r);

    // SLT / SLTU（无符号小于直接用 < 算子；有符号用符号位 + 差符号）
    const ch_bool lt_u_sig = a < b;
    const ch_bool a_neg = bits<31, 31>(a) == ch_uint<1>(1_d);
    const ch_bool b_neg = bits<31, 31>(b) == ch_uint<1>(1_d);
    const ch_bool sign_diff = a_neg != b_neg;
    const ch_bool lt_sig =
        select(sign_diff, a_neg, bits<31, 31>(sub_r) == ch_uint<1>(1_d));
    const ch_uint<32> slt_r = zext<32>(lt_sig);
    const ch_uint<32> sltu_r = zext<32>(lt_u_sig);

    ch_uint<32> y(0_d);
    y = select(alu_op == ch_uint<4>(kAluAdd), add_r, y);
    y = select(alu_op == ch_uint<4>(kAluSub), sub_r, y);
    y = select(alu_op == ch_uint<4>(kAluAnd), and_r, y);
    y = select(alu_op == ch_uint<4>(kAluOr), or_r, y);
    y = select(alu_op == ch_uint<4>(kAluXor), xor_r, y);
    y = select(alu_op == ch_uint<4>(kAluSll), sll_r, y);
    y = select(alu_op == ch_uint<4>(kAluSrl), srl_r, y);
    y = select(alu_op == ch_uint<4>(kAluSra), sra_r, y);
    y = select(alu_op == ch_uint<4>(kAluSlt), slt_r, y);
    y = select(alu_op == ch_uint<4>(kAluSltu), sltu_r, y);
    y = select(alu_op == ch_uint<4>(kAluPassB), b, y);
    y = select(alu_op == ch_uint<4>(kAluPassA), a, y);

    Rv32iAluResult r;
    r.y = y;
    r.eq = (a == b);
    r.lt = lt_sig;
    r.lt_u = lt_u_sig;
    return r;
}

class ChCpuAlu : public ch::Component {
public:
    __io(
        ch_in<ch_uint<4>> alu_op{"alu_op"};
        ch_in<ch_uint<32>> a{"a"};
        ch_in<ch_uint<32>> b{"b"};
        ch_out<ch_uint<32>> y{"y"};
        ch_out<ch_bool> eq{"eq"};
        ch_out<ch_bool> lt{"lt"};      // signed less-than
        ch_out<ch_bool> lt_u{"lt_u"};    // unsigned less-than
    )

    ChCpuAlu(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_alu")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        const auto r = rv32i_alu_comb(ch_uint<4>(io().alu_op.impl()),
                                      ch_uint<32>(io().a.impl()),
                                      ch_uint<32>(io().b.impl()));
        io().y <<= r.y;
        io().eq <<= r.eq;
        io().lt <<= r.lt;
        io().lt_u <<= r.lt_u;
    }
};

/// 子组件实例持有者（薄封装：`ch_module` 在 describe() 里构造，语义不变）
struct ChCpuAluInst {
    ch::ch_module<ChCpuAlu> m;
    explicit ChCpuAluInst(const std::string &name) : m(name) {}
    decltype(auto) io() { return m.io(); }
};

} // namespace ch::ch_cpu
