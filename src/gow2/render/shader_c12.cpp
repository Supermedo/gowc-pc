// SuperMedo God of War Collection PC - decompiled GOW2: two GOW2-only shader vtable slots.
#include "gowc/types.h"
#include "gow1/render/compiled_shader.h"
#include "gow1/render/draw_list.h"
#include "gow1/render/gfx.h"
#include "gow1/render/shader.h"
#include "gow1/render/shader_hashes.h"

extern "C" {
extern gowc::render::CommonParamHashes g_0060e3a8;   // the common parameter hashes (GOW1 0x7d3200)
extern gowc::u8 g_006b6490[0x21d0];                  // the shaders' tables (+0x2048 the skip-alpha-test byte, +0x2080 the bone hashes)
}

namespace gowc::render {

namespace {
u32 wd(u32 a, u32 off) { return *ptr<be<u32>>(a + off); }
u32 table_word_c12(u32 off) { return *reinterpret_cast<const be<u32>*>(g_006b6490 + off); }
}  // namespace

// @gow2 0017f690  (a shader's slot 0x20; GOW1 model_shader_bind 0x2130e8 with GOW2's tests) the passes the entry's
// material takes: none without one, one with the alpha test skipped (tables +0x2048), else one per record (+8),
// twice that for a one-record material without its byte +0xce that (kind 1) has its byte +0x69 set or (any other
// kind) has key bits 53..54 == 2 or +4 set, and blends (+0x44) with mode 0 or 3
void shader_bind_passes_c12(Shader* self, u32 entry) {
    const auto* item = ptr<const DrawEntry>(entry);
    const u32 mat = u32(item->_08);
    self->unk_34 = 1;
    if (!mat) {
        self->pass_count = 0;
        return;
    }
    if (g_006b6490[0x2048]) {
        self->pass_count = 1;
        return;
    }
    if (wd(mat, 8) == 1 && !ptr<u8>(mat)[0xce]) {
        bool twice;
        if (wd(mat, 0) == 1) twice = ptr<u8>(mat)[0x69] != 0;
        else twice = ((u64(item->key) >> 53) & 3) == 2 || wd(mat, 4) != 0;
        if (twice) {
            const u32 blend = wd(mat, 0x44);
            if (blend == 0 || blend == 3) self->unk_34 = 2;
        }
    }
    self->pass_count = s32(wd(mat, 8) * u32(self->unk_34));
}

// @gow2 0017fc00  (a shader's slot 0x0c, set_constants) kind 0: g_gfx's 2D projection (+0x50) as g_Projection;
// any other kind: the item's skin transforms (its node's +0x18 / +0x1c by key bit 63; none: nothing), one per bone
// of the stream (hashes from the tables' +0x2080), or the first only with fewer than two bones
void shader_set_skin_c12(Shader*, s32, const DrawEntry* item, u32 kind, u32, ConstWriter* w) {
    if (kind == 0) {
        const_writer_put64(w, g_0060e3a8.projection, ptr<u8>(addr_of(g_gfx.get())) + 0x50);
        return;
    }
    const u32 node = addr_of(item->node.get());
    const u32 joints = wd(node, 0x18 + u32(u64(item->key) >> 63) * 4);
    if (!joints) return;
    const u32 bones = wd(node, 0x14) + 0x30;   // the stream's bone list {_, first, last}
    const u32 first = wd(bones, 4);
    if (!first || wd(bones, 8) - first + 3 <= 6) {
        const_writer_put64(w, table_word_c12(0x2080), ptr<void>(joints));
        return;
    }
    u32 i = 0;
    do {
        const u32 index = wd(wd(bones, 4) + i * 4, 0);
        const_writer_put64(w, table_word_c12(0x2080 + i * 4), ptr<u8>(joints) + index * 64);
        ++i;
        if (!wd(bones, 4)) break;
    } while (u32(s32(wd(bones, 8) - wd(bones, 4)) >> 2) > i);
}

}  // namespace gowc::render
