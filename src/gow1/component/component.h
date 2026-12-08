// SuperMedo God of War Collection PC - decompiled GOW1: the XML-defined component system
// (tumap unit 0x2dec0c–0x2f2df8). A Component holds a shared ComponentType (group/type names and the
// default property tables) plus optional local overrides of those tables, and can emit a <Component>
// TinyXML element.
#pragma once
#include "gowc/types.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3std/string.h"
#include "sdk/ps3std/vector.h"

namespace gowc::xml {
struct TiXmlElement;
struct TiXmlNode;
}

namespace gowc::component {

struct Component;
struct ComponentType;

struct BinderTag;   // binder.h: the message a property carries (PropMessage)

// one property message (0x70 bytes): sent to the component with instance id key0/key1 after `delay`.
// A real C++ type: the strings and the shared_ptr make its copy (0x3ff378), assignment (inlined into
// vector<PropEntry>::operator= 0x435620) and destructor (0x26c1e8) non-trivial. Construct one in game
// memory with placement new (or prop_entry_construct, the 0x26c370 builder).
struct PropEntry {
    be<u32> id;                          // 0x00 the property id
    u8 _04[4];                           // (padding, never copied)
    be<u64> key0;                        // 0x08 the target's instance id (hi); copied as 16 bytes
    be<u64> key1;                        // 0x10 (lo)
    u8 origin[0x10];                     // 0x18 the id as authored (a ComponentId; bind_keys_in resolves
                                         //      key0/key1 from it)
    be<f32> delay;                       // 0x28 seconds after the server time
    be<s32> flag;                        // 0x2c 999 = apply at once; the timed map's second key
    ps3std::string condition;            // 0x30 empty = unconditional, else the target's slot 0x20 decides
    ps3std::string condition_b;          // 0x4c a second condition (checked when non-empty)
    render::SharedPtr<BinderTag> tag;    // 0x68 the message (slot 0x10 yields its id)

