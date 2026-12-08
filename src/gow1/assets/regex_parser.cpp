// SuperMedo God of War Collection PC - decompiled GOW1: boost::regex 1.33's basic_regex_parser (the recursive
// descent over the expression text that drives basic_regex_creator). See regex_compiler.h.
#include "gow1/assets/regex_compiler.h"

#include <cstring>

namespace gowc::assets {

namespace {

// regex_traits_wrapper::syntax_type / escape_syntax_type: only 7-bit characters have one (char is signed)
u8 syntax_type(char c) { return (c & 0x7f) == c ? regex_syntax_type(u8(c)) : kSyntaxChar; }
u8 escape_syntax_type(char c) { return (c & 0x7f) == c ? regex_escape_syntax_type(u8(c)) : kEscapeIdentity; }
bool isctype(char c, u32 mask) { return regex_ctype_test(u8(c), mask) != 0; }

// syntax types that only the perl extensions use
enum : u8 { kSyntaxNot = 53 };

// global_toi(p1, p2, radix): the number at p1 (p1 moved past it), -1 when there is none. The first
// character's value is taken before p1 == p2 is checked.
s32 toi(const char*& p1, const char* p2, s32 radix) {
    s32 next_value = regex_value(*p1, radix);
    if (p1 == p2 || next_value < 0 || next_value >= radix) return -1;
    s32 result = 0;
    while (p1 != p2) {
        next_value = regex_value(*p1, radix);
        if (next_value < 0 || next_value >= radix) break;
        result = result * radix + next_value;
        ++p1;
    }
    return result;
}

u32 flags(const RegexParser* p) { return p->pdata->flags; }
// basic_regex_creator::flags(f): new options (m_icase follows)
void set_flags(RegexParser* p, u32 f) {
    p->pdata->flags = f;
    const bool icase = (f & kRegexIcase) != 0;
    if (bool(p->icase) != icase) p->icase = icase;
}

const char* pos(const RegexParser* p) { return p->position.get(); }
bool at_end(const RegexParser* p) { return p->position.get() == p->end.get(); }
void advance(RegexParser* p, s32 n = 1) { p->position = p->position.get() + n; }
s32 offset_from_base(const RegexParser* p) { return s32(pos(p) - p->base.get()); }
void fail_here(RegexParser* p, s32 error) { parser_fail(p, error, offset_from_base(p)); }

bool parse_all(RegexParser* p) {
    bool result = true;
    while (result && !at_end(p)) result = p->parser_proc.get()(p);
    return result;
}

void append_toggle_case(RegexParser* p, bool icase) {
    static_cast<ReToggleCase*>(creator_append_state(p, kElemToggleCase, sizeof(ReToggleCase)))->icase = icase;
}

// basic_char_set members not out of line
void char_set_add_class(BasicCharSet* s, u32 m) {
    s->classes = u32(s->classes) | m;
    s->empty = 0;
}
void char_set_add_negated_class(BasicCharSet* s, u32 m) {
    s->negated_classes = u32(s->negated_classes) | m;
    s->empty = 0;
}
void char_set_add_range(BasicCharSet* s, const Digraph& first, const Digraph& end) {
    s->ranges.push_back(first);
    s->ranges.push_back(end);
    if (first.second) s->has_digraphs = 1;
    if (end.second) s->has_digraphs = 1;
    s->empty = 0;
}
void char_set_add_equivalent(BasicCharSet* s, const Digraph& d) {
    s->equivalents.push_back(d);
    if (d.second) s->has_digraphs = 1;
    s->empty = 0;
}

// a set made of one (possibly negated) class: \w \d [[:alpha:]] \p{..} ...
bool append_class_set(RegexParser* p, u32 m, bool negate) {
    BasicCharSet set;
    char_set_construct(&set);
    if (negate) set.negate = 1;
    char_set_add_class(&set, m);
    const bool ok = creator_append_set(p, &set) != nullptr;
    char_set_destruct(&set);
    return ok;
}

ps3std::string lookup_collatename(const char* p1, const char* p2) {
    ps3std::string s;
    s.~basic_string();
    regex_lookup_collatename(&s, p1, p2);
    return s;
}

}  // namespace

// @gow1 0040f288 @gow2 003eb910  fail(error, position): the first error code is kept and the parse stops (the regex_error
// it would throw is never raised in this build; only its message is built and dropped)
void parser_fail(RegexParser* p, s32 error, s32 position) {
    (void)position;
    if (s32(p->pdata->status) == 0) p->pdata->status = error;
    p->position = p->end;
    ps3std::string message(get_default_error_string(error));
}

// @gow1 0042fb68 @gow2 003feb78  parse(p1, p2, flags)
void parser_parse(RegexParser* p, const char* p1, const char* p2, u32 f) {
    p->position = p1;
    p->base = p1;
    p->end = p2;
    p->pdata->flags = f;
    p->icase = (f & kRegexIcase) != 0;
    if (p1 == p2) {
        parser_fail(p, kErrorEmpty, 0);
        return;
    }
    switch (f & kRegexMainOptionType) {
    case 0: p->parser_proc = parser_parse_extended; break;   // perl_syntax_group
    case 1: p->parser_proc = parser_parse_basic; break;      // basic_syntax_group
    case 2: p->parser_proc = parser_parse_literal; break;
    default: break;                                          // (3 leaves it unset)
    }
    p->parser_proc_adj = 0;
    const bool result = parse_all(p);
    parser_unwind_alts(p, -1);
    set_flags(p, f);   // a global (?imsx) may have changed them
    if (!result) {
        parser_fail(p, kErrorParen, offset_from_base(p));
        return;
    }
    if (s32(p->pdata->status)) return;
    p->pdata->mark_count = 1 + u32(p->mark_count);
    creator_finalize(p, p1, p2);
}

// @gow1 0041917c @gow2 003f5804  parse_extended(): one element of a perl expression
bool parser_parse_extended(RegexParser* p) {
    switch (syntax_type(*pos(p))) {
    case kSyntaxOpenMark: return parser_parse_open_paren(p);
    case kSyntaxCloseMark: return false;
    case kSyntaxEscape: return parser_parse_extended_escape(p);
    case kSyntaxDot: return parser_parse_match_any(p);
    case kSyntaxCaret:
        advance(p);
        creator_append_state(p, (flags(p) & kRegexNoModM) ? kElemBufferStart : kElemStartLine, sizeof(ReSyntaxBase));
        return true;
    case kSyntaxDollar:
        advance(p);
        creator_append_state(p, (flags(p) & kRegexNoModM) ? kElemBufferEnd : kElemEndLine, sizeof(ReSyntaxBase));
        return true;
    case kSyntaxStar:
        if (pos(p) == p->base.get()) break;
        advance(p);
        return parser_parse_repeat(p, 0, ~0u);
    case kSyntaxQuestion:
        if (pos(p) == p->base.get()) break;
        advance(p);
        return parser_parse_repeat(p, 0, 1);
    case kSyntaxPlus:
        if (pos(p) == p->base.get()) break;
        advance(p);
        return parser_parse_repeat(p, 1, ~0u);
    case kSyntaxOpenBrace:
        advance(p);
        return parser_parse_repeat_range(p, false);
    case kSyntaxCloseBrace:
        parser_fail(p, kErrorBrace, s32(pos(p) - p->end.get()));
        return false;
    case kSyntaxOr: return parser_parse_alt(p);
    case kSyntaxOpenSet: return parser_parse_set(p);
    case kSyntaxNewline:
        if (flags(p) & kRegexNewlineAlt) return parser_parse_alt(p);
        return parser_parse_literal(p);
    case kSyntaxHash:
        // with mod_x (and perl extensions on) a comment runs to the end of the line
        if ((flags(p) & (kRegexNoPerlEx | kRegexModX)) == kRegexModX) {
            while (!at_end(p)) {
                const char c = *pos(p);
                advance(p);
                if (c == '\n' || c == '\r' || c == '\f') break;
            }
            return true;
        }
        return parser_parse_literal(p);
    default: return parser_parse_literal(p);
    }
    // a repeat with nothing before it
    parser_fail(p, kErrorBadRepeat, 0);
    return false;
}

// @gow1 00418e8c @gow2 003f5514  parse_basic(): one element of a POSIX basic expression
bool parser_parse_basic(RegexParser* p) {
    const ReSyntaxBase* last = p->last_state.get();
    const bool can_repeat = last && u32(last->type) != kElemStartLine;
    switch (syntax_type(*pos(p))) {
    case kSyntaxEscape: return parser_parse_basic_escape(p);
    case kSyntaxDot: return parser_parse_match_any(p);
    case kSyntaxCaret:
        advance(p);
        creator_append_state(p, kElemStartLine, sizeof(ReSyntaxBase));
        return true;
    case kSyntaxDollar:
        advance(p);
        creator_append_state(p, kElemEndLine, sizeof(ReSyntaxBase));
        return true;
    case kSyntaxStar:
        if (!can_repeat) return parser_parse_literal(p);
        advance(p);
        return parser_parse_repeat(p, 0, ~0u);
    case kSyntaxPlus:
        if (!can_repeat || !(flags(p) & kRegexEmacsEx)) return parser_parse_literal(p);
        advance(p);
        return parser_parse_repeat(p, 1, ~0u);
    case kSyntaxQuestion:
        if (!can_repeat || !(flags(p) & kRegexEmacsEx)) return parser_parse_literal(p);
        advance(p);
        return parser_parse_repeat(p, 0, 1);
    case kSyntaxOpenSet: return parser_parse_set(p);
    case kSyntaxNewline:
        if (flags(p) & kRegexNewlineAlt) return parser_parse_alt(p);
        return parser_parse_literal(p);
    default: return parser_parse_literal(p);
    }
}

// @gow1 0040b960 @gow2 003e7f30  parse_literal(): the character as a literal (a space is skipped under mod_x)
bool parser_parse_literal(RegexParser* p) {
    if ((flags(p) & (kRegexMainOptionType | kRegexModX | kRegexNoPerlEx)) != kRegexModX ||
        !isctype(*pos(p), p->mask_space))
        creator_append_literal(p, *pos(p));
    advance(p);
    return true;
}

// parse_match_any() (inlined everywhere): '.', with its newline behaviour from mod_s / no_mod_s
bool parser_parse_match_any(RegexParser* p) {
    advance(p);
    auto* dot = static_cast<ReDot*>(creator_append_state(p, kElemWild, sizeof(ReDot)));
    // force_not_newline 0, dont_care 1, force_newline 2
    dot->mask = (flags(p) & kRegexNoModS) ? 0 : (flags(p) & kRegexModS) ? 2 : 1;
    return true;
}

// @gow1 00411dc8 @gow2 003ee450  parse_open_paren(): a (marked) sub-expression up to its ')'
bool parser_parse_open_paren(RegexParser* p) {
    advance(p);
    if (at_end(p)) {
        fail_here(p, kErrorParen);
        return false;
    }
    // a perl (?...) extension
    if ((flags(p) & (kRegexMainOptionType | kRegexNoPerlEx)) == 0 ||
        (flags(p) & (kRegexMainOptionType | kRegexEmacsEx)) == (kRegexBasicSyntax | kRegexEmacsEx)) {
        if (syntax_type(*pos(p)) == kSyntaxQuestion) return parser_parse_perl_extension(p);
    }
    u32 markid = 0;
    if ((flags(p) & kRegexNosubs) == 0) {
        p->mark_count = u32(p->mark_count) + 1;
        markid = p->mark_count;
    }
    auto* pb = static_cast<ReBrace*>(creator_append_state(p, kElemStartmark, sizeof(ReBrace)));
    pb->index = s32(markid);
    const s32 last_paren_start = getoffset(p, pb);
    const s32 last_alt_point = p->alt_insert_point;
    data_align(p);
    p->alt_insert_point = s32(data_size(p));
    const u32 opts = flags(p);
    const u8 old_case_change = p->has_case_change;
    p->has_case_change = 0;
    parse_all(p);
    if (!parser_unwind_alts(p, last_paren_start)) return false;
    if (p->has_case_change) append_toggle_case(p, (opts & kRegexIcase) != 0);
    set_flags(p, opts);
    p->has_case_change = old_case_change;
    if (at_end(p)) {
        parser_fail(p, kErrorParen, s32(p->end.get() - p->base.get()));
        return false;
    }
    advance(p);   // the ')'
    pb = static_cast<ReBrace*>(creator_append_state(p, kElemEndmark, sizeof(ReBrace)));
    pb->index = s32(markid);
    p->paren_start = last_paren_start;
    p->alt_insert_point = last_alt_point;
    if (markid > 0 && markid < 32) p->backrefs = u32(p->backrefs) | (1u << (markid - 1));
    return true;
}

// @gow1 004187fc @gow2 003f4e84  parse_basic_escape(): '\' in a basic expression
bool parser_parse_basic_escape(RegexParser* p) {
    advance(p);
    const u32 f = flags(p);
    switch (escape_syntax_type(*pos(p))) {
    case kSyntaxOpenMark: return parser_parse_open_paren(p);
    case kSyntaxCloseMark: return false;
    case kSyntaxPlus:
        if (f & kRegexNoModM) {   // bk_plus_qm
            advance(p);
            return parser_parse_repeat(p, 1, ~0u);
        }
        return parser_parse_literal(p);
    case kSyntaxQuestion:
        if (f & kRegexNoModM) {
            advance(p);
            return parser_parse_repeat(p, 0, 1);
        }
        return parser_parse_literal(p);
    case kSyntaxOpenBrace:
        if (f & kRegexNoPerlEx) return parser_parse_literal(p);   // no_intervals
        advance(p);
        return parser_parse_repeat_range(p, true);
    case kSyntaxCloseBrace:
        if (f & kRegexNoPerlEx) return parser_parse_literal(p);
        fail_here(p, kErrorBrace);
        return false;
    case kSyntaxOr:
        if (f & kRegexModX) return parser_parse_alt(p);   // bk_vbar
        return parser_parse_literal(p);
    case kSyntaxDigit: return parser_parse_backref(p);
    case kEscapeStartBuffer:
    case kEscapeEndBuffer:
    case kEscapeWordAssert:
    case kEscapeNotWordAssert:
    case kEscapeLeftWord:
    case kEscapeRightWord: {
        if (!(f & kRegexEmacsEx)) return parser_parse_literal(p);
        u32 type;
        switch (escape_syntax_type(*pos(p))) {
        case kEscapeStartBuffer: type = kElemBufferStart; break;
        case kEscapeEndBuffer: type = kElemBufferEnd; break;
        case kEscapeWordAssert: type = kElemWordBoundary; break;
        case kEscapeNotWordAssert: type = kElemWithinWord; break;
        case kEscapeLeftWord: type = kElemWordStart; break;
        default: type = kElemWordEnd; break;
        }
        advance(p);
        creator_append_state(p, type, sizeof(ReSyntaxBase));
        return true;
    }
    default:
        if (f & kRegexEmacsEx) {
            switch (*pos(p)) {
            case 'w':
            case 'W':
                if (!append_class_set(p, p->word_mask, *pos(p) == 'W')) {
                    fail_here(p, kErrorCtype);
                    return false;
                }
                advance(p);
                return true;
            case 's': return parser_add_emacs_code(p, false);
            case 'S': return parser_add_emacs_code(p, true);
            case 'c':
            case 'C':
                // not supported
                fail_here(p, kErrorEscape);
                return false;
            default: break;
            }
        }
        return parser_parse_literal(p);
    }
}

// @gow1 004163c0 @gow2 003f2a48  parse_extended_escape(): '\' in a perl expression
bool parser_parse_extended_escape(RegexParser* p) {
    advance(p);
    bool negate = false;
    switch (escape_syntax_type(*pos(p))) {
    case kEscapeNotClass:
        negate = true;
        [[fallthrough]];
    case kEscapeClass: {
        const u32 m = regex_lookup_classname(pos(p), pos(p) + 1);
        if (m) {
            if (!append_class_set(p, m, negate)) {
                fail_here(p, kErrorCtype);
                return false;
            }
            advance(p);
            return true;
        }
        // not a class: an unknown escape
        break;
    }
    case kEscapeDecimal: return parser_parse_backref(p);
    case kEscapeLeftWord:
        advance(p);
        creator_append_state(p, kElemWordStart, sizeof(ReSyntaxBase));
        return true;
    case kEscapeRightWord:
        advance(p);
        creator_append_state(p, kElemWordEnd, sizeof(ReSyntaxBase));
        return true;
    case kEscapeStartBuffer:
        advance(p);
        creator_append_state(p, kElemBufferStart, sizeof(ReSyntaxBase));
        return true;
    case kEscapeEndBuffer:
        advance(p);
        creator_append_state(p, kElemBufferEnd, sizeof(ReSyntaxBase));
        return true;
    case kEscapeWordAssert:
        advance(p);
        creator_append_state(p, kElemWordBoundary, sizeof(ReSyntaxBase));
        return true;
    case kEscapeNotWordAssert:
        advance(p);
        creator_append_state(p, kElemWithinWord, sizeof(ReSyntaxBase));
        return true;
    case kEscapeZ:
        advance(p);
        creator_append_state(p, kElemSoftBufferEnd, sizeof(ReSyntaxBase));
        return true;
    case kEscapeQ: return parser_parse_QE(p);
    case kEscapeC: return parser_parse_match_any(p);
    case kEscapeX:
        advance(p);
        creator_append_state(p, kElemCombining, sizeof(ReSyntaxBase));
        return true;
    case kEscapeG:
        advance(p);
        creator_append_state(p, kElemRestartContinue, sizeof(ReSyntaxBase));
        return true;
    case kEscapeNotProperty:
        negate = true;
        [[fallthrough]];
    case kEscapeProperty: {
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorEscape);
            return false;
        }
        u32 m;
        if (syntax_type(*pos(p)) == kSyntaxOpenBrace) {
            // \p{name}
            const char* name = pos(p);
            while (!at_end(p) && syntax_type(*pos(p)) != kSyntaxCloseBrace) advance(p);
            if (at_end(p)) {
                fail_here(p, kErrorEscape);
                return false;
            }
            m = regex_lookup_classname(name + 1, pos(p));
            advance(p);
        } else {
            m = regex_lookup_classname(pos(p), pos(p) + 1);
            advance(p);
        }
        if (m) {
            if (!append_class_set(p, m, negate)) {
                fail_here(p, kErrorCtype);
                return false;
            }
            return true;
        }
        fail_here(p, kErrorCtype);
        break;   // (and on to the literal, as 1.33 does)
    }
    default: break;
    }
    creator_append_literal(p, parser_unescape_character(p));
    return true;
}

