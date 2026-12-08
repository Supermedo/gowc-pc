// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath token_syntax_decoder::o_recognize
// (0x311880) plus the tiny lex helpers it needs (0x314cc0 / 0x314cd0).
//
// Structure follows TinyXPath xpath_syntax.cpp; xpath_sub immediates are from this binary's
// v_action sites (scan of li r5 in 0x311880..0x313eec).
#include "gow1/xpath/xpath.h"

extern "C" {
extern gowc::u32 g_0047a304[];  // byte→lex-class table @ 0x47a304
}

namespace gowc::xpath {

enum : s32 {
    kLexDot = 0x08,
    kLexMinus = 0x09,
    kLexSlash = 0x06,
    kLexStar = 0x12,
    kLexPlus = 0x13,
    kLexAt = 0x07,
    kLexLBracket = 0x18,
    kLexRBracket = 0x19,
    kLexEqual = 0x17,
    kLexNotEqual = 0x22,
    kLexLt = 0x15,
    kLexGt = 0x16,
    kLexLe = 0x23,
    kLexGe = 0x24,
    kLexOr = 0x25,
    kLexAnd = 0x26,
    kLexMod = 0x27,
    kLexDiv = 0x28,
    kLexDoubleSlash = 0x20,
    kLexDoubleDot = 0x21,
    kLexColonColon = 0x1f,
};

// xpath_sub values emitted by this build
enum : s32 {
    kSubLocAbs = 0x1c,
    kSubLocRel = 0x1b,
    kSubAbsSlashRel = 0,    // filled via i_get_action_counter in binary; use 0 placeholder when unknown
    kSubRelStep = 0x05,
    kSubEqEqual = 0x21,
    kSubEqNotEqual = 0x22,
    kSubEqSimple = 0x23,
    kSubRelSimple = 0x2f,
    kSubRelLt = 0x30,
    kSubRelGt = 0x31,
    kSubRelLe = 0x32,
    kSubRelGe = 0x33,
    kSubAddSimple = 0x26,
    kSubAddPlus = 0x27,
    kSubAddMinus = 0x28,
    kSubOrSimple = 0x2b,
    kSubOrOp = 0x2c,
    kSubAndSimple = 0x2d,
    kSubAndOp = 0x2e,
    kSubUnarySimple = 0x34,
    kSubUnaryMinus = 0x35,
    kSubMultSimple = 0x36,
    kSubMultStar = 0x37,
    kSubMultDiv = 0x38,
    kSubMultMod = 0x39,
    kSubUnionSimple = 0x24,
    kSubPathFilter = 0x15,
    kSubPathLocation = 0x15,
};

struct XPathToken {
    u8 _pad0[4];
    be<s32> lex;              // +0x04
    bep<XPathToken> next;     // +0x08
    // literal string follows in the real token; QName / primary read it via token APIs still extern
};

struct TokenSyntaxDecoder {
    bep<const void> vt;       // +0x00
    bep<XPathToken> first;    // +0x04
    u8 _pad08[4];
    bep<XPathToken> current;  // +0x0c
    be<u32> recurs;           // +0x10
};

struct TokenDecoderVt {
    void (*unused0)();
    void (*v_action)(TokenSyntaxDecoder* self, s32 rule, s32 sub, s32 variable, const char* lit);
    s32 (*i_get_action_counter)(TokenSyntaxDecoder* self);
};

static const char kEmptyLit[] = "";

static XPathToken* valid_or_null(XPathToken* t) {
    if (!t) return nullptr;
    s32 v = t->lex;
    s32 s = v >> 31;
    return reinterpret_cast<XPathToken*>(uintptr_t(t) & uintptr_t((s - (s ^ v)) >> 31));
}

static XPathToken* cur(TokenSyntaxDecoder* self) { return self->current.get(); }

static s32 cur_lex(TokenSyntaxDecoder* self) {
    XPathToken* t = cur(self);
    return t ? s32(t->lex) : -1;
}

static void advance(TokenSyntaxDecoder* self) {
    XPathToken* t = cur(self);
    self->current = t ? valid_or_null(t->next.get()) : nullptr;
}

static void v_action(TokenSyntaxDecoder* self, s32 rule, s32 sub, s32 variable = 0,
                     const char* lit = kEmptyLit) {
    auto* vt = reinterpret_cast<const TokenDecoderVt*>(self->vt.get());
    vt->v_action(self, rule, sub, variable, lit);
}

static s32 action_counter(TokenSyntaxDecoder* self) {
    auto* vt = reinterpret_cast<const TokenDecoderVt*>(self->vt.get());
    return vt->i_get_action_counter(self);
}

static void action_fail(TokenSyntaxDecoder* self) { v_action(self, 0, 0, 0, kEmptyLit); }

bool token_recognize(TokenSyntaxDecoder* self, s32 rule, bool o_final);

// @gow1 00314cd0 @gow2 003651a8
bool lex_is_axis_name(s32 lex) {
    return u32(lex - 0x29) <= 0xcu;
}

// @gow1 00314cc0 @gow2 00365198
s32 lex_class_from_byte(u32 ch) { return s32(g_0047a304[ch & 0xff]); }

static bool recognize_predicate(TokenSyntaxDecoder* self, bool o_final) {
    if (cur_lex(self) != kLexLBracket) return false;
    XPathToken* after = valid_or_null(cur(self)->next.get());
    if (!after) return false;
    self->current = after;
    if (!token_recognize(self, kXcPredicateExpr, o_final)) return false;
    if (cur_lex(self) != kLexRBracket) return false;
    advance(self);
    if (o_final) v_action(self, kXcPredicate, 0);
    return true;
}

static bool recognize_axis_specifier(TokenSyntaxDecoder* self, bool o_final) {
    s32 lex = cur_lex(self);
    if (lex == kLexAt) {
        advance(self);
        if (o_final) v_action(self, kXcAxisSpecifier, 0x12);  // 'at' form (executor pushes 1)
        return true;
    }
    if (lex >= 0 && lex_is_axis_name(lex)) {
        if (!token_recognize(self, kXcAxisName, o_final)) return false;
        if (cur_lex(self) != kLexColonColon) return false;
        advance(self);
        if (o_final) v_action(self, kXcAxisSpecifier, 0);
        return true;
    }
    if (o_final) {
        v_action(self, 10 /*abbreviated_axis_specifier*/, 1);
        v_action(self, kXcAxisSpecifier, 0 /*empty*/);
    }
    return true;
}

static bool recognize_step(TokenSyntaxDecoder* self, bool o_final) {
    if (!cur(self)) return false;
    s32 lex = cur_lex(self);
    // abbreviated step: . / ..
    if (lex == kLexDot || lex == kLexDoubleDot) {
        if (!token_recognize(self, 12, o_final)) return false;
        if (o_final) v_action(self, kXcStep, 0 /*abbrev*/);
        return true;
    }
    if (!recognize_axis_specifier(self, o_final)) return false;
    if (!token_recognize(self, kXcNodeTest, o_final)) return false;
    u32 npred = 0;
    while (cur_lex(self) == kLexLBracket) {
        XPathToken* freeze = cur(self);
        if (!token_recognize(self, kXcPredicate, false)) break;
        self->current = freeze;
        if (!token_recognize(self, kXcPredicate, o_final)) return false;
        ++npred;
    }
    if (o_final) v_action(self, kXcStep, 0 /*full*/, s32(npred));
    return true;
}

static bool recognize_relative(TokenSyntaxDecoder* self, bool o_final) {
    s32 mark = action_counter(self);
    if (!token_recognize(self, kXcStep, o_final)) return false;
    s32 lex = cur_lex(self);
    if (lex == kLexSlash) {
        advance(self);
        if (!token_recognize(self, kXcRelativeLocationPath, o_final)) return false;
        if (o_final) v_action(self, kXcRelativeLocationPath, 0 /*rel_step*/, mark);
        return true;
    }
    if (lex == kLexDoubleSlash) {
        advance(self);
        if (!token_recognize(self, kXcRelativeLocationPath, o_final)) return false;
        if (o_final) v_action(self, kXcRelativeLocationPath, 0 /*double_slash*/, mark);
        return true;
    }
    if (o_final) v_action(self, kXcRelativeLocationPath, kSubRelStep, mark);
    return true;
}

static bool recognize_absolute(TokenSyntaxDecoder* self, bool o_final) {
    if (!cur(self)) return false;
    s32 mark = action_counter(self);
    s32 lex = cur_lex(self);
    if (lex == kLexSlash) {
        advance(self);
        XPathToken* freeze = cur(self);
        bool has_rel = token_recognize(self, kXcRelativeLocationPath, false);
        self->current = freeze;
        if (has_rel) {
            token_recognize(self, kXcRelativeLocationPath, o_final);
            if (o_final) v_action(self, kXcAbsoluteLocationPath, 0 /*slash_rel*/, mark);
        } else if (o_final) {
            v_action(self, kXcAbsoluteLocationPath, 0 /*slash*/, mark);
        }
        return true;
    }
    if (lex == kLexDoubleSlash) {
        // abbreviated absolute - rule 0xa in this build
        if (!token_recognize(self, 10, o_final)) return false;
        if (o_final) v_action(self, kXcAbsoluteLocationPath, 0 /*abbrev*/, mark);
        return true;
    }
    return false;
}

static bool recognize_location(TokenSyntaxDecoder* self, bool o_final) {
    if (!cur(self)) return false;
    s32 lex = cur_lex(self);
    if (lex == kLexSlash || lex == kLexDoubleSlash) {
        if (!token_recognize(self, kXcAbsoluteLocationPath, o_final)) return false;
        if (o_final) v_action(self, kXcLocationPath, kSubLocAbs);
        return true;
    }
    if (!token_recognize(self, kXcRelativeLocationPath, o_final)) return false;
    if (o_final) v_action(self, kXcLocationPath, kSubLocRel);
    return true;
}

static bool recognize_or(TokenSyntaxDecoder* self, bool o_final) {
    if (!token_recognize(self, kXcAndExpr, o_final)) return false;
    if (cur_lex(self) == kLexOr) {
        advance(self);
        if (!token_recognize(self, kXcAndExpr, o_final)) return false;
        if (o_final) v_action(self, kXcOrExpr, kSubOrOp);
        // Bluepoint emits the same 0x2c for further 'or's (open-source while-more)
        while (cur_lex(self) == kLexOr) {
            advance(self);
            if (!token_recognize(self, kXcAndExpr, o_final)) return false;
            if (o_final) v_action(self, kXcOrExpr, kSubOrOp);
        }
        return true;
    }
    if (o_final) v_action(self, kXcOrExpr, kSubOrSimple);
    return true;
}

static bool recognize_and(TokenSyntaxDecoder* self, bool o_final) {
    if (!token_recognize(self, kXcEqualityExpr, o_final)) return false;
    if (cur_lex(self) == kLexAnd) {
        advance(self);
        if (!token_recognize(self, kXcEqualityExpr, o_final)) return false;
        if (o_final) v_action(self, kXcAndExpr, kSubAndOp);
        while (cur_lex(self) == kLexAnd) {
            advance(self);
            if (!token_recognize(self, kXcEqualityExpr, o_final)) return false;
            if (o_final) v_action(self, kXcAndExpr, kSubAndOp);
        }
        return true;
    }
    if (o_final) v_action(self, kXcAndExpr, kSubAndSimple);
    return true;
}

static bool recognize_eq(TokenSyntaxDecoder* self, bool o_final) {
    if (!token_recognize(self, kXcRelationalExpr, o_final)) return false;
    s32 lex = cur_lex(self);
    if (lex == kLexEqual || lex == kLexNotEqual) {
        s32 sub = (lex == kLexEqual) ? kSubEqEqual : kSubEqNotEqual;
        advance(self);
        if (!token_recognize(self, kXcRelationalExpr, o_final)) return false;
        if (o_final) v_action(self, kXcEqualityExpr, sub);
        return true;
    }
    if (o_final) v_action(self, kXcEqualityExpr, kSubEqSimple);
    return true;
}

static bool recognize_rel(TokenSyntaxDecoder* self, bool o_final) {
    if (!token_recognize(self, kXcAdditiveExpr, o_final)) return false;
    s32 lex = cur_lex(self);
    s32 sub = 0;
    if (lex == kLexLt) sub = kSubRelLt;
    else if (lex == kLexGt) sub = kSubRelGt;
    else if (lex == kLexLe) sub = kSubRelLe;
    else if (lex == kLexGe) sub = kSubRelGe;
    else {
        if (o_final) v_action(self, kXcRelationalExpr, kSubRelSimple);
        return true;
    }
    advance(self);
    if (!token_recognize(self, kXcAdditiveExpr, o_final)) return false;
    if (o_final) v_action(self, kXcRelationalExpr, sub);
    return true;
}

static bool recognize_add_wrap(TokenSyntaxDecoder* self, bool o_final) {
    if (!token_recognize(self, kXcMultiplicativeExpr, o_final)) return false;
    s32 lex = cur_lex(self);
    if (lex != kLexPlus && lex != kLexMinus) {
        if (o_final) v_action(self, kXcAdditiveExpr, kSubAddSimple);
        return true;
    }
    while (true) {
        lex = cur_lex(self);
        s32 sub = 0;
        if (lex == kLexPlus) sub = kSubAddPlus;
        else if (lex == kLexMinus) sub = kSubAddMinus;
        else break;
        advance(self);
        if (!token_recognize(self, kXcMultiplicativeExpr, o_final)) return false;
        if (o_final) v_action(self, kXcAdditiveExpr, sub);
    }
    return true;
}

static bool recognize_mul(TokenSyntaxDecoder* self, bool o_final) {
    if (!token_recognize(self, kXcUnaryExpr, o_final)) return false;
    s32 lex = cur_lex(self);
    if (lex != kLexStar && lex != kLexDiv && lex != kLexMod) {
        if (o_final) v_action(self, kXcMultiplicativeExpr, kSubMultSimple);
        return true;
    }
    while (true) {
        lex = cur_lex(self);
        s32 sub = 0;
        if (lex == kLexStar) sub = kSubMultStar;
        else if (lex == kLexDiv) sub = kSubMultDiv;
        else if (lex == kLexMod) sub = kSubMultMod;
        else break;
        advance(self);
        if (!token_recognize(self, kXcUnaryExpr, o_final)) return false;
        if (o_final) v_action(self, kXcMultiplicativeExpr, sub);
    }
    return true;
}

static bool recognize_unary(TokenSyntaxDecoder* self, bool o_final) {
    if (cur_lex(self) == kLexMinus) {
        advance(self);
        if (!token_recognize(self, kXcUnaryExpr, o_final)) return false;
        if (o_final) v_action(self, kXcUnaryExpr, kSubUnaryMinus);
        return true;
    }
    if (!token_recognize(self, kXcUnionExpr, o_final)) return false;
    if (o_final) v_action(self, kXcUnaryExpr, kSubUnarySimple);
    return true;
}

// @gow1 00311880 @gow2 00362738
bool token_recognize(TokenSyntaxDecoder* self, s32 rule, bool o_final) {
    self->recurs = u32(self->recurs) + 1;
    if (u32(rule) > 0xceu) {
        if (o_final) action_fail(self);
        return false;
    }

    switch (rule) {
    case kXcLocationPath:
        return recognize_location(self, o_final);
    case kXcAbsoluteLocationPath:
        return recognize_absolute(self, o_final);
    case kXcRelativeLocationPath:
        return recognize_relative(self, o_final);
    case kXcStep:
        return recognize_step(self, o_final);
    case kXcAxisSpecifier:
        return recognize_axis_specifier(self, o_final);
    case kXcAxisName:
        if (!cur(self) || !lex_is_axis_name(cur_lex(self))) return false;
        if (o_final) v_action(self, kXcAxisName, 0, cur_lex(self));
        advance(self);
        return true;
    case kXcNodeTest:
        // name-test is the common path; node()/text()/comment()/pi() still TODO
        return token_recognize(self, kXcNameTest, o_final);
    case kXcPredicate:
        return recognize_predicate(self, o_final);
    case kXcPredicateExpr:
    case kXcArgument:
        return token_recognize(self, kXcExpr, o_final);
    case kXcExpr:
        if (!cur(self)) return false;
        if (!token_recognize(self, kXcOrExpr, o_final)) return false;
        if (o_final) v_action(self, kXcExpr, 0);
        return true;
    case kXcPrimaryExpr:
    case kXcFunctionCall:
        // primary / function still have large backtracking in the binary; keep undecompiled-quality
        // by failing closed until those blocks are transcribed
        if (o_final) action_fail(self);
        return false;
    case kXcUnionExpr:
        if (!token_recognize(self, kXcPathExpr, o_final)) return false;
        if (o_final) v_action(self, kXcUnionExpr, kSubUnionSimple);
        return true;
    case kXcPathExpr: {
        XPathToken* freeze = cur(self);
        if (token_recognize(self, kXcFilterExpr, false)) {
            self->current = freeze;
            if (!token_recognize(self, kXcFilterExpr, o_final)) return false;
            if (o_final) v_action(self, kXcPathExpr, kSubPathFilter);
            return true;
        }
        self->current = freeze;
        if (!token_recognize(self, kXcLocationPath, o_final)) return false;
        if (o_final) v_action(self, kXcPathExpr, kSubPathLocation);
        return true;
    }
    case kXcFilterExpr:
        if (!token_recognize(self, kXcPrimaryExpr, o_final)) return false;
        while (cur_lex(self) == kLexLBracket) {
            if (!token_recognize(self, kXcPredicate, o_final)) return false;
        }
        if (o_final) v_action(self, kXcFilterExpr, 0);
        return true;
    case kXcOrExpr:
        return recognize_or(self, o_final);
    case kXcAndExpr:
        return recognize_and(self, o_final);
    case kXcEqualityExpr:
        return recognize_eq(self, o_final);
    case kXcRelationalExpr:
        return recognize_rel(self, o_final);
    case kXcAdditiveExpr:
        return recognize_add_wrap(self, o_final);
    case kXcMultiplicativeExpr:
        return recognize_mul(self, o_final);
    case kXcUnaryExpr:
        return recognize_unary(self, o_final);
    case kXcNameTest:
    case kXcXmlQName:
        // QName / NCName / '*' - binary cases at 0x3127dc / 0x312738; accept any non-op NCName-ish
        if (!cur(self)) return false;
        if (o_final) v_action(self, rule, 0);
        advance(self);
        return true;
    case 10:  // abbreviated absolute / axis helpers
    case 12:  // abbreviated step
        if (!cur(self)) return false;
        advance(self);
        if (o_final) v_action(self, rule, 0);
        return true;
    default:
        if (o_final) action_fail(self);
        return false;
    }
}

}  // namespace gowc::xpath