    PropEntry(const PropEntry& o);             // 0x3ff378
    PropEntry& operator=(const PropEntry& o);  // inlined (0x435620)
    ~PropEntry();                              // 0x26c1e8
};
GOWC_OFFSET(PropEntry, key0, 0x08);
GOWC_OFFSET(PropEntry, origin, 0x18);
GOWC_OFFSET(PropEntry, delay, 0x28);
GOWC_OFFSET(PropEntry, condition, 0x30);
GOWC_OFFSET(PropEntry, condition_b, 0x4c);
GOWC_OFFSET(PropEntry, tag, 0x68);
GOWC_SIZE(PropEntry, 0x70);

// 0x26c370: PropEntry(id, key, message, delay, flag, condition, condition_b) built at `self`; the key
// goes into both key0/key1 and origin
void prop_entry_construct(PropEntry* self, u32 id, const be<u64>* key, const render::SharedPtr<BinderTag>* msg,
                          f64 delay, s32 flag, const ps3std::string* condition,
                          const ps3std::string* condition_b);
void prop_entry_destruct(PropEntry* self);   // 0x26c1e8
// vector<PropEntry>::operator= (0x435620)
ps3std::vector<PropEntry>* prop_vec_assign(ps3std::vector<PropEntry>* d, const ps3std::vector<PropEntry>* s);

// the message the component server hands a type when its components change (0x2d43dc)
struct TypeChangeMessage {
    be<u32> arg;     // 0x00 the caller's word
    be<u32> stamp;   // 0x04 the server host's stamp (its vt slot 6)
    be<u32> one;     // 0x08 1
};

struct ComponentTypeVt {
    void (*dtor)(ComponentType* self);                 // 0x00
    void (*destroy)(ComponentType* self);              // 0x04
    void (*on_change)(ComponentType* self, const TypeChangeMessage* msg, void* body);   // 0x08 body = self+0x38
    void (*after_change)(ComponentType* self);         // 0x0c
    s32 (*sub_kind)(ComponentType* self);              // 0x10 (the game object's find by kind pair)
    s32 (*kind)(ComponentType* self);                  // 0x14
    void* (*slot_18)(ComponentType* self);             // 0x18 clone / materialise
    const char* (*group_name)(ComponentType* self);    // 0x1c
    const char* (*type_name)(ComponentType* self);     // 0x20
};

// the shared type description a Component points at (layout taken from the accessors in this unit)
struct ComponentType {
    bep<const ComponentTypeVt> vt;             // 0x00
    u8 _04[4];
    char name_bytes[1];                        // 0x08 - 0x2def98 returns this address (c-string / SSO union)
};

inline ps3std::vector<PropEntry>* type_groups(ComponentType* t) {
    return reinterpret_cast<ps3std::vector<PropEntry>*>(reinterpret_cast<u8*>(t) + 0x18);
}
inline ps3std::vector<PropEntry>* type_props(ComponentType* t) {
    return reinterpret_cast<ps3std::vector<PropEntry>*>(reinterpret_cast<u8*>(t) + 0x28);
}
inline be<u32>* type_buffer_size(ComponentType* t) {
    return reinterpret_cast<be<u32>*>(reinterpret_cast<u8*>(t) + 0x38);
}

struct ComponentVt {
    void (*dtor)(Component* self);                                                        // 0x00 0x2e0284
    void (*destroy)(Component* self);                                                     // 0x04 0x2e0000
    // joins a server: owner = its game object, id = its instance id (0x2deb00 stores both)
    void (*attach)(Component* self, void* server, void* owner, const u64* id, u32 arg);  // 0x08 0x2deb00
    void (*slot_0c)(Component* self, void* server);                                       // 0x0c 0x2deb18
    void (*detach)(Component* self, void* server);                                        // 0x10 0x2deb1c
    void (*slot_14)(Component* self, void* arg);                                          // 0x14 0x2deb20
    void (*slot_18)(Component* self);                                                     // 0x18 0x2deb24 update
    void (*slot_1c)(Component* self);                                                     // 0x1c 0x2deb28
    u32 (*slot_20)(Component* self, void* pred_arg);                                      // 0x20 0x2deb2c (returns 1)
    void (*rebind)(Component* self);                                                      // 0x24 0x2dfc3c
    xml::TiXmlElement* (*to_xml)(Component* self, void* unused, xml::TiXmlNode* parent); // 0x28 0x2defa8
    const char* (*group_name)(Component* self);                                           // 0x2c 0x2deb34 "Unknown"
    const char* (*type_name)(Component* self);                                            // 0x30 0x2deb3c "Unknown"
};

// the base Component methods (assets/game_object.cpp)
void component_attach(Component* self, void* server, void* owner, const u64* id, u32 arg);   // 0x2deb00
void component_slot_0c(Component* self, void* server);   // 0x2deb18
void component_detach(Component* self, void* server);    // 0x2deb1c
void component_slot_14(Component* self, void* arg);      // 0x2deb20
void component_slot_18(Component* self);                 // 0x2deb24
void component_slot_1c(Component* self);                 // 0x2deb28
u32 component_slot_20(Component* self, void* pred_arg);  // 0x2deb2c
const char* component_group_name(Component* self);       // 0x2deb34
const char* component_type_name(Component* self);        // 0x2deb3c

struct Component {
    bep<const ComponentVt> vt;                     // 0x00
    bep<void> buffer;                              // 0x04 malloc'd scratch (size from the type)
    be<u32> _08;                                   // 0x08 the owner game object (attach)
    u8 _0c[4];
    be<u64> _10;                                   // 0x10 the instance id (attach): hi
    be<u64> _18;                                   // 0x18 lo
    render::SharedPtr<ComponentType> type;         // 0x20 px / 0x24 pn
    render::SharedPtr<ComponentType> type_src;     // 0x28 px / 0x2c pn (initially a second ref to the same type)
    ps3std::vector<PropEntry> groups_local;        // 0x30 overrides type->groups when non-empty
    ps3std::vector<PropEntry> props_local;         // 0x40 overrides type->props when non-empty
};
GOWC_OFFSET(Component, buffer, 0x04);
GOWC_OFFSET(Component, type, 0x20);
GOWC_OFFSET(Component, type_src, 0x28);
GOWC_OFFSET(Component, groups_local, 0x30);
GOWC_OFFSET(Component, props_local, 0x40);
GOWC_SIZE(Component, 0x50);

extern const ComponentVt g_component_vt;   // 0x4d9b50

// true when the vector holds at least one 0x70-byte element (the PS3 check: first!=0 && last-first > 0x6f)
inline bool prop_vector_active(const ps3std::vector<PropEntry>* v) {
    auto* first = v->first.get();
    if (!first) return false;
    return u32(addr_of(v->last.get())) - u32(addr_of(first)) > 0x6f;
}

// bind/eval state (0x2df458 / 0x2dfa28 / 0x2dfb20)
struct BindState {
    bep<void> value_ptr;                 // 0x00
    bep<void> buffer;                    // 0x04
    be<f64> v0;                          // 0x08
    be<f32> v0f;                         // 0x10
    u8 _14[4];
    be<f64> v1;                          // 0x18
    be<f32> v1f;                         // 0x20
    u8 _24[4];
    be<f64> v1_copy;                     // 0x28
    be<f32> v1f_b;                       // 0x30
    bep<void> src_c;                     // 0x34
    bep<void> src_b;                     // 0x38
    render::SharedPtr<u8> buf_owner;     // 0x3c / 0x40 (set by 0x2dfb20)
    u8 _44[4];                           // pad - host/PS3 align to 8 after the f64 fields
};
GOWC_OFFSET(BindState, v0, 0x08);
GOWC_OFFSET(BindState, src_b, 0x38);
GOWC_OFFSET(BindState, buf_owner, 0x3c);
GOWC_SIZE(BindState, 0x48);

ps3std::vector<PropEntry>* component_props(Component* c);    // 0x2df094
ps3std::vector<PropEntry>* component_groups(Component* c);   // 0x2df15c

void component_construct(Component* self, const render::SharedPtr<ComponentType>* type);   // 0x2e0ab4
void component_construct_empty_props(Component* self, const render::SharedPtr<ComponentType>* type); // 0x2e0b98
void component_destruct(Component* self);            // 0x2e0284 / 0x2e04f0
void component_destroy(Component* self);             // 0x2e0000
void component_pull_type_tables(Component* self);    // 0x2e0758
void component_bind_prop_keys(Component* self, void* a, void* b, void* c, u32* filter_id);   // 0x2e0808
void component_ensure_buffer(Component* self);       // 0x2df4a8
bool component_types_differ(Component* self);        // 0x2df434
char* component_type_name_field(Component* self);    // 0x2def98
xml::TiXmlElement* component_to_xml(Component* self, void* unused, xml::TiXmlNode* parent); // 0x2defa8
void component_rebind(Component* self);              // 0x2dfc3c

BindState* bind_state_from_pair(BindState* out, Component* c, void* timed);        // 0x2df458
BindState* bind_state_from_pair_zero(BindState* out, Component* c, void* timed);   // 0x2dfa28
BindState* bind_state_from_pair_alloc(BindState* out, Component* c, void* timed,
                                      u32* size_slot);                              // 0x2dfb20
void* component_owner_field20(void* holder);                                       // 0x2df904
void component_post_prop_message(Component* self, void* server_obj, u32 msg_payload, void* key,
                                 void* ctx_a, f64 delay, s32 flag, void* extra_a, u32 extra_b,
                                 void* ctx_b);                                     // 0x2dfda0

}  // namespace gowc::component
