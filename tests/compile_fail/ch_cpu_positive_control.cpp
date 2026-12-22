// 正例对照（ADR-096 D2 / V2 · ADR-097 V2）：合规模板参数 + Isa 契约 MUST 编译通过
#include "ch-cpu/ch_cpu_adapter.h"
#include "ch-cpu/ch_cpu_core.h"
#include "ch-cpu/ch_data_unit.h"
#include "ch-cpu/ch_fetch_unit.h"

// 强制实例化 ChCpuCoreT<Rv32iIsa>::describe() ⇒ 覆盖全部 hook + SystemState/ExceptionUnit 契约
void force_core_contract() {
    ch::ch_cpu::ChCpuCoreT<ch::ch_cpu::Rv32iIsa> core;
    core.describe();
}

int main() {
    (void)sizeof(ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>);
    (void)sizeof(ch::ch_cpu::ChFetchUnit<32, 4, 32, 4>);
    (void)sizeof(ch::ch_cpu::ChDataUnit<32, 4, 32, 4>);
    return 0;
}
