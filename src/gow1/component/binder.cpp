// SuperMedo God of War Collection PC - decompiled GOW1: Binder construct/hooks/dispatch and BinderTag.
#include "gow1/core/reader.h"
#include "gow1/component/binder.h"
#include "gow1/assets/asset_path.h"
#include "gow1/assets/component_server.h"

#include <cstring>

#include "gow1/mem/heap.h"
#include "sdk/libc.h"
#include "sdk/ps3std/exception.h"

// not decompiled yet (outside this unit / still open)
extern "C" {
extern char g_00491d70[];                                  // "Skipping data for unknown message type: 0x%08x\n"
}

namespace gowc::assets {
void traits_count_dispose(render::SharedCount* c);   // regex_impl.cpp 0x4354bc
}

namespace gowc::component {

using render::SharedCount;
using render::SharedCountPtr;
using render::SharedCountVt;
using render::shared_release;

// ---------------------------------------------------------------------------------------------- tag

// @gow1 002e52c8 @gow2 003428a8 @gow1 002e52dc @gow2 003428bc
void binder_tag_construct(BinderTag* self) {
    self->vt = &g_binder_tag_base_vt;
    self->_04 = 0;
}

// @gow1 002e53e0 @gow2 003429c0 @gow1 002e53ec @gow2 003429cc
void binder_tag_destruct(BinderTag* self) { self->vt = &g_binder_tag_base_vt; }

// @gow1 002e53b0 @gow2 00342990
void binder_tag_destroy(BinderTag* self) {
    self->vt = &g_binder_tag_base_vt;
    mem::free_checked(self);
}

// @gow1 002e53f8 @gow2 003429d8
u32 binder_tag_slot_10(BinderTag* /*self*/) { return 1; }

// @gow1 00435498 @gow2 0047e0c8 @gow1 0043549c @gow2 0047e0cc @gow1 004354a8 @gow2 0047e0d8  (identical empty slots of the derived tag)
static void tag_nop(BinderTag*) {}

// @gow1 004354a0 @gow2 0047e0d0  the derived tag's id: its payload (0xdeaddead: a dead tag)
static u32 tag_payload(BinderTag* self) { return self->payload; }

// @gow1 00435528 @gow2 0047e158
static void binder_tag_dtor_derived(BinderTag* self) {
    self->vt = &g_binder_tag_vt;
    binder_tag_destruct(self);
}
// @gow1 004354e4 @gow2 0047e114
static void binder_tag_destroy_derived(BinderTag* self) {
    self->vt = &g_binder_tag_vt;
    binder_tag_destruct(self);
    mem::free_checked(self);
}

const BinderTagVt g_binder_tag_base_vt = {   // @gow1 004d9bf0 @gow2 005187a8
    binder_tag_destruct,
    binder_tag_destroy,
    tag_nop,
    tag_nop,
    binder_tag_slot_10,
    tag_nop,
};

const BinderTagVt g_binder_tag_vt = {   // @gow1 004d9bb0 @gow2 00518768
    binder_tag_dtor_derived,
    binder_tag_destroy_derived,
    tag_nop,
    tag_nop,
    tag_payload,
    tag_nop,
};

// @gow1 00435614 @gow2 00401ec8 @gow2 0047e244 @gow1 004355d8 @gow2 0047e208  (identical copies)
static void tag_count_dtor(SharedCount* self) { self->vt = &render::g_shared_count_base_vt; }
// @gow1 004355e4 @gow2 00401ed4 @gow2 0047e214 @gow1 004355a8 @gow2 0047e1d8  (identical copies)
static void tag_count_destroy_self(SharedCount* self) {
    self->vt = &render::g_shared_count_base_vt;
    mem::free_checked(self);
}
// @gow1 00435558 @gow2 00401e70 @gow2 0047e188
static void tag_count_dispose(SharedCount* self) {
    auto* p = static_cast<SharedCountPtr*>(self);
    if (BinderTag* t = static_cast<BinderTag*>(p->px.get())) t->vt->destroy(t);
}
static void tag_count_destroy(SharedCount* self) {
    if (self) self->vt->destroy_self(self);
}
static void* tag_count_get_deleter(SharedCount*) { return nullptr; }

const SharedCountVt g_binder_tag_count_vt = {   // @gow1 004d9bd0 @gow2 00518788
    tag_count_dtor,
    tag_count_destroy_self,
    tag_count_dispose,
    tag_count_destroy,
    tag_count_get_deleter,
};

// sp_counted_impl_p for a malloc'd bind buffer (component.cpp's bind_state_from_pair_alloc): the same
// destructors, the buffer freed on dispose
const SharedCountVt g_buffer_count_vt = {   // @gow1 004d9b90 @gow2 00518748
    tag_count_dtor,
    tag_count_destroy_self,
    assets::traits_count_dispose,
    tag_count_destroy,
    tag_count_get_deleter,
};

// @gow1 002e52f0 @gow2 003428d0
BinderTag* binder_tag_read(s32 type_or_skip, u16 /*a*/, void* reader) {
    if (type_or_skip == -1) {
        u32 payload = 0;
        core::reader_read(static_cast<core::Reader*>(reader), &payload, 4);
        auto* t = static_cast<BinderTag*>(mem::alloc(sizeof(BinderTag)));
        t->vt = &g_binder_tag_base_vt;
        t->_04 = 0;
        t->vt = &g_binder_tag_vt;
        t->payload = payload;
        return t;
    }
    core::reader_read(static_cast<core::Reader*>(reader), nullptr, u32(type_or_skip) & 0xffff);
    assets::debug_log(g_00491d70, type_or_skip);
    return nullptr;
}

// ---------------------------------------------------------------------------------------------- hooks

static bool hook_match(const BinderHook* e, const BinderHook* key) {
    if (u32(e->obj.addr) != u32(key->obj.addr)) return false;
    if (u32(e->memfn) != u32(key->memfn)) return false;
    if (u32(e->this_adj) == u32(key->this_adj)) return true;
    return u32(key->memfn) == 0;
}

static BinderHook* hooks_end(Binder* self) {
    return binder_hooks(self) + u32(self->hook_count);
}

// @gow1 002e0e50 @gow2 0033e430
u32 binder_hooks_contains(Binder* self, const BinderHook* key) {
    BinderHook* cur = binder_hooks(self);
    BinderHook* end = hooks_end(self);
    for (; cur != end; ++cur) {
        if (hook_match(cur, key)) break;
    }
    u32 x = u32(addr_of(end)) ^ u32(addr_of(cur));
    s32 sign = s32(x) >> 31;
    return u32(sign - (sign ^ s32(x))) >> 31;
}

// @gow1 002e0ee0 @gow2 0033e4c0
void binder_hooks_erase(Binder* self, const BinderHook* key) {
    BinderHook* begin = binder_hooks(self);
    BinderHook* end = hooks_end(self);
    if (begin == end) return;
    BinderHook* cur = begin;
    for (; cur != end; ++cur) {
        if (hook_match(cur, key)) break;
    }
    if (cur == end) return;
    if (u32(addr_of(begin)) > u32(addr_of(cur))) return;
    if (u32(addr_of(end)) <= u32(addr_of(cur))) return;
    BinderHook* last = end - 1;
    if (cur < last) {
        do {
            BinderHook* next = cur + 1;
            cur->obj = next->obj;
            cur->memfn = u32(next->memfn);
            cur->this_adj = u32(next->this_adj);
            cur = next;
        } while (cur < hooks_end(self) - 1);
    }
    self->hook_count = u32(self->hook_count) - 1;
}

// @gow1 002e0fd0 @gow2 0033e5b0
void binder_hooks_insert(Binder* self, const BinderHook* key) {
    BinderHook* begin = binder_hooks(self);
    BinderHook* end = hooks_end(self);
    for (BinderHook* cur = begin; cur != end; ++cur) {
        if (u32(cur->obj.addr) != u32(key->obj.addr)) continue;
        if (u32(cur->memfn) != u32(key->memfn)) continue;
        if (u32(cur->this_adj) == u32(key->this_adj)) return;
        if (u32(key->memfn) == 0) return;
    }
    BinderHook* slot = hooks_end(self);
    slot->obj = nullptr;
    slot->memfn = 0;
    slot->this_adj = 0;
    slot->memfn = u32(key->memfn);
    slot->this_adj = u32(key->this_adj);
    slot->obj = key->obj.get();
    self->hook_count = u32(self->hook_count) + 1;
}

// ---------------------------------------------------------------------------------------------- construct

static BinderTimedNode* buy_timed_head() {
    auto* h = static_cast<BinderTimedNode*>(mem::alloc_aligned(sizeof(BinderTimedNode), 8));
    h->left = nullptr;
    h->parent = nullptr;
    h->right = nullptr;
    h->color = 1;
    h->isnil = 1;
    h->left = h;
    h->parent = h;
    h->right = h;
    return h;
}

static void tree_head_init(TreeHead* t) {
    BinderTimedNode* h = buy_timed_head();
    t->head = h;
    t->size = 0;
}

// @gow1 002e10a0 @gow2 0033e680 @gow1 002e1234 @gow2 0033e814
void binder_construct(Binder* self, void* server) {
    self->server = server;
    tree_head_init(&self->timed_a);
    self->flag_10 = 0;
    tree_head_init(&self->timed_b);

    auto* tag = static_cast<BinderTag*>(mem::alloc(sizeof(BinderTag)));
    binder_tag_construct(tag);
    tag->vt = &g_binder_tag_vt;
    tag->payload = 0xdeaddead;
    self->tag.px = tag;
    self->tag.pn = nullptr;

    auto* pn = static_cast<SharedCountPtr*>(mem::alloc(sizeof(SharedCountPtr)));
    pn->vt = &render::g_shared_count_base_vt;
    pn->vt = &g_binder_tag_count_vt;
    pn->use_count = 1;
    pn->weak_count = 1;
    pn->px = tag;
    self->tag.pn = pn;

    self->hook_count = 0;
}

// ---------------------------------------------------------------------------------------------- apply helpers

static bool target_skip(ApplyTarget* t) {
    void* src = t->flag_src.get();
    if (!src) return true;
    return (u32(*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(src) + 4)) & 2) != 0;
}