// @gow1 004107a8 @gow2 003ece30  parse_repeat(low, high): wrap the last element (or the last group) in a repeat
bool parser_parse_repeat(RegexParser* p, u32 low, u32 high) {
    bool greedy = true;
    // a perl non-greedy '?'
    if (!at_end(p) &&
        ((flags(p) & (kRegexMainOptionType | kRegexNoPerlEx)) == 0 ||
         (flags(p) & (kRegexMainOptionType | kRegexEmacsEx)) == (kRegexBasicSyntax | kRegexEmacsEx))) {
        if (syntax_type(*pos(p)) == kSyntaxQuestion) {
            greedy = false;
            advance(p);
        }
    }
    ReSyntaxBase* last = p->last_state.get();
    if (!last) {
        fail_here(p, kErrorBadRepeat);
        return false;
    }
    s32 insert_point;
    if (u32(last->type) == kElemEndmark) {
        // before the '(' of the last group
        insert_point = p->paren_start;
    } else if (u32(last->type) == kElemLiteral && u32(static_cast<ReLiteral*>(last)->length) > 1) {
        // split the literal: only its last character repeats
        auto* lit = static_cast<ReLiteral*>(last);
        const char c = reinterpret_cast<const char*>(lit)[sizeof(ReLiteral) + u32(lit->length) - 1];
        lit->length = u32(lit->length) - 1;
        lit = static_cast<ReLiteral*>(creator_append_state(p, kElemLiteral, sizeof(ReLiteral) + 1));
        lit->length = 1;
        reinterpret_cast<char*>(lit)[sizeof(ReLiteral)] = c;
        insert_point = getoffset(p, p->last_state.get());
    } else {
        // zero-width states, alternatives, jumps and group starts can't repeat
        constexpr u32 kNotRepeatable = (1u << kElemStartmark) | (1u << kElemStartLine) | (1u << kElemEndLine) |
                                       (1u << kElemWordBoundary) | (1u << kElemWithinWord) | (1u << kElemWordStart) |
                                       (1u << kElemWordEnd) | (1u << kElemBufferStart) | (1u << kElemBufferEnd) |
                                       (1u << kElemJump) | (1u << kElemAlt) | (1u << kElemSoftBufferEnd) |
                                       (1u << kElemRestartContinue) | (1u << kElemBackstep);   // 0x4331f99
        const u32 t = last->type;
        if (t < 32 && ((kNotRepeatable >> t) & 1)) {
            fail_here(p, kErrorBadRepeat);
            return false;
        }
        insert_point = getoffset(p, last);
    }
    auto* rep = static_cast<ReRepeat*>(creator_insert_state(p, insert_point, kElemRep, sizeof(ReRepeat)));
    rep->min = low;
    rep->max = high;
    rep->greedy = greedy;
    rep->leading = 0;
    const s32 rep_off = getoffset(p, rep);
    // the jump back to the repeat
    auto* jmp = static_cast<ReJump*>(creator_append_state(p, kElemJump, sizeof(ReJump)));
    alt_offset(jmp) = rep_off - getoffset(p, jmp);
    data_align(p);
    // and the repeat's way out past it
    rep = getaddress<ReRepeat>(p, rep_off);
    alt_offset(rep) = s32(data_size(p)) - rep_off;
    return true;
}

