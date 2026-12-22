// tests/compile_fail/ch_cpu_isa_missing_system_state.cpp
// 负例（ADR-097 V2）：Isa 缺 SystemState MUST 编译期失败（固定 token: SystemState）
#include "ch-cpu/ch_cpu_core.h"

namespace {
struct BadIsa : ch::ch_cpu::Rv32iIsa {
private:
    using SystemState = ch::ch_cpu::Rv32iIsa::SystemState;  // 隐藏基类组件类型 ⇒ 不可访问
public:
    // 覆写 make_if_id 以消除继承 Rv32iIsa 带来的 IfIdPayloadT 类型噪声（保持单一失败点）
    static ch::ch_cpu::IfIdPayloadT<BadIsa> make_if_id(ch::core::ch_uint<32> pc,
                                                       ch::core::ch_uint<32> rdata) {
        ch::ch_cpu::IfIdPayloadT<BadIsa> p;
        p.pc = pc;
        p.instr = rdata;
        return p;
    }
};
}  // namespace

void force_instantiate() {
    ch::ch_cpu::ChCpuCoreT<BadIsa> core;
    core.describe();
}
