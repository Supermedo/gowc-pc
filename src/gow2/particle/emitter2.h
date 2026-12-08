// SuperMedo God of War Collection PC - decompiled GOW2: class 25's 0xc8-byte particle emitters (emitter2.cpp).
#pragma once
#include "gow1/particle/emitter.h"

namespace gowc::particle {

void emitter_init2(Emitter* o, const engine::ObjDef* def);   // 0x2ce7d4 / 0x2cee74
void emitter_dtor2(Emitter* o);                              // 0x2ceda4 / 0x2cf8f0
void emitter_destroy2(Emitter* o);                           // 0x2cf9c0
void emitter_on_activate2(Emitter* o);                       // 0x2cef6c
void emitter_reset2(Emitter* o);                             // 0x2ce568

extern const EmitterVt g_emitter_base_vt2;   // 0x517890
extern const EmitterVt g_emitter_vt2_7ae0;   // 0x517ae0
extern const EmitterVt g_emitter_vt2_7b18;   // 0x517b18
extern const EmitterVt g_emitter_vt2_7b50;   // 0x517b50
extern const EmitterVt g_emitter_vt2_7b88;   // 0x517b88
extern const EmitterVt g_emitter_vt2_7bc0;   // 0x517bc0
extern const EmitterVt g_emitter_vt2_7be0;   // 0x517be0
extern const EmitterVt g_emitter_vt2_7c18;   // 0x517c18
extern const EmitterVt g_emitter_vt2_7c50;   // 0x517c50
extern const EmitterVt g_emitter_vt2_7c88;   // 0x517c88
extern const EmitterVt g_emitter_vt2_7cc0;   // 0x517cc0
extern const EmitterVt g_emitter_vt2_7d40;   // 0x517d40

}  // namespace gowc::particle
