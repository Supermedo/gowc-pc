// SuperMedo God of War Collection PC - decompiled GOW1: tweak templates (see tweak_template.cpp).
#pragma once
#include "gow1/vfs/variables.h"
namespace gowc::mem { struct Pool; }

namespace gowc::vfs {

struct TweakTemplate;
struct TweakTemplateVt {
    void (*dtor)(TweakTemplate* self);      // 0x00
    void (*destroy)(TweakTemplate* self);   // 0x04
    void (*slot_08)(TweakTemplate* self);
    void (*slot_0c)(TweakTemplate* self);
    void (*slot_10)(TweakTemplate* self);   // derived templates: TemplateInstance* (self, dir path, name, ref num)
                                            // makes an instance
    void (*slot_14)(TweakTemplate* self);   // (self, dir path, name, TemplateInstance*): its directory again
    void (*slot_18)(TweakTemplate* self);
};

// a member: a variable over the field at 'offset' of an instance
struct TemplateMember {
    bep<TemplateMember> next;   // 0x00
    bep<TemplateMember> prev;   // 0x04
    bep<Var> var;               // 0x08
    be<u32> offset;             // 0x0c
};

// an action object (type 1): "Create Instance"
struct Action : Object {
    bfn<void(void*)> fn;        // 0x10
    bep<void> target;           // 0x14
    be<u32> _18;
    be<u32> _1c;
};

static_assert(sizeof(Action) == 0x20);
extern const ObjectVt k_action_base_vt;   // 0x4d0f48
extern const ObjectVt k_action_vt;        // 0x4d0f30

struct MemberList {
    bep<TemplateMember> next;
    bep<TemplateMember> prev;
};

struct TemplateDir : Dir {
    bep<Action> action;          // 0x24
    bep<TweakTemplate> tmpl;     // 0x28
    bep<Var> ref_num;            // 0x2c
    be<u32> _30;
};
static_assert(sizeof(TemplateDir) == 0x34);
TemplateDir* template_dir_new(Dir* parent, const char* name);   // inlined: made (type 5), not added yet

struct TweakTemplate {
    bep<const TweakTemplateVt> vt;   // 0x00
    MemberList members;              // 0x04 the list head
    be<u32> _0c;                     // 0x0c
    be<u16> ref_num;                 // 0x10 instances made
    char name[0x22];                 // 0x12
    be<u32> _34;
    bep<TemplateDir> dir;            // 0x38
};
static_assert(sizeof(TweakTemplate) == 0x3c);

// an instance made from a template (the game's own structure starts with this)
struct TemplateInstance;
void instance_apply_none(TemplateInstance* self, void* data, s32 n);   // 0x34c7e8 trap
struct TemplateInstanceVt {
    void (*dtor)(TemplateInstance* self);                 // 0x00
    void (*destroy)(TemplateInstance* self);              // 0x04
    void (*set_dir)(TemplateInstance* self, Dir* dir);    // 0x08 (null: none yet)
    void (*apply)(TemplateInstance* self, void* data, s32 n) = instance_apply_none;   // 0x0c
};
struct TemplateInstance {
    bep<const TemplateInstanceVt> vt;   // 0x00
    u8 _04[4];
    bep<void> dir_block;                // 0x08 a pool block freed with the instance (null: none)
    bep<mem::Pool> dir_pool;            // 0x0c its pool
    be<u16> uses;                       // 0x10
    be<u16> ref_num;                    // 0x12
};
static_assert(sizeof(TemplateInstance) == 0x14);
void instance_nothing(TemplateInstance*, Dir*);   // 0x34c7e4 (the base set_dir)
void template_slot_nothing();                     // 0x34c798
void instance_destruct(TemplateInstance* inst);   // 0x34c840 (the base destructor)
extern const TemplateInstanceVt g_template_instance_vt;   // 0x4d0dc8
s32 template_path_apply(const char* path, void* blob, s32 n);   // 0x1c5f70

// an instance's directory (type 6): first the template's member variables, bound to the instance's fields
// when it is opened, then children of its own. Each template type has its own table (vtable 0x4d6dd8 the
// base); a variable that changes calls the directory's slot 0x2c. Made in a pool block of 0x30 with its
// size word first.
struct InstanceDir;
struct InstanceDirVt : ObjectVt {
    void (*changed)(InstanceDir* self);   // 0x2c
};
struct InstanceDir : Dir {
    bep<TweakTemplate> tmpl;              // 0x24
    bep<TemplateInstance> instance;       // 0x28
};
static_assert(sizeof(InstanceDir) == 0x2c);
extern const InstanceDirVt k_instance_dir_vt;   // 0x4d6dd8

// a new instance's directory 'name' under the directory at 'path', with the template type's table
InstanceDir* instance_dir_create(const char* path, const char* name, TweakTemplate* t, TemplateInstance* inst,
                                 const InstanceDirVt* vt);
InstanceDir* instance_dir_create(Dir* parent, const char* name, TweakTemplate* t, TemplateInstance* inst,
                                 const InstanceDirVt* vt);
void instance_dir_remove_at(Dir* d, s32 i);         // 0x1c87e4
s16 instance_dir_remove(Dir* d, Object* child);     // 0x1c8744
void instance_dir_open(Dir* d);                     // 0x34c8d8
Object* instance_dir_child(Dir* d, s32 i);          // 0x1c8904
s16 instance_dir_count(Dir* d);                     // 0x34c79c
void instance_dir_erase_at(Dir* d, s32 i);          // 0x1c888c
void template_base_destruct(TweakTemplate* t);   // 0x34cfc0
void template_base_destroy(TweakTemplate* t);    // 0x34cf90
void instance_dir_destruct(Object* o);              // 0x396bbc
void instance_dir_destroy(Object* o);               // 0x396fb8
// the template's members point at the instance's fields and tell the directory when they change
void template_bind(TweakTemplate* t, InstanceDir* d, TemplateInstance* inst);   // 0x1c8364

// the instance numbered ref_num (made through fn_001ca2c8 first when 'make'), null if none
TemplateInstance* template_instance(TweakTemplate* t, u16 ref_num, bool make);   // 0x1ca3a0
// "Create Instance": the instance numbered by InstanceRefNum, made when new, its directory
// "/TweakTemplates/<name>/<%03d>" made again when gone, else used once more; noted on the level's frame
TemplateInstance* template_create_instance(TweakTemplate* t);                    // 0x1ca0f4

void tweak_template_construct(TweakTemplate* t, const char* name);                              // 0x1ca4b4
Var* template_add_f32(TweakTemplate* t, u32 hash, const void* base, const void* field);         // 0x1c960c
Var* template_add_u16(TweakTemplate* t, u32 hash, const void* base, const void* field);         // 0x1c9870
Var* template_add_u8(TweakTemplate* t, u32 hash, const void* base, const void* field);          // 0x1c9ca4
Var* template_add_s16(TweakTemplate* t, u32 hash, const void* base, const void* field);         // 0x1c9e14
Var* template_add_s32(TweakTemplate* t, u32 hash, const void* base, const void* field);         // 0x1c9f84
Var* template_add_s8(TweakTemplate* t, u32 hash, const void* base, const void* field);          // 0x1c9b34
Var* template_add_f16(TweakTemplate* t, u32 hash, const void* base, const void* field);         // 0x1c8c14
Var* template_add_bits(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 mask);   // 0x1c8d68
Var* template_add_bits16(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 mask);   // 0x1c8e8c
Var* template_add_unorm16(TweakTemplate* t, u32 hash, const void* base, const void* field);     // 0x1c99e0
Var* template_add_choice8(TweakTemplate* t, u32 hash, const void* base, const void* field, const void* list_a,
                          const void* list_b);                                                   // 0x1c90d4
Var* template_add_choice(TweakTemplate* t, u32 hash, const void* base, const void* field, const void* list_a,
                         const void* list_b);                                                             // 0x1c9208
Var* template_add_flag(TweakTemplate* t, u32 hash, const void* base, const void* field);        // 0x1c933c
Var* template_add_u32(TweakTemplate* t, u32 hash, const void* base, const void* field);         // 0x1c949c
Var* template_add_f32_vec(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 mask,
                          const char* letters);                                                  // 0x1c9778
void template_end_group(TweakTemplate* t);                                                       // 0x1c84e8 nothing
void template_members_clear(TweakTemplate* t);                                                   // 0x1c84ec
Var* template_add_string(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 size);   // 0x1c89c4
Var* template_add_string_nf(TweakTemplate* t, u32 hash, const void* base, const void* field, u32 size);   // 0x1c8aec flag 0
void template_add_instance_name(TweakTemplate* t);                                              // 0x1caf30
TemplateInstance* template_find_named(TweakTemplate* t, const char* name);                      // 0x1cab80
void string_var_construct_hashed(StringVar* v, u32 hash, char* buf, u32 size, u32 flag);        // 0x1c2ed0

}  // namespace gowc::vfs
