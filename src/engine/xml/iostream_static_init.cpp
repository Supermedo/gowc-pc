// SuperMedo God of War Collection PC - decompiled: the <iostream> objects (ios_base::Init, _Winit) of the
// TinyXML units, constructed by their static initializers. GOW1 and GOW2 share this code; moved verbatim from
// src/gow1/xml/tinyxml_doc.cpp and tinyxmlparser.cpp.
#include "gowc/types.h"
#include "sdk/cxxrt.h"

extern "C" {
extern gowc::u8 g_008106ac;   // tinyxml.cpp's ios_base::Init object
extern gowc::u8 g_008106ad;   // tinyxml.cpp's _Winit object
extern gowc::u8 g_008106ae;   // tinyxmlparser.cpp's ios_base::Init object
extern gowc::u8 g_008106af;   // tinyxmlparser.cpp's _Winit object
}

namespace gowc::xml {

// The <iostream> objects of tinyxml.cpp
// @gow1 00301034 @gow2 00351eec
void static_init_and_destruction_tinyxml(int initialize, int priority) {
    if (initialize == 1) {
        if (priority == 0xffff) {
            ::gowc::sdk::ios_base_init_construct(&g_008106ac);
            ::gowc::sdk::winit_construct(&g_008106ad);
        }
    } else if (initialize == 0 && priority == 0xffff) {
        ::gowc::sdk::winit_destruct(&g_008106ad);
        ::gowc::sdk::ios_base_init_destruct(&g_008106ac);
    }
}

// @gow1 003010ec @gow2 00351fa4
void tinyxml_static_init() { static_init_and_destruction_tinyxml(1, 0xffff); }

// @gow1 003010dc @gow2 00351f94
void tinyxml_static_term() { static_init_and_destruction_tinyxml(0, 0xffff); }

// @gow1 00307480 @gow2 00358338
void static_init_and_destruction_parser(int initialize, int priority) {
    if (initialize == 1) {
        if (priority == 0xffff) {
            ::gowc::sdk::ios_base_init_construct(&g_008106ae);
            ::gowc::sdk::winit_construct(&g_008106af);
        }
    } else if (initialize == 0 && priority == 0xffff) {
        ::gowc::sdk::winit_destruct(&g_008106af);
        ::gowc::sdk::ios_base_init_destruct(&g_008106ae);
    }
}

// @gow1 00307538 @gow2 003583f0
void tinyxmlparser_static_init() { static_init_and_destruction_parser(1, 0xffff); }

// @gow1 00307528 @gow2 003583e0
void tinyxmlparser_static_term() { static_init_and_destruction_parser(0, 0xffff); }

}  // namespace gowc::xml
