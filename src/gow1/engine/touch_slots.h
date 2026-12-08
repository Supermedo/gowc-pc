// SuperMedo God of War Collection PC - decompiled GOW1: the class 21 system's touch slots, timers and
// handler list (file in engine/; the layout is in system21.h).
#pragma once
#include "gowc/types.h"
#include "gow1/engine/heap_array.h"

namespace gowc::engine {

struct ObjClass;
struct Instance;
struct System21;
struct Slot21;
struct Hfsm;

// 0x140f3c  a timer for instance `id`, `ms` milliseconds: its index (-1 when all 256 are in use)
s32 timer_start(System21* s, u32 id, s32 ms);
// 0x140fc0  timer `index` stopped, if it still belongs to `id`
void timer_stop(System21* s, u32 id, s32 index);
// 0x140ff4  milliseconds left on timer `index` (-1: no such timer running)
s32 timer_ms_left(System21* s, u32 index);
// 0x141048  a handler added for instance `id`; `owner`+0x44 points at it
void handler_add(System21* s, u32 id, u8* owner);

// 0x141248  a slot reset for `instance` (radius 160, flags running | local, the inside list dropped)
void touch_slot_init(Slot21* slot, Instance* instance);
// 0x1412d8  a free slot started for `instance` (null when all 16 run)
Slot21* touch_slot_start(System21* s, Instance* instance);
// 0x14121c  a running slot stopped; 0x14136c: on the class 21 system
void touch_slot_stop(System21* s, Slot21* slot);
void touch_slot_release(Slot21* slot);
// 0x141560  a running slot's frame: the instances touching its sphere are counted (0x14204c reports
// each), the ones that were inside and were not seen are dropped (told with kTouchLeave)
void touch_slot_frame(Slot21* slot);
// 0x14204c  the query report for one touching instance (g_coll_hit, slot in g_coll_query._10[4])
s32 touch_slot_report();

// the HFSM wrappers (on the class 21 system, for the hfsm's owner instance, Hfsm+0x1c)
Slot21* hfsm_touch_slot_start(Hfsm* h, Instance* instance);   // 0x13ab00 (h unused)
void hfsm_timer_stop(Hfsm* h, s32 index);          // 0x13ab30
s32 hfsm_timer_start(Hfsm* h, s32 ms);             // 0x13ab68
void hfsm_handler_add(Hfsm* h, u8* owner);         // 0x13a614

// the word array of instances (slot +0x14): vtables 0x4d4888 (with grow), 0x4d48a0 (base), 0x4d48b0 (root)
extern const HeapArrayVt g_word_array_vt;        // 0x4d4888
extern const HeapArrayVt g_word_array_base_vt;   // 0x4d48a0
extern const HeapArrayVt g_word_array_root_vt;   // 0x4d48b0
// 0x3817a4 (and its byte-identical copies): room for max(by, grow_by) more words (contents moved)
void heap_array_grow_words(HeapArray* a, u32 by);
// 0x34f170: the same for an array of halfwords
void heap_array_grow_halves(HeapArray* a, u32 by);

}  // namespace gowc::engine
