#include "ch-verif/ch_verif.h"
using namespace ch::ch_verif;
using ch::interconnect::canonical::MemMappedMasterPorts;
using ch::interconnect::canonical::MemMappedSlavePorts;

// 负例：Driver 只收 MemMappedMasterPorts 面，误传 SlavePorts ⇒ 编译失败
void bad_driver(ch::Simulator &sim, MemMappedSlavePorts<32, 1, 32, 4> &s) {
    MemMappedDriver<32, 1, 32, 4> d(sim, s);
    (void)d;
}

// 负例：Responder 只收 MemMappedSlavePorts 面，误传 MasterPorts ⇒ 编译失败
void bad_responder(ch::Simulator &sim, MemMappedMasterPorts<32, 1, 32, 4> &m) {
    MemMappedResponder<32, 1, 32, 4> r(sim, m);
    (void)r;
}

int main() { return 0; }
