// SuperMedo God of War Collection PC - Renderer_SPU job type 3: the particle vertex builder (see
// renderer_particles.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::spu {

// job: the 0xe0-byte type-3 job (in local store); buffer: the task's local store from .bss 0xfa00
// (renderer_spu.cpp's buffer; the particle state lives at its LS 0x2fa00)
void particle_job(const u8* job, u8* buffer);

// bytes of the task buffer the job uses from LS 0xfa00 (the windows, the record, the chunks, the
// commands and the state at 0x2fa00)
constexpr u32 kParticleBufferBytes = 0x20000 + 0x1000;

}  // namespace gowc::spu
