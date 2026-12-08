// SuperMedo God of War Collection PC - decompiled GOW1: tinyxml.cpp, second half (0x2fac68..0x3010fc).
//
// Documents (construction, loading, error state), declarations, text and attribute values, element
// copying and attribute setting by C string, streaming of attributes/text/declarations, and the
// small TiXmlBase helpers (UTF-8 encoding, character classes, whitespace, StringEqual, Stamp).
#include <cctype>
#include <cstdio>
#include <cstring>

#include "gow1/mem/heap.h"
#include "sdk/cxxrt.h"
#include "gow1/xml/iostream.h"
#include "gow1/xml/tinyxml.h"

extern "C" {
extern gowc::u8 g_008106ac;                 // this file's ios_base::Init object
extern gowc::u8 g_008106ad;                 // this file's _Winit object
}

namespace gowc::xml {

// ---------------------------------------------------------------------------------------------- TiXmlDocument

// ClearError(), inlined into the constructors
static void document_clear_error(TiXmlDocument* self) {
    self->error = false;
    self->errorId = 0;
    str_assign(&self->errorDesc, "");
    self->errorLocation.row = 0;
    self->errorLocation.col = 0;
}

// The members every TiXmlDocument constructor sets up before its body
static void document_construct_members(TiXmlDocument* self) {
    node_construct(self, NODE_DOCUMENT);
    self->vt = &g_document_vt;
    str_construct(&self->errorDesc);
    self->errorLocation.row = -1;
    self->errorLocation.col = -1;
    self->useMicrosoftBOM = false;
    self->tabsize = 4;
}

// TiXmlDocument()
// @gow1 002fac68 @gow2 0034bb20
// @gow1 002fce08 @gow2 0034dcc0
void document_construct(TiXmlDocument* self) {
    document_construct_members(self);
    document_clear_error(self);
}

// TiXmlDocument(const char* documentName)
// @gow1 002fc650 @gow2 0034d508
// @gow1 002fd550 @gow2 0034e408
void document_construct(TiXmlDocument* self, const char* document_name) {
    document_construct_members(self);
    str_assign(&self->value, document_name);
    document_clear_error(self);
}

// TiXmlDocument(const std::string& documentName)
// @gow1 002fc41c @gow2 0034d2d4
// @gow1 002fc990 @gow2 0034d848
void document_construct(TiXmlDocument* self, const StdString* document_name) {
    document_construct_members(self);
    str_assign(&self->value, document_name);
    document_clear_error(self);
}

// Reads the whole file, turns CR LF and lone CR into LF, and parses the result. The read buffer is
// not freed when fread fails (as in the PS3 code).
// @gow1 002fd890 @gow2 0034e748
bool document_load_file(TiXmlDocument* self, File* file, TiXmlEncoding encoding) {
    if (!file) {
        document_set_error(self, TIXML_ERROR_OPENING_FILE, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
        return false;
    }

    // Delete the existing data
    node_clear(self);
    self->location.row = -1;
    self->location.col = -1;

    fn_0031bab8(file, 0, 2);   // SEEK_END
    s32 length = fn_0031bb2c(file);
    fn_0031bab8(file, 0, 0);   // SEEK_SET

    if (length == 0) {
        document_set_error(self, TIXML_ERROR_DOCUMENT_EMPTY, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
        return false;
    }

    StdString data;
    str_construct(&data);
    str_reserve(&data, u32(length));

    char* buf = static_cast<char*>(mem::alloc(u32(length) + 1));
    buf[0] = 0;
    if (fn_0031b8b4(buf, u32(length), 1, file) != 1) {
        document_set_error(self, TIXML_ERROR_OPENING_FILE, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
        str_destruct(&data);
        return false;
    }
    buf[length] = 0;

    const char* last_pos = buf;
    const char* p = buf;
    while (*p) {
        if (*p == '\n') {
            str_append(&data, last_pos, u32(p - last_pos + 1));   // the LF too
            ++p;
            last_pos = p;
        } else if (*p == '\r') {
            if (p - last_pos > 0) str_append(&data, last_pos, u32(p - last_pos));
            str_push_back(&data, '\n');
            if (p[1] == '\n') {
                p += 2;
            } else {
                ++p;
            }
            last_pos = p;
        } else {
            ++p;
        }
    }
    if (p != last_pos) str_append(&data, last_pos, u32(p - last_pos));
    mem::free_checked(buf);

    parse(self, data.c_str(), nullptr, encoding);
    bool ok = !self->error;
    str_destruct(&data);
    return ok;
}

// The document's value becomes filename
// @gow1 002fdfe8 @gow2 0034eea0
bool document_load_file(TiXmlDocument* self, const char* filename, TiXmlEncoding encoding) {
    str_assign(&self->value, filename);
    File* file = fn_0031b530(self->value.c_str(), "rb");
    if (!file) {
        document_set_error(self, TIXML_ERROR_OPENING_FILE, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
        return false;
    }
    bool result = document_load_file(self, file, encoding);
    fn_0031b150(file);
    return result;
}

// Loads the file named by the document's value
// @gow1 002fe234 @gow2 0034f0ec
bool document_load_file(TiXmlDocument* self, TiXmlEncoding encoding) {
    StringToBuffer f;
    string_to_buffer_construct(&f, &self->value);
    bool result = f.buffer && document_load_file(self, f.buffer.get(), encoding);
    string_to_buffer_destruct(&f);
    return result;
}

// ---------------------------------------------------------------------------------------------- TiXmlText

// @gow1 00300784 @gow2 0035163c
void text_copy_to(const TiXmlText* self, TiXmlText* target) {
    node_copy_to(self, target);
    target->cdata = self->cdata;
}

// new TiXmlText(""), then CopyTo
// @gow1 002fae60 @gow2 0034bd18
TiXmlNode* text_clone(const TiXmlNode* self) {
    auto* clone = static_cast<TiXmlText*>(mem::alloc(sizeof(TiXmlText)));
    node_construct(clone, NODE_TEXT);
    clone->vt = &g_text_vt;
    str_assign(&clone->value, "");
    clone->cdata = false;
    text_copy_to(static_cast<const TiXmlText*>(self), clone);
    return clone;
}

// <![CDATA[value]]>, or the value with entities escaped
// @gow1 002fd464 @gow2 0034e31c
void text_stream_out(const TiXmlBase* self, StdOStream* out) {
    auto* t = static_cast<const TiXmlText*>(self);
    if (t->cdata) {
        ostream_put_cstr(ostream_put_string(ostream_put_cstr(out, "<![CDATA["), &t->value), "]]>");
    } else {
        base_put_string(&t->value, out);
    }
}

// True if the text is only whitespace
// @gow1 00300f44 @gow2 00351dfc
bool text_blank(const TiXmlText* self) {
    for (u32 i = 0; i < self->value.length(); ++i) {
        if (!base_is_white_space(self->value.c_str()[i])) return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------- TiXmlAttribute

// @gow1 002fb048 @gow2 0034bf00
void attribute_set_int_value(TiXmlAttribute* self, int value) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%d", value);
    str_assign(&self->value, buf);
}

// @gow1 002fb1dc @gow2 0034c094
void attribute_set_double_value(TiXmlAttribute* self, double value) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), "%lf", value);
    str_assign(&self->value, buf);
}

// name="value", or name='value' when the value holds a double quote
// @gow1 002fcbc4 @gow2 0034da7c
void attribute_print(const TiXmlBase* self, File* cfile, s32 /*depth*/) {
    auto* a = static_cast<const TiXmlAttribute*>(self);
    StdString n, v;
    str_construct(&n);
    str_construct(&v);
    base_put_string(&a->name, &n);
    base_put_string(&a->value, &v);
    if (str_find(&a->value, '\"') == StdString::npos) {
        fn_00324568(cfile, "%s=\"%s\"", n.c_str(), v.c_str());
    } else {
        fn_00324568(cfile, "%s='%s'", n.c_str(), v.c_str());
    }
    str_destruct(&v);
    str_destruct(&n);
}

// @gow1 002fd000 @gow2 0034deb8
void attribute_stream_out(const TiXmlBase* self, StdOStream* out) {
    auto* a = static_cast<const TiXmlAttribute*>(self);
    const char* quote;
    if (str_find(&a->value, '\"') != StdString::npos) {
        base_put_string(&a->name, out);
        quote = "'";
    } else {
        base_put_string(&a->name, out);
        quote = "\"";
    }
    ostream_put_cstr(ostream_put_cstr(out, "="), quote);
    base_put_string(&a->value, out);
    ostream_put_cstr(out, quote);
}

// ---------------------------------------------------------------------------------------------- TiXmlDeclaration

// TiXmlDeclaration(const char* version, const char* encoding, const char* standalone)
// @gow1 002fb9bc @gow2 0034c874
// @gow1 002fbeec @gow2 0034cda4
void declaration_construct(TiXmlDeclaration* self, const char* version, const char* encoding,
                           const char* standalone) {
    node_construct(self, NODE_DECLARATION);
    self->vt = &g_declaration_vt;
    str_construct(&self->version);
    str_construct(&self->encoding);
    str_construct(&self->standalone);
    str_assign(&self->version, version);
    str_assign(&self->encoding, encoding);
    str_assign(&self->standalone, standalone);
}

// @gow1 002fe4b4 @gow2 0034f36c
void declaration_copy_to(const TiXmlDeclaration* self, TiXmlDeclaration* target) {
    node_copy_to(self, target);
    str_assign(&target->version, &self->version);
    str_assign(&target->encoding, &self->encoding);
    str_assign(&target->standalone, &self->standalone);
}

// operator=: Clear() then copy.CopyTo(this)
// @gow1 002fb374 @gow2 0034c22c
void declaration_assign(TiXmlDeclaration* self, const TiXmlDeclaration* copy) {
    node_clear(self);
    declaration_copy_to(copy, self);
}

// TiXmlDeclaration(const TiXmlDeclaration&)
// @gow1 002fb4ac @gow2 0034c364
// @gow1 002fb658 @gow2 0034c510
void declaration_construct_copy(TiXmlDeclaration* self, const TiXmlDeclaration* copy) {
    node_construct(self, NODE_DECLARATION);
    self->vt = &g_declaration_vt;
    str_construct(&self->version);
    str_construct(&self->encoding);
    str_construct(&self->standalone);
    declaration_copy_to(copy, self);
}

// @gow1 002fb804 @gow2 0034c6bc
TiXmlNode* declaration_clone(const TiXmlNode* self) {
    auto* clone = static_cast<TiXmlDeclaration*>(mem::alloc(sizeof(TiXmlDeclaration)));
    node_construct(clone, NODE_DECLARATION);
    clone->vt = &g_declaration_vt;
    str_construct(&clone->version);
    str_construct(&clone->encoding);
    str_construct(&clone->standalone);
    declaration_copy_to(static_cast<const TiXmlDeclaration*>(self), clone);
    return clone;
}

// <?xml version="..." encoding="..." standalone="..." ?> with the empty parts left out
// @gow1 002fd278 @gow2 0034e130
void declaration_stream_out(const TiXmlBase* self, StdOStream* out) {
    auto* d = static_cast<const TiXmlDeclaration*>(self);
    ostream_put_cstr(out, "<?xml ");
    if (!d->version.empty()) {
        ostream_put_cstr(out, "version=\"");
        base_put_string(&d->version, out);
        ostream_put_cstr(out, "\" ");
    }
    if (!d->encoding.empty()) {
        ostream_put_cstr(out, "encoding=\"");
        base_put_string(&d->encoding, out);
        ostream_put_cstr(out, "\" ");
    }
    if (!d->standalone.empty()) {
        ostream_put_cstr(out, "standalone=\"");
        base_put_string(&d->standalone, out);
        ostream_put_cstr(out, "\" ");
    }
    ostream_put_cstr(out, "?>");
}

// ---------------------------------------------------------------------------------------------- TiXmlComment / TiXmlUnknown

// @gow1 002fe304 @gow2 0034f1bc
void comment_copy_to(const TiXmlComment* self, TiXmlComment* target) { node_copy_to(self, target); }

// @gow1 002ffca8 @gow2 00350b60
void unknown_copy_to(const TiXmlUnknown* self, TiXmlUnknown* target) { node_copy_to(self, target); }

// ---------------------------------------------------------------------------------------------- TiXmlElement

// Sets an existing attribute's value or appends a new attribute (no check on the allocation)
// @gow1 002fe8cc @gow2 0034f784
void element_set_attribute(TiXmlElement* self, const char* name, const char* value) {
    StdString n, v;
    str_construct(&n);
    str_assign(&n, name);
    str_construct(&v);
    str_assign(&v, value);

    TiXmlAttribute* node = attribute_set_find(&self->attributeSet, &n);
    if (node) {
        str_assign(&node->value, value);
    } else {
        // new TiXmlAttribute(name, value)
        auto* attrib = static_cast<TiXmlAttribute*>(mem::alloc(sizeof(TiXmlAttribute)));
        base_construct(attrib, &g_base_vt);
        attrib->vt = &g_attribute_vt;
        str_construct(&attrib->name);
        str_construct(&attrib->value);
        str_assign(&attrib->name, name);
        str_assign(&attrib->value, value);
        attrib->document = nullptr;
        attrib->prev = nullptr;
        attrib->next = nullptr;
        // attributeSet.Add
        TiXmlAttribute* sentinel = &self->attributeSet.sentinel;
        TiXmlAttribute* old_prev = sentinel->prev;
        attrib->next = sentinel;
        attrib->prev = old_prev;
        sentinel->prev = attrib;
        old_prev->next = attrib;
    }
    str_destruct(&v);
    str_destruct(&n);
}

// @gow1 002ff19c @gow2 00350054
void element_set_attribute(TiXmlElement* self, const char* name, int value) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%d", value);
    element_set_attribute(self, name, buf);
}

// @gow1 002ff12c @gow2 0034ffe4
void element_set_double_attribute(TiXmlElement* self, const char* name, double value) {
    char buf[256];
    std::snprintf(buf, sizeof(buf), "%f", value);
    element_set_attribute(self, name, buf);
}

// Node part, every attribute, and clones of every child
// @gow1 002fef84 @gow2 0034fe3c
void element_copy_to(const TiXmlElement* self, TiXmlElement* target) {
    node_copy_to(self, target);

    const TiXmlAttribute* first = self->attributeSet.sentinel.next;
    for (const TiXmlAttribute* attrib = first == &self->attributeSet.sentinel ? nullptr : first; attrib;
         attrib = attribute_next(attrib)) {
        element_set_attribute(target, attrib->name.c_str(), attrib->value.c_str());
    }

    for (const TiXmlNode* node = self->firstChild; node; node = node->next) {
        node_link_end_child(target, clone(node));
    }
}

// operator=: ClearThis() then base.CopyTo(this)
// @gow1 002ff208 @gow2 003500c0
void element_assign(TiXmlElement* self, const TiXmlElement* base) {
    element_clear_this(self);
    element_copy_to(base, self);
}

// TiXmlElement(const TiXmlElement&)
// @gow1 002ff480 @gow2 00350338
// @gow1 002ffa10 @gow2 003508c8
void element_construct_copy(TiXmlElement* self, const TiXmlElement* copy) {
    node_construct(self, NODE_ELEMENT);
    self->vt = &g_element_vt;
    attribute_set_construct(&self->attributeSet);
    self->firstChild = nullptr;
    self->lastChild = nullptr;
    element_copy_to(copy, self);
}

// new TiXmlElement(Value()), then CopyTo
// @gow1 002ff718 @gow2 003505d0
TiXmlNode* element_clone(const TiXmlNode* self) {
    auto* clone = static_cast<TiXmlElement*>(mem::alloc(sizeof(TiXmlElement)));
    element_construct(clone, self->value.c_str());
    element_copy_to(static_cast<const TiXmlElement*>(self), clone);
    return clone;
}

// ---------------------------------------------------------------------------------------------- operator<<(string&, node)

// basic_stringbuf::str() (inlined): [pbase, max(pptr, seekhigh)) when writable, else
// [eback, egptr) when readable, else empty
void ostringstream_str(const OStringStream* os, StdString* result) {
    str_construct(result);
    const StringBuf* sb = &os->sb;
    u32 state = sb->mystate;
    if (!(state & kSbConstant) && sb->ipnext->get() != nullptr) {
        const char* first = sb->ipfirst->get();
        const char* end = sb->ipnext->get();
        if (end <= sb->seekhigh.get()) end = sb->seekhigh.get();
        str_assign(result, first, u32(end - first));
    } else if (!(state & kSbNoread) && sb->ignext->get() != nullptr) {
        const char* first = sb->igfirst->get();
        str_assign(result, first, u32(sb->igend->get() - first));
    }
}

// out += the node streamed through a std::ostringstream (its destructor inlined: ~basic_ostringstream)
// @gow1 002ffe58 @gow2 00350d10
StdString* string_put_node(StdString* out, const TiXmlNode* base) {
    OStringStream os;
    ostringstream_construct(&os, 2);   // ios::out
    stream_out(base, &os);
    StdString s;
    ostringstream_str(&os, &s);
    str_append(out, &s);
    str_destruct(&s);
    ostringstream_destruct(&os);
    return out;
}

// ---------------------------------------------------------------------------------------------- TiXmlBase helpers

// Writes input as 1 to 4 UTF-8 bytes; length 0 when it is out of range
// @gow1 00300968 @gow2 00351820
void base_convert_utf32_to_utf8(u32 input, char* output, s32* length) {
    const u32 BYTE_MASK = 0xbf;
    const u32 BYTE_MARK = 0x80;

    if (input < 0x80) {
        *length = 1;
    } else if (input < 0x800) {
        *length = 2;
    } else if (input < 0x10000) {
        *length = 3;
    } else if (input < 0x200000) {
        *length = 4;
    } else {
        *length = 0;
        return;
    }

    output += *length;
    switch (*length) {
    case 4:
        --output;
        *output = char((input | BYTE_MARK) & BYTE_MASK);
        input >>= 6;
        [[fallthrough]];
    case 3:
        --output;
        *output = char((input | BYTE_MARK) & BYTE_MASK);
        input >>= 6;
        [[fallthrough]];
    case 2:
        --output;
        *output = char((input | BYTE_MARK) & BYTE_MASK);
        input >>= 6;
        [[fallthrough]];
    case 1:
        --output;
        *output = char(input | g_first_byte_mark[*length]);
    }
}

// isalpha for ASCII; every byte from 127 up counts as a letter (UTF-8 lead/trail bytes)
// @gow1 00300a7c @gow2 00351934
int base_is_alpha(u8 any_byte, TiXmlEncoding /*encoding*/) {
    if (any_byte < 127) return std::isalpha(any_byte);
    return 1;
}

// @gow1 00300ab0 @gow2 00351968
int base_is_alnum(u8 any_byte, TiXmlEncoding /*encoding*/) {
    if (any_byte < 127) return std::isalnum(any_byte);
    return 1;
}

// Advances the cursor from the last stamp to now, counting rows, tab stops and UTF-8 characters
// @gow1 00300ae4 @gow2 0035199c
void parsing_data_stamp(TiXmlParsingData* self, const char* now, TiXmlEncoding encoding) {
    const s32 tabsize = self->tabsize;
    if (tabsize < 1) return;

    s32 row = self->cursor.row;
    s32 col = self->cursor.col;
    const char* p = self->stamp.get();

    while (p < now) {
        const u8* pu = reinterpret_cast<const u8*>(p);
        switch (*pu) {
        case 0:
            // Out of input: the cursor is left as it was
            return;
        case '\r':
            ++row;
            col = 0;
            ++p;
            if (*p == '\n') ++p;
            break;
        case '\n':
            ++row;
            col = 0;
            ++p;
            if (*p == '\r') ++p;
            break;
        case '\t':
            ++p;
            col = (col / tabsize + 1) * tabsize;
            break;
        case 0xef:
            if (encoding == TIXML_ENCODING_UTF8) {
                if (p[1] && p[2]) {
                    // BOM and the two non-characters do not move the column
                    if ((pu[1] == 0xbb && pu[2] == 0xbf) || (pu[1] == 0xbf && pu[2] == 0xbe) ||
                        (pu[1] == 0xbf && pu[2] == 0xbf)) {
                        p += 3;
                    } else {
                        p += 3;
                        ++col;
                    }
                }
            } else {
                ++p;
                ++col;
            }
            break;
        default:
            if (encoding == TIXML_ENCODING_UTF8) {
                s32 step = g_utf8_byte_table[*pu];
                if (step == 0) step = 1;
                p += step;
                ++col;
            } else {
                ++p;
                ++col;
            }
            break;
        }
    }
    self->cursor.row = row;
    self->cursor.col = col;
    self->stamp = p;
}

// Skips whitespace, and in UTF-8 also the BOM and the two non-characters EF BF BE / EF BF BF.
// Null for a null or empty input.
// @gow1 00300c6c @gow2 00351b24
const char* base_skip_white_space(const char* p, TiXmlEncoding encoding) {
    if (!p || !*p) return nullptr;
    if (encoding == TIXML_ENCODING_UTF8) {
        while (*p) {
            const u8* pu = reinterpret_cast<const u8*>(p);
            if (pu[0] == 0xef && pu[1] == 0xbb && pu[2] == 0xbf) {
                p += 3;
                continue;
            }
            if (pu[0] == 0xef && pu[1] == 0xbf && pu[2] == 0xbe) {
                p += 3;
                continue;
            }
            if (pu[0] == 0xef && pu[1] == 0xbf && pu[2] == 0xbf) {
                p += 3;
                continue;
            }
            if (base_is_white_space(*p)) {
                ++p;
            } else {
                break;
            }
        }
    } else {
        while (*p && base_is_white_space(*p)) ++p;
    }
    return p;
}

// ToLower(): tolower, but in UTF-8 only for ASCII
static int to_lower(int v, TiXmlEncoding encoding) {
    if (encoding == TIXML_ENCODING_UTF8) {
        if (v < 128) return std::tolower(v);
        return v;
    }
    return std::tolower(v);
}

// True if p starts with tag
// @gow1 00300dac @gow2 00351c64
bool base_string_equal(const char* p, const char* tag, bool ignore_case, TiXmlEncoding encoding) {
    if (!p || !*p) return false;
    const char* q = p;
    if (ignore_case) {
        while (*q && *tag && to_lower(u8(*q), encoding) == to_lower(u8(*tag), encoding)) {
            ++q;
            ++tag;
        }
    } else {
        while (*q && *tag && *q == *tag) {
            ++q;
            ++tag;
        }
    }
    return *tag == 0;
}

// ---------------------------------------------------------------------------------------------- static initialization

}  // namespace gowc::xml
