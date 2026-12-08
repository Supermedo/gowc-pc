// SuperMedo God of War Collection PC - the PS3 C++ library: std::locale and the C library's locale data
// (Dinkumware locale0.cpp / xlocinfo, 0x337000..0x3392ff, 0x342b68, 0x343330, 0x3445b8; localeconv 0x31be50).
//
// Objects keep their PS3 layouts; they live in game memory (operator new = mem::alloc) and the iostream
// instantiations in gow1/xml read them inline:
//   locale::facet   {vt, _Refs}                     8 bytes; _Refs -1 = static (never released)
//   locale::_Locimp : facet {_Facetvec (C malloc'd), _Facetcount, _Catmask, _Xparent, string _Name}  0x34
//   locale          {_Locimp* _Ptr}                 4 bytes
//   _Locinfo        {_Lockit, _Times copy, string _Oldlocname, string _Newlocname}                  0x90
// _Lockit(n) is the C library's lock table slot n (0x32300c / 0x322f90, recursive): 0 = locale, 2 = streams.
#pragma once
#include "gowc/types.h"
#include "sdk/ps3std/string.h"

namespace gowc::ps3std {

struct LocFacet;
struct LocFacetVt {
    void (*dtor)(LocFacet* self);      // 0x00
    void (*destroy)(LocFacet* self);   // 0x04 deleting destructor
};

// std::locale::facet
struct LocFacet {
    bep<const LocFacetVt> vt;   // 0x00
    be<s32> refs;               // 0x04 _Refs
};
GOWC_SIZE(LocFacet, 8);

// std::locale::_Locimp
struct Locimp : LocFacet {
    bep<bep<LocFacet>> facetvec;   // 0x08 _Facetvec (C library realloc'd array)
    be<u32> facetcount;            // 0x0c _Facetcount
    be<s32> catmask;               // 0x10 _Catmask (0x3f = all, set for the "C" locale)
    u8 xparent;                    // 0x14 _Xparent: look up missing facets in the global locale
    u8 _pad15[3];
    string name;                   // 0x18 _Name ("*" until named)
};
GOWC_SIZE(Locimp, 0x34);

// std::locale
struct Locale {
    bep<Locimp> ptr;   // 0x00 _Ptr
};
GOWC_SIZE(Locale, 4);

// the C library's time names (_Tinfo, 0x534b70); _Locinfo keeps a copy
struct TimeInfo {
    bep<const char> am_pm;        // 0x00 ":AM:PM"
    bep<const char> days;         // 0x04 ":Sun:Sunday:..."
    bep<const char> abday;        // 0x08
    bep<const char> day;          // 0x0c
    bep<const char> months;       // 0x10 ":Jan:January:..."
    bep<const char> abmon;        // 0x14
    bep<const char> mon;          // 0x18
    bep<const char> formats[10];  // 0x1c _Formats, d_t/d/t/t_ampm and the era ones: all "|%a %b %e %T %Y|..."
    bep<const char> era;          // 0x44
    bep<const char> alt_digits;   // 0x48
    bep<const char> isdst;        // 0x4c
    bep<const char> tzone;        // 0x50
};
GOWC_SIZE(TimeInfo, 0x54);

// std::_Locinfo
struct Locinfo {
    be<s32> lock;              // 0x00 _Lockit (_LOCK_LOCALE, held for the object's lifetime)
    TimeInfo times;            // 0x04 _Times
    string oldlocname;         // 0x58 _Oldlocname (setlocale(LC_ALL, 0) at construction)
    string newlocname;         // 0x74 _Newlocname
};
GOWC_OFFSET(Locinfo, oldlocname, 0x58);
GOWC_OFFSET(Locinfo, newlocname, 0x74);
GOWC_SIZE(Locinfo, 0x90);

// the C library's struct lconv (0x5349d4) with Dinkumware's extra members
struct Lconv {
    bep<const char> currency_symbol;     // 0x00
    bep<const char> int_curr_symbol;     // 0x04
    bep<const char> mon_decimal_point;   // 0x08
    bep<const char> mon_grouping;        // 0x0c
    bep<const char> mon_thousands_sep;   // 0x10
    bep<const char> negative_sign;       // 0x14
    bep<const char> positive_sign;       // 0x18
    char frac[14];                       // 0x1c frac_digits .. int_p_sign_posn, all CHAR_MAX (0x7f)
    u8 _pad2a[2];
    bep<const char> decimal_point;       // 0x2c "."
    bep<const char> grouping;            // 0x30 ""
    bep<const char> thousands_sep;       // 0x34 ""
    bep<const char> frac_grouping;       // 0x38 _Frac_grouping
    bep<const char> frac_sep;            // 0x3c _Frac_sep
    bep<const char> false_name;          // 0x40 _False "false"
    bep<const char> true_name;           // 0x44 _True "true"
    bep<const char> no;                  // 0x48 _No
    bep<const char> yes;                 // 0x4c _Yes
    bep<const void> w_frac_grouping;     // 0x50 the wide (4-byte wchar_t) separators
    bep<const void> w_frac_sep;          // 0x54
};
GOWC_OFFSET(Lconv, decimal_point, 0x2c);
GOWC_OFFSET(Lconv, false_name, 0x40);
GOWC_SIZE(Lconv, 0x58);

// the C library's "C" character tables (0x47a798 _Ctype, 0x47aa98 _Tolotab, 0x47ac9a _Touptab): 257
// big-endian shorts each, [0] for EOF (-1), so &table[1] is indexable by -1..255
struct CTables {
    be<s16> ctype[257];
    be<s16> lower[257];
    be<s16> upper[257];
};
extern const CTables g_c_tables;

extern be<u32> g_locale_id_cnt;   // 0x811a3c locale::id::_Id_cnt

// _Lockit: lock / unlock the C library's lock table slot (0x32300c / 0x322f90)
void lock_stdio_slot(s32 idx);
void unlock_stdio_slot(s32 idx);
void lock_file(void* f);     // 0x323058 _Lockfile
void unlock_file(void* f);   // 0x322fdc _Unlockfile
void locks_init();           // 0x323088 _Initlocks
void locks_fini();           // 0x323180 _Termlocks
const be<s16>* get_ptolower();   // 0x3231dc _Getptolower
const be<s16>* get_ptoupper();   // 0x3231e8 _Getptoupper

// facet::_Incref / _Decref (inlined everywhere): under _Lockit(_LOCK_LOCALE); -1 refs never change.
// release() deletes the facet through its deleting destructor when the count reaches 0.
void facet_incref(LocFacet* f);
void facet_release(LocFacet* f);

Locimp* get_global_locale();             // 0x3445b8 _Getgloballocale (thread-local)
void set_global_locale(Locimp* imp);     // 0x3445c8 _Setgloballocale
void locimp_construct(Locimp* self, bool transparent);   // 0x337d20 _Locimp::_Locimp(bool)
void locimp_destruct(LocFacet* self);    // 0x337a2c / 0x337870
void locimp_destroy(LocFacet* self);     // 0x3376e0
Locimp* locale_init();                   // 0x337d90 locale::_Init
const Locale* locale_classic();          // 0x338238 locale::classic
Locale* locale_construct(Locale* self);  // 0x338260 / 0x3382c8 locale::locale()
Locale* locale_empty(Locale* ret);       // 0x338330 locale::empty
void locale_destruct(Locale* self);      // 0x3372c0 locale::~locale
bool locale_equal(const Locale* self, const Locale* right);   // 0x338390 locale::operator==
LocFacet* locale_getfacet(const Locale* self, u32 id);   // 0x337100 locale::_Getfacet
void facet_register(LocFacet* f);        // 0x33708c locale::facet::_Register
void facet_tidy_all();                   // 0x337380 _Fac_tidy (atexit)

Locinfo* locinfo_construct(Locinfo* self, const char* name);   // 0x33922c / 0x337be8 _Locinfo(const char*)
void locinfo_destruct(Locinfo* self);                          // 0x337490 / 0x3375b8 ~_Locinfo

const TimeInfo* get_times();                          // 0x342b68 _Getptimes
const char* setlocale_c(s32 cat, const char* name);   // 0x343330 setlocale (only "C" exists)
Lconv* localeconv_c();                                // 0x31be50 localeconv

// _Mutex: a heap RecLock (0x28 bytes) behind a pointer
struct RecLock;
void mutex_construct(bep<RecLock>* m);   // 0x33d26c / 0x33d2b4
void mutex_destruct(bep<RecLock>* m);    // 0x33d1ec / 0x33d22c
void mutex_lock(bep<RecLock>* m);        // 0x33d1c4
void mutex_unlock(bep<RecLock>* m);      // 0x33d19c

}  // namespace gowc::ps3std
