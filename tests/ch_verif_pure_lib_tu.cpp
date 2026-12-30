// tests/ch_verif_pure_lib_tu.cpp
//
// ch-verif 纯库编译目标（ADR-104 · V10 · 契约详文 §7 C3）：
// 源码只 include `ch-verif/**` 公共头 ⇒ 其编译器 `.d` 闭包是 C3 判据的扫描对象。
#include "ch-verif/ch_verif.h"
