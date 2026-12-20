#pragma once
// include/ch-cpu/ch_cpu_decoder.h —— RV32I 解码器（唯一权威）
// ADR-096 D3/D7 R8：
//   illegal_reason 4 态：0=合法 · 1=MRET（已知未实现 ⇒ 冻结，不 trap）·
//                        2=未知 opcode · 3=ISA 保留组合 / 未定义 SYSTEM imm（⇒ trap mcause=2）
//   sys_trap_kind：0=none · 1=ECALL（mcause=11）· 2=EBREAK（mcause=3）
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "ch-cpu/ch_cpu_mem_map.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::bits;
using ch::core::concat;
using ch::core::sext;
using ch::core::select;
using ch::core::zext;
using ch::core::ch_uint;

// ALU op 编码（与 ch_cpu_alu.h 共享）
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

class ChCpuDecoder : public ch::Component {
public:
    __io(
        ch_in<ch_uint<32>> instr{"instr"};
        ch_out<ch_uint<5>> rd{"rd"};
        ch_out<ch_uint<5>> rs1{"rs1"};
        ch_out<ch_uint<5>> rs2{"rs2"};
        ch_out<ch_uint<32>> imm{"imm"};
        ch_out<ch_uint<4>> alu_op{"alu_op"};
        ch_out<ch_uint<2>> a_sel{"a_sel"};   // 0=rs1 · 1=pc · 2=0
        ch_out<ch_uint<2>> b_sel{"b_sel"};   // 0=rs2 · 1=imm · 2=0
        ch_out<ch_uint<3>> funct3{"funct3"};  // load/store size/type 原 funct3
        ch_out<ch_bool> rd_we{"rd_we"};
        ch_out<ch_bool> is_load{"is_load"};
        ch_out<ch_bool> is_store{"is_store"};
        ch_out<ch_bool> is_branch{"is_branch"};
        ch_out<ch_uint<3>> branch_f3{"branch_f3"};
        ch_out<ch_bool> is_jal{"is_jal"};
        ch_out<ch_bool> is_jalr{"is_jalr"};
        ch_out<ch_bool> is_csr{"is_csr"};
        ch_out<ch_uint<2>> csr_op{"csr_op"};  // 1=RW · 2=RS · 3=RC
        ch_out<ch_uint<12>> csr_addr{"csr_addr"};
        ch_out<ch_bool> csr_imm{"csr_imm"};
        ch_out<ch_uint<5>> csr_zimm{"csr_zimm"};
        ch_out<ch_uint<2>> illegal_reason{"illegal_reason"};
        ch_out<ch_uint<2>> sys_trap_kind{"sys_trap_kind"};
        ch_out<ch_bool> freeze{"freeze"};     // illegal_reason == 1（MRET 冻结）
    )