// @gow1 00410b00 @gow2 003ed188 @gow2 003ed3a4 @gow2 003ed534 (GOW2 cut the 1252 bytes in three: 540 + 400 + 312)  parse_repeat_range(isbasic): {n}, {n,}, {n,m} (\{ \} in basic syntax)
bool parser_parse_repeat_range(RegexParser* p, bool isbasic) {
    auto skip_space = [p] {
        while (!at_end(p) && isctype(*pos(p), p->mask_space)) advance(p);
    };
    skip_space();
    if (at_end(p)) {
        fail_here(p, kErrorBrace);
        return false;
    }
    const char* cur = pos(p);
    s32 v = toi(cur, p->end.get(), 10);
    p->position = cur;
    skip_space();
    if (v < 0) {
        fail_here(p, kErrorBadBrace);
        return false;
    }
    if (at_end(p)) {
        fail_here(p, kErrorBrace);
        return false;
    }
    const u32 min = u32(v);
    u32 max;
    if (syntax_type(*pos(p)) == kSyntaxComma) {
        advance(p);
        skip_space();
        if (at_end(p)) {
            fail_here(p, kErrorBrace);
            return false;
        }
        cur = pos(p);
        v = toi(cur, p->end.get(), 10);
        p->position = cur;
        max = v >= 0 ? u32(v) : ~0u;
    } else {
        max = min;
    }
    skip_space();
    if (at_end(p)) {
        fail_here(p, kErrorBrace);
        return false;
    }
    if (isbasic) {
        if (syntax_type(*pos(p)) != kSyntaxEscape) {
            fail_here(p, kErrorBadBrace);
            return false;
        }
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorBrace);
            return false;
        }
    }
    if (syntax_type(*pos(p)) != kSyntaxCloseBrace) {
        fail_here(p, kErrorBadBrace);
        return false;
    }
    advance(p);
    if (min > max) {
        fail_here(p, kErrorBadBrace);
        return false;
    }
    return parser_parse_repeat(p, min, max);
}

