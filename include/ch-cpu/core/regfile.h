#pragma once
// include/ch-cpu/core/regfile.h —— generic register file (x0 hard-zero + WB→ID bypass)
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/mem.h"
#include "core/uint.h"
#include "core/operators.h"
#include "ch-cpu/core/isa_contract.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::select;
using ch::core::ch_uint;

template <typename Isa> class ChRegfileT : public ch::Component {
public:
    __io(
        ch_in<ch_uint<Isa::kRegIdxW>> rs1{"rs1"};
        ch_in<ch_uint<Isa::kRegIdxW>> rs2{"rs2"};
        ch_out<ch_uint<Isa::kXlen>> rs1_data{"rs1_data"};
        ch_out<ch_uint<Isa::kXlen>> rs2_data{"rs2_data"};
        // WB 写口
        ch_in<ch_bool> wb_we{"wb_we"};
        ch_in<ch_uint<Isa::kRegIdxW>> wb_rd{"wb_rd"};
        ch_in<ch_uint<Isa::kXlen>> wb_data{"wb_data"};
    )

    ChRegfileT(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_regfile")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        static_assert(IsaContractCheck<Isa>::ok);
        ch::core::ch_mem<ch_uint<Isa::kXlen>, Isa::kNumRegs> mem("rf_mem");
        const ch_uint<Isa::kRegIdxW> r1 = ch_uint<Isa::kRegIdxW>(io().rs1.impl());
        const ch_uint<Isa::kRegIdxW> r2 = ch_uint<Isa::kRegIdxW>(io().rs2.impl());
        auto p1 = mem.aread(r1, "rf_r1");
        auto p2 = mem.aread(r2, "rf_r2");

        const ch_uint<Isa::kRegIdxW> wb_rd = ch_uint<Isa::kRegIdxW>(io().wb_rd.impl());
        const ch_uint<Isa::kXlen> wb_data = ch_uint<Isa::kXlen>(io().wb_data.impl());
        ch_bool we = ch_bool(io().wb_we.impl());
        if constexpr (Isa::kHasZeroReg) {
            we = we & (wb_rd != ch_uint<Isa::kRegIdxW>(Isa::kZeroRegIdx));
        }
        mem.write(wb_rd, wb_data, we, "rf_w");

        // WB→ID 同拍写透（x0 仍硬零）
        const ch_bool bypass1 = we & (wb_rd == r1);
        const ch_bool bypass2 = we & (wb_rd == r2);
        ch_uint<Isa::kXlen> v1 = select(bypass1, wb_data, ch_uint<Isa::kXlen>(p1.impl()));
        ch_uint<Isa::kXlen> v2 = select(bypass2, wb_data, ch_uint<Isa::kXlen>(p2.impl()));
        if constexpr (Isa::kHasZeroReg) {
            v1 = select(r1 == ch_uint<Isa::kRegIdxW>(Isa::kZeroRegIdx),
                        ch_uint<Isa::kXlen>(0_d), v1);
            v2 = select(r2 == ch_uint<Isa::kRegIdxW>(Isa::kZeroRegIdx),
                        ch_uint<Isa::kXlen>(0_d), v2);
        }
        io().rs1_data <<= v1;
        io().rs2_data <<= v2;
    }
};

} // namespace ch::ch_cpu
