// SuperMedo God of War Collection PC - decompiled GOW1: the WWS job library's command-list checker
// (see command_checker.cpp).
#pragma once
#include "gowc/types.h"

namespace gowc::wws {

s32 command_disassemble(u64 word, u32 flags, s32 max_contention);              // 0x23ed78
void command_list_check(u32 ea, u32 words, u32 flags, s32 max_contention);     // 0x23d510

}  // namespace gowc::wws
