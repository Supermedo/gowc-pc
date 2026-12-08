// SuperMedo God of War Collection PC - decompiled GOW1: the save threads (0xfc760-0xfdc9c): AUTO_SAVE writes the
// master, the chosen DATA file and the icon (all six files when the directory did not match), AUTO_RC_SAVE
// makes the save data directory again from scratch; each reports to the save manager and lets the run loop go
// on (g_sysutil->_05) when it ends. The AUTO_LOAD thread and its callbacks are in game/effects_misc.cpp (A).
#include <cstring>

#include "gow1/core/log.h"
#include "gow1/platform/sysutil_manager.h"
#include "gow1/platform/trophy.h"
#include "gow1/savedata/save_data.h"
#include "sdk/ps3_api.h"
#include "sdk/savedata.h"

namespace gowc::ps3std {
s64 time_f(s64* tloc);   // 0x326418
}

namespace gowc::savedata {

using game::SaveFile;
using game::SaveManager;

SaveClock g_save_clock;   // @gow1 00562570 @gow2 0058e278

namespace {

// the secure files' key
const u8 kSecureFileId[16] = {   // @gow1 00474698 @gow2 004b9af8
    0x82, 0x21, 0x42, 0xd2, 0x27, 0x74, 0x97, 0x06, 0x62, 0x25, 0x46, 0xe6, 0xe7, 0x20, 0x06, 0x27,
};

// the save directory (GOW1 0x481e58, GOW2 0x4c42e0: the only difference of the two games' save threads)
#if GOWC_GAME == 2
const char kDirName[] = "BCUS98229_GOW2";
#else
const char kDirName[] = "BCUS98229_GOW1";
#endif
const char kTitle[] = "God of War\xc2\xae";   // 0x481fd8 (UTF-8 "God of War(R)")
const char kSubTitle[] = "Game Progress";
const char kDetail[] = "";

// the save directory's PARAM.SFO texts for a new directory
void system_params(CellSaveDataSystemFileParam* p) {
    std::strncpy(p->title, kTitle, 0x80);
    std::strncpy(p->subTitle, kSubTitle, 0x80);
    std::strncpy(p->detail, kDetail, 0x400);
    std::memcpy(p->listParam, "_UNUSED", 8);
    std::memset(p->reserved, 0, sizeof(p->reserved));
    p->reserved2[3] = 0;
    p->reserved2[0] = 0;
    p->reserved2[1] = 0;
    p->reserved2[2] = 0;
    p->attribute = 0;
}

// KB the save data needs: the trophies', and every file's when the directory is new
u32 needed_kb(const SaveManager* m, bool fresh) {
    u32 need = u32(platform::trophy_required_space_kb());
    if (fresh) {
        s32 kb = 0;
        for (s32 i = 0; i < s32(m->file_count); ++i) kb += (s32(u32(m->files.get()[i].size)) + 0x3ff) / 0x400;
        need += u32(kb);
    }
    return need;
}

void no_space(CellSaveDataCBResult* cb, SaveManager* m, CellSaveDataStatGet* get, u32 need) {
    const s32 more = s32(need - u32(s32(get->hddFreeSizeKB)));
    m->need_kb = more;
    cb->errNeedSizeKB = -more;
    cb->result = kCellSaveDataCbErrNoSpace;
    m->result = 2;
    core::log_printf("Save needs %d KB HDD space more. HDD KB free: %d.\n", -s32(cb->errNeedSizeKB),
                     s32(get->hddFreeSizeKB));
}

// a file's write (or delete) request
void file_request(CellSaveDataFileSet* set, const SaveFile* f) {
    set->fileBuf = f->buffer.get();
    set->fileBufSize = u32(f->size);
    set->reserved = nullptr;
    set->fileSize = u32(f->size);
    set->fileOffset = 0;
    core::log_printf("SAVING: %s\n", f->name.get());
}

}  // namespace

// a CellSaveDataListGet: {dirNum, dirListNum, dirList} with 0x30-byte entries (dirName[0x20], listParam)
struct SaveListGet {
    be<u32> dirNum;          // 0x00
    be<u32> dirListNum;      // 0x04
    be<u32> dirList;         // 0x08
};

// @gow1 000fc760 @gow2 00146d40  (no callers)
void save_dump_list(const void* list_get) {
    const auto* get = static_cast<const SaveListGet*>(list_get);
    core::log_printf(
        "Dump CellSaveDataListGet in the CellSaveDataListCallback or CellSaveDataListCallback--------------------\n");
    core::log_printf("\tget->dirNum : %d\n", s32(get->dirNum));
    core::log_printf("\tget->dirListNum: %d\n", s32(get->dirListNum));
    for (u32 i = 0; i < u32(get->dirListNum); ++i) {
        const char* e = ptr<char>(u32(get->dirList) + i * 0x30);
        core::log_printf("\t%4d  DIRNAME: %s\t\tPARAM: %s\n", i, e, e + 0x20);
    }
}

// @gow1 000fd92c @gow2 00147f0c  AUTO_SAVE's stat callback: enough space; a new directory gets its texts, an old one is
// checked against the manager's files (the file callback rewrites them all when one is missing or wrong)
void save_auto_save_stat(CellSaveDataCBResult* cb, CellSaveDataStatGet* get, CellSaveDataStatSet* set) {
    auto* m = static_cast<SaveManager*>(cb->userdata.get());
    set->reCreateMode = 0;
    set->setParam = &get->getParam;
    const bool fresh = u32(get->isNewData) != 0;
    const u32 need = needed_kb(m, fresh);
    if (need > u32(s32(get->hddFreeSizeKB))) {
        no_space(cb, m, get, need);
        return;
    }
    if (fresh) {
        core::log_printf("Save data %s DOES NOT exist.\n", get->dir.dirName);
        g_save_clock.exists = 0;
        system_params(set->setParam.get());
        cb->result = kCellSaveDataCbOkNext;
        return;
    }
    core::log_printf("Save data %s already exists.\n", get->dir.dirName);
    g_save_clock.exists = 1;
    for (u32 i = 0; i < u32(get->fileListNum); ++i) {
        const CellSaveDataFileStat& f = get->fileList.get()[i];
        bool ok = false;
        for (s32 k = 0; k < s32(m->file_count); ++k) {
            const SaveFile* sf = &m->files.get()[k];
            if (std::strcmp(f.fileName, sf->name.get()) == 0) {
                ok = s64(u64(f.size)) == s64(s32(u32(sf->size)));
                break;
            }
        }
        if (ok) m->files_ok = u32(m->files_ok) + 1;
        else m->files_bad = u32(m->files_bad) + 1;
    }
    if (u32(m->files_bad) == 0 && s32(u32(m->files_ok)) == s32(m->file_count)) {
        cb->result = kCellSaveDataCbOkNext;
        return;
    }
    cb->result = kCellSaveDataCbErrBroken;
    m->result = 3;
}

// @gow1 000fcf68 @gow2 00147548  AUTO_SAVE's file callback: the master, the slot's DATA file and the icon (every file when the
// directory did not match), one a call; in an old directory the first DATA file is deleted before it is written
void save_auto_save_file(CellSaveDataCBResult* cb, CellSaveDataFileGet*, CellSaveDataFileSet* set) {
    auto* m = static_cast<SaveManager*>(cb->userdata.get());
    cb->result = kCellSaveDataCbOkLast;
    u32 i;
    for (;;) {
        i = m->file_cursor;
        if (s32(i) >= s32(m->file_count)) return;
        if (u32(m->files_bad) != 0 || s32(u32(m->files_ok)) != s32(m->file_count)) break;
        const SaveFile& f = m->files.get()[i];
        if (u32(f.kind) == 1 || s32(m->slot) == s32(i)) break;
        m->file_cursor = i + 1;
    }
    const SaveFile* f = &m->files.get()[i];
    g_save_clock.now = ps3std::time_f(nullptr);
    if (u32(m->files.get()[u32(m->file_cursor)].kind) == 2) {
        set->fileType = kCellSaveDataFileTypeIcon0;
    } else {
        set->fileType = kCellSaveDataFileTypeSecure;
        std::memcpy(set->secureFileId, kSecureFileId, sizeof(kSecureFileId));
        set->fileName = f->name.get();
    }
    if (u32(f->kind) == 0 && g_save_clock.exists != 0) {
        set->fileOperation = kCellSaveDataFileOpDelete;
        m->file_cursor = u32(m->file_cursor) - 1;   // the same file again, written
        g_save_clock.exists = 0;
    } else {
        set->fileOperation = kCellSaveDataFileOpWrite;
    }
    file_request(set, f);
    cb->result = kCellSaveDataCbOkNext;
    m->file_cursor = u32(m->file_cursor) + 1;
}

// @gow1 000fd398 @gow2 00147978  AUTO_RC_SAVE's stat callback: the directory made again (reCreateMode 2) with new texts
void save_auto_recreate_stat(CellSaveDataCBResult* cb, CellSaveDataStatGet* get, CellSaveDataStatSet* set) {
    auto* m = static_cast<SaveManager*>(cb->userdata.get());
    set->setParam = &get->getParam;
    set->reCreateMode = 2;
    const bool fresh = u32(get->isNewData) != 0;
    const u32 need = needed_kb(m, fresh);
    if (need > u32(s32(get->hddFreeSizeKB))) {
        no_space(cb, m, get, need);
        return;
    }
    if (fresh) core::log_printf("Save data %s DOES NOT exist - Recreating\n", get->dir.dirName);
    else core::log_printf("Recreating existing save data %s.\n", get->dir.dirName);
    system_params(set->setParam.get());
    cb->result = kCellSaveDataCbOkNext;
}

// @gow1 000fd1ec @gow2 001477cc  AUTO_RC_SAVE's file callback: every file written, one a call
void save_auto_recreate_file(CellSaveDataCBResult* cb, CellSaveDataFileGet*, CellSaveDataFileSet* set) {
    auto* m = static_cast<SaveManager*>(cb->userdata.get());
    const u32 i = m->file_cursor;
    if (s32(i) < s32(m->file_count)) {
        cb->result = kCellSaveDataCbOkNext;
        const SaveFile* f = &m->files.get()[i];
        if (u32(f->kind) == 2) {
            set->fileType = kCellSaveDataFileTypeIcon0;
        } else {
            set->fileType = kCellSaveDataFileTypeSecure;
            std::memcpy(set->secureFileId, kSecureFileId, sizeof(kSecureFileId));
            set->fileName = f->name.get();
        }
        set->fileOperation = kCellSaveDataFileOpWrite;
        file_request(set, f);
    } else {
        cb->result = kCellSaveDataCbOkLast;
    }
    m->file_cursor = u32(m->file_cursor) + 1;
}

namespace {

// the utility's buffer: the file list (PS3: on the thread's stack, count * 0x38 bytes)
CellSaveDataSetBuf* set_buf(CellSaveDataSetBuf* buf, CellSaveDataFileStat* list, const SaveManager* m) {
    buf->dirListMax = 0;
    buf->fileListMax = u32(m->file_count);
    for (auto& r : buf->reserved) r = 0;
    const u32 size = u32(m->file_count) * u32(sizeof(CellSaveDataFileStat));
    std::memset(list, 0, size);
    buf->bufSize = size;
    buf->buf = list;
    return buf;
}

void thread_done(SaveManager* m) {
    m->thread_state = 2;
    platform::g_sysutil->_05 = 1;
    sys_ppu_thread_exit(0);
}

}  // namespace

// @gow1 000fc91c @gow2 00146efc  the AUTO_RC_SAVE thread
void save_auto_recreate_thread(u64 arg) {
    auto* m = reinterpret_cast<SaveManager*>(static_cast<std::uintptr_t>(arg));
    core::log_printf("thr_auto_recreate_save() start\n");
    static CellSaveDataSetBuf buf;
    static CellSaveDataFileStat list[16];
    const s32 ret = cellSaveDataAutoSave2(0, kDirName, 0, set_buf(&buf, list, m), save_auto_recreate_stat,
                                          save_auto_recreate_file, 0xffffffffu, m);
    core::log_printf("cellSaveDataAutoSave2() : 0x%x\n", ret);
    game::save_set_result(m, ret);
    core::log_printf("thr_auto_recreate_save() end\n");
    thread_done(m);
}

// @gow1 000fcbac @gow2 0014718c  the AUTO_SAVE thread; a saved DATA file takes the callback's time
void save_auto_save_thread(u64 arg) {
    auto* m = reinterpret_cast<SaveManager*>(static_cast<std::uintptr_t>(arg));
    core::log_printf("thr_auto_save() start\n");
    static CellSaveDataSetBuf buf;
    static CellSaveDataFileStat list[16];
    const s32 ret = cellSaveDataAutoSave2(0, kDirName, 0, set_buf(&buf, list, m), save_auto_save_stat,
                                          save_auto_save_file, 0xffffffffu, m);
    core::log_printf("cellSaveDataAutoSave2() : 0x%x\n", ret);
    game::save_set_result(m, ret);
    core::log_printf("thr_auto_save() end\n");
    if (ret == 0 && s32(m->slot) >= 0) m->files.get()[s32(m->slot)].mtime = s64(g_save_clock.now);
    thread_done(m);
}

static s32 start_thread(SaveManager* m, sys_ppu_thread_entry entry, const char* name, const char* failed) {
    m->thread_state = 1;
    platform::g_sysutil->_05 = 0;
    be<u64> id;
    const s32 r = sys_ppu_thread_create(&id, entry, u64(addr_of(m)), 0x3e9, 0x4000, 0, name);
    if (r == 0) return 0;
    core::log_printf(failed, r);
    return -1;
}

// @gow1 000fc81c @gow2 00146dfc  the AUTO_SAVE thread started (0: started, -1: not)
s32 save_auto_save_start(SaveManager* m) {
    return start_thread(m, save_auto_save_thread, "AUTO_SAVE", "auto save thread create failed %d\n");
}

// @gow1 000fc89c @gow2 00146e7c  the AUTO_RC_SAVE thread started (0: started, -1: not)
s32 save_auto_recreate_start(SaveManager* m) {
    return start_thread(m, save_auto_recreate_thread, "AUTO_RC_SAVE", "auto recreate save thread create failed %d\n");
}

}  // namespace gowc::savedata
