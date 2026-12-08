// SuperMedo God of War Collection PC - decompiled GOW1: .ctors entries whose units have nothing to
// construct (the compiler still emitted an empty _GLOBAL__I_ function for each).
#include "gowc/types.h"

namespace gowc::boot {

// @gow1 0013e4e4
void empty_static_init_0013e4e4() {}
// @gow1 00171f54
void empty_static_init_00171f54() {}
// @gow1 0018b490 @gow2 00280984
void empty_static_init_0018b490() {}
// @gow1 0018f8ec @gow2 00285c34
void empty_static_init_0018f8ec() {}
// @gow1 001cb300
void empty_static_init_001cb300() {}
// @gow1 001d87e4 @gow2 002d16b8
void empty_static_init_001d87e4() {}
// @gow1 00273484 @gow2 0032779c
void empty_static_init_00273484() {}

// units whose __static_initialization_and_destruction_0 has an empty body
// @gow1 00197700 @gow2 0028c170 @gow2 0028c174
static void empty_init_and_destruction_00197700(int, int) {}
// @gow1 00197704
void empty_static_init_00197704() { empty_init_and_destruction_00197700(1, 0xffff); }
// @gow1 001a8b3c @gow2 0029ee70
static void empty_init_and_destruction_001a8b3c(int, int) {}
// @gow1 001a8b40 @gow2 0029ee74 @gow2 002b07cc
void empty_static_init_001a8b40() { empty_init_and_destruction_001a8b3c(1, 0xffff); }
// @gow1 0021bbb8 @gow2 0016d8b8
static void empty_init_and_destruction_0021bbb8(int, int) {}
// @gow1 0021bbbc @gow2 0016d8bc
void empty_static_init_0021bbbc() { empty_init_and_destruction_0021bbb8(1, 0xffff); }
// @gow1 003ed544 @gow2 00457814
static void empty_init_and_destruction_003ed544(int, int) {}
// @gow1 003ed548 @gow2 003884d4 @gow2 00457818
void empty_static_init_003ed548() { empty_init_and_destruction_003ed544(1, 0xffff); }

}  // namespace gowc::boot
