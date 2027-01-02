// 负例：窗口不对齐 ⇒ 固定诊断 token `ch_dev_window_violation`
#include "ch-dev/peripherals/ch_dma.h"
using Bad = ch::ch_dev::ChDma<32, 4, 32, 4, 4, 0x1000'0008ull, 0x1000>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");
