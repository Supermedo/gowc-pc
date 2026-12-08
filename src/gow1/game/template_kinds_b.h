// SuperMedo God of War Collection PC - what game_templates_b2.cpp needs of the tweak
// template kinds kept in game_templates.cpp's anonymous namespace (the accessors sit at the end of that file)
#pragma once
#include "gow1/vfs/tweak_template.h"

namespace gowc::game {

struct TemplateKindExt {
    const vfs::TemplateInstanceVt* vt;                          // the instances' table
    const vfs::InstanceDirVt* dir_vt;                           // their directories' table
    void (*init)(vfs::TemplateInstance* inst, const char* path);   // the defaults (null: none)
};

TemplateKindExt eye_attack_kind_ext();
TemplateKindExt play_fx_kind_ext();
TemplateKindExt repeat_press_kind_ext();
TemplateKindExt timed_press_kind_ext();
TemplateKindExt concussion_kind_ext();
TemplateKindExt sub_track_kind_ext();
TemplateKindExt grow_char_kind_ext();
TemplateKindExt cloth_kind_ext();

}  // namespace gowc::game
