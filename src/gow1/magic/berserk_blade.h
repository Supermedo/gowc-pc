// SuperMedo God of War Collection PC - decompiled GOW1: the Berserk Blade and the small script commands of its
// unit (berserk_blade.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine { struct C4Obj; struct ObjClass; struct Instance; }

namespace gowc::magic {

extern be<u32> g_berserk_blade_kept;          // 0x5622c0 a cut scene keeps the blade away
extern bep<engine::Instance> g_berserk_blade; // 0x5622c4 the blade in Kratos's hand
extern be<u32> g_berserk_blade_hidden;        // 0x5622c8

void flash_sprite_release(engine::C4Obj* o);      // 0xf53d8
engine::ObjClass* berserk_level();                // 0xf5414 "WAD_R_Brsrk"
void berserk_blade_keep(u32 keep);                // 0xf5490
void berserk_blade_free(void* p);                 // 0xf55ec
void* berserk_blade_alloc();                      // 0xf561c
void scr_flash_sprite(engine::C4Obj* o);          // 0xf5698 SCR_FlashSprite
void scr_hide_attachments(engine::C4Obj* o);      // 0xf56f4 SCR_HideAttachments
void scr_first_time_msg(engine::C4Obj* o);        // 0xf5780 SCR_FirstTimeMsg
void scr_detach_from_wall(engine::C4Obj* o);      // 0xf57c4 SCR_DetachFromWall
void hide_blade_release(engine::C4Obj* o);        // 0xf5854
void scr_hide_berserk_blade(engine::C4Obj* o);    // 0xf5940 SCR_HideBerserkBlade
void scr_show_attachments(engine::C4Obj* o);      // 0xf5a60 SCR_ShowAttachments
void scr_commend(engine::C4Obj* o);               // 0xf5aec SCR_Commend
void scr_clear_radius(engine::C4Obj* o);          // 0xf5b78 SCR_ClearRadius
void scr_add_item(engine::C4Obj* o);              // 0xf5f18 SCR_AddItem
void scr_berserk_blade_fx(engine::C4Obj* o);      // 0xf5fb4 SCR_BerserkBladeFX
void scr_deduct_item(engine::C4Obj* o);           // 0xf6270 SCR_DeductItem
void berserk_blade_enable(u32 on);                // 0xf630c
void scr_disable_berserk_blade(engine::C4Obj* o); // 0xf66e0 SCR_DisableBerserkBlade
void scr_enable_berserk_blade(engine::C4Obj* o);  // 0xf6730 SCR_EnableBerserkBlade

}  // namespace gowc::magic
