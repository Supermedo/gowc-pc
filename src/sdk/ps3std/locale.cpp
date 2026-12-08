// SuperMedo God of War Collection PC - decompiled GOW1: the Dinkumware std::locale core (locale0.cpp:
// _Locimp, _Init, _Getfacet, facet registration), _Locinfo, _Mutex, and the C library's locale data
// (setlocale, localeconv, _Getptimes). See locale.h for the layouts.
#include "sdk/ps3std/locale.h"

#include <cstring>
#include <memory>

#include "gow1/assets/c_ctype.h"
#include "gow1/mem/heap.h"
#include "sdk/libc.h"

namespace gowc::xml {
struct FacetVt;
extern const FacetVt g_facet_vt;   // 0x4d9fc0 locale::facet's vtable (emitted with TinyXML's iostreams)
}  // namespace gowc::xml

namespace gowc::ps3std {

// the CRT pieces (sdk/ps3std/libc_lwmutex_crt.cpp, libc_atexit)
void rec_unlock(RecLock* L);   // 0x3282b8
void rec_lock(RecLock* L);     // 0x3282fc
void rec_destroy(RecLock* L);  // 0x3283a4
void rec_create(RecLock* L);   // 0x3283f8
using atexit_fn = void (*)();
s32 atexit_simple(atexit_fn fn);   // 0x31aff4 atexit

namespace {

constexpr s32 kLockLocale = 0;   // _LOCK_LOCALE
constexpr s32 kAll = 0x3f;       // locale::all

const LocFacetVt* facet_base_vt() { return reinterpret_cast<const LocFacetVt*>(&xml::g_facet_vt); }

}  // namespace

// ---------------------------------------------------------------------------------------------- globals

// _Fac_node: one registered facet
struct FacNode {
    bep<FacNode> next;     // 0x00
    bep<LocFacet> facet;   // 0x04
};
GOWC_SIZE(FacNode, 8);

// locale0.cpp's statics (0x811a28 anchor)
bep<FacNode> g_fac_head;          // @gow1 00811a28 @gow2 0083af98 _Fac_head: the _Fac_node list facet::_Register builds
Locale g_classic_locale;        // @gow1 00811a34 the classic locale object
bep<Locimp> g_clocptr;          // @gow1 00811a38 @gow2 0083afa8 _Locimp::_Clocptr
be<u32> g_locale_id_cnt;        // @gow1 00811a3c @gow2 0083afac locale::id::_Id_cnt (last facet id handed out)

namespace {
// _Getgloballocale's object is thread-local on the PS3 (r13 - 0x6e48): every thread starts with none and
// its first locale builds one
thread_local u32 t_global_locale = 0;

const char kStarName[] = "*";   // 0x494b80
const char kCName[] = "C";      // 0x494b88 (and setlocale's 0x495058)

// _Tinfo: the "C" locale's time names (0x534b70)
const char kAmPm[] = ":AM:PM";
const char kDays[] = ":Sun:Sunday:Mon:Monday:Tue:Tuesday:Wed:Wednesday:Thu:Thursday:Fri:Friday:Sat:Saturday";
const char kMonths[] =
    ":Jan:January:Feb:February:Mar:March:Apr:April:May:May:Jun:June:Jul:July:Aug:August:Sep:September"
    ":Oct:October:Nov:November:Dec:December";
const char kFormats[] = "|%a %b %e %T %Y|%m/%d/%y|%H:%M:%S|%I:%M:%S %p";
const char kEmpty[] = "";

TimeInfo make_times() {
    TimeInfo t{};
    t.am_pm = kAmPm;
    t.days = kDays;
    t.abday = kDays;
    t.day = kDays;
    t.months = kMonths;
    t.abmon = kMonths;
    t.mon = kMonths;
    for (auto& f : t.formats) f = kFormats;
    t.era = kEmpty;
    t.alt_digits = kEmpty;
    t.isdst = kEmpty;
    t.tzone = kEmpty;
    return t;
}

// lconv (0x5349d4): the "C" values; the wide separators point at 0x47a79a, an empty wide string
const be<u32> kEmptyWide[1] = {0};
const char kDecimalPoint[] = ".";
const char kFalse[] = "false";
const char kTrue[] = "true";

Lconv make_lconv() {
    Lconv l{};
    l.currency_symbol = kEmpty;
    l.int_curr_symbol = kEmpty;
    l.mon_decimal_point = kEmpty;
    l.mon_grouping = kEmpty;
    l.mon_thousands_sep = kEmpty;
    l.negative_sign = kEmpty;
    l.positive_sign = kEmpty;
    std::memset(l.frac, 0x7f, sizeof(l.frac));
    l.decimal_point = kDecimalPoint;
    l.grouping = kEmpty;
    l.thousands_sep = kEmpty;
    l.frac_grouping = kEmpty;
    l.frac_sep = kEmpty;
    l.false_name = kFalse;
    l.true_name = kTrue;
    l.no = kEmpty;
    l.yes = kEmpty;
    l.w_frac_grouping = kEmptyWide;
    l.w_frac_sep = kEmptyWide;
    return l;
}

CTables make_c_tables() {
    CTables t{};
    t.ctype[0] = 0;
    t.lower[0] = -1;
    t.upper[0] = -1;
    for (u32 c = 0; c < 256; ++c) {
        t.ctype[c + 1] = s16(assets::c_ctype(u8(c)));
        t.lower[c + 1] = s16(assets::c_tolower(u8(c)));
        t.upper[c + 1] = s16(assets::c_toupper(u8(c)));
    }
    return t;
}

}  // namespace

const CTables g_c_tables = make_c_tables();   // @gow1 0047a798 (_Ctype, _Tolotab 0x47aa98, _Touptab 0x47ac9a)

TimeInfo g_times = make_times();   // @gow1 00534b70 _Times
Lconv g_lconv = make_lconv();      // @gow1 005349d4 @gow2 0056fa20 _Locale (the lconv part)

// ---------------------------------------------------------------------------------------------- facet refs

void facet_incref(LocFacet* f) {
    lock_stdio_slot(kLockLocale);
    if (s32(f->refs) != -1) f->refs = s32(f->refs) + 1;
    unlock_stdio_slot(kLockLocale);
}

void facet_release(LocFacet* f) {
    lock_stdio_slot(kLockLocale);
    s32 refs = f->refs;
    if (u32(refs - 1) < 0xfffffffeu) {   // neither 0 nor -1
        refs -= 1;
        f->refs = refs;
    }
    if (refs == 0) {
        unlock_stdio_slot(kLockLocale);
        f->vt->destroy(f);
    } else {
        unlock_stdio_slot(kLockLocale);
    }
}

// ---------------------------------------------------------------------------------------------- _Locimp

// @gow1 003445b8 @gow2 00393370
Locimp* get_global_locale() { return ptr<Locimp>(t_global_locale); }

// @gow1 003445c8 @gow2 00393380
void set_global_locale(Locimp* imp) { t_global_locale = addr_of(imp); }

const LocFacetVt g_locimp_vt = {   // @gow1 004da240 @gow2 00518dd8
    locimp_destruct, locimp_destroy,
};

// _Locimp(transparent): facet(1), no facets, no categories, named "*"
// @gow1 00337d20 @gow2 00386ad8
void locimp_construct(Locimp* self, bool transparent) {
    self->vt = facet_base_vt();
    self->xparent = transparent;
    self->refs = 1;
    self->vt = &g_locimp_vt;
    self->facetcount = 0;
    self->catmask = 0;
    self->facetvec = nullptr;
    new (&self->name) string();
    self->name.assign(kStarName);
}

// ~_Locimp(): release every facet (from the last), free the vector, then the name
static void locimp_tidy(Locimp* self) {
    self->vt = &g_locimp_vt;
    lock_stdio_slot(kLockLocale);
    for (u32 count = self->facetcount; count != 0;) {
        --count;
        if (LocFacet* f = self->facetvec.get()[count]) facet_release(f);
    }
    sdk::free(self->facetvec.get());
    unlock_stdio_slot(kLockLocale);
    std::destroy_at(&self->name);
    self->vt = facet_base_vt();
}

// @gow1 00337a2c @gow2 003867e4 @gow1 00337870 @gow2 00386628
void locimp_destruct(LocFacet* self) { locimp_tidy(static_cast<Locimp*>(self)); }

// @gow1 003376e0 @gow2 00386498
void locimp_destroy(LocFacet* self) {
    locimp_tidy(static_cast<Locimp*>(self));
    mem::free_checked(self);
}

// ---------------------------------------------------------------------------------------------- locale

// locale::_Init(): the thread's global locale, built on first use as the "C" locale (which also becomes
// the classic locale)
// @gow1 00337d90 @gow2 00386b48
Locimp* locale_init() {
    if (Locimp* imp = get_global_locale()) return imp;
    lock_stdio_slot(kLockLocale);
    Locimp* imp = get_global_locale();
    if (!imp) {
        imp = static_cast<Locimp*>(mem::alloc(sizeof(Locimp)));
        if (imp) locimp_construct(imp, false);
        set_global_locale(imp);
        imp->catmask = kAll;
        imp->name.assign(kCName);
        g_clocptr = imp;
        facet_incref(imp);
        g_classic_locale.ptr = g_clocptr;
    }
    unlock_stdio_slot(kLockLocale);
    return imp;
}

// @gow1 00338238 @gow2 00386ff0
const Locale* locale_classic() {
    locale_init();
    return &g_classic_locale;
}

// locale(): the global locale, one more reference
// @gow1 00338260 @gow2 00387018 @gow1 003382c8 @gow2 00387080
Locale* locale_construct(Locale* self) {
    self->ptr = locale_init();
    facet_incref(get_global_locale());
    return self;
}

// locale::empty(): a new transparent _Locimp
// @gow1 00338330 @gow2 003870e8
Locale* locale_empty(Locale* ret) {
    locale_init();
    auto* imp = static_cast<Locimp*>(mem::alloc(sizeof(Locimp)));
    if (imp) locimp_construct(imp, true);
    ret->ptr = imp;
    return ret;
}

// ~locale()
// @gow1 003372c0 @gow2 00386078
void locale_destruct(Locale* self) {
    if (Locimp* imp = self->ptr) facet_release(imp);
}

// operator==(right): the same implementation, or both named alike with a real name (not "*"); name()
// returns copies of _Name
// @gow1 00338390 @gow2 00387148
bool locale_equal(const Locale* self, const Locale* right) {
    if (right->ptr == self->ptr) return true;
    string name(self->ptr->name);
    bool eq = false;
    if (name.compare(string("*")) != 0) {
        string a(self->ptr->name);
        string b(right->ptr->name);
        eq = a.compare(b) == 0;
    }
    return eq;
}

// _Getfacet(id): this locale's facet, else (transparent locales) the global locale's
// @gow1 00337100 @gow2 00385eb8
LocFacet* locale_getfacet(const Locale* self, u32 id) {
    const Locimp* imp = self->ptr;
    LocFacet* f = id < u32(imp->facetcount) ? imp->facetvec.get()[id].get() : nullptr;
    if (f || !imp->xparent) return f;
    const Locimp* global = get_global_locale();
    return id < u32(global->facetcount) ? global->facetvec.get()[id].get() : nullptr;
}

// facet::_Register(): keep the facet on the list _Fac_tidy releases at exit
// @gow1 0033708c @gow2 00385e44
void facet_register(LocFacet* f) {
    if (!g_fac_head) atexit_simple(facet_tidy_all);
    auto* node = static_cast<FacNode*>(mem::alloc(sizeof(FacNode)));
    if (node) {
        node->facet = f;
        node->next = g_fac_head;
    }
    g_fac_head = node;
}

// _Fac_tidy(): release and free every registered facet
// @gow1 00337380 @gow2 00386138
void facet_tidy_all() {
    lock_stdio_slot(kLockLocale);
    while (FacNode* node = g_fac_head) {
        g_fac_head = node->next;
        facet_release(node->facet);
        mem::free_checked(node);
    }
    unlock_stdio_slot(kLockLocale);
}

// ---------------------------------------------------------------------------------------------- _Locinfo

// _Locinfo(name): hold the locale lock, copy the time names, remember the current C locale and switch to
// name ("*" if there is no such locale)
// @gow1 0033922c @gow2 00387fe4 @gow1 00337be8 @gow2 003869a0
Locinfo* locinfo_construct(Locinfo* self, const char* name) {
    self->lock = kLockLocale;
    lock_stdio_slot(kLockLocale);
    std::memcpy(&self->times, get_times(), sizeof(TimeInfo));
    new (&self->oldlocname) string();
    new (&self->newlocname) string();
    self->oldlocname.assign(setlocale_c(kAll, nullptr));
    const char* newname = nullptr;
    if (name) newname = setlocale_c(kAll, name);
    self->newlocname.assign(newname ? newname : kStarName);
    return self;
}

// ~_Locinfo(): restore the old C locale, drop the names, release the lock
// @gow1 00337490 @gow2 00386248 @gow1 003375b8 @gow2 00386370
void locinfo_destruct(Locinfo* self) {
    if (self->oldlocname.size() != 0) setlocale_c(kAll, self->oldlocname.c_str());
    std::destroy_at(&self->newlocname);
    std::destroy_at(&self->oldlocname);
    unlock_stdio_slot(self->lock);
}

// @gow1 00342b68 @gow2 0028bebc @gow2 00391920
const TimeInfo* get_times() { return &g_times; }

// setlocale(category, name): the PS3 C library knows only "C"; a null name queries
// @gow1 00343330 @gow2 003920e8
const char* setlocale_c(s32 /*cat*/, const char* name) {
    if (!name) return kCName;
    return std::strcmp(name, kCName) == 0 ? kCName : nullptr;
}

// @gow1 0031be50 @gow2 0036ac08
Lconv* localeconv_c() { return &g_lconv; }

// ---------------------------------------------------------------------------------------------- _Mutex

// @gow1 0033d26c @gow2 0038c024 @gow1 0033d2b4 @gow2 0038c06c
void mutex_construct(bep<RecLock>* m) {
    auto* lock = static_cast<RecLock*>(mem::alloc(0x28));
    *m = lock;
    rec_create(lock);
}

// @gow1 0033d1ec @gow2 0038bfa4 @gow1 0033d22c @gow2 0038bfe4
void mutex_destruct(bep<RecLock>* m) {
    rec_destroy(m->get());
    mem::free_checked(m->get());
}

// @gow1 0033d1c4 @gow2 0038bf7c
void mutex_lock(bep<RecLock>* m) { rec_lock(m->get()); }

// @gow1 0033d19c @gow2 0038bf54
void mutex_unlock(bep<RecLock>* m) { rec_unlock(m->get()); }

}  // namespace gowc::ps3std
