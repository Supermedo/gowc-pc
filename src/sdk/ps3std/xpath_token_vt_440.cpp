// SuperMedo God of War Collection PC - TinyXPath token-tree vt dtors at 0x444980+.
#include "gow1/mem/heap.h"
#include "gowc/types.h"

namespace gowc::ps3std {
namespace {

struct TokenTree {
    be<u32> vt;      // +0
    be<u32> head;    // +4
    be<u32> unk8;    // +8
    be<u32> cursor;  // +0xc
};

struct ListNode {
    be<u32> data;  // +0
    be<u32> flag;  // +4  nonzero while live
    be<u32> prev;  // +8
    be<u32> next;  // +0xc
};

void free_list(TokenTree* self) {
    self->cursor = *reinterpret_cast<be<u32>*>(uintptr_t(u32(self->head)) + 8);
    while (true) {
        auto* n = reinterpret_cast<ListNode*>(uintptr_t(u32(self->cursor)));
        if (!n || u32(n->flag) == 0) break;
        u32 nx = u32(n->next);
        u32 pv = u32(n->prev);
        if (nx) *reinterpret_cast<be<u32>*>(uintptr_t(nx) + 8) = pv;
        if (pv) *reinterpret_cast<be<u32>*>(uintptr_t(pv) + 0xc) = nx;
        self->cursor = pv;
        if (u32(n->data)) mem::free_checked(reinterpret_cast<void*>(uintptr_t(u32(n->data))));
        mem::free_checked(n);
    }
    auto* head = reinterpret_cast<ListNode*>(uintptr_t(u32(self->head)));
    if (head) {
        if (u32(head->data)) mem::free_checked(reinterpret_cast<void*>(uintptr_t(u32(head->data))));
        mem::free_checked(head);
    }
}

}  // namespace

// Token-tree deleting dtors (vt 0x4da108 / 0x4da0f0 / 0x4da0d8 families).
// @gow1 00444980 @gow2 00489d18
void token_tree_dtor_a(void* self) {
    free_list(static_cast<TokenTree*>(self));
    mem::free_checked(self);
}
// @gow1 00444a78 @gow2 00489e10
void token_tree_dtor_b(void* self) {
    free_list(static_cast<TokenTree*>(self));
    mem::free_checked(self);
}
// @gow1 00444b88 @gow2 00489f20
void token_tree_dtor_c(void* self) {
    free_list(static_cast<TokenTree*>(self));
    mem::free_checked(self);
}
// @gow1 00444c98 @gow2 0048a030
void token_tree_dtor_d(void* self) {
    free_list(static_cast<TokenTree*>(self));
    mem::free_checked(self);
}
// @gow1 00444db0 @gow2 0048a148
void token_tree_dtor_e(void* self) {
    free_list(static_cast<TokenTree*>(self));
    mem::free_checked(self);
}
// @gow1 00444eb0 @gow2 0048a248
void token_tree_dtor_f(void* self) {
    free_list(static_cast<TokenTree*>(self));
    mem::free_checked(self);
}

// @gow1 00444fb8 @gow2 004057a0
void token_flag_or(void* self) {
    auto* p = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(self) + 0x38);
    *p = u32(*p) | 0x10000000u;
}
// @gow1 00444fc8
u64 token_ret0() { return 0; }

}  // namespace gowc::ps3std

extern "C" {
void fn_00444980(void* self) { gowc::ps3std::token_tree_dtor_a(self); }
void fn_00444a78(void* self) { gowc::ps3std::token_tree_dtor_b(self); }
void fn_00444b88(void* self) { gowc::ps3std::token_tree_dtor_c(self); }
void fn_00444c98(void* self) { gowc::ps3std::token_tree_dtor_d(self); }
void fn_00444db0(void* self) { gowc::ps3std::token_tree_dtor_e(self); }
void fn_00444eb0(void* self) { gowc::ps3std::token_tree_dtor_f(self); }
void fn_00444fb8(void* self) { gowc::ps3std::token_flag_or(self); }
gowc::u64 fn_00444fc8() { return gowc::ps3std::token_ret0(); }
}
