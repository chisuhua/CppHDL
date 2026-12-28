#ifndef CH_HPP
#define CH_HPP

// --- Core (dependencies first) ---
#include "core/context.h" // Define context (depends on types.h)
#include "core/lnodeimpl.h"    // Define base lnodeimpl (depends on context.h/types.h)
#include "ast/ast_nodes.h"    // Define specific nodes (depends on lnodeimpl.h/context.h/types.h)
#include "device.h"       // Define ch_device (depends on component.h, core/deviceimpl.h)
#include "component.h"    // Define Component base class
#include "module.h"    // Define Component base class
#include "core/literal.h" // Define ch_literal and literal operators (_d, _b, _h, _o)

// --- Hardware Primitives ---
#include "core/traits.h"   // Include first as others depend on lnode/get_lnode (depends on lnodeimpl.h)
#include "core/lnode.h"   // Include first as others depend on lnode/get_lnode (depends on lnodeimpl.h)
#include "utils/logger.h"  // Define __io, __in, __out macros (defines the macros used by io.h and user code)
#include "core/io.h"      // Define ch_logic_in/out (depends on logic.h, lnodeimpl.h, macros.h for type aliases)
#include "core/reg.h"     // Define ch_reg (depends on logic.h, bitbase.h, lnodeimpl.h, ast_nodes.h if regimpl is used directly)
#include "core/mem.h"     // Define ch_reg (depends on logic.h, bitbase.h, lnodeimpl.h, ast_nodes.h if regimpl is used directly)
#include "core/operators.h" // Define ch_uint, operators (depends on logic.h, lnodeimpl.h)

// --- Simulation (when ready) ---



#endif // CH_HPP
