// 负例（ADR-096 D7 R4 / V2）：RV32I 核与前端 SW != 4 MUST 编译期拒收
#include "ch-cpu/ch_data_unit.h"
#include "ch-cpu/ch_fetch_unit.h"
int main() {
    (void)sizeof(ch::ch_cpu::ChFetchUnit<32, 4, 32, 2>);
    return 0;
}
