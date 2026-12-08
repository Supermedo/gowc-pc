// SuperMedo God of War Collection PC - decompiled GOW1: the boost::regex (1.33) engine the asset directories use
// for their name patterns: the compiled expression (regex_data / basic_regex_implementation), its state
// machine records, match_results and the non-recursive perl_matcher. All PS3 layout; the expression is
// matched over `const char*` (the PS3 char is unsigned, so the code reads bytes).
#pragma once
#include "gow1/assets/raw_storage.h"
#include "gow1/assets/regex_support.h"
#include "gow1/assets/std_error.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3std/vector.h"

namespace gowc::assets {

// ------------------------------------------------------------------------------------------- the compiled form

// re_detail::syntax_element_type (the matcher's dispatch index)
enum SyntaxElement : u32 {
    kElemStartmark = 0,
    kElemEndmark = 1,
    kElemLiteral = 2,
    kElemStartLine = 3,
    kElemEndLine = 4,
    kElemWild = 5,
    kElemMatch = 6,
    kElemWordBoundary = 7,
    kElemWithinWord = 8,
    kElemWordStart = 9,
    kElemWordEnd = 10,
    kElemBufferStart = 11,
    kElemBufferEnd = 12,
    kElemBackref = 13,
    kElemLongSet = 14,
    kElemSet = 15,
    kElemJump = 16,
    kElemAlt = 17,
    kElemRep = 18,
    kElemCombining = 19,
    kElemSoftBufferEnd = 20,
    kElemRestartContinue = 21,
    kElemDotRep = 22,
    kElemCharRep = 23,
    kElemShortSetRep = 24,
    kElemLongSetRep = 25,
    kElemBackstep = 26,
    kElemAssertBackref = 27,
    kElemToggleCase = 28,
};

// the masks of re_alt::_map / can_be_null
enum : u8 { kMaskTake = 1, kMaskSkip = 2, kMaskAny = 3 };
// re_dot::mask values (match_any_mask)
enum : u8 { kTestNotNewline = 2, kTestNewline = 3 };

struct ReSyntaxBase {
    be<u32> type;                 // 0x00 SyntaxElement
    bep<ReSyntaxBase> next;       // 0x04 (an offset while the expression is being built)
};
GOWC_SIZE(ReSyntaxBase, 8);
struct ReBrace : ReSyntaxBase {   // startmark / endmark / backref / assert_backref
    be<s32> index;                // 0x08
};
struct ReDot : ReSyntaxBase {
    u8 mask;                      // 0x08
    u8 _09[3];
};
struct ReLiteral : ReSyntaxBase {
    be<u32> length;               // 0x08 the characters follow at 0x0c
    const u8* chars() const { return reinterpret_cast<const u8*>(this) + 0x0c; }
};
struct ReSet : ReSyntaxBase {
    u8 map[256];                  // 0x08
};
struct ReSetLong : ReSyntaxBase {
    be<u32> csingles;             // 0x08
    be<u32> cranges;              // 0x0c
    be<u32> cequivalents;         // 0x10
    be<u32> cclasses;             // 0x14
    be<u32> cnclasses;            // 0x18
    u8 isnot;                     // 0x1c
    u8 singleton;                 // 0x1d
    u8 _1e[2];
    // the singles / ranges / equivalents follow as NUL-terminated strings at 0x20
    const u8* data() const { return reinterpret_cast<const u8*>(this) + 0x20; }
};
GOWC_SIZE(ReSetLong, 0x20);
struct ReJump : ReSyntaxBase {
    bep<ReSyntaxBase> alt;        // 0x08
};
struct ReAlt : ReJump {
    u8 map[256];                  // 0x0c
    be<u32> can_be_null;          // 0x10c
};
GOWC_SIZE(ReAlt, 0x110);   // can_be_null at 0x10c
struct ReRepeat : ReAlt {
    be<u32> min;                  // 0x110
    be<u32> max;                  // 0x114
    be<s32> id;                   // 0x118
    u8 leading;                   // 0x11c
    u8 greedy;                    // 0x11d
    u8 _11e[2];
};
GOWC_SIZE(ReRepeat, 0x120);
struct ReToggleCase : ReSyntaxBase {
    u8 icase;                     // 0x08
    u8 _09[3];
};

// re_detail::regex_data<char, c_regex_traits<char>> (the start of basic_regex_implementation)
struct RegexData {
    bep<void> traits;                       // 0x00 m_ptraits (shared_ptr<regex_traits_wrapper>)
    bep<render::SharedCount> traits_count;  // 0x04
    be<u32> flags;                          // 0x08 m_flags (syntax_option_type)
    be<s32> status;                         // 0x0c m_status (0 = a valid expression)
    bep<const char> expression;             // 0x10
    be<s32> expression_len;                 // 0x14
    be<u32> mark_count;                     // 0x18
    bep<ReSyntaxBase> first_state;          // 0x1c
    be<u32> restart_type;                   // 0x20
    u8 startmap[256];                       // 0x24
    be<u32> can_be_null;                    // 0x124
    RawStorage data;                        // 0x128 the states
    be<u32> word_mask;                      // 0x134
};
GOWC_OFFSET(RegexData, data, 0x128);
GOWC_OFFSET(RegexData, word_mask, 0x134);
GOWC_SIZE(RegexData, 0x138);

// boost::basic_regex<char>: a shared_ptr to the implementation
struct BasicRegex {
    bep<RegexData> impl;                    // 0x00
    bep<render::SharedCount> pn;            // 0x04
};
GOWC_SIZE(BasicRegex, 8);

// regbase flags the matcher reads
enum : u32 {
    kRegexBasicSyntax = 1,
    kRegexLiteral = 2,
    kRegexMainOptionType = 3,
    kRegexNoPerlEx = 1u << 9,
    kRegexEmacsEx = 1u << 12,
    kRegexIcase = 1u << 20,
    kRegexCollate = 1u << 21,
};
// regex_constants::match_flag_type
enum : u32 {
    kMatchNotBol = 0x1,
    kMatchNotEol = 0x2,
    kMatchNotBob = 0x4,
    kMatchNotEob = 0x8,
    kMatchNotBow = 0x10,
    kMatchNotEow = 0x20,
    kMatchNotDotNewline = 0x40,
    kMatchNotDotNull = 0x80,
    kMatchPrevAvail = 0x100,
    kMatchAny = 0x400,
    kMatchNotNull = 0x800,
    kMatchContinuous = 0x1000,
    kMatchPartial = 0x2000,
    kMatchNotInitialNull = 0x4000,
    kMatchAll = 0x8000,
    kMatchPerl = 0x10000,
    kMatchPosix = 0x20000,
    kMatchNosubs = 0x40000,
    kMatchSingleLine = 0x100000,
};

// ------------------------------------------------------------------------------------------- match results

struct SubMatch {
    bep<const u8> first;    // 0x00
    bep<const u8> second;   // 0x04
    u8 matched;             // 0x08
    u8 _09[3];
};
GOWC_SIZE(SubMatch, 0x0c);

// boost::match_results<const char*>: m_subs[0] is the suffix, [1] the prefix, [2] $0, [n + 2] $n
struct MatchResults {
    ps3std::vector<SubMatch> subs;   // 0x00
    bep<const u8> base;              // 0x10 m_base
    SubMatch null;                   // 0x14 m_null
};
GOWC_SIZE(MatchResults, 0x20);

void match_results_construct(MatchResults* m);
void match_results_destruct(MatchResults* m);
void match_results_maybe_assign(MatchResults* self, const MatchResults* m);   // 0x42c300

// ------------------------------------------------------------------------------------------- the matcher

// re_detail::repeater_count<const char*>
struct RepeaterCount {
    bep<bep<RepeaterCount>> stack;   // 0x00 where the current counter is kept (perl_matcher::next_count)
    bep<RepeaterCount> next;         // 0x04
    be<s32> id;                      // 0x08
    be<u32> count;                   // 0x0c
    bep<const u8> start_pos;         // 0x10
};
GOWC_SIZE(RepeaterCount, 0x14);

// the backtracking records (saved_state and its derived types), pushed downwards from m_backup_state
struct SavedState {
    be<u32> id;   // 0x00 the unwind table index
};
enum SavedStateId : u32 {
    kSavedEnd = 0,
    kSavedParen = 1,
    kSavedRecursionStopper = 2,
    kSavedAssertion = 3,
    kSavedAlt = 4,
    kSavedRepeaterCount = 5,
    kSavedExtraBlock = 6,
    kSavedGreedySingleRepeat = 7,
    kSavedRepSlowDot = 8,
    kSavedRepFastDot = 9,
    kSavedRepChar = 10,
    kSavedRepShortSet = 11,
    kSavedRepLongSet = 12,
    kSavedNonGreedyRepeat = 13,
};
struct SavedMatchedParen : SavedState {
    be<s32> index;   // 0x04
    SubMatch sub;    // 0x08
};
GOWC_SIZE(SavedMatchedParen, 0x14);
struct SavedPosition : SavedState {
    bep<const ReSyntaxBase> pstate;   // 0x04
    bep<const u8> position;           // 0x08
};
GOWC_SIZE(SavedPosition, 0x0c);
struct SavedAssertion : SavedPosition {
    u8 positive;   // 0x0c
    u8 _0d[3];
};
GOWC_SIZE(SavedAssertion, 0x10);
struct SavedRepeater : SavedState {
    RepeaterCount count;   // 0x04
};
GOWC_SIZE(SavedRepeater, 0x18);
struct SavedExtraBlock : SavedState {
    bep<u8> base;              // 0x04 the previous block
    bep<SavedState> end;       // 0x08 the previous m_backup_state
};
GOWC_SIZE(SavedExtraBlock, 0x0c);
struct SavedSingleRepeat : SavedState {
    be<u32> count;                    // 0x04
    bep<const ReRepeat> rep;          // 0x08
    bep<const u8> last_position;      // 0x0c
};
GOWC_SIZE(SavedSingleRepeat, 0x10);

// re_detail::perl_matcher<const char*, allocator, regex_traits<char, c_regex_traits<char>>> (non-recursive)
struct PerlMatcher {
    bep<MatchResults> result;          // 0x00 m_result (a reference)
    bep<MatchResults> temp_match;      // 0x04 m_temp_match (scoped_ptr)
    bep<MatchResults> presult;         // 0x08
    bep<const u8> base;                // 0x0c
    bep<const u8> last;                // 0x10
    bep<const u8> position;            // 0x14
    bep<const u8> restart;             // 0x18
    bep<const u8> search_base;         // 0x1c
    bep<const u8> backstop;            // 0x20
    bep<const BasicRegex> re;          // 0x24
    bep<const void> traits_inst;       // 0x28
    bep<const ReSyntaxBase> pstate;    // 0x2c
    be<u32> match_flags;               // 0x30
    u8 _34[4];
    be<u64> state_count;               // 0x38
    be<u64> max_state_count;           // 0x40
    u8 icase;                          // 0x48
    u8 has_partial_match;              // 0x49
    u8 has_found_match;                // 0x4a
    u8 independent;                    // 0x4b
    bep<RepeaterCount> next_count;     // 0x4c
    RepeaterCount rep_obj;             // 0x50
    be<u32> word_mask;                 // 0x64
    u8 match_any_mask;                 // 0x68
    u8 _69[3];
    bep<u8> stack_base;                // 0x6c
    bep<SavedState> backup_state;      // 0x70
    u8 recursive_result;               // 0x74
    u8 _75[3];
    be<u32> used_block_count;          // 0x78
    u8 _7c[4];
};
GOWC_OFFSET(PerlMatcher, state_count, 0x38);
GOWC_OFFSET(PerlMatcher, next_count, 0x4c);
GOWC_OFFSET(PerlMatcher, word_mask, 0x64);
GOWC_OFFSET(PerlMatcher, used_block_count, 0x78);

// the constructor as regex_match inlines it: then construct_init (0x42d3c0)
void perl_matcher_construct(PerlMatcher* m, const u8* first, const u8* end, MatchResults* what,
                            const BasicRegex* e, u32 flags, const u8* b);
void perl_matcher_destruct(PerlMatcher* m);
void perl_matcher_construct_init(PerlMatcher* m, const BasicRegex* e, u32 f);   // 0x42d3c0
bool perl_matcher_match_imp(PerlMatcher* m);                                    // 0x415838
bool perl_matcher_match(PerlMatcher* m);                                        // 0x42daf8
bool perl_matcher_find_imp(PerlMatcher* m);                                     // 0x42bf08 (regex_search)
bool perl_matcher_find(PerlMatcher* m);                                         // 0x42c2d8

// regex_match(str, e, flags): the whole of str must match (flags | match_any)
bool regex_match(const char* str, const BasicRegex* e, u32 flags);

// re_detail::re_is_set_member: past the set member at next (next itself when there is none)
const u8* re_is_set_member(const u8* next, const u8* last, const ReSetLong* set, const RegexData* e,
                           bool icase);   // 0x40d408

// support code elsewhere in assets/
u32 regex_ctype_test(u8 ch, u32 mask);   // 0x2ce0cc c_regex_traits<char>::isctype
ps3std::string* regex_transform(ps3std::string* out, const char* p1, const char* p2);           // 0x2ce6a4
ps3std::string* regex_transform_primary(ps3std::string* out, const char* p1, const char* p2);   // 0x2ced10
void regex_raise_error(const void* traits, s32 code);   // 0x412ac8
void regex_verify_options(u32 syntax_options, u32 match_flags);   // 0x2d0e80


}  // namespace gowc::assets
