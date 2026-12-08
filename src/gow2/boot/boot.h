// SuperMedo God of War Collection PC - GOW2 boot: what runs before main(), and main().
//
// GOW2.self (BCUS98229 USRDIR/GOW2.self; decrypted copy work/bin/GOW2.elf): entry descriptor 0x519570 ->
// code 0x10230 (crt0, the same SDK code as GOW1's), TOC (r2) 0x541128. The C runtime 0x10354 runs the .ctors
// table 0x510004-0x5102a4 backwards (static_init.cpp), then main() 0x25c444 (near GOW1's 0x16670c).
#pragma once
#include "gowc/types.h"

namespace gowc::boot {

void run_static_initializers();   // the PS3 .ctors table, in its run order (static_init.cpp)

}  // namespace gowc::boot