static void pack_ctx_keys(u8 out[32], void* ctx_a, void* ctx_b) {
    std::memcpy(out, ctx_a, 16);
    std::memcpy(out + 16, ctx_b, 16);
}

static bool run_pred(ApplyTarget* t, void* pred_base) {
    // condition word at pred_base+0x14; if set, vt->pred(t, pred_base) must succeed
    if (*reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(pred_base) + 0x14) == 0) return true;
    return t->vt->pred(t, pred_base) != 0;
}

static void try_apply_target(Binder* binder, ApplyTarget* target, PropEntry* prop,
                             void* ctx_a, void* ctx_b, void* pred_ctx) {
    if (target_skip(target)) return;
    u8 ok = 1;
    if (prop_pred_b_active(prop)) {
        if (!run_pred(target, prop_pred_b(prop))) return;
    }
    if (pred_ctx && *reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(pred_ctx) + 0x14) != 0) {
        ok = u8(target->vt->pred(target, pred_ctx) != 0);
    }
    if (!ok) return;
    u8 keys[32];
    pack_ctx_keys(keys, ctx_a, ctx_b);
    target->vt->apply(target, binder->server.get(), prop, keys);
}

// @gow1 002e0c80 @gow2 0033e260
void binder_try_apply(void* server_holder, ApplyTarget* target, PropEntry* prop,
                      void* ctx_a, void* ctx_b, void* pred_ctx) {
    try_apply_target(static_cast<Binder*>(server_holder), target, prop, ctx_a, ctx_b, pred_ctx);
}

