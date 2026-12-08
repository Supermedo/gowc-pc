// SuperMedo God of War Collection PC - decompiled GOW1: Dinkumware iostream / locale instantiations emitted
// with TinyXML (see iostream.h). The out-of-line pieces of the library they call (ios_base, _Lockit,
// locale::_Getfacet, _Locinfo, _Mutex) are in sdk/ps3std.
#include "gow1/xml/iostream.h"

#include <cstdio>
#include <cstring>

#include "gow1/assets/c_ctype.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"
#include "sdk/ps3std/ios_base.h"
#include "sdk/ps3std/locale.h"

// the C library pieces this code calls that are not part of the locale core (sdk/ps3std)
namespace gowc::ps3std {
void* mbstate_tls();   // 0x320e04 _Getcvt, part 1
void* wctomb_tls();    // 0x323510 _Getcvt, part 2
}  // namespace gowc::ps3std

extern "C" {
// facet ids and cached facets (template statics) and the C library's position/state constants
extern gowc::be<gowc::u32> g_00811a2c;   // ctype<char>::id
extern gowc::be<gowc::u32> g_00924bc4;   // numpunct<char>::id
extern gowc::be<gowc::u32> g_00924bd0;   // _Facetptr<ctype<char>>::_Psave
extern gowc::be<gowc::u32> g_00924bd8;   // _Facetptr<numpunct<char>>::_Psave
extern gowc::be<gowc::u32> g_00924bc0;   // num_put<char>::id
extern gowc::be<gowc::u32> g_00924bd4;   // _Facetptr<num_put<char>>::_Psave
extern gowc::u8 g_008117e0[];            // _Fpz (fpos_t 0)
extern gowc::u8 g_00924bc8[];            // _Stinit (initial _Mbstatet)
}

