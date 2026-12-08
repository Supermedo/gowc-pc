// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath syntax-decode entry that kicks
// the recursive recognizer (0x311880) for xpath_expr.
#include "gow1/xpath/xpath.h"

namespace gowc::xpath {

// Decode the tokenized XPath into an action store: tokenize compound lexemes, reset the cursor,
// then recognize Expr.
// @gow1 00313eec @gow2 00364da4
void stream_syntax_decode(void* decoder) {
    stream_tokenize_expression(decoder);
    auto* base = static_cast<u8*>(decoder);
    u32 cur = *reinterpret_cast<be<u32>*>(base + 4);  // first token
    if (cur != 0) {
        u32 mid = *reinterpret_cast<be<u32>*>(ptr<u8>(cur) + 8);  // first->next
        if (mid != 0) {
            u32 v = *reinterpret_cast<be<u32>*>(ptr<u8>(mid) + 4);  // next->lex
            s32 s = s32(v) >> 31;
            mid = mid & u32((s - (s ^ s32(v))) >> 31);  // null if lex==0
            cur = mid;
        }
    }
    *reinterpret_cast<be<u32>*>(base + 0xc) = cur;  // current
    *reinterpret_cast<be<u32>*>(base + 0x10) = 0;   // recursion depth
    token_recognize(reinterpret_cast<TokenSyntaxDecoder*>(decoder), kXcExpr, true);
}

}  // namespace gowc::xpath
