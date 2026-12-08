// SuperMedo God of War Collection PC - decompiled GOW1: drawing with a compiled technique (technique.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::render {

struct CompiledPass;
struct CompiledTechnique;
struct Gfx;
struct GfxReport;

void gfx_wait_for_targets(Gfx* g);                                          // 0x1f4aec
void gfx_report_alloc(GfxReport* r, s32 size, u32* ea, u32* offset);        // 0x1f5f58
void gfx_push_fragment_job(Gfx* g, const void* job);                        // 0x1f6204
void gfx_push_particle_job(Gfx* g, const void* job);                        // 0x1f61c0 type-3 Renderer_SPU job

void pass_set_targets(CompiledPass* p);       // 0x203a84
void pass_restore_targets(CompiledPass* p);   // 0x2025ac
void pass_apply(CompiledPass* p);             // 0x226264

s32 technique_pass_count(const CompiledTechnique* t);    // 0x22610c
s32 technique_begin_pass(CompiledTechnique* t, s32 i);   // 0x226e48
void technique_submit(CompiledTechnique* t, const u8* params, s32 params_size, const u8* pass_consts,
                      s32 pass_consts_size, const u8* item_consts, s32 item_consts_size);   // 0x226ed4
void technique_after_draw(CompiledTechnique* t);   // 0x2270d4
void technique_end_pass(CompiledTechnique* t);     // 0x2271f4
void technique_end(CompiledTechnique* t);          // 0x226108

struct CompiledPass;
void pass_reset_states(CompiledPass* p);                                         // 0x226184
void collect_unique_records(const u8* data, u32 size, const u8** out, u32* count);   // 0x226058
void fragment_patch_constants(const be<u32>* const* first, const be<u32>* const* last, const u8* program,
                              u8* ucode);                                         // 0x226cc0

}  // namespace gowc::render
