// SuperMedo God of War Collection PC - decompiled GOW1: boost::regex 1.33's expression compiler
// (basic_regex_creator + basic_regex_parser over `const char*`, c_regex_traits<char>), as the asset directories
// use it for their refused-name patterns (basic_regex::do_assign 0x42fde8, flags 0x310300 = extended | icase).
//
// The parser object lives on do_assign's stack; it keeps the PS3 layout anyway (its fields are checked against
// the code). In this build char is signed (the code sign-extends every character) and there are no C++
// exceptions: "throwing" builds the regex_error, hands it to boost::throw_exception (which returns) and goes on.
#pragma once
#include "gow1/assets/c_ctype.h"
#include "gow1/assets/regex_engine.h"
#include "gow1/assets/regex_support.h"
#include "sdk/ps3std/string.h"

namespace gowc::assets {

// regex_constants::error_type
enum RegexErrorCode : s32 {
    kErrorOk = 0,
    kErrorNoMatch = 1,
    kErrorBadPattern = 2,
    kErrorCollate = 3,
    kErrorCtype = 4,
    kErrorEscape = 5,
    kErrorBackref = 6,
    kErrorBrack = 7,
    kErrorParen = 8,
    kErrorBrace = 9,
    kErrorBadBrace = 10,
    kErrorRange = 11,
    kErrorSpace = 12,
    kErrorBadRepeat = 13,
    kErrorEnd = 14,
    kErrorSize = 15,
    kErrorRightParen = 16,
    kErrorEmpty = 17,
};

// regex_constants::syntax_type (what get_default_syntax_type gives a character)
enum : u8 {
    kSyntaxChar = 0,
    kSyntaxOpenMark = 1,
    kSyntaxCloseMark = 2,
    kSyntaxDollar = 3,
    kSyntaxCaret = 4,
    kSyntaxDot = 5,
    kSyntaxStar = 6,
    kSyntaxPlus = 7,
    kSyntaxQuestion = 8,
    kSyntaxOpenSet = 9,
    kSyntaxCloseSet = 10,
    kSyntaxOr = 11,
    kSyntaxEscape = 12,
    kSyntaxHash = 13,
    kSyntaxDash = 14,
    kSyntaxOpenBrace = 15,
    kSyntaxCloseBrace = 16,
    kSyntaxDigit = 17,
    kSyntaxNewline = 26,
    kSyntaxComma = 27,
    kSyntaxColon = 36,
    kSyntaxEqual = 37,
};
// regex_constants::escape_syntax_type (what get_default_escape_syntax_type gives the character after '\')
enum : u8 {
    kEscapeIdentity = 0,
    kEscapeDecimal = 17,        // syntax_digit (also escape_type_backref)
    kEscapeWordAssert = 18,
    kEscapeNotWordAssert = 19,
    kEscapeLeftWord = 20,
    kEscapeRightWord = 21,
    kEscapeClass = 22,
    kEscapeNotClass = 23,
    kEscapeStartBuffer = 24,
    kEscapeEndBuffer = 25,
    kEscapeControlA = 28,
    kEscapeControlF = 29,
    kEscapeControlN = 30,
    kEscapeControlR = 31,
    kEscapeControlT = 32,
    kEscapeControlV = 33,
    kEscapeHex = 34,
    kEscapeAsciiControl = 35,
    kEscapeE = 38,
    kEscapeEUpper = 47,         // \E
    kEscapeQ = 48,
    kEscapeX = 49,
    kEscapeC = 50,
    kEscapeZ = 51,
    kEscapeG = 52,
    kEscapeProperty = 54,
    kEscapeNotProperty = 55,
    kEscapeNamedChar = 56,
};

// the rest of regbase's syntax options the compiler reads
enum : u32 {
    kRegexNoBkRefs = 1u << 8,       // also no_char_classes
    kRegexNoModM = 1u << 10,        // also bk_plus_qm
    kRegexModX = 1u << 11,          // also bk_vbar
    kRegexModS = 1u << 12,          // also emacs_ex
    kRegexNoModS = 1u << 13,
    kRegexNoEscapeInLists = 1u << 16,
    kRegexNewlineAlt = 1u << 17,
    kRegexNoExcept = 1u << 18,
    kRegexNosubs = 1u << 22,
};

// re_detail::digraph<char>
struct Digraph {
    char first;
    char second;
};
GOWC_SIZE(Digraph, 2);

// re_detail::basic_char_set<char, c_regex_traits<char>> (a [...] set while it is parsed)
struct BasicCharSet {
    ps3std::vector<Digraph> singles;       // 0x00
    ps3std::vector<Digraph> ranges;        // 0x10 the end points, two per range
    u8 negate;                             // 0x20
    u8 has_digraphs;                       // 0x21
    u8 _22[2];
    be<u32> classes;                       // 0x24
    be<u32> negated_classes;               // 0x28
    u8 empty;                              // 0x2c
    u8 _2d[3];
    ps3std::vector<Digraph> equivalents;   // 0x30
};
GOWC_OFFSET(BasicCharSet, negate, 0x20);
GOWC_OFFSET(BasicCharSet, classes, 0x24);
GOWC_OFFSET(BasicCharSet, empty, 0x2c);
GOWC_OFFSET(BasicCharSet, equivalents, 0x30);
GOWC_SIZE(BasicCharSet, 0x40);

void char_set_construct(BasicCharSet* s);                      // 0x42db20
void char_set_destruct(BasicCharSet* s);
void char_set_add_single(BasicCharSet* s, const Digraph* c);   // 0x414e60

// re_case (syntax_element_toggle_case) uses ReToggleCase; the creator's own states use the engine's records.

// re_detail::basic_regex_parser<char, c_regex_traits<char>> (basic_regex_creator at the start)
struct RegexParser {
    // basic_regex_creator
    bep<RegexData> pdata;                  // 0x00 m_pdata
    bep<const void> traits;                // 0x04 m_traits (the empty regex_traits_wrapper)
    bep<ReSyntaxBase> last_state;          // 0x08 m_last_state
    u8 icase;                              // 0x0c m_icase
    u8 _0d[3];
    be<u32> repeater_id;                   // 0x10 m_repeater_id
    u8 has_backrefs;                       // 0x14 m_has_backrefs
    u8 _15[3];
    be<u32> backrefs;                      // 0x18 m_backrefs (bit n - 1: sub-expression n is closed)
    u8 _1c[4];
    be<u64> bad_repeats;                   // 0x20 m_bad_repeats
    be<u32> word_mask;                     // 0x28 m_word_mask
    be<u32> mask_space;                    // 0x2c m_mask_space
    be<u32> lower_mask;                    // 0x30 m_lower_mask
    be<u32> upper_mask;                    // 0x34 m_upper_mask
    be<u32> alpha_mask;                    // 0x38 m_alpha_mask
    // basic_regex_parser
    bfn<bool(RegexParser*)> parser_proc;   // 0x3c m_parser_proc: a pointer to member function {OPD, adjust}
    be<s32> parser_proc_adj;               // 0x40   (parse_extended 0x4f5880, parse_basic 0x4f5878,
                                           //         parse_literal 0x4f5648; the adjustment is 0)
    bep<const char> base;                  // 0x44 m_base
    bep<const char> end;                   // 0x48 m_end
    bep<const char> position;              // 0x4c m_position
    be<u32> mark_count;                    // 0x50 m_mark_count
    be<s32> paren_start;                   // 0x54 m_paren_start
    be<s32> alt_insert_point;              // 0x58 m_alt_insert_point
    u8 has_case_change;                    // 0x5c m_has_case_change
    u8 _5d[3];
    ps3std::vector<be<s32>> alt_jumps;     // 0x60 m_alt_jumps
};
GOWC_OFFSET(RegexParser, bad_repeats, 0x20);
GOWC_OFFSET(RegexParser, alpha_mask, 0x38);
GOWC_OFFSET(RegexParser, position, 0x4c);
GOWC_OFFSET(RegexParser, alt_jumps, 0x60);
GOWC_SIZE(RegexParser, 0x70);

// ---- basic_regex_creator
ReSyntaxBase* creator_append_state(RegexParser* p, u32 type, u32 size);              // 0x40b850
ReSyntaxBase* creator_insert_state(RegexParser* p, s32 pos, u32 type, u32 size);
ReLiteral* creator_append_literal(RegexParser* p, char c);
ReSyntaxBase* creator_append_set(RegexParser* p, const BasicCharSet* set);             // has_digraphs ? long : narrow
ReSyntaxBase* creator_append_set_narrow(RegexParser* p, const BasicCharSet* set);      // 0x40cb40
ReSyntaxBase* creator_append_set_long(RegexParser* p, const BasicCharSet* set);        // 0x40dec8
void creator_create_startmap(RegexParser* p, ReSyntaxBase* state, u8* l_map, be<u32>* pnull, u8 mask);   // 0x42e618
void creator_create_startmaps(RegexParser* p, ReSyntaxBase* state);                     // 0x42eec0
void creator_finalize(RegexParser* p, const char* p1, const char* p2);                  // 0x42f700
// re_is_set_member over a writable buffer (create_startmap's one-character probe)
char* re_is_set_member_buf(char* next, char* last, const ReSetLong* set, const RegexData* e, bool icase);   // 0x42db70

// ---- basic_regex_parser
void parser_construct(RegexParser* p, RegexData* data);                               // 0x42afb8
void parser_parse(RegexParser* p, const char* p1, const char* p2, u32 flags);          // 0x42fb68
void parser_fail(RegexParser* p, s32 error, s32 position);                             // 0x40f288
bool parser_parse_extended(RegexParser* p);                                            // 0x41917c
bool parser_parse_basic(RegexParser* p);                                               // 0x418e8c
bool parser_parse_literal(RegexParser* p);                                             // 0x40b960
bool parser_parse_open_paren(RegexParser* p);                                          // 0x411dc8
bool parser_parse_basic_escape(RegexParser* p);                                        // 0x4187fc
bool parser_parse_extended_escape(RegexParser* p);                                     // 0x4163c0
bool parser_parse_match_any(RegexParser* p);
bool parser_parse_repeat(RegexParser* p, u32 low, u32 high);                           // 0x4107a8
bool parser_parse_repeat_range(RegexParser* p, bool isbasic);                          // 0x410b00
bool parser_parse_alt(RegexParser* p);                                                 // 0x4185d8
bool parser_parse_set(RegexParser* p);                                                 // 0x417dcc
bool parser_parse_inner_set(RegexParser* p, BasicCharSet* set);                        // 0x417308
void parser_parse_set_literal(RegexParser* p, BasicCharSet* set);                      // 0x415110
Digraph* parser_get_next_set_literal(Digraph* out, RegexParser* p, BasicCharSet* set);  // 0x410078
char parser_unescape_character(RegexParser* p);                                        // 0x40f910
bool parser_parse_backref(RegexParser* p);                                             // 0x4104a4
bool parser_parse_QE(RegexParser* p);                                                  // 0x40f620
bool parser_parse_perl_extension(RegexParser* p);                                      // 0x411128
bool parser_add_emacs_code(RegexParser* p, bool negate);                               // 0x416c38
u32 parser_parse_options(RegexParser* p);                                              // 0x40f480
bool parser_unwind_alts(RegexParser* p, s32 last_paren_start);                         // 0x410fe4
void alt_jumps_push_back(ps3std::vector<be<s32>>* v, const be<s32>* value);            // 0x418174

// basic_regex::do_assign(p1, p2, flags): compile [p1, p2) into a new implementation and swap it in
BasicRegex* basic_regex_do_assign(BasicRegex* e, const char* p1, const char* p2, u32 flags);   // 0x42fde8

// c_regex_traits<char> pieces the compiler calls
s32 regex_value(char c, s32 radix);                          // 0x2ce058 c_regex_traits<char>::value
u8 regex_syntax_type(u8 ch);                                 // 0x2d2424 get_default_syntax_type
u8 regex_escape_syntax_type(u8 ch);                          // 0x2d2410 get_default_escape_syntax_type
u32 regex_lookup_classname(const char* p1, const char* p2);  // 0x2ce328
ps3std::string* regex_lookup_collatename(ps3std::string* out, const char* p1, const char* p2);   // 0x2cf958

// the shared_ptr count blocks (regex_impl.cpp)
extern const render::SharedCountVt g_regex_traits_count_vt;   // 0x4d96a8
extern const render::SharedCountVt g_regex_impl_count_vt;     // 0x4d96c8

// ---- the creator's inline helpers (raw_storage / getoffset / getaddress / translate)
void* raw_storage_insert(RawStorage* self, u32 pos, u32 n);   // 0x2d21c8

inline u8* data_start(const RegexParser* p) { return p->pdata->data.start.get(); }
inline u32 data_size(const RegexParser* p) { return u32(p->pdata->data.end.get() - p->pdata->data.start.get()); }
// raw_storage::align(): the used size rounded up to 4
inline void data_align(RegexParser* p) {
    RawStorage& d = p->pdata->data;
    d.end = d.start.get() + ((data_size(p) + 3) & ~3u);
}
// raw_storage::extend(n): n more bytes at the end (growing the buffer first when they don't fit)
inline void* data_extend(RegexParser* p, u32 n) {
    RawStorage& d = p->pdata->data;
    if (u32(d.last.get() - d.end.get()) < n) raw_storage_resize(&d, n + data_size(p));
    u8* result = d.end.get();
    d.end = result + n;
    return result;
}
inline s32 getoffset(const RegexParser* p, const void* addr) {
    return s32(static_cast<const u8*>(addr) - data_start(p));
}
template <class T = ReSyntaxBase>
inline T* getaddress(const RegexParser* p, s32 off) { return reinterpret_cast<T*>(data_start(p) + off); }
// while the machine is built, next / alt hold byte offsets from their own state
inline be<s32>& next_offset(ReSyntaxBase* s) { return *reinterpret_cast<be<s32>*>(&s->next); }
inline be<s32>& alt_offset(ReJump* s) { return *reinterpret_cast<be<s32>*>(&s->alt); }
// m_traits.translate(c, icase): the "C" locale tolower
inline char regex_translate(char c, bool icase) { return icase ? char(c_tolower(u8(c))) : c; }

}  // namespace gowc::assets
