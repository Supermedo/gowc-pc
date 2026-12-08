// SuperMedo God of War Collection PC - shared by GOW1 and GOW2: the hero's water effects' particles (the bubbles'
// refill and the ripples' emit). See hero_water_fx.cpp.
#pragma once
#include "gow1/engine/c13_part.h"
#include "gow1/engine/object.h"

namespace gowc::engine {

// every particle the bubbles' system holds (+0x15c) restarted one step back, still (GOW1 0xd523c / GOW2 0xdf094)
void hero_bubbles_fill_part(C13Part* part);
// `rate` more ripples (the fraction kept in *carry): each born now at `pos`, still, facing x and z
// (GOW1 0xd63a0 / GOW2 0xe02d0)
void hero_ripples_emit_part(f32 rate, be<f32>* carry, C13Part* part, Vec4 pos);

}  // namespace gowc::engine
