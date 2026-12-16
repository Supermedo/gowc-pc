// SuperMedo God of War Collection PC - cellSaveData's automatic load and save (cellSaveDataAutoLoad2 /
// cellSaveDataAutoSave2) on the PC.
//
// A save data directory is a folder userdata/dev_hdd0/home/00000001/savedata/<dirName> next to the exe (where
// the PS3 keeps it). The PS3 utility's flow is kept: the stat callback sees the directory (new or not, its
// files, the free space) and answers; then the file callback asks for one file operation at a time until it
// answers "last". The PS3's system files are not made: the directory's PARAM.SFO is replaced by PARAM.BIN,
// the raw CellSaveDataSystemFileParam the save set; secure files are kept unencrypted.
#include "sdk/savedata.h"
#include "platform/game_exit.h"

#ifdef _WIN32
#include <windows.h>
#else
#include "platform/linux_compat.h"
#endif

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

using namespace gowc;
namespace fs = std::filesystem;

namespace {

constexpr const char* kParamFile = "PARAM.BIN";

fs::path savedata_root() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(buf).parent_path() / "userdata" / "dev_hdd0" / "home" / "00000001" / "savedata";
#else
    return gowc::linux_compat::exe_dir() / "userdata" / "dev_hdd0" / "home" / "00000001" / "savedata";
#endif
}

s64 file_time(const fs::path& p) {
    std::error_code ec;
    const auto t = fs::last_write_time(p, ec);
    if (ec) return 0;
    const auto sys = std::chrono::system_clock::now() +
                     std::chrono::duration_cast<std::chrono::system_clock::duration>(t - fs::file_time_type::clock::now());
    return std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch()).count();
}

// the name of a file operation's file: the content files have fixed names
std::string op_file_name(const CellSaveDataFileSet& set) {
    switch (u32(set.fileType)) {
    case kCellSaveDataFileTypeIcon0: return "ICON0.PNG";
    case kCellSaveDataFileTypeIcon1: return "ICON1.PAM";
    case kCellSaveDataFileTypePic1: return "PIC1.PNG";
    case kCellSaveDataFileTypeSnd0: return "SND0.AT3";
    default: return set.fileName ? std::string(set.fileName.get()) : std::string();
    }
}

bool is_system_file(const std::string& name) {
    return name == kParamFile || name == "PARAM.SFO" || name == "PARAM.PFD";
}

// one file operation; false: it failed
bool file_op(const fs::path& dir, const CellSaveDataFileSet& set, u32* moved) {
    *moved = 0;
    const std::string name = op_file_name(set);
    if (name.empty() || name.find_first_of("/\\") != std::string::npos) return false;
    const fs::path p = dir / name;
    const u32 op = set.fileOperation;
    std::error_code ec;
    if (op == kCellSaveDataFileOpRead) {
        std::ifstream in(p, std::ios::binary);
        if (!in) return false;
        in.seekg(std::streamoff(u32(set.fileOffset)));
        const u32 want = std::min(u32(set.fileSize), u32(set.fileBufSize));
        in.read(static_cast<char*>(set.fileBuf.get()), std::streamsize(want));
        *moved = u32(in.gcount());
        return true;
    }
    if (op == kCellSaveDataFileOpWrite || op == kCellSaveDataFileOpWriteNoTrunc) {
        const bool keep = op == kCellSaveDataFileOpWriteNoTrunc && fs::exists(p, ec);
        std::fstream out(p, std::ios::binary | std::ios::in | std::ios::out | (keep ? std::ios::openmode() : std::ios::trunc));
        if (!out) return false;
        out.seekp(std::streamoff(u32(set.fileOffset)));
        const u32 n = std::min(u32(set.fileSize), u32(set.fileBufSize));
        out.write(static_cast<const char*>(set.fileBuf.get()), std::streamsize(n));
        if (!out) return false;
        *moved = n;
        return true;
    }
    if (op == kCellSaveDataFileOpDelete) return fs::remove(p, ec);
    return false;
}

