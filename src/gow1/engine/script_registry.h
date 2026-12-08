// SuperMedo God of War Collection PC - decompiled GOW1: the script object type table (script_registry.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::engine {

// script entity classes: registered by name hash at start-up; the factory is called when a level names the class
void register_script_type(const char* name, void (*factory)());   // 0x15bd54
// the type named `name` (if registered) given a class-4 object's data and flags
void script_type_setup(const char* name, void* data, u16 flags);   // 0x15bc78
// a script type's data: `count` words from byte `offset` byte-swapped in place (the file's little-endian)
void script_data_swap(void* data, u32 offset, u32 count);
// the flag with which a class-4 object's data is in the file's byte order (its factory swaps it)
inline constexpr u16 kScriptDataLittleEndian = 0x10;

}  // namespace gowc::engine
