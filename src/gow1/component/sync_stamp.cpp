// SuperMedo God of War Collection PC - decompiled GOW1: lightweight mutex wrappers, FileDevice
// (vtable 0x4d9c20) and the DateTimeStamp helpers at the end of the component range (0x2f2420–0x2f2d00).
// The 16-byte zero initialiser 0x2f2d00 is component_clear_quad in ios_static_init.cpp; stamp_clear
// 0x2f26d0 is in src/gow1/assets/asset_manager.cpp. The damped springs 0x2f234c / 0x2f23fc are in
// spring_constrain.cpp.
#include <cstdio>
#include <cstring>
#include <ctime>

#include "gow1/game/std_string.h"
#include "gowc/types.h"
#include "sdk/ps3_api.h"

namespace gowc::assets {
struct DirectoryStamp;
void stamp_clear(DirectoryStamp* s);   // 0x2f26d0 (src/gow1/assets/asset_manager.cpp)
}

namespace gowc::component {

// ---------------------------------------------------------------------------------------------- lwmutex wrappers

static constexpr s32 kCellEbusy = static_cast<s32>(0x8001000Au);

// @gow1 002f2420 @gow2 00343988
void component_lwmutex_unlock(ps3::sys_lwmutex_t* m) { sys_lwmutex_unlock(m); }

// 1 unless the mutex is busy (the code computes (|rc ^ EBUSY| - 1) >> 31 ^ 1).
// @gow1 002f2444 @gow2 003439ac
s32 component_lwmutex_trylock(ps3::sys_lwmutex_t* m) {
    s32 rc = sys_lwmutex_trylock(m);
    return rc != kCellEbusy ? 1 : 0;
}

// @gow1 002f2490 @gow2 003439f8
void component_lwmutex_lock(ps3::sys_lwmutex_t* m) { sys_lwmutex_lock(m, 0); }

// Destroy, retried while the mutex is busy; 0x2f2504 is an identical copy.
// @gow1 002f24b8 @gow2 00343a20 @gow1 002f2504 @gow2 00343a6c
void component_lwmutex_destroy(ps3::sys_lwmutex_t* m) {
    while (sys_lwmutex_destroy(m) == kCellEbusy) {
    }
}

// @gow1 002f2554 @gow2 00343abc @gow1 002f2594 @gow2 00343afc
void component_lwmutex_create(ps3::sys_lwmutex_t* m) {
    ps3::sys_lwmutex_attribute_t attr{};
    attr.protocol = 2;       // SYS_SYNC_PRIORITY
    attr.recursive = 0x20;   // SYS_SYNC_NOT_RECURSIVE
    attr.name[0] = '\0';     // the code stores one zero byte at +8
    sys_lwmutex_create(m, &attr);
}

// ---------------------------------------------------------------------------------------------- FileDevice (0x4d9c20)

struct FileDevice;
struct FileDeviceVt {
    void (*dtor)(FileDevice* self);          // 0x00 0x2f25f8
    void (*destroy)(FileDevice* self);       // 0x04 0x2f25ec
    void (*slot_08)(FileDevice* self);       // 0x08 0x2f2604
    void (*slot_0c)(FileDevice* self);       // 0x0c 0x2f2608
    u32 (*slot_10)(FileDevice* self);        // 0x10 0x2f260c -> 0
    s32 (*get_fd)(const FileDevice* self);   // 0x14 0x2f2614 -> fd
    u32 (*slot_18)(FileDevice* self);        // 0x18 0x2f261c -> 1
    u32 (*slot_1c)(FileDevice* self);        // 0x1c 0x2f2624 -> 1
    u32 (*slot_20)(FileDevice* self);        // 0x20 0x2f262c -> 0xffffffff
};

struct FileDevice {
    bep<const FileDeviceVt> vt;   // 0x00
    be<s32> fd;                   // 0x04 (-1 when closed)
};
GOWC_SIZE(FileDevice, 0x08);

extern const FileDeviceVt g_file_device_vt;

// @gow1 002f25d8 @gow2 00343b40 @gow1 002f2638 @gow2 00343ba0
void file_device_construct(FileDevice* self) {
    self->fd = -1;
    self->vt = &g_file_device_vt;
}

// (both destructor slots only store the vtable)
// @gow1 002f25ec @gow2 00343b54 @gow1 002f25f8 @gow2 00343b60
void file_device_destruct(FileDevice* self) { self->vt = &g_file_device_vt; }

// @gow1 002f2604 @gow2 00343b6c @gow1 002f2608 @gow2 00343b70 @gow1 002f2650 @gow2 002085c8
void file_device_nop(FileDevice* /*self*/) {}

// @gow1 002f260c @gow2 00343b74
u32 file_device_slot_10(FileDevice* /*self*/) { return 0; }

// @gow1 002f2614 @gow2 00343b7c
s32 file_device_get_fd(const FileDevice* self) { return self->fd; }

// @gow1 002f261c @gow2 00343b84 @gow1 002f2624 @gow2 00343b8c
u32 file_device_return_1(FileDevice* /*self*/) { return 1; }

// @gow1 002f262c @gow2 00343b94
u32 file_device_slot_20(FileDevice* /*self*/) { return 0xffffffffu; }

// @gow1 004d9c20 @gow2 005187d8
const FileDeviceVt g_file_device_vt = {
    file_device_destruct, file_device_destruct, file_device_nop,      file_device_nop,      file_device_slot_10,
    file_device_get_fd,   file_device_return_1, file_device_return_1, file_device_slot_20,
};


// ---------------------------------------------------------------------------------------------- DateTimeStamp

// 24-byte date/time; assets::stamp_clear (0x2f26d0) zeroes it.
struct DateTimeStamp {
    be<s32> day;      // 0x00
    be<s32> month;    // 0x04 (1..12)
    be<s32> year;     // 0x08 (full year, e.g. 2009)
    be<s32> hour;     // 0x0c
    be<s32> minute;   // 0x10
    be<s32> second;   // 0x14
};
GOWC_SIZE(DateTimeStamp, 0x18);

// mktime of the stamp (the tm is zeroed first, so tm_isdst = 0).
// @gow1 002f2654 @gow2 002085cc
s64 stamp_to_epoch_time(const DateTimeStamp* self) {
    std::tm tm_buf{};
    tm_buf.tm_sec = self->second;
    tm_buf.tm_min = self->minute;
    tm_buf.tm_hour = self->hour;
    tm_buf.tm_mday = self->day;
    tm_buf.tm_mon = s32(self->month) - 1;
    tm_buf.tm_year = s32(self->year) - 1900;
    return s64(std::mktime(&tm_buf));
}

// The modification time of the file `path` through localtime (all zero when cellFsStat fails).
// @gow1 002f26f8 @gow2 00208670
DateTimeStamp* stamp_from_file_mtime(DateTimeStamp* self, const game::StdString* path) {
    ps3::CellFsStat st{};
    if (cellFsStat(path->myptr(), &st) != 0) {
        assets::stamp_clear(reinterpret_cast<assets::DirectoryStamp*>(self));
        return self;
    }
    std::time_t mtime = std::time_t((u64(u32(st.st_mtime_hi)) << 32) | u64(u32(st.st_mtime_lo)));
    const std::tm* t = std::localtime(&mtime);
    self->day = t->tm_mday;
    self->month = t->tm_mon + 1;
    self->year = t->tm_year + 1900;
    self->hour = t->tm_hour;
    self->minute = t->tm_min;
    self->second = t->tm_sec;
    return self;
}

// "day/month/year-hour:minute:second" (fields sscanf does not fill stay 0).
// @gow1 002f27f0 @gow2 00208768
DateTimeStamp* stamp_from_string(DateTimeStamp* self, const game::StdString* text) {
    int day = 0, month = 0, year = 0, hour = 0, minute = 0, second = 0;
    std::sscanf(text->myptr(), "%d/%d/%d-%d:%d:%d", &day, &month, &year, &hour, &minute, &second);
    self->day = day;
    self->month = month;
    self->year = year;
    self->hour = hour;
    self->minute = minute;
    self->second = second;
    return self;
}

// "MM/DD/YYYY-hh:mm:ss" (month first, unlike the parser) into a new std::string: the code inlines
// basic_string(const char*) on a 0x440-byte stack buffer.
// @gow1 002f2888 @gow2 00208800
game::StdString* stamp_to_string(game::StdString* out, const DateTimeStamp* self) {
    char buf[0x440];
    std::sprintf(buf, "%2.2d/%2.2d/%4.4d-%2.2d:%2.2d:%2.2d", s32(self->month), s32(self->day), s32(self->year),
                 s32(self->hour), s32(self->minute), s32(self->second));
    game::construct(out, buf);
    return out;
}

}  // namespace gowc::component