// ---------------------------------------------------------------------------------------------- dispatch

// same GCC member-pointer convention as render::MemberDelegate (odd = vtable byte offset|1)
static u32 call_hook(BinderHook* e, u64* key16, PropEntry* prop, void* ctx_a, void* ctx_b) {
    void* obj = ptr<u8>(u32(e->obj.addr) + u32(e->this_adj));
    const u32 fn = u32(e->memfn);
    using HookFn = u32 (*)(void*, u64*, PropEntry*, void*, void*);
    HookFn call;
    if (fn & 1) call = ptr<const HookFn>(u32(*static_cast<be<u32>*>(obj)))[(fn - 1) / 4];
    else call = *ptr<const HookFn>(fn);
    return call(obj, key16, prop, ctx_a, ctx_b);
}

static ServerKeyNode* server_map_head(void* server) {
    auto* tree = reinterpret_cast<TreeHead*>(reinterpret_cast<u8*>(server) + 0x50);
    return static_cast<ServerKeyNode*>(tree->head.get());
}

static ServerKeyNode* key_node_next(ServerKeyNode* n) {
    if (n->isnil) return n;
    if (!n->right->isnil) {
        n = n->right.get();
        while (!n->left->isnil) n = n->left.get();
        return n;
    }
    ServerKeyNode* p = n->parent.get();
    while (!p->isnil && n == p->right.get()) {
        n = p;
        p = p->parent.get();
    }
    return p;
}

