// SuperMedo God of War Collection PC - decompiled GOW1: boost::regex 1.33's non-recursive perl_matcher over
// `const char*` (0x40a100-0x419538, 0x42c300-0x42daf8 in the PS3 code): the state handlers its dispatch
// table calls (match_* by syntax element, unwind_* by saved-state id), the backtracking stack in 4 KB blocks,
// match_imp (regex_match), construct_init, maybe_assign and re_is_set_member.
//
// This build has no C++ exceptions: an "exception" is constructed, handed to boost::throw_exception (which
// returns) and destroyed, and the code carries on after it - exactly as the PS3 code does (e.g. a full
// backtracking stack still writes its record below the block).
#include "gow1/assets/regex_engine.h"

#include <cstring>

#include "gow1/assets/c_ctype.h"
#include "gow1/mem/heap.h"
#include "gow1/render/dinkum_vector.h"
#include "sdk/ps3std/exception.h"

namespace gowc::assets {
namespace {

using Pm = PerlMatcher;

// traits_inst.translate(c, icase): the "C" locale tolower when matching without case
inline u8 translate(u8 c, bool icase) { return icase ? c_tolower(c) : c; }
inline bool is_newline(u8 c) { return c == '\n' || c == '\r' || c == '\f'; }
// can_start(c, map, mask)
inline bool can_start(u8 c, const u8* map, u8 mask) { return (map[c] & mask) != 0; }

inline const RegexData& re_data(const Pm* m) { return *m->re->impl.get(); }
inline void next_state(Pm* m) { m->pstate = m->pstate->next.get(); }
inline void bump_state_count(Pm* m) { m->state_count = u64(m->state_count) + 1; }

// match_results::size(): the number of sub-expressions including $0
inline u32 subs_count(const MatchResults* r) { return r->subs.size(); }
inline SubMatch* subs_at(const MatchResults* r, u32 i) { return r->subs.first.get() + i; }

// match_results::operator[](sub): m_subs[sub + 2], else m_null
const SubMatch* results_at(const MatchResults* r, s32 sub) {
    sub += 2;
    if (sub < s32(subs_count(r)) && sub >= 0) return subs_at(r, u32(sub));
    return &r->null;
}

// match_results::set_first(i): the prefix ends at i, $0 starts there, every other sub-expression is reset to
// the end of the suffix
void results_set_first(MatchResults* r, const u8* i) {
    SubMatch* s = r->subs.first.get();
    s[1].second = i;
    s[1].matched = s[1].first.get() != i;
    s[2].first = i;
    for (u32 n = 3; n < subs_count(r); ++n) {
        s[n].first = s[0].second;
        s[n].second = s[0].second;
        s[n].matched = 0;
    }
}
// set_first(i, pos)
void results_set_first(MatchResults* r, const u8* i, u32 pos) {
    if (pos)
        subs_at(r, pos + 2)->first = i;
    else
        results_set_first(r, i);
}
// set_second(i, pos, m): when $0 ends, the suffix starts there and m_null is reset
void results_set_second(MatchResults* r, const u8* i, u32 pos = 0, bool m = true) {
    pos += 2;
    SubMatch* s = r->subs.first.get();
    s[pos].second = i;
    s[pos].matched = m;
    if (pos == 2) {
        s[0].first = i;
        s[0].matched = s[0].first.get() != s[0].second.get();
        r->null.first = i;
        r->null.second = i;
        r->null.matched = 0;
    }
}

[[noreturn]] void subs_xlen() { ps3std::throw_length_error("vector<T> too long"); }

// @gow1 0042b920 @gow2 003fa930  match_results::set_size(n, i, j): n + 2 entries, all (j, j) unmatched, the prefix starting
// at i (match_imp has it inlined; the search path calls the out-of-line copy)
void results_set_size(MatchResults* r, u32 n, const u8* i, const u8* j) {
    SubMatch v{};
    v.first = j;
    v.second = j;
    v.matched = 0;
    const u32 len = subs_count(r);
    if (len > n + 2) {
        SubMatch* cut = r->subs.first.get() + n + 2;
        if (cut != r->subs.last.get()) r->subs.last = cut;   // erase(begin() + n + 2, end())
        render::dinkum::fill(r->subs.first.get(), r->subs.last.get(), v);
    } else {
        render::dinkum::fill(r->subs.first.get(), r->subs.last.get(), v);
        if (n + 2 != len) render::dinkum::insert_n(&r->subs, r->subs.last.get(), n + 2 - len, v, subs_xlen);
    }
    subs_at(r, 1)->first = i;
}

// match_results::operator=
void results_assign(MatchResults* d, const MatchResults* s) {
    render::dinkum::assign(&d->subs, &s->subs, subs_xlen);
    d->base = s->base;
}

// ------------------------------------------------------------------------------------------- the stack

// extend_stack(): a new 4 KB block whose first record (at its top) links back to the old one
// @gow1 00412bb0 @gow2 003ef238
void extend_stack(Pm* m) {
    if (u32(m->used_block_count) != 0) {
        m->used_block_count = u32(m->used_block_count) - 1;
        u8* stack_base = static_cast<u8*>(get_mem_block());
        auto* block = reinterpret_cast<SavedExtraBlock*>(stack_base + 0x1000) - 1;
        block->id = kSavedExtraBlock;
        block->base = m->stack_base;
        block->end = m->backup_state;
        m->stack_base = stack_base;
        m->backup_state = block;
    } else {
        regex_raise_error(m->traits_inst.get(), 15);   // error_size
    }
}

// room for one T below m_backup_state (a new block when it doesn't fit)
template <class T>
T* push_slot(Pm* m) {
    u8* p = reinterpret_cast<u8*>(m->backup_state.get()) - sizeof(T);
    if (p < m->stack_base.get()) {
        extend_stack(m);
        p = reinterpret_cast<u8*>(m->backup_state.get()) - sizeof(T);
    }
    return reinterpret_cast<T*>(p);
}

void push_recursion_stopper(Pm* m) {
    auto* pmp = push_slot<SavedState>(m);
    pmp->id = kSavedRecursionStopper;
    m->backup_state = pmp;
}
void push_matched_paren(Pm* m, s32 index, const SubMatch* sub) {
    auto* pmp = push_slot<SavedMatchedParen>(m);
    pmp->id = kSavedParen;
    pmp->index = index;
    pmp->sub.first = sub->first;
    pmp->sub.second = sub->second;
    pmp->sub.matched = sub->matched;
    m->backup_state = pmp;
}
void push_assertion(Pm* m, const ReSyntaxBase* ps, bool positive) {
    auto* pmp = push_slot<SavedAssertion>(m);
    pmp->id = kSavedAssertion;
    pmp->pstate = ps;
    pmp->position = m->position;
    pmp->positive = positive;
    m->backup_state = pmp;
}
void push_position(Pm* m, const ReSyntaxBase* ps, u32 id) {   // push_alt / push_non_greedy_repeat
    auto* pmp = push_slot<SavedPosition>(m);
    pmp->id = id;
    pmp->pstate = ps;
    pmp->position = m->position;
    m->backup_state = pmp;
}
void push_single_repeat(Pm* m, u32 count, const ReRepeat* rep, const u8* position, u32 id) {
    auto* pmp = push_slot<SavedSingleRepeat>(m);
    pmp->id = id;
    pmp->count = count;
    pmp->rep = rep;
    pmp->last_position = position;
    m->backup_state = pmp;
}
// push_repeater_count(id, &next_count): a new counter for repeat `id`, carrying over the count and start of
// an outer counter for the same repeat (if any)
void push_repeater_count(Pm* m, s32 id, bep<RepeaterCount>* s) {
    auto* pmp = push_slot<SavedRepeater>(m);
    pmp->id = kSavedRepeaterCount;
    RepeaterCount* c = &pmp->count;
    c->start_pos = m->position;
    c->id = id;
    c->stack = s;
    c->next = *s;
    *s = c;
    if (s32(c->next->id) < id) {
        c->count = 0;
    } else {
        RepeaterCount* p = c->next.get();
        while (s32(p->id) != id) p = p->next.get();
        c->count = p->count;
        c->start_pos = p->start_pos;
    }
    m->backup_state = pmp;
}

// repeater_count::check_null_repeat(pos, max): an empty iteration ends the repeat (count = max)
void check_null_repeat(RepeaterCount* c, const u8* pos, u32 max) {
    const bool result = u32(c->count) == 0 ? false : pos == c->start_pos.get();
    if (result)
        c->count = max;
    else
        c->start_pos = pos;
}

// greedy = rep->greedy && (!(flags & match_any) || m_independent)
inline bool repeat_is_greedy(const Pm* m, const ReRepeat* rep) {
    return rep->greedy && (!(u32(m->match_flags) & kMatchAny) || m->independent);
}

// the partial-match note every failing repeat unwinder / the state loop makes
inline void note_partial(Pm* m) {
    if ((u32(m->match_flags) & kMatchPartial) && m->position.get() == m->last.get() &&
        m->position.get() != m->search_base.get())
        m->has_partial_match = 1;
}

inline SavedState* backup(Pm* m) { return m->backup_state.get(); }
template <class T>
inline void pop(Pm* m) {
    m->backup_state = reinterpret_cast<SavedState*>(reinterpret_cast<u8*>(m->backup_state.get()) + sizeof(T));
}

bool match_all_states(Pm* m);

// ------------------------------------------------------------------------------------------- match_* states

// @gow1 0040a100 @gow2 003e6690  match_wild: any character but a newline the dot may not match (and NUL with
// match_not_dot_null)
bool match_wild(Pm* m) {
    const u8* p = m->position.get();
    if (p == m->last.get()) return false;
    const u8 c = *p;
    if (is_newline(c) && (m->match_any_mask & static_cast<const ReDot*>(m->pstate.get())->mask) == 0) return false;
    if (c == 0 && (u32(m->match_flags) & kMatchNotDotNull)) return false;
    m->position = p + 1;
    next_state(m);
    return true;
}

// @gow1 0040a198 @gow2 003e6728  match_jump
bool match_jump(Pm* m) {
    m->pstate = static_cast<const ReJump*>(m->pstate.get())->alt.get();
    return true;
}

// @gow1 0040a1b0 @gow2 003e6740  match_restart_continue: only where the search started
bool match_restart_continue(Pm* m) {
    if (m->position.get() != m->search_base.get()) return false;
    next_state(m);
    return true;
}

// @gow1 0040a1e4 @gow2 003e6774  match_toggle_case: (?i) / (?-i)
bool match_toggle_case(Pm* m) {
    m->icase = static_cast<const ReToggleCase*>(m->pstate.get())->icase;
    next_state(m);
    return true;
}

// @gow1 0040a208 @gow2 003e6798  match_literal
bool match_literal(Pm* m) {
    const auto* lit = static_cast<const ReLiteral*>(m->pstate.get());
    const u32 len = lit->length;
    const u8* what = lit->chars();
    for (u32 i = 0; i < len; ++i) {
        const u8* p = m->position.get();
        if (p == m->last.get() || translate(*p, m->icase) != what[i]) return false;
        m->position = p + 1;
    }
    next_state(m);
    return true;
}

// @gow1 0040a528 @gow2 003e6adc  match_buffer_end
bool match_buffer_end(Pm* m) {
    if (m->position.get() != m->last.get() || (u32(m->match_flags) & kMatchNotEob)) return false;
    next_state(m);
    return true;
}

// @gow1 0040a56c @gow2 003e6b20  match_buffer_start
bool match_buffer_start(Pm* m) {
    if (m->position.get() != m->backstop.get() || (u32(m->match_flags) & kMatchNotBob)) return false;
    next_state(m);
    return true;
}

inline bool is_word(const Pm* m, u8 c) { return regex_ctype_test(c, m->word_mask) != 0; }

// @gow1 0040a5b0 @gow2 003e6b64  match_word_end: a word character before, none (or the end) after
bool match_word_end(Pm* m) {
    const u32 f = m->match_flags;
    const u8* p = m->position.get();
    if (p == m->backstop.get() && !(f & kMatchPrevAvail)) return false;   // start of buffer can't be an end
    if (!is_word(m, p[-1])) return false;
    if (p == m->last.get()) {
        if (f & kMatchNotEow) return false;
    } else if (is_word(m, *m->position.get())) {
        return false;
    }
    next_state(m);
    return true;
}

// @gow1 0040a6b0 @gow2 003e6c60  match_word_start: a word character after, none (or the start) before
bool match_word_start(Pm* m) {
    const u8* p = m->position.get();
    if (p == m->last.get()) return false;
    if (!is_word(m, *p)) return false;
    const u32 f = m->match_flags;
    if (m->position.get() == m->backstop.get() && !(f & kMatchPrevAvail)) {
        if (f & kMatchNotBow) return false;
    } else if (is_word(m, m->position.get()[-1])) {
        return false;
    }
    next_state(m);
    return true;
}

// @gow1 0040a798 @gow2 003e6d48  match_within_word: word characters on both sides
bool match_within_word(Pm* m) {
    const u8* p = m->position.get();
    if (p == m->last.get()) return false;
    if (!is_word(m, *p)) return false;
    const u8* prev = m->position.get() - 1;
    if (m->position.get() == m->backstop.get() && !(u32(m->match_flags) & kMatchPrevAvail)) return false;
    m->position = prev;
    const bool b = is_word(m, *prev);
    m->position = m->position.get() + 1;
    if (!b) return false;
    next_state(m);
    return true;
}

// @gow1 0040a880 @gow2 003e6e30  match_word_boundary: a word character on exactly one side
bool match_word_boundary(Pm* m) {
    bool b;
    const u8* p = m->position.get();
    if (p != m->last.get()) {
        b = is_word(m, *p);
        p = m->position.get();
    } else {
        b = (u32(m->match_flags) & kMatchNotEow) != 0;
    }
    if (p == m->backstop.get() && !(u32(m->match_flags) & kMatchPrevAvail)) {
        if (u32(m->match_flags) & kMatchNotBow) b = !b;
    } else {
        m->position = p - 1;
        b = b != is_word(m, p[-1]);
        m->position = m->position.get() + 1;
    }
    if (b) next_state(m);
    return b;
}

// @gow1 0040ac30 @gow2 003e71e0  match_backstep: back over a fixed-width lookbehind
bool match_backstep(Pm* m) {
    const s32 maxlen = static_cast<const ReBrace*>(m->pstate.get())->index;
    if (s32(m->position.addr - m->backstop.addr) < maxlen) return false;
    m->position = m->position.get() - maxlen;
    next_state(m);
    return true;
}

// @gow1 0040b0b8 @gow2 003e7668  match_set
bool match_set(Pm* m) {
    const u8* p = m->position.get();
    if (p == m->last.get()) return false;
    if (!static_cast<const ReSet*>(m->pstate.get())->map[translate(*p, m->icase)]) return false;
    m->position = p + 1;
    next_state(m);
    return true;
}

// @gow1 0040b150 @gow2 003e7700  match_soft_buffer_end: only newlines left (\Z)
bool match_soft_buffer_end(Pm* m) {
    if (u32(m->match_flags) & kMatchNotEob) return false;
    for (const u8* p = m->position.get(); p != m->last.get(); ++p)
        if (!is_newline(translate(*p, m->icase))) return false;
    next_state(m);
    return true;
}

// @gow1 0040b250 @gow2 003e7800  match_end_line ($): the end, or before a line separator (not inside \r\n)
bool match_end_line(Pm* m) {
    const u32 f = m->match_flags;
    const u8* p = m->position.get();
    if (p == m->last.get()) {
        if (f & kMatchNotEol) return false;
    } else {
        if (f & kMatchSingleLine) return false;
        const u8 c = *p;
        if (!is_newline(c)) return false;
        if (!(p == m->backstop.get() && !(f & kMatchPrevAvail)) && p[-1] == '\r' && c == '\n') return false;
    }
    next_state(m);
    return true;
}

// @gow1 0040b310 @gow2 003e78c0  match_start_line (^): the start, or after a line separator (not inside \r\n)
bool match_start_line(Pm* m) {
    const u32 f = m->match_flags;
    const u8* p = m->position.get();
    if (p == m->backstop.get()) {
        if (!(f & kMatchPrevAvail)) {
            if (f & kMatchNotBol) return false;
            next_state(m);
            return true;
        }
        // (at the backstop with match_prev_avail, single-line mode is not checked)
    } else if (f & kMatchSingleLine) {
        return false;
    }
    const u8 c = p[-1];
    bool ok;
    if (p == m->last.get())
        ok = c == '\n' || c == '\r' || c == '\f';
    else if (c == '\n')
        ok = true;
    else if (c == '\r')
        ok = *p != '\n';
    else
        ok = c == '\f';
    if (!ok) return false;
    next_state(m);
    return true;
}

// @gow1 0040b3e0 @gow2 003e79b0  match_combining: a char is never a combining character, so this takes one character
bool match_combining(Pm* m) {
    const u8* p = m->position.get();
    if (p == m->last.get()) return false;
    m->position = p + 1;
    next_state(m);
    return true;
}

// @gow1 0040bca0 @gow2 003e832c  match_assert_backref: (?(n)...) - whether sub-expression n matched
bool match_assert_backref(Pm* m) {
    const ReBrace* b = static_cast<const ReBrace*>(m->pstate.get());
    const SubMatch* s = results_at(m->presult.get(), b->index);
    m->pstate = b->next;
    return s->matched != 0;
}

// @gow1 0040bd38 @gow2 003e83c0  match_backref: the text sub-expression n matched, again
bool match_backref(Pm* m) {
    const MatchResults* r = m->presult.get();
    const s32 index = static_cast<const ReBrace*>(m->pstate.get())->index;
    const u8* i = results_at(r, index)->first.get();
    const u8* j = results_at(r, index)->second.get();
    while (i != j) {
        const u8* p = m->position.get();
        if (p == m->last.get() || translate(*p, m->icase) != translate(*i, m->icase)) return false;
        ++i;
        m->position = p + 1;
    }
    next_state(m);
    return true;
}

// @gow1 0040bf00 @gow2 003e8588  match_match: the end of the expression; records $0 (posix: keeps the better match)
bool match_match(Pm* m) {
    const u32 f = m->match_flags;
    const u8* p = m->position.get();
    if ((f & kMatchNotNull) && p == results_at(m->presult.get(), 0)->first.get()) return false;
    if ((f & kMatchAll) && p != m->last.get()) return false;
    if ((f & kMatchNotInitialNull) && p == m->search_base.get()) return false;
    results_set_second(m->presult.get(), p);
    m->pstate = nullptr;
    m->has_found_match = 1;
    if ((f & kMatchPosix) == kMatchPosix) {
        match_results_maybe_assign(m->result.get(), m->presult.get());
        return (u32(m->match_flags) & kMatchAny) != 0;
    }
    return true;
}

// @gow1 0040c220 @gow2 003e88a8  match_endmark: a sub-expression ends (or an assertion / independent part does)
bool match_endmark(Pm* m) {
    const s32 index = static_cast<const ReBrace*>(m->pstate.get())->index;
    if (index > 0) {
        if (!(u32(m->match_flags) & kMatchNosubs))
            results_set_second(m->presult.get(), m->position.get(), u32(index));
    } else if (index < 0 && index != -4) {
        // matched an assertion / independent sub-expression: back to the caller of match_all_states
        m->pstate = nullptr;
        return true;
    }
    next_state(m);
    return true;
}

// @gow1 0040de30 @gow2 003ea4b8  match_long_set
bool match_long_set(Pm* m) {
    const u8* p = m->position.get();
    if (p == m->last.get()) return false;
    const u8* t = re_is_set_member(p, m->last.get(), static_cast<const ReSetLong*>(m->pstate.get()), &re_data(m),
                                   m->icase);
    if (t == m->position.get()) return false;
    m->position = t;
    next_state(m);
    return true;
}

// @gow1 00412c40 @gow2 003ef2c8  match_char_repeat: a single literal character repeated
bool match_char_repeat(Pm* m) {
    const auto* rep = static_cast<const ReRepeat*>(m->pstate.get());
    const u8 what = static_cast<const ReLiteral*>(rep->next.get())->chars()[0];
    const bool greedy = repeat_is_greedy(m, rep);
    const u32 desired = greedy ? u32(rep->max) : u32(rep->min);
    const u8* origin = m->position.get();
    const u32 avail = u32(m->last.get() - origin);
    const u8* end = origin + (avail <= desired ? avail : desired);
    while (m->position.get() != end && translate(*m->position.get(), m->icase) == what)
        m->position = m->position.get() + 1;
    const u32 count = u32(m->position.get() - origin);
    if (count < u32(rep->min)) return false;
    if (greedy) {
        if (rep->leading && count < u32(rep->max)) m->restart = m->position;
        if (count != u32(rep->min)) push_single_repeat(m, count, rep, m->position.get(), kSavedGreedySingleRepeat);
        m->pstate = rep->alt;
        return true;
    }
    if (count < u32(rep->max)) push_single_repeat(m, count, rep, m->position.get(), kSavedRepChar);
    m->pstate = rep->alt;
    if (m->position.get() == m->last.get()) return (u32(rep->can_be_null) & kMaskSkip) != 0;
    return can_start(*m->position.get(), rep->map, kMaskSkip);
}

// @gow1 00412f48 @gow2 003ef5d0  match_long_set_repeat
bool match_long_set_repeat(Pm* m) {
    const auto* rep = static_cast<const ReRepeat*>(m->pstate.get());
    const auto* set = static_cast<const ReSetLong*>(rep->next.get());
    const bool greedy = repeat_is_greedy(m, rep);
    const u32 desired = greedy ? u32(rep->max) : u32(rep->min);
    const u8* origin = m->position.get();
    const u32 avail = u32(m->last.get() - origin);
    const u8* end = origin + (avail <= desired ? avail : desired);
    while (m->position.get() != end &&
           m->position.get() != re_is_set_member(m->position.get(), m->last.get(), set, &re_data(m), m->icase))
        m->position = m->position.get() + 1;
    const u32 count = u32(m->position.get() - origin);
    if (count < u32(rep->min)) return false;
    if (greedy) {
        if (rep->leading && count < u32(rep->max)) m->restart = m->position;
        if (count != u32(rep->min)) push_single_repeat(m, count, rep, m->position.get(), kSavedGreedySingleRepeat);
        m->pstate = rep->alt;
        return true;
    }
    if (count < u32(rep->max)) push_single_repeat(m, count, rep, m->position.get(), kSavedRepLongSet);
    m->pstate = rep->alt;
    if (m->position.get() == m->last.get()) return (u32(rep->can_be_null) & kMaskSkip) != 0;
    return can_start(*m->position.get(), rep->map, kMaskSkip);
}

// @gow1 00413228 @gow2 003ef8b0  match_dot_repeat_slow: '.' repeated, one match_wild at a time
bool match_dot_repeat_slow(Pm* m) {
    u32 count = 0;
    const auto* rep = static_cast<const ReRepeat*>(m->pstate.get());
    const ReSyntaxBase* psingle = rep->next.get();
    while (count < u32(rep->min)) {
        m->pstate = psingle;
        if (!match_wild(m)) return false;
        ++count;
    }
    if (repeat_is_greedy(m, rep)) {
        while (count < u32(rep->max)) {
            m->pstate = psingle;
            if (!match_wild(m)) break;
            ++count;
        }
        if (rep->leading && count < u32(rep->max)) m->restart = m->position;
        if (count != u32(rep->min)) push_single_repeat(m, count, rep, m->position.get(), kSavedGreedySingleRepeat);
        m->pstate = rep->alt;
        return true;
    }
    if (count < u32(rep->max)) push_single_repeat(m, count, rep, m->position.get(), kSavedRepSlowDot);
    m->pstate = rep->alt;
    if (m->position.get() == m->last.get()) return (u32(rep->can_be_null) & kMaskSkip) != 0;
    return can_start(*m->position.get(), rep->map, kMaskSkip);
}

// @gow1 00413600 @gow2 003efc88  match_dot_repeat_fast: '.' matching everything: jump straight over the characters
bool match_dot_repeat_fast(Pm* m) {
    if (u32(m->match_flags) & kMatchNotDotNull) return match_dot_repeat_slow(m);
    const auto* rep = static_cast<const ReRepeat*>(m->pstate.get());
    if ((static_cast<const ReDot*>(rep->next.get())->mask & m->match_any_mask) == 0) return match_dot_repeat_slow(m);
    const bool greedy = repeat_is_greedy(m, rep);
    const u32 desired = greedy ? u32(rep->max) : u32(rep->min);
    const u32 avail = u32(m->last.addr - m->position.addr);
    const u32 count = avail <= desired ? avail : desired;
    if (u32(rep->min) > count) {
        m->position = m->last;
        return false;
    }
    m->position = m->position.get() + count;
    if (greedy) {
        if (rep->leading && count < u32(rep->max)) m->restart = m->position;
        if (count != u32(rep->min)) push_single_repeat(m, count, rep, m->position.get(), kSavedGreedySingleRepeat);
        m->pstate = rep->alt;
        return true;
    }
    if (count < u32(rep->max)) push_single_repeat(m, count, rep, m->position.get(), kSavedRepFastDot);
    m->pstate = rep->alt;
    if (m->position.get() == m->last.get()) return (u32(rep->can_be_null) & kMaskSkip) != 0;
    return can_start(*m->position.get(), rep->map, kMaskSkip);
}

// @gow1 004138a0 @gow2 003eff28  match_alt: take the first branch (keeping the second for backtracking) or the second
bool match_alt(Pm* m) {
    const auto* jmp = static_cast<const ReAlt*>(m->pstate.get());
    bool take_first, take_second;
    if (m->position.get() == m->last.get()) {
        take_first = (u32(jmp->can_be_null) & kMaskTake) != 0;
        take_second = (u32(jmp->can_be_null) & kMaskSkip) != 0;
    } else {
        take_first = can_start(*m->position.get(), jmp->map, kMaskTake);
        take_second = can_start(*m->position.get(), jmp->map, kMaskSkip);
    }
    if (take_first) {
        if (take_second) push_position(m, jmp->alt.get(), kSavedAlt);
        next_state(m);
        return true;
    }
    if (take_second) {
        m->pstate = jmp->alt;
        return true;
    }
    return false;
}

// @gow1 00413d28 @gow2 003f03b0  match_startmark: a sub-expression starts, or a lookahead / independent part / condition
bool match_startmark(Pm* m) {
    const s32 index = static_cast<const ReBrace*>(m->pstate.get())->index;
    switch (index) {
    case 0:
        next_state(m);
        break;
    case -1:
    case -2: {
        // forward lookahead assert
        const ReSyntaxBase* next_pstate =
            static_cast<const ReJump*>(m->pstate->next.get())->alt->next.get();
        m->pstate = m->pstate->next->next;
        push_assertion(m, next_pstate, index == -1);
        break;
    }
    case -3: {
        // independent sub-expression, matched recursively
        const u8 old_independent = m->independent;
        m->independent = 1;
        const ReSyntaxBase* next_pstate =
            static_cast<const ReJump*>(m->pstate->next.get())->alt->next.get();
        m->pstate = m->pstate->next->next;
        const bool r = match_all_states(m);
        m->pstate = next_pstate;
        m->independent = old_independent;
        return r;
    }
    case -4: {
        // conditional expression
        const auto* alt = static_cast<const ReAlt*>(m->pstate->next.get());
        m->pstate = alt->next;
        if (u32(m->pstate->type) == kElemAssertBackref) {
            if (!match_assert_backref(m)) m->pstate = alt->alt;
            break;
        }
        // zero width assertion, matched recursively
        const bool negated = static_cast<const ReBrace*>(m->pstate.get())->index == -2;
        const u8* saved_position = m->position.get();
        const ReSyntaxBase* next_pstate =
            static_cast<const ReJump*>(m->pstate->next.get())->alt->next.get();
        m->pstate = m->pstate->next->next;
        bool r = match_all_states(m);
        m->position = saved_position;
        if (negated) r = !r;
        if (r)
            m->pstate = next_pstate;
        else
            m->pstate = alt->alt;
        break;
    }
    default:
        if (!(u32(m->match_flags) & kMatchNosubs)) {
            push_matched_paren(m, index, results_at(m->presult.get(), index));
            results_set_first(m->presult.get(), m->position.get(), u32(index));
        }
        next_state(m);
        break;
    }
    return true;
}

// @gow1 00414240 @gow2 003f08c8  match_rep: a general repeat (counted per repeat id)
bool match_rep(Pm* m) {
    const auto* rep = static_cast<const ReRepeat*>(m->pstate.get());
    bool take_first, take_second;
    if (m->position.get() == m->last.get()) {
        take_first = (u32(rep->can_be_null) & kMaskTake) != 0;
        take_second = (u32(rep->can_be_null) & kMaskSkip) != 0;
    } else {
        take_first = can_start(*m->position.get(), rep->map, kMaskTake);
        take_second = can_start(*m->position.get(), rep->map, kMaskSkip);
    }
    // (this boost version sets up a new counter whenever the repeat can be taken)
    if (take_first || s32(m->next_count->id) != s32(rep->id)) push_repeater_count(m, rep->id, &m->next_count);
    RepeaterCount* nc = m->next_count.get();
    check_null_repeat(nc, m->position.get(), rep->max);
    if (u32(nc->count) < u32(rep->min)) {
        // the repeat must be taken
        if (take_first) {
            nc->count = u32(nc->count) + 1;
            next_state(m);
            return true;
        }
        return false;
    }
    if (repeat_is_greedy(m, rep)) {
        if (u32(nc->count) < u32(rep->max) && take_first) {
            if (take_second) {
                push_position(m, rep->alt.get(), kSavedAlt);
                nc = m->next_count.get();
            }
            nc->count = u32(nc->count) + 1;
            next_state(m);
            return true;
        }
        if (take_second) {
            m->pstate = rep->alt;
            return true;
        }
        return false;
    }
    if (take_second) {
        if (u32(nc->count) < u32(rep->max) && take_first) push_position(m, rep->next.get(), kSavedNonGreedyRepeat);
        m->pstate = rep->alt;
        return true;
    }
    if (u32(nc->count) < u32(rep->max) && take_first) {
        nc->count = u32(nc->count) + 1;
        next_state(m);
        return true;
    }
    return false;
}

// @gow1 00419538 @gow2 003f5bc0  match_set_repeat: a short (256-entry map) set repeated
bool match_set_repeat(Pm* m) {
    const auto* rep = static_cast<const ReRepeat*>(m->pstate.get());
    const u8* map = static_cast<const ReSet*>(rep->next.get())->map;
    const bool greedy = repeat_is_greedy(m, rep);
    const u32 desired = greedy ? u32(rep->max) : u32(rep->min);
    const u8* origin = m->position.get();
    const u32 avail = u32(m->last.get() - origin);
    const u8* end = origin + (avail <= desired ? avail : desired);
    while (m->position.get() != end && map[translate(*m->position.get(), m->icase)])
        m->position = m->position.get() + 1;
    const u32 count = u32(m->position.get() - origin);
    if (count < u32(rep->min)) return false;
    if (greedy) {
        if (rep->leading && count < u32(rep->max)) m->restart = m->position;
        if (count != u32(rep->min)) push_single_repeat(m, count, rep, m->position.get(), kSavedGreedySingleRepeat);
        m->pstate = rep->alt;
        return true;
    }
    if (count < u32(rep->max)) push_single_repeat(m, count, rep, m->position.get(), kSavedRepShortSet);
    m->pstate = rep->alt;
    if (m->position.get() == m->last.get()) return (u32(rep->can_be_null) & kMaskSkip) != 0;
    return can_start(*m->position.get(), rep->map, kMaskSkip);
}

// ------------------------------------------------------------------------------------------- unwind_* records

// @gow1 0040a348 @gow2 003e68d8  unwind_end: the bottom of the stack
bool unwind_end(Pm* m, bool) {
    m->pstate = nullptr;
    return false;
}

// @gow1 0040a358 @gow2 003e68e8  unwind_recursion_stopper: the end of one match_all_states level
bool unwind_recursion_stopper(Pm* m, bool) {
    m->pstate = nullptr;
    pop<SavedState>(m);
    return false;
}

// @gow1 0040a378 @gow2 003e6908  unwind_assertion: a lookahead finished; continue after it if it gave what it wanted
bool unwind_assertion(Pm* m, bool r) {
    auto* pmp = static_cast<SavedAssertion*>(backup(m));
    m->pstate = pmp->pstate;
    m->position = pmp->position;
    const bool result = (r == (pmp->positive != 0));
    m->recursive_result = pmp->positive ? r : !r;
    pop<SavedAssertion>(m);
    return !result;   // stop the unwind when the assertion is satisfied
}

// @gow1 0040a3d4 @gow2 003e6964  unwind_alt: try the other branch
bool unwind_alt(Pm* m, bool r) {
    auto* pmp = static_cast<SavedPosition*>(backup(m));
    if (!r) {
        m->pstate = pmp->pstate;
        m->position = pmp->position;
    }
    pop<SavedPosition>(m);
    return r;
}

// @gow1 0040a408 @gow2 003e6998  unwind_repeater_counter: the previous counter becomes current again
bool unwind_repeater_counter(Pm* m, bool) {
    auto* pmp = static_cast<SavedRepeater*>(backup(m));
    pop<SavedRepeater>(m);
    *pmp->count.stack.get() = pmp->count.next;   // ~repeater_count
    return true;
}

// @gow1 0040a4e0 @gow2 003e6a94  unwind_extra_block: back to the previous 4 KB block, this one goes to the cache
bool unwind_extra_block(Pm* m, bool) {
    auto* pmp = static_cast<SavedExtraBlock*>(backup(m));
    void* condemned = m->stack_base.get();
    m->stack_base = pmp->base;
    m->backup_state = pmp->end;
    put_mem_block(condemned);
    return true;
}

// @gow1 0040a988 @gow2 003e6f38  unwind_fast_dot_repeat: take one more '.' of a non-greedy repeat
bool unwind_fast_dot_repeat(Pm* m, bool r) {
    auto* pmp = static_cast<SavedSingleRepeat*>(backup(m));
    if (r) {
        pop<SavedSingleRepeat>(m);
        return true;
    }
    const ReRepeat* rep = pmp->rep.get();
    u32 count = pmp->count;
    m->position = pmp->last_position;
    if (m->position.get() != m->last.get()) {
        // wind forward until we can skip out of the repeat
        do {
            m->position = m->position.get() + 1;
            ++count;
            bump_state_count(m);
        } while (count < u32(rep->max) && m->position.get() != m->last.get() &&
                 !can_start(*m->position.get(), rep->map, kMaskSkip));
    }
    if (m->position.get() == m->last.get()) {
        pop<SavedSingleRepeat>(m);
        note_partial(m);
        if ((u32(rep->can_be_null) & kMaskSkip) == 0) return true;
    } else if (count == u32(rep->max)) {
        pop<SavedSingleRepeat>(m);
        if (!can_start(*m->position.get(), rep->map, kMaskSkip)) return true;
    } else {
        pmp->count = count;
        pmp->last_position = m->position;
    }
    m->pstate = rep->alt;
    return false;
}

// @gow1 0040ab20 @gow2 003e70d0  unwind_greedy_single_repeat: give back one more character of a greedy single repeat
bool unwind_greedy_single_repeat(Pm* m, bool r) {
    auto* pmp = static_cast<SavedSingleRepeat*>(backup(m));
    if (r) {
        pop<SavedSingleRepeat>(m);
        return true;
    }
    const ReRepeat* rep = pmp->rep.get();
    u32 count = u32(pmp->count) - u32(rep->min);
    if ((u32(m->match_flags) & kMatchPartial) && m->position.get() == m->last.get()) m->has_partial_match = 1;
    m->position = pmp->last_position;
    do {
        m->position = m->position.get() - 1;
        --count;
        bump_state_count(m);
    } while (count && !can_start(*m->position.get(), rep->map, kMaskSkip));
    if (count == 0) {
        pop<SavedSingleRepeat>(m);
        if (!can_start(*m->position.get(), rep->map, kMaskSkip)) return true;
    } else {
        pmp->count = count + u32(rep->min);
        pmp->last_position = m->position;
    }
    m->pstate = rep->alt;
    return false;
}

// The three "one more element of a non-greedy repeat" unwinders share this shape: `step` matches one
// element at m->position (moving it on) or fails.
template <class Step>
bool unwind_single_repeat_forward(Pm* m, bool r, Step step) {
    auto* pmp = static_cast<SavedSingleRepeat*>(backup(m));
    if (r) {
        pop<SavedSingleRepeat>(m);
        return true;
    }
    const ReRepeat* rep = pmp->rep.get();
    u32 count = pmp->count;
    m->pstate = rep->next;
    m->position = pmp->last_position;
    if (m->position.get() != m->last.get()) {
        do {
            if (!step()) {
                // failed repeat match, discard this state and look for another
                pop<SavedSingleRepeat>(m);
                return true;
            }
            ++count;
            bump_state_count(m);
            m->pstate = rep->next;
        } while (count < u32(rep->max) && m->position.get() != m->last.get() &&
                 !can_start(*m->position.get(), rep->map, kMaskSkip));
    }
    if (m->position.get() == m->last.get()) {
        pop<SavedSingleRepeat>(m);
        note_partial(m);
        if ((u32(rep->can_be_null) & kMaskSkip) == 0) return true;
    } else if (count == u32(rep->max)) {
        pop<SavedSingleRepeat>(m);
        if (!can_start(*m->position.get(), rep->map, kMaskSkip)) return true;
    } else {
        pmp->count = count;
        pmp->last_position = m->position;
    }
    m->pstate = rep->alt;
    return false;
}

// @gow1 0040ac78 @gow2 003e7228  unwind_short_set_repeat
bool unwind_short_set_repeat(Pm* m, bool r) {
    const ReRepeat* rep = static_cast<SavedSingleRepeat*>(backup(m))->rep.get();
    const u8* map = static_cast<const ReSet*>(rep->next.get())->map;
    return unwind_single_repeat_forward(m, r, [&] {
        if (!map[translate(*m->position.get(), m->icase)]) return false;
        m->position = m->position.get() + 1;
        return true;
    });
}

// @gow1 0040ae68 @gow2 003e7418  unwind_char_repeat
bool unwind_char_repeat(Pm* m, bool r) {
    const ReRepeat* rep = static_cast<SavedSingleRepeat*>(backup(m))->rep.get();
    const u8 what = static_cast<const ReLiteral*>(rep->next.get())->chars()[0];
    return unwind_single_repeat_forward(m, r, [&] {
        if (translate(*m->position.get(), m->icase) != what) return false;
        m->position = m->position.get() + 1;
        return true;
    });
}

// @gow1 0040b678 @gow2 003e7c48  unwind_slow_dot_repeat
bool unwind_slow_dot_repeat(Pm* m, bool r) {
    return unwind_single_repeat_forward(m, r, [&] { return match_wild(m); });
}

// @gow1 0040dc08 @gow2 003ea290  unwind_long_set_repeat
bool unwind_long_set_repeat(Pm* m, bool r) {
    const ReRepeat* rep = static_cast<SavedSingleRepeat*>(backup(m))->rep.get();
    const auto* set = static_cast<const ReSetLong*>(rep->next.get());
    return unwind_single_repeat_forward(m, r, [&] {
        const u8* p = m->position.get();
        if (p == re_is_set_member(p, m->last.get(), set, &re_data(m), m->icase)) return false;
        m->position = p + 1;
        return true;
    });
}

// @gow1 0040b414 @gow2 003e79e4  unwind_non_greedy_repeat: take one more iteration of a non-greedy repeat
bool unwind_non_greedy_repeat(Pm* m, bool r) {
    auto* pmp = static_cast<SavedPosition*>(backup(m));
    if (!r) {
        m->position = pmp->position;
        m->pstate = pmp->pstate;
        m->next_count->count = u32(m->next_count->count) + 1;
    }
    pop<SavedPosition>(m);
    return r;
}

// @gow1 0040c070 @gow2 003e86f8  unwind_paren: a failed sub-expression gets its old extent back
bool unwind_paren(Pm* m, bool have_match) {
    auto* pmp = static_cast<SavedMatchedParen*>(backup(m));
    if (!have_match) {
        results_set_first(m->presult.get(), pmp->sub.first.get(), u32(pmp->index));
        results_set_second(m->presult.get(), pmp->sub.second.get(), u32(pmp->index), pmp->sub.matched != 0);
    }
    pop<SavedMatchedParen>(m);
    return true;
}

// ------------------------------------------------------------------------------------------- dispatch

using MatchProc = bool (*)(Pm*);
using UnwindProc = bool (*)(Pm*, bool);

// perl_matcher::match_all_states's s_match_vtable[29] (member-function pointers on the PS3)
// @gow1 004d9718 @gow2 00514418
const MatchProc k_match_vtable[29] = {
    match_startmark,       match_endmark,         match_literal,         match_start_line,
    match_end_line,        match_wild,            match_match,           match_word_boundary,
    match_within_word,     match_word_start,      match_word_end,        match_buffer_start,
    match_buffer_end,      match_backref,         match_long_set,        match_set,
    match_jump,            match_alt,             match_rep,             match_combining,
    match_soft_buffer_end, match_restart_continue, match_dot_repeat_fast, match_char_repeat,
    match_set_repeat,      match_long_set_repeat, match_backstep,        match_assert_backref,
    match_toggle_case,
};
// unwind's s_unwind_table[14], by saved-state id
// @gow1 004d9800 @gow2 00514518
const UnwindProc k_unwind_table[14] = {
    unwind_end,                  unwind_paren,           unwind_recursion_stopper, unwind_assertion,
    unwind_alt,                  unwind_repeater_counter, unwind_extra_block,       unwind_greedy_single_repeat,
    unwind_slow_dot_repeat,      unwind_fast_dot_repeat, unwind_char_repeat,       unwind_short_set_repeat,
    unwind_long_set_repeat,      unwind_non_greedy_repeat,
};

// unwind(have_match): pop records until one has something left to try; true while there is a state
bool unwind(Pm* m, bool have_match) {
    m->recursive_result = have_match;
    bool cont;
    do {
        cont = k_unwind_table[u32(backup(m)->id)](m, m->recursive_result != 0);
    } while (cont);
    return m->pstate.get() != nullptr;
}

// @gow1 00413a20 @gow2 003f00a8  match_all_states: run the states, backtracking on failure, until the expression matched
// (or nothing is left to try)
bool match_all_states(Pm* m) {
    push_recursion_stopper(m);
    do {
        while (m->pstate) {
            const MatchProc proc = k_match_vtable[u32(m->pstate->type)];
            bump_state_count(m);
            if (!proc(m)) {
                if (u64(m->state_count) > u64(m->max_state_count))
                    regex_raise_error(m->traits_inst.get(), 12);   // error_space
                note_partial(m);
                const bool successful_unwind = unwind(m, false);
                note_partial(m);
                if (!successful_unwind) return m->recursive_result != 0;
            }
        }
    } while (unwind(m, true));
    return m->recursive_result != 0;
}

void delete_match_results(MatchResults* r) {
    if (!r) return;
    match_results_destruct(r);
    mem::free_checked(r);
}

}  // namespace

// ------------------------------------------------------------------------------------------- public parts

void match_results_construct(MatchResults* m) {
    m->subs.construct();
    m->base = nullptr;
    m->null.first = nullptr;
    m->null.second = nullptr;
    m->null.matched = 0;
}

void match_results_destruct(MatchResults* m) {
    if (SubMatch* f = m->subs.first.get()) mem::free_checked(f);
    m->subs.construct();
}

// @gow1 00412ac8 @gow2 003ef150  raise_error(traits, code): runtime_error(the code's message) to raise_runtime_error (which
// returns in this build)
void regex_raise_error(const void*, s32 code) {
    alignas(StdError) u8 storage[sizeof(StdError)];
    auto* e = reinterpret_cast<StdError*>(storage);
    {
        ps3std::string message(get_default_error_string(code));
        std_error_construct(e, &g_runtime_error_vt, message);
    }
    raise_runtime_error(e);
    runtime_error_destruct(e);
}

// @gow1 0040d408 @gow2 003e9a90  re_is_set_member(next, last, set, e, icase): the end of the set member starting at next
// (multi-character collating elements can be longer than one character), or next when it is not one
const u8* re_is_set_member(const u8* next, const u8* last, const ReSetLong* set, const RegexData* e, bool icase) {
    const u8* p = set->data();
    if (next == last) return next;

    // try and match a single character, could be a multi-character collating element
    for (u32 i = 0; i < u32(set->csingles); ++i) {
        const u8* ptr = next;
        if (*p == 0) {
            // treat a null string as a special case
            if (translate(*ptr, icase) != *p) {
                while (*p == 0) ++p;
                continue;
            }
            return set->isnot ? next : next + 1;
        }
        while (*p && ptr != last) {
            if (translate(*ptr, icase) != *p) break;
            ++p;
            ++ptr;
        }
        if (*p == 0) return set->isnot ? next : (ptr == next) ? next + 1 : ptr;
        while (*p) ++p;   // re_skip_past_null
        ++p;
    }

    const u8 col = translate(*next, icase);

    if (u32(set->cranges) || u32(set->cequivalents)) {
        ps3std::string s1;
        // STR_COMP(s1, p): std::string::compare(const char*)
        auto str_comp = [&](const u8* q) -> s32 {
            const u32 n0 = s1.size();
            const u32 count = u32(std::strlen(reinterpret_cast<const char*>(q)));
            const s32 r = ps3std::char_traits<char>::compare(s1.c_str(), reinterpret_cast<const char*>(q),
                                                             n0 < count ? n0 : count);
            if (r != 0) return r;
            return n0 < count ? -1 : n0 == count ? 0 : 1;
        };
        if (u32(set->cranges)) {
            // a range: only a single character can match
            if ((u32(e->flags) & kRegexCollate) == 0) {
                s1.assign(1, char(col));
            } else {
                char a[2] = {char(col), 0};
                ps3std::string t;
                t.~basic_string();
                regex_transform(&t, a, a + 1);
                s1.assign(t, 0, ps3std::string::npos);
            }
            for (u32 i = 0; i < u32(set->cranges); ++i) {
                if (str_comp(p) >= 0) {
                    do { ++p; } while (*p);
                    ++p;
                    if (str_comp(p) <= 0) return set->isnot ? next : next + 1;
                } else {
                    do { ++p; } while (*p);   // skip the first string
                    ++p;
                }
                do { ++p; } while (*p);       // skip the second string
                ++p;
            }
        }
        if (u32(set->cequivalents)) {
            // an equivalence class: only a single character can match
            char a[2] = {char(col), 0};
            ps3std::string t;
            t.~basic_string();
            regex_transform_primary(&t, a, a + 1);
            s1.assign(t, 0, ps3std::string::npos);
            for (u32 i = 0; i < u32(set->cequivalents); ++i) {
                if (str_comp(p) == 0) return set->isnot ? next : next + 1;
                do { ++p; } while (*p);   // skip the string
                ++p;
            }
        }
    }
    if (regex_ctype_test(col, set->cclasses)) return set->isnot ? next : next + 1;
    if (u32(set->cnclasses) != 0 && !regex_ctype_test(col, set->cnclasses)) return set->isnot ? next : next + 1;
    return set->isnot ? next + 1 : next;
}

// @gow1 00415838 @gow2 003f1ec0  match_imp(): regex_match - match_prefix from base, and the match must reach last
bool perl_matcher_match_imp(PerlMatcher* m) {
    // save_state_init: the first block, its bottom record the end of the stack
    m->stack_base = static_cast<u8*>(get_mem_block());
    m->backup_state = reinterpret_cast<SavedState*>(m->stack_base.get() + 0x1000) - 1;
    m->backup_state->id = kSavedEnd;
    m->used_block_count = 1024;   // BOOST_REGEX_MAX_BLOCKS

    // reset the state machine
    m->position = m->base;
    m->search_base = m->base;
    m->state_count = 0;
    m->match_flags = u32(m->match_flags) | kMatchAll;
    MatchResults* pr = m->presult.get();
    const RegexData* impl = m->re->impl.get();
    results_set_size(pr, (u32(m->match_flags) & kMatchNosubs) ? 1u : (impl ? u32(impl->mark_count) : 0u),
                     m->search_base.get(), m->last.get());
    pr->base = m->base;
    if (u32(m->match_flags) & kMatchPosix) {
        MatchResults* r = m->result.get();
        if (r != pr) render::dinkum::assign(&r->subs, &pr->subs, subs_xlen);
        r->base = pr->base;
    }
    regex_verify_options(impl ? u32(impl->flags) : 0u, m->match_flags);

    // match_prefix(), inlined
    m->has_partial_match = 0;
    m->has_found_match = 0;
    m->pstate = re_data(m).first_state;
    results_set_first(m->presult.get(), m->position.get());
    m->restart = m->position;
    match_all_states(m);
    if (!m->has_found_match && m->has_partial_match && (u32(m->match_flags) & kMatchPartial)) {
        m->has_found_match = 1;
        results_set_second(m->presult.get(), m->last.get(), 0, false);
        m->position = m->last;
    }
    bool result;
    if (!m->has_found_match) {
        m->position = m->restart;
        result = false;
    } else {
        result = results_at(m->result.get(), 0)->second.get() == m->last.get();
    }

    // ~save_state_init
    put_mem_block(m->stack_base.get());
    m->stack_base = nullptr;
    return result;
}

// @gow1 0042daf8 @gow2 003fcb08  match(): match_imp()
bool perl_matcher_match(PerlMatcher* m) { return perl_matcher_match_imp(m); }

// @gow1 0042d3c0 @gow2 003fc3d0  construct_init(e, f): the state budget (estimate_max_state_count), the match flags for the
// expression's syntax, the results object, the word mask and what '.' may match
void perl_matcher_construct_init(PerlMatcher* m, const BasicRegex* e, u32 f) {
    if (!e->impl || s32(e->impl->status) != 0) throw_invalid_argument("Invalid regular expression object");
    m->pstate = nullptr;
    m->match_flags = f;

    // estimate_max_state_count(random_access_iterator_tag*)
    {
        constexpr u64 k = 100000;
        constexpr u64 kMax = ~u64(0);
        u64 dist = u64(s64(s32(m->last.addr - m->base.addr)));
        if (dist == 0) dist = 1;
        const RegexData* impl = m->re->impl.get();
        u64 states = (impl && s32(impl->expression_len) != 0) ? u64(u32(impl->expression_len)) : 1;
        states *= states;
        const u64 lim = kMax / dist;
        if (lim < states || kMax - k < states * dist) {
            m->max_state_count = kMax - 2;
        } else {
            states = states * dist + k;
            m->max_state_count = states;
            if (lim < dist || kMax - k < dist * dist) {
                m->max_state_count = kMax - 2;
            } else {
                u64 n2 = dist * dist + k;
                if (n2 > 100000000) n2 = 100000000;   // BOOST_REGEX_MAX_STATE_COUNT
                if (n2 > u64(m->max_state_count)) m->max_state_count = n2;
            }
        }
    }

    const RegexData* impl = m->re->impl.get();
    const u32 re_f = impl ? u32(impl->flags) : 0u;
    m->icase = (re_f & kRegexIcase) != 0;
    if (!(u32(m->match_flags) & (kMatchPerl | kMatchPosix))) {
        if ((re_f & (kRegexMainOptionType | kRegexNoPerlEx)) == 0)
            m->match_flags = u32(m->match_flags) | kMatchPerl;
        else if ((re_f & (kRegexMainOptionType | kRegexEmacsEx)) == (kRegexBasicSyntax | kRegexEmacsEx))
            m->match_flags = u32(m->match_flags) | kMatchPerl;
        else
            m->match_flags = u32(m->match_flags) | kMatchPosix;
    }
    if (u32(m->match_flags) & kMatchPosix) {
        // m_temp_match.reset(new match_results)
        auto* t = static_cast<MatchResults*>(mem::alloc(sizeof(MatchResults)));
        match_results_construct(t);
        MatchResults* old = m->temp_match.get();
        m->temp_match = t;
        delete_match_results(old);
        m->presult = m->temp_match;
    } else {
        m->presult = m->result;
    }
    m->backup_state = nullptr;
    m->stack_base = nullptr;
    m->word_mask = m->re->impl->word_mask;
    m->match_any_mask = (f & kMatchNotDotNewline) ? kTestNotNewline : kTestNewline;
}

void perl_matcher_construct(PerlMatcher* m, const u8* first, const u8* end, MatchResults* what,
                            const BasicRegex* e, u32 flags, const u8* b) {
    m->result = what;
    m->temp_match = nullptr;
    m->base = first;
    m->last = end;
    m->position = first;
    m->backstop = b;
    m->re = e;
    m->traits_inst = e->impl ? e->impl->traits.get() : nullptr;
    m->independent = 0;
    // rep_obj(&next_count): the bottom counter, id -1
    m->next_count = &m->rep_obj;
    m->rep_obj.stack = &m->next_count;
    m->rep_obj.next = nullptr;
    m->rep_obj.id = -1;
    m->rep_obj.count = 0;
    perl_matcher_construct_init(m, e, flags);
}

void perl_matcher_destruct(PerlMatcher* m) {
    *m->rep_obj.stack.get() = m->rep_obj.next;   // ~repeater_count
    delete_match_results(m->temp_match.get());
}

bool regex_match(const char* str, const BasicRegex* e, u32 flags) {
    MatchResults what;
    match_results_construct(&what);
    const u8* first = reinterpret_cast<const u8*>(str);
    const u8* last = first + std::strlen(str);
    PerlMatcher matcher;
    perl_matcher_construct(&matcher, first, last, &what, e, flags | kMatchAny, first);
    const bool r = perl_matcher_match(&matcher);
    perl_matcher_destruct(&matcher);
    match_results_destruct(&what);
    return r;
}

// @gow1 0042c300 @gow2 003fb310  match_results::maybe_assign(m): keep whichever of *this and m is the better POSIX match
// (leftmost, then longest, sub-expression by sub-expression)
void match_results_maybe_assign(MatchResults* self, const MatchResults* m) {
    auto begin_of = [](const MatchResults* r) -> const SubMatch* {
        return subs_count(r) > 2 ? subs_at(r, 2) : r->subs.last.get();
    };
    const SubMatch* p1 = begin_of(self);
    const SubMatch* p2 = begin_of(m);
    // distances are measured from the start of this match (or of the whole sequence if there is none)
    const u8* l_end = (subs_count(self) > 0 ? subs_at(self, 0) : &self->null)->second.get();
    const SubMatch* zero = results_at(self, 0);
    const u8* l_base = (p1->first.get() == l_end) ? results_at(self, -1)->first.get() : zero->first.get();
    s32 len1 = 0, len2 = 0, base1 = 0, base2 = 0;
    const u32 size = subs_count(self) >= 2 ? subs_count(self) - 2 : 0;
    u32 i;
    for (i = 0; i < size; ++i, ++p1, ++p2) {
        if (p1->first.get() == l_end) {
            if (p2->first.get() != l_end) {
                // p2 must be better than p1
                base1 = 1;
                base2 = 0;
                break;
            }
            // both unmatched or matching the end of the sequence
            if (!p1->matched && p2->matched) break;
            if (p1->matched && !p2->matched) return;
            continue;
        } else if (p2->first.get() == l_end) {
            return;   // p1 is better than p2
        }
        base1 = s32(p1->first.addr - u32(addr_of(l_base)));
        base2 = s32(p2->first.addr - u32(addr_of(l_base)));
        if (base1 < base2) return;
        if (base2 < base1) break;
        len1 = s32(p1->second.addr - p1->first.addr);
        len2 = s32(p2->second.addr - p2->first.addr);
        if (len1 != len2 || (!p1->matched && p2->matched)) break;
        if (p1->matched && !p2->matched) return;
    }
    if (i == size) return;
    if (base2 < base1)
        results_assign(self, m);
    else if (len2 > len1 || (!p1->matched && p2->matched))
        results_assign(self, m);
}

// ------------------------------------------------------------------------- the search path (r61)
// perl_matcher::find() and what it dispatches to. regex_search is never called in GOW1, so none of this runs;
// it is the same template code over `const char*` as match_imp above.

namespace {

// @gow1 0042b2d0 @gow2 003fa2e0  match_prefix(): one match attempt at position (the restart position kept on failure)
bool match_prefix(Pm* m) {
    m->has_partial_match = 0;
    m->has_found_match = 0;
    m->pstate = re_data(m).first_state;
    results_set_first(m->presult.get(), m->position.get());
    m->restart = m->position;
    match_all_states(m);
    if (!m->has_found_match && m->has_partial_match && (u32(m->match_flags) & kMatchPartial)) {
        m->has_found_match = 1;
        results_set_second(m->presult.get(), m->last.get(), 0, false);
        m->position = m->last;
    }
    if (!m->has_found_match) m->position = m->restart;
    return m->has_found_match != 0;
}

// @gow1 0042b7e0 @gow2 003fa7f0  find_restart_any(): skip what cannot start a match, try there, step on
bool find_restart_any(Pm* m) {
    const u8* map = re_data(m).startmap;
    for (;;) {
        while (m->position.get() != m->last.get() && !can_start(*m->position.get(), map, kMaskAny))
            m->position = m->position.get() + 1;
        if (m->position.get() == m->last.get()) {
            // out of characters: a null match if the expression allows one
            if (u32(re_data(m).can_be_null)) return match_prefix(m);
            return false;
        }
        if (match_prefix(m)) return true;
        if (m->position.get() == m->last.get()) return false;
        m->position = m->position.get() + 1;
    }
}

// @gow1 0042b640 @gow2 003fa650  find_restart_word(): only at word starts
bool find_restart_word(Pm* m) {
    const u8* map = re_data(m).startmap;
    if ((u32(m->match_flags) & kMatchPrevAvail) || m->position.get() != m->base.get()) {
        m->position = m->position.get() - 1;
    } else if (match_prefix(m)) {
        return true;
    }
    for (;;) {
        while (m->position.get() != m->last.get() && regex_ctype_test(*m->position.get(), m->word_mask))
            m->position = m->position.get() + 1;
        while (m->position.get() != m->last.get() && !regex_ctype_test(*m->position.get(), m->word_mask))
            m->position = m->position.get() + 1;
        if (m->position.get() == m->last.get()) return false;
        if (can_start(*m->position.get(), map, kMaskAny)) {
            if (match_prefix(m)) return true;
        }
        if (m->position.get() == m->last.get()) return false;
    }
}

// @gow1 0042b4d0 @gow2 003fa4e0  find_restart_line(): at the start, then after each line separator
bool find_restart_line(Pm* m) {
    const u8* map = re_data(m).startmap;
    if (match_prefix(m)) return true;
    while (m->position.get() != m->last.get()) {
        while (m->position.get() != m->last.get() && !is_newline(*m->position.get()))
            m->position = m->position.get() + 1;
        if (m->position.get() == m->last.get()) return false;
        m->position = m->position.get() + 1;
        if (m->position.get() == m->last.get()) {
            if (u32(re_data(m).can_be_null) && match_prefix(m)) return true;
            return false;
        }
        if (can_start(*m->position.get(), map, kMaskAny)) {
            if (match_prefix(m)) return true;
        }
        if (m->position.get() == m->last.get()) return false;
    }
    return false;
}

// @gow1 0042b468 @gow2 003fa478  find_restart_buf(): only at the start of the buffer
bool find_restart_buf(Pm* m) {
    if (m->position.get() == m->base.get() && (u32(m->match_flags) & kMatchNotBob) == 0) return match_prefix(m);
    return false;
}

// the literal restart types (5, 6) have no search routine in this build: their table slots hold a shared
// `return 0` (0x42afb0)
bool find_restart_none(Pm*) { return false; }

using FindProc = bool (*)(Pm* m);
// s_find_vtable, by restart type (member function pointers {fn, this adjust 0} on the PS3)
const FindProc k_find_vtable[7] = {   // @gow1 004d9aa8 @gow2 00514708
    find_restart_any, find_restart_word, find_restart_line, find_restart_buf, match_prefix,
    find_restart_none, find_restart_none,
};

constexpr u32 kMatchInit = 0x200;   // match_init: the first search of this matcher has been set up

}  // namespace

// @gow1 0042bf08 @gow2 003faf18  find_imp(): set up (or continue after the last match), then the search routine for the
// expression's restart type
bool perl_matcher_find_imp(PerlMatcher* m) {
    // save_state_init
    m->stack_base = static_cast<u8*>(get_mem_block());
    m->backup_state = reinterpret_cast<SavedState*>(m->stack_base.get() + 0x1000) - 1;
    m->backup_state->id = kSavedEnd;
    m->used_block_count = 1024;
    m->state_count = 0;

    const RegexData* impl = m->re->impl.get();
    bool result = false;
    if ((u32(m->match_flags) & kMatchInit) == 0) {
        // the first search: reset the state machine
        m->position = m->base;
        m->search_base = m->base;
        m->pstate = impl->first_state;
        results_set_size(m->presult.get(), (u32(m->match_flags) & kMatchNosubs) ? 1u : (impl ? u32(impl->mark_count) : 0u),
                         m->base.get(), m->last.get());
        m->match_flags = u32(m->match_flags) | kMatchInit;
        m->presult->base = m->base;
    } else {
        // start again after the last match ($0's end)
        const MatchResults* r = m->result.get();
        const u8* end0 = results_at(r, 0)->second.get();
        m->position = end0;
        m->search_base = end0;
        // a null last match: step one on (unless null matches are refused anyway), or the loop never ends
        // (length() as the PS3 has it inlined: 0 whenever $0 does not exist)
        const SubMatch* z = (r->subs.first && subs_count(r) > 2) ? subs_at(r, 2) : nullptr;
        const bool null_match = !(z && z->second.get() != z->first.get());
        if ((u32(m->match_flags) & kMatchNotNull) == 0 && null_match) {
            if (m->last.get() == m->position.get()) goto done;
            m->position = m->position.get() + 1;
        }
        results_set_size(m->presult.get(), (u32(m->match_flags) & kMatchNosubs) ? 1u : (impl ? u32(impl->mark_count) : 0u),
                         m->search_base.get(), m->last.get());
    }
    if (u32(m->match_flags) & kMatchPosix) {
        results_set_size(m->result.get(), impl ? u32(impl->mark_count) : 0u, m->base.get(), m->last.get());
        m->result->base = m->base;
    }
    regex_verify_options(impl ? u32(impl->flags) : 0u, m->match_flags);
    result = k_find_vtable[(u32(m->match_flags) & kMatchContinuous) ? 4u : u32(m->re->impl->restart_type)](m);
done:
    // ~save_state_init
    put_mem_block(m->stack_base.get());
    m->stack_base = nullptr;
    return result;
}

// @gow1 0042c2d8 @gow2 003fb2e8  find(): find_imp()
bool perl_matcher_find(PerlMatcher* m) { return perl_matcher_find_imp(m); }

}  // namespace gowc::assets
