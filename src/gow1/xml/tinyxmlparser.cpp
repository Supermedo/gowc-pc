// SuperMedo God of War Collection PC - decompiled GOW1: tinyxmlparser.cpp (0x3010fc..0x307380).
//
// TinyXML 2.4.3's parser: names, entities, text, and the Parse/StreamIn methods of every node type. The
// Parse functions are what the game uses (TiXmlDocument::LoadFile → Parse). The StreamIn functions are
// only reachable from operator>>(std::istream&, TiXmlNode&) (0x2f7590), which nothing in GOW1 calls; they
// are decompiled all the same, on top of the PS3 std::istream (the port has no native one yet, so peek()
// stops the program with a message).
#include <cstring>

#include "gow1/mem/heap.h"
#include "sdk/cxxrt.h"
#include "gowc/arena.h"
#include "gow1/xml/tinyxml.h"

extern "C" {
extern gowc::u8 g_008106ae;        // this file's ios_base::Init object
extern gowc::u8 g_008106af;        // this file's _Winit object
}

namespace gowc::xml {

namespace {

// ---- inline pieces of tinyxml.h used here

// TiXmlNode subclass constructors (inlined at every `new`)
TiXmlText* new_text(const char* initial) {
    auto* t = static_cast<TiXmlText*>(mem::alloc(sizeof(TiXmlText)));
    node_construct(t, NODE_TEXT);
    t->vt = &g_text_vt;
    str_assign(&t->value, initial);
    t->cdata = false;
    return t;
}

TiXmlNode* new_plain_node(NodeType type, const TiXmlNodeVt* vt) {   // TiXmlComment(), TiXmlUnknown()
    auto* n = static_cast<TiXmlNode*>(mem::alloc(sizeof(TiXmlNode)));
    node_construct(n, type);
    n->vt = vt;
    return n;
}

TiXmlDeclaration* new_declaration() {
    auto* d = static_cast<TiXmlDeclaration*>(mem::alloc(sizeof(TiXmlDeclaration)));
    node_construct(d, NODE_DECLARATION);
    d->vt = &g_declaration_vt;
    str_construct(&d->version);
    str_construct(&d->encoding);
    str_construct(&d->standalone);
    return d;
}

// TiXmlAttribute() on the stack or the heap
void attribute_construct(TiXmlAttribute* a) {
    base_construct(a, &g_base_vt);
    a->vt = &g_attribute_vt;
    a->document = nullptr;
    str_construct(&a->name);
    str_construct(&a->value);
    a->prev = nullptr;
    a->next = nullptr;
}

// TiXmlBase::GetChar: one (possibly multi-byte, possibly entity) character
const char* get_char(const char* p, char* value, s32* length, TiXmlEncoding encoding) {
    if (encoding == TIXML_ENCODING_UTF8)
        *length = g_utf8_byte_table[u8(*p)];
    else
        *length = 1;
    if (*length == 1) {
        if (*p == '&') return base_get_entity(p, value, length, encoding);
        *value = *p;
        return p + 1;
    }
    if (*length) {
        for (s32 i = 0; p[i] && i < *length; ++i) value[i] = p[i];
        return p + *length;
    }
    return nullptr;
}

// std::string::at(i) as the inlined PS3 code does it: out_of_range when i >= size
char str_at(const StdString* s, u32 i) {
    if (u32(s->size) <= i) str_xran(s);
    return s->c_str()[i];
}

void stamp_location(TiXmlBase* self, TiXmlParsingData* data, const char* p, TiXmlEncoding encoding) {
    if (data) {
        parsing_data_stamp(data, p, encoding);
        self->location = data->cursor;
    }
}

void set_document_error(TiXmlNode* node, s32 err) {
    if (TiXmlDocument* doc = node_get_document(node)) document_set_error(doc, err, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
}

// ---- the PS3 std::istream (Dinkumware): get() is a library call, peek() is inlined (sentry + sgetc)
s32 istream_get(StdIStream* in) { return ps3std::istream_get(in); }
s32 istream_peek(StdIStream* in) {
    (void)in;
    gowc::not_implemented("std::istream::peek (TinyXML StreamIn; needs the native PS3 iostreams)");
}

}  // namespace

// ------------------------------------------------------------------------------------------- TiXmlBase

// @gow1 003010fc @gow2 00351fb4
const char* base_read_name(const char* p, StdString* name, TiXmlEncoding encoding) {
    str_assign(name, "");
    // Names start with letters or underscores, then letters, digits, '_', '-', '.' and ':'
    if (p && *p && (base_is_alpha(u8(*p), encoding) || *p == '_')) {
        while (p && *p && (base_is_alnum(u8(*p), encoding) || *p == '_' || *p == '-' || *p == '.' || *p == ':')) {
            str_push_back(name, *p);
            ++p;
        }
        return p;
    }
    return nullptr;
}

// @gow1 00304058 @gow2 00354f10
const char* base_get_entity(const char* p, char* value, s32* length, TiXmlEncoding encoding) {
    StdString ent;   // unused (left over in the source)
    str_construct(&ent);
    *length = 0;
    if (p[1] && p[1] == '#' && p[2]) {
        u32 ucs = 0;
        s32 delta = 0;
        u32 mult = 1;
        if (p[2] == 'x') {   // hexadecimal: walk back from the ';' to the 'x'
            if (!p[3]) {
                str_destruct(&ent);
                return nullptr;
            }
            const char* q = std::strchr(p + 3, ';');
            if (!q || !*q) {
                str_destruct(&ent);
                return nullptr;
            }
            delta = s32(q - p);
            --q;
            while (*q != 'x') {
                if (*q >= '0' && *q <= '9')
                    ucs += mult * u32(*q - '0');
                else if (*q >= 'a' && *q <= 'f')
                    ucs += mult * u32(*q - 'a' + 10);
                else if (*q >= 'A' && *q <= 'F')
                    ucs += mult * u32(*q - 'A' + 10);
                else {
                    str_destruct(&ent);
                    return nullptr;
                }
                mult *= 16;
                --q;
            }
        } else {   // decimal
            const char* q = std::strchr(p + 2, ';');
            if (!q || !*q) {
                str_destruct(&ent);
                return nullptr;
            }
            delta = s32(q - p);
            --q;
            while (*q != '#') {
                if (*q >= '0' && *q <= '9')
                    ucs += mult * u32(*q - '0');
                else {
                    str_destruct(&ent);
                    return nullptr;
                }
                mult *= 10;
                --q;
            }
        }
        if (encoding == TIXML_ENCODING_UTF8) {
            base_convert_utf32_to_utf8(ucs, value, length);
        } else {
            *value = char(ucs);
            *length = 1;
        }
        str_destruct(&ent);
        return p + delta + 1;
    }
    for (int i = 0; i < NUM_ENTITY; ++i) {
        if (std::strncmp(g_entity[i].str, p, g_entity[i].strLength) == 0) {
            *value = g_entity[i].chr;
            *length = 1;
            str_destruct(&ent);
            return p + g_entity[i].strLength;
        }
    }
    // not an entity: keep the '&' (length stays 0, which the callers treat as "nothing to add")
    *value = *p;
    str_destruct(&ent);
    return p + 1;
}

// Reads text up to end_tag (which is skipped). With trim_white_space (and condensing on) leading white
// space is dropped and every run of white space becomes one space.
// @gow1 00304488 @gow2 00355340
const char* base_read_text(const char* p, StdString* text, bool trim_white_space, const char* end_tag,
                           bool ignore_case, TiXmlEncoding encoding) {
    str_assign(text, "");
    if (!trim_white_space || !g_condense_white_space) {
        while (p && *p && !base_string_equal(p, end_tag, ignore_case, encoding)) {
            s32 len;
            char c[4] = {0, 0, 0, 0};
            p = get_char(p, c, &len, encoding);
            str_append(text, c, u32(len));
        }
    } else {
        bool whitespace = false;
        p = base_skip_white_space(p, encoding);
        while (p && *p && !base_string_equal(p, end_tag, ignore_case, encoding)) {
            if (*p == '\r' || *p == '\n' || base_is_white_space(*p)) {
                whitespace = true;
                ++p;
            } else {
                if (whitespace) {
                    str_push_back(text, ' ');
                    whitespace = false;
                }
                s32 len;
                char c[4] = {0, 0, 0, 0};
                p = get_char(p, c, &len, encoding);
                if (len == 1)
                    str_push_back(text, c[0]);
                else
                    str_append(text, c, u32(len));
            }
        }
    }
    // QUIRK: the PS3 code returns p + strlen(end_tag) even when p is null (a pointer into page zero);
    // the port returns null there, which every caller treats as the error it is.
    if (!p) return nullptr;
    return p + std::strlen(end_tag);
}

// Copies white space from the stream into tag; false at end of stream
// @gow1 003060a8 @gow2 00356f60
bool base_stream_white_space(StdIStream* in, StdString* tag) {
    for (;;) {
        if (!stream_good(in)) return true;
        s32 c = istream_peek(in);
        if (!base_is_white_space(char(c))) return true;
        str_push_back(tag, char(c));
        istream_get(in);
    }
}

// Copies characters from the stream into tag up to (not including) character; false if it never came
// @gow1 003058ec @gow2 003567a4
bool base_stream_to(StdIStream* in, int character, StdString* tag) {
    while (stream_good(in)) {
        s32 c = istream_peek(in);
        if (c == character) return true;
        if (c <= 0) return false;   // EOF or embedded null
        istream_get(in);
        str_push_back(tag, char(c));
    }
    return false;
}

// ------------------------------------------------------------------------------------------- TiXmlDocument

// @gow1 003014b0 @gow2 00352368
void document_set_error(TiXmlDocument* self, s32 err, const char* error_location, TiXmlParsingData* data,
                        TiXmlEncoding encoding) {
    // the first error is the one reported
    if (self->error) return;
    self->errorId = err;
    self->error = true;
    str_assign(&self->errorDesc, g_error_string[err]);
    self->errorLocation.row = -1;
    self->errorLocation.col = -1;
    if (error_location && data) {
        parsing_data_stamp(data, error_location, encoding);
        self->errorLocation = data->cursor;
    }
}

// @gow1 00303b30 @gow2 003549e8
const char* document_parse(TiXmlBase* base, const char* p, TiXmlParsingData* prev_data, TiXmlEncoding encoding) {
    auto* self = static_cast<TiXmlDocument*>(base);
    // ClearError()
    self->error = false;
    self->errorId = 0;
    str_assign(&self->errorDesc, "");
    self->errorLocation.row = 0;
    self->errorLocation.col = 0;

    if (!p || !*p) {
        document_set_error(self, TIXML_ERROR_DOCUMENT_EMPTY, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
        return nullptr;
    }
    self->location.row = -1;
    self->location.col = -1;
    if (prev_data) {
        self->location = prev_data->cursor;
    } else {
        self->location.row = 0;
        self->location.col = 0;
    }
    TiXmlParsingData data;
    data.cursor = self->location;
    data.stamp = p;
    data.tabsize = self->tabsize;
    self->location = data.cursor;

    if (encoding == TIXML_ENCODING_UNKNOWN) {   // the Microsoft UTF-8 byte order mark
        const u8* pu = reinterpret_cast<const u8*>(p);
        if (pu[0] == 0xef && pu[1] == 0xbb && pu[2] == 0xbf) {
            encoding = TIXML_ENCODING_UTF8;
            self->useMicrosoftBOM = true;
        }
    }
    p = base_skip_white_space(p, encoding);
    if (!p) {
        document_set_error(self, TIXML_ERROR_DOCUMENT_EMPTY, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
        return nullptr;
    }
    while (p && *p) {
        TiXmlNode* node = node_identify(self, p, encoding);
        if (!node) break;
        p = parse(node, p, &data, encoding);
        node_link_end_child(self, node);

        // a declaration tells the encoding
        if (encoding == TIXML_ENCODING_UNKNOWN) {
            if (TiXmlDeclaration* dec = to_declaration(node)) {
                const char* enc = dec->encoding.c_str();
                if (*enc == 0)
                    encoding = TIXML_ENCODING_UTF8;
                else if (base_string_equal(enc, "UTF-8", true, TIXML_ENCODING_UNKNOWN))
                    encoding = TIXML_ENCODING_UTF8;
                else if (base_string_equal(enc, "UTF8", true, TIXML_ENCODING_UNKNOWN))
                    encoding = TIXML_ENCODING_UTF8;   // incorrect, but accepted
                else
                    encoding = TIXML_ENCODING_LEGACY;
            }
        }
        p = base_skip_white_space(p, encoding);
    }
    if (!self->firstChild) {
        document_set_error(self, TIXML_ERROR_DOCUMENT_EMPTY, nullptr, nullptr, encoding);
        return nullptr;
    }
    return p;
}

// @gow1 00305c00 @gow2 00356ab8
void document_stream_in(TiXmlNode* node, StdIStream* in, StdString* tag) {
    auto* self = static_cast<TiXmlDocument*>(node);
    // The basic issue with a document is that we don't know what we're streaming. Read the first tag,
    // identify it, and stream it in.
    if (!base_stream_to(in, '<', tag)) {
        document_set_error(self, TIXML_ERROR_PARSING_EMPTY, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
        return;
    }
    while (stream_good(in)) {
        u32 tag_index = tag->length();
        while (stream_good(in) && istream_peek(in) != '>') {
            s32 c = istream_get(in);
            if (c <= 0) {
                document_set_error(self, TIXML_ERROR_EMBEDDED_NULL, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
                break;
            }
            str_push_back(tag, char(c));
        }
        if (stream_good(in)) {
            // We now have something we presume to be a node of some sort. Identify it, and call the
            // node to continue streaming.
            TiXmlNode* n = node_identify(self, tag->c_str() + tag_index, TIXML_DEFAULT_ENCODING);
            if (n) {
                stream_in(n, in, tag);
                bool is_element = to_element(n) != nullptr;
                destroy(n);
                // Special case. If the element is the root element, we're done.
                if (is_element) return;
            } else {
                document_set_error(self, TIXML_ERROR, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
                return;
            }
        }
    }
    // We should have returned sooner.
    document_set_error(self, TIXML_ERROR, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
}

// ------------------------------------------------------------------------------------------- TiXmlNode

// Creates the node type the text at p starts (not parsed yet), parented to self
// @gow1 00302730 @gow2 003535e8
TiXmlNode* node_identify(TiXmlNode* self, const char* p, TiXmlEncoding encoding) {
    p = base_skip_white_space(p, encoding);
    if (!p || !*p || *p != '<') return nullptr;
    TiXmlDocument* doc = node_get_document(self);
    p = base_skip_white_space(p, encoding);
    if (!p || !*p) return nullptr;

    TiXmlNode* node;
    if (base_string_equal(p, "<?xml", true, encoding)) {
        node = new_declaration();
    } else if (base_string_equal(p, "<!--", false, encoding)) {
        node = new_plain_node(NODE_COMMENT, &g_comment_vt);
    } else if (base_string_equal(p, "<![CDATA[", false, encoding)) {
        TiXmlText* text = new_text("");
        text->cdata = true;
        node = text;
    } else if (base_string_equal(p, "<!", false, encoding)) {
        node = new_plain_node(NODE_UNKNOWN, &g_unknown_vt);
    } else if (base_is_alpha(u8(p[1]), encoding) || p[1] == '_') {
        auto* e = static_cast<TiXmlElement*>(mem::alloc(sizeof(TiXmlElement)));
        element_construct(e, "");
        node = e;
    } else {
        node = new_plain_node(NODE_UNKNOWN, &g_unknown_vt);
    }
    if (node) {
        node->parent = self;
    } else if (doc) {   // only reachable for the element (the other allocations are not checked)
        document_set_error(doc, TIXML_ERROR_OUT_OF_MEMORY, nullptr, nullptr, TIXML_ENCODING_UNKNOWN);
    }
    return node;
}

// ------------------------------------------------------------------------------------------- TiXmlElement

// The element's content: text and child nodes up to its end tag
// @gow1 00302b9c @gow2 00353a54
const char* element_read_value(TiXmlElement* self, const char* p, TiXmlParsingData* data, TiXmlEncoding encoding) {
    TiXmlDocument* document = node_get_document(self);
    const char* with_white_space = p;
    p = base_skip_white_space(p, encoding);
    while (p && *p) {
        if (*p != '<') {
            TiXmlText* text = new_text("");
            if (g_condense_white_space)
                p = parse(text, p, data, encoding);
            else   // keep the white space: leading spaces are not removed
                p = parse(text, with_white_space, data, encoding);
            if (!text_blank(text))
                node_link_end_child(self, text);
            else
                destroy(text);
        } else {
            // a new element, an end tag, or CDATA text
            if (base_string_equal(p, "</", false, encoding)) return p;
            TiXmlNode* node = node_identify(self, p, encoding);
            if (!node) return nullptr;
            p = parse(node, p, data, encoding);
            node_link_end_child(self, node);
        }
        with_white_space = p;
        p = base_skip_white_space(p, encoding);
    }
    if (!p && document)
        document_set_error(document, TIXML_ERROR_READING_ELEMENT_VALUE, nullptr, nullptr, encoding);
    return p;
}

// @gow1 00302f18 @gow2 00353dd0
const char* element_parse(TiXmlBase* base, const char* p, TiXmlParsingData* data, TiXmlEncoding encoding) {
    auto* self = static_cast<TiXmlElement*>(base);
    p = base_skip_white_space(p, encoding);
    TiXmlDocument* document = node_get_document(self);
    if (!p || !*p) {
        if (document) document_set_error(document, TIXML_ERROR_PARSING_ELEMENT, nullptr, nullptr, encoding);
        return nullptr;
    }
    stamp_location(self, data, p, encoding);
    if (*p != '<') {
        if (document) document_set_error(document, TIXML_ERROR_PARSING_ELEMENT, p, data, encoding);
        return nullptr;
    }
    p = base_skip_white_space(p + 1, encoding);

    const char* err = p;
    p = base_read_name(p, &self->value, encoding);
    if (!p || !*p) {
        if (document) document_set_error(document, TIXML_ERROR_FAILED_TO_READ_ELEMENT_NAME, err, data, encoding);
        return nullptr;
    }
    StdString end_tag;   // "</" + value + ">"
    str_construct(&end_tag);
    str_assign(&end_tag, "</");
    str_append(&end_tag, &self->value);
    str_append(&end_tag, ">");

    const char* result = p;
    // attributes, then an empty tag "/>" or the content and the end tag
    while (p && *p) {
        err = p;
        p = base_skip_white_space(p, encoding);
        if (!p || !*p) {
            if (document) document_set_error(document, TIXML_ERROR_READING_ATTRIBUTES, err, data, encoding);
            result = nullptr;
            break;
        }
        if (*p == '/') {
            ++p;
            if (*p != '>') {
                if (document) document_set_error(document, TIXML_ERROR_PARSING_EMPTY, p, data, encoding);
                result = nullptr;
            } else {
                result = p + 1;
            }
            break;
        }
        if (*p == '>') {
            ++p;
            p = element_read_value(self, p, data, encoding);
            if (!p || !*p) {
                result = nullptr;
            } else if (base_string_equal(p, end_tag.c_str(), false, encoding)) {
                result = p + end_tag.length();
            } else {
                if (document) document_set_error(document, TIXML_ERROR_READING_END_TAG, p, data, encoding);
                result = nullptr;
            }
            break;
        }
        // an attribute (no out-of-memory check: new does not return null)
        auto* attrib = static_cast<TiXmlAttribute*>(mem::alloc(sizeof(TiXmlAttribute)));
        attribute_construct(attrib);
        attrib->document = document;
        err = p;
        p = parse(attrib, p, data, encoding);
        if (!p || !*p) {
            if (document) document_set_error(document, TIXML_ERROR_PARSING_ELEMENT, err, data, encoding);
            destroy(attrib);
            result = nullptr;
            break;
        }
        // the same attribute twice: the later value wins, and parsing stops
        if (TiXmlAttribute* node = attribute_set_find(&self->attributeSet, &attrib->name)) {
            str_assign(&node->value, attrib->value.c_str());
            destroy(attrib);
            result = nullptr;
            break;
        }
        attribute_set_add(&self->attributeSet, attrib);
        result = p;
    }
    str_destruct(&end_tag);
    return result;
}

// @gow1 00306394 @gow2 0035724c
void element_stream_in(TiXmlNode* node, StdIStream* in, StdString* tag) {
    auto* self = static_cast<TiXmlElement*>(node);
    // all the tag up to the closing '>'
    while (stream_good(in)) {
        s32 c = istream_get(in);
        if (c <= 0) {
            set_document_error(self, TIXML_ERROR_EMBEDDED_NULL);
            return;
        }
        str_push_back(tag, char(c));
        if (c == '>') break;
    }
    if (tag->length() < 3) return;

    // An empty tag "<foo/>" ends here; otherwise read the content and the end tag.
    if (str_at(tag, tag->length() - 1) == '>' && str_at(tag, tag->length() - 2) == '/') return;
    if (str_at(tag, tag->length() - 1) != '>') return;

    for (;;) {
        base_stream_white_space(in, tag);
        // text up to the next '<'
        if (stream_good(in) && istream_peek(in) != '<') {
            TiXmlText text_node;   // TiXmlText("") on the stack
            node_construct(&text_node, NODE_TEXT);
            text_node.vt = &g_text_vt;
            str_assign(&text_node.value, "");
            text_node.cdata = false;
            stream_in(&text_node, in, tag);
            node_destruct(&text_node);
            continue;
        }
        // a '<': a closing tag (we're done), or a node
        if (!stream_good(in)) return;
        u32 tag_index = tag->length();
        bool closing_tag = false;
        bool first_char_found = false;
        for (;;) {
            if (!stream_good(in)) return;
            s32 c = istream_peek(in);
            if (c <= 0) {
                set_document_error(self, TIXML_ERROR_EMBEDDED_NULL);
                return;
            }
            if (c == '>') break;
            str_push_back(tag, char(c));
            istream_get(in);
            if (!first_char_found && c != '<' && !base_is_white_space(char(c))) {
                first_char_found = true;
                if (c == '/') closing_tag = true;
            }
        }
        if (closing_tag) {
            if (!stream_good(in)) return;
            s32 c = istream_get(in);
            if (c <= 0) {
                set_document_error(self, TIXML_ERROR_EMBEDDED_NULL);
                return;
            }
            str_push_back(tag, char(c));
            return;
        }
        // an element, comment, unknown or text node: identify and stream it
        const char* tag_loc = tag->c_str() + tag_index;
        TiXmlNode* n = node_identify(self, tag_loc, TIXML_DEFAULT_ENCODING);
        if (!n) return;
        stream_in(n, in, tag);
        destroy(n);
    }
}

// ------------------------------------------------------------------------------------------- TiXmlAttribute

// @gow1 00305294 @gow2 0035614c
const char* attribute_parse(TiXmlBase* base, const char* p, TiXmlParsingData* data, TiXmlEncoding encoding) {
    auto* self = static_cast<TiXmlAttribute*>(base);
    p = base_skip_white_space(p, encoding);
    if (!p || !*p) return nullptr;
    stamp_location(self, data, p, encoding);
    TiXmlDocument* document = self->document.get();

    const char* err = p;
    p = base_read_name(p, &self->name, encoding);
    if (!p || !*p) {
        if (document) document_set_error(document, TIXML_ERROR_READING_ATTRIBUTES, err, data, encoding);
        return nullptr;
    }
    p = base_skip_white_space(p, encoding);
    if (!p || !*p || *p != '=') {
        if (document) document_set_error(document, TIXML_ERROR_READING_ATTRIBUTES, p, data, encoding);
        return nullptr;
    }
    ++p;
    p = base_skip_white_space(p, encoding);
    if (!p || !*p) {
        if (document) document_set_error(document, TIXML_ERROR_READING_ATTRIBUTES, p, data, encoding);
        return nullptr;
    }
    if (*p == '\'') return base_read_text(p + 1, &self->value, false, "'", false, encoding);
    if (*p == '"') return base_read_text(p + 1, &self->value, false, "\"", false, encoding);

    // Values should be quoted; this common error is tolerated: read up to white space, '/' or '>'
    str_assign(&self->value, "");
    while (p && *p && !base_is_white_space(*p) && *p != '\n' && *p != '\r' && *p != '/' && *p != '>') {
        if (*p == '\'' || *p == '"') {   // a closing quote without an opening one
            if (document) document_set_error(document, TIXML_ERROR_READING_ATTRIBUTES, p, data, encoding);
            return nullptr;
        }
        str_push_back(&self->value, *p);
        ++p;
    }
    return p;
}

// ------------------------------------------------------------------------------------------- TiXmlText

// @gow1 00304fa0 @gow2 00355e58
const char* text_parse(TiXmlBase* base, const char* p, TiXmlParsingData* data, TiXmlEncoding encoding) {
    auto* self = static_cast<TiXmlText*>(base);
    str_assign(&self->value, "");
    TiXmlDocument* document = node_get_document(self);
    stamp_location(self, data, p, encoding);

    static const char* const kStart = "<![CDATA[";
    static const char* const kEnd = "]]>";
    if (self->cdata || base_string_equal(p, kStart, false, encoding)) {
        self->cdata = true;
        if (!base_string_equal(p, kStart, false, encoding)) {
            document_set_error(document, TIXML_ERROR_PARSING_CDATA, p, data, encoding);
            return nullptr;
        }
        p += std::strlen(kStart);
        // keep everything up to "]]>" as it is
        while (p && *p && !base_string_equal(p, kEnd, false, encoding)) {
            str_push_back(&self->value, *p);
            ++p;
        }
        StdString dummy;
        str_construct(&dummy);
        p = base_read_text(p, &dummy, false, kEnd, false, encoding);
        str_destruct(&dummy);
        return p;
    }
    p = base_read_text(p, &self->value, true, "<", false, encoding);
    if (p) return p - 1;   // don't swallow the '<'
    return nullptr;
}

// @gow1 003019b4 @gow2 0035286c
void text_stream_in(TiXmlNode* node, StdIStream* in, StdString* tag) {
    auto* self = static_cast<TiXmlText*>(node);
    if (self->cdata) {
        s32 c = istream_get(in);
        if (c <= 0) {
            set_document_error(self, TIXML_ERROR_EMBEDDED_NULL);
            return;
        }
        str_push_back(tag, char(c));
        if (c == '>' && str_at(tag, tag->length() - 2) == ']' && str_at(tag, tag->length() - 3) == ']') {
            // all is well: the CDATA section ended
        }
        return;
    }
    while (stream_good(in)) {
        s32 c = istream_peek(in);
        if (c == '<') return;
        if (c <= 0) {
            set_document_error(self, TIXML_ERROR_EMBEDDED_NULL);
            return;
        }
        str_push_back(tag, char(c));
        istream_get(in);   // commits the peek
    }
}

// ------------------------------------------------------------------------------------------- TiXmlComment

// @gow1 0030578c @gow2 00356644
const char* comment_parse(TiXmlBase* base, const char* p, TiXmlParsingData* data, TiXmlEncoding encoding) {
    auto* self = static_cast<TiXmlComment*>(base);
    TiXmlDocument* document = node_get_document(self);
    str_assign(&self->value, "");
    p = base_skip_white_space(p, encoding);
    stamp_location(self, data, p, encoding);
    if (!base_string_equal(p, "<!--", false, encoding)) {
        document_set_error(document, TIXML_ERROR_PARSING_COMMENT, p, data, encoding);
        return nullptr;
    }
    p += 4;
    return base_read_text(p, &self->value, false, "-->", false, encoding);
}

// @gow1 003023a4 @gow2 0035325c
void comment_stream_in(TiXmlNode* node, StdIStream* in, StdString* tag) {
    while (stream_good(in)) {
        s32 c = istream_get(in);
        if (c <= 0) {
            set_document_error(node, TIXML_ERROR_EMBEDDED_NULL);
            return;
        }
        str_push_back(tag, char(c));
        if (c == '>' && str_at(tag, tag->length() - 2) == '-' && str_at(tag, tag->length() - 3) == '-')
            return;   // "-->"
    }
}

// ------------------------------------------------------------------------------------------- TiXmlUnknown

// @gow1 00301df0 @gow2 00352ca8
const char* unknown_parse(TiXmlBase* base, const char* p, TiXmlParsingData* data, TiXmlEncoding encoding) {
    auto* self = static_cast<TiXmlUnknown*>(base);
    TiXmlDocument* document = node_get_document(self);
    p = base_skip_white_space(p, encoding);
    stamp_location(self, data, p, encoding);
    if (!p || !*p || *p != '<') {
        if (document) document_set_error(document, TIXML_ERROR_PARSING_UNKNOWN, p, data, encoding);
        return nullptr;
    }
    ++p;
    str_assign(&self->value, "");
    while (p && *p && *p != '>') {
        str_push_back(&self->value, *p);
        ++p;
    }
    if (!p) {
        if (document) document_set_error(document, TIXML_ERROR_PARSING_UNKNOWN, nullptr, nullptr, encoding);
        return nullptr;
    }
    if (*p == '>') return p + 1;
    return p;
}

// @gow1 003021e0 @gow2 00353098
void unknown_stream_in(TiXmlNode* node, StdIStream* in, StdString* tag) {
    while (stream_good(in)) {
        s32 c = istream_get(in);
        if (c <= 0) {
            set_document_error(node, TIXML_ERROR_EMBEDDED_NULL);
            return;
        }
        str_push_back(tag, char(c));
        if (c == '>') return;
    }
}

// ------------------------------------------------------------------------------------------- TiXmlDeclaration

// @gow1 00306cb0 @gow2 00357b68
const char* declaration_parse(TiXmlBase* base, const char* p, TiXmlParsingData* data, TiXmlEncoding encoding) {
    auto* self = static_cast<TiXmlDeclaration*>(base);
    p = base_skip_white_space(p, encoding);
    TiXmlDocument* document = node_get_document(self);
    if (!p || !*p || !base_string_equal(p, "<?xml", true, encoding)) {
        if (document) document_set_error(document, TIXML_ERROR_PARSING_DECLARATION, nullptr, nullptr, encoding);
        return nullptr;
    }
    stamp_location(self, data, p, encoding);
    p += 5;
    str_assign(&self->version, "");
    str_assign(&self->encoding, "");
    str_assign(&self->standalone, "");

    while (p && *p) {
        if (*p == '>') return p + 1;
        p = base_skip_white_space(p, encoding);
        StdString* field = nullptr;
        if (base_string_equal(p, "version", true, encoding))
            field = &self->version;
        else if (base_string_equal(p, "encoding", true, encoding))
            field = &self->encoding;
        else if (base_string_equal(p, "standalone", true, encoding))
            field = &self->standalone;
        if (field) {
            TiXmlAttribute attrib;   // on the stack
            attribute_construct(&attrib);
            p = attribute_parse(&attrib, p, data, encoding);
            str_assign(field, attrib.value.c_str());
            attribute_destruct(&attrib);
        } else {
            // skip whatever it is
            while (p && *p && *p != '>' && !base_is_white_space(*p)) ++p;
        }
    }
    return nullptr;
}

// @gow1 003017f4 @gow2 003526ac
void declaration_stream_in(TiXmlNode* node, StdIStream* in, StdString* tag) {
    while (stream_good(in)) {
        s32 c = istream_get(in);
        if (c <= 0) {
            set_document_error(node, TIXML_ERROR_EMBEDDED_NULL);
            return;
        }
        str_push_back(tag, char(c));
        if (c == '>') return;
    }
}

// ------------------------------------------------------------------------------------------- static init

}  // namespace gowc::xml