static int cmp_u64_pair(u64 a0, u64 a1, u64 b0, u64 b1) {
    if (a0 < b0) return -1;
    if (a0 > b0) return 1;
    if (a1 < b1) return -1;
    if (a1 > b1) return 1;
    return 0;
}

static ServerKeyNode* lower_bound_key(ServerKeyNode* head, u64 k0, u64 k1) {
    ServerKeyNode* where = head;
    for (ServerKeyNode* n = head->parent.get(); !n->isnil;) {
        int c = cmp_u64_pair(u64(n->key0), u64(n->key1), k0, k1);
        // tree orders by key; walk left while node key >= query (Dinkumware lower_bound)
        if (c >= 0) {
            where = n;
            n = n->left.get();
        } else {
            n = n->right.get();
        }
    }
    return where;
}

// @gow1 002e13c8 @gow2 0033e9a8
void binder_dispatch_key(Binder* self, u64* key16, PropEntry* prop,
                         void* ctx_a, void* ctx_b, void* pred_ctx) {
    u32 flags = 0;
    BinderHook* begin = binder_hooks(self);
    BinderHook* end = hooks_end(self);
    for (BinderHook* e = begin; e != end; ++e) {
        flags |= call_hook(e, key16, prop, ctx_a, ctx_b);
        if (flags & 2) break;
    }
    if (flags & 1) return;

    if (assets::id_is_instance(reinterpret_cast<const assets::ComponentId*>(key16))) {
        u8 key_local[16];
        std::memcpy(key_local, key16, 16);
        auto* hit = reinterpret_cast<ApplyTarget*>(
            assets::server_find_instance(static_cast<assets::ComponentServer*>(self->server.get()),
                                          reinterpret_cast<const assets::ComponentId*>(key_local)));
        if (!hit) return;
        try_apply_target(self, hit, prop, ctx_a, ctx_b, pred_ctx);
        return;
    }

    void* server = self->server.get();
    ServerKeyNode* head = server_map_head(server);
    u64 k0 = key16[0];
    u64 k1 = key16[1];
    ServerKeyNode* n = lower_bound_key(head, k0, k1);
    if (n == head || cmp_u64_pair(u64(n->key0), u64(n->key1), k0, k1) != 0) return;

    for (;;) {
        if (n == head) return;
        if (u64(n->key0) != k0 || u64(n->key1) != k1) return;
        if (ApplyTarget* t = n->target.get())
            try_apply_target(self, t, prop, ctx_a, ctx_b, pred_ctx);
        n = key_node_next(n);
    }
}

// ---------------------------------------------------------------------------------------------- key map (host+0x34)

// maps used by GameObject-side hosts: TreeHead-like with head pointer at +8, ServerKeyNode isnil@+0x29
static ServerKeyNode* keymap_head(void* map) {
    return *reinterpret_cast<bep<ServerKeyNode>*>(reinterpret_cast<u8*>(map) + 8);
}

static ServerKeyNode* keymap_lower_bound(ServerKeyNode* head, u64 k0, u64 k1) {
    ServerKeyNode* where = head;
    for (ServerKeyNode* n = head->parent.get(); !n->isnil;) {
        // walk left while query <= node key
        if (k0 < u64(n->key0) || (k0 == u64(n->key0) && k1 <= u64(n->key1))) {
            where = n;
            n = n->left.get();
        } else {
            n = n->right.get();
        }
    }
    return where;
}

// @gow1 002e5400 @gow2 003429e0 @gow1 002e54d4 @gow2 00342ab4
ApplyTarget* keymap_find(void* map, u64* key16) {
    ServerKeyNode* head = keymap_head(map);
    u64 k0 = key16[0];
    u64 k1 = key16[1];
    ServerKeyNode* n = keymap_lower_bound(head, k0, k1);
    if (n == head) return nullptr;
    if (u64(n->key0) != k0 || u64(n->key1) != k1) return nullptr;
    return n->target.get();
}

static ServerKeyNode* sk_min(ServerKeyNode* n) {
    while (!n->left->isnil) n = n->left.get();
    return n;
}
static ServerKeyNode* sk_max(ServerKeyNode* n) {
    while (!n->right->isnil) n = n->right.get();
    return n;
}

static void sk_transplant(ServerKeyNode* head, ServerKeyNode* u, ServerKeyNode* v) {
    if (u == head->parent.get()) head->parent = v;
    else if (u == u->parent->left.get()) u->parent->left = v;
    else u->parent->right = v;
    v->parent = u->parent;
}

