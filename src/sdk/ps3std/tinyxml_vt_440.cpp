// SuperMedo God of War Collection PC - TinyXML vt methods + istream::get/sentry at 0x443188+.
// Declared as extern "C" fn_* from xml/; implemented here (ps3std owns this address range).
#include <cstring>

#include "gow1/mem/heap.h"
#include "gow1/xml/std_string.h"
#include "gow1/xml/tinyxml.h"
#include "sdk/ps3std/ios_base.h"


namespace gowc::ps3std {

using xml::TiXmlAttribute;
using xml::TiXmlBase;
using xml::TiXmlDocument;
using xml::TiXmlNode;
using xml::str_destruct;

struct IstreamSentry {
    be<u32> stream;  // +0
    u8 ok;           // +4
    u8 _pad[3];
};

inline void* streambuf_of_ios(u8* ios) { return reinterpret_cast<bep<void>*>(ios + 0x28)->get(); }

inline s32 sbumpc_or_uflow(void* sb) {
    if (!sb) return -1;
    auto* w = reinterpret_cast<be<u32>*>(sb);
    u8* gptr = reinterpret_cast<u8*>(uintptr_t(u32(w[8])));
    u8* egptr = reinterpret_cast<u8*>(uintptr_t(u32(w[0xc])));
    if (gptr && egptr && s32(egptr - gptr) >= 1) {
        u8 ch = *gptr;
        w[8] = u32(uintptr_t(gptr + 1));
        auto* c0 = reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(sb) + 0x50);
        auto* c1 = reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(sb) + 0x54);
        *c0 = u64(*c0) + 1;
        *c1 = u64(*c1) + 1;
        return s32(ch);
    }
    u32 vt = u32(*reinterpret_cast<be<u32>*>(sb));
    auto uflow = reinterpret_cast<u32 (*)(void*)>(uintptr_t(*ptr<be<u32>>(vt + 0x20)));
    return uflow ? s32(uflow(sb)) : -1;
}

inline void streambuf_unlock(void* sb) {
    if (!sb) return;
    u32 vt = u32(*reinterpret_cast<be<u32>*>(sb));
    auto fn = reinterpret_cast<void (*)(void*)>(uintptr_t(*ptr<be<u32>>(vt + 0xc)));
    if (fn) fn(sb);
}

inline void streambuf_lock(void* sb) {
    if (!sb) return;
    u32 vt = u32(*reinterpret_cast<be<u32>*>(sb));
    auto fn = reinterpret_cast<void (*)(void*)>(uintptr_t(*ptr<be<u32>>(vt + 8)));
    if (fn) fn(sb);
}

// @gow1 00443188 @gow2 00488520
const TiXmlDocument* document_to_document_const(const TiXmlNode* self) {
    return reinterpret_cast<const TiXmlDocument*>(self);
}
// @gow1 0044318c @gow2 00488524
TiXmlDocument* document_to_document(TiXmlNode* self) { return reinterpret_cast<TiXmlDocument*>(self); }

// @gow1 00443190 @gow2 00488528
void document_destroy(TiXmlBase* self) {
    auto* doc = static_cast<TiXmlDocument*>(self);
    doc->vt = &xml::g_document_vt;
    str_destruct(&doc->errorDesc);
    xml::node_destruct(doc);
    mem::free_checked(doc);
}

// @gow1 00443ab4 @gow2 00488e4c
void document_destruct(TiXmlBase* self) {
    auto* doc = static_cast<TiXmlDocument*>(self);
    doc->vt = &xml::g_document_vt;
    str_destruct(&doc->errorDesc);
    xml::node_destruct(doc);
}

// @gow1 00443a10 @gow2 00488da8
void attribute_destroy(TiXmlBase* self) {
    auto* a = static_cast<TiXmlAttribute*>(self);
    a->vt = &xml::g_attribute_vt;
    str_destruct(&a->value);
    str_destruct(&a->name);
    a->vt = &xml::g_base_vt;
    mem::free_checked(a);
}

