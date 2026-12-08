// SuperMedo God of War Collection PC - decompiled GOW1: the game's own behaviour types (Player, Enemy1,
// HeroBreak, BalanceGeom, Creator, SavePoint, PushPull, IO_TandF,
// IO_CSM, Breakable), made at start-up from the behaviour factory pool and kept
// in globals (0x561e60..0x561e84).
#include "gow1/game/player.h"
#include "gow1/core/behavior_types.h"
// B's functions (relinked from their fn_ bridges)
namespace gowc::game {
void behaviour_type_destroy(gowc::behavior::BehaviorType* t);   // behaviour_types_b.cpp
void behaviour_type_destruct(gowc::behavior::BehaviorType* t);   // behaviour_types_b.cpp
}

namespace gowc::engine { void* balance_geom_create(behavior::BehaviorType* t); }   // balance_geom_b.cpp
namespace gowc::game { void* save_point_create(gowc::behavior::BehaviorType* t); }   // 0xe0a2c (B)
extern "C" {
extern gowc::bep<gowc::behavior::BehaviorType> g_00561e60;
extern gowc::bep<gowc::behavior::BehaviorType> g_00561e68;
extern gowc::bep<gowc::behavior::BehaviorType> g_00561e6c;
extern gowc::bep<gowc::behavior::BehaviorType> g_00561e70;
extern gowc::bep<gowc::behavior::BehaviorType> g_00561e7c;
extern gowc::bep<gowc::behavior::BehaviorType> g_00561e84;
extern gowc::bep<gowc::behavior::BehaviorType> g_00561e80;

extern gowc::bep<gowc::behavior::BehaviorType> g_00561e78;
extern gowc::bep<gowc::behavior::BehaviorType> g_00561e74;
extern gowc::bep<gowc::behavior::BehaviorType> g_00561e64;
}

namespace gowc::engine {
void* hero_break_create(behavior::BehaviorType* t);   // 0xdfcc4 hero_break.cpp
void* push_pull_create(behavior::BehaviorType* t);    // 0xe061c push_pull.cpp
void* breakable_create(behavior::BehaviorType* t);    // 0xdf290 breakable.cpp
void* io_csm_create(behavior::BehaviorType* t);       // 0xdfe2c chest.cpp
void* io_tandf_create(behavior::BehaviorType* t);     // 0xe0104 tandf.cpp
}

namespace gowc::foe {
void* enemy1_create(behavior::BehaviorType* t);                   // 0xdf5c0 foe/enemy1.cpp
void enemy1_type_destruct(behavior::BehaviorType* t);             // 0x363718
void enemy1_type_destroy(behavior::BehaviorType* t);              // 0x36488c
void creator_type_destroy(behavior::BehaviorType* t);             // 0x363318
void creator_type_destruct(behavior::BehaviorType* t);            // 0x363138
void* creator_create(behavior::BehaviorType* t);                  // 0xdf46c
}

