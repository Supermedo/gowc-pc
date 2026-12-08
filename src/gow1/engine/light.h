// SuperMedo God of War Collection PC - decompiled GOW1: lights (class 6) and the lights' level.
//
// A light is a pooled object of the lights server. The lights' default level (g_006a0fc8) keeps a sphere
// table of the lights in range and a short list of the lights that always apply; a drawn model asks it
// for the lights on its bounding sphere (lights_on_sphere), which fills a 0x70-byte block in the frame
// arena: two light slots (direction in view space and colour), the ambient colour and a word 8.
#pragma once
#include "gowc/types.h"
#include "gowc/game.h"
#include "gow1/engine/level_set.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

struct SphereTable;

enum : u32 {
    kLightSpot = 1,        // a cone: the four side planes made
    kLightDirected = 2,    // has a direction
};

struct Light {
    be<u32> id;            // 0x00
    be<u16> state;         // 0x04 0x20
    be<u16> slot;          // 0x06
    be<u32> next, prev;    // 0x08
    be<f32> pos[4];        // 0x10
    be<f32> dir[4];        // 0x20 unit
    be<f32> color[4];      // 0x30
    be<f32> planes[4][4];  // 0x40 a spot's side planes (inward normals through the apex)
    u8 _80[0x40];          // 0x80
    be<u32> flags;         // 0xc0 0 / 8: ambient; bit 0: a point light (else directional), 2: it also
                           //      counts for the dominant direction, 3: always in range (not in the table)
    be<f32> _c4[3];        // 0xc4 near (full strength inside), strength at the edge, range
#if GOWC_GAME == 1
    be<u16> _d0;           // 0xd0 0: goes to the first light slot, else the second (GOW2 has no such half)
    u8 _d2[2];
#endif
    be<f32> spread;        // 0xd4 (GOW2 0xd0)
    be<f32> cone;          // 0xd8 (GOW2 0xd4)
    be<f32> falloff;       // 0xdc (GOW2 0xd8) 1 / (1 - cos cone) for a spot, else 0
    be<f32> _e0;           // 0xe0 (GOW2 0xdc) 1.0 (the intensity)
    be<f32> _e4;           // 0xe4 (GOW2 0xe0) how much the colour moves to grey (lights with flag 8 of the mask)
    be<u32> _e8;           // 0xe8 (GOW2 0xe4)
    bep<ObjHdr> target;    // 0xec (GOW2 0xe8) the first of its objects of type 3
#if GOWC_GAME == 2
    u8 _ec[4];
#endif
};
GOWC_SIZE(Light, 0xf0);
GOWC_OFFSET(Light, spread, GOWC_PICK(0xd4, 0xd0));
GOWC_OFFSET(Light, target, GOWC_PICK(0xec, 0xe8));

enum : u32 { kLightAlways = 8 };   // Light::flags: not in the table, tested every time

struct LightsLevel : LevelClass {   // LevelClass::_3c is the "Lights" table (a SphereTable*)
    be<u32> dirty;            // 0x40 the table needs a rebuild
    bep<Light> always[12];    // 0x44 the lights with kLightAlways
    be<u32> always_count;     // 0x74
};
GOWC_SIZE(LightsLevel, 0x78);

// the lights' block of a drawn model (frame arena)
struct LightsBlock {
    be<f32> dir_x[4];         // 0x00 [0]: slot 0's direction x in view space, [1]: slot 1's; [2..3] not written
    be<f32> dir_y[4];         // 0x10
    be<f32> dir_z[4];         // 0x20
    be<f32> color0[4];        // 0x30 slot 0: the brightest r, g, b, then the largest of those and alpha
    be<f32> color1[4];        // 0x40 slot 1
    be<f32> ambient[4];       // 0x50 r, g, b averaged, alpha
    be<u32> _60;              // 0x60 8
    u8 _64[0xc];
};
GOWC_SIZE(LightsBlock, 0x70);

void lights_add_server(ObjClass* server, SphereTable* table);   // 0x188874
void lights_rebuild(LightsLevel* l);                            // 0x18895c
// the lights on a sphere: dominant (if not null) gets the direction to weigh (w: its distance term)
LightsBlock* lights_on_sphere(LightsLevel* l, Vec4* dominant, Vec4 sphere, u32 desaturate);   // 0x18938c
void light_set_pos(Light* l, Vec4 p);                           // 0x187d28 (pooled_server.cpp)
void light_set_dir(Light* l, f32 x, f32 y, f32 z, f32 spread, f32 cone);   // 0x188008 (pooled_server.cpp)

// the lights' level slots (src/engine/engine/lights_level.cpp)
bool lights_can_deactivate(ObjClass*, ObjHdr*);                // 0x188cbc
bool lights_can_activate(ObjClass*, ObjHdr*);                  // 0x188ca4
bool lights_level_can_deactivate(ObjClass* c, ObjHdr* o);      // 0x18917c
bool lights_level_can_activate(ObjClass* c, ObjHdr* o);        // 0x18906c
void lights_level_dtor(ObjClass* c);                           // 0x189f00
void lights_level_destroy_self(ObjClass* c);                   // 0x189304
void lights_set_destroy_self(ObjClass* c);                     // 0x3932c0

}  // namespace gowc::engine
