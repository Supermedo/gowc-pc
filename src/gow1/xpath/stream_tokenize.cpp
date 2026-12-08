// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath token_syntax_decoder::
// v_tokenize_expression (0x317a50). Merges adjacent single-char tokens into !=, ::, //, .., <=, >=.
#include "gow1/mem/heap.h"
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

struct XPathToken {
    bep<char> text;           // +0x00  owned literal ("..", "//", …)
    be<s32> lex;              // +0x04
    bep<XPathToken> next;     // +0x08
    bep<XPathToken> prev;     // +0x0c
};

struct TokenList {
    bep<const void> vt;       // +0x00
    bep<XPathToken> first;    // +0x04
    u8 _pad08[4];
    bep<XPathToken> current;  // +0x0c
    be<u32> recurs;           // +0x10
};

static XPathToken* valid_or_null(XPathToken* t) {
    if (!t) return nullptr;
    s32 v = t->lex;
    s32 s = v >> 31;
    return reinterpret_cast<XPathToken*>(uintptr_t(t) & uintptr_t((s - (s ^ v)) >> 31));
}

static void replace_pair(TokenList* list, XPathToken* cur, s32 new_lex, char c0, char c1) {
    XPathToken* nxt = cur->next.get();
    if (cur->text) mem::free_checked(cur->text.get());
    auto* buf = static_cast<char*>(mem::alloc(3));
    buf[0] = c0;
    buf[1] = c1;
    buf[2] = 0;
    cur->text = buf;
    cur->lex = new_lex;
    // unlink nxt from the list
    XPathToken* after = nxt->next.get();
    cur->next = after;
    if (after) after->prev = cur;
    if (nxt->text) mem::free_checked(nxt->text.get());
    mem::free_checked(nxt);
}

// @gow1 00317a50 @gow2 00367f28
void stream_tokenize_expression(void* decoder) {
    auto* list = static_cast<TokenList*>(decoder);
    u32 cur_addr = list->first.addr;
    if (cur_addr != 0) {
        u32 mid = *reinterpret_cast<be<u32>*>(ptr<u8>(cur_addr) + 8);
        if (mid != 0) {
            u32 v = *reinterpret_cast<be<u32>*>(ptr<u8>(mid) + 4);
            s32 s = s32(v) >> 31;
            mid = mid & u32((s - (s ^ s32(v))) >> 31);
            cur_addr = mid;
        }
    }
    list->current = reinterpret_cast<XPathToken*>(uintptr_t(cur_addr));

    for (;;) {
        XPathToken* cur = list->current.get();
        if (!cur) return;
        XPathToken* nxt = cur->next.get();
        if (!nxt || s32(nxt->lex) == 0) return;

        s32 a = cur->lex;
        s32 b = nxt->lex;
        bool merged = false;
        if (a < 0x1c) {
            // single-char starters that combine with the next token
            if (a == 8 /*dot*/ && b == 8) {
                replace_pair(list, cur, 0x21 /*..*/, '.', '.');
                merged = true;
            } else if (a == 6 /*slash*/ && b == 6) {
                replace_pair(list, cur, 0x20 /*//*/, '/', '/');
                merged = true;
            } else if (a == 0xb /*colon*/ && b == 0xb) {
                replace_pair(list, cur, 0x1f /*::*/, ':', ':');
                merged = true;
            } else if (a == 0x15 /*<*/ && b == 0x17 /*=*/) {
                replace_pair(list, cur, 0x23 /*<=*/, '<', '=');
                merged = true;
            } else if (a == 0x16 /*>*/ && b == 0x17) {
                replace_pair(list, cur, 0x24 /*>=*/, '>', '=');
                merged = true;
            } else if (a == 0x1b /*!*/ && b == 0x17) {
                replace_pair(list, cur, 0x22 /*!=*/, '!', '=');
                merged = true;
            }
        }
        if (merged) {
            // stay on the merged token so the next iteration looks at its new neighbour
            list->current = cur;
            continue;
        }
        list->current = nxt;
    }
}

}  // namespace gowc::xpath
