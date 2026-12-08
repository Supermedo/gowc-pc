// SuperMedo God of War Collection PC - the PS3 C++ library: std::ios_base (Dinkumware, PS3 layout).
//
// ios_base is the first 0x28 bytes of every basic_ios (gow1/xml/iostream.h Ios extends it with the
// stream buffer, tie and fill character).
#pragma once
#include "gowc/types.h"

namespace gowc::ps3std {

struct Locale;
struct IosBase;

using IosCallback = void(s32 event, IosBase* ios, s32 index);   // ios_base::event_callback

// _Iosarray: one iword/pword element
struct IosArray {
    bep<IosArray> next;   // 0x00 _Next
    be<s32> index;        // 0x04 _Index
    be<s32> lo;           // 0x08 _Lo (iword)
    bep<void> vp;         // 0x0c _Vp (pword)
};
GOWC_SIZE(IosArray, 0x10);

struct IosBaseVt {
    void (*dtor)(IosBase* self);      // 0x00
    void (*destroy)(IosBase* self);   // 0x04 deleting destructor
};

struct IosBase {
    bep<const void> vt;   // 0x00 IosBaseVt or a derived stream vtable
    be<s32> stdstr;       // 0x04 _Stdstr (standard stream slot, 0 = none)
    be<u32> state;        // 0x08 _Mystate
    be<u32> except;       // 0x0c _Except
    be<u32> fmtfl;        // 0x10 _Fmtfl
    be<s32> prec;         // 0x14 _Prec
    be<s32> wide;         // 0x18 _Wide
    bep<IosArray> arr;    // 0x1c _Arr
    bep<void> calls;      // 0x20 _Calls (_Fnarray list)
    bep<Locale> ploc;     // 0x24 _Ploc
};
GOWC_OFFSET(IosBase, ploc, 0x24);
GOWC_SIZE(IosBase, 0x28);

// the standard stream table (0x811790): _Sync refcounts, then the streams by _Stdstr slot (1..7, 8 when
// all are taken)
struct StdStreamTable {
    u8 refs[0xc];              // 0x00
    bep<IosBase> streams[9];   // 0x0c
};

enum : s32 { kEraseEvent = 0, kImbueEvent = 1, kCopyfmtEvent = 2 };
enum : u32 { kSkipws = 0x1, kDec = 0x200 };

extern const IosBaseVt g_ios_base_vt;   // 0x4da150

void ios_callfns(IosBase* self, s32 event);                               // 0x333e88 _Callfns
void ios_tidy(IosBase* self);                                             // 0x333f10 _Tidy
void ios_register_callback(IosBase* self, IosCallback* fn, s32 index);    // 0x333fa8
void ios_base_destruct(IosBase* self);                                    // 0x334010 / 0x3344d0
void ios_base_destroy(IosBase* self);                                     // 0x334368
void ios_addstd(IosBase* self);                                           // 0x334148 _Addstd
Locale* ios_imbue(Locale* ret, IosBase* self, const Locale* loc);         // 0x3341f8 imbue
void ios_clear(IosBase* self, u32 state, bool reraise);                   // 0x334608 clear
IosArray* ios_findarr(IosBase* self, s32 idx);                            // 0x335214 _Findarr
void ios_init(IosBase* self);                                             // 0x335388 _Init
IosBase* ios_copyfmt(IosBase* self, const IosBase* right);                // 0x33541c copyfmt

}  // namespace gowc::ps3std