static void sk_left_rotate(ServerKeyNode* head, ServerKeyNode* x) {
    ServerKeyNode* y = x->right.get();
    x->right = y->left;
    if (!y->left->isnil) y->left->parent = x;
    y->parent = x->parent;
    if (x == head->parent.get()) head->parent = y;
    else if (x == x->parent->left.get()) x->parent->left = y;
    else x->parent->right = y;
    y->left = x;
    x->parent = y;
}

static void sk_right_rotate(ServerKeyNode* head, ServerKeyNode* x) {
    ServerKeyNode* y = x->left.get();
    x->left = y->right;
    if (!y->right->isnil) y->right->parent = x;
    y->parent = x->parent;
    if (x == head->parent.get()) head->parent = y;
    else if (x == x->parent->right.get()) x->parent->right = y;
    else x->parent->left = y;
    y->right = x;
    x->parent = y;
}

static void sk_erase_fixup(ServerKeyNode* head, ServerKeyNode* x) {
    while (x != head->parent.get() && x->color != 0) {
        if (x == x->parent->left.get()) {
            ServerKeyNode* w = x->parent->right.get();
            if (w->color == 0) {
                w->color = 1;
                x->parent->color = 0;
                sk_left_rotate(head, x->parent.get());
                w = x->parent->right.get();
            }
            if (w->left->color != 0 && w->right->color != 0) {
                w->color = 0;
                x = x->parent.get();
            } else {
                if (w->right->color != 0) {
                    w->left->color = 1;
                    w->color = 0;
                    sk_right_rotate(head, w);
                    w = x->parent->right.get();
                }
                w->color = x->parent->color;
                x->parent->color = 1;
                w->right->color = 1;
                sk_left_rotate(head, x->parent.get());
                x = head->parent.get();
            }
        } else {
            ServerKeyNode* w = x->parent->left.get();
            if (w->color == 0) {
                w->color = 1;
                x->parent->color = 0;
                sk_right_rotate(head, x->parent.get());
                w = x->parent->left.get();
            }
            if (w->right->color != 0 && w->left->color != 0) {
                w->color = 0;
                x = x->parent.get();
            } else {
                if (w->left->color != 0) {
                    w->right->color = 1;
                    w->color = 0;
                    sk_left_rotate(head, w);
                    w = x->parent->left.get();
                }
                w->color = x->parent->color;
                x->parent->color = 1;
                w->left->color = 1;
                sk_right_rotate(head, x->parent.get());
                x = head->parent.get();
            }
        }
    }
    x->color = 1;
}

static void sk_erase_node(void* map, ServerKeyNode* z) {
    ServerKeyNode* head = keymap_head(map);
    auto* sizep = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(map) + 0xc);
    ServerKeyNode* y = z;
    u8 y_orig = y->color;
    ServerKeyNode* x;
    if (z->left->isnil) {
        x = z->right.get();
        sk_transplant(head, z, z->right.get());
    } else if (z->right->isnil) {
        x = z->left.get();
        sk_transplant(head, z, z->left.get());
    } else {
        y = sk_min(z->right.get());
        y_orig = y->color;
        x = y->right.get();
        if (y->parent.get() == z) {
            x->parent = y;
        } else {
            sk_transplant(head, y, y->right.get());
            y->right = z->right;
            y->right->parent = y;
        }
        sk_transplant(head, z, y);
        y->left = z->left;
        y->left->parent = y;
        y->color = z->color;
    }
    if (head->left.get() == z) head->left = head->parent->isnil ? head : sk_min(head->parent.get());
    if (head->right.get() == z) head->right = head->parent->isnil ? head : sk_max(head->parent.get());
    *sizep = u32(*sizep) - 1;
    if (y_orig != 0) sk_erase_fixup(head, x);
    mem::free_checked(z);
}

// @gow1 002e57c0 @gow2 00342da0
void keymap_erase(void* map, u64* key16) {
    ServerKeyNode* head = keymap_head(map);
    u64 k0 = key16[0];
    u64 k1 = key16[1];
    ServerKeyNode* n = keymap_lower_bound(head, k0, k1);
    if (n == head || u64(n->key0) != k0 || u64(n->key1) != k1) return;
    sk_erase_node(map, n);
}

