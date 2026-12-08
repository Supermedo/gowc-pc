// SuperMedo God of War Collection PC - SDK replacement: the C++ runtime's static initializers.
//
// GOW1 links Dinkumware's C++ library (0x3184f8-0x342a34: locale facets, iostreams, std::string helpers)
// and libsupc++ (exception globals, __cxa_*). Their file-level initializers build the classic locale, the
// standard streams and a thread-local key for the exception globals. Every object they touch is internal
// to those libraries (checked with tools/who.py: only library code loads their TOC slots), and the port
// uses the host C++ runtime instead, so these initializers have nothing to do.
#include "sdk/cxxrt.h"

#include "gowc/arena.h"

namespace gowc::sdk {

// @lib gow1 00342a24 _GLOBAL__I @lib gow2 003917dc _GLOBAL__I eh_globals (thread key for __cxa_get_globals)
// @lib gow1 00342950 __static_initialization_and_destruction @lib gow2 00391708 __static_initialization_and_destruction (eh_globals)
// @lib gow1 00340ea4 _GLOBAL__I @lib gow2 0038fc5c _GLOBAL__I locale facet ids
// @lib gow1 00340d50 __static_initialization_and_destruction @lib gow2 0038fb08 __static_initialization_and_destruction (facet ids)
// @lib gow1 0033d3b0 _GLOBAL__I @lib gow2 0038c168 _GLOBAL__I locale facet ids
// @lib gow1 0033d2fc __static_initialization_and_destruction @lib gow2 0038c0b4 __static_initialization_and_destruction (facet ids)
// @lib gow1 0033c02c _GLOBAL__I @lib gow2 0038ade4 _GLOBAL__I locale facet ids
// @lib gow1 0033bea0 __static_initialization_and_destruction @lib gow2 0038ac58 __static_initialization_and_destruction (facet ids)
// @lib gow1 0033be90 _GLOBAL__I @lib gow2 0038ac48 _GLOBAL__I wide standard streams (wcin/wcout/wcerr/wclog)
// @lib gow1 0033b760 __static_initialization_and_destruction @lib gow2 0038a518 __static_initialization_and_destruction (wide streams)
// @lib gow1 0033971c _GLOBAL__I (empty)
// @lib gow1 00339718 __static_initialization_and_destruction @lib gow2 003884d0 __static_initialization_and_destruction (empty)
// @lib gow1 003372b0 _GLOBAL__I @lib gow2 00386068 _GLOBAL__I global locale
// @lib gow1 003371ac __static_initialization_and_destruction @lib gow2 00385f64 __static_initialization_and_destruction (global locale)
// @lib gow1 0033704c _GLOBAL__I @lib gow2 00385e04 _GLOBAL__I standard streams (cin/cout/cerr/clog)
// @lib gow1 00336910 __static_initialization_and_destruction @lib gow2 003856c8 __static_initialization_and_destruction (narrow streams)
// @lib gow1 0033563c __static_initialization_and_destruction @lib gow2 003843f4 __static_initialization_and_destruction (facet id)
void cxx_runtime_static_init() {}

namespace {
int g_ios_init_count = 0;    // std::ios_base::Init::_Init_cnt
int g_winit_count = 0;       // std::_Winit::_Init_cnt
}  // namespace

// @lib gow1 003361e8 std @lib gow2 00384fa0 std::ios_base::Init::Init
void ios_base_init_construct(u8* obj) {
    (void)obj;
    ++g_ios_init_count;
}

// @lib gow1 00335d98 std @lib gow2 00384b50 std::ios_base::Init::~Init
void ios_base_init_destruct(u8* obj) {
    (void)obj;
    --g_ios_init_count;
}

// @lib gow1 0033a5a4 std @lib gow2 0038935c std::_Winit::_Winit
void winit_construct(u8* obj) {
    (void)obj;
    ++g_winit_count;
}

// @lib gow1 0033abd0 std @lib gow2 00389988 std::_Winit::~_Winit
void winit_destruct(u8* obj) {
    (void)obj;
    --g_winit_count;
}

// @lib gow1 00341a70 __cxa_pure_virtual @lib gow2 00390828 __cxa_pure_virtual
void pure_virtual_called() { fatal("pure virtual function called"); }

}  // namespace gowc::sdk
