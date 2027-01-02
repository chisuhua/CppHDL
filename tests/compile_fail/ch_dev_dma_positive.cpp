// 正例对照：合法参数实例化（MAX_BURST_LEN = 1/3/16 三档 · 最小合法窗口）
#include "ch-dev/peripherals/ch_dma.h"
using GoodMbl1  = ch::ch_dev::ChDma<32, 4, 32, 4, 1, 0x1000'0000ull, 0x1000>;
using GoodMbl3  = ch::ch_dev::ChDma<32, 4, 32, 4, 3, 0x1000'0000ull, 0x1000>;
using GoodMbl16 = ch::ch_dev::ChDma<32, 4, 32, 4, 16, 0x1000'0000ull, 0x1000>;
using GoodTight = ch::ch_dev::ChDma<32, 1, 32, 4, 2, 0x2000'0000ull, 0x20>;
static_assert(sizeof(GoodMbl1) > 0);
static_assert(sizeof(GoodMbl3) > 0);
static_assert(sizeof(GoodMbl16) > 0);
static_assert(sizeof(GoodTight) > 0);
