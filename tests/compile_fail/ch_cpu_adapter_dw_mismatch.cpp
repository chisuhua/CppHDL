// 负例（ADR-096 D2 / V2）：ChCpuAdapter DW != 8*SW MUST 编译期拒收
#include "ch-cpu/ch_cpu_adapter.h"
int main() {
    (void)sizeof(ch::ch_cpu::ChCpuAdapter<32, 4, 64, 4>);
    return 0;
}
