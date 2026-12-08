// SuperMedo God of War Collection PC - decompiled GOW1: a creature kind's AI state table ("<name>_AI",
// 0x11eec-0x13110): `kinds` arrays of `n` 0x1c-byte states over the animation set, made once and kept in
// the frame of the level that knows the creature (freed with that level).
#include "gow1/engine/anim_swap.h"
#include "gow1/engine/frame_registry.h"
#include "gow1/engine/instance.h"
#include "gow1/engine/object.h"
#include "gow1/mem/heap.h"
#include "gow1/render/shared_count.h"
#include "gow1/vfs/tweak_template.h"
#include "gow1/vfs/variables.h"
#include "gow1/vfs/vfs.h"

#include <cstdio>
#include <cstring>
namespace gowc::foe {   // combat_moves.cpp
void creature_ai_table_destruct(u8* t);   // 0x120fc
void creature_ai_table_delete(u8* t);     // 0x12000
}

namespace gowc::game {
struct CreatureAi;
struct TemplateList;
extern TemplateList g_decision_tree_templates;   // ai_scripts.cpp 0x535138
}

extern "C" {
// not decompiled yet
// the AI instance directories' table (0x4d0e80)
extern gowc::bep<gowc::mem::Pool> g_006d086c;   // the u16 variables' pool (vfs)
}

namespace gowc::engine {
struct FrameTreeNode;
FrameTreeNode* frame_tree_find(FrameTreeNode* n, const char* name);   // 0x1ceab0 actor.cpp
}  // namespace gowc::engine