// @gow1 00418174 @gow2 003f47fc  vector<ptrdiff_t>::push_back (m_alt_jumps)
void alt_jumps_push_back(ps3std::vector<be<s32>>* v, const be<s32>* value) { v->push_back(*value); }

// @gow1 004185d8 @gow2 003f4c60  parse_alt(): '|': a trailing jump for this branch and an alternative at the insert point
bool parser_parse_alt(RegexParser* p) {
    const ReSyntaxBase* last = p->last_state.get();
    if (!last || u32(last->type) == kElemStartmark) {
        fail_here(p, kErrorEmpty);
        return false;
    }
    advance(p);
    ReSyntaxBase* pj = creator_append_state(p, kElemJump, sizeof(ReJump));
    be<s32> jump_offset;
    jump_offset = getoffset(p, pj);
    auto* palt = static_cast<ReAlt*>(creator_insert_state(p, p->alt_insert_point, kElemAlt, sizeof(ReAlt)));
    jump_offset = s32(jump_offset) + s32(sizeof(ReAlt));
    data_align(p);
    alt_offset(palt) = s32(data_size(p)) - getoffset(p, palt);
    // the next alternative goes in at the start of this new branch
    p->alt_insert_point = s32(data_size(p));
    if (p->has_case_change) append_toggle_case(p, p->icase);
    alt_jumps_push_back(&p->alt_jumps, &jump_offset);
    return true;
}

