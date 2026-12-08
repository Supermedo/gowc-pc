// SuperMedo God of War Collection PC - decompiled GOW2: the SMPD plugin's named items (function 32).
// Included by src/gow1/sound/smpd.cpp in the gow2 build only (inside its anonymous namespace): GOW2 drops
// GOW1's function 22 (smpd_item, now a nop at 0x2d24e4) and stores items through this new function 32, in
// 0x20-byte slots at g_state+0x514 (ItemSlot: id, name[0x18], vol).

// @gow2 002d43c4  function 32: a named item for the game (called like a Plugin grain: b the name, c the sound's
// handler). A free slot (id 0) takes a new id, the handler's vol_base and the name (0x18 characters); the id is
// collected for the play under way or queued behind voice `a`. 0 also when all 4 slots are in use.
s32 smpd_item_named(u32 a, u32 name, u32 handler, u32, u32) {
    s32 i = 0;
    while (u32(g_state.items[i].id) != 0) {
        if (++i == 4) return 0;
    }
    const u32 id = object_assign_id(item_at(i), kKindItem, u32(i));
    ItemSlot& it = g_state.items[i];
    it.vol = s16(ptr<snd::SoundHandler>(handler)->vol_base);
    it.id = id;
    std::strncpy(it.name, ptr<const char>(name), 0x18);
    const s32 n = g_collect_count;
    if (n >= 0) {
        g_collect_count = n + 1;
        collected()[n] = id;
    } else {
        queue_pending(a, id);
    }
    publish_state();
    return 0;
}
