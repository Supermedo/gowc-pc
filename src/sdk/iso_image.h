// SuperMedo God of War Collection PC - a read-only ISO 9660 disc image (a decrypted PS3 disc .iso).
//
// The player's game copy can be a disc image instead of a folder (platform/game_copy.h); cellFs
// (sdk/cellfs.cpp) then serves /dev_bdvd and /app_home from it. The Joliet tree is read when the image has one
// (mixed-case long names), else the primary tree (";1" versions dropped). Files of 4 GiB and more are split
// over several extents (multi-extent records, ISO 9660 level 3). Paths are looked up without regard to case.
#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace gowc::iso {

struct Extent {
    uint64_t offset, size;   // bytes in the image
};

struct Entry {
    std::string name;                 // UTF-8, as on the disc
    bool dir = false;
    uint64_t size = 0;                // files: the extents' sizes added up
    int64_t mtime = 0;                // unix seconds (the record's date)
    std::vector<Extent> extents;
    std::vector<uint32_t> children;   // directories: entry indices
};

class Image {
public:
    // false, with *error (English, for the player), when the file is no ISO 9660 image or cannot be read
    bool open(const std::filesystem::path& file, std::string* error);
    // "PS3_GAME/USRDIR/x" ('/'-separated, any case, no leading '/'); "" is the root. nullptr when not there.
    const Entry* find(const std::string& path) const;
    const Entry& entry(uint32_t i) const { return entries_[i]; }
    const std::filesystem::path& file() const { return file_; }
    // a new read-only HANDLE on the image (INVALID_HANDLE_VALUE on failure; CloseHandle it)
    void* open_handle() const;
    // reads up to n bytes of e from offset off through h (open_handle); the count read, or -1 on an I/O error
    int64_t read(void* h, const Entry& e, uint64_t off, void* buf, uint64_t n) const;

private:
    std::filesystem::path file_;
    std::vector<Entry> entries_;                         // [0] the root
    std::unordered_map<std::string, uint32_t> by_path_;  // lower-case path -> entry
};

}  // namespace gowc::iso
