// SuperMedo God of War Collection PC - remaining locale/facet/stream bodies to end of ps3std range.
// Static inits / classic facets are superseded by host C++ (see sdk/cxxrt.cpp); stubs keep address order.
#include <cstring>

#include "gowc/types.h"
#include "sdk/ps3std/alloc.h"
#include "sdk/ps3std/exception.h"

namespace gowc::assets {
extern const ps3std::ExceptionVt g_bad_alloc_vt;   // 0x4d7e00
}

namespace gowc::ps3std {

exception g_nomem_a;   // @gow1 00811c88 @gow2 0083b1f8
exception g_nomem_b;   // @gow1 00811c8c

// The rest of this range is Dinkumware library code nothing in GOW1 reaches (who.py: callers only inside
// the cluster, no vtable or data reference from game code): the named-locale builders and the facets the
// "C"-only PS3 library never instantiates for the game. The host C++ runtime stands in for the exception
// support (__cxa_* / __gxx_*): the port is built with host exceptions and the PS3 build had them disabled.
// @lib gow1 00338db4 std @lib gow2 00387b6c std::locale::_Locimp::_Makeloc helper (named locales; unreachable)
// @lib gow1 0033c03c std @lib gow2 0038adf4 std::locale::_Locimp::_Makexloc (named locales; unreachable)
void named_locale_builders_replaced() {}

// atexit destructors of two function-local static bad_alloc objects (0x811c88, 0x811c8c) the
// _Makeloc helpers throw on allocation failure: their vtable, then ~exception
// @gow1 0033d3c0 @gow2 0038c178
void static_nomem_a_destruct() {
    g_nomem_a.vt = &assets::g_bad_alloc_vt;
    exception_destruct(&g_nomem_a);
}

// @gow1 0033d3f4 @gow2 0038c1ac
void static_nomem_b_destruct() {
    g_nomem_b.vt = &assets::g_bad_alloc_vt;
    exception_destruct(&g_nomem_b);
}

// @lib gow1 0033d424 std @lib gow2 0038c1dc std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 0033d828 std @lib gow2 0038c5e0 std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 0033da44 std @lib gow2 0038c7fc std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 0033dc94 std @lib gow2 0038ca4c std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 0033e0c4 std @lib gow2 0038ce7c std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 0033e2e0 std @lib gow2 0038d098 std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 0033ec18 std @lib gow2 0038d9d0 std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 0033ee54 std @lib gow2 0038dc0c std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 0033f114 std @lib gow2 0038decc std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 0033f350 std @lib gow2 0038e108 std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 0033fa00 std @lib gow2 0038e7b8 std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 00340088 std @lib gow2 0038ee40 std library locale member (GOW2 has its cold part inline) (not identified; reached only from inside this cluster)
// @lib gow1 00340418 std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 003405bc std @lib gow2 0038f374 std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 00340ae8 std @lib gow2 0038f8a0 std library locale member (not identified; reached only from inside this cluster)
// @lib gow1 00340c1c std @lib gow2 0038f9d4 std library locale member (not identified; reached only from inside this cluster)
void unreachable_facets_replaced() {}

// @lib gow1 00340eb4 facet @lib gow2 0038fc6c facet id statics init body (the _GLOBAL__I wrapper is @lib too)

// __cxa / eh helpers past pure_virtual.
// @lib gow1 00341a84 cxa_allocate @lib gow2 0039083c cxa_allocate (host C++ runtime)
// @lib gow1 00341abc cxa_free @lib gow2 00390874 cxa_free (host C++ runtime)
// @lib gow1 00341b14 cxa_get_globals @lib gow2 003908cc cxa_get_globals (host C++ runtime)
// @lib gow1 00341bf0 cxa_get_globals_fast @lib gow2 003909a8 cxa_get_globals_fast (host C++ runtime)
// @lib gow1 00341df4 cxa_throw @lib gow2 00390bac cxa_throw (host C++ runtime)
// @lib gow1 00341ec0 cxa_rethrow @lib gow2 00390c78 cxa_rethrow (host C++ runtime)
// @lib gow1 00341f70 cxa_begin_catch @lib gow2 00390d28 cxa_begin_catch (host C++ runtime)
// @lib gow1 003420b4 cxa_end_catch @lib gow2 00390e6c cxa_end_catch (host C++ runtime)
// @lib gow1 003420e8 cxa_get_exception_ptr @lib gow2 00390ea0 cxa_get_exception_ptr (host C++ runtime)
// @lib gow1 00342670 gxx_call_terminate @lib gow2 00391428 gxx_call_terminate (host C++ runtime)
// @lib gow1 0034269c gxx_call_unexpected @lib gow2 00391454 gxx_call_unexpected (host C++ runtime)
// @lib gow1 003426c8 gxx_get_terminate @lib gow2 00391480 gxx_get_terminate (host C++ runtime)
// @lib gow1 00342704 gxx_set_terminate @lib gow2 003914bc gxx_set_terminate (host C++ runtime)
// @lib gow1 00342804 gxx_set_unexpected @lib gow2 003915bc gxx_set_unexpected (host C++ runtime)
// @lib gow1 00342a70 __cxa_get_globals_fast @lib gow2 00391828 __cxa_get_globals_fast (host C++ runtime: the eh globals, per thread or static)
// @lib gow1 00342ab8 __cxa_get_globals @lib gow2 00391870 __cxa_get_globals (host C++ runtime: made on first use with malloc + setspecific)
// @lib gow1 003428d0 eh_globals_entry @lib gow2 00391688 eh_globals_entry (host C++ runtime)
// @lib gow1 003428e0 eh_globals_get @lib gow2 00391698 eh_globals_get (host C++ runtime)
// @lib gow1 00342a14 eh_globals_init_entry @lib gow2 003917cc eh_globals_init_entry (host C++ runtime)
// @lib gow1 00342a34 eh @lib gow2 003917ec eh support tail (host C++ runtime)
void eh_support_replaced() {}
}  // namespace gowc::ps3std

