// 负例：DATA_WIDTH ∉ {8,32} ⇒ `ch_dev_spi_width_violation`
#include "ch-dev/peripherals/ch_spi.h"
using Bad = ch::ch_dev::ChSpi<32, 4, 32, 4, 0x1000'0000ull, 0x1000, 16, 16>;
static_assert(sizeof(Bad) > 0, "instantiation must fail");