namespace gowc::game {

using behavior::BehaviorType;
using behavior::BehaviorTypeVt;

namespace {

// @gow1 000dee8c @gow2 000f79e4
const char* balance_geom_name(BehaviorType*) { return "BalanceGeom"; }
// @gow1 00361b4c @gow2 003add68 @gow2 003b2978
u32 balance_geom_data_size(BehaviorType*) { return 8; }
const BehaviorTypeVt k_balance_geom_vt = {reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destruct), reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destroy), reinterpret_cast<void* (*)(gowc::behavior::BehaviorType* t)>(gowc::engine::balance_geom_create), balance_geom_name, balance_geom_data_size};   // @gow1 004d2e20
// @gow1 000df37c
const char* creator_name(BehaviorType*) { return "Creator"; }
// @gow1 003630a0
u32 creator_data_size(BehaviorType*) { return 4; }
const BehaviorTypeVt k_creator_vt = {foe::creator_type_destruct, foe::creator_type_destroy, foe::creator_create, creator_name, creator_data_size};   // @gow1 004d2f28
// @gow1 000df4dc
const char* enemy1_name(BehaviorType*) { return "Enemy1"; }
// @gow1 00363394 @gow1 00360a8c @gow2 003a7084
u32 enemy1_data_size(BehaviorType*) { return 0x10; }
const BehaviorTypeVt k_enemy1_vt = {foe::enemy1_type_destruct, foe::enemy1_type_destroy, foe::enemy1_create, enemy1_name, enemy1_data_size};   // @gow1 004d2f80
// @gow1 000dfbd4
const char* hero_break_name(BehaviorType*) { return "HeroBreak"; }
// @gow1 003669c8
u32 hero_break_data_size(BehaviorType*) { return 0; }
const BehaviorTypeVt k_hero_break_vt = {reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destruct), reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destroy), engine::hero_break_create, hero_break_name, hero_break_data_size};   // @gow1 004d30b8
// @gow1 000e02ec
const char* player_name(BehaviorType*) { return "Player"; }
// @gow1 003680fc
u32 player_data_size(BehaviorType*) { return 0; }
const BehaviorTypeVt k_player_vt = {reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destruct), reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destroy), game::player_create, player_name, player_data_size};   // @gow1 004d3240
// @gow1 000e0538
const char* push_pull_name(BehaviorType*) { return "PushPull"; }
// @gow1 00368df0
u32 push_pull_data_size(BehaviorType*) { return 8; }
const BehaviorTypeVt k_push_pull_vt = {reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destruct), reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destroy), engine::push_pull_create, push_pull_name, push_pull_data_size};   // @gow1 004d32c8
// @gow1 000e0020
const char* io_tandf_name(BehaviorType*) { return "IO_TandF"; }
// @gow1 003678b4
u32 io_tandf_data_size(BehaviorType*) { return 8; }
const BehaviorTypeVt k_io_tandf_vt = {reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destruct), reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destroy), engine::io_tandf_create, io_tandf_name, io_tandf_data_size};   // @gow1 004d31b0
// @gow1 000dfd48
const char* io_csm_name(BehaviorType*) { return "IO_CSM"; }
// @gow1 00367064 @gow2 003ae590
u32 io_csm_data_size(BehaviorType*) { return 8; }
const BehaviorTypeVt k_io_csm_vt = {reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destruct), reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destroy), engine::io_csm_create, io_csm_name, io_csm_data_size};   // @gow1 004d3120
// @gow1 000df1a0 @gow2 000f7ec0
const char* breakable_name(BehaviorType*) { return "Breakable"; }
// @gow1 0036250c @gow2 003a7378 @gow2 003a8248 @gow2 003b404c
u32 breakable_data_size(BehaviorType*) { return 4; }
// @gow1 00362d9c  the Breakable type's destructor
void breakable_type_destruct(BehaviorType* t) { behavior::destruct(t); }
// @gow1 0036270c  ... and its destroy (back to the registry's factory pool)
void breakable_type_destroy(BehaviorType* t) {
    behavior::destruct(t);
    mem::pool_free(behavior::g_registry.factory_pool.get(), t);
}
const BehaviorTypeVt k_breakable_vt = {breakable_type_destruct, breakable_type_destroy, engine::breakable_create, breakable_name, breakable_data_size};   // @gow1 004d2e90
// @gow1 000e0810 @gow2 000fb370 @gow2 0020cfc8
const char* save_point_name(BehaviorType*) { return "SavePoint"; }
// @gow1 00369650
u32 save_point_data_size(BehaviorType*) { return 4; }
const BehaviorTypeVt k_save_point_vt = {reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destruct), reinterpret_cast<void (*)(gowc::behavior::BehaviorType* t)>(gowc::game::behaviour_type_destroy), gowc::game::save_point_create, save_point_name, save_point_data_size};   // @gow1 004d3358

// the shape each _type_init shares: a factory object, constructed (which registers it), given its table
BehaviorType* make_type(const BehaviorTypeVt* vt) {
    if (!behavior::g_registry.factory_pool) behavior::create_factory_pool();
    auto* t = static_cast<BehaviorType*>(mem::pool_alloc(behavior::g_registry.factory_pool.get()));
    behavior::construct(t);
    t->vt = vt;
    return t;
}

}  // namespace

// @gow1 000deef8
void balance_geom_type_init() { g_00561e60 = make_type(&k_balance_geom_vt); }
// @gow1 000df3f4
void creator_type_init() { g_00561e68 = make_type(&k_creator_vt); }
// @gow1 000df548
void enemy1_type_init() { g_00561e6c = make_type(&k_enemy1_vt); }
// @gow1 000dfc4c
void hero_break_type_init() { g_00561e70 = make_type(&k_hero_break_vt); }
// @gow1 000e0358
void player_type_init() { g_00561e7c = make_type(&k_player_vt); }
// @gow1 000e05a4
void push_pull_type_init() { g_00561e80 = make_type(&k_push_pull_vt); }
// @gow1 000e008c
void io_tandf_type_init() { g_00561e78 = make_type(&k_io_tandf_vt); }
// @gow1 000dfdb4
void io_csm_type_init() { g_00561e74 = make_type(&k_io_csm_vt); }
// @gow1 000df218
void breakable_type_init() { g_00561e64 = make_type(&k_breakable_vt); }
// @gow1 000e087c
void save_point_type_init() { g_00561e84 = make_type(&k_save_point_vt); }

}  // namespace gowc::game