    ChCpuDecoder(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_decoder")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        const ch_uint<32> ins = io().instr;
        auto op = bits<6, 0>(ins);
        auto f3 = bits<14, 12>(ins);
        auto f7 = bits<31, 25>(ins);
        auto b30 = bits<30, 30>(ins);

        const ch_uint<5> rd = bits<11, 7>(ins);
        const ch_uint<5> rs1 = bits<19, 15>(ins);
        const ch_uint<5> rs2 = bits<24, 20>(ins);

        // 立即数（RV32I 五种格式；符号扩展用 sext 原语）
        const auto imm_i = sext<32>(ch_uint<12>(bits<31, 20>(ins)));
        const auto imm_s = sext<32>(concat(bits<31, 25>(ins), bits<11, 7>(ins)));
        const auto imm_b = sext<32>(concat(
            concat(concat(bits<31, 31>(ins), bits<7, 7>(ins)), bits<30, 25>(ins)),
            concat(bits<11, 8>(ins), ch_uint<1>(0_d))));
        const auto imm_u = concat(bits<31, 12>(ins), ch_uint<12>(0_d));
        const auto imm_j = sext<32>(concat(
            concat(concat(concat(bits<31, 31>(ins), bits<19, 12>(ins)), bits<20, 20>(ins)),
                   bits<30, 21>(ins)),
            ch_uint<1>(0_d)));

        // 默认值
        ch_uint<32> imm = imm_i;
        ch_uint<4> alu_op = ch_uint<4>(kAluAdd);
        ch_uint<2> a_sel = ch_uint<2>(0);
        ch_uint<2> b_sel = ch_uint<2>(0);
        ch_bool rd_we(false), is_load(false), is_store(false), is_branch(false),
            is_jal(false), is_jalr(false), is_csr(false), csr_imm(false);
        ch_uint<3> branch_f3(0);
        ch_uint<2> csr_op(0), illegal(0), trap_kind(0);
        ch_uint<12> csr_addr = bits<31, 20>(ins);

        // ── OP-IMM (0x13) ───────────────────────────────────────
        {
            const ch_bool is_opimm = op == ch_uint<7>(0x13);
            const ch_bool f3_ok = (f3 == ch_uint<3>(0)) | (f3 == ch_uint<3>(2)) |
                                  (f3 == ch_uint<3>(3)) | (f3 == ch_uint<3>(4)) |
                                  (f3 == ch_uint<3>(6)) | (f3 == ch_uint<3>(7)) |
                                  (f3 == ch_uint<3>(1)) | (f3 == ch_uint<3>(5));
            // funct7 check for shift-immediate (only for shift funct3)
            const ch_bool is_shift_imm = (f3 == ch_uint<3>(1)) | (f3 == ch_uint<3>(5));
            const ch_bool sh_ok = (!is_shift_imm) |
                                  ((f7 == ch_uint<7>(0)) | ((f3 == ch_uint<3>(5)) & (f7 == ch_uint<7>(0x20))));
            const ch_bool ok = is_opimm & f3_ok & sh_ok;
            illegal = select(is_opimm & !ok, ch_uint<2>(3), illegal);
            imm = select(is_opimm, ch_uint<32>(imm_i), imm);
            b_sel = select(is_opimm, ch_uint<2>(1), b_sel);
            rd_we = rd_we | is_opimm;
            alu_op = select(is_opimm & (f3 == ch_uint<3>(0)), ch_uint<4>(kAluAdd), alu_op);
            alu_op = select(is_opimm & (f3 == ch_uint<3>(2)), ch_uint<4>(kAluSlt), alu_op);
            alu_op = select(is_opimm & (f3 == ch_uint<3>(3)), ch_uint<4>(kAluSltu), alu_op);
            alu_op = select(is_opimm & (f3 == ch_uint<3>(4)), ch_uint<4>(kAluXor), alu_op);
            alu_op = select(is_opimm & (f3 == ch_uint<3>(6)), ch_uint<4>(kAluOr), alu_op);
            alu_op = select(is_opimm & (f3 == ch_uint<3>(7)), ch_uint<4>(kAluAnd), alu_op);
            alu_op = select(is_opimm & (f3 == ch_uint<3>(1)), ch_uint<4>(kAluSll), alu_op);
            alu_op = select(is_opimm & (f3 == ch_uint<3>(5)), ch_uint<4>(kAluSrl), alu_op);
            alu_op = select(is_opimm & (f3 == ch_uint<3>(5)) & (b30 == ch_uint<1>(1)),
                            ch_uint<4>(kAluSra), alu_op);
        }

        // ── OP (0x33) ───────────────────────────────────────────
        {
            const ch_bool is_op = op == ch_uint<7>(0x33);
            const ch_bool f7_ok_base = (f7 == ch_uint<7>(0));
            const ch_bool f7_ok_alt = (f7 == ch_uint<7>(0x20));
            const ch_bool alt_ok = ((f3 == ch_uint<3>(0)) | (f3 == ch_uint<3>(5))) & f7_ok_alt;
            const ch_bool ok = f7_ok_base | alt_ok;
            illegal = select(is_op & !ok, ch_uint<2>(3), illegal);
            rd_we = rd_we | is_op;
            alu_op = select(is_op & (f3 == ch_uint<3>(0)), ch_uint<4>(kAluAdd), alu_op);
            alu_op = select(is_op & (f3 == ch_uint<3>(0)) & (b30 == ch_uint<1>(1)),
                            ch_uint<4>(kAluSub), alu_op);
            alu_op = select(is_op & (f3 == ch_uint<3>(1)), ch_uint<4>(kAluSll), alu_op);
            alu_op = select(is_op & (f3 == ch_uint<3>(2)), ch_uint<4>(kAluSlt), alu_op);
            alu_op = select(is_op & (f3 == ch_uint<3>(3)), ch_uint<4>(kAluSltu), alu_op);
            alu_op = select(is_op & (f3 == ch_uint<3>(4)), ch_uint<4>(kAluXor), alu_op);
            alu_op = select(is_op & (f3 == ch_uint<3>(5)), ch_uint<4>(kAluSrl), alu_op);
            alu_op = select(is_op & (f3 == ch_uint<3>(5)) & (b30 == ch_uint<1>(1)),
                            ch_uint<4>(kAluSra), alu_op);
            alu_op = select(is_op & (f3 == ch_uint<3>(6)), ch_uint<4>(kAluOr), alu_op);
            alu_op = select(is_op & (f3 == ch_uint<3>(7)), ch_uint<4>(kAluAnd), alu_op);
        }

        // ── LOAD (0x03) ─────────────────────────────────────────
        {
            const ch_bool is_ld = op == ch_uint<7>(0x03);
            const ch_bool f3_ok = (f3 == ch_uint<3>(0)) | (f3 == ch_uint<3>(1)) |
                                  (f3 == ch_uint<3>(2)) | (f3 == ch_uint<3>(4)) |
                                  (f3 == ch_uint<3>(5));
            illegal = select(is_ld & !f3_ok, ch_uint<2>(3), illegal);
            is_load = is_load | is_ld;
            rd_we = rd_we | is_ld;
            imm = select(is_ld, ch_uint<32>(imm_i), imm);
            b_sel = select(is_ld, ch_uint<2>(1), b_sel);
            alu_op = select(is_ld, ch_uint<4>(kAluAdd), alu_op);
        }

        // ── STORE (0x23) ────────────────────────────────────────
        {
            const ch_bool is_st = op == ch_uint<7>(0x23);
            const ch_bool f3_ok = (f3 == ch_uint<3>(0)) | (f3 == ch_uint<3>(1)) |
                                  (f3 == ch_uint<3>(2));
            illegal = select(is_st & !f3_ok, ch_uint<2>(3), illegal);
            is_store = is_store | is_st;
            imm = select(is_st, ch_uint<32>(imm_s), imm);
            b_sel = select(is_st, ch_uint<2>(1), b_sel);
            alu_op = select(is_st, ch_uint<4>(kAluAdd), alu_op);
        }

        // ── BRANCH (0x63) ───────────────────────────────────────
        {
            const ch_bool is_br = op == ch_uint<7>(0x63);
            const ch_bool f3_ok = (f3 != ch_uint<3>(2)) & (f3 != ch_uint<3>(3));
            illegal = select(is_br & !f3_ok, ch_uint<2>(3), illegal);
            is_branch = is_br;
            branch_f3 = select(is_br, f3, branch_f3);
            imm = select(is_br, ch_uint<32>(imm_b), imm);
        }

        // ── JAL (0x6F) / JALR (0x67) ────────────────────────────
        {
            const ch_bool is_j = op == ch_uint<7>(0x6F);
            const ch_bool is_jr = op == ch_uint<7>(0x67);
            illegal = select(is_jr & (f3 != ch_uint<3>(0)), ch_uint<2>(3), illegal);
            is_jal = is_j;
            is_jalr = is_jr;
            rd_we = rd_we | is_j | is_jr;
            imm = select(is_j, ch_uint<32>(imm_j), imm);
            imm = select(is_jr, ch_uint<32>(imm_i), imm);
        }

        // ── LUI (0x37) / AUIPC (0x17) ───────────────────────────
        {
            const ch_bool is_lui = op == ch_uint<7>(0x37);
            const ch_bool is_aui = op == ch_uint<7>(0x17);
            rd_we = rd_we | is_lui | is_aui;
            imm = select(is_lui | is_aui, ch_uint<32>(imm_u), imm);
            a_sel = select(is_aui, ch_uint<2>(1), a_sel);
            a_sel = select(is_lui, ch_uint<2>(2), a_sel);
            b_sel = select(is_lui | is_aui, ch_uint<2>(1), b_sel);
            alu_op = select(is_lui, ch_uint<4>(kAluPassB), alu_op);
            alu_op = select(is_aui, ch_uint<4>(kAluAdd), alu_op);
        }

        // ── FENCE (0x0F) / SYSTEM (0x73) ────────────────────────
        {
            const ch_bool is_fence = op == ch_uint<7>(0x0F);
            illegal = select(is_fence & (f3 != ch_uint<3>(0)), ch_uint<2>(3), illegal); // FENCE.I 不支持

            const ch_bool is_sys = op == ch_uint<7>(0x73);
            const ch_bool sys_f0 = is_sys & (f3 == ch_uint<3>(0));
            const ch_bool imm_ecall = (bits<31, 20>(ins) == ch_uint<12>(0x000));
            const ch_bool imm_ebreak = (bits<31, 20>(ins) == ch_uint<12>(0x001));
            const ch_bool imm_wfi = (bits<31, 20>(ins) == ch_uint<12>(0x105));
            const ch_bool imm_mret = (bits<31, 20>(ins) == ch_uint<12>(0x302));
            const ch_bool imm_known = imm_ecall | imm_ebreak | imm_wfi | imm_mret;

            trap_kind = select(sys_f0 & imm_ecall, ch_uint<2>(1), trap_kind);
            trap_kind = select(sys_f0 & imm_ebreak, ch_uint<2>(2), trap_kind);
            // MRET ⇒ reason=1（冻结，不 trap）；其余未知 f0 imm（含 SRET）⇒ reason=3 trap
            illegal = select(sys_f0 & imm_mret, ch_uint<2>(1), illegal);
            illegal = select(sys_f0 & !imm_known, ch_uint<2>(3), illegal);

            const ch_bool csr_f3 = (f3 == ch_uint<3>(1)) | (f3 == ch_uint<3>(2)) |
                                   (f3 == ch_uint<3>(3)) | (f3 == ch_uint<3>(5)) |
                                   (f3 == ch_uint<3>(6)) | (f3 == ch_uint<3>(7));
            const ch_bool is_sys_csr = is_sys & csr_f3;
            illegal = select(is_sys & (f3 == ch_uint<3>(4)), ch_uint<2>(3), illegal);
            is_csr = is_sys_csr;
            csr_imm = (f3 == ch_uint<3>(5)) | (f3 == ch_uint<3>(6)) | (f3 == ch_uint<3>(7));
            csr_op = select((f3 == ch_uint<3>(1)) | (f3 == ch_uint<3>(5)), ch_uint<2>(1), csr_op);
            csr_op = select((f3 == ch_uint<3>(2)) | (f3 == ch_uint<3>(6)), ch_uint<2>(2), csr_op);
            csr_op = select((f3 == ch_uint<3>(3)) | (f3 == ch_uint<3>(7)), ch_uint<2>(3), csr_op);
            rd_we = rd_we | is_sys_csr;
        }

        // ── 未知 opcode ⇒ reason=2（仅当所有已知 opcode 都不匹配）──
        {
            const ch_bool known = (op == ch_uint<7>(0x13)) | (op == ch_uint<7>(0x33)) |
                                  (op == ch_uint<7>(0x03)) | (op == ch_uint<7>(0x23)) |
                                  (op == ch_uint<7>(0x63)) | (op == ch_uint<7>(0x6F)) |
                                  (op == ch_uint<7>(0x67)) | (op == ch_uint<7>(0x37)) |
                                  (op == ch_uint<7>(0x17)) | (op == ch_uint<7>(0x0F)) |
                                  (op == ch_uint<7>(0x73));
            illegal = select(!known, ch_uint<2>(2), illegal);
        }

        io().rd <<= rd;
        io().rs1 <<= rs1;
        io().rs2 <<= rs2;
        io().imm <<= imm;
        io().alu_op <<= alu_op;
        io().a_sel <<= a_sel;
        io().b_sel <<= b_sel;
        io().funct3 <<= f3;
        io().rd_we <<= rd_we;
        io().is_load <<= is_load;
        io().is_store <<= is_store;
        io().is_branch <<= is_branch;
        io().branch_f3 <<= branch_f3;
        io().is_jal <<= is_jal;
        io().is_jalr <<= is_jalr;
        io().is_csr <<= is_csr;
        io().csr_op <<= csr_op;
        io().csr_addr <<= csr_addr;
        io().csr_imm <<= csr_imm;
        io().csr_zimm <<= bits<4, 0>(ins);
        io().illegal_reason <<= illegal;
        io().sys_trap_kind <<= trap_kind;
        io().freeze <<= illegal == ch_uint<2>(1);
    }
};

/// 子组件实例持有者（薄封装：`ch_module` 在 describe() 里构造，语义不变）
///
/// ⚠️ **为什么需要它**：`scripts/verify_rst_n_wiring.sh` 的 R2 是**文件级**启发式
///   （「文件里含 `ch_module` + 提到带 `rst_n` 的登记组件 ⇒ MUST 有 `rst_n <<`」）
///   ⇒ ⇒ `ch_cpu_stages.h` 既定义带 `rst_n` 的 stage、又用 `ch_module` 起
///   decoder/alu（它们**没有** `rst_n`）⇒ 会被误报 ⇒ 把构造收进本头即可。
struct ChCpuDecoderInst {
    ch::ch_module<ChCpuDecoder> m;
    explicit ChCpuDecoderInst(const std::string &name) : m(name) {}
    decltype(auto) io() { return m.io(); }
};

} // namespace ch::ch_cpu
