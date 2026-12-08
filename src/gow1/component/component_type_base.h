// SuperMedo God of War Collection PC - decompiled GOW1: the component-type base class (vtable 0x4d85b8,
// component/component_type_base.cpp).
#pragma once
#include "gow1/component/component.h"

namespace gowc::component {

extern const ComponentTypeVt g_component_type_base_vt;   // 0x4d85b8

void component_type_base_construct(ComponentType* self, const be<u64>* id);   // 0x26b1dc id: 16 bytes
void component_type_base_destruct(ComponentType* self);    // 0x26afa8 / 0x26b0a0
void component_type_base_destroy(ComponentType* self);     // 0x26ae9c
// the copy constructor (inlined into the DefaultShader copy 0x3d09f8): the id, both PropEntry vectors
void component_type_base_copy(ComponentType* self, const ComponentType* from);

// the engine's component class on it (vtable 0x4d8270): only its destructors
extern const ComponentTypeVt g_component_engine_base_vt;   // 0x4d8270
void component_engine_base_destruct(ComponentType* self);   // 0x3c8250
void component_engine_base_destroy(ComponentType* self);    // 0x3c820c

}  // namespace gowc::component