// @gow1 00410fe4 @gow2 003ed66c  unwind_alts(last_paren_start): point the pending branch-end jumps past the states added
bool parser_unwind_alts(RegexParser* p, s32 last_paren_start) {
    ps3std::vector<be<s32>>& v = p->alt_jumps;
    if (p->alt_insert_point == s32(data_size(p)) && v.size() && s32(v.end_ptr()[-1]) > last_paren_start) {
        // nothing after the last '|'
        fail_here(p, kErrorEmpty);
        return false;
    }
    while (v.size() && s32(v.end_ptr()[-1]) > last_paren_start) {
        const s32 jump_offset = v.end_ptr()[-1];
        v.last = v.last.get() - 1;
        data_align(p);
        auto* jmp = getaddress<ReJump>(p, jump_offset);
        alt_offset(jmp) = s32(data_size(p)) - jump_offset;
    }
    return true;
}

// @gow1 00417dcc @gow2 003f4454  parse_set(): a [...] set
bool parser_parse_set(RegexParser* p) {
    advance(p);
    if (at_end(p)) {
        fail_here(p, kErrorBrack);
        return false;
    }
    BasicCharSet set;
    char_set_construct(&set);
    const char* base = pos(p);        // just past the '['
    const char* item_base = pos(p);   // past the '[' or '^'
    bool result = false;
    bool done = false;
    while (!done && !at_end(p)) {
        switch (syntax_type(*pos(p))) {
        case kSyntaxCaret:
            if (pos(p) == base) {
                set.negate = 1;
                advance(p);
                item_base = pos(p);
            } else {
                parser_parse_set_literal(p, &set);
            }
            break;
        case kSyntaxCloseSet:
            if (pos(p) == item_base) {
                // a leading ']' is a member
                parser_parse_set_literal(p, &set);
                break;
            }
            advance(p);
            if (!creator_append_set(p, &set)) {
                fail_here(p, kErrorRange);
                result = false;
            } else {
                result = true;
            }
            done = true;
            break;
        case kSyntaxOpenSet:
            if (parser_parse_inner_set(p, &set)) break;
            result = true;   // (boost returns true here)
            done = true;
            break;
        case kSyntaxEscape: {
            // \d \w \s ... inside the set
            advance(p);
            const u8 t = escape_syntax_type(*pos(p));
            if (t == kEscapeClass || t == kEscapeNotClass) {
                const u32 m = regex_lookup_classname(pos(p), pos(p) + 1);
                if (m) {
                    if (t == kEscapeClass) char_set_add_class(&set, m);
                    else char_set_add_negated_class(&set, m);
                    advance(p);
                    break;
                }
            }
            advance(p, -1);
            parser_parse_set_literal(p, &set);
            break;
        }
        default: parser_parse_set_literal(p, &set); break;
        }
    }
    if (!done) result = !at_end(p);
    char_set_destruct(&set);
    return result;
}

// @gow1 00417308 @gow2 003f3990  parse_inner_set(set): [:class:], [=equiv=] or [.coll.] inside a set; false ends the set
bool parser_parse_inner_set(RegexParser* p, BasicCharSet* set) {
    advance(p);
    if (at_end(p)) {
        fail_here(p, kErrorBrack);
        return false;
    }
    switch (syntax_type(*pos(p))) {
    case kSyntaxDot:
        // a collating element: as a literal
        advance(p, -1);
        parser_parse_set_literal(p, set);
        return true;
    case kSyntaxColon: {
        if ((flags(p) & (kRegexMainOptionType | kRegexNoBkRefs)) == (kRegexBasicSyntax | kRegexNoBkRefs)) {
            // no_char_classes
            advance(p, -1);
            parser_parse_set_literal(p, set);
            return true;
        }
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorBrack);
            return false;
        }
        const char* name_first = pos(p);
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorBrack);
            return false;
        }
        while (!at_end(p) && syntax_type(*pos(p)) != kSyntaxColon) advance(p);
        const char* name_last = pos(p);
        if (at_end(p)) {
            fail_here(p, kErrorBrack);
            return false;
        }
        advance(p);
        if (at_end(p) || syntax_type(*pos(p)) != kSyntaxCloseSet) {
            fail_here(p, kErrorBrack);
            return false;
        }
        bool negated = false;
        if (syntax_type(*name_first) == kSyntaxCaret) {
            ++name_first;
            negated = true;
        }
        const u32 m = regex_lookup_classname(name_first, name_last);
        if (m == 0) {
            if (set->empty && name_last - name_first == 1) {
                // [[:<:]] and [[:>:]]: word start / end
                advance(p);
                if (!at_end(p) && syntax_type(*pos(p)) == kSyntaxCloseSet) {
                    if (escape_syntax_type(*name_first) == kEscapeLeftWord) {
                        advance(p);
                        creator_append_state(p, kElemWordStart, sizeof(ReSyntaxBase));
                        return false;
                    }
                    if (escape_syntax_type(*name_first) == kEscapeRightWord) {
                        advance(p);
                        creator_append_state(p, kElemWordEnd, sizeof(ReSyntaxBase));
                        return false;
                    }
                }
            }
            parser_fail(p, kErrorCtype, s32(name_first - p->base.get()));
            return false;
        }
        if (negated) char_set_add_negated_class(set, m);
        else char_set_add_class(set, m);
        advance(p);
        return true;
    }
    case kSyntaxEqual: {
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorBrack);
            return false;
        }
        const char* name_first = pos(p);
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorBrack);
            return false;
        }
        while (!at_end(p) && syntax_type(*pos(p)) != kSyntaxEqual) advance(p);
        const char* name_last = pos(p);
        if (at_end(p)) {
            fail_here(p, kErrorBrack);
            return false;
        }
        advance(p);
        if (at_end(p) || syntax_type(*pos(p)) != kSyntaxCloseSet) {
            fail_here(p, kErrorBrack);
            return false;
        }
        ps3std::string m = lookup_collatename(name_first, name_last);
        if (m.size() == 0 || m.size() > 2) {
            parser_fail(p, kErrorCollate, s32(name_first - p->base.get()));
            return false;
        }
        Digraph d;
        d.first = m[0];
        d.second = m.size() > 1 ? m[1] : 0;
        char_set_add_equivalent(set, d);
        advance(p);
        return true;
    }
    default:
        advance(p, -1);
        parser_parse_set_literal(p, set);
        return true;
    }
}

