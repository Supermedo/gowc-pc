// SuperMedo God of War Collection PC - decompiled GOW1: compiled RSX shader programs as the engine's effect
// files carry them (the binary blob of a VertexShader / PixelShader state), and their parameter tables.
//
// Binary layout (big-endian): a 0x20-byte header, then the microcode, then optional blocks chosen by the
// header's flags:
//   +0x08 u16 microcode size   +0x0a u8 kind (0 vertex, 1 fragment)   +0x0b u8 flags
//   +0x0c.. the program's configuration (vertex: +0x0c u16, +0x0e u8, +0x18 u16; fragment: +0x0c..+0x1c)
//   flags & 1: default constants: u16 block size, u16 count, u16 registers[count], then 16-byte vectors
//              (16-aligned from the start of the binary)
//   flags & 2: parameters: u16 block size, u16 count, u16 string bytes, then {u32 name, u16 parent,
//              u16 register} per parameter, then the name strings
//   flags & 4: parameter types: u16 block size(?), u16 _, then {u16 type, u16 _, u16 flags, u16 count}
// Program is the parsed view (0x30 bytes, on the compiler's stack).
#pragma once
#include "gowc/types.h"
#include "sdk/ps3std/vector.h"

namespace gowc::render {

struct ProgramBinary {
    u8 _00[8];
    be<u16> ucode_size;   // 0x08
    u8 kind;              // 0x0a 0 vertex, 1 fragment
    u8 flags;             // 0x0b
};

struct Program {
    bep<const ProgramBinary> binary;   // 0x00
    bep<const u8> ucode;               // 0x04 binary + 0x20
    be<u32> default_count;             // 0x08
    bep<const be<u16>> default_regs;   // 0x0c
    bep<const be<f32>> default_values; // 0x10 4 floats each
    be<u32> param_count;               // 0x14
    bep<const u8> params;              // 0x18 {u32 name, u16 parent, u16 register}
    u8 _1c[4];
    bep<const u8> param_regs;          // 0x20
    bep<const char> strings;           // 0x24
    u8 _28[4];
    bep<const u8> param_types;         // 0x2c {u16 type, u16 _, u16 flags, u16 count}
};
static_assert(sizeof(Program) == 0x30);

// the vertex program's configuration (VertexConfig in a pass's data)
struct VertexConfig {
    be<u16> _00;               // binary+0x18
    be<u16> instructions;      // ucode size / 16
    be<u16> _04;               // binary+0x0c
    u8 _06, _07;               // binary+0x0e, (not written)
};
static_assert(sizeof(VertexConfig) == 8);

// the fragment program's configuration (FragmentConfig)
struct FragmentConfig {
    be<u32> _00;   // (not written)
    be<u32> _04;   // binary+0x0c
    be<u16> _08;   // binary+0x10
    be<u16> _0a;   // binary+0x12
    be<u16> _0c;   // binary+0x14
    u8 _0e[2];
    be<u32> control;   // binary+0x18 (bit 15 cleared by the compiler)
    u8 temp_registers; // binary+0x1c (or the pass's TempRegisterCount parameter)
    u8 _15[3];
};
static_assert(sizeof(FragmentConfig) == 0x18);

// Cg enumerants
enum : u32 {
    kCgIn = 0x1001, kCgOut = 0x1002, kCgInOut = 0x1003,
    kCgMixed = 0x1004, kCgVarying = 0x1005, kCgUniform = 0x1006, kCgConstant = 0x1007,
};

s32 program_parse(const void* binary, u32 size, Program* p);                 // 0x234140 0, or -1
s32 program_vertex_config(const Program* p, VertexConfig* out);             // 0x2342c0
s32 program_fragment_config(const Program* p, FragmentConfig* out);         // 0x234310
u32 program_kind(const Program* p);                                         // 0x2342b4
s32 program_vertex_input_mask(const Program* p, be<u32>* out);              // 0x23436c
s32 program_vertex_output_mask(const Program* p, be<u32>* out);             // 0x234394
u32 program_ucode_size(const Program* p);                                   // 0x2343bc
const u8* program_ucode(const Program* p);                                  // 0x2343c8
u32 program_default_count(const Program* p);                               // 0x2343d0
void program_default(const Program* p, u32 i, be<u16>* reg, const be<f32>** values);   // 0x2343d8
u32 program_param_count(const Program* p);                                  // 0x234444
void program_param_register(const Program* p, u32 i, be<u16>* reg, const be<f32>** values);   // 0x23444c
void program_param_name(const Program* p, u32 i, char* buf, be<u32>* size); // 0x2346f4
u16 program_param_unit(const Program* p, u32 i);                            // 0x23442c
u32 program_find_param(const Program* p, const char* name);                 // 0x23494c index or -1
u16 program_param_type(const Program* p, u32 i);                            // 0x232a60
u16 program_param_resource(const Program* p, u32 i);                        // 0x232a8c
u16 program_param_variability(const Program* p, u32 i);                     // 0x232ab8
u16 program_param_direction(const Program* p, u32 i);                       // 0x232b18
u16 program_param_array_size(const Program* p, u32 i);                      // 0x232b6c
void program_param_fragment_slot(const Program* p, u32 i, be<u16>* out);   // 0x234634
s32 program_binary_size(const ProgramBinary* b);                            // 0x234690
bool program_param_is_array(const Program* p, u32 i);                       // 0x232b98

// a shader parameter's name hash: CRC-32 (reflected 0xedb88320) from ~0, no final inversion;
// ~0 for a null or empty name
u32 param_hash(const char* name);   // 0x20e5f0

// registers per element and elements of each Cg type from CG_FLOAT (0x401) on (0x479048)
extern const u32 kCgTypeRegisters[119];
extern const u32 kCgTypeElements[119];

// a vertex program's uniform parameter: {hash, size, register, 0}
struct VertexParam {
    be<u32> hash;
    be<u32> size;
    be<u32> reg;
    be<u32> _0c;
};
static_assert(sizeof(VertexParam) == 0x10);

// the vertex program's uniform parameters into 'out' (0x227990)
void program_vertex_params(const Program* p, ps3std::vector<VertexParam>* out);

}  // namespace gowc::render
