// SuperMedo God of War Collection PC - decompiled GOW1: effect files ('cfx' assets). An effect file is a
// list of techniques; each holds passes, render-state blocks and parameter blocks, read from the file by
// a family of readers (0x3c13d8 and the ones it calls). Parameter values are polymorphic: numbers (up to
// 16 floats), structures (named members plus raw data) and strings.
#pragma once
#include "gowc/types.h"
#include "gow1/assets/embedded_asset.h"
#include "gow1/game/std_string.h"
#include "gow1/render/shared_count.h"
#include "sdk/ps3std/vector.h"

namespace gowc::core {
struct Reader;
struct Stream;
}

namespace gowc::render {

// ---- parameter values (base vtable 0x4d7f88)
struct EffectValue;
struct EffectValueVt {
    void (*dtor)(EffectValue* self);                              // 0x00
    void (*destroy)(EffectValue* self);                           // 0x04
    void (*write)(EffectValue* self, core::Stream* s);            // 0x08
};
struct EffectValue {
    bep<const EffectValueVt> vt;   // 0x00
    be<u32> type;                  // 0x04 the file's type code (0..14 numbers, 15 string, 16 structure)
};

// types 0..14 (vtable 0x4d7f70)
struct EffectNumber : EffectValue {
    u8 flags[4];        // 0x08 four booleans
    be<f32> value[16];  // 0x0c
};
static_assert(sizeof(EffectNumber) == 0x4c);

// a named value
struct EffectParam {
    game::StdString name;            // 0x00
    SharedPtr<EffectValue> value;    // 0x1c
    EffectParam(const EffectParam& o);
    EffectParam& operator=(const EffectParam& o);
    ~EffectParam();
};
static_assert(sizeof(EffectParam) == 0x24);

// type 16 (vtable 0x4d7f58)
struct EffectStruct : EffectValue {
    ps3std::vector<EffectParam> members;   // 0x08
    be<u32> size;                          // 0x18
    bep<u8> data;                          // 0x1c
};
static_assert(sizeof(EffectStruct) == 0x20);

// types 15 and 17, stored as 15 (vtable 0x4d7f40)
struct EffectString : EffectValue {
    game::StdString text;   // 0x08
};
static_assert(sizeof(EffectString) == 0x24);

// ---- the file's structure
struct EffectNames {
    game::StdString name;       // 0x00
    game::StdString semantic;   // 0x1c
    EffectNames(const EffectNames& o);
    EffectNames& operator=(const EffectNames& o);
    ~EffectNames();
};
static_assert(sizeof(EffectNames) == 0x38);

// a render state set by name ("AlphaBlendEnable", ... "Convolution"; -1 for an unknown name)
struct EffectState {
    EffectNames names;               // 0x00
    be<u32> state;                   // 0x38
    SharedPtr<EffectValue> value;    // 0x3c
    EffectState(const EffectState& o);
    EffectState& operator=(const EffectState& o);
    ~EffectState();
};
static_assert(sizeof(EffectState) == 0x44);

struct EffectPassBody {
    EffectNames names;                       // 0x00
    ps3std::vector<EffectState> states;      // 0x38
    ps3std::vector<EffectParam> params;      // 0x48
    EffectPassBody(const EffectPassBody& o);
    EffectPassBody& operator=(const EffectPassBody& o);
    ~EffectPassBody();
};
static_assert(sizeof(EffectPassBody) == 0x58);

struct EffectPass {
    EffectNames names;                         // 0x00
    ps3std::vector<EffectPassBody> bodies;     // 0x38
    EffectPass(const EffectPass& o);
    EffectPass& operator=(const EffectPass& o);
    ~EffectPass();
};
static_assert(sizeof(EffectPass) == 0x48);

struct EffectStateBlock {
    EffectNames names;                    // 0x00
    ps3std::vector<EffectState> states;   // 0x38
    EffectStateBlock(const EffectStateBlock& o);
    EffectStateBlock& operator=(const EffectStateBlock& o);
    ~EffectStateBlock();
};
static_assert(sizeof(EffectStateBlock) == 0x48);

struct EffectParamBlock {
    EffectNames names;                    // 0x00
    ps3std::vector<EffectParam> params;   // 0x38
    EffectParamBlock(const EffectParamBlock& o);
    EffectParamBlock& operator=(const EffectParamBlock& o);
    ~EffectParamBlock();
};
static_assert(sizeof(EffectParamBlock) == 0x48);

struct EffectTechnique {
    be<u32> id;                                       // 0x00
    ps3std::vector<EffectPass> passes;                // 0x04
    ps3std::vector<EffectStateBlock> state_blocks;    // 0x14
    ps3std::vector<EffectParamBlock> param_blocks;    // 0x24
    EffectTechnique(const EffectTechnique& o);
    EffectTechnique& operator=(const EffectTechnique& o);
    ~EffectTechnique();
};
// construct from an id and copies of the three vectors (the inlined vector copies of 0x20b494)
void effect_technique_construct(EffectTechnique* t, u32 id, const ps3std::vector<EffectPass>* passes,
                                const ps3std::vector<EffectStateBlock>* state_blocks,
                                const ps3std::vector<EffectParamBlock>* param_blocks);   // 0x20b494 / 0x2091b4
static_assert(sizeof(EffectTechnique) == 0x34);

// the asset (vtable 0x4d7f30)
struct EffectFile;
struct EffectFileVt {
    void (*dtor)(EffectFile* self);
    void (*destroy)(EffectFile* self);
};
struct EffectFile {
    bep<const EffectFileVt> vt;                       // 0x00
    ps3std::vector<EffectTechnique> techniques;       // 0x04
};
static_assert(sizeof(EffectFile) == 0x14);

// a string written as a 7-bit length and its characters, built in s (constructed in place)
void read_string_into(game::StdString* s, core::Reader* r);   // 0x3b6698
EffectValue* read_effect_value(core::Reader* r);              // 0x20ad44 (null for an unknown type)
// the asset manager's cfx factory
void effect_factory(const assets::AssetFactoryParams* p, bep<assets::AssetObject>* result);   // 0x20bf18
void effect_technique_write(const EffectTechnique* t, core::Stream* s);   // 0x20a288
void effect_file_write(const EffectFile* f, core::Stream* s);              // 0x20a688
void effect_file_copy(EffectFile* d, const EffectFile* s);                 // 0x20a75c

// ---- building effects in code (no callers in GOW1)
void effect_names_construct(EffectNames* n, const game::StdString* name, const game::StdString* semantic);
void effect_param_construct(EffectParam* p, const game::StdString* name, EffectValue* value);
void effect_state_construct_head(EffectState* s, const game::StdString* name, const game::StdString* semantic);
void effect_state_construct(EffectState* s, const EffectState* head, EffectValue* value);
void effect_pass_body_construct(EffectPassBody* b, const game::StdString* name, const game::StdString* semantic,
                                const ps3std::vector<EffectState>* states, const ps3std::vector<EffectParam>* params);
void effect_pass_construct(EffectPass* p, const game::StdString* name, const game::StdString* semantic,
                           const ps3std::vector<EffectPassBody>* bodies);
void effect_state_block_construct(EffectStateBlock* b, const game::StdString* name, const game::StdString* semantic,
                                  const ps3std::vector<EffectState>* states);
void effect_param_block_construct(EffectParamBlock* b, const game::StdString* name, const game::StdString* semantic,
                                  const ps3std::vector<EffectParam>* params);
void effect_file_construct(EffectFile* f, const ps3std::vector<EffectTechnique>* techniques);
void effect_file_construct_read(EffectFile* f, core::Reader* r);
void effect_vector_construct(ps3std::vector<u8>* v);
void effect_value_construct(EffectValue* v, u32 type);
void effect_number_construct(EffectNumber* n, u32 type);
void effect_string_construct(EffectString* v, const game::StdString* text);
void effect_string_construct_read(EffectString* v, core::Reader* r);
void effect_struct_construct(EffectStruct* v, u32 size, const void* data, const ps3std::vector<EffectParam>* members);
void effect_struct_read(EffectStruct* v, core::Reader* r);
EffectState* effect_find_state(const ps3std::vector<EffectState>* states, const game::StdString* name);

}  // namespace gowc::render