// @gow1 00415110 @gow2 003f1798  parse_set_literal(set): a member or a range a-b
void parser_parse_set_literal(RegexParser* p, BasicCharSet* set) {
    Digraph start_range;
    parser_get_next_set_literal(&start_range, p, set);
    if (at_end(p)) {
        fail_here(p, kErrorBrack);
        return;
    }
    if (syntax_type(*pos(p)) == kSyntaxDash) {
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorBrack);
            return;
        }
        if (syntax_type(*pos(p)) != kSyntaxCloseSet) {
            Digraph end_range;
            parser_get_next_set_literal(&end_range, p, set);
            char_set_add_range(set, start_range, end_range);
            if (syntax_type(*pos(p)) == kSyntaxDash) {
                advance(p);
                if (at_end(p)) {
                    fail_here(p, kErrorBrack);
                    return;
                }
                if (syntax_type(*pos(p)) == kSyntaxCloseSet) {
                    // a trailing '-'
                    advance(p, -1);
                    return;
                }
                fail_here(p, kErrorRange);
            }
            return;
        }
        advance(p, -1);   // "a-]": the '-' is a member of its own
    }
    char_set_add_single(set, &start_range);
}

// @gow1 00410078 @gow2 003ec700  get_next_set_literal(set): the next set member (a [.name.] collating element may be two
// characters)
Digraph* parser_get_next_set_literal(Digraph* out, RegexParser* p, BasicCharSet* set) {
    Digraph result = {0, 0};
    switch (syntax_type(*pos(p))) {
    case kSyntaxDash:
        if (!set->empty) {
            // only allowed at the end of the set
            advance(p);
            if (at_end(p) || syntax_type(*pos(p)) != kSyntaxCloseSet) {
                fail_here(p, kErrorRange);
                *out = result;
                return out;
            }
            advance(p, -1);
        }
        result.first = *pos(p);
        advance(p);
        break;
    case kSyntaxEscape:
        if (flags(p) & kRegexNoEscapeInLists) {
            result.first = *pos(p);
            advance(p);
            break;
        }
        advance(p);
        result.first = parser_unescape_character(p);
        break;
    case kSyntaxOpenSet: {
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorCollate);
            break;
        }
        if (syntax_type(*pos(p)) != kSyntaxDot) {
            advance(p, -1);
            result.first = *pos(p);
            advance(p);
            break;
        }
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorCollate);
            break;
        }
        const char* name_first = pos(p);
        const s32 name_off = s32(name_first - p->base.get());
        advance(p);
        if (at_end(p)) {
            parser_fail(p, kErrorCollate, name_off);
            break;
        }
        while (!at_end(p) && syntax_type(*pos(p)) != kSyntaxDot) advance(p);
        const char* name_last = pos(p);
        if (at_end(p)) {
            parser_fail(p, kErrorCollate, name_off);
            break;
        }
        advance(p);
        if (at_end(p) || syntax_type(*pos(p)) != kSyntaxCloseSet) {
            parser_fail(p, kErrorCollate, name_off);
            break;
        }
        advance(p);
        ps3std::string s = lookup_collatename(name_first, name_last);
        if (s.empty() || s.size() > 2) {
            parser_fail(p, kErrorCollate, name_off);
            break;
        }
        result.first = s[0];
        result.second = s.size() > 1 ? s[1] : 0;
        break;
    }
    default:
        result.first = *pos(p);
        advance(p);
        break;
    }
    *out = result;
    return out;
}

// @gow1 0040f910 @gow2 003ebf98  unescape_character(): the character an escape stands for (position past it); 0 on error
char parser_unescape_character(RegexParser* p) {
    if (at_end(p)) {
        fail_here(p, kErrorEscape);
        return 0;
    }
    char result;
    switch (escape_syntax_type(*pos(p))) {
    case kEscapeControlA: result = '\a'; break;
    case kEscapeE: result = 27; break;
    case kEscapeControlF: result = '\f'; break;
    case kEscapeControlN: result = '\n'; break;
    case kEscapeControlR: result = '\r'; break;
    case kEscapeControlT: result = '\t'; break;
    case kEscapeControlV: result = '\v'; break;
    case kEscapeWordAssert: result = '\b'; break;
    case kEscapeAsciiControl:
        // \cX
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorEscape);
            return 0;
        }
        result = char(s8(*pos(p)) % 32);
        break;
    case kEscapeHex: {
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorEscape);
            return 0;
        }
        if (syntax_type(*pos(p)) == kSyntaxOpenBrace) {
            // \x{hhh}
            advance(p);
            if (at_end(p)) {
                fail_here(p, kErrorEscape);
                return 0;
            }
            const char* cur = pos(p);
            const s32 i = toi(cur, p->end.get(), 16);
            p->position = cur;
            if (at_end(p) || i < 0 || syntax_type(*pos(p)) != kSyntaxCloseBrace) {
                fail_here(p, kErrorBadBrace);
                return 0;
            }
            advance(p);
            return char(i);
        }
        // \xhh
        const s32 len = s32(p->end.get() - pos(p)) < 2 ? s32(p->end.get() - pos(p)) : 2;
        const char* cur = pos(p);
        const s32 i = toi(cur, cur + len, 16);
        p->position = cur;
        if (i < 0 || (i >> 8) != 0) {
            fail_here(p, kErrorEscape);
            return 0;
        }
        return char(i);
    }
    case kEscapeDecimal: {
        // an octal escape: a 0 and up to 3 octal digits
        const s32 len = s32(p->end.get() - pos(p)) < 4 ? s32(p->end.get() - pos(p)) : 4;
        const char* bp = pos(p);
        s32 val = toi(bp, bp + 1, 8);
        if (val != 0) {
            fail_here(p, kErrorEscape);
            return 0;
        }
        const char* cur = pos(p);
        val = toi(cur, cur + len, 8);
        p->position = cur;
        if (val < 0) {
            fail_here(p, kErrorEscape);
            return 0;
        }
        return char(val);
    }
    case kEscapeNamedChar: {
        // \N{name}
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorEscape);
            return 0;
        }
        if (syntax_type(*pos(p)) == kSyntaxOpenBrace) {
            const char* base = pos(p);
            while (!at_end(p) && syntax_type(*pos(p)) != kSyntaxCloseBrace) advance(p);
            if (at_end(p)) {
                fail_here(p, kErrorEscape);
                return 0;
            }
            const char* name_last = pos(p);
            advance(p);
            ps3std::string s = lookup_collatename(base + 1, name_last);
            if (s.empty()) {
                fail_here(p, kErrorCollate);
                return 0;
            }
            if (s.size() == 1) return s[0];
        }
        fail_here(p, kErrorEscape);
        return 0;
    }
    default: result = *pos(p); break;
    }
    advance(p);
    return result;
}

