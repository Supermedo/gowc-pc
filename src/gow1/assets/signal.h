// SuperMedo God of War Collection PC - decompiled GOW1: boost::signals (v1) code in the assets range
// (0x2c868c-0x2ce058): connections, the connection lists event slots keep, and the named slot map a signal
// holds (std::map<stored_group, std::list<connection_slot_pair>>, Dinkumware layout).
// The connection assigns 0x2c8a60 / 0x2c8e30 / 0x2c8ff8 and add_bound_object 0x2c92f4 are in
// signal_connection.cpp; the rest of the two std::list classes in signal_list_b.cpp.
#pragma once
#include "gow1/assets/shared_handle.h"
#include "gow1/render/shared_count.h"

namespace gowc::assets {

// boost::any (its content's vt: 0 dtor, 1 deleting dtor, 2 clone)
struct AnyHolder;
struct AnyHolderVt {
    void (*dtor)(AnyHolder* self);                  // 0x00
    void (*destroy)(AnyHolder* self);               // 0x04
    AnyHolder* (*clone)(const AnyHolder* self);     // 0x08
};
struct AnyHolder {
    bep<const AnyHolderVt> vt;
};
struct Any {
    bep<AnyHolder> content;
};

// a boost::function: its manager (op 0 clones `in` into `out`, op 1 destroys `out`) and the functor
struct FunctionManagerVt {
    void (*manage)(const void* in, void* out, s32 op);   // 0x00
};
struct SignalFunction {
    bep<const FunctionManagerVt> manager;   // 0x00
    u8 functor[0x10];                       // 0x04 (+0x10: the slot map's comparator byte)
};
GOWC_SIZE(SignalFunction, 0x14);

// basic_connection (a connection's px): the signal's disconnect callback and the bound objects
struct BoundObjectNode {
    bep<BoundObjectNode> next;                   // 0x00
    bep<BoundObjectNode> prev;                   // 0x04
    bep<void> obj;                               // 0x08
    bep<void> data;                              // 0x0c
    bfn<void(void* obj, void* data)> disconnect; // 0x10
};
GOWC_SIZE(BoundObjectNode, 0x14);
struct ConnectionBody {
    bep<void> signal;                                        // 0x00
    bep<void> signal_data;                                   // 0x04
    bfn<void(void* signal, void* data)> signal_disconnect;   // 0x08 cleared by the first disconnect
    u8 blocked;                                              // 0x0c
    u8 _0d[3];
    u8 bound_alloc[4];                                       // 0x10 std::list<bound_object>
    bep<BoundObjectNode> bound_head;                         // 0x14
    be<u32> bound_size;                                      // 0x18
};
GOWC_OFFSET(ConnectionBody, bound_head, 0x14);

// a bound_object as a list<bound_object> node (+8) holds it
struct BoundValue {
    be<u32> obj;          // 0x00 the trackable
    be<u32> data;         // 0x04 its iterator
    be<u32> disconnect;   // 0x08 the callback
};
GOWC_SIZE(BoundValue, 0x0c);

// a connection is a SharedHandle {px = ConnectionBody, pn, flag0 = controlling}

// std::list<connection> (+ a "clearing" flag), as event slots keep it
struct ConnectionNode {
    bep<ConnectionNode> next;   // 0x00
    bep<ConnectionNode> prev;   // 0x04
    SharedHandle conn;          // 0x08
};
GOWC_SIZE(ConnectionNode, 0x14);
struct ConnectionList {
    u8 alloc[4];                 // 0x00
    bep<ConnectionNode> head;    // 0x04
    be<u32> size;                // 0x08
    u8 clearing;                 // 0x0c set by clear
};
GOWC_OFFSET(ConnectionList, clearing, 0x0c);

// the slot map: groups (stored_group {kind 0 grouped / 1 front / 2 back, the group}) -> slot lists
struct SlotNode {
    bep<SlotNode> next;      // 0x00
    bep<SlotNode> prev;      // 0x04
    SharedHandle conn;       // 0x08
    bep<AnyHolder> slot;     // 0x14
};
GOWC_SIZE(SlotNode, 0x18);
struct StoredGroup {
    be<s32> kind;                    // 0x00
    render::SharedPtr<void> group;   // 0x04
};
GOWC_SIZE(StoredGroup, 0x0c);
struct GroupNode {
    bep<GroupNode> left;        // 0x00
    bep<GroupNode> parent;      // 0x04
    bep<GroupNode> right;       // 0x08
    StoredGroup key;            // 0x0c
    u8 slots_alloc[4];          // 0x18 std::list<connection_slot_pair>
    bep<SlotNode> slots_head;   // 0x1c
    be<u32> slots_size;         // 0x20
    u8 color;                   // 0x24
    u8 isnil;                   // 0x25
    u8 _26[2];
};
GOWC_SIZE(GroupNode, 0x28);
struct Signal {
    SignalFunction compare;   // 0x00 the group comparator
    bep<GroupNode> head;      // 0x14 map sentinel
    be<u32> size;             // 0x18
    bep<GroupNode> back;      // 0x1c the back group
};
GOWC_SIZE(Signal, 0x20);

// what event slots point at (signal_base_impl, 0x2c bytes, held by a shared_ptr)
struct BoundSignal {
    be<s32> call_depth;       // 0x00 calls in progress
    be<u32> flags;            // 0x04 bit 31: a disconnect was delayed, bit 30: clearing (being destroyed)
    Signal signal;            // 0x08 the slot map
    bep<AnyHolder> tracked;   // 0x28 a clone of the tracked object (the combiner)
};
GOWC_SIZE(BoundSignal, 0x2c);

// named_slot_map::iterator (0x10): the group, the end of the groups, the slot in the group's list (only
// meaningful once assigned)
struct SlotIterator {
    bep<GroupNode> group;        // 0x00
    bep<GroupNode> last_group;   // 0x04
    bep<SlotNode> slot;          // 0x08
    u8 slot_assigned;            // 0x0c
    u8 _0d[3];
};
GOWC_SIZE(SlotIterator, 0x10);

// boost::signals::slot<function0<void>>: its shared data (the bound objects and the connection that watches
// them) and the function
struct SlotData {
    u8 bound_objects[0x10];   // 0x00 std::vector<const trackable*>
    SharedHandle watch;       // 0x10 watch_bound_objects
};
GOWC_OFFSET(SlotData, watch, 0x10);
struct Slot {
    render::SharedPtr<SlotData> data;           // 0x00
    bep<const FunctionManagerVt> manager;       // 0x08 the slot function (boost::function0<void>)
    u8 functor[0x0c];                           // 0x0c
};
GOWC_SIZE(Slot, 0x18);

void slot_create_connection(Slot* slot);
// list<bound_object>::_Insert(where, value) (signal_list_b.cpp)
void bound_list_insert_at(ConnectionList* list, ConnectionNode* where, const BoundValue* v);   // 0x41f260                            // 0x2cd708 (signal_slot.cpp)

void signal_connection_disconnect(SharedHandle* c);                 // 0x2c868c
void signal_connection_destruct(SharedHandle* c);                   // 0x2c8858 / 0x2c895c
void signal_copy_construct(Signal* dst, const SignalFunction* src); // 0x2c9c30 / 0x2c9df8
void signal_clear(Signal* s);                                       // 0x2c96c4
void signal_shared_ptr_release(render::SharedPtr<void>* p);         // 0x2ccba4 / 0x2ccc90
void signal_make_bound_shared(render::SharedPtr<BoundSignal>* out, const SignalFunction* compare,
                              const Any* tracked);                  // 0x2cd354 / 0x2cd52c
void signal_connection_list_clear(ConnectionList* list);            // 0x2cdd58 / 0x2cdeb0
void connection_ptr_reset(render::SharedPtr<ConnectionBody>* p, ConnectionBody* body);   // 0x2c91b8

// connecting a slot (signal_connect.cpp)
void scoped_connection_destruct(SharedHandle* c);                   // 0x2c8be8
u8 group_compare(const Signal* s, const StoredGroup* a, const StoredGroup* b);   // 0x422568 (by-value args)
SlotIterator* named_slot_map_insert(SlotIterator* it, Signal* s, const StoredGroup* name,
                                    const SharedHandle* con, const Any* slot, s32 at);   // 0x2c9fc0
void slot_disconnected(void* signal, void* data);                   // 0x2cbf3c
void named_slot_map_erase(Signal* s, SlotIterator* it);             // 0x2c95e0
// the group map (std::map<stored_group, list<connection_slot_pair>>): _Erase 0x421498, operator[] 0x424d90
// (returns the group's slot list, at GroupNode+0x18; insert(hint, value) 0x423918 is file-local)
void group_map_erase_subtree(Signal* s, GroupNode* subtree);
void* group_map_subscript(Signal* s, const StoredGroup* key);
void group_map_destruct(Signal* s);                                 // 0x426748
GroupNode* group_map_erase(Signal* s, GroupNode* where);            // 0x425928 (returns the next group)
void named_slot_map_remove_disconnected(Signal* s);                 // 0x2cb5c0
// iteration over every slot of every group: begin 0x2c94c8, end 0x2c93b8 (++ and == are inlined)
SlotIterator* named_slot_map_begin(SlotIterator* it, Signal* s);
SlotIterator* named_slot_map_end(SlotIterator* it, Signal* s);
void slot_iterator_increment(SlotIterator* it);
bool slot_iterator_equal(const SlotIterator* a, const SlotIterator* b);
SlotIterator* slot_find_callable(SlotIterator* out, SlotIterator* first, const SlotIterator* last);   // 0x406978
// 0x406e68 signal1<bool, T1, last_value<bool>>::operator()(a1) (the signal object is its impl shared_ptr)
bool signal1_call_bool(const render::SharedPtr<BoundSignal>* signal, u32 a1);
// signal_base_impl: disconnect_all_slots 0x2cc03c, num_slots 0x2cc3dc, empty 0x2cc674
void bound_signal_disconnect_all(BoundSignal* b);
u32 bound_signal_num_slots(BoundSignal* b);
bool bound_signal_empty(BoundSignal* b);
void named_slot_map_disconnect_group(Signal* s, const StoredGroup* name);   // 0x2cb8b8
// signal_base_impl (BoundSignal): constructor 0x2cbe60, remove_disconnected_slots 0x2cbe08, disconnect(group)
// 0x2cbe34; call_notification {shared_ptr<impl>}: constructor 0x2cbef8 / 0x2cbff8 (call_depth + 1),
// destructor 0x2cc92c / 0x2cca68 (the last call cleans up a delayed disconnect)
void bound_signal_construct(BoundSignal* b, const SignalFunction* compare, const Any* tracked);
void bound_signal_remove_disconnected(BoundSignal* b);
void bound_signal_disconnect_group(BoundSignal* b, const StoredGroup* name);
void call_notification_construct(render::SharedPtr<BoundSignal>* self, const render::SharedPtr<BoundSignal>* impl);
void call_notification_destruct(render::SharedPtr<BoundSignal>* self);
// ~signal_base_impl (0x2cd1ac / 0x2cd280): marked clearing, the tracked any, the group map, the comparator
void bound_signal_destruct(BoundSignal* b);
SharedHandle* signal_connect_slot(SharedHandle* out, BoundSignal* impl, const Any* slot,
                                  const StoredGroup* name, const render::SharedPtr<SlotData>* data,
                                  s32 at);                          // 0x2ccd7c
SharedHandle* signal_connect(SharedHandle* out, const render::SharedPtr<BoundSignal>* signal,
                             const Slot* slot, s32 at);             // 0x4064b8 (at: 0 back, 1 front)

}  // namespace gowc::assets
