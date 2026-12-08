// SuperMedo God of War Collection PC - decompiled GOW1: TinyXML (2.4.x, built with TIXML_USE_STL) and the
// TinyXPath pieces linked next to it.
//
// Identified from its strings ("<!--%s-->", "&#x%02X;", "<![CDATA[", the error table) and its layout. This
// build: TIXML_STRING is the PS3 std::string (std_string.h), nodes stream to std::ostream (StreamOut, 2.4
// style; no TiXmlVisitor), the input operators read std::istream, and objects come from the game heap
// (operator new = mem::alloc, delete = the virtual deleting destructor, which frees with mem::free_checked).
//
// Every class keeps its PS3 layout (big-endian fields, 32-bit pointers). Virtual functions go through the
// PS3-layout vtables below (vptr at +0). Methods are free functions named <class>_<method>; the inline
// helpers at the end of this file do the virtual dispatch (print, parse, to_element, clone, ...).
//
// Source files (the three translation units of the binary):
//   xml_small.cpp      0x2f2df8..0x2f50e0  TinyXPath action_store, small node/attribute/handle methods, the
//                                          vtables and the TinyXML globals
//   tinyxml.cpp        0x2f50e0..0x2fac68  tinyxml.cpp, first half
//   tinyxml_doc.cpp    0x2fac68..0x3010fc  tinyxml.cpp, second half (documents, declarations, attributes)
//   tinyxmlparser.cpp  0x3010fc..0x307548  tinyxmlparser.cpp (+ a few TinyXPath inlines at the end)
#pragma once
#include "gow1/xml/std_string.h"
#include "gowc/types.h"

