// 正例对照：新协议适配器与契约守卫的合规用法 MUST 编译通过
#include "interconnect/proto/axi4_full/axi4_full_adapter.h"
#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"
#include "interconnect/proto/apb/apb_adapter.h"
using namespace ch::interconnect;
using namespace ch::interconnect::canonical;
using namespace ch::interconnect::proto;
int main() {
    using FMP = Axi4FullMasterPorts<32, 4, 32, 4>;
    using FSP = Axi4FullSlavePorts<32, 4, 32, 4>;
    (void)Axi4FullPortContract<FMP>::ok;
    (void)Axi4FullPortContract<FSP>::ok;
    (void)MemMappedBurstSupport<false, true>::ok;
    using L = Axi4LiteAdapter<32, 32, 4>;
    using A = ApbAdapter<32, 32, 4>;
    (void)sizeof(L);
    (void)sizeof(A);
    return 0;
}
