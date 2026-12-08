// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath (0x307548..0x3184f8), the static
// initializers of its nine translation units.
//
// Each file includes <iostream>, so each has its own ios_base::Init and _Winit objects (one byte each) that
// __static_initialization_and_destruction_0(initialize, priority) constructs (initialize == 1) or destroys
// (initialize == 0) for priority 0xffff; the _GLOBAL__I_ / _GLOBAL__D_ wrappers are the .ctors / .dtors
// entries. File names from the strings each unit uses where there are any.
#include "gowc/types.h"
#include "sdk/cxxrt.h"

extern "C" {
extern gowc::u8 g_008106b0, g_008106b1, g_008106b2, g_008106b3, g_008106b4, g_008106b5, g_008106b6,
    g_008106b7, g_008106b8, g_008106b9, g_008106ba, g_008106bb, g_008106bc, g_008106bd, g_008106be,
    g_008106bf, g_008106c0, g_008106c1;
}

namespace gowc::xpath {

// the body every unit's __static_initialization_and_destruction_0 has, with its own two objects
static void iostream_objects(int initialize, int priority, u8* init, u8* winit) {
    if (initialize == 1) {
        if (priority == 0xffff) {
            ::gowc::sdk::ios_base_init_construct(init);
            ::gowc::sdk::winit_construct(winit);
        }
    } else if (initialize == 0 && priority == 0xffff) {
        ::gowc::sdk::winit_destruct(winit);
        ::gowc::sdk::ios_base_init_destruct(init);
    }
}

// unit 132: xpath_processor (the XPath functions: count, position(), ceiling, string-length, ...)
// @gow1 0030f3dc @gow2 00360294
static void processor_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106b0, &g_008106b1); }
// @gow1 0030f494 @gow2 0036034c
void processor_static_init() { processor_init_and_destruction(1, 0xffff); }
// @gow1 0030f484 @gow2 0036033c
void processor_static_term() { processor_init_and_destruction(0, 0xffff); }

// unit 133
// @gow1 00311428 @gow2 003622e0
static void unit133_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106b2, &g_008106b3); }
// @gow1 003114e0 @gow2 00362398
void unit133_static_init() { unit133_init_and_destruction(1, 0xffff); }
// @gow1 003114d0 @gow2 00362388
void unit133_static_term() { unit133_init_and_destruction(0, 0xffff); }

// unit 134
// @gow1 003117b8 @gow2 00362670
static void unit134_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106b4, &g_008106b5); }
// @gow1 00311870 @gow2 00362728
void unit134_static_init() { unit134_init_and_destruction(1, 0xffff); }
// @gow1 00311860 @gow2 00362718
void unit134_static_term() { unit134_init_and_destruction(0, 0xffff); }

// unit 135: xpath_stream (the grammar's "main level")
// @gow1 00314cec @gow2 003651c4
static void stream_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106b6, &g_008106b7); }
// @gow1 00314da4 @gow2 0036527c
void stream_static_init() { stream_init_and_destruction(1, 0xffff); }
// @gow1 00314d94 @gow2 0036526c
void stream_static_term() { stream_init_and_destruction(0, 0xffff); }

// unit 136: lex_util / tokenlist (symbol class names: base char, extender, semi colon, ...)
// @gow1 00315fc0 @gow2 00366498
static void lex_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106b8, &g_008106b9); }
// @gow1 00316078 @gow2 00366550
void lex_static_init() { lex_init_and_destruction(1, 0xffff); }
// @gow1 00316068 @gow2 00366540
void lex_static_term() { lex_init_and_destruction(0, 0xffff); }

// unit 137: node_set ("-- start node set (%d items) --")
// @gow1 003178c0 @gow2 00367d98
static void node_set_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106ba, &g_008106bb); }
// @gow1 00317978 @gow2 00367e50
void node_set_static_init() { node_set_init_and_destruction(1, 0xffff); }
// @gow1 00317968 @gow2 00367e40
void node_set_static_term() { node_set_init_and_destruction(0, 0xffff); }

// unit 138
// @gow1 00317988 @gow2 00367e60
static void unit138_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106bc, &g_008106bd); }
// @gow1 00317a40 @gow2 00367f18
void unit138_static_init() { unit138_init_and_destruction(1, 0xffff); }
// @gow1 00317a30 @gow2 00367f08
void unit138_static_term() { unit138_init_and_destruction(0, 0xffff); }

// unit 139
// @gow1 00317e10 @gow2 003682e8
static void unit139_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106be, &g_008106bf); }
// @gow1 00317ec8 @gow2 003683a0
void unit139_static_init() { unit139_init_and_destruction(1, 0xffff); }
// @gow1 00317eb8 @gow2 00368390
void unit139_static_term() { unit139_init_and_destruction(0, 0xffff); }

// unit 140
// @gow1 00318430 @gow2 00368908
static void unit140_init_and_destruction(int i, int p) { iostream_objects(i, p, &g_008106c0, &g_008106c1); }
// @gow1 003184e8 @gow2 003689c0
void unit140_static_init() { unit140_init_and_destruction(1, 0xffff); }
// @gow1 003184d8 @gow2 003689b0
void unit140_static_term() { unit140_init_and_destruction(0, 0xffff); }

}  // namespace gowc::xpath
