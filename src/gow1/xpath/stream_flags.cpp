// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath xpath_stream flag helpers
// (unit 135, after the big grammar table at 0x311880).
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

// The stream keeps a packed u32 of lexer/parser flags at +0x38 (inside the token / state object that
// sits on the stream after the base). These four helpers only touch that word.

struct XPathStreamFlags {
    // laid over the object the grammar passes around; only +0x38 is used here
    u8 _pad[0x38];
    be<u32> flags;   // 0x38
};

// @gow1 00313ff8 @gow2 0020c160
void stream_set_flag_30(XPathStreamFlags* self) {
    self->flags = u32(self->flags) | 0x40000000u;
}

// rlwinm f,f,1,1,31 then rotlwi f,f,31: rotate left, drop the top bit, rotate back = clear bit 30.
// @gow1 00314008 @gow2 0020c170
void stream_rotate_flags_left(XPathStreamFlags* self) {
    self->flags = u32(self->flags) & ~0x40000000u;
}

// @gow1 0031401c @gow2 0020c184
u32 stream_flag_31(XPathStreamFlags* self) { return u32(self->flags) >> 31; }

// @gow1 0031402c @gow2 0020c194
u32 stream_flag_29(XPathStreamFlags* self) { return (u32(self->flags) >> 29) & 1; }

}  // namespace gowc::xpath
