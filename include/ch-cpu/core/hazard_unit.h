#pragma once
// include/ch-cpu/core/hazard_unit.h —— generic RAW hazard (GPR + dependency key)
// MEM side keeps two separate valids: mem_pending gates GPR RAW (load response wait),
// mem_key_valid gates dependency-key RAW (e.g. CSR instructions with phase==0).
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/uint.h"
#include "core/operators.h"
#include "ch-cpu/core/isa_contract.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::ch_uint;

template <typename Isa> class ChHazardT : public ch::Component {
public:
    __io(
        ch_in<ch_bool> in_valid{"in_valid"};
        ch_in<ch_uint<Isa::kRegIdxW>> rs1{"rs1"};
        ch_in<ch_uint<Isa::kRegIdxW>> rs2{"rs2"};
        ch_in<ch_bool> in_key_valid{"in_key_valid"};
        ch_in<ch_uint<Isa::kHazardKeyW>> in_key{"in_key"};
        // ID 寄存器 token（解码后的上一拍指令）
        ch_in<ch_bool> id_valid{"id_valid"};
        ch_in<ch_bool> id_we{"id_we"};
        ch_in<ch_uint<Isa::kRegIdxW>> id_rd{"id_rd"};
        ch_in<ch_bool> id_key_valid{"id_key_valid"};
        ch_in<ch_uint<Isa::kHazardKeyW>> id_key{"id_key"};
        // EX 寄存器 token
        ch_in<ch_bool> ex_valid{"ex_valid"};
        ch_in<ch_bool> ex_we{"ex_we"};
        ch_in<ch_uint<Isa::kRegIdxW>> ex_rd{"ex_rd"};
        ch_in<ch_bool> ex_key_valid{"ex_key_valid"};
        ch_in<ch_uint<Isa::kHazardKeyW>> ex_key{"ex_key"};
        // MEM 持有 token（两个 valid 分开：GPR pending vs key valid）
        ch_in<ch_bool> mem_pending{"mem_pending"};
        ch_in<ch_bool> mem_we{"mem_we"};
        ch_in<ch_uint<Isa::kRegIdxW>> mem_rd{"mem_rd"};
        ch_in<ch_bool> mem_key_valid{"mem_key_valid"};
        ch_in<ch_uint<Isa::kHazardKeyW>> mem_key{"mem_key"};
        ch_out<ch_bool> stall{"stall"};
    )

    ChHazardT(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_hazard")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        static_assert(IsaContractCheck<Isa>::ok);
        const ch_uint<Isa::kRegIdxW> r1(io().rs1.impl());
        const ch_uint<Isa::kRegIdxW> r2(io().rs2.impl());
        auto reg_hit = [&](ch_bool vld, ch_bool we, ch_uint<Isa::kRegIdxW> rd) {
            ch_bool hit = vld & we & ((rd == r1) | (rd == r2));
            if constexpr (Isa::kHasZeroReg) {
                hit = hit & (rd != ch_uint<Isa::kRegIdxW>(Isa::kZeroRegIdx));
            }
            return hit;
        };
        const ch_bool hit_id = reg_hit(ch_bool(io().id_valid.impl()),
                                       ch_bool(io().id_we.impl()),
                                       ch_uint<Isa::kRegIdxW>(io().id_rd.impl()));
        const ch_bool hit_ex = reg_hit(ch_bool(io().ex_valid.impl()),
                                       ch_bool(io().ex_we.impl()),
                                       ch_uint<Isa::kRegIdxW>(io().ex_rd.impl()));
        const ch_bool hit_mem = reg_hit(ch_bool(io().mem_pending.impl()),
                                        ch_bool(io().mem_we.impl()),
                                        ch_uint<Isa::kRegIdxW>(io().mem_rd.impl()));
        const ch_uint<Isa::kHazardKeyW> ca(io().in_key.impl());
        const ch_bool key_hit = ch_bool(io().in_key_valid.impl()) &
            ((ch_bool(io().id_valid.impl()) & ch_bool(io().id_key_valid.impl()) &
              (ch_uint<Isa::kHazardKeyW>(io().id_key.impl()) == ca)) |
             (ch_bool(io().ex_valid.impl()) & ch_bool(io().ex_key_valid.impl()) &
              (ch_uint<Isa::kHazardKeyW>(io().ex_key.impl()) == ca)) |
             (ch_bool(io().mem_key_valid.impl()) &
              (ch_uint<Isa::kHazardKeyW>(io().mem_key.impl()) == ca)));
        io().stall <<= ch_bool(io().in_valid.impl()) &
                      (hit_id | hit_ex | hit_mem | key_hit);
    }
};

} // namespace ch::ch_cpu