s32 auto_load_save(bool save, const char* dir_name, CellSaveDataSetBuf* set_buf, CellSaveDataStatCallback func_stat,
                   CellSaveDataFileCallback func_file, void* userdata) {
    if (!dir_name || !set_buf || !func_stat || !func_file) return s32(kCellSaveDataErrorParam);
    // (PC feature, issue #74) PC Settings' Exit rows wait for a save being written
    std::optional<gowc::platform::game_exit::SaveWrite> writing;
    if (save) writing.emplace();
    const fs::path dir = savedata_root() / dir_name;
    std::error_code ec;
    const bool exists = fs::is_directory(dir, ec);

    static CellSaveDataStatGet stat;   // static: the game keeps 32-bit addresses
    static CellSaveDataStatSet stat_set;
    static CellSaveDataCBResult cb;
    std::memset(&stat, 0, sizeof(stat));
    std::memset(&stat_set, 0, sizeof(stat_set));
    std::memset(&cb, 0, sizeof(cb));
    cb.userdata = userdata;

    fs::create_directories(savedata_root(), ec);
    const auto space = fs::space(savedata_root(), ec);
    stat.hddFreeSizeKB = ec ? 0x7fffffff : s32(std::min<u64>(space.available / 1024, 0x7fffffff));
    stat.isNewData = exists ? 0 : 1;
    std::snprintf(stat.dir.dirName, sizeof(stat.dir.dirName), "%s", dir_name);
    stat.fileList = static_cast<CellSaveDataFileStat*>(set_buf->buf.get());
    if (exists) {
        stat.dir.mtime = file_time(dir);
        stat.dir.atime = s64(stat.dir.mtime);
        stat.dir.ctime = s64(stat.dir.mtime);
        std::ifstream param(dir / kParamFile, std::ios::binary);
        if (param) param.read(reinterpret_cast<char*>(&stat.getParam), sizeof(stat.getParam));
        u32 count = 0, listed = 0;
        s64 size_kb = 0;
        const u32 max = set_buf->fileListMax;
        for (const auto& e : fs::directory_iterator(dir, ec)) {
            if (!e.is_regular_file(ec)) continue;
            const std::string name = e.path().filename().string();
            if (is_system_file(name)) continue;
            const u64 size = e.file_size(ec);
            size_kb += s64((size + 1023) / 1024);
            ++count;
            if (listed >= max || name.size() > 12) continue;
            CellSaveDataFileStat& f = stat.fileList.get()[listed++];
            std::memset(&f, 0, sizeof(f));
            f.fileType = name == "ICON0.PNG" ? kCellSaveDataFileTypeIcon0 : kCellSaveDataFileTypeSecure;
            f.size = size;
            f.mtime = file_time(e.path());
            f.atime = s64(f.mtime);
            f.ctime = s64(f.mtime);
            std::memcpy(f.fileName, name.c_str(), name.size() + 1);
        }
        stat.fileNum = count;
        stat.fileListNum = listed;
        stat.sizeKB = s32(size_kb);
    }

    func_stat(&cb, &stat, &stat_set);
    if (s32(cb.result) < 0) return s32(kCellSaveDataErrorCbResult);
    if (!save && !exists) return s32(kCellSaveDataErrorNoData);
    if (save) {
        const u32 mode = u32(stat_set.reCreateMode) & 0xffff;
        if (exists && (mode == 2 || mode == 3)) fs::remove_all(dir, ec);
        fs::create_directories(dir, ec);
        if (!fs::is_directory(dir, ec)) return s32(kCellSaveDataErrorAccess);
        if (stat_set.setParam) {
            std::ofstream param(dir / kParamFile, std::ios::binary | std::ios::trunc);
            param.write(reinterpret_cast<const char*>(stat_set.setParam.get()), sizeof(CellSaveDataSystemFileParam));
        }
    }
    const s32 after_stat = cb.result;
    if (after_stat == kCellSaveDataCbOkLast || after_stat == kCellSaveDataCbOkLastNoConfirm) return 0;

    static CellSaveDataFileGet get;
    static CellSaveDataFileSet set;
    std::memset(&get, 0, sizeof(get));
    for (int guard = 0; guard < 4096; ++guard) {
        std::memset(&set, 0, sizeof(set));
        func_file(&cb, &get, &set);
        const s32 r = cb.result;
        if (r < 0) return s32(kCellSaveDataErrorCbResult);
        if (r == kCellSaveDataCbOkLast || r == kCellSaveDataCbOkLastNoConfirm) return 0;
        u32 moved = 0;
        if (!file_op(dir, set, &moved)) {
            std::printf("cellSaveData: %s %s failed\n", save ? "save" : "load", op_file_name(set).c_str());
            return s32(save ? kCellSaveDataErrorAccess : kCellSaveDataErrorBroken);
        }
        get.excSize = moved;
    }
    return s32(kCellSaveDataErrorInternal);
}

}  // namespace

extern "C" {

// @sdk cellSaveDataAutoLoad2
s32 cellSaveDataAutoLoad2(u32, const char* dirName, u32, CellSaveDataSetBuf* setBuf, CellSaveDataStatCallback funcStat,
                          CellSaveDataFileCallback funcFile, u32, void* userdata) {
    return auto_load_save(false, dirName, setBuf, funcStat, funcFile, userdata);
}

// @sdk cellSaveDataAutoSave2
s32 cellSaveDataAutoSave2(u32, const char* dirName, u32, CellSaveDataSetBuf* setBuf, CellSaveDataStatCallback funcStat,
                          CellSaveDataFileCallback funcFile, u32, void* userdata) {
    return auto_load_save(true, dirName, setBuf, funcStat, funcFile, userdata);
}

}  // extern "C"
