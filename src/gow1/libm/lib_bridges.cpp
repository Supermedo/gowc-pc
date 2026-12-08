// SuperMedo God of War Collection PC - C bridges for files that still call library / scream
// functions by their fn_ placeholder names although the addresses are decompiled (so gen_stubs makes no
// stub and the call would be an undefined symbol). Drop each bridge once the caller uses the real name:
//   fn_0033972c: sdk/ps3std/xpath_ops_440.cpp (-> ps3std::xlen). Weak, so a bridge of A's own wins.
#include "gow1/libm/libm.h"
#include "gowc/types.h"
#include "sdk/ps3std/exception.h"
#include "gow1/assets/std_error.h"
#include "gow1/component/type_reader.h"
#include "gow1/assets/asset_handle.h"

namespace gowc::snd::stream {
s32 shutdown();   // 0x3f2008
}

using namespace gowc;

extern "C" {
[[gnu::weak]] void fn_0033972c(const void*) {
    ps3std::xlen();
}
}
