// 负例（ADR-096 D2 / V2）：ChCpuAdapter SW 非 2 的幂 MUST 编译期拒收
#include "ch-cpu/ch_cpu_adapter.h"
int main() {
    (void)sizeof(ch::ch_cpu::ChCpuAdapter<32, 4, 24, 3>);
    return 0;
}