namespace gowc::game {

// one state (0x1c bytes)
struct CreatureAiState {
    bep<CreatureAi> owner;       // 0x00
    be<u32> anim;                // 0x04 the animation (or group) id; a flagged text variable of 0x18 chars
                                 //      (named names[i], in the Navigation or Bank directory) writes it
    engine::ObjLink list;        // 0x08 its AiInstance nodes
    be<s32> index;               // 0x10 the group's word +4, or the animation's index (-1 none)
    be<s32> count;               // 0x14 the group's count, or 1 when an animation was found
    be<u16> instance;            // 0x18 the "Instance" variable of its _ACT directories
    u8 _1a[2];
};
GOWC_SIZE(CreatureAiState, 0x1c);

// an instance made by an _ACT directory's "Create Instance" (0x20 bytes, pool 0x535144)
struct AiInstance {
    engine::ObjLink link;   // 0x00 on the state's list
    be<u16> instance;       // 0x08
    be<u16> act;            // 0x0a the _ACT number
    be<u32> _0c;            // 0x0c 0
    be<u32> _10;
    be<u16> _14;            // 0x14 0
    be<s16> _16;            // 0x16 -1
    be<u16> _18;            // 0x18 0
    u8 _1a;
    u8 _1b;                 // 0x1b 0
    u8 _1c[4];
};
GOWC_SIZE(AiInstance, 0x20);

struct CreatureAi {
    bep<const void> vt;               // 0x00 0x4d0e70
    be<u32> anims;                    // 0x04 the animation player's set (+0x1c)
    bep<CreatureAiState> states[4];   // 0x08 one array per kind
    bep<mem::Pool> pool;              // 0x18 the arrays' pool (the last one asked for)
    bep<const char> names;            // 0x1c the states' names, 0x24 chars each ("ANIStand" first)
    be<s32> n;                        // 0x20 states per kind
    be<s32> kinds;                    // 0x24
    char name[0x18];                  // 0x28 the creature's name
};
GOWC_SIZE(CreatureAi, 0x40);

namespace {
using VFn = void (*)();
const VFn k_creature_ai_vt[] = {reinterpret_cast<VFn>(foe::creature_ai_table_destruct), reinterpret_cast<VFn>(foe::creature_ai_table_delete)};   // @gow1 004d0e70
// the deleter's one slot (0x11d08, a copy of sp_counted_base::destroy in render/shared_count.cpp): delete the block
void ai_deleter_destroy(render::SharedCount* c) {
    if (c) c->vt->destroy_self(c);
}
// the record the level's +0x7c ring keeps: {fn, arg}; the level's destructor (world_level_dtor) calls fn(arg).
// On the PS3 fn is the OPD 0x4dab90 (ai_deleter_destroy); in the port the word holds the function itself, as
// for every other +0x7c record (s53: it held a table address, so the level unload jumped into .rdata).
struct AiDeleter {
    bfn<void(render::SharedCount*)> fn;   // @gow1 004dab90
    bep<CreatureAi> table;
};
}  // namespace

bep<mem::Pool> g_creature_ai_pool;   // @gow1 00535148 @gow2-twin 00575204
bep<mem::Pool> g_ai_instance_pool;   // @gow1 00535144

namespace {
extern const vfs::InstanceDirVt k_ai_instance_dir_vt;

// @gow1 0034d40c  (destructor) as any instance directory's, its own table put back first
void ai_instance_dir_destruct(vfs::Object* o) {
    static_cast<vfs::InstanceDir*>(o)->vt = &k_ai_instance_dir_vt;
    vfs::instance_dir_destruct(o);
}

// @gow1 0034d6f4  destructed and its block back to its pool
void ai_instance_dir_destroy(vfs::Object* o) {
    static_cast<vfs::InstanceDir*>(o)->vt = &k_ai_instance_dir_vt;
    vfs::instance_dir_destroy(o);
}

// @gow1 0034d05c  slot 0x2c: nothing (an AI instance directory takes no value of its own when loaded)
void ai_instance_dir_load(vfs::InstanceDir*) {}

const vfs::InstanceDirVt k_ai_instance_dir_vt = {
    {ai_instance_dir_destruct, ai_instance_dir_destroy, vfs::object_set_name, vfs::object_set_hash, vfs::instance_dir_remove_at,
     vfs::instance_dir_remove, vfs::instance_dir_open, vfs::instance_dir_child, vfs::instance_dir_count,
     vfs::instance_dir_erase_at, vfs::dir_erase_quiet},
    ai_instance_dir_load};   // @gow1 004d0e80
}  // namespace

// @gow1 00012704  the state's animation: a group with that id, else an animation's index
void creature_ai_state_resolve(CreatureAiState* s, u8* anims) {
    if (u8* group = engine::anim_record_find_group(anims, s->anim)) {
        s->index = s32(*reinterpret_cast<be<s32>*>(group + 4));
        s->count = s32(*reinterpret_cast<be<s32>*>(group + 0xc));
        return;
    }
    const s32 i = engine::anim_record_find_anim(anims, s->anim, 0);
    s->index = i;
    s->count = i != -1 ? 1 : 0;
}

// @gow1 00011d54  the state's index in its kind's array; *kind gets the kind (0 and 0 if it is in none)
s32 creature_ai_state_index(CreatureAi* t, CreatureAiState* s, s32* kind) {
    for (s32 k = 0; k < s32(t->kinds); k++) {
        CreatureAiState* a = t->states[k].get();
        if (a <= s && s < a + s32(t->n)) {
            *kind = k;
            return s32(s - a);
        }
    }
    *kind = 0;
    return 0;
}

// @gow1 00011df0  the state's instance numbered 'instance' for _ACT 'act', null if none
AiInstance* creature_ai_find_instance(CreatureAiState* s, u16 instance, u16 act) {
    engine::ObjLink* head = &s->list;
    for (engine::ObjLink* l = head->next.get(); l != head; l = l->next.get()) {
        // (a null link would make the PS3 code read address 0; the list never holds one)
        auto* n = reinterpret_cast<AiInstance*>(l);
        if (u16(n->instance) == instance && u16(n->act) == act) return n;
    }
    return nullptr;
}

// @gow1 00013330  an _ACT directory's "Create Instance": a new AiInstance for the state's Instance number and
// its directory "%03d" under the _ACT directory, unless the state has it already (the directory names the
// decision-tree template list as its template)
// @lib gow1 00324880 sprintf
void creature_ai_create_instance(CreatureAiState* s, vfs::TemplateDir* d, u32) {
    if ((u32(d->flags) & 0x78000000) != 0x28000000) return;   // not a template directory (type 5)
    if (creature_ai_find_instance(s, s->instance, u16(u32(d->_30)))) return;
    const u32 act = d->_30;
    if (!g_ai_instance_pool) g_ai_instance_pool = vfs::pool_for(sizeof(AiInstance));
    auto* n = static_cast<AiInstance*>(mem::pool_alloc(g_ai_instance_pool.get()));
    const u16 number = s->instance;
    n->link.next = nullptr;
    n->link.prev = nullptr;
    n->instance = number;
    n->act = u16(act);
    n->_1b = 0;
    n->_14 = 0;
    n->_16 = -1;
    n->_18 = 0;
    n->_0c = 0;
    char name[0x28];
    std::snprintf(name, sizeof name, "%03d", u32(number));
    vfs::instance_dir_create(d, name, reinterpret_cast<vfs::TweakTemplate*>(&g_decision_tree_templates),
                             reinterpret_cast<vfs::TemplateInstance*>(n), &k_ai_instance_dir_vt);
    // at the tail of the state's list
    engine::ObjLink* head = &s->list;
    n->link.next = head;
    engine::ObjLink* last = head->prev.get();
    head->prev = &n->link;
    n->link.prev = last;
    last->next = &n->link;
}

// @gow1 000128fc  a state's animation changed: resolve it again, then one template directory
// "<name>_ACT<i>" per animation of it (at least one) in its Navigation (or Bank) directory, each with an
// "Instance" variable over the state's instance number and a "Create Instance" action
// @lib gow1 00324880 sprintf
void creature_ai_state_changed(vfs::Var* v) {
    auto* s = static_cast<CreatureAiState*>(ptr<void>(u32(v->_10)));
    CreatureAi* t = s->owner;
    creature_ai_state_resolve(s, ptr<u8>(u32(t->anims)));
    s32 kind = 0;
    const s32 idx = creature_ai_state_index(t, s, &kind);
    char path[0x88];
    if (kind == 0) std::snprintf(path, sizeof path, "/Animation/%s/Navigation", t->name);
    else std::snprintf(path, sizeof path, "/Animation/%s/Navigation/Bank%2d", t->name, kind);
    auto* nav = static_cast<vfs::Dir*>(vfs::find(path));
    u32 i = 0;
    do {
        char name[0x20];
        std::snprintf(name, sizeof name, "%s_ACT%d", t->names.get() + idx * 0x24, s32(i));
        vfs::TemplateDir* d = vfs::template_dir_new(nav, name);
        vfs::dir_add(nav, d);

        if (!g_006d086c) g_006d086c = vfs::pool_for(sizeof(vfs::Var));
        auto* var = static_cast<vfs::Var*>(mem::pool_alloc(g_006d086c.get()));
        vfs::object_construct(var, "Instance", vfs::kTypeVar);
        var->vt = reinterpret_cast<const vfs::ObjectVt*>(&vfs::g_u16_vt);
        var->kind = 0;
        var->_10 = 0;
        var->value = &s->instance;
        var->kind = (u32(var->kind) & 0x0fffffff) | 0x48000000;   // u16, bit 27
        vfs::dir_add(d, var);
        d->ref_num = var;
        d->_30 = i;
        ++i;

        auto* a = static_cast<vfs::Action*>(mem::pool_alloc(vfs::pool_for(sizeof(vfs::Action))));
        vfs::object_construct(a, "Create Instance", 1);
        a->vt = &vfs::k_action_base_vt;
        a->vt = &vfs::k_action_vt;
        a->_18 = addr_of(d);
        a->fn = reinterpret_cast<void (*)(void*)>(creature_ai_create_instance);
        a->target = s;
        a->_1c = 0;
        vfs::dir_add(d, a);
        d->action = a;
    } while (i < u32(s32(s->count) > 0 ? s32(s->count) : 1));
}

// @gow1 000122ec  first time only (no "/Animation/<name>" yet): the group with a Navigation directory
// (kind 0) and a "Bank%2d" directory per further kind, a flagged text variable per state (named from the
// names table) that writes the state's animation id and calls creature_ai_state_changed, the animation
// record's tween variables, then the level's "<name>.twk" values loaded into it
// @lib gow1 00324880 sprintf
void creature_ai_load(CreatureAi* t) {
    char dir[0x100];
    std::snprintf(dir, sizeof dir, "/Animation/%s", t->name);
    if (vfs::find(dir)) return;
    vfs::make_group(dir);
    char nav[0x100];
    std::snprintf(nav, sizeof nav, "/Animation/%s/Navigation", t->name);
    vfs::make_dir(nav);
    for (s32 k = 1; k < s32(t->kinds); k++) {
        char bank[0x108];
        std::snprintf(bank, sizeof bank, "/Animation/%s/Navigation/Bank%2d", t->name, k);
        vfs::make_dir(bank);
    }
    for (s32 k = 0; k < s32(t->kinds); k++) {
        if (k > 0) std::snprintf(nav, sizeof nav, "/Animation/%s/Navigation/Bank%2d", t->name, k);
        CreatureAiState* a = t->states[k].get();
        for (s32 i = 0; i < s32(t->n); i++) {
            vfs::StringVar* v = vfs::add_string_flagged(nav, t->names.get() + i * 0x24,
                                                        reinterpret_cast<char*>(&a[i].anim), 0x18);
            vfs::set_handler(v, creature_ai_state_changed);
            v->_10 = addr_of(&a[i]);
            a[i].owner = t;
        }
    }
    vfs::end_group(dir);
    engine::anim_record_tween_vars(ptr<u8>(u32(t->anims)), dir);
    char twk[0x20];
    std::snprintf(twk, sizeof twk, "%s.twk", t->name);
    vfs::load_tweaks(twk, dir, 0);
}

// @gow1 00012c58  every state without an animation yet resolved
void creature_ai_resolve_all(CreatureAi* t) {
    for (s32 k = 0; k < s32(t->kinds); k++) {
        CreatureAiState* a = t->states[k].get();
        for (s32 i = 0; i < s32(t->n); i++) {
            if (s32(a[i].count) == 0) creature_ai_state_resolve(&a[i], ptr<u8>(u32(t->anims)));
        }
    }
}

// @gow1 00011eec  (0x40 bytes)
CreatureAi* creature_ai_alloc() {
    if (!g_creature_ai_pool) g_creature_ai_pool = vfs::pool_for(0x40);
    return static_cast<CreatureAi*>(mem::pool_alloc(g_creature_ai_pool.get()));
}

// @gow1 00012d20 @gow1 00013110
void creature_ai_construct(CreatureAi* t, const char* name, u32 anims, s32 n, s32 kinds, const char* stand) {
    t->vt = k_creature_ai_vt;
    t->anims = anims;
    t->names = stand;
    t->n = n;
    t->pool = nullptr;
    t->kinds = kinds;
    for (auto& s : t->states) s = nullptr;
    for (s32 k = 0; k < kinds; k++) {
        t->pool = vfs::pool_for(u32(n * 0x1c) & ~3u);
        auto* a = static_cast<CreatureAiState*>(mem::pool_alloc(t->pool.get()));
        t->states[k] = a;
        for (s32 i = 0; i < s32(t->n); i++) {
            CreatureAiState& s = a[i];
            s.list.next = &s.list;
            s.list.prev = &s.list;
            s.instance = 0;
            s.owner = nullptr;
        }
    }
    std::strcpy(t->name, name);
    for (s32 k = 0; k < s32(t->kinds); k++) {
        CreatureAiState* a = t->states[k].get();
        for (s32 i = 0; i < s32(t->n); i++) {
            a[i].count = 0;
            a[i].anim = 0;
        }
    }
    creature_ai_load(t);
    creature_ai_resolve_all(t);
}

// @gow1 001bd954  the node of the world's current level tree whose frame names `name`
engine::FrameTreeNode* frame_tree_find_current(const char* name) {
    engine::ObjClass* world = g_006cffd0[27].get();
    return engine::frame_tree_find(ptr<engine::FrameTreeNode>(world->vt->slot_48(world)), name);
}

// @gow1 00012ed8  the creature's "<name>_AI" table; the first ask makes it in the level that knows the
// creature, registers it there and hands the level a deleter for it
// @lib gow1 00324880 sprintf
CreatureAi* creature_ai_get(const char* name, u32 anims, s32 n, s32 kinds, const char* stand) {
    char key[0x28];
    std::snprintf(key, sizeof key, "%s_AI", name);
    if (void* f = engine::find_named(key)) return static_cast<CreatureAi*>(f);
    auto* node = reinterpret_cast<u8*>(frame_tree_find_current(name));
    auto* level = reinterpret_cast<engine::ObjHdr*>(node + 4);
    engine::ObjClass* lc = engine::obj_class_of(level);
    lc->vt->slot_40(lc, level);
    CreatureAi* t = creature_ai_alloc();
    creature_ai_construct(t, name, anims, n, kinds, stand);
    engine::ObjClass* world = g_006cffd0[27].get();
    auto* cur = ptr<u8>(world->vt->slot_48(world));
    engine::frame_register(ptr<void>(u32(*reinterpret_cast<be<u32>*>(cur + 0x4c))), key, addr_of(t));
    auto* del = static_cast<AiDeleter*>(mem::alloc(sizeof(AiDeleter)));
    del->table = t;
    del->fn = ai_deleter_destroy;
    // a 12-byte list node at the tail of the level's owned list (+0x7c)
    auto* head = reinterpret_cast<engine::DList*>(node + 0x7c);
    auto* e = static_cast<engine::DList*>(mem::pool_alloc(mem::g_heaps.pool_12.get()));
    e->value = del;
    e->next = head;
    engine::DList* last = head->prev.get();
    head->prev = e;
    e->prev = last;
    last->next = e;
    world->vt->slot_44(world);
    return t;
}

}  // namespace gowc::game