// @gow1 004104a4 @gow2 003ecb2c  parse_backref(): \n, or an octal escape when n is 0 (or back-references are off)
bool parser_parse_backref(RegexParser* p) {
    const char* pc = pos(p);
    const s32 i = toi(pc, pos(p) + 1, 10);
    if (i == 0 || ((flags(p) & kRegexMainOptionType) == 0 && (flags(p) & kRegexNoBkRefs))) {
        creator_append_literal(p, parser_unescape_character(p));
        return true;
    }
    if (i > 0 && ((u32(p->backrefs) >> (i - 1)) & 1)) {
        p->position = pc;
        static_cast<ReBrace*>(creator_append_state(p, kElemBackref, sizeof(ReBrace)))->index = i;
        return true;
    }
    parser_fail(p, kErrorBackref, s32(pos(p) - p->end.get()));
    return false;
}

// @gow1 0040f620 @gow2 003ebca8  parse_QE(): \Q...\E, everything between as literals
bool parser_parse_QE(RegexParser* p) {
    advance(p);   // the Q
    const char* start = pos(p);
    const char* end;
    for (;;) {
        while (!at_end(p) && syntax_type(*pos(p)) != kSyntaxEscape) advance(p);
        if (at_end(p)) {
            // the expression may end inside \Q...
            end = pos(p);
            break;
        }
        advance(p);   // the escape
        if (at_end(p)) {
            fail_here(p, kErrorEscape);
            return false;
        }
        if (escape_syntax_type(*pos(p)) == kEscapeEUpper) {
            advance(p);
            end = pos(p) - 2;
            break;
        }
    }
    for (; start != end; ++start) creator_append_literal(p, *start);
    return true;
}

// @gow1 0040f480 @gow2 003ebb08  parse_options(): the flags of a (?imsx-imsx) group (0 when the text runs out)
u32 parser_parse_options(RegexParser* p) {
    u32 f = flags(p);
    for (bool breakout = false; !breakout;) {
        switch (*pos(p)) {
        case 's': f = (f | kRegexModS) & ~kRegexNoModS; break;
        case 'm': f &= ~kRegexNoModM; break;
        case 'i': f |= kRegexIcase; break;
        case 'x': f |= kRegexModX; break;
        default: breakout = true; continue;
        }
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorParen);
            return 0;
        }
    }
    if (*pos(p) == '-') {
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorParen);
            return 0;
        }
        for (bool breakout = false; !breakout;) {
            switch (*pos(p)) {
            case 's': f = (f & ~kRegexModS) | kRegexNoModS; break;
            case 'm': f |= kRegexNoModM; break;
            case 'i': f &= ~kRegexIcase; break;
            case 'x': f &= ~kRegexModX; break;
            default: breakout = true; continue;
            }
            advance(p);
            if (at_end(p)) {
                fail_here(p, kErrorParen);
                return 0;
            }
        }
    }
    return f;
}