// @gow1 00443b60 @gow2 00488ef8
void attribute_destruct_vt(TiXmlBase* self) {
    auto* a = static_cast<TiXmlAttribute*>(self);
    a->vt = &xml::g_attribute_vt;
    str_destruct(&a->value);
    str_destruct(&a->name);
    a->vt = &xml::g_base_vt;
}

}  // namespace gowc::ps3std

extern "C" {

const gowc::xml::TiXmlDocument* fn_00443188(const gowc::xml::TiXmlNode* self) {
    return gowc::ps3std::document_to_document_const(self);
}
gowc::xml::TiXmlDocument* fn_0044318c(gowc::xml::TiXmlNode* self) {
    return gowc::ps3std::document_to_document(self);
}
void fn_00443190(gowc::xml::TiXmlBase* self) { gowc::ps3std::document_destroy(self); }
void fn_00443ab4(gowc::xml::TiXmlBase* self) { gowc::ps3std::document_destruct(self); }
void fn_00443a10(gowc::xml::TiXmlBase* self) { gowc::ps3std::attribute_destroy(self); }
void fn_00443b60(gowc::xml::TiXmlBase* self) { gowc::ps3std::attribute_destruct_vt(self); }

// @gow1 004431f8 @gow2 00488590
void fn_004431f8(void* sentry_raw, void* stream, int noskip) {
    using gowc::u32;
    using gowc::u8;
    auto* s = static_cast<gowc::ps3std::IstreamSentry*>(sentry_raw);
    s->stream = u32(uintptr_t(stream));
    s->ok = 0;

    u8* ios = gowc::xml::stream_ios(stream);
    void* sb = gowc::ps3std::streambuf_of_ios(ios);
    if (sb) gowc::ps3std::streambuf_lock(sb);

    u32 state = *reinterpret_cast<gowc::be<u32>*>(ios + 8);
    if (state != 0) {
        u32 st = state | 2u;
        if (!*reinterpret_cast<gowc::be<u32>*>(ios + 0x28)) st |= 4u;
        gowc::ps3std::ios_clear(reinterpret_cast<gowc::ps3std::IosBase*>(ios), st, false);
        s->ok = 0;
        return;
    }
    (void)noskip;
    s->ok = 1;
}

}  // extern "C"

namespace gowc::ps3std {

// @gow1 00443850 @gow2 00488be8  istream::get()
int istream_get(gowc::xml::StdIStream* in) {
    using gowc::u32;
    using gowc::u8;
    gowc::ps3std::IstreamSentry sentry{};
    *reinterpret_cast<gowc::be<u32>*>(reinterpret_cast<u8*>(in) + 4) = 0;
    fn_004431f8(&sentry, in, 1);
    int ch = -1;
    if (sentry.ok) {
        u8* ios = gowc::xml::stream_ios(in);
        void* sb = gowc::ps3std::streambuf_of_ios(ios);
        ch = int(gowc::ps3std::sbumpc_or_uflow(sb));
        if (ch == -1) {
            u32 st = *reinterpret_cast<gowc::be<u32>*>(ios + 8) | 3u;
            if (!*reinterpret_cast<gowc::be<u32>*>(ios + 0x28)) st |= 4u;
            gowc::ps3std::ios_clear(reinterpret_cast<gowc::ps3std::IosBase*>(ios), st, false);
        } else {
            auto* gcount = reinterpret_cast<gowc::be<u32>*>(reinterpret_cast<u8*>(in) + 4);
            *gcount = u32(*gcount) + 1;
        }
    }
    if (sentry.stream) {
        void* stream = reinterpret_cast<void*>(uintptr_t(u32(sentry.stream)));
        gowc::ps3std::streambuf_unlock(gowc::ps3std::streambuf_of_ios(gowc::xml::stream_ios(stream)));
    }
    return ch;
}

}  // namespace gowc::ps3std
