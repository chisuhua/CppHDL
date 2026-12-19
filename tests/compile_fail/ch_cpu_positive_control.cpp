// 正例对照（ADR-096 D2 / V2）：合规模板参数 MUST 编译通过
#include "ch-cpu/ch_cpu_adapter.h"
#include "ch-cpu/ch_data_unit.h"
#include "ch-cpu/ch_fetch_unit.h"
int main() {
    (void)sizeof(ch::ch_cpu::ChCpuAdapter<32, 4, 32, 4>);
    (void)sizeof(ch::ch_cpu::ChFetchUnit<32, 4, 32, 4>);
    (void)sizeof(ch::ch_cpu::ChDataUnit<32, 4, 32, 4>);
    return 0;
}
