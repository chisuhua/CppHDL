// 正例对照：批 2 新协议适配器与守卫的合规用法 MUST 编译通过
#include "interconnect/proto/wishbone_classic/wishbone_classic_adapter.h"
#include "interconnect/proto/wishbone_pipelined/wishbone_pipelined_adapter.h"
#include "interconnect/proto/ahb_lite/ahb_lite_adapter.h"
#include "interconnect/proto/avalon_mm/avalon_mm_adapter.h"
#include "interconnect/proto/tilelink_ul/tilelink_ul_adapter.h"
#include "interconnect/proto/tilelink_uh/tilelink_uh_adapter.h"
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;
int main() {
    (void)sizeof(WishboneClassicAdapter<32, 32, 4>);
    (void)sizeof(WishbonePipelinedAdapter<32, 32, 4>);
    (void)sizeof(AhbLiteAdapter<32, 32, 4>);
    (void)sizeof(AvalonMmAdapter<32, 32, 4>);
    (void)sizeof(TileLinkUlAdapter<32, 4, 32, 4>);
    (void)sizeof(TileLinkUhAdapter<32, 4, 32, 4>);
    (void)MemMappedBurstSupport<false, true>::ok;
    return 0;
}