namespace gowc::xml {

namespace {

constexpr s32 kEof = -1;
constexpr s32 kBadOff = -1;   // _BADOFF (0x47b288)

// ---- small inline library pieces

void lockit() { ps3std::lock_stdio_slot(0); }
void unlockit() { ps3std::unlock_stdio_slot(0); }

void facet_incref(Facet* f) {
    lockit();
    if (s32(f->refs) != -1) f->refs = s32(f->refs) + 1;
    unlockit();
}

// _Decref, then delete through the deleting destructor when the count reaches 0 (-1 = static, 0 stays)
void facet_release(Facet* f) {
    lockit();
    s32 refs = f->refs;
    if (u32(refs - 1) < 0xfffffffeu) {
        refs -= 1;
        f->refs = refs;
    }
    if (refs == 0) {
        unlockit();
        static_cast<const FacetVt*>(f->vt.get())->destroy(f);
    } else {
        unlockit();
    }
}

// locale::id::operator size_t(): the first use takes the next id
u32 facet_id(be<u32>* id) {
    if (u32(*id) == 0) {
        lockit();
        if (u32(*id) == 0) {
            ps3std::g_locale_id_cnt = u32(ps3std::g_locale_id_cnt) + 1;
            *id = u32(ps3std::g_locale_id_cnt);
        }
        unlockit();
    }
    return *id;
}

// fpos(off)
StreamPos* make_pos(StreamPos* ret, s32 off) {
    ret->off = off;
    std::memcpy(ret->fpos, g_008117e0, sizeof(ret->fpos));
    std::memcpy(ret->mystate, g_00924bc8, sizeof(ret->mystate));
    return ret;
}

// streambuf accessors (eback/gptr/egptr, pbase/pptr/epptr)
char* eback(const Streambuf* sb) { return sb->igfirst->get(); }
char* gptr(const Streambuf* sb) { return sb->ignext->get(); }
char* egptr(const Streambuf* sb) { return sb->igend->get(); }
char* pbase(const Streambuf* sb) { return sb->ipfirst->get(); }
char* pptr(const Streambuf* sb) { return sb->ipnext->get(); }
char* epptr(const Streambuf* sb) { return sb->ipend->get(); }

// gbump(n): the get pointer and both get counters move
void gbump(Streambuf* sb, s32 n) {
    *sb->ignext = gptr(sb) + n;
    *sb->igcount = s64(*sb->igcount) + n;
    *sb->igcount2 = s64(*sb->igcount2) + n;
}

// sputc(c), inlined everywhere: straight into the put area while it has room
s32 sputc(Streambuf* sb, char c) {
    char* p = pptr(sb);
    if (p && epptr(sb) - p > 0) {
        *sb->ipnext = p + 1;
        *p = c;
        return u8(c);
    }
    return sb->vt->overflow(sb, u8(c));
}

// *ostreambuf_iterator = c
void iter_put(OStreambufIter* it, char c) {
    if (!it->sb || sputc(it->sb, c) == kEof) it->failed = 1;
}

// ---- ostream::sentry (inlined into the inserters)

// _Sentry_base locks the buffer; sentry flushes the tied stream; ok = good()
bool sentry_enter(OStream* os) {
    Ios* ios = stream_ios_of(os);
    if (Streambuf* sb = ios->strbuf) sb->vt->lock(sb);
    if (u32(ios->state) == 0) {
        if (OStream* tie = ios->tiestr) {
            // tie()->flush()
            Ios* tios = stream_ios_of(tie);
            if ((u32(tios->state) & (kIosBadbit | kIosFailbit)) == 0) {
                Streambuf* tsb = tios->strbuf;
                if (tsb->vt->sync(tsb) == kEof) ps3std::ios_clear(reinterpret_cast<ps3std::IosBase*>(tios), u32(tios->state) | kIosBadbit, false);
            }
        }
    }
    return u32(stream_ios_of(os)->state) == 0;
}

// ~sentry: _Osfx (unitbuf flush), then ~_Sentry_base unlocks the buffer
void sentry_leave(OStream* os) {
    Ios* ios = stream_ios_of(os);
    if ((u32(ios->fmtfl) & kIosUnitbuf) && (u32(ios->state) & (kIosBadbit | kIosFailbit)) == 0) {
        Streambuf* sb = ios->strbuf;
        if (sb->vt->sync(sb) == kEof) ps3std::ios_clear(reinterpret_cast<ps3std::IosBase*>(ios), u32(ios->state) | kIosBadbit, false);
    }
    ios = stream_ios_of(os);
    if (Streambuf* sb = ios->strbuf) sb->vt->unlock(sb);
}

// os.rdbuf()->sputc(os.fill()) pad times; false when a write failed
bool put_fill(OStream* os, u32& pad) {
    while (pad != 0) {
        Ios* ios = stream_ios_of(os);
        if (sputc(ios->strbuf, ios->fillch) == kEof) return false;
        --pad;
    }
    return true;
}


}  // namespace

void facet_destruct(Facet* self);
void facet_destroy(Facet* self);
void ctype_base_destruct(Facet* self);
void ctype_base_destroy(Facet* self);
void stringbuf_destroy(Streambuf* self);

// ---------------------------------------------------------------------------------------------- locale::facet

const FacetVt g_facet_vt = {   // @gow1 004d9fc0 @gow2 00518b78
    facet_destruct, facet_destroy,
};

// ~facet()
// @gow1 0043c1c4 @gow2 0048155c @gow1 0043d118 @gow2 004824b0
void facet_destruct(Facet* self) { self->vt = &g_facet_vt; }

// @gow1 0043c194 @gow2 0048152c @gow1 0043d0e8 @gow2 00482480
void facet_destroy(Facet* self) {
    self->vt = &g_facet_vt;
    mem::free_checked(self);
}

// ctype_base: nothing of its own
const FacetVt g_ctype_base_vt = {   // @gow1 004d9fb0 @gow2 00518b68
    ctype_base_destruct, ctype_base_destroy,
};

// @gow1 0043d1ec @gow2 00482584 @gow2 0048c3f4 @gow2 004925b4 @gow2 004926a0 @gow2 004926dc @gow2 00492718 @gow2 00492754 @gow2 00492790 @gow2 00492840 @gow2 00492890 @gow2 004928cc @gow2 004a7780 @gow2 004ad9d0 @gow2 004ada0c @gow2 004ada48 @gow2 004ada84
void ctype_base_destruct(Facet* self) { self->vt = &g_facet_vt; }

// @gow1 0043d1bc @gow2 00482554 @gow2 0048c3c4 @gow2 004925c0 @gow2 00492670 @gow2 004926ac @gow2 004926e8 @gow2 00492724 @gow2 00492760 @gow2 00492810 @gow2 00492860 @gow2 0049289c @gow2 004a7750 @gow2 004ad9a0 @gow2 004ad9dc @gow2 004ada18 @gow2 004ada54
void ctype_base_destroy(Facet* self) {
    self->vt = &g_facet_vt;
    mem::free_checked(self);
}

// ~locale(): drop the reference to the implementation
// @gow1 0043c324 @gow2 004816bc
void locale_destruct(Locale* self) {
    if (Facet* imp = self->ptr) facet_release(imp);
}

// ---------------------------------------------------------------------------------------------- ctype<char>

// @gow1 0043bfc0 @gow2 00481358
char ctype_do_tolower_c(const Ctype* self, char c) { return char(s16(self->tolotab.get()[u8(c)])); }

// @gow1 0043cb90 @gow2 00481f28
const char* ctype_do_tolower_r(const Ctype* self, char* first, const char* last) {
    for (; first != last; ++first) *first = char(s16(self->tolotab.get()[u8(*first)]));
    return last;
}

// @gow1 0043cb70 @gow2 00481f08
char ctype_do_toupper_c(const Ctype* self, char c) { return char(s16(self->touptab.get()[u8(c)])); }

// @gow1 0043bfe0 @gow2 00481378
const char* ctype_do_toupper_r(const Ctype* self, char* first, const char* last) {
    for (; first != last; ++first) *first = char(s16(self->touptab.get()[u8(*first)]));
    return last;
}

// @gow1 0043c030 @gow2 004813c8
char ctype_do_widen_c(const Ctype*, char c) { return c; }

// @gow1 0043c214 @gow2 004815ac
const char* ctype_do_widen_r(const Ctype*, const char* first, const char* last, char* dest) {
    std::memcpy(dest, first, u32(last - first));
    return last;
}

// @gow1 0043c038 @gow2 004813d0
char ctype_do_narrow_c(const Ctype*, char c, char) { return c; }

// @gow1 0043c1d0 @gow2 00481568
const char* ctype_do_narrow_r(const Ctype*, const char* first, const char* last, char, char* dest) {
    std::memcpy(dest, first, u32(last - first));
    return last;
}

// _Tidy(): the table is the facet's own only when _Delfl says so
static void ctype_tidy(Ctype* self) {
    if (s32(self->delfl) > 0) {
        sdk::free(const_cast<be<s16>*>(self->table.get()));
    } else if (s32(self->delfl) != 0 && self->table) {
        mem::free_checked(const_cast<be<s16>*>(self->table.get()));
    }
}

void ctype_destruct(Facet* self);
void ctype_destroy(Facet* self);

const CtypeVt g_ctype_vt = {   // @gow1 004d9f80 @gow2 00518b38
    {ctype_destruct, ctype_destroy},
    ctype_do_tolower_c, ctype_do_tolower_r, ctype_do_toupper_c, ctype_do_toupper_r,
    ctype_do_widen_c,   ctype_do_widen_r,   ctype_do_narrow_c,  ctype_do_narrow_r,
};

// @gow1 0043d318 @gow2 004826b0
void ctype_destruct(Facet* self) {
    auto* c = static_cast<Ctype*>(self);
    c->vt = &g_ctype_vt;
    ctype_tidy(c);
    c->vt = &g_facet_vt;
}

// @gow1 0043d278 @gow2 00482610
void ctype_destroy(Facet* self) {
    auto* c = static_cast<Ctype*>(self);
    c->vt = &g_ctype_vt;
    ctype_tidy(c);
    c->vt = &g_facet_vt;
    mem::free_checked(c);
}

// use_facet<ctype<char>>(loc), inlined into the ostringstream constructor
static const Ctype* use_ctype(const Locale* loc) {
    lockit();
    Facet* psave = ptr<Facet>(g_00924bd0);
    u32 id = facet_id(&g_00811a2c);
    auto* pf = reinterpret_cast<Facet*>(ps3std::locale_getfacet(reinterpret_cast<const ps3std::Locale*>(loc), id));
    if (!pf) {
        if (psave) {
            pf = psave;
        } else {
            // _Getcat: new ctype<char>(_Locinfo("C"), 0, false) with the C library's tables
            auto* c = static_cast<Ctype*>(mem::alloc(sizeof(Ctype)));
            c->vt = &g_ctype_base_vt;
            c->refs = 0;
            c->vt = &g_ctype_vt;
            alignas(ps3std::Locinfo) u8 info_mem[sizeof(ps3std::Locinfo)];
            auto* info = ps3std::locinfo_construct(reinterpret_cast<ps3std::Locinfo*>(info_mem), "C");
            c->delfl = 0;
            c->table = &ps3std::g_c_tables.ctype[1];
            c->touptab = &ps3std::g_c_tables.upper[1];
            c->tolotab = &ps3std::g_c_tables.lower[1];
            ps3std::locinfo_destruct(info);
            g_00924bd0 = addr_of(c);
            facet_incref(c);
            ps3std::facet_register(reinterpret_cast<ps3std::LocFacet*>(c));
            pf = c;
        }
    }
    unlockit();
    return static_cast<const Ctype*>(pf);
}

// ---------------------------------------------------------------------------------------------- numpunct<char>

// @gow1 0043c0e4 @gow2 0048147c @gow1 00468078 @gow2 004ad3f8
char numpunct_do_decimal_point(const Numpunct* self) { return self->dp; }

// @gow1 0043c0d8 @gow2 00481470 @gow1 00468084 @gow2 004ad404
char numpunct_do_thousands_sep(const Numpunct* self) { return self->kseparator; }

// string(_Grouping)
// @gow1 00440168 @gow2 00485500
StdString* numpunct_do_grouping(StdString* ret, const Numpunct* self) {
    const char* g = self->grouping;
    str_tidy_ool(ret, false, 0);
    str_assign(ret, g);
    return ret;
}

// string(_Falsename): the constructor and assign(const char*) inlined
// @gow1 00440220 @gow2 004855b8
StdString* numpunct_do_falsename(StdString* ret, const Numpunct* self) {
    const char* name = self->falsename;
    str_construct(ret);
    str_assign(ret, name, u32(std::strlen(name)));
    return ret;
}

// string(_Truename)
// @gow1 004401c4 @gow2 0048555c
StdString* numpunct_do_truename(StdString* ret, const Numpunct* self) {
    const char* name = self->truename;
    str_tidy_ool(ret, false, 0);
    str_assign(ret, name);
    return ret;
}

void numpunct_destruct(Facet* self);
void numpunct_destroy(Facet* self);

const NumpunctVt g_numpunct_vt = {   // @gow1 004da020 @gow2 00518bd8
    {numpunct_destruct, numpunct_destroy},
    numpunct_do_decimal_point, numpunct_do_thousands_sep, numpunct_do_grouping,
    numpunct_do_falsename,     numpunct_do_truename,
};

// _Tidy(): delete[] the three strings
static void numpunct_tidy(Numpunct* self) {
    if (self->grouping) mem::free_checked(self->grouping);
    if (self->falsename) mem::free_checked(self->falsename);
    if (self->truename) mem::free_checked(self->truename);
}

// @gow1 0043d1f8 @gow2 00482590
void numpunct_destruct(Facet* self) {
    auto* n = static_cast<Numpunct*>(self);
    n->vt = &g_numpunct_vt;
    numpunct_tidy(n);
    n->vt = &g_facet_vt;
}

// @gow1 0043d124 @gow2 004824bc
void numpunct_destroy(Facet* self) {
    auto* n = static_cast<Numpunct*>(self);
    n->vt = &g_numpunct_vt;
    numpunct_tidy(n);
    n->vt = &g_facet_vt;
    mem::free_checked(n);
}

// _Locinfo::_Getcvt(): its two state lookups (the result is not used for char)
static void get_cvt() {
    ps3std::mbstate_tls();
    ps3std::wctomb_tls();
}

// _Maklocstr(ptr, (char*)0, cvt): a new[]'d copy including the terminator
static char* make_locstr(const char* p) {
    u32 count = u32(std::strlen(p)) + 1;
    auto* dest = static_cast<char*>(mem::alloc(count));
    for (u32 i = 0; i < count; ++i) dest[i] = p[i];
    return dest;
}

// use_facet<numpunct<char>>(loc)
// @gow1 0043e1a8 @gow2 00483540
const Numpunct* use_numpunct(const Locale* loc) {
    lockit();
    Facet* psave = ptr<Facet>(g_00924bd8);
    u32 id = facet_id(&g_00924bc4);
    auto* pf = reinterpret_cast<Facet*>(ps3std::locale_getfacet(reinterpret_cast<const ps3std::Locale*>(loc), id));
    if (!pf) {
        if (psave) {
            pf = psave;
        } else {
            // _Getcat: new numpunct<char>(_Locinfo("C"), 0, true)
            auto* n = static_cast<Numpunct*>(mem::alloc(sizeof(Numpunct)));
            n->vt = &g_facet_vt;
            n->refs = 0;
            n->vt = &g_numpunct_vt;
            alignas(ps3std::Locinfo) u8 info_mem[sizeof(ps3std::Locinfo)];
            auto* info = ps3std::locinfo_construct(reinterpret_cast<ps3std::Locinfo*>(info_mem), "C");
            // _Init(_Lobj): the strings from lconv and the locale's false/true names
            const ps3std::Lconv* lconv = ps3std::localeconv_c();
            n->truename = nullptr;
            n->grouping = nullptr;
            n->falsename = nullptr;
            const char* grouping = lconv->grouping;
            get_cvt();
            n->grouping = make_locstr(grouping);
            const char* falsename = ps3std::localeconv_c()->false_name;
            get_cvt();
            n->falsename = make_locstr(falsename);
            const char* truename = ps3std::localeconv_c()->true_name;
            get_cvt();
            n->truename = make_locstr(truename);
            char dp = *lconv->decimal_point.get();
            get_cvt();
            n->dp = dp;
            char sep = *lconv->thousands_sep.get();
            get_cvt();
            n->kseparator = sep;
            ps3std::locinfo_destruct(info);
            g_00924bd8 = addr_of(n);
            facet_incref(n);
            ps3std::facet_register(reinterpret_cast<ps3std::LocFacet*>(n));
            pf = n;
        }
    }
    unlockit();
    return static_cast<const Numpunct*>(pf);
}

// ---------------------------------------------------------------------------------------------- basic_streambuf

// _Lock / _Unlock: the buffer's mutex
// @gow1 0043c2f8 @gow2 00481690 @gow1 00449410 @gow2 0048e790
void streambuf_lock(Streambuf* self) { ps3std::mutex_lock(reinterpret_cast<bep<ps3std::RecLock>*>(&self->mylock)); }

// @gow1 0043c2cc @gow2 00481664 @gow1 004493e4 @gow2 0048e764
void streambuf_unlock(Streambuf* self) { ps3std::mutex_unlock(reinterpret_cast<bep<ps3std::RecLock>*>(&self->mylock)); }

// the defaults
// @gow1 0043c0c8 @gow2 00481460
s32 streambuf_overflow(Streambuf*, s32) { return kEof; }
// @gow1 0043c3ec @gow2 00481784
s32 streambuf_pbackfail(Streambuf*, s32) { return kEof; }
// @gow1 0043c0f0 @gow2 00481488
s32 streambuf_showmanyc(Streambuf*) { return 0; }
// @gow1 0043c3e4 @gow2 0048177c
s32 streambuf_underflow(Streambuf*) { return kEof; }
// @gow1 0043c0f8 @gow2 00481490
Streambuf* streambuf_setbuf(Streambuf* self, char*, s32) { return self; }
// @gow1 0043c0d0 @gow2 00481468
s32 streambuf_sync(Streambuf*) { return 0; }
// @gow1 0043c0fc @gow2 00481494
void streambuf_imbue(Streambuf*, const Locale*) {}

// seekoff / seekpos: streampos(_BADOFF)
// @gow1 0043c100 @gow2 00481498 @gow2 0048eb74
StreamPos* streambuf_seekoff(StreamPos* ret, Streambuf*, s32, s32, u32) { return make_pos(ret, kBadOff); }

// @gow1 0043c718 @gow2 0048eb10 @gow2 00481ab0
StreamPos* streambuf_seekpos(StreamPos* ret, Streambuf*, StreamPos, u32) { return make_pos(ret, kBadOff); }

// uflow(): underflow(), then take the character
// @gow1 0043c5e4 @gow2 0048197c
s32 streambuf_uflow(Streambuf* self) {
    if (self->vt->underflow(self) == kEof) return kEof;
    char* p = gptr(self);
    *self->igcount = s64(*self->igcount) + 1;
    *self->ignext = p + 1;
    *self->igcount2 = s64(*self->igcount2) + 1;
    return u8(*p);
}

// xsgetn: copy what the get area holds, uflow() for the rest
// @gow1 0043cbe0 @gow2 00481f78
s32 streambuf_xsgetn(Streambuf* self, char* p, s32 count) {
    s32 copied = 0;
    while (count > 0) {
        char* g = gptr(self);
        s32 size = g ? s32(egptr(self) - g) : 0;
        if (size > 0) {
            if (count < size) size = count;
            count -= size;
            std::memcpy(p, g, u32(size));
            p += size;
            copied += size;
            gbump(self, size);
        } else {
            --count;
            s32 meta = self->vt->uflow(self);
            if (meta == kEof) break;
            ++copied;
            *p++ = char(meta);
        }
    }
    return copied;
}

// xsputn: fill the put area, overflow() for the rest
// @gow1 0043c3f4 @gow2 0048178c
s32 streambuf_xsputn(Streambuf* self, const char* p, s32 count) {
    s32 copied = 0;
    while (count > 0) {
        char* q = pptr(self);
        s32 size = q ? s32(epptr(self) - q) : 0;
        if (size > 0) {
            if (count < size) size = count;
            count -= size;
            std::memcpy(q, p, u32(size));
            p += size;
            copied += size;
            *self->ipnext = pptr(self) + size;
        } else {
            --count;
            if (self->vt->overflow(self, u8(*p)) == kEof) break;
            ++copied;
            ++p;
        }
    }
    return copied;
}

void streambuf_destruct(Streambuf* self);
void streambuf_destroy(Streambuf* self);

const StreambufVt g_streambuf_vt = {   // @gow1 004d9f38 @gow2 00518af0
    streambuf_destruct, streambuf_destroy,  streambuf_lock,    streambuf_unlock,
    streambuf_overflow, streambuf_pbackfail, streambuf_showmanyc, streambuf_underflow,
    streambuf_uflow,    streambuf_xsgetn,   streambuf_xsputn,  streambuf_seekoff,
    streambuf_seekpos,  streambuf_setbuf,   streambuf_sync,    streambuf_imbue,
};

// ~basic_streambuf(): delete the locale, destroy the mutex
static void streambuf_release(Streambuf* self) {
    if (Locale* loc = self->plocale) {
        if (Facet* imp = loc->ptr) {
            lockit();
            s32 refs = imp->refs;
            if (u32(refs - 1) < 0xfffffffeu) {
                refs -= 1;
                imp->refs = refs;
            }
            if (refs == 0) {
                unlockit();
                static_cast<const FacetVt*>(imp->vt.get())->destroy(imp);
                mem::free_checked(loc);
                ps3std::mutex_destruct(reinterpret_cast<bep<ps3std::RecLock>*>(&self->mylock));
                return;
            }
            unlockit();
        }
        mem::free_checked(loc);
    }
    ps3std::mutex_destruct(reinterpret_cast<bep<ps3std::RecLock>*>(&self->mylock));
}

// @gow1 0043ea50 @gow2 00483de8
void streambuf_destruct(Streambuf* self) {
    self->vt = &g_streambuf_vt;
    streambuf_release(self);
}

// @gow1 0043e940 @gow2 00483cd8
void streambuf_destroy(Streambuf* self) {
    self->vt = &g_streambuf_vt;
    streambuf_release(self);
    mem::free_checked(self);
}

// ---------------------------------------------------------------------------------------------- basic_stringbuf

// pbackfail(c): step back; a different character may be written back unless the buffer is constant
// @gow1 0043c518 @gow2 004818b0
s32 stringbuf_pbackfail(Streambuf* self, s32 c) {
    auto* sb = static_cast<StringBuf*>(self);
    char* g = gptr(sb);
    if (!g || g <= eback(sb)) return kEof;
    char* back = g - 1;
    if (c == kEof) {
        *sb->ignext = back;
        *sb->igcount = s64(*sb->igcount) - 1;
        *sb->igcount2 = s64(*sb->igcount2) - 1;
        return 0;   // not_eof(eof)
    }
    if (*back != char(c) && (u32(sb->mystate) & kSbConstant)) return kEof;
    *sb->ignext = back;
    *sb->igcount = s64(*sb->igcount) - 1;
    *sb->igcount2 = s64(*sb->igcount2) - 1;
    *gptr(sb) = char(c);
    return c;
}

// underflow(): the next character; the get area grows up to what has been written
// @gow1 0043c678 @gow2 00481a10
s32 stringbuf_underflow(Streambuf* self) {
    auto* sb = static_cast<StringBuf*>(self);
    char* g = gptr(sb);
    if (!g) return kEof;
    if (g < egptr(sb)) return u8(*g);
    if (u32(sb->mystate) & kSbNoread) return kEof;
    char* p = pptr(sb);
    if (!p) return kEof;
    char* high = sb->seekhigh;
    if (p <= g && high <= g) return kEof;
    if (high < p) {
        sb->seekhigh = p;
        high = p;
    }
    *sb->igend = high;   // setg(eback(), gptr(), _Seekhigh)
    return u8(*gptr(sb));
}

// seekpos(pos, which)
// @gow1 0043c780 @gow2 00481b18
StreamPos* stringbuf_seekpos(StreamPos* ret, Streambuf* self, StreamPos pos, u32 which) {
    auto* sb = static_cast<StringBuf*>(self);
    s32 off = s32(pos.off) + s32(*reinterpret_cast<be<s32>*>(pos.fpos));   // (streamoff)pos
    char* p = pptr(sb);
    if (p && sb->seekhigh.get() < p) sb->seekhigh = p;
    s32 result = off;
    if (off != kBadOff) {
        result = kBadOff;
        char* g = (which & 1) ? gptr(sb) : nullptr;
        if (g) {
            if (off >= 0 && off <= s32(sb->seekhigh.get() - eback(sb))) {
                gbump(sb, s32(eback(sb) - g) + off);
                result = off;
                if ((which & 2) && pptr(sb)) {
                    char* end = epptr(sb);
                    *sb->ipnext = gptr(sb);   // setp(pbase(), gptr(), epptr())
                    *sb->ipend = end;
                }
            }
        } else if ((which & 2) && pptr(sb) && off >= 0 && off <= s32(sb->seekhigh.get() - eback(sb))) {
            *sb->ipnext = eback(sb) + off;   // pbump(eback() - pptr() + off)
            result = off;
        }
    }
    return make_pos(ret, result);
}

// seekoff(off, way, which); way: 0 beg, 1 cur, 2 end
// @gow1 0043c930 @gow2 00481cc8
StreamPos* stringbuf_seekoff(StreamPos* ret, Streambuf* self, s32 off, s32 way, u32 which) {
    auto* sb = static_cast<StringBuf*>(self);
    char* p = pptr(sb);
    if (p && sb->seekhigh.get() < p) sb->seekhigh = p;
    char* g = (which & 1) ? gptr(sb) : nullptr;
    if (g) {
        if (way == 2) {
            off += s32(sb->seekhigh.get() - eback(sb));
        } else if (way == 1 && !(which & 2)) {
            off += s32(g - eback(sb));
        } else if (way != 0) {
            off = kBadOff;
        }
        if (off >= 0 && off <= s32(sb->seekhigh.get() - eback(sb))) {
            gbump(sb, s32(eback(sb) - g) + off);
            if ((which & 2) && pptr(sb)) {
                char* end = epptr(sb);
                *sb->ipnext = gptr(sb);   // setp(pbase(), gptr(), epptr())
                *sb->ipend = end;
            }
            return make_pos(ret, off);
        }
    } else if ((which & 2) && (p = pptr(sb)) != nullptr) {
        if (way == 2) {
            off += s32(sb->seekhigh.get() - eback(sb));
        } else if (way == 1) {
            off += s32(p - eback(sb));
        } else if (way != 0) {
            off = kBadOff;
        }
        if (off >= 0 && off <= s32(sb->seekhigh.get() - eback(sb))) {
            *sb->ipnext = eback(sb) + off;   // pbump(eback() - pptr() + off)
            return make_pos(ret, off);
        }
    }
    return make_pos(ret, kBadOff);
}

// overflow(c): append c, growing the buffer (by half its size, at least 32 bytes) when it is full
// @gow1 0043cd28 @gow2 004820c0
s32 stringbuf_overflow(Streambuf* self, s32 c) {
    auto* sb = static_cast<StringBuf*>(self);
    u32 state = sb->mystate;
    if ((state & kSbAppend) && pptr(sb) && pptr(sb) < sb->seekhigh.get()) {
        char* end = epptr(sb);
        *sb->ipnext = sb->seekhigh.get();   // setp(pbase(), _Seekhigh, epptr())
        *sb->ipend = end;
    }
    if (c == kEof) return 0;   // not_eof(eof)
    char* p = pptr(sb);
    if (p && p < epptr(sb)) {
        *sb->ipnext = p + 1;
        *p = char(c);
        return c;
    }
    if (state & kSbConstant) return kEof;

    u32 oldsize = p ? u32(epptr(sb) - eback(sb)) : 0;
    u32 newsize = oldsize;
    u32 inc = oldsize / 2 < 32 ? 32 : oldsize / 2;
    char* buf = nullptr;
    while (inc != 0 && 0x7fffffffu - inc < oldsize) inc /= 2;
    if (inc != 0) {
        newsize += inc;
        buf = static_cast<char*>(mem::alloc_aligned(newsize, 1));
    }
    if (oldsize != 0) std::memcpy(buf, eback(sb), oldsize);
    u32 st = sb->mystate;
    if (st & kSbAllocated) mem::free_checked(eback(sb));
    sb->mystate = st | kSbAllocated;

    if (oldsize == 0) {
        sb->seekhigh = buf;
        *sb->ipfirst = buf;   // setp(buf, buf + newsize)
        *sb->ipnext = buf;
        *sb->ipend = buf + newsize;
        if (st & kSbNoread) {
            *sb->igfirst = buf;   // setg(buf, 0, buf)
            *sb->ignext = nullptr;
            *sb->igend = buf;
        } else {
            *sb->igfirst = buf;   // setg(buf, buf, buf + 1)
            *sb->ignext = buf;
            *sb->igend = buf + 1;
        }
    } else {
        char* old = eback(sb);
        sb->seekhigh = buf + (sb->seekhigh.get() - old);
        *sb->ipfirst = buf + (pbase(sb) - old);   // setp(pbase() - eback() + buf, pptr() - ..., buf + newsize)
        *sb->ipnext = buf + (pptr(sb) - old);
        *sb->ipend = buf + newsize;
        if (st & kSbNoread) {
            *sb->igfirst = buf;   // setg(buf, 0, buf)
            *sb->ignext = nullptr;
            *sb->igend = buf;
        } else {
            char* g = gptr(sb);
            char* next = pptr(sb);
            *sb->igfirst = buf;   // setg(buf, gptr() - eback() + buf, pptr() + 1)
            *sb->ignext = buf + (g - old);
            *sb->igend = next + 1;
        }
    }
    char* q = pptr(sb);
    *sb->ipnext = q + 1;
    *q = char(c);
    return c;
}

const StreambufVt g_stringbuf_vt = {   // @gow1 004d9ef0 @gow2 00518aa8
    stringbuf_destruct,  stringbuf_destroy,   streambuf_lock,      streambuf_unlock,
    stringbuf_overflow,  stringbuf_pbackfail, streambuf_showmanyc, stringbuf_underflow,
    streambuf_uflow,     streambuf_xsgetn,    streambuf_xsputn,    stringbuf_seekoff,
    stringbuf_seekpos,   streambuf_setbuf,    streambuf_sync,      streambuf_imbue,
};

// _Tidy(): free an owned buffer, empty both areas; then ~basic_streambuf
static void stringbuf_tidy(StringBuf* sb) {
    u32 st = sb->mystate;
    if (st & kSbAllocated) {
        mem::free_checked(eback(sb));
        st = sb->mystate;
    }
    *sb->igfirst = nullptr;
    sb->mystate = st & ~kSbAllocated;
    *sb->ignext = nullptr;
    *sb->igend = nullptr;
    *sb->ipfirst = nullptr;
    *sb->ipnext = nullptr;
    *sb->ipend = nullptr;
    sb->seekhigh = nullptr;
}

// @gow1 004424a8 @gow2 00487840
void stringbuf_destruct(Streambuf* self) {
    auto* sb = static_cast<StringBuf*>(self);
    sb->vt = &g_stringbuf_vt;
    stringbuf_tidy(sb);
    sb->vt = &g_streambuf_vt;
    streambuf_release(sb);
}

// @gow1 0043eb54 @gow2 00483eec
void stringbuf_destroy(Streambuf* self) {
    auto* sb = static_cast<StringBuf*>(self);
    sb->vt = &g_stringbuf_vt;
    stringbuf_tidy(sb);
    sb->vt = &g_streambuf_vt;
    streambuf_release(sb);
    mem::free_checked(sb);
}

// ---------------------------------------------------------------------------------------------- basic_ios / ostream

void ios_destruct(Ios* self);
void ios_destroy(Ios* self);

const IosVt g_ios_vt = {   // @gow1 004d9ee0 @gow2 00518a98
    ios_destruct, ios_destroy,
};

// @gow1 0043c29c @gow2 00481634
void ios_destruct(Ios* self) {
    self->vt = &g_ios_vt;
    ps3std::ios_base_destruct(reinterpret_cast<ps3std::IosBase*>(self));
}

// @gow1 0043c258 @gow2 004815f0
void ios_destroy(Ios* self) {
    self->vt = &g_ios_vt;
    ps3std::ios_base_destruct(reinterpret_cast<ps3std::IosBase*>(self));
    mem::free_checked(self);
}

void ostream_destruct(OStream* self);
void ostream_destroy(OStream* self);
void ostream_ios_destruct(Ios* self);
void ostream_ios_destroy(Ios* self);

// basic_ostream<char> as a complete object: basic_ios at +4
const VbaseVt<OStreamVt> g_ostream_vt = {   // @gow1 004d9eb4 @gow2 00518a6c
    0, 4, 0, 0, {ostream_destruct, ostream_destroy},
};
const VbaseVt<IosVt> g_ostream_ios_vt = {   // @gow1 004d9ec8
    0, -4, -4, 0, {ostream_ios_destruct, ostream_ios_destroy},
};

// ~basic_ostream() (complete object)
// @gow1 0043dc1c @gow2 00482fb4
void ostream_destruct(OStream* self) {
    self->vt = &g_ostream_vt.slots;
    auto* ios = reinterpret_cast<Ios*>(reinterpret_cast<u8*>(self) + 4);
    ios->vt = reinterpret_cast<const IosVt*>(&g_ostream_ios_vt.slots);
    ios->vt = &g_ios_vt;
    ps3std::ios_base_destruct(reinterpret_cast<ps3std::IosBase*>(ios));
}

// @gow1 0043dbac @gow2 00482f44
void ostream_destroy(OStream* self) {
    auto* ios = reinterpret_cast<Ios*>(reinterpret_cast<u8*>(self) + 4);
    ios->vt = reinterpret_cast<const IosVt*>(&g_ostream_ios_vt.slots);
    self->vt = &g_ostream_vt.slots;
    ios->vt = &g_ios_vt;
    ps3std::ios_base_destruct(reinterpret_cast<ps3std::IosBase*>(ios));
    mem::free_checked(self);
}

// the virtual thunks of the basic_ios part: this + the offset 12 bytes before the slot
static OStream* thunk_this(Ios* self) {
    auto* vt = reinterpret_cast<const u8*>(self->vt.get());
    s32 off = *reinterpret_cast<const be<s32>*>(vt - 12);
    return reinterpret_cast<OStream*>(reinterpret_cast<u8*>(self) + off);
}

// @gow1 0043dc08 @gow2 00482fa0
void ostream_ios_destruct(Ios* self) { ostream_destruct(thunk_this(self)); }

// @gow1 0043db98 @gow2 00482f30
void ostream_ios_destroy(Ios* self) { ostream_destroy(thunk_this(self)); }

// operator<<(ostream&, const string&)
// @gow1 0043d3a0 @gow2 00482738
OStream* ostream_put_string(OStream* os, const StdString* s) {
    u32 size = s->size;
    s32 width = stream_ios_of(os)->wide;
    u32 pad = (width <= 0 || u32(width) <= size) ? 0 : u32(width) - size;
    bool ok = true;
    if (!sentry_enter(os)) {
        Ios* ios = stream_ios_of(os);
        ps3std::ios_clear(reinterpret_cast<ps3std::IosBase*>(ios), u32(ios->state) | kIosBadbit, false);
    } else {
        if ((u32(stream_ios_of(os)->fmtfl) & kIosAdjustfield) != kIosLeft) {
            ok = put_fill(os, pad);
            pad = 0;
        }
        for (u32 i = 0; ok && i < size; ++i) {
            if (sputc(stream_ios_of(os)->strbuf, s->myptr()[i]) == kEof) ok = false;
        }
        if (ok) ok = put_fill(os, pad);
        stream_ios_of(os)->wide = 0;
        if (!ok) {
            Ios* ios = stream_ios_of(os);
            ps3std::ios_clear(reinterpret_cast<ps3std::IosBase*>(ios), u32(ios->state) | kIosBadbit, false);
        }
    }
    sentry_leave(os);
    return os;
}

// operator<<(ostream&, const char*)
// @gow1 0043dc60 @gow2 00482ff8
OStream* ostream_put_cstr(OStream* os, const char* s) {
    s32 count = s32(std::strlen(s));
    s32 width = stream_ios_of(os)->wide;
    u32 pad = (width <= 0 || width <= count) ? 0 : u32(width - count);
    bool ok = true;
    if (!sentry_enter(os)) {
        Ios* ios = stream_ios_of(os);
        ps3std::ios_clear(reinterpret_cast<ps3std::IosBase*>(ios), u32(ios->state) | kIosBadbit, false);
    } else {
        if ((u32(stream_ios_of(os)->fmtfl) & kIosAdjustfield) != kIosLeft) {
            ok = put_fill(os, pad);
            pad = 0;
        }
        if (ok) {
            Streambuf* sb = stream_ios_of(os)->strbuf;
            if (sb->vt->xsputn(sb, s, count) != count) ok = false;   // rdbuf()->sputn
        }
        if (ok) ok = put_fill(os, pad);
        stream_ios_of(os)->wide = 0;
        if (!ok) {
            Ios* ios = stream_ios_of(os);
            ps3std::ios_clear(reinterpret_cast<ps3std::IosBase*>(ios), u32(ios->state) | kIosBadbit, false);
        }
    }
    sentry_leave(os);
    return os;
}

// ---------------------------------------------------------------------------------------------- num_put<char>

// _Iput: insert thousands separators per the locale's grouping, pad to the width, write
// @gow1 0043ece8 @gow2 00484080
OStreambufIter* num_put_iput(OStreambufIter* ret, const void*, OStreambufIter dest, Ios* iosbase, char fill,
                             char* buf, u32 count) {
    // use_facet<numpunct<char>>(iosbase.getloc())
    Locale loc;
    loc.ptr = iosbase->ploc->ptr;
    facet_incref(loc.ptr);
    const Numpunct* punct = use_numpunct(&loc);
    locale_destruct(&loc);

    StdString grouping;
    static_cast<const NumpunctVt*>(punct->vt.get())->grouping(&grouping, punct);
    u32 prefix = (buf[0] == '+' || buf[0] == '-') ? 1 : (buf[0] == '0' && (buf[1] == 'x' || buf[1] == 'X')) ? 2 : 0;

    const char* pg = grouping.c_str();
    if (*pg != 0x7f && s8(*pg) > 0) {
        u32 off = count;
        while (u8(*pg - 1) <= 0x7d && u32(s8(*pg)) < off - prefix) {
            off -= s8(*pg);
            std::memmove(&buf[off + 1], &buf[off], count + 1 - off);
            buf[off] = ',';
            ++count;
            if (s8(pg[1]) > 0) ++pg;
        }
    }

    s32 width = iosbase->wide;
    u32 fillcount = (width <= 0 || u32(width) <= count) ? 0 : u32(width) - count;
    u32 adjust = u32(iosbase->fmtfl) & kIosAdjustfield;
    if (adjust != kIosLeft) {
        if (adjust == kIosInternal) {
            // the sign / base prefix, then the fill
            for (u32 i = 0; i < prefix; ++i) iter_put(&dest, buf[i]);
            for (; fillcount != 0; --fillcount) iter_put(&dest, fill);
            count -= prefix;
            buf += prefix;
        } else {
            for (; fillcount != 0; --fillcount) iter_put(&dest, fill);
        }
        fillcount = 0;
    }

    // _Putgrouped: the digit groups with the facet's separator between them
    char kseparator = static_cast<const NumpunctVt*>(punct->vt.get())->thousands_sep(punct);
    for (;;) {
        auto* comma = static_cast<const char*>(std::memchr(buf, ',', count));
        u32 group = comma ? u32(comma - buf) : count;
        for (u32 i = 0; i < group; ++i) iter_put(&dest, buf[i]);
        count -= group;
        if (count == 0) break;
        if (kseparator != 0) iter_put(&dest, kseparator);
        count -= 1;
        buf += group + 1;
    }
    iosbase->wide = 0;
    for (; fillcount != 0; --fillcount) iter_put(&dest, fill);
    *ret = dest;
    str_destruct(&grouping);
    return ret;
}

// do_put(dest, iosbase, fill, value): sprintf the value per the base/showbase/uppercase/showpos flags, then
// _Iput (num_put<char> vtable 0x4d9ff0; the last slot, do_put(const void*), compiled to the ull code).

// unsigned long long (two identical copies)
// @gow1 0043f4e0 @gow2 00484878 @gow1 0043f670 @gow2 00484a08
OStreambufIter* num_put_do_put_ull(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase,
                                   char fill, u64 value) {
    char buf[80];
    u32 fl = iosbase->fmtfl;
    unsigned long long v = value;
    s32 n;
    if ((fl & kIosBasefield) == kIosOct) {
        n = std::sprintf(buf, (fl & kIosShowbase) ? "%#llo" : "%llo", v);
    } else if ((fl & kIosBasefield) == kIosHex) {
        if (fl & kIosUppercase) {
            n = std::sprintf(buf, (fl & kIosShowbase) ? "%#llX" : "%llX", v);
        } else {
            n = std::sprintf(buf, (fl & kIosShowbase) ? "%#llx" : "%llx", v);
        }
    } else {
        n = std::sprintf(buf, "%llu", v);
    }
    return num_put_iput(ret, self, dest, iosbase, fill, buf, u32(n));
}

// long long
// @gow1 0043f800 @gow2 00484b98
OStreambufIter* num_put_do_put_ll(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase,
                                  char fill, s64 value) {
    char buf[80];
    u32 fl = iosbase->fmtfl;
    long long v = value;
    s32 n;
    if ((fl & kIosBasefield) == kIosOct) {
        n = std::sprintf(buf, (fl & kIosShowbase) ? "%#llo" : "%llo", v);
    } else if ((fl & kIosBasefield) == kIosHex) {
        if (fl & kIosUppercase) {
            n = std::sprintf(buf, (fl & kIosShowbase) ? "%#llX" : "%llX", v);
        } else {
            n = std::sprintf(buf, (fl & kIosShowbase) ? "%#llx" : "%llx", v);
        }
    } else {
        n = std::sprintf(buf, (fl & kIosShowpos) ? "%+lld" : "%lld", v);
    }
    return num_put_iput(ret, self, dest, iosbase, fill, buf, u32(n));
}

// unsigned long (32-bit on the PS3)
// @gow1 0043f9b8 @gow2 00484d50
OStreambufIter* num_put_do_put_ul(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase,
                                  char fill, u32 value) {
    char buf[80];
    u32 fl = iosbase->fmtfl;
    unsigned long v = value;
    s32 n;
    if ((fl & kIosBasefield) == kIosOct) {
        n = std::sprintf(buf, (fl & kIosShowbase) ? "%#lo" : "%lo", v);
    } else if ((fl & kIosBasefield) == kIosHex) {
        if (fl & kIosUppercase) {
            n = std::sprintf(buf, (fl & kIosShowbase) ? "%#lX" : "%lX", v);
        } else {
            n = std::sprintf(buf, (fl & kIosShowbase) ? "%#lx" : "%lx", v);
        }
    } else {
        n = std::sprintf(buf, "%lu", v);
    }
    return num_put_iput(ret, self, dest, iosbase, fill, buf, u32(n));
}

// long (32-bit on the PS3)
// @gow1 0043fb60 @gow2 00484ef8
OStreambufIter* num_put_do_put_l(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase,
                                 char fill, s32 value) {
    char buf[80];
    u32 fl = iosbase->fmtfl;
    long v = value;
    s32 n;
    if ((fl & kIosBasefield) == kIosOct) {
        n = std::sprintf(buf, (fl & kIosShowbase) ? "%#lo" : "%lo", static_cast<unsigned long>(v));
    } else if ((fl & kIosBasefield) == kIosHex) {
        if (fl & kIosUppercase) {
            n = std::sprintf(buf, (fl & kIosShowbase) ? "%#lX" : "%lX", static_cast<unsigned long>(v));
        } else {
            n = std::sprintf(buf, (fl & kIosShowbase) ? "%#lx" : "%lx", static_cast<unsigned long>(v));
        }
    } else {
        n = std::sprintf(buf, (fl & kIosShowpos) ? "%+ld" : "%ld", v);
    }
    return num_put_iput(ret, self, dest, iosbase, fill, buf, u32(n));
}

// append(n, c) / insert(off, n, c) (inlined into _Fput)
static void str_append_fill(StdString* s, u32 n, char c) {
    if (StdString::npos - u32(s->size) <= n) str_xlen(s);
    if (n != 0) {
        u32 newsize = u32(s->size) + n;
        if (str_grow(s, newsize)) {
            std::memset(s->myptr() + u32(s->size), c, n);
            s->eos(newsize);
        }
    }
}
static void str_insert_fill(StdString* s, u32 off, u32 n, char c) {
    if (u32(s->size) < off) str_xran(s);
    if (StdString::npos - u32(s->size) <= n) str_xlen(s);
    if (n != 0) {
        u32 newsize = u32(s->size) + n;
        if (str_grow(s, newsize)) {
            char* p = s->myptr();
            std::memmove(p + off + n, p + off, u32(s->size) - off);
            std::memset(p + off, c, n);
            s->eos(newsize);
        }
    }
}

// *dest++ = c, count times (_Rep)
static void put_rep(OStreambufIter* dest, char c, u32 count) {
    for (; count != 0; --count) iter_put(dest, c);
}

// _Putgrouped: the field with each ',' marker replaced by the separator (dropped when it is 0)
static void put_grouped(OStreambufIter* dest, const char* buf, u32 count, char kseparator) {
    for (;;) {
        auto* comma = static_cast<const char*>(std::memchr(buf, ',', count));
        u32 group = comma ? u32(comma - buf) : count;
        for (u32 i = 0; i < group; ++i) iter_put(dest, buf[i]);
        count -= group;
        if (count == 0) break;
        if (kseparator != 0) iter_put(dest, kseparator);
        count -= 1;
        buf += group + 1;
    }
}

// _Fput: a formatted floating-point field. beforepoint / afterpoint zeros go before / after the radix
// point, trailing zeros before the exponent (or at the end). With a grouping, the zeros are first merged
// into a copy of the field and the ',' markers inserted there.
// @gow1 004403c0 @gow2 00485758
OStreambufIter* num_put_fput(OStreambufIter* ret, const void*, OStreambufIter dest, Ios* iosbase, char fill,
                             const char* buf, u32 beforepoint, u32 afterpoint, u32 trailing, u32 count) {
    Locale loc;
    loc.ptr = iosbase->ploc->ptr;
    facet_incref(loc.ptr);
    const Numpunct* punct = use_numpunct(&loc);
    locale_destruct(&loc);
    const auto* pvt = static_cast<const NumpunctVt*>(punct->vt.get());

    StdString grouping;
    pvt->grouping(&grouping, punct);
    char kseparator = pvt->thousands_sep(punct);
    StdString groupstring;
    str_construct(&groupstring);
    u32 prefix = (buf[0] == '+' || buf[0] == '-') ? 1 : 0;
    char enders[3];
    enders[0] = *ps3std::localeconv_c()->decimal_point.get();
    enders[1] = 'e';
    enders[2] = 0;

    const char* pg = grouping.c_str();
    if (*pg != 0x7f && s8(*pg) > 0) {
        string_append(&groupstring, buf, count);
        const char* eptr = static_cast<const char*>(std::memchr(buf, 'e', count));
        if (!eptr)
            str_append_fill(&groupstring, trailing, '0');
        else
            str_insert_fill(&groupstring, u32(eptr - buf), trailing, '0');
        const char* pointptr = static_cast<const char*>(std::memchr(buf, enders[0], count));
        if (!pointptr) {
            str_append_fill(&groupstring, beforepoint, '0');
        } else {
            str_insert_fill(&groupstring, u32(pointptr - buf) + 1, afterpoint, '0');
            str_insert_fill(&groupstring, u32(pointptr - buf), beforepoint, '0');
        }
        u32 off = u32(std::strcspn(groupstring.c_str(), enders));
        while (u8(*pg - 1) <= 0x7d && u32(s8(*pg)) < off - prefix) {
            off -= s8(*pg);
            str_insert_fill(&groupstring, off, 1, ',');
            if (s8(pg[1]) > 0) ++pg;
        }
        buf = groupstring.c_str();
        trailing = 0;
        beforepoint = 0;
        afterpoint = 0;
        count = groupstring.size;
    }

    u32 total = beforepoint + afterpoint + trailing + count;
    s32 width = iosbase->wide;
    u32 fillcount = (width <= 0 || u32(width) <= total) ? 0 : u32(width) - total;
    u32 adjust = u32(iosbase->fmtfl) & kIosAdjustfield;
    if (adjust != kIosLeft) {
        if (adjust == kIosInternal && prefix != 0) {   // the sign, then the fill
            iter_put(&dest, buf[0]);
            ++buf;
            --count;
        }
        put_rep(&dest, fill, fillcount);
        fillcount = 0;
    }

    if (auto* pointptr = static_cast<const char*>(std::memchr(buf, enders[0], count))) {
        u32 fracoffset = u32(pointptr - buf) + 1;
        put_grouped(&dest, buf, fracoffset - 1, kseparator);
        put_rep(&dest, '0', beforepoint);
        iter_put(&dest, pvt->decimal_point(punct));
        put_rep(&dest, '0', afterpoint);
        buf += fracoffset;
        count -= fracoffset;
    }
    if (auto* eptr = static_cast<const char*>(std::memchr(buf, 'e', count))) {
        u32 expoffset = u32(eptr - buf) + 1;
        put_grouped(&dest, buf, expoffset - 1, kseparator);
        put_rep(&dest, '0', trailing);
        trailing = 0;
        iter_put(&dest, (u32(iosbase->fmtfl) & kIosUppercase) ? 'E' : 'e');
        buf += expoffset;
        count -= expoffset;
    }
    put_grouped(&dest, buf, count, kseparator);
    put_rep(&dest, '0', trailing);
    iosbase->wide = 0;
    put_rep(&dest, fill, fillcount);
    *ret = dest;
    str_destruct(&groupstring);
    str_destruct(&grouping);
    return ret;
}

// do_put(double / long double), _Ffmt inlined: the precision (6 by default unless fixed; at most 36
// digits, the rest become trailing zeros). Fixed notation scales huge values down and tiny ones up in 1e10
// steps so sprintf's field stays short; _Fput adds those zeros back.
static OStreambufIter* num_put_do_put_float(OStreambufIter* ret, const void* self, OStreambufIter dest,
                                            Ios* iosbase, char fill, double value) {
    char buf[136];
    s32 prec = iosbase->prec;
    u32 fl = iosbase->fmtfl;
    s32 digits;
    s32 trailing;
    if (prec <= 0 && (fl & kIosFloatfield) != kIosFixed) {
        digits = 6;
        trailing = 0;
    } else {
        digits = prec < 36 ? prec : 36;
        trailing = prec - digits;
    }
    s32 beforepoint = 0;
    s32 afterpoint = 0;
    const char* f;
    if ((fl & kIosFloatfield) == kIosFixed) {
        bool negative = value < 0.0;
        if (negative) value = -value;
        for (s32 i = 500; 1e35 <= value && i != 0; --i) {
            beforepoint += 10;
            value /= 1e10;
        }
        if (0.0 < value && 10 <= trailing) {
            for (s32 i = 500; value <= 1e-35 && 10 <= trailing && i != 0; --i) {
                trailing -= 10;
                value *= 1e10;
                afterpoint += 10;
            }
        }
        if (negative) value = -value;
        if (fl & kIosShowpos)
            f = (fl & kIosShowpoint) ? "%+#.*f" : "%+.*f";
        else
            f = (fl & kIosShowpoint) ? "%#.*f" : "%.*f";
    } else if ((fl & kIosFloatfield) == kIosScientific) {
        if (fl & kIosShowpos)
            f = (fl & kIosShowpoint) ? "%+#.*e" : "%+.*e";
        else
            f = (fl & kIosShowpoint) ? "%#.*e" : "%.*e";
    } else {
        if (fl & kIosShowpos)
            f = (fl & kIosShowpoint) ? "%+#.*g" : "%+.*g";
        else
            f = (fl & kIosShowpoint) ? "%#.*g" : "%.*g";
    }
    s32 n = std::sprintf(buf, f, digits, value);
    return num_put_fput(ret, self, dest, iosbase, fill, buf, u32(beforepoint), u32(afterpoint), u32(trailing),
                        u32(n));
}

// @gow1 00442030 @gow2 004873c8
OStreambufIter* num_put_do_put_d(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase,
                                 char fill, double value) {
    return num_put_do_put_float(ret, self, dest, iosbase, fill, value);
}

// The PS3's long double is a double: the same code with the "%L" formats, which print the same digits
// @gow1 00441bb8 @gow2 00486f50
OStreambufIter* num_put_do_put_ld(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase,
                                  char fill, double value) {
    return num_put_do_put_float(ret, self, dest, iosbase, fill, value);
}

// do_put(bool): as a long unless boolalpha, else the facet's truename / falsename padded to the width
// @gow1 00442628 @gow2 004879c0
OStreambufIter* num_put_do_put_b(OStreambufIter* ret, const void* self, OStreambufIter dest, Ios* iosbase,
                                 char fill, bool value) {
    if (!(u32(iosbase->fmtfl) & kIosBoolalpha)) {
        auto* vt = static_cast<const NumPutVt*>(static_cast<const Facet*>(self)->vt.get());
        return vt->put_l(ret, self, dest, iosbase, fill, value ? 1 : 0);
    }
    Locale loc;
    loc.ptr = iosbase->ploc->ptr;
    facet_incref(loc.ptr);
    const Numpunct* punct = use_numpunct(&loc);
    locale_destruct(&loc);
    const auto* pvt = static_cast<const NumpunctVt*>(punct->vt.get());

    StdString str;
    if (value)
        pvt->truename(&str, punct);
    else
        pvt->falsename(&str, punct);

    s32 width = iosbase->wide;
    u32 size = str.size;
    u32 fillcount = (width <= 0 || u32(width) <= size) ? 0 : u32(width) - size;
    if ((u32(iosbase->fmtfl) & kIosAdjustfield) != kIosLeft) {
        put_rep(&dest, fill, fillcount);
        fillcount = 0;
    }
    const char* p = str.c_str();
    for (u32 n = size; n != 0; --n) iter_put(&dest, *p++);
    iosbase->wide = 0;
    put_rep(&dest, fill, fillcount);
    *ret = dest;
    str_destruct(&str);
    return ret;
}

const NumPutVt g_num_put_vt = {   // @gow1 004d9ff0 @gow2 00518ba8
    {facet_destruct, facet_destroy},
    num_put_do_put_b,   num_put_do_put_l, num_put_do_put_ul, num_put_do_put_ll,
    num_put_do_put_ull, num_put_do_put_d, num_put_do_put_ld, num_put_do_put_ull,
};

// use_facet<num_put<char>>(loc) (inlined into the inserters): _Getcat builds num_put(_Locinfo("C"))
const NumPut* use_num_put(const Locale* loc) {
    lockit();
    Facet* psave = ptr<Facet>(g_00924bd4);
    u32 id = facet_id(&g_00924bc0);
    auto* pf = reinterpret_cast<Facet*>(ps3std::locale_getfacet(reinterpret_cast<const ps3std::Locale*>(loc), id));
    if (!pf) {
        if (psave) {
            pf = psave;
        } else {
            auto* np = static_cast<NumPut*>(mem::alloc(sizeof(NumPut)));
            np->vt = &g_facet_vt;
            np->refs = 0;
            np->vt = &g_num_put_vt;
            alignas(ps3std::Locinfo) u8 info_mem[sizeof(ps3std::Locinfo)];
            auto* info = ps3std::locinfo_construct(reinterpret_cast<ps3std::Locinfo*>(info_mem), "C");
            // _Init(_Lobj): _Cvt = _Lobj._Getcvt()
            np->cvt_page = addr_of(ps3std::mbstate_tls());
            np->cvt_mbcurmax = addr_of(ps3std::wctomb_tls());
            ps3std::locinfo_destruct(info);
            g_00924bd4 = addr_of(np);
            facet_incref(np);
            ps3std::facet_register(reinterpret_cast<ps3std::LocFacet*>(np));
            pf = np;
        }
    }
    unlockit();
    return static_cast<const NumPut*>(pf);
}

// operator<<(int) (inlined): sentry, then use_facet<num_put>(getloc()).put(..., long(value)), badbit
// when the write failed
OStream* ostream_put_int(OStream* os, s32 value) {
    u32 state = 0;
    if (sentry_enter(os)) {
        Ios* ios = stream_ios_of(os);
        Locale loc;
        loc.ptr = ios->ploc->ptr;
        facet_incref(loc.ptr);
        const NumPut* np = use_num_put(&loc);
        locale_destruct(&loc);
        ios = stream_ios_of(os);
        OStreambufIter dest{};
        dest.sb = ios->strbuf;
        OStreambufIter result;
        static_cast<const NumPutVt*>(np->vt.get())->put_l(&result, np, dest, ios, ios->fillch, value);
        if (result.failed) state |= kIosBadbit;
    }
    Ios* ios = stream_ios_of(os);
    ps3std::ios_clear(reinterpret_cast<ps3std::IosBase*>(ios), u32(ios->state) | state, false);   // setstate
    sentry_leave(os);
    return os;
}

// ---------------------------------------------------------------------------------------------- basic_ostringstream

void ostringstream_ios_destruct(Ios* self);
void ostringstream_ios_destroy(Ios* self);
void ostringstream_destruct_vt(OStream* self);
void ostringstream_destroy_vt(OStream* self);

const VbaseVt<OStreamVt> g_ostringstream_vt = {   // @gow1 004d9e64 @gow2 00518a1c
    0, 0x70, 0, 0, {ostringstream_destruct_vt, ostringstream_destroy_vt},
};
const VbaseVt<IosVt> g_ostringstream_ios_vt = {   // @gow1 004d9e78
    0, -0x70, -0x70, 0, {ostringstream_ios_destruct, ostringstream_ios_destroy},
};
// the construction vtables of the basic_ostream part (basic_ios at +0x70)
const VbaseVt<OStreamVt> g_ostringstream_ostream_vt = {   // @gow1 004d9e8c
    0, 0x70, 0, 0, {ostream_destruct, ostream_destroy},
};
const VbaseVt<IosVt> g_ostringstream_ostream_ios_vt = {   // @gow1 004d9ea0
    0, -0x70, -0x70, 0, {ostream_ios_destruct, ostream_ios_destroy},
};
// the VTT: complete vtable, then the basic_ostream part's construction vtables
const void* const g_ostringstream_vtt[4] = {   // @gow1 004d9e48 @gow2 00518a00
    &g_ostringstream_vt.slots,
    &g_ostringstream_ostream_vt.slots,
    &g_ostringstream_ostream_ios_vt.slots,
    &g_ostringstream_ios_vt.slots,
};

// basic_ostringstream(mode)
// @gow1 0043e4e0 @gow2 00483878
void ostringstream_construct(OStringStream* self, u32 mode) {
    // basic_ios(), basic_ostream(&_Stringbuffer): init(strbuf)
    self->ios.vt = &g_ios_vt;
    self->vt = static_cast<const OStreamVt*>(g_ostringstream_vtt[1]);
    stream_ios_of(self)->vt = static_cast<const IosVt*>(g_ostringstream_vtt[2]);
    Ios* ios = stream_ios_of(self);
    ps3std::ios_init(reinterpret_cast<ps3std::IosBase*>(ios));   // ios_base::_Init()
    ios->tiestr = nullptr;
    ios->strbuf = &self->sb;
    // fill(widen(' ')) through the ios's locale
    Locale loc;
    loc.ptr = ios->ploc->ptr;
    facet_incref(loc.ptr);
    const Ctype* ct = use_ctype(&loc);
    locale_destruct(&loc);
    ios->fillch = static_cast<const CtypeVt*>(ct->vt.get())->widen_c(ct, ' ');
    if (!ios->strbuf) ps3std::ios_clear(reinterpret_cast<ps3std::IosBase*>(ios), u32(ios->state) | kIosBadbit, false);
    self->ios.vt = reinterpret_cast<const IosVt*>(&g_ostringstream_ios_vt.slots);
    ios->stdstr = 0;
    self->vt = &g_ostringstream_vt.slots;

    // _Stringbuffer(mode | out): basic_streambuf(), then _Init(0, 0, _Getstate(mode))
    StringBuf* sb = &self->sb;
    sb->vt = &g_streambuf_vt;
    ps3std::mutex_construct(reinterpret_cast<bep<ps3std::RecLock>*>(&sb->mylock));
    auto* sbloc = static_cast<Locale*>(mem::alloc(sizeof(Locale)));
    u32 m = mode | 2;
    ps3std::locale_construct(reinterpret_cast<ps3std::Locale*>(sbloc));
    sb->pfirst = nullptr;
    sb->plocale = sbloc;
    sb->pnext = nullptr;
    sb->igcount = &sb->gcount;
    sb->pend = nullptr;
    sb->igcount2 = &sb->gcount2;
    sb->gfirst = nullptr;
    sb->igfirst = &sb->gfirst;
    sb->gnext = nullptr;
    sb->ipfirst = &sb->pfirst;
    sb->gend = nullptr;
    sb->ignext = &sb->gnext;
    sb->vt = &g_stringbuf_vt;
    sb->ipnext = &sb->pnext;
    sb->igend = &sb->gend;
    sb->ipend = &sb->pend;
    u32 state = (m & 1) ? 0 : kSbNoread;
    if (!(m & 2)) state |= kSbConstant;
    if (m & 8) state |= kSbAppend;
    sb->mystate = state;
    sb->seekhigh = nullptr;
}

// ~basic_ostringstream(): the stringbuf, then basic_ostream and basic_ios
// @gow1 00442fb8 @gow2 00488350
void ostringstream_destruct(OStringStream* self) {
    self->ios.vt = reinterpret_cast<const IosVt*>(&g_ostringstream_ios_vt.slots);
    self->vt = &g_ostringstream_vt.slots;
    StringBuf* sb = &self->sb;
    sb->vt = &g_stringbuf_vt;
    stringbuf_tidy(sb);
    sb->vt = &g_streambuf_vt;
    streambuf_release(sb);
    self->vt = static_cast<const OStreamVt*>(g_ostringstream_vtt[1]);
    stream_ios_of(self)->vt = static_cast<const IosVt*>(g_ostringstream_vtt[2]);
    self->ios.vt = &g_ios_vt;
    ps3std::ios_base_destruct(reinterpret_cast<ps3std::IosBase*>(&self->ios));
}

// @gow1 00442dc4 @gow2 0048815c
void ostringstream_destroy(OStringStream* self) {
    ostringstream_destruct(self);
    mem::free_checked(self);
}

void ostringstream_destruct_vt(OStream* self) { ostringstream_destruct(static_cast<OStringStream*>(self)); }
void ostringstream_destroy_vt(OStream* self) { ostringstream_destroy(static_cast<OStringStream*>(self)); }

// @gow1 00442fa4 @gow2 0048833c
void ostringstream_ios_destruct(Ios* self) { ostringstream_destruct_vt(thunk_this(self)); }

// @gow1 00442db0 @gow2 00488148
void ostringstream_ios_destroy(Ios* self) { ostringstream_destroy_vt(thunk_this(self)); }

// ---------------------------------------------------------------------------------------------- std::string

// append(const char* p, n); p may point into the string itself
// @gow1 0043fd30 @gow2 004850c8
StdString* string_append(StdString* s, const char* p, u32 n) {
    if (s->inside(p)) return str_append(s, s, u32(p - s->myptr()), n);
    if (StdString::npos - u32(s->size) <= n) str_xlen(s);
    if (n != 0) {
        u32 newsize = u32(s->size) + n;
        if (str_grow(s, newsize)) {
            std::memcpy(s->myptr() + u32(s->size), p, n);
            s->eos(newsize);
        }
    }
    return s;
}

}  // namespace gowc::xml
