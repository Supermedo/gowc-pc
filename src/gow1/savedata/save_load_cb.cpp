// SuperMedo God of War Collection PC - decompiled GOW1 and GOW2 (shared): the AUTO_LOAD thread's callbacks and the
// save utility's answer kept in the save manager (moved from game/effects_misc.cpp: GOW2's
// AUTO_LOAD thread 0x14704c calls the same three).
#include <cstring>

#include "gow1/core/log.h"
#include "gow1/platform/trophy.h"
#include "gow1/savedata/save_data.h"
#include "sdk/ps3_api.h"
#include "sdk/savedata.h"

namespace gowc::game {

namespace {

// the save data's key for its secure files
constexpr u8 kSecureFileId[16] = {0x82, 0x21, 0x42, 0xd2, 0x27, 0x74, 0x97, 0x06,
                                  0x62, 0x25, 0x46, 0xe6, 0xe7, 0x20, 0x06, 0x27};

}  // namespace

// @gow1 000fc6bc @gow2 00146c9c  the utility's answer: 0 loaded; a callback's own error keeps the callback's result, else 4
void save_set_result(SaveManager* m, s32 ret) {
    m->sdk_result = u32(ret);
    if (ret != 0) {
        if (u32(ret) == kCellSaveDataErrorCbResult) return;
        m->result = 4;
        return;
    }
    m->result = 0;
}

// @gow1 000fd5ec @gow2 00147bcc  the auto-load's stat callback: enough space (the trophies' and, for new data, the files'), then
// the directory's files against the manager's (name and size)
void save_auto_load_stat(CellSaveDataCBResult* cb, CellSaveDataStatGet* get, CellSaveDataStatSet* set) {
    auto* m = static_cast<SaveManager*>(cb->userdata.get());
    m->bound_elsewhere = (u32(get->bind) & 0x300) != 0 ? 1 : 0;
    u32 need = u32(platform::trophy_required_space_kb());
    const bool fresh = u32(get->isNewData) != 0;
    if (fresh) {
        s32 kb = 0;
        for (s32 i = 0; i < s32(m->file_count); ++i) kb += (s32(u32(m->files.get()[i].size)) + 0x3ff) / 0x400;
        need += u32(kb + s32(get->sysSizeKB));
    }
    const u32 free_kb = u32(s32(get->hddFreeSizeKB));
    if (need > free_kb) {
        const s32 more = s32(need - free_kb);
        m->need_kb = more;
        cb->errNeedSizeKB = -more;
        cb->result = kCellSaveDataCbErrNoSpace;
        m->result = 2;
        core::log_printf("Save needs %d KB HDD space more (%d KB free)\n", -s32(cb->errNeedSizeKB),
                         s32(get->hddFreeSizeKB));
        return;
    }
    if (fresh) {
        cb->result = kCellSaveDataCbErrNoData;
        m->result = 1;
        return;
    }
    if (u32(get->fileListNum) >= u32(get->fileNum) && s32(m->file_count) == s32(u32(get->fileNum))) {
        for (u32 i = 0; i < u32(get->fileListNum); ++i) {
            const CellSaveDataFileStat& f = get->fileList.get()[i];
            SaveFile* match = nullptr;
            for (s32 k = 0; k < s32(m->file_count); ++k) {
                SaveFile* sf = &m->files.get()[k];
                if (std::strcmp(f.fileName, sf->name.get()) == 0) {
                    match = sf;
                    break;
                }
            }
            if (match && s64(u64(f.size)) == s64(s32(u32(match->size)))) {
                m->files_ok = u32(m->files_ok) + 1;
                match->mtime = s64(f.mtime);
                continue;
            }
            core::log_printf("Corrupt: %s [%d]\n", f.fileName, s32(u64(f.size)));
            m->files_bad = u32(m->files_bad) + 1;
        }
        if (u32(m->files_bad) == 0 && s32(u32(m->files_ok)) == s32(m->file_count)) {
            set->setParam = nullptr;
            set->reCreateMode = 1;
            cb->result = kCellSaveDataCbOkNext;
            return;
        }
        core::log_printf("Invalid Save: [%d / %d]\n", s32(u32(m->files_ok)), s32(u32(m->files_bad)));
    }
    cb->result = kCellSaveDataCbErrBroken;
    m->result = 3;
}

// @gow1 000fcd38 @gow2 00147318  the auto-load's file callback: the master, the chosen slot's file and the icon, one a call
void save_auto_load_file(CellSaveDataCBResult* cb, CellSaveDataFileGet*, CellSaveDataFileSet* set) {
    auto* m = static_cast<SaveManager*>(cb->userdata.get());
    cb->result = kCellSaveDataCbOkLast;
    for (u32 i = m->file_cursor; s32(i) < s32(m->file_count); i = m->file_cursor) {
        SaveFile* f = &m->files.get()[i];
        const u32 kind = f->kind;
        if (kind != 1 && u32(m->slot) != i) {
            m->file_cursor = i + 1;
            continue;
        }
        if (kind == 2) {
            set->fileType = kCellSaveDataFileTypeIcon0;
        } else {
            set->fileType = kCellSaveDataFileTypeSecure;
            std::memcpy(set->secureFileId, kSecureFileId, sizeof(kSecureFileId));
            set->fileName = f->name.get();
        }
        set->fileOperation = kCellSaveDataFileOpRead;
        set->fileBuf = f->buffer.get();
        set->fileBufSize = u32(f->size);
        set->fileSize = u32(f->size);
        set->reserved = nullptr;
        set->fileOffset = 0;
        core::log_printf("LOADING: %s\n", f->name.get());
        cb->result = kCellSaveDataCbOkNext;
        m->file_cursor = u32(m->file_cursor) + 1;
        return;
    }
}

}  // namespace gowc::game
