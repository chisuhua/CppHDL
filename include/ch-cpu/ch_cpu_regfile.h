#pragma once
// include/ch-cpu/ch_cpu_regfile.h —— 32x32 寄存器堆（x0 硬零 + WB→ID 同拍写透）
#include "ch.hpp"
#include "component.h"
#include "core/bool.h"
#include "core/mem.h"
#include "core/uint.h"
#include "core/operators.h"
#include <string>

namespace ch::ch_cpu {

using ch::core::ch_in;
using ch::core::ch_out;

using ch::core::ch_bool;
using ch::core::select;
using ch::core::ch_uint;

class ChCpuRegfile : public ch::Component {
public:
    __io(
        ch_in<ch_uint<5>> rs1{"rs1"};
        ch_in<ch_uint<5>> rs2{"rs2"};
        ch_out<ch_uint<32>> rs1_data{"rs1_data"};
        ch_out<ch_uint<32>> rs2_data{"rs2_data"};
        // WB 写口
        ch_in<ch_bool> wb_we{"wb_we"};
        ch_in<ch_uint<5>> wb_rd{"wb_rd"};
        ch_in<ch_uint<32>> wb_data{"wb_data"};
    )

    ChCpuRegfile(ch::Component *parent = nullptr, const std::string &name = "ch_cpu_regfile")
        : ch::Component(parent, name) {}
    void create_ports() override { new (io_storage_) io_type; }

    void describe() override {
        ch::core::ch_mem<ch_uint<32>, 32> mem("rf_mem");
        const ch_uint<5> r1 = io().rs1;
        const ch_uint<5> r2 = io().rs2;
        auto p1 = mem.aread(r1, "rf_r1");
        auto p2 = mem.aread(r2, "rf_r2");
        const ch_bool we = io().wb_we & (io().wb_rd != ch_uint<5>(0_d));
        mem.write(io().wb_rd, io().wb_data, we, "rf_w");

        // WB→ID 同拍写透（x0 仍硬零）
        const ch_bool bypass1 = we & (io().wb_rd == r1);
        const ch_bool bypass2 = we & (io().wb_rd == r2);
        const ch_uint<32> v1 = select(r1 == ch_uint<5>(0_d), ch_uint<32>(0_d),
                                      select(bypass1, io().wb_data, ch_uint<32>(p1.impl())));
        const ch_uint<32> v2 = select(r2 == ch_uint<5>(0_d), ch_uint<32>(0_d),
                                      select(bypass2, io().wb_data, ch_uint<32>(p2.impl())));
        io().rs1_data <<= v1;
        io().rs2_data <<= v2;
    }
};

} // namespace ch::ch_cpu