namespace gowc::xml {

struct TiXmlBase;
struct TiXmlNode;
struct TiXmlDocument;
struct TiXmlElement;
struct TiXmlComment;
struct TiXmlUnknown;
struct TiXmlText;
struct TiXmlDeclaration;
struct TiXmlAttribute;
struct TiXmlParsingData;

enum TiXmlEncoding : s32 {
    TIXML_ENCODING_UNKNOWN = 0,
    TIXML_ENCODING_UTF8 = 1,
    TIXML_ENCODING_LEGACY = 2,
};
constexpr TiXmlEncoding TIXML_DEFAULT_ENCODING = TIXML_ENCODING_UNKNOWN;

enum NodeType : s32 {   // TiXmlNode::NodeType
    NODE_DOCUMENT = 0,
    NODE_ELEMENT = 1,
    NODE_COMMENT = 2,
    NODE_UNKNOWN = 3,
    NODE_TEXT = 4,
    NODE_DECLARATION = 5,
};

enum : s32 {   // TiXmlBase error ids (index into g_error_string)
    TIXML_NO_ERROR = 0,
    TIXML_ERROR,
    TIXML_ERROR_OPENING_FILE,
    TIXML_ERROR_OUT_OF_MEMORY,
    TIXML_ERROR_PARSING_ELEMENT,
    TIXML_ERROR_FAILED_TO_READ_ELEMENT_NAME,
    TIXML_ERROR_READING_ELEMENT_VALUE,
    TIXML_ERROR_READING_ATTRIBUTES,
    TIXML_ERROR_PARSING_EMPTY,
    TIXML_ERROR_READING_END_TAG,
    TIXML_ERROR_PARSING_UNKNOWN,
    TIXML_ERROR_PARSING_COMMENT,
    TIXML_ERROR_PARSING_DECLARATION,
    TIXML_ERROR_DOCUMENT_EMPTY,
    TIXML_ERROR_EMBEDDED_NULL,
    TIXML_ERROR_PARSING_CDATA,
    TIXML_ERROR_STRING_COUNT
};

enum : s32 {   // query results
    TIXML_SUCCESS = 0,
    TIXML_NO_ATTRIBUTE = 1,
    TIXML_WRONG_TYPE = 2,
};

// ---- vtables (PS3 layout: slot n at byte 4*n; the object's vptr points at slot 0)

struct TiXmlBaseVt {
    void (*dtor)(TiXmlBase* self);                                       // 0x00 complete-object destructor
    void (*destroy)(TiXmlBase* self);                                    // 0x04 deleting destructor (delete p)
    void (*print)(const TiXmlBase* self, File* cfile, s32 depth);        // 0x08
    const char* (*parse)(TiXmlBase* self, const char* p, TiXmlParsingData* data,
                         TiXmlEncoding encoding);                        // 0x0c
    void (*stream_out)(const TiXmlBase* self, StdOStream* out);          // 0x10
};

struct TiXmlNodeVt : TiXmlBaseVt {
    const TiXmlDocument* (*to_document_c)(const TiXmlNode* self);        // 0x14
    const TiXmlElement* (*to_element_c)(const TiXmlNode* self);          // 0x18
    const TiXmlComment* (*to_comment_c)(const TiXmlNode* self);          // 0x1c
    const TiXmlUnknown* (*to_unknown_c)(const TiXmlNode* self);          // 0x20
    const TiXmlText* (*to_text_c)(const TiXmlNode* self);                // 0x24
    const TiXmlDeclaration* (*to_declaration_c)(const TiXmlNode* self);  // 0x28
    TiXmlDocument* (*to_document)(TiXmlNode* self);                      // 0x2c
    TiXmlElement* (*to_element)(TiXmlNode* self);                        // 0x30
    TiXmlComment* (*to_comment)(TiXmlNode* self);                        // 0x34
    TiXmlUnknown* (*to_unknown)(TiXmlNode* self);                        // 0x38
    TiXmlText* (*to_text)(TiXmlNode* self);                              // 0x3c
    TiXmlDeclaration* (*to_declaration)(TiXmlNode* self);                // 0x40
    TiXmlNode* (*clone)(const TiXmlNode* self);                          // 0x44
    void (*stream_in)(TiXmlNode* self, StdIStream* in, StdString* tag);  // 0x48
};

extern const TiXmlBaseVt g_base_vt;               // 0x4d9fd0 TiXmlBase (abstract)
extern const TiXmlBaseVt g_attribute_vt;          // 0x4da048 TiXmlAttribute
extern const TiXmlNodeVt g_node_vt;               // 0x4d9df8 TiXmlNode (abstract)
extern const TiXmlNodeVt g_unknown_vt;            // 0x4d9c40 TiXmlUnknown
extern const TiXmlNodeVt g_declaration_vt;        // 0x4d9c98 TiXmlDeclaration
extern const TiXmlNodeVt g_text_vt;               // 0x4d9cf0 TiXmlText
extern const TiXmlNodeVt g_comment_vt;            // 0x4d9d48 TiXmlComment
extern const TiXmlNodeVt g_element_vt;            // 0x4d9da0 TiXmlElement
extern const TiXmlNodeVt g_document_vt;           // 0x4da068 TiXmlDocument

// ---- classes

struct TiXmlCursor {
    be<s32> row;   // 0x00 -1 until set
    be<s32> col;   // 0x04
};
GOWC_SIZE(TiXmlCursor, 8);

struct TiXmlBase {
    bep<const TiXmlBaseVt> vt;   // 0x00
    TiXmlCursor location;        // 0x04
    bep<void> userData;          // 0x0c
};
GOWC_SIZE(TiXmlBase, 0x10);

struct TiXmlNode : TiXmlBase {
    bep<TiXmlNode> parent;       // 0x10
    be<s32> type;                // 0x14 NodeType
    bep<TiXmlNode> firstChild;   // 0x18
    bep<TiXmlNode> lastChild;    // 0x1c
    StdString value;             // 0x20
    bep<TiXmlNode> prev;         // 0x3c
    bep<TiXmlNode> next;         // 0x40
};
GOWC_SIZE(TiXmlNode, 0x44);

struct TiXmlAttribute : TiXmlBase {
    bep<TiXmlDocument> document;   // 0x10 for error reporting
    StdString name;                // 0x14
    StdString value;               // 0x30
    bep<TiXmlAttribute> prev;      // 0x4c
    bep<TiXmlAttribute> next;      // 0x50
};
GOWC_SIZE(TiXmlAttribute, 0x54);

// A circular list with a sentinel attribute (empty name and value) as its head
struct TiXmlAttributeSet {
    TiXmlAttribute sentinel;   // 0x00
};
GOWC_SIZE(TiXmlAttributeSet, 0x54);

struct TiXmlElement : TiXmlNode {
    TiXmlAttributeSet attributeSet;   // 0x44
};
GOWC_SIZE(TiXmlElement, 0x98);

struct TiXmlComment : TiXmlNode {};
GOWC_SIZE(TiXmlComment, 0x44);

struct TiXmlUnknown : TiXmlNode {};
GOWC_SIZE(TiXmlUnknown, 0x44);

struct TiXmlText : TiXmlNode {
    bool cdata;    // 0x44 true if this is a CDATA section
    u8 _pad[3];
};
GOWC_SIZE(TiXmlText, 0x48);

struct TiXmlDeclaration : TiXmlNode {
    StdString version;      // 0x44
    StdString encoding;     // 0x60
    StdString standalone;   // 0x7c
};
GOWC_SIZE(TiXmlDeclaration, 0x98);

struct TiXmlDocument : TiXmlNode {
    bool error;                  // 0x44
    u8 _pad45[3];
    be<s32> errorId;             // 0x48
    StdString errorDesc;         // 0x4c
    be<s32> tabsize;             // 0x68
    TiXmlCursor errorLocation;   // 0x6c
    bool useMicrosoftBOM;        // 0x74 the UTF-8 BOM was found when read; write it back
    u8 _pad75[3];
};
GOWC_SIZE(TiXmlDocument, 0x78);

// Wraps a node pointer; returned by value (the PS3 code passes a hidden result pointer)
struct TiXmlHandle {
    bep<TiXmlNode> node;
};
GOWC_SIZE(TiXmlHandle, 4);

// Parser position tracking (a stack object of the Parse functions)
struct TiXmlParsingData {
    TiXmlCursor cursor;      // 0x00
    bep<const char> stamp;   // 0x08
    be<s32> tabsize;         // 0x0c
};
GOWC_SIZE(TiXmlParsingData, 0x10);

// TiXmlBase::StringToBuffer: a heap copy of a string's characters (new char[len + 1])
struct StringToBuffer {
    bep<char> buffer;
};

// TinyXPath action_store (action_store.h): a growable array of parsed XPath actions
struct ActionItem {
    be<s32> action;     // 0x00
    be<s32> nb_arg_1;   // 0x04
    be<s32> nb_arg_2;   // 0x08
    StdString literal;  // 0x0c
};
GOWC_SIZE(ActionItem, 0x28);

struct ActionStore {
    be<s32> size;                    // 0x00
    be<s32> position;                // 0x04
    be<s32> alloc;                   // 0x08
    bep<bep<ActionItem>> list;       // 0x0c
};
GOWC_SIZE(ActionStore, 0x10);

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(TiXmlNode, parent, 0x10);
GOWC_OFFSET(TiXmlNode, value, 0x20);
GOWC_OFFSET(TiXmlNode, prev, 0x3c);
GOWC_OFFSET(TiXmlNode, next, 0x40);
GOWC_OFFSET(TiXmlAttribute, document, 0x10);
GOWC_OFFSET(TiXmlAttribute, name, 0x14);
GOWC_OFFSET(TiXmlAttribute, value, 0x30);
GOWC_OFFSET(TiXmlAttribute, next, 0x50);
GOWC_OFFSET(TiXmlElement, attributeSet, 0x44);
GOWC_OFFSET(TiXmlText, cdata, 0x44);
GOWC_OFFSET(TiXmlDeclaration, version, 0x44);
GOWC_OFFSET(TiXmlDeclaration, encoding, 0x60);
GOWC_OFFSET(TiXmlDeclaration, standalone, 0x7c);
GOWC_OFFSET(TiXmlDocument, error, 0x44);
GOWC_OFFSET(TiXmlDocument, errorId, 0x48);
GOWC_OFFSET(TiXmlDocument, errorDesc, 0x4c);
GOWC_OFFSET(TiXmlDocument, tabsize, 0x68);
GOWC_OFFSET(TiXmlDocument, errorLocation, 0x6c);
GOWC_OFFSET(TiXmlDocument, useMicrosoftBOM, 0x74);
GOWC_OFFSET(ActionItem, literal, 0x0c);
#pragma clang diagnostic pop

// ---- globals

// TiXmlBase::entity[]: the five predefined entities (native layout: only this code reads it)
struct Entity {
    const char* str;
    u32 strLength;
    char chr;
};
constexpr int NUM_ENTITY = 5;
extern const Entity g_entity[NUM_ENTITY];                     // 0x534954
extern const char* const g_error_string[TIXML_ERROR_STRING_COUNT];   // 0x534990 TiXmlBase::errorString
extern bool g_condense_white_space;                           // 0x52bb58 TiXmlBase::condenseWhiteSpace (true)
extern const s32 g_utf8_byte_table[256];                      // 0x479f04 TiXmlBase::utf8ByteTable
extern const u32 g_first_byte_mark[7];                        // 0x479ee8 ConvertUTF32ToUTF8's FIRST_BYTE_MARK

// ---- functions (address in the comment; two addresses = identical copies, e.g. the C1/C2 constructors)

// TinyXPath action_store (xml_small.cpp)
void action_store_destruct(ActionStore* self);                                  // 0x2f2df8 / 0x2f2eec
void action_store_add(ActionStore* self, s32 action, s32 nb_arg_1, s32 nb_arg_2,
                      const char* literal);                                     // 0x2f2fe4
void action_store_get(ActionStore* self, s32 entry, s32* action, s32* nb_arg_1, s32* nb_arg_2,
                      StdString* literal);                                      // 0x2f34a4

// TiXmlBase
void string_to_buffer_construct(StringToBuffer* self, const StdString* str);   // 0x2f464c / 0x2f46d4
void string_to_buffer_destruct(StringToBuffer* self);                           // 0x2f400c / 0x2f4040
void base_put_string(const StdString* str, StdString* out);                     // 0x2f7780
void base_put_string(const StdString* str, StdOStream* stream);                 // 0x2f7cac
void base_convert_utf32_to_utf8(u32 input, char* output, s32* length);          // 0x300968
int base_is_alpha(u8 any_byte, TiXmlEncoding encoding);                         // 0x300a7c
int base_is_alnum(u8 any_byte, TiXmlEncoding encoding);                         // 0x300ab0
const char* base_skip_white_space(const char* p, TiXmlEncoding encoding);       // 0x300c6c
bool base_string_equal(const char* p, const char* tag, bool ignore_case,
                       TiXmlEncoding encoding);                                 // 0x300dac
const char* base_read_name(const char* p, StdString* name, TiXmlEncoding encoding);   // 0x3010fc
const char* base_get_entity(const char* p, char* value, s32* length, TiXmlEncoding encoding);   // 0x304058
const char* base_read_text(const char* in, StdString* text, bool trim_white_space, const char* end_tag,
                           bool ignore_case, TiXmlEncoding encoding);           // 0x304488
bool base_stream_white_space(StdIStream* in, StdString* tag);                   // 0x3060a8
bool base_stream_to(StdIStream* in, int character, StdString* tag);             // 0x3058ec

void parsing_data_stamp(TiXmlParsingData* self, const char* now, TiXmlEncoding encoding);   // 0x300ae4

// header code emitted with the library instantiations (xml/tinyxml_lib.cpp)
const TiXmlDocument* node_to_document_c(const TiXmlNode* self);                // 0x43c040
const TiXmlElement* node_to_element_c(const TiXmlNode* self);                  // 0x43c048
const TiXmlComment* node_to_comment_c(const TiXmlNode* self);                  // 0x43c050
const TiXmlUnknown* node_to_unknown_c(const TiXmlNode* self);                  // 0x43c058
const TiXmlText* node_to_text_c(const TiXmlNode* self);                        // 0x43c060
const TiXmlDeclaration* node_to_declaration_c(const TiXmlNode* self);          // 0x43c068
TiXmlDocument* node_to_document(TiXmlNode* self);                              // 0x43c070
TiXmlElement* node_to_element(TiXmlNode* self);                                // 0x43c078
TiXmlComment* node_to_comment(TiXmlNode* self);                                // 0x43c080
TiXmlUnknown* node_to_unknown(TiXmlNode* self);                                // 0x43c088
TiXmlText* node_to_text(TiXmlNode* self);                                      // 0x43c090
TiXmlDeclaration* node_to_declaration(TiXmlNode* self);                        // 0x43c098
const TiXmlElement* element_to_element_c(const TiXmlNode* self);               // 0x43c0a0
TiXmlElement* element_to_element(TiXmlNode* self);                             // 0x43c0a4
const TiXmlComment* comment_to_comment_c(const TiXmlNode* self);               // 0x43c0a8
TiXmlComment* comment_to_comment(TiXmlNode* self);                             // 0x43c0ac
const TiXmlText* text_to_text_c(const TiXmlNode* self);                        // 0x43c0b0
TiXmlText* text_to_text(TiXmlNode* self);                                      // 0x43c0b4
const TiXmlDeclaration* declaration_to_declaration_c(const TiXmlNode* self);   // 0x43c0b8
TiXmlDeclaration* declaration_to_declaration(TiXmlNode* self);                 // 0x43c0bc
const TiXmlUnknown* unknown_to_unknown_c(const TiXmlNode* self);               // 0x43c0c0
TiXmlUnknown* unknown_to_unknown(TiXmlNode* self);                             // 0x43c0c4
void base_destruct(TiXmlBase* self);                                           // 0x43c188
void base_destroy(TiXmlBase* self);                                            // 0x43c158
void unknown_destruct(TiXmlBase* self);                                        // 0x43d9c0
void unknown_destroy(TiXmlBase* self);                                         // 0x43d980
void text_destruct(TiXmlBase* self);                                           // 0x43da10
void text_destroy(TiXmlBase* self);                                            // 0x43d9d0
void comment_destruct(TiXmlBase* self);                                        // 0x43da60
void comment_destroy(TiXmlBase* self);                                         // 0x43da20
void declaration_destruct(TiXmlBase* self);                                    // 0x43da70
void declaration_destroy(TiXmlBase* self);                                     // 0x43dafc

// TiXmlNode
void node_construct(TiXmlNode* self, NodeType type);                            // 0x2f6a14 / 0x2f6aa8
void node_destruct(TiXmlBase* self);                                            // 0x2f6398 / 0x2f64f8 (vt slot 0)
void node_destroy(TiXmlBase* self);                                             // 0x2f6444 (vt slot 1)
void node_copy_to(const TiXmlNode* self, TiXmlNode* target);                    // 0x2faaa8
void node_clear(TiXmlNode* self);                                               // 0x2f37d0
TiXmlNode* node_link_end_child(TiXmlNode* self, TiXmlNode* add_this);           // 0x2f3854
TiXmlNode* node_insert_end_child(TiXmlNode* self, const TiXmlNode* add_this);   // 0x2f565c
TiXmlNode* node_insert_before_child(TiXmlNode* self, TiXmlNode* before_this,
                                    const TiXmlNode* add_this);                 // 0x2f3898
TiXmlNode* node_insert_after_child(TiXmlNode* self, TiXmlNode* after_this,
                                   const TiXmlNode* add_this);                  // 0x2f3958
TiXmlNode* node_replace_child(TiXmlNode* self, TiXmlNode* replace_this,
                              const TiXmlNode* with_this);                      // 0x2f3a18
bool node_remove_child(TiXmlNode* self, TiXmlNode* remove_this);                // 0x2f3b20
const TiXmlNode* node_first_child(const TiXmlNode* self, const char* value);    // 0x2f453c
TiXmlNode* node_first_child(TiXmlNode* self, const char* value);                // 0x2f45c4
const TiXmlNode* node_last_child(const TiXmlNode* self, const char* value);     // 0x2f44b4
TiXmlNode* node_last_child(TiXmlNode* self, const char* value);                 // 0x2f4c34
const TiXmlNode* node_iterate_children(const TiXmlNode* self, const TiXmlNode* previous);   // 0x2f3bd8
TiXmlNode* node_iterate_children(TiXmlNode* self, TiXmlNode* previous);         // 0x2f3bf8
const TiXmlNode* node_iterate_children(const TiXmlNode* self, const char* value,
                                       const TiXmlNode* previous);              // 0x2f5a5c
TiXmlNode* node_iterate_children(TiXmlNode* self, const char* value, TiXmlNode* previous);   // 0x2f5de4
const TiXmlNode* node_previous_sibling(const TiXmlNode* self, const char* value);   // 0x2f4b24
TiXmlNode* node_previous_sibling(TiXmlNode* self, const char* value);           // 0x2f4bac
const TiXmlNode* node_next_sibling(const TiXmlNode* self, const char* value);   // 0x2f43a4
TiXmlNode* node_next_sibling(TiXmlNode* self, const char* value);               // 0x2f442c
const TiXmlElement* node_next_sibling_element(const TiXmlNode* self);           // 0x2f4a70
TiXmlElement* node_next_sibling_element(TiXmlNode* self);                       // 0x2f3ccc
const TiXmlElement* node_next_sibling_element(const TiXmlNode* self, const char* value);   // 0x2f5914
TiXmlElement* node_next_sibling_element(TiXmlNode* self, const char* value);    // 0x2f5ed0
const TiXmlElement* node_first_child_element(const TiXmlNode* self);            // 0x2f4e78
TiXmlElement* node_first_child_element(TiXmlNode* self);                        // 0x2f3c18
const TiXmlElement* node_first_child_element(const TiXmlNode* self, const char* value);    // 0x2f56ec
TiXmlElement* node_first_child_element(TiXmlNode* self, const char* value);     // 0x2f5c98
const TiXmlDocument* node_get_document(const TiXmlNode* self);                  // 0x2f3d80
TiXmlDocument* node_get_document(TiXmlNode* self);                              // 0x2f3e40
TiXmlNode* node_identify(TiXmlNode* self, const char* start, TiXmlEncoding encoding);   // 0x302730
StdOStream* ostream_put_node(StdOStream* out, const TiXmlNode* base);           // 0x2f3fb4 operator<<(ostream&, node)
StdIStream* istream_get_node(StdIStream* in, TiXmlNode* base);                  // 0x2f7590 operator>>(istream&, node)
StdString* string_put_node(StdString* out, const TiXmlNode* base);              // 0x2ffe58 operator<<(string&, node)

// TiXmlHandle (results returned through ret, which is also returned)
TiXmlHandle* handle_first_child(TiXmlHandle* ret, const TiXmlHandle* self);     // 0x2f4f90
TiXmlHandle* handle_first_child(TiXmlHandle* ret, const TiXmlHandle* self, const char* value);   // 0x2f5834
TiXmlHandle* handle_first_child_element(TiXmlHandle* ret, const TiXmlHandle* self);   // 0x2f62a4
TiXmlHandle* handle_first_child_element(TiXmlHandle* ret, const TiXmlHandle* self,
                                        const char* value);                     // 0x2f6fec
TiXmlHandle* handle_child(TiXmlHandle* ret, const TiXmlHandle* self, s32 index);   // 0x2f4f2c
TiXmlHandle* handle_child(TiXmlHandle* ret, const TiXmlHandle* self, const char* value, s32 index);   // 0x2f5b48
TiXmlHandle* handle_child_element(TiXmlHandle* ret, const TiXmlHandle* self, s32 index);   // 0x2f6124
TiXmlHandle* handle_child_element(TiXmlHandle* ret, const TiXmlHandle* self, const char* value,
                                  s32 index);                                   // 0x2f6d34

// TiXmlAttribute / TiXmlAttributeSet
void attribute_destruct(TiXmlAttribute* self);                                  // 0x2f6684 / 0x2f76f4
const TiXmlAttribute* attribute_next(const TiXmlAttribute* self);               // 0x2f3f00
TiXmlAttribute* attribute_next(TiXmlAttribute* self);                           // 0x2f4a3c
const TiXmlAttribute* attribute_previous(const TiXmlAttribute* self);           // 0x2f4a08
TiXmlAttribute* attribute_previous(TiXmlAttribute* self);                       // 0x2f49d4
int attribute_query_int_value(const TiXmlAttribute* self, s32* ival);       // 0x2f4298
int attribute_query_double_value(const TiXmlAttribute* self, double* dval);    // 0x2f4238
int attribute_int_value(const TiXmlAttribute* self);                            // 0x2f5610
double attribute_double_value(const TiXmlAttribute* self);                      // 0x2f55c8
void attribute_set_int_value(TiXmlAttribute* self, int value);                  // 0x2fb048
void attribute_set_double_value(TiXmlAttribute* self, double value);            // 0x2fb1dc
void attribute_print(const TiXmlBase* self, File* cfile, s32 depth);            // 0x2fcbc4 (vt)
const char* attribute_parse(TiXmlBase* self, const char* p, TiXmlParsingData* data,
                            TiXmlEncoding encoding);                            // 0x305294 (vt)
void attribute_stream_out(const TiXmlBase* self, StdOStream* out);              // 0x2fd000 (vt)

void attribute_set_construct(TiXmlAttributeSet* self);                          // 0x2f6968 / 0x2f6b3c
void attribute_set_add(TiXmlAttributeSet* self, TiXmlAttribute* add_me);        // 0x2f3f34
void attribute_set_remove(TiXmlAttributeSet* self, TiXmlAttribute* remove_me);  // 0x2f3f50
const TiXmlAttribute* attribute_set_find(const TiXmlAttributeSet* self, const StdString* name);   // 0x2f4074
TiXmlAttribute* attribute_set_find(TiXmlAttributeSet* self, const StdString* name);   // 0x2f50e0

// TiXmlElement
void element_construct(TiXmlElement* self, const char* value);                  // 0x2f9f80 / 0x2fa824
void element_construct(TiXmlElement* self, const StdString* value);             // 0x2f8010 / 0x2f816c
void element_construct_copy(TiXmlElement* self, const TiXmlElement* copy);      // 0x2ff480 / 0x2ffa10
void element_destruct(TiXmlBase* self);                                         // 0x2f72e0 / 0x2f7438 (vt slot 0)
void element_destroy(TiXmlBase* self);                                          // 0x2f7170 (vt slot 1)
void element_assign(TiXmlElement* self, const TiXmlElement* base);              // 0x2ff208 operator=
void element_clear_this(TiXmlElement* self);                                    // 0x2f601c
void element_copy_to(const TiXmlElement* self, TiXmlElement* target);           // 0x2fef84
const char* element_attribute(const TiXmlElement* self, const char* name);      // 0x2f9070
const char* element_attribute(const TiXmlElement* self, const char* name, s32* i);   // 0x2f934c
const char* element_attribute(const TiXmlElement* self, const char* name, double* d);   // 0x2f92bc
int element_query_int_attribute(const TiXmlElement* self, const char* name, s32* ival);   // 0x2f8dfc
int element_query_double_attribute(const TiXmlElement* self, const char* name, double* dval);   // 0x2f93d8
void element_set_attribute(TiXmlElement* self, const char* name, const char* value);   // 0x2fe8cc
void element_set_attribute(TiXmlElement* self, const char* name, int value);    // 0x2ff19c
void element_set_attribute(TiXmlElement* self, const StdString* name, const StdString* value);   // 0x2f7d34
void element_set_attribute(TiXmlElement* self, const StdString* name, int value);   // 0x2f9648
void element_set_double_attribute(TiXmlElement* self, const char* name, double value);   // 0x2ff12c
void element_remove_attribute(TiXmlElement* self, const char* name);            // 0x2f8b84
const char* element_get_text(const TiXmlElement* self);                         // 0x2f4df8
const char* element_read_value(TiXmlElement* self, const char* in, TiXmlParsingData* data,
                               TiXmlEncoding encoding);                         // 0x302b9c
void element_print(const TiXmlBase* self, File* cfile, s32 depth);              // 0x2f52a0 (vt)
const char* element_parse(TiXmlBase* self, const char* p, TiXmlParsingData* data,
                          TiXmlEncoding encoding);                              // 0x302f18 (vt)
void element_stream_out(const TiXmlBase* self, StdOStream* out);                // 0x2f67b0 (vt)
TiXmlNode* element_clone(const TiXmlNode* self);                                // 0x2ff718 (vt)
void element_stream_in(TiXmlNode* self, StdIStream* in, StdString* tag);        // 0x306394 (vt)

// TiXmlComment
void comment_construct_copy(TiXmlComment* self, const TiXmlComment* copy);      // 0x2f87f4 / 0x2f8aa0
void comment_assign(TiXmlComment* self, const TiXmlComment* base);              // 0x2f88d8 operator=
void comment_copy_to(const TiXmlComment* self, TiXmlComment* target);           // 0x2fe304
void comment_print(const TiXmlBase* self, File* cfile, s32 depth);              // 0x2f480c (vt)
const char* comment_parse(TiXmlBase* self, const char* p, TiXmlParsingData* data,
                          TiXmlEncoding encoding);                              // 0x30578c (vt)
void comment_stream_out(const TiXmlBase* self, StdOStream* out);                // 0x2f6748 (vt)
TiXmlNode* comment_clone(const TiXmlNode* self);                                // 0x2f86fc (vt)
void comment_stream_in(TiXmlNode* self, StdIStream* in, StdString* tag);        // 0x3023a4 (vt)

// TiXmlUnknown
void unknown_copy_to(const TiXmlUnknown* self, TiXmlUnknown* target);           // 0x2ffca8
void unknown_print(const TiXmlBase* self, File* cfile, s32 depth);              // 0x2f475c (vt)
const char* unknown_parse(TiXmlBase* self, const char* p, TiXmlParsingData* data,
                          TiXmlEncoding encoding);                              // 0x301df0 (vt)
void unknown_stream_out(const TiXmlBase* self, StdOStream* out);                // 0x2f66ec (vt)
TiXmlNode* unknown_clone(const TiXmlNode* self);                                // 0x2f89a8 (vt)
void unknown_stream_in(TiXmlNode* self, StdIStream* in, StdString* tag);        // 0x3021e0 (vt)

// TiXmlText
void text_copy_to(const TiXmlText* self, TiXmlText* target);                    // 0x300784
bool text_blank(const TiXmlText* self);                                         // 0x300f44
void text_print(const TiXmlBase* self, File* cfile, s32 depth);                 // 0x2f7af8 (vt)
const char* text_parse(TiXmlBase* self, const char* p, TiXmlParsingData* data,
                       TiXmlEncoding encoding);                                 // 0x304fa0 (vt)
void text_stream_out(const TiXmlBase* self, StdOStream* out);                   // 0x2fd464 (vt)
TiXmlNode* text_clone(const TiXmlNode* self);                                   // 0x2fae60 (vt)
void text_stream_in(TiXmlNode* self, StdIStream* in, StdString* tag);           // 0x3019b4 (vt)

// TiXmlDeclaration
void declaration_construct(TiXmlDeclaration* self, const char* version, const char* encoding,
                           const char* standalone);                             // 0x2fb9bc / 0x2fbeec
void declaration_construct(TiXmlDeclaration* self, const StdString* version, const StdString* encoding,
                           const StdString* standalone);                        // 0x2f82c8 / 0x2f8440
void declaration_construct_copy(TiXmlDeclaration* self, const TiXmlDeclaration* copy);   // 0x2fb4ac / 0x2fb658
void declaration_assign(TiXmlDeclaration* self, const TiXmlDeclaration* copy);  // 0x2fb374 operator=
void declaration_copy_to(const TiXmlDeclaration* self, TiXmlDeclaration* target);   // 0x2fe4b4
void declaration_print(const TiXmlBase* self, File* cfile, s32 depth);          // 0x2f48bc (vt)
const char* declaration_parse(TiXmlBase* self, const char* p, TiXmlParsingData* data,
                              TiXmlEncoding encoding);                          // 0x306cb0 (vt)
void declaration_stream_out(const TiXmlBase* self, StdOStream* out);            // 0x2fd278 (vt)
TiXmlNode* declaration_clone(const TiXmlNode* self);                            // 0x2fb804 (vt)
void declaration_stream_in(TiXmlNode* self, StdIStream* in, StdString* tag);    // 0x3017f4 (vt)

// TiXmlDocument
void document_construct(TiXmlDocument* self);                                   // 0x2fac68 / 0x2fce08
void document_construct(TiXmlDocument* self, const char* document_name);        // 0x2fc650 / 0x2fd550
void document_construct(TiXmlDocument* self, const StdString* document_name);   // 0x2fc41c / 0x2fc990
void document_construct_copy(TiXmlDocument* self, const TiXmlDocument* copy);   // 0x2fa654 / 0x2fa73c
void document_assign(TiXmlDocument* self, const TiXmlDocument* copy);           // 0x2fa5b0 operator=
void document_copy_to(const TiXmlDocument* self, TiXmlDocument* target);        // 0x2fa204
bool document_load_file(TiXmlDocument* self, TiXmlEncoding encoding);           // 0x2fe234
bool document_load_file(TiXmlDocument* self, const char* filename, TiXmlEncoding encoding);   // 0x2fdfe8
bool document_load_file(TiXmlDocument* self, File* file, TiXmlEncoding encoding);   // 0x2fd890
bool document_save_file(const TiXmlDocument* self);                             // 0x2f6be8
bool document_save_file(const TiXmlDocument* self, const char* filename);       // 0x2f65a4
bool document_save_file(const TiXmlDocument* self, File* fp);                   // 0x2f42f8
void document_set_error(TiXmlDocument* self, s32 err, const char* error_location, TiXmlParsingData* data,
                        TiXmlEncoding encoding);                                // 0x3014b0
void document_print(const TiXmlBase* self, File* cfile, s32 depth);             // 0x2f4d60 (vt)
const char* document_parse(TiXmlBase* self, const char* p, TiXmlParsingData* prev_data,
                           TiXmlEncoding encoding);                             // 0x303b30 (vt)
void document_stream_out(const TiXmlBase* self, StdOStream* out);               // 0x2f4cbc (vt)
TiXmlNode* document_clone(const TiXmlNode* self);                               // 0x2fa49c (vt)
void document_stream_in(TiXmlNode* self, StdIStream* in, StdString* tag);       // 0x305c00 (vt)

// static initialisation of each translation unit: __static_initialization_and_destruction_0(initialize,
// priority) builds/tears down the <iostream> init objects and the facet ids; the _GLOBAL__I/_GLOBAL__D
// wrappers are the .ctors/.dtors entries
void static_init_and_destruction_small(int initialize, int priority);          // 0x2f4fcc
void xml_small_static_init();                                                   // 0x2f50d0
void xml_small_static_term();                                                   // 0x2f50c0
void static_init_and_destruction_tinyxml(int initialize, int priority);        // 0x301034
void tinyxml_static_init();                                                     // 0x3010ec
void tinyxml_static_term();                                                     // 0x3010dc
void static_init_and_destruction_parser(int initialize, int priority);         // 0x307480
void tinyxmlparser_static_init();                                               // 0x307538
void tinyxmlparser_static_term();                                               // 0x307528

// ---- virtual dispatch (what the PS3 code does with a vtable call)

inline const TiXmlNodeVt* node_vt(const TiXmlNode* n) { return static_cast<const TiXmlNodeVt*>(n->vt.get()); }
// delete p
inline void destroy(TiXmlBase* b) { b->vt->destroy(b); }
inline void print(const TiXmlBase* b, File* cfile, s32 depth) { b->vt->print(b, cfile, depth); }
inline const char* parse(TiXmlBase* b, const char* p, TiXmlParsingData* data, TiXmlEncoding encoding) {
    return b->vt->parse(b, p, data, encoding);
}
inline void stream_out(const TiXmlBase* b, StdOStream* out) { b->vt->stream_out(b, out); }
inline const TiXmlDocument* to_document(const TiXmlNode* n) { return node_vt(n)->to_document_c(n); }
inline const TiXmlElement* to_element(const TiXmlNode* n) { return node_vt(n)->to_element_c(n); }
inline const TiXmlComment* to_comment(const TiXmlNode* n) { return node_vt(n)->to_comment_c(n); }
inline const TiXmlUnknown* to_unknown(const TiXmlNode* n) { return node_vt(n)->to_unknown_c(n); }
inline const TiXmlText* to_text(const TiXmlNode* n) { return node_vt(n)->to_text_c(n); }
inline const TiXmlDeclaration* to_declaration(const TiXmlNode* n) { return node_vt(n)->to_declaration_c(n); }
inline TiXmlDocument* to_document(TiXmlNode* n) { return node_vt(n)->to_document(n); }
inline TiXmlElement* to_element(TiXmlNode* n) { return node_vt(n)->to_element(n); }
inline TiXmlComment* to_comment(TiXmlNode* n) { return node_vt(n)->to_comment(n); }
inline TiXmlUnknown* to_unknown(TiXmlNode* n) { return node_vt(n)->to_unknown(n); }
inline TiXmlText* to_text(TiXmlNode* n) { return node_vt(n)->to_text(n); }
inline TiXmlDeclaration* to_declaration(TiXmlNode* n) { return node_vt(n)->to_declaration(n); }
inline TiXmlNode* clone(const TiXmlNode* n) { return node_vt(n)->clone(n); }
inline void stream_in(TiXmlNode* n, StdIStream* in, StdString* tag) { node_vt(n)->stream_in(n, in, tag); }

// small inline TinyXML methods (header code in tinyxml.h)
inline const char* node_value(const TiXmlNode* n) { return n->value.c_str(); }
inline bool base_is_white_space(char c) {
    return c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '\v' || c == '\f';
}
// TiXmlBase(): TiXmlCursor() clears the location, userData = 0
inline void base_construct(TiXmlBase* b, const TiXmlBaseVt* vt) {
    b->vt = vt;
    b->location.row = -1;
    b->location.col = -1;
    b->userData = nullptr;
}

}  // namespace gowc::xml
