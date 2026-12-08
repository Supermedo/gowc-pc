// SuperMedo God of War Collection PC - decompiled GOW1: the Flash player (class 33 objects). A Flash
// instance is a render part (0xf0 bytes) whose +0xdc player (0xd38 bytes) plays one FLP movie
// (flash_movie.cpp loads them): its display list, the variable sources the movie's names resolve through
// ("PS2_" names go to the game object), the model it is drawn on.
#pragma once
#include "gowc/types.h"
#include "gow1/engine/object.h"

namespace gowc::mem { struct Pool; }

namespace gowc::engine {

struct FlpMovie;
struct FlashSprite;
struct FlashAction;

// a provider of movie variables: names starting with `prefix` are read/written through its vtable (the game
// object is one, with "PS2_"); the player keeps them in a list
struct FlashVarSource {
    bep<const void> vt;            // 0x00
    bep<const char> prefix;        // 0x04
    be<u32> prefix_len;            // 0x08
    be<u32> _0c;                   // 0x0c
    bep<FlashVarSource> next;      // 0x10
};
GOWC_SIZE(FlashVarSource, 0x14);

// the action interpreter's value stack: 256 entries (a value type and its data's offset) and the data
// (strings inline, rounded up to 4 bytes). Types: 0 string, 1 float, 5 bool, 7 int, 9 a word (pushed by
// 0x173e78); 2 / 3 / 4 / 6 / 8 carry no data
struct FlashStackEntry {
    be<u16> type;                  // 0x00
    be<u16> off;                   // 0x02 into data
};
struct FlashStack {
    FlashStackEntry e[0x100];      // 0x000
    u8 data[0x800];                // 0x400
    be<s32> count;                 // 0xc00
    be<u32> top;                   // 0xc04 data used
};
GOWC_SIZE(FlashStack, 0xc08);

struct FlashPlayer {
    Mat4 m0;                       // 0x000 identity
    Mat4 m1;                       // 0x040 identity
    Mat4 m2;                       // 0x080 identity
    be<u16> cx[4];                 // 0x0c0 colour transform multipliers (8.8, 0x100 = 1)
    FlashStack stack;              // 0x0c8 the action interpreter's values (emptied with the action queue)
    bep<FlpMovie> movie;           // 0xcd0 the movie (the instance's definition)
    bep<FlashSprite> root;         // 0xcd4 the movie's root sprite (made by the first update)
    bep<FlashAction> actions;      // 0xcd8 the frame actions queued this update (run by 0x176f50)
    bep<FlashAction> actions_tail; // 0xcdc
    bep<FlashVarSource> sources;   // 0xce0
    bep<Obj> model;                // 0xce4 the class 15 model the movie is drawn on (null: none)
    bep<void> view;                // 0xce8 the render::View it is drawn in (made by the first update)
    be<u32> packet;                // 0xcec the view's packet this frame
    be<u32> start_ms;              // 0xcf0 the clock (in 586 * 512 PS2 cycles: ~ms) at construction
    be<u32> _cf4;                  // 0xcf4
    be<u32> _cf8;                  // 0xcf8 1: the root sprite wraps to frame 0 at its end (else it stops)
    be<u32> same_frame;            // 0xcfc 1: no movie frame went by this update (the timelines hold)
    be<u32> redraw;                // 0xd00 1: drawn again (flash_instance_redraw)
    be<s32> frame;                 // 0xd04 -1; the movie frame the clock is at
    be<u32> ticks;                 // 0xd08 video frames since the first update
    be<s32> start;                 // 0xd0c -1; the video frame of the first update
    be<u32> pad[2];                // 0xd10 the pads' stick directions as button bits (0x1774ec)
    be<u32> pressed0, released0;   // 0xd18 pad 0's bits that came on / went off since the actions ran
    be<u32> pressed1, released1;   // 0xd20 pad 1's
    be<u16> _d28[4];               // 0xd28 (not set by the constructor; cleared each update)
    be<u32> _d30;                  // 0xd30
    be<u32> _d34;                  // 0xd34 2
};
GOWC_OFFSET(FlashPlayer, cx, 0xc0);
GOWC_OFFSET(FlashPlayer, movie, 0xcd0);
GOWC_OFFSET(FlashPlayer, stack, 0xc8);
GOWC_OFFSET(FlashPlayer, redraw, 0xd00);
GOWC_SIZE(FlashPlayer, 0xd38);

// a placement of a character on a depth's timeline (10 bytes): from `frame` on, character `chr` (0: none)
// with matrix `matrix` (the movie's p8, 0: the parent's) and colour transform `cxform` (p9, 0: the parent's)
struct FlashPlace {
    be<u16> frame;     // 0x00
    be<u16> chr;       // 0x02 the movie's character (p0)
    be<u16> matrix;    // 0x04
    be<u16> cxform;    // 0x06
    be<u16> name;      // 0x08 an instance name in the string table (0xffff: none)
};
GOWC_SIZE(FlashPlace, 0x0a);

// a depth of a sprite's timeline: its placements by frame
struct FlashTrack {
    be<u16> depth;                 // 0x00 added to the sprite's depth
    be<u16> count;                 // 0x02
    bep<const FlashPlace> places;  // 0x04
};
GOWC_SIZE(FlashTrack, 0x08);

// the actions of a frame: `count` 8-byte entries, the action at +4
struct FlashFrameActions {
    be<u16> frame;                 // 0x00
    be<u16> count;                 // 0x02
    bep<u8> list;                  // 0x04 [count] 8 bytes each, +4 the action code
    be<u16> label;                 // 0x08 the frame's label in the movie's string table (0xffff: none)
    be<u16> _0a;                   // 0x0a
};
GOWC_SIZE(FlashFrameActions, 0x0c);

// a sprite definition (the movie's p6 entries, p7 the root's)
struct FlashSpriteDef {
    be<u16> frames;                // 0x00
    be<u16> depths;                // 0x02
    be<u16> labels;                // 0x04 frames with actions (sorted by frame)
    be<u16> _06;
    be<u32> _08, _0c;              // 0x08
    bep<const FlashTrack> tracks;  // 0x10 [depths]
    bep<const FlashFrameActions> actions;   // 0x14 [labels]
};
GOWC_SIZE(FlashSpriteDef, 0x18);

// a display object: a vtable (0 destructor, 1 deleting destructor, 2 is it a sprite) and the sprite it is in
struct FlashObj {
    bep<const void> vt;            // 0x00
    bep<FlashObj> parent;          // 0x04 (null: the root)
};
GOWC_SIZE(FlashObj, 0x08);

// a depth slot of a sprite instance: the object placed there and the placement shown
struct FlashSlot {
    bep<FlashObj> obj;             // 0x00
    bep<const FlashPlace> place;   // 0x04
};
GOWC_SIZE(FlashSlot, 0x08);

// a sprite instance (0x58, vtable 0x4d52d0)
struct FlashSprite : FlashObj {
    bep<const char> name;          // 0x08 its instance name (null: none)
    be<u32> playing;               // 0x0c 1
    be<s32> frame;                 // 0x10 -1: not shown yet
    be<s32> next;                  // 0x14 the frame the next update shows
    be<u32> cmd;                   // 0x18 from the actions: 1 play from `next`, 2 stop, 0x81 / 0x82 go to
                                   //      `next` and play / stop
    bep<const FlashSpriteDef> def; // 0x1c
    bep<FlashPlayer> player;       // 0x20
    bep<void> vars;                // 0x24 its variables (a 0x165-bucket table, 0x176fe0 frees it)
    bep<FlashSlot> slots;          // 0x28 [def->depths]
    be<u32> _2c;                   // 0x2c 0xff0f0f0f
    be<f32> _30;                   // 0x30 0.1
    be<u32> visible;               // 0x34 1
    be<f32> x, y;                  // 0x38 in pixels (x 20 to twips)
    be<f32> xscale, yscale;        // 0x40 percent (100)
    be<f32> _48, _4c;              // 0x48
    be<f32> alpha;                 // 0x50 percent (100)
    be<f32> rotation;              // 0x54 degrees
};
GOWC_SIZE(FlashSprite, 0x58);

// a frame action queued for the end of the update
struct FlashAction {
    bep<u8> code;                  // 0x00
    bep<FlashObj> obj;             // 0x04 the sprite or button it runs in
    bep<FlashAction> next;         // 0x08
};
GOWC_SIZE(FlashAction, 0x0c);

// a class 33 object: the render part prefix of C13Part (c13_part_base), the player, four display objects
struct FlashInst : WorldNode {
    be<f32> color[4];              // 0xb0
    be<u64> bits_c0;               // 0xc0
    be<u64> bits_c8;               // 0xc8
    bep<void> class8;              // 0xd0 0x69e800
    be<u32> sounds;                // 0xd4
    be<u32> mask;                  // 0xd8
    bep<FlashPlayer> player;       // 0xdc
    bep<FlashSprite> objs[4];      // 0xe0 extra sprites updated with the root (freed to the flash pools)
};
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(FlashInst, player, 0xdc);
#pragma clang diagnostic pop
GOWC_SIZE(FlashInst, 0xf0);

// the player's small-object pools (0x52b498): the first one with elements >= the size and a free element
struct FlashPoolSlot {
    be<u32> elem_size;             // 0x00
    be<u32> count;                 // 0x04
    bep<mem::Pool> pool;           // 0x08
};
GOWC_SIZE(FlashPoolSlot, 0xc);
extern FlashPoolSlot g_flash_pools[5];   // 0x52b498

void* flash_alloc(u32 size);                                               // 0x17b9d8
void flash_free(void* p);                                                  // 0x17b878
void flash_player_set_source(FlashPlayer* p, const char* prefix, FlashVarSource* src);   // 0x174524
u8* flash_sprite_find_in(FlashPlayer* p, u8* sprite, const char* name);    // 0x180acc
u8* flash_sprite_find(FlashPlayer* p, const char* name);                   // 0x180c78
u8* flash_button_find(FlashPlayer* p, const char* sprite_name);            // 0x180d74
const char* flash_inst_model_name(FlashInst* f);                           // 0x17b244
void flash_inst_set_model(FlashInst* f, Obj* model);                       // 0x17b22c
void flash_inst_set_source(FlashInst* f, const char* prefix, FlashVarSource* src);       // 0x181390
Obj* flash_inst_model(FlashInst* f);                                      // 0x17b238
void flash_inst_stop(FlashInst* f);                                        // 0x181e50
FlashInst* flash_inst_start(const char* name);                             // 0x181c9c
void flash_inst_construct(FlashInst* f, const ObjDef* def);                // 0x182db0
ObjHdr* flash_inst_make(ObjClass* c, const ObjDef* def);                   // 0x183080
void flash_inst_release(FlashInst* f);                                     // 0x182024
void flash_inst_free(ObjClass* c, ObjHdr* o);                              // 0x182124

// a sprite variable: its name and value (both copies in the flash pools), chained in a 0x165-bucket table
struct FlashVar {
    bep<char> name;                // 0x00
    bep<char> value;               // 0x04 always text
    bep<FlashVar> next;            // 0x08
};

// the clock in 512 PS2 cycles, the wraps of its low 32 bits counted in g_clock.total_a (flash_player.cpp)
u32 flash_clock();

// the actions (flash_actions.cpp)
void flash_run_action(u8* code, FlashObj* o);                             // 0x175c04
void flash_value_free(void* v);                                            // 0x174080
void* value_alloc(s32 n);                                                  // 0x17419c
char* value_text(u32 type, const void* v);                                 // 0x17480c a copy in the flash pools
f32 value_float(u32 type, const void* v);                                  // 0x173cec
s32 value_int(u32 type, const void* v);                                     // 0x174f74
// a variable ("target:name"): 0 and its type / value, or 1 (none)
s32 get_variable(FlashSprite* s, const char* name, u32* type, const void** val);   // 0x175294
s32 set_variable(FlashSprite* s, const char* name, u32 type, const void* v);       // 0x1756b0 1: not set
FlashSprite* sprite_of(FlashObj* o);                                       // 0x17745c (flash_display.cpp)

// a font (the movie's p2 entries, 0x24 bytes): glyph shapes in two sizes, advances, the character codes
struct FlashFont {
    be<u32> count;                 // 0x00 glyphs
    u8 _04[2];
    be<u16> height;                // 0x06 the em height (the drop shadow's offset scales with it)
    u8 _08[4];
    be<u16> flags;                 // 0x0c 1: codes is a 256-entry map by byte; 6: shape sizes (2 big, 4 small,
                                   //      6 big from big_min on)
    u8 _0e[2];
    bep<const u8> shapes_big;      // 0x10 [count] shape definitions (8 bytes)
    bep<const u8> shapes_small;    // 0x14
    bep<const be<u16>> advances;   // 0x18 [count]
    bep<const be<u16>> codes;      // 0x1c the glyphs' codes (or the map)
    be<f32> big_min;               // 0x20 the squared on-screen scale from which the big shapes are used
};
GOWC_SIZE(FlashFont, 0x24);

// an edit text definition (the movie's p4 entries): its variable, initial text, font and box
struct FlashEditDef {
    be<u16> var;                   // 0x00 the variable shown (string table; 0xffff: none)
    be<u16> text;                  // 0x02 the initial text (string table; 0xffff: none)
    be<u16> font;                  // 0x04 the font's character
    be<u16> height;                // 0x06 1/1024 of the font's em
    be<u32> color;                 // 0x08 a r g b (each + 1, times the colour transform)
    be<u16> max_len;               // 0x0c 0: no limit
    be<u16> x0;                    // 0x0e the three summed: the text's start
    u8 _10[2];
    be<u16> x1;                    // 0x12
    u8 _14[2];
    be<u16> x2;                    // 0x16
    u8 _18[2];
    be<u16> width;                 // 0x1a the box width (alignment)
    u8 _1c[2];
    u8 align;                      // 0x1e 0 left, 1 right, 2 centre
    u8 _1f;
};
GOWC_SIZE(FlashEditDef, 0x20);

// a laid-out character of an edit text: a glyph's shape or (after the glyphs) a sprite named in [brackets]
struct FlashGlyph {
    be<u32> what;                  // 0x00 the shape definition / the FlashSprite
    be<s16> x;                     // 0x04
    be<s16> style;                 // 0x06 0..2 ("[*n]"): the message style (colour, slant)
};
GOWC_SIZE(FlashGlyph, 0x08);

// an edit text instance (0x24, vtable 0x4d52a0)
struct FlashEdit : FlashObj {
    be<u32> type;                  // 0x08 the variable's value type
    be<u32> value;                 // 0x0c the value last laid out (a text copy, a float, a bool or an int)
    be<u32> shown;                 // 0x10 1 after the first update
    bep<FlashPlayer> player;       // 0x14
    be<s32> glyphs;                // 0x18
    be<s32> sprites;               // 0x1c
    bep<FlashGlyph> items;         // 0x20 [glyphs + sprites]
};
GOWC_SIZE(FlashEdit, 0x24);

// a static text instance (0xc, vtable 0x4d52b8)
struct FlashText : FlashObj {
    bep<FlashPlayer> player;       // 0x08
};

// the messages' type-on: from the edit text named `first` until the one named `last`, glyphs appear at
// `rate` a second (0x69e7c8; the script starts / stops it, the game frame asks whether it finished)
struct FlashTypeOn {
    bep<const char> first;         // 0x00 (null: off)
    bep<const char> last;          // 0x04
    be<u32> active;                // 0x08 between first and last
    be<u32> at_first;              // 0x0c the edit text being updated is `first`
    be<u32> done;                  // 0x10 every glyph shown
    be<s32> shown;                 // 0x14 glyphs drawn so far this frame
    be<f32> time;                  // 0x18 seconds since the text changed
};
GOWC_SIZE(FlashTypeOn, 0x1c);
extern FlashTypeOn g_flash_type_on;   // 0x69e7c8

// the message styles ("/System/Flash" variables; the style 1 blue and style 2 red are bytes 0x69e7e4/5)
struct FlashMsgStyle {
    be<f32> rate;                  // 0x00 glyphs a second
    u8 style1_rg[2];               // 0x04
    u8 style2_gb[2];               // 0x06
    be<f32> slant[2];              // 0x08
};
GOWC_SIZE(FlashMsgStyle, 0x10);
extern FlashMsgStyle g_flash_msg_style;   // 0x52b288

void flash_type_on_start(const char* first, const char* last);            // 0x177278
void flash_type_on_stop();                                                  // 0x1772a4
u32 flash_type_on_finish();                                                 // 0x1772d0 1: it had finished

void place_matrix(Mat4* out, const u8* rec, const Mat4* m);               // 0x17709c (flash_display.cpp)

// the characters (flash_text.cpp)
void flash_shape_draw(const u8* shape, FlashPlayer* p, u32 depth, const Mat4* m, const be<u16>* cx, u32 flag);   // 0x1781a4
void flash_text_update(const u8* text, FlashObj* o, u32 depth, const Mat4* m, const be<u16>* cx);              // 0x178968
void flash_edit_update(const FlashEditDef* def, FlashEdit* o, u32 depth, const Mat4* m, const be<u16>* cx);    // 0x1796f8
void flash_edit_clear(FlashEdit* o);                                       // 0x177764
void flash_edit_release(FlashEdit* o);                                     // the destructors' common part

// the update (flash_display.cpp)
void flash_inst_update(ObjClass* c, ObjHdr* o);                            // 0x182518 (class 33's server)
void flash_inst_advance(FlashInst* f);                                     // 0x182188
FlashSprite* flash_sprite_new(FlashObj* parent, const char* name, const FlashSpriteDef* def, FlashPlayer* p);
void flash_sprite_update(const FlashSpriteDef* def, FlashSprite* s, u32 depth, const Mat4* m, const be<u16>* cx);   // 0x179130

}  // namespace gowc::engine