static void sk_insert_fixup(ServerKeyNode* head, ServerKeyNode* n) {
    while (n->parent->color == 0) {
        ServerKeyNode* pp = n->parent->parent.get();
        if (n->parent.get() == pp->left.get()) {
            ServerKeyNode* w = pp->right.get();
            if (w->color == 0) {
                n->parent->color = 1;
                w->color = 1;
                pp->color = 0;
                n = pp;
            } else {
                if (n == n->parent->right.get()) {
                    n = n->parent.get();
                    sk_left_rotate(head, n);
                }
                n->parent->color = 1;
                n->parent->parent->color = 0;
                sk_right_rotate(head, n->parent->parent.get());
            }
        } else {
            ServerKeyNode* w = pp->left.get();
            if (w->color == 0) {
                n->parent->color = 1;
                w->color = 1;
                pp->color = 0;
                n = pp;
            } else {
                if (n == n->parent->left.get()) {
                    n = n->parent.get();
                    sk_right_rotate(head, n);
                }
                n->parent->color = 1;
                n->parent->parent->color = 0;
                sk_left_rotate(head, n->parent->parent.get());
            }
        }
    }
    head->parent->color = 1;
}

// @gow1 00437ea8 @gow2 00480ad8  the key map's _Insert(addleft, where, val): a new red node under `where` (its left child
// when addleft), the size checked first (length_error "map/set<T> too long" at max_size - 1), the tree
// rebalanced; the new node is returned
static ServerKeyNode* sk_insert_node(void* map, bool addleft, ServerKeyNode* where, u64 k0, u64 k1, void* target) {
    ServerKeyNode* head = keymap_head(map);
    auto* sizep = reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(map) + 0xc);
    if (u32(*sizep) >= 0x0aaaaaa9u) ps3std::throw_length_error("map/set<T> too long");
    auto* node = static_cast<ServerKeyNode*>(mem::alloc_aligned(sizeof(ServerKeyNode), 8));
    std::memset(node, 0, sizeof(ServerKeyNode));
    node->left = head;
    node->parent = where;
    node->right = head;
    node->key0 = k0;
    node->key1 = k1;
    node->target = static_cast<ApplyTarget*>(target);
    node->color = 0;
    node->isnil = 0;
    *sizep = u32(*sizep) + 1;
    if (where == head) {
        head->parent = node;
        head->left = node;
        head->right = node;
    } else if (addleft) {
        where->left = node;
        if (where == head->left.get()) head->left = node;
    } else {
        where->right = node;
        if (where == head->right.get()) head->right = node;
    }
    sk_insert_fixup(head, node);
    return node;
}

static ServerKeyNode* sk_predecessor(ServerKeyNode* head, ServerKeyNode* where) {
    if (where->isnil) return where;
    if (!where->left->isnil) {
        ServerKeyNode* n = where->left.get();
        while (!n->right->isnil) n = n->right.get();
        return n;
    }
    ServerKeyNode* p = where->parent.get();
    ServerKeyNode* cur = where;
    while (!p->isnil && cur == p->left.get()) {
        cur = p;
        p = p->parent.get();
    }
    return p;
}

// @gow1 002e55ac @gow2 00342b8c
void keymap_insert_if(void* host, void* item) {
    if (!item) return;
    auto* h = static_cast<KeyMapHost*>(host);
    if (!h->vt || !h->vt->accept(h, item)) return;

    u64 k0 = u64(*reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(item) + 0x28));
    u64 k1 = u64(*reinterpret_cast<be<u64>*>(reinterpret_cast<u8*>(item) + 0x30));

    ServerKeyNode* head = keymap_head(host);
    ServerKeyNode* where = head;
    bool addleft = true;
    for (ServerKeyNode* n = head->parent.get(); !n->isnil;) {
        where = n;
        addleft = (k0 < u64(n->key0)) || (k0 == u64(n->key0) && k1 < u64(n->key1));
        n = addleft ? n->left.get() : n->right.get();
    }

    if (addleft) {
        if (where == head->left.get()) {
            sk_insert_node(host, true, where, k0, k1, item);
            return;
        }
        ServerKeyNode* pred = sk_predecessor(head, where);
        if (!pred->isnil && u64(pred->key0) == k0 && u64(pred->key1) == k1) return;
    } else {
        if (!where->isnil && u64(where->key0) == k0 && u64(where->key1) == k1) return;
    }
    sk_insert_node(host, addleft, where, k0, k1, item);
}

}  // namespace gowc::component
