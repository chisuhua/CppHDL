// 负例：MAX_BURST_LEN == 17 ⇒ 固定诊断 token `ch_dev_width_violation`
#include "ch-dev/peripherals/ch_dma.h"
using Bad = ch::ch_dev::ChDma<32, 4, 32, 4, 17, 0x1000'0000ull, 0x1000>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");