// @gow1 00411128 @gow2 003ed7b0  parse_perl_extension(): (?#...), (?:...), (?=...), (?!...), (?<=...), (?<!...), (?>...),
// (?(cond)...) and (?imsx-imsx) / (?imsx:...)
bool parser_parse_perl_extension(RegexParser* p) {
    advance(p);
    if (at_end(p)) {
        fail_here(p, kErrorBadRepeat);
        return false;
    }
    // a comment: no states at all
    if (syntax_type(*pos(p)) == kSyntaxHash) {
        while (!at_end(p)) {
            const char c = *pos(p);
            advance(p);
            if (syntax_type(c) == kSyntaxCloseMark) break;
        }
        return true;
    }
    s32 markid = 0;
    s32 jump_offset = 0;
    auto* pb = static_cast<ReBrace*>(creator_append_state(p, kElemStartmark, sizeof(ReBrace)));
    const s32 last_paren_start = getoffset(p, pb);
    const s32 last_alt_point = p->alt_insert_point;
    data_align(p);
    p->alt_insert_point = s32(data_size(p));
    const s32 expected_alt_point = p->alt_insert_point;
    bool restore_flags = true;
    const u32 old_flags = flags(p);
    u8 old_case_change = p->has_case_change;
    p->has_case_change = 0;

    // an assertion / independent group: the jump over it, then its contents
    auto open_jump = [&](s32 id) {
        pb->index = markid = id;
        jump_offset = getoffset(p, creator_append_state(p, kElemJump, sizeof(ReJump)));
    };
    switch (syntax_type(*pos(p))) {
    case kSyntaxColon:
        // non-capturing
        pb->index = markid = 0;
        advance(p);
        break;
    case kSyntaxEqual:
        advance(p);
        open_jump(-1);
        data_align(p);
        p->alt_insert_point = s32(data_size(p));
        break;
    case kSyntaxNot:
        advance(p);
        open_jump(-2);
        data_align(p);
        p->alt_insert_point = s32(data_size(p));
        break;
    case kEscapeLeftWord: {
        // a look-behind
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorBadRepeat);
            return false;
        }
        const u8 t = syntax_type(*pos(p));
        s32 id;
        if (t == kSyntaxNot) id = -2;
        else if (t == kSyntaxEqual) id = -1;
        else {
            fail_here(p, kErrorBadRepeat);
            return false;
        }
        advance(p);
        open_jump(id);
        creator_append_state(p, kElemBackstep, sizeof(ReBrace));
        data_align(p);
        p->alt_insert_point = s32(data_size(p));
        break;
    }
    case kEscapeRightWord:
        // an independent sub-expression
        advance(p);
        open_jump(-3);
        data_align(p);
        p->alt_insert_point = s32(data_size(p));
        break;
    case kSyntaxOpenMark: {
        // a conditional
        pb->index = markid = -4;
        advance(p);
        if (at_end(p)) {
            fail_here(p, kErrorBadRepeat);
            return false;
        }
        const char* cur = pos(p);
        const s32 v = toi(cur, p->end.get(), 10);
        p->position = cur;
        if (v > 0) {
            static_cast<ReBrace*>(creator_append_state(p, kElemAssertBackref, sizeof(ReBrace)))->index = v;
            if (syntax_type(*pos(p)) != kSyntaxCloseMark) {
                fail_here(p, kErrorBadRepeat);
                return false;
            }
            advance(p);
            if (at_end(p)) {
                fail_here(p, kErrorBadRepeat);
                return false;
            }
        } else {
            // must be a look-ahead or look-behind
            if (syntax_type(*pos(p)) != kSyntaxQuestion) {
                fail_here(p, kErrorBadRepeat);
                return false;
            }
            advance(p);
            if (at_end(p)) {
                fail_here(p, kErrorBadRepeat);
                return false;
            }
            const bool behind = syntax_type(*pos(p)) == kEscapeLeftWord;
            if (behind) {
                advance(p);
                if (at_end(p)) {
                    fail_here(p, kErrorBadRepeat);
                    return false;
                }
            }
            const u8 t = syntax_type(*pos(p));
            if (t != kSyntaxEqual && t != kSyntaxNot) {
                fail_here(p, kErrorBadRepeat);
                return false;
            }
            advance(p, behind ? -3 : -2);   // back to the '(' of the assertion
        }
        break;
    }
    case kSyntaxCloseMark:
        fail_here(p, kErrorBadRepeat);
        return false;
    default: {
        // (?imsx) or (?imsx:...)
        const u32 opts = parser_parse_options(p);
        if (at_end(p)) return false;
        p->has_case_change = (opts & kRegexIcase) != (flags(p) & kRegexIcase);
        pb->index = markid = 0;
        if (syntax_type(*pos(p)) == kSyntaxCloseMark) {
            // new flags for the rest of the enclosing group
            set_flags(p, opts);
            restore_flags = false;
            old_case_change |= p->has_case_change;
        } else if (syntax_type(*pos(p)) == kSyntaxColon) {
            set_flags(p, opts);
            advance(p);
        } else {
            fail_here(p, kErrorBadRepeat);
            return false;
        }
        if (p->has_case_change) append_toggle_case(p, (opts & kRegexIcase) != 0);
        break;
    }
    }

    parse_all(p);
    if (!parser_unwind_alts(p, last_paren_start)) return false;
    if (at_end(p)) {
        parser_fail(p, kErrorParen, s32(p->end.get() - p->base.get()));
        return false;
    }
    advance(p);   // the ')'
    if (restore_flags) {
        if (p->has_case_change) append_toggle_case(p, (old_flags & kRegexIcase) != 0);
        set_flags(p, old_flags);
    }
    if (jump_offset) {
        data_align(p);
        auto* jmp = getaddress<ReJump>(p, jump_offset);
        alt_offset(jmp) = s32(data_size(p)) - getoffset(p, jmp);
        if (p->last_state.get() == jmp) {
            // an empty assertion
            fail_here(p, kErrorEmpty);
            return false;
        }
    }
    if (markid == -4) {
        // a conditional needs its alternative: add an empty one
        ReSyntaxBase* b = getaddress(p, expected_alt_point);
        if (u32(b->type) != kElemAlt) {
            auto* alt = static_cast<ReAlt*>(creator_insert_state(p, expected_alt_point, kElemAlt, sizeof(ReAlt)));
            alt_offset(alt) = s32(data_size(p)) - getoffset(p, alt);
        } else if (u32(reinterpret_cast<ReSyntaxBase*>(reinterpret_cast<u8*>(b) +
                                                       s32(alt_offset(static_cast<ReAlt*>(b))))->type) == kElemAlt) {
            // more than two branches
            fail_here(p, kErrorBadPattern);
            return false;
        }
    }
    pb = static_cast<ReBrace*>(creator_append_state(p, kElemEndmark, sizeof(ReBrace)));
    pb->index = markid;
    p->paren_start = last_paren_start;
    p->alt_insert_point = last_alt_point;
    p->has_case_change = old_case_change;
    return true;
}

// @gow1 00416c38 @gow2 003f32c0  add_emacs_code(negate): \sX / \SX, an emacs syntax class
bool parser_add_emacs_code(RegexParser* p, bool negate) {
    advance(p);
    if (at_end(p)) {
        fail_here(p, kErrorEscape);
        return false;
    }
    BasicCharSet set;
    char_set_construct(&set);
    if (negate) set.negate = 1;
    auto singles = [&set](const char* chars) {
        for (; *chars; ++chars) {
            const Digraph d = {*chars, 0};
            char_set_add_single(&set, &d);
        }
    };
    bool ok = true;
    switch (*pos(p)) {
    case 's':
    case ' ': char_set_add_class(&set, p->mask_space); break;
    case 'w': char_set_add_class(&set, p->word_mask); break;
    case '_': singles("$&*+-_<>"); break;
    case '.': {
        static const char k_punct[] = "punct";
        char_set_add_class(&set, regex_lookup_classname(k_punct, k_punct + 5));
        break;
    }
    case '(': singles("([{"); break;
    case ')': singles(")]}"); break;
    case '"': singles("\"'`"); break;
    case '\'': singles("',#"); break;
    case '<': singles(";"); break;
    case '>': singles("\n\f"); break;
    default: ok = false; break;
    }
    if (ok && !creator_append_set(p, &set)) ok = false;
    char_set_destruct(&set);
    if (!ok) {
        fail_here(p, kErrorCtype);
        return false;
    }
    advance(p);
    return true;
}

}  // namespace gowc::assets
