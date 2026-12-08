// SuperMedo God of War Collection PC - mbrtowc / UTF-8 decode (0x330ca4) + trampoline.
#include <cstring>
#include <cwchar>

#include "gowc/types.h"

namespace gowc::ps3std {

// mbstate-ish blob used by Dinkumware (partial UTF-8 accumulator).
struct MbState {
    u32 acc;
    u16 have;
    u16 want;
};

// @lib gow1 00330ca4 mbrtowc @lib gow2 0037fa5c mbrtowc
s32 mbrtowc_f(wchar_t* pc, const char* s, u32 n, MbState* st, void* /*codecvt*/) {
    static MbState local{};
    if (!st) st = &local;
    if (!s) {
        st->acc = 0;
        st->have = 0;
        st->want = 0;
        return 0;
    }
    std::mbstate_t host{};
    std::memset(&host, 0, sizeof(host));
    wchar_t tmp = 0;
    wchar_t* out = pc ? pc : &tmp;
    std::size_t r = std::mbrtowc(out, s, n ? n : 1, &host);
    if (r == std::size_t(-1) || r == std::size_t(-2)) return -1;
    return s32(r);
}

// 12-byte trampoline into mbrtowc.
// @lib gow1 00331000 mbrtowc @lib gow2 0037fdb8 mbrtowc
s32 mbrtowc_entry(wchar_t* pc, const char* s, u32 n, MbState* st, void* cvt) {
    return mbrtowc_f(pc, s, n, st, cvt);
}

}  // namespace gowc::ps3std

extern "C" {
gowc::s32 fn_00330ca4(wchar_t* pc, const char* s, gowc::u32 n, void* st, void* cvt) {
    return gowc::ps3std::mbrtowc_f(pc, s, n, static_cast<gowc::ps3std::MbState*>(st), cvt);
}
gowc::s32 fn_00331000(wchar_t* pc, const char* s, gowc::u32 n, void* st, void* cvt) {
    return gowc::ps3std::mbrtowc_entry(pc, s, n, static_cast<gowc::ps3std::MbState*>(st), cvt);
}
}
