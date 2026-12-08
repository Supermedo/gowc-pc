// SuperMedo God of War Collection PC - decompiled GOW1: boost::signals connections and the connection
// lists event slots keep (see signal.h).
#include "gow1/assets/signal.h"

#include "gow1/mem/heap.h"

namespace gowc::assets {

// @gow1 002c868c @gow2 0032bf9c  connection::disconnect(): the signal's disconnect callback (once), then every bound
// object's, the body kept alive meanwhile
void signal_connection_disconnect(SharedHandle* c) {
    auto* body = static_cast<ConnectionBody*>(c->px.get());
    if (!body || !body->signal_disconnect) return;
    render::SharedCount* pn = c->pn.get();
    if (pn) render::shared_add_ref(pn);
    auto* cb = body->signal_disconnect.get();
    body->signal_disconnect = nullptr;
    cb(body->signal.get(), body->signal_data.get());
    for (BoundObjectNode* n = body->bound_head->next.get(); n != body->bound_head.get(); n = n->next.get())
        n->disconnect(n->obj.get(), n->data.get());
    if (pn) render::shared_release(pn);
}

// @gow1 002c8858 @gow2 0032c168 @gow1 002c895c @gow2 0032c26c  ~connection: a controlling connection disconnects, then the body is let go
void signal_connection_destruct(SharedHandle* c) {
    if (c->flag0) signal_connection_disconnect(c);
    if (render::SharedCount* pn = c->pn.get()) render::shared_release(pn);
}

// @gow1 002cdd58 @gow2 00331668 @gow1 002cdeb0 @gow2 003317c0  destroy every connection of the list (flagged as clearing first), then
// its sentinel
void signal_connection_list_clear(ConnectionList* list) {
    list->clearing = 1;
    list->size = 0;
    ConnectionNode* head = list->head.get();
    ConnectionNode* n = head->next.get();
    head->prev = head;
    head->next = head;
    while (n != list->head.get()) {
        ConnectionNode* next = n->next.get();
        signal_connection_destruct(&n->conn);
        mem::free_checked(n);
        n = next;
    }
    mem::free_checked(list->head.get());
    list->head = nullptr;
}

// ---- sp_counted_impl_p<basic_connection> (vtable 0x4d99d8): the count block of a connection's body

namespace {

// @gow1 0041e59c @gow2 0046d4d4
void connection_count_dtor(render::SharedCount* self) { self->vt = &render::g_shared_count_base_vt; }
// @gow1 0041e37c @gow2 0046d2b4
void connection_count_destroy_self(render::SharedCount* self) {
    self->vt = &render::g_shared_count_base_vt;
    mem::free_checked(self);
}
// @gow1 0041ec88 @gow2 0046dbc0  dispose: delete the body (its bound-object list freed first)
void connection_count_dispose(render::SharedCount* self) {
    auto* body = static_cast<ConnectionBody*>(static_cast<render::SharedCountPtr*>(self)->px.get());
    if (!body) return;
    BoundObjectNode* h = body->bound_head.get();
    body->bound_size = 0;
    BoundObjectNode* n = h->next.get();
    h->next = h;
    body->bound_head->prev = body->bound_head;
    while (n != body->bound_head.get()) {
        BoundObjectNode* next = n->next.get();
        mem::free_checked(n);
        n = next;
    }
    mem::free_checked(n);   // the sentinel
    body->bound_head = nullptr;
    mem::free_checked(body);
}
// (0x3ae190, shared_count.cpp) destroy: delete this
void connection_count_destroy(render::SharedCount* self) {
    if (self) self->vt->destroy_self(self);
}
// @gow1 0041e274 @gow2 0046d1ac
void* connection_count_get_deleter(render::SharedCount*) { return nullptr; }

const render::SharedCountVt g_connection_count_vt = {   // @gow1 004d99d8 @gow2 00518678
    connection_count_dtor, connection_count_destroy_self, connection_count_dispose, connection_count_destroy,
    connection_count_get_deleter,
};

}  // namespace

// @gow1 002c91b8 @gow2 0032cac8  shared_ptr<basic_connection>::reset(body): a new count block (use 1, weak 1), the old
// one let go
void connection_ptr_reset(render::SharedPtr<ConnectionBody>* p, ConnectionBody* body) {
    auto* pn = static_cast<render::SharedCountPtr*>(mem::alloc(0x10));
    pn->vt = &render::g_shared_count_base_vt;
    pn->vt = &g_connection_count_vt;
    render::SharedCount* old = p->pn.get();
    pn->px = body;
    pn->weak_count = 1;
    p->pn = pn;
    p->px = body;
    pn->use_count = 1;
    if (old) render::shared_release(old);
}

// ---- the assignments: copy-and-swap through a temporary, which is then destroyed with
// what this connection held. None of them is called.

// @gow1 002c8a60 @gow2 0032c370  connection::operator=(other): px, pn and the controlling flag swapped in
SharedHandle* connection_assign(SharedHandle* self, const SharedHandle* other) {
    SharedHandle tmp;
    shared_handle_copy(&tmp, other);
    void* px = tmp.px.get();
    render::SharedCount* pn = tmp.pn.get();
    tmp.px = self->px.get();
    tmp.pn = self->pn.get();
    u8 f0 = self->flag0;
    self->pn = pn;
    tmp.flag0 = f0;
    self->px = px;
    self->flag0 = other->flag0;
    signal_connection_destruct(&tmp);
    return self;
}

// @gow1 002c8e30 @gow2 0032c740  scoped_connection::operator=(other): both flags (controlling, released) swapped in too
SharedHandle* scoped_connection_assign(SharedHandle* self, const SharedHandle* other) {
    SharedHandle tmp;
    shared_handle_copy_flags(&tmp, other);
    shared_handle_swap_flags(self, &tmp);
    scoped_connection_destruct(&tmp);
    return self;
}

// @gow1 002c8ff8 @gow2 0032c908  scoped_connection::operator=(const connection&): as above, the new one not released
SharedHandle* scoped_connection_assign_connection(SharedHandle* self, const SharedHandle* other) {
    SharedHandle tmp;
    shared_handle_copy_clear_flag1(&tmp, other);
    shared_handle_swap_flags(self, &tmp);
    scoped_connection_destruct(&tmp);
    return self;
}

// @gow1 002c92f4 @gow2 0032cc04  connection::add_bound_object(b): appended to the body's bound-object list
void connection_add_bound_object(SharedHandle* self, const BoundValue* b) {
    auto* body = static_cast<ConnectionBody*>(self->px.get());
    auto* list = reinterpret_cast<ConnectionList*>(body->bound_alloc);
    bound_list_insert_at(list, reinterpret_cast<ConnectionNode*>(body->bound_head.get()), b);
}

}  // namespace gowc::assets
