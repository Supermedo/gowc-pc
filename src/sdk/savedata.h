// SuperMedo God of War Collection PC - cellSaveData (the PS3 save data utility): the structures the game's
// callbacks fill, in the PS3 layout (big-endian, 32-bit pointers).
#pragma once
#include "gowc/types.h"

namespace gowc {

struct CellSaveDataCBResult {
    be<s32> result;            // 0x00 kCellSaveDataCb*
    be<u32> progressBarInc;    // 0x04
    be<s32> errNeedSizeKB;     // 0x08
    bep<char> invalidMsg;      // 0x0c
    bep<void> userdata;        // 0x10
};
static_assert(sizeof(CellSaveDataCBResult) == 0x14);

enum : s32 {
    kCellSaveDataCbOkLastNoConfirm = 2,
    kCellSaveDataCbOkLast = 1,
    kCellSaveDataCbOkNext = 0,
    kCellSaveDataCbErrNoSpace = -1,
    kCellSaveDataCbErrFailure = -2,
    kCellSaveDataCbErrBroken = -3,
    kCellSaveDataCbErrNoData = -4,
    kCellSaveDataCbErrInvalid = -5,
};

// cellSaveData* return codes
enum : u32 {
    kCellSaveDataErrorCbResult = 0x8002b401,
    kCellSaveDataErrorAccess = 0x8002b402,
    kCellSaveDataErrorInternal = 0x8002b403,
    kCellSaveDataErrorParam = 0x8002b404,
    kCellSaveDataErrorNoSpace = 0x8002b405,
    kCellSaveDataErrorBroken = 0x8002b406,
    kCellSaveDataErrorNoData = 0x8002b410,
};

struct CellSaveDataSetBuf {
    be<u32> dirListMax;        // 0x00
    be<u32> fileListMax;       // 0x04
    be<u32> reserved[6];       // 0x08
    be<u32> bufSize;           // 0x20
    bep<void> buf;             // 0x24
};
static_assert(sizeof(CellSaveDataSetBuf) == 0x28);

struct CellSaveDataDirStat {
    be<s64> atime, mtime, ctime;   // 0x00
    char dirName[32];              // 0x18
};
static_assert(sizeof(CellSaveDataDirStat) == 0x38);

struct CellSaveDataSystemFileParam {
    char title[128];           // 0x000
    char subTitle[128];        // 0x080
    char detail[1024];         // 0x100
    be<u32> attribute;         // 0x500
    char reserved2[4];         // 0x504
    char listParam[8];         // 0x508
    char reserved[256];        // 0x510
};
static_assert(sizeof(CellSaveDataSystemFileParam) == 0x610);

// a file of the directory (0x38 bytes)
struct CellSaveDataFileStat {
    be<u32> fileType;          // 0x00 kCellSaveDataFileType*
    char reserved1[4];
    be<u64> size;              // 0x08
    be<s64> atime, mtime, ctime;   // 0x10
    char fileName[13];         // 0x28
    char reserved2[3];
};
static_assert(sizeof(CellSaveDataFileStat) == 0x38);

enum : u32 {
    kCellSaveDataFileTypeSecure = 0,
    kCellSaveDataFileTypeNormal = 1,
    kCellSaveDataFileTypeIcon0 = 2,
    kCellSaveDataFileTypeIcon1 = 3,
    kCellSaveDataFileTypePic1 = 4,
    kCellSaveDataFileTypeSnd0 = 5,
};

struct CellSaveDataStatGet {
    be<s32> hddFreeSizeKB;                 // 0x000
    be<u32> isNewData;                     // 0x004
    CellSaveDataDirStat dir;               // 0x008
    CellSaveDataSystemFileParam getParam;  // 0x040
    be<u32> bind;                          // 0x650 0x100 / 0x200: made on another console / by another user
    be<s32> sizeKB;                        // 0x654
    be<s32> sysSizeKB;                     // 0x658
    be<u32> fileNum;                       // 0x65c
    be<u32> fileListNum;                   // 0x660
    bep<CellSaveDataFileStat> fileList;    // 0x664
    char reserved[64];                     // 0x668
};
static_assert(sizeof(CellSaveDataStatGet) == 0x6a8);

struct CellSaveDataStatSet {
    bep<CellSaveDataSystemFileParam> setParam;   // 0x00
    be<u32> reCreateMode;                        // 0x04
    bep<void> indicator;                         // 0x08
};
static_assert(sizeof(CellSaveDataStatSet) == 0x0c);

struct CellSaveDataFileGet {
    be<u32> excSize;           // 0x00 bytes the last operation moved
    char reserved[64];
};
static_assert(sizeof(CellSaveDataFileGet) == 0x44);

enum : u32 {
    kCellSaveDataFileOpRead = 0,
    kCellSaveDataFileOpWrite = 1,
    kCellSaveDataFileOpDelete = 2,
    kCellSaveDataFileOpWriteNoTrunc = 3,
};

struct CellSaveDataFileSet {
    be<u32> fileOperation;     // 0x00 kCellSaveDataFileOp*
    bep<void> reserved;        // 0x04
    be<u32> fileType;          // 0x08
    u8 secureFileId[16];       // 0x0c
    bep<const char> fileName;  // 0x1c
    be<u32> fileOffset;        // 0x20
    be<u32> fileSize;          // 0x24
    be<u32> fileBufSize;       // 0x28
    bep<void> fileBuf;         // 0x2c
};
static_assert(sizeof(CellSaveDataFileSet) == 0x30);

using CellSaveDataStatCallback = void (*)(CellSaveDataCBResult*, CellSaveDataStatGet*, CellSaveDataStatSet*);
using CellSaveDataFileCallback = void (*)(CellSaveDataCBResult*, CellSaveDataFileGet*, CellSaveDataFileSet*);

}  // namespace gowc

extern "C" {
gowc::s32 cellSaveDataAutoLoad2(gowc::u32 version, const char* dirName, gowc::u32 errDialog,
                                gowc::CellSaveDataSetBuf* setBuf, gowc::CellSaveDataStatCallback funcStat,
                                gowc::CellSaveDataFileCallback funcFile, gowc::u32 container, void* userdata);
gowc::s32 cellSaveDataAutoSave2(gowc::u32 version, const char* dirName, gowc::u32 errDialog,
                                gowc::CellSaveDataSetBuf* setBuf, gowc::CellSaveDataStatCallback funcStat,
                                gowc::CellSaveDataFileCallback funcFile, gowc::u32 container, void* userdata);
}
