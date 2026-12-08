// SuperMedo God of War Collection PC - the PS3 system functions the games import, as the decompiled code
// calls them. Each is implemented natively in src/sdk/ (tagged "// @sdk <name>"); tools/gen_stubs.py
// generates an aborting stub for the ones nobody has implemented yet.
//
// Structures the game keeps in its own memory keep their PS3 layout (big-endian); pointers in arguments
// are native pointers to game memory. Add a declaration here when you need one that is missing.
#pragma once
#include "gowc/types.h"

namespace gowc::ps3 {

// ---- lightweight mutex / condition (sys_lwmutex_t is 24 bytes in the caller's memory)
struct sys_lwmutex_t {
    be<u64> lock_var;      // 0x00 the port keeps its native mutex handle here
    be<u32> attribute;     // 0x08
    be<u32> recursive_count;
    be<u32> sleep_queue;   // 0x10
    be<u32> pad;
};
GOWC_SIZE(sys_lwmutex_t, 24);
struct sys_lwmutex_attribute_t {
    be<u32> protocol;      // SYS_SYNC_FIFO 1, PRIORITY 2, PRIORITY_INHERIT 3
    be<u32> recursive;     // SYS_SYNC_RECURSIVE 0x10, NOT_RECURSIVE 0x20
    char name[8];
};
struct sys_lwcond_t {
    bep<sys_lwmutex_t> lwmutex;
    be<u32> lwcond_queue;  // the port keeps its native condition handle here
};
struct sys_lwcond_attribute_t {
    char name[8];
};

// ---- file system (paths are PS3 paths: /dev_bdvd/..., /app_home/..., /dev_hdd0/...)
struct CellFsStat {
    be<s32> st_mode;
    be<s32> st_uid;
    be<s32> st_gid;
    be<u32> st_atime_hi, st_atime_lo;   // s64, 4-byte aligned on the PS3
    be<u32> st_mtime_hi, st_mtime_lo;
    be<u32> st_ctime_hi, st_ctime_lo;
    be<u32> st_size_hi, st_size_lo;
    be<u32> st_blksize_hi, st_blksize_lo;
};
GOWC_SIZE(CellFsStat, 52);
struct CellFsDirent {
    u8 d_type;     // 1 directory, 2 regular file, 3 symlink
    u8 d_namlen;
    char d_name[256];
};
struct CellFsAio {
    be<u32> fd;
    be<u64> offset;
    bep<void> buf;
    be<u64> size;
    be<u64> user_data;
};

// lv2 event queues (event_queue.cpp)
struct sys_semaphore_attribute_t {
    be<u32> protocol;   // 2 SYS_SYNC_PRIORITY
    be<u32> pshared;    // 0x200 SYS_SYNC_NOT_PROCESS_SHARED
    be<u64> ipc_key;
    be<s32> flags;
    be<u32> pad;
    char name[8];
};
struct sys_event_t { u64 source, data1, data2, data3; };   // host-side copy of a received event
struct sys_event_queue_attribute_t {
    be<u32> protocol;   // 1 SYS_SYNC_PRIORITY
    be<s32> type;       // 1 SYS_PPU_QUEUE
    char name[8];
};

struct sys_mutex_attribute_t {
    be<u32> protocol;
    be<u32> recursive;   // SYS_SYNC_RECURSIVE 0x10, NOT_RECURSIVE 0x20
    be<u32> pshared;
    be<u32> adaptive;
    be<u64> ipc_key;
    be<s32> flags;
    be<u32> pad;
    char name[8];
};
struct sys_cond_attribute_t {
    be<u32> pshared;
    be<s32> flags;
    be<u64> ipc_key;
    char name[8];
};
struct CellAudioPortParam {
    be<u64> nChannel;
    be<u64> nBlock;
    be<u64> attr;
    be<f32> level;
};
struct CellAudioPortConfig {
    be<u32> readIndexAddr;
    be<u32> status;
    be<u64> nChannel;
    be<u64> nBlock;
    be<u32> portSize;
    be<u32> portAddr;
};
struct CellAudioOutConfiguration {
    u8 channel, encoder, reserved[10];
    be<u32> downMixer;
    u8 reserved2[16];
};

}  // namespace gowc::ps3

extern "C" {
using namespace gowc;
using namespace gowc::ps3;

// sys (liblv2 / sysPrxForUser)
s32 sys_lwmutex_create(sys_lwmutex_t* m, const sys_lwmutex_attribute_t* attr);
s32 sys_lwmutex_destroy(sys_lwmutex_t* m);
s32 sys_lwmutex_lock(sys_lwmutex_t* m, u64 timeout_us);
s32 sys_lwmutex_trylock(sys_lwmutex_t* m);
s32 sys_lwmutex_unlock(sys_lwmutex_t* m);
s32 sys_lwcond_create(sys_lwcond_t* c, sys_lwmutex_t* m, const sys_lwcond_attribute_t* attr);
s32 sys_lwcond_destroy(sys_lwcond_t* c);
s32 sys_lwcond_wait(sys_lwcond_t* c, u64 timeout_us);
s32 sys_lwcond_signal(sys_lwcond_t* c);
s32 sys_lwcond_signal_all(sys_lwcond_t* c);
s32 sys_mutex_create(be<u32>* id, const sys_mutex_attribute_t* attr);   // syscall 0x64
s32 sys_mutex_destroy(u32 id);
s32 sys_mutex_lock(u32 id, u64 timeout_us);
s32 sys_mutex_trylock(u32 id);
s32 sys_mutex_unlock(u32 id);
s32 sys_cond_create(be<u32>* id, u32 mutex, const sys_cond_attribute_t* attr);   // syscall 0x69
s32 sys_cond_destroy(u32 id);
s32 sys_cond_wait(u32 id, u64 timeout_us);
s32 sys_cond_signal(u32 id);
s32 sys_cond_signal_all(u32 id);
// thread entry: the PS3 passes one u64 argument
using sys_ppu_thread_entry = void (*)(u64 arg);
s32 sys_ppu_thread_create(be<u64>* thread_id, sys_ppu_thread_entry entry, u64 arg, s32 prio, u32 stacksize,
                          u64 flags, const char* name);
void sys_ppu_thread_exit(u64 val);
s32 sys_ppu_thread_join(u64 thread_id, be<u64>* exit_value);   // syscall 0x2c
s32 sys_ppu_thread_get_id(be<u64>* thread_id);
s32 sys_ppu_thread_once(be<s32>* once_ctrl, void (*init)());
s32 sys_ppu_thread_get_priority(u64 thread_id, be<s32>* prio);   // syscall 0x30
s32 sys_spu_initialize(u32 max_usable_spu, u32 max_raw_spu);       // syscall 0xa9
u64 sys_time_get_system_time();                 // microseconds
u64 sys_time_get_timebase_frequency();          // syscall 0x93
s32 sys_timer_usleep(u64 usec);                  // syscall 0x8d
void sys_process_exit(s32 status);
s32 sys_process_is_stack(const void* p);        // 1 if p is in a thread stack

// cellFs
s32 cellFsOpen(const char* path, s32 flags, be<s32>* fd, const void* arg, u64 size);
s32 cellFsClose(s32 fd);
s32 cellFsRead(s32 fd, void* buf, u64 nbytes, be<u64>* nread);
s32 cellFsWrite(s32 fd, const void* buf, u64 nbytes, be<u64>* nwrite);
s32 cellFsLseek(s32 fd, s64 offset, s32 whence, be<u64>* pos);
s32 cellFsFstat(s32 fd, CellFsStat* sb);
s32 cellFsStat(const char* path, CellFsStat* sb);
s32 cellFsFsync(s32 fd);
s32 cellFsOpendir(const char* path, be<s32>* fd);
s32 cellFsReaddir(s32 fd, CellFsDirent* dir, be<u64>* nread);
s32 cellFsClosedir(s32 fd);
s32 cellFsMkdir(const char* path, s32 mode);
s32 cellFsRmdir(const char* path);
s32 cellFsUnlink(const char* path);
s32 cellFsGetFreeSize(const char* path, be<u32>* block_size, be<u64>* block_count);
s32 cellFsAioInit(const char* mount_point);
s32 cellFsAioRead(CellFsAio* aio, be<s32>* id, void (*func)(CellFsAio* aio, s32 err, s32 id, u64 size));
s32 cellFsAioCancel(s32 id);

}  // extern "C"

// ==== libgcm (RSX) and cellVideoOut - src/sdk/gcm.cpp, src/sdk/videoout.cpp; the libgcm command writers the
// games inlined or linked statically are in src/sdk/gcm_inline.h (see docs/GCM.md)
namespace gowc::ps3 {

struct CellGcmContextData;
// The command buffer callback: called when `count` more words do not fit before `end`. The PS3 field held a
// function descriptor address; the port stores the native function (the exe image lies below 4 GB).
using CellGcmContextCallback = s32(CellGcmContextData* context, u32 count);
struct CellGcmContextData {
    bep<be<u32>> begin;      // 0x00 start of the current segment
    bep<be<u32>> end;        // 0x04 end of the space the writers may fill
    bep<be<u32>> current;    // 0x08 next command word
    bfn<CellGcmContextCallback> callback;   // 0x0c
};
GOWC_SIZE(CellGcmContextData, 16);
GOWC_OFFSET(CellGcmContextData, current, 0x08);
GOWC_OFFSET(CellGcmContextData, callback, 0x0c);

struct CellGcmControl {      // the RSX FIFO registers (cellGcmGetControlRegister)
    be<u32> put;             // io offset the CPU has written up to
    be<u32> get;             // io offset the RSX has read up to
    be<u32> ref;             // last SET_REFERENCE value
};
GOWC_SIZE(CellGcmControl, 12);

struct CellGcmConfig {
    bep<void> localAddress;  // RSX local memory (video memory)
    bep<void> ioAddress;     // main memory mapped at io offset 0 (cellGcmInit's ioAddress)
    be<u32> localSize;
    be<u32> ioSize;
    be<u32> memoryFrequency;
    be<u32> coreFrequency;
};
GOWC_SIZE(CellGcmConfig, 24);
GOWC_OFFSET(CellGcmConfig, localSize, 0x08);

struct CellGcmDisplayInfo {
    be<u32> offset, pitch, width, height;
};
GOWC_SIZE(CellGcmDisplayInfo, 16);

struct CellGcmOffsetTable {
    bep<be<u16>> ioAddress;  // [4096]: io offset >> 20 of each 1 MB of main memory (ea >> 20), 0xFFFF unmapped
    bep<be<u16>> eaAddress;  // [512]: ea >> 20 of each 1 MB of io space
};
GOWC_SIZE(CellGcmOffsetTable, 8);

struct CellGcmReportData {
    be<u64> timer;
    be<u32> value;
    be<u32> zero;
};
GOWC_SIZE(CellGcmReportData, 16);

struct CellVideoOutDisplayMode {
    u8 resolutionId;         // CELL_VIDEO_OUT_RESOLUTION_*: 1 1080, 2 720, 4 480, 5 576, 0xa-0xd 1600/1440/1280/960 x 1080
    u8 scanMode;             // 0 interlace, 1 progressive
    u8 conversion;
    u8 aspect;               // 1 4:3, 2 16:9
    u8 reserved[2];
    be<u16> refreshRates;    // CELL_VIDEO_OUT_REFRESH_RATE_*: 1 59.94 Hz
};
GOWC_SIZE(CellVideoOutDisplayMode, 8);

struct CellVideoOutState {
    u8 state;                // 0 enabled
    u8 colorSpace;           // 1 RGB
    u8 reserved[6];
    CellVideoOutDisplayMode displayMode;
};
GOWC_SIZE(CellVideoOutState, 16);
GOWC_OFFSET(CellVideoOutState, displayMode, 8);

struct CellVideoOutResolution {
    be<u16> width, height;
};
GOWC_SIZE(CellVideoOutResolution, 4);

struct CellVideoOutConfiguration {
    u8 resolutionId;
    u8 format;               // 0 X8R8G8B8, 1 X8B8G8R8, 2 R16G16B16X16 float
    u8 aspect;
    u8 reserved[9];
    be<u32> pitch;
};
GOWC_SIZE(CellVideoOutConfiguration, 16);
GOWC_OFFSET(CellVideoOutConfiguration, pitch, 12);

}  // namespace gowc::ps3

extern "C" {
using namespace gowc;
using namespace gowc::ps3;

// libgcm (cellGcmSys): the PS3 system part. cellGcmInit / cellGcmFlush / cellGcmSetFlip / ... were linked
// into the game itself: their PC versions are inline functions in src/sdk/gcm_inline.h.
s32 _cellGcmInitBody(bep<CellGcmContextData>* context, u32 cmdSize, u32 ioSize, void* ioAddress);
void _cellGcmFunc15(bep<CellGcmContextData>* context);   // cellGcmSetDefaultCommandBuffer
void _cellGcmSetFlipCommand(CellGcmContextData* context, u32 id);
void _cellGcmSetFlipCommandWithWaitLabel(CellGcmContextData* context, u32 id, u32 labelIndex, u32 labelValue);
s32 cellGcmAddressToOffset(const void* address, be<u32>* offset);
s32 cellGcmIoOffsetToAddress(u32 ioOffset, bep<void>* address);
s32 cellGcmMapMainMemory(const void* address, u32 size, be<u32>* offset);
s32 cellGcmMapEaIoAddress(const void* ea, u32 io, u32 size);
s32 cellGcmUnmapEaIoAddress(const void* ea);
s32 cellGcmUnmapIoAddress(u32 io);
u32 cellGcmGetMaxIoMapSize();
void cellGcmGetOffsetTable(CellGcmOffsetTable* table);
void cellGcmGetConfiguration(CellGcmConfig* config);
CellGcmControl* cellGcmGetControlRegister();
be<u32>* cellGcmGetLabelAddress(u8 index);
CellGcmReportData* cellGcmGetReportDataAddressLocation(u32 index, u32 location);
u64 cellGcmGetTimeStamp(u32 index);
u32 cellGcmGetDefaultCommandWordSize();
u32 cellGcmGetDefaultSegmentWordSize();
s32 cellGcmSetDefaultFifoSize(u32 bufferSize, u32 segmentSize);
u32 cellGcmGetTiledPitchSize(u32 size);
s32 cellGcmSetDisplayBuffer(u8 id, u32 offset, u32 pitch, u32 width, u32 height);
CellGcmDisplayInfo* cellGcmGetDisplayInfo();
s32 cellGcmGetCurrentDisplayBufferId(u8* id);
void cellGcmSetFlipMode(u32 mode);             // 1 CELL_GCM_DISPLAY_VSYNC, 2 CELL_GCM_DISPLAY_HSYNC
void cellGcmSetFlipHandler(void (*handler)(u32 head));
void cellGcmSetVBlankHandler(void (*handler)(u32 head));
void cellGcmSetUserHandler(void (*handler)(u32 cause));
u32 cellGcmGetFlipStatus();                    // 0 = the last queued flip is on screen
void cellGcmResetFlipStatus();
u64 cellGcmGetVBlankCount();
u64 cellGcmGetLastFlipTime();
s32 cellGcmSetTileInfo(u8 index, u8 location, u32 offset, u32 size, u32 pitch, u8 comp, u16 base, u8 bank);
s32 cellGcmBindTile(u8 index);
s32 cellGcmUnbindTile(u8 index);
s32 cellGcmBindZcull(u8 index, u32 offset, u32 width, u32 height, u32 cullStart, u32 zFormat, u32 aaFormat,
                     u32 zCullDir, u32 zCullFormat, u32 sFunc, u32 sRef, u32 sMask);
s32 cellGcmUnbindZcull(u8 index);

// cellVideoOut (cellSysutil)
s32 cellVideoOutGetState(u32 videoOut, u32 deviceIndex, CellVideoOutState* state);
s32 cellVideoOutGetResolution(u32 resolutionId, CellVideoOutResolution* resolution);
s32 cellVideoOutConfigure(u32 videoOut, CellVideoOutConfiguration* config, const void* option, u32 waitForEvent);

// cellAudio, cellAudioOut (audio.cpp)
s32 cellAudioInit();
s32 cellAudioQuit();
s32 cellAudioPortOpen(const CellAudioPortParam* param, be<u32>* port);
s32 cellAudioGetPortConfig(u32 port, CellAudioPortConfig* config);
s32 cellAudioPortStart(u32 port);
s32 cellAudioPortStop(u32 port);
s32 cellAudioPortClose(u32 port);
s32 cellAudioOutConfigure(u32 out, const CellAudioOutConfiguration* config, const void* option, u32 wait);

// cellPad (pad.cpp)
s32 cellPadInit(u32 max_connect);
s32 cellPadEnd();
struct CellPadInfo2 {
    be<u32> max_connect;            // 0x00
    be<u32> now_connect;            // 0x04
    be<u32> system_info;            // 0x08 bit 0: CELL_PAD_INFO_INTERCEPTED (the system has the pads)
    be<u32> port_status[7];         // 0x0c bit 0: connected
    be<u32> port_setting[7];        // 0x28
    be<u32> device_capability[7];   // 0x44
    be<u32> device_type[7];         // 0x60
};
GOWC_SIZE(CellPadInfo2, 0x7c);
s32 cellPadGetInfo2(CellPadInfo2* info);
struct CellPadData {
    be<s32> len;          // 0x00 words filled (0: no change since the last read)
    be<u16> button[64];   // 0x04 [2] digital 1, [3] digital 2, [4..7] right x/y, left x/y, [8..19] pressures
};
GOWC_SIZE(CellPadData, 0x84);
struct CellPadActParam {
    u8 motor[2];          // 0 small (on/off), 1 large (0..255)
    u8 reserved[4];
};
GOWC_SIZE(CellPadActParam, 6);
s32 cellPadGetData(u32 port, CellPadData* data);
s32 cellPadSetActDirect(u32 port, CellPadActParam* param);

// cellSysutil callbacks, cellSysmodule, sceNp, memory containers (sysutil.cpp)
s32 cellSysutilRegisterCallback(s32 slot, void (*fn)(u64 status, u64 param, void* user), void* user);
s32 cellSysutilUnregisterCallback(s32 slot);
s32 cellSysutilCheckCallback();
s32 cellSysutilGetSystemParamInt(s32 id, be<s32>* value);   // msgdialog.cpp
s32 cellSysmoduleLoadModule(u16 id);
s32 cellSysmoduleUnloadModule(u16 id);
s32 sceNpInit(u32 size, void* pool);
s32 sceNpTerm();
// cellMsgDialog / cellGame dialogs (msgdialog.cpp)
using CellMsgDialogCallback = void (*)(s32 button_type, void* user_data);
s32 cellMsgDialogOpen2(u32 type, const char* msg, CellMsgDialogCallback cb, void* user_data, void* ext_param);
s32 cellGame_B0A1F8C6(s32 type, s32 err_need_size_kb, const char* dir_name);   // cellGameContentErrorDialog
s32 sys_memory_container_create(be<u32>* cid, u32 size);   // syscall 0x144
s32 sys_memory_container_destroy(u32 cid);                 // syscall 0x145
s32 sys_memory_allocate_from_container(u32 size, u32 cid, u64 flags, be<u32>* addr);   // syscall 0x15e
s32 sys_memory_free(u32 addr);                             // syscall 0x15d
// sys_memory_get_page_attribute (syscall 0x15f; implemented in spurs.cpp for the WWS command-list checker)
struct sys_page_attr_t {
    be<u64> attribute;      // 0x00 SYS_MEMORY_PROT_READ_ONLY 0x80000, SYS_MEMORY_PROT_READ_WRITE 0x40000
    be<u64> access_right;   // 0x08 SYS_MEMORY_ACCESS_RIGHT_PPU_THR 8, HANDLER 4, SPU_THR 2, RAW_SPU 1
    be<u32> page_size;      // 0x10
    be<u32> pad;            // 0x14
};
s32 sys_memory_get_page_attribute(u32 addr, sys_page_attr_t* attr);
s32 sys_spu_thread_read_ls(u32 thread, u32 lsa, be<u64>* value, u32 type);   // syscall 0xb6 (spurs.cpp)

// lv2 event queues and ports (event_queue.cpp)
s32 sys_event_queue_create(be<u32>* id, const sys_event_queue_attribute_t* attr, u64 key, u32 size);   // 0x80
s32 sys_event_queue_destroy(u32 id, s32 mode);                          // 0x81
s32 sys_event_queue_receive(u32 id, sys_event_t* ev, u64 timeout_us);   // 0x82
s32 sys_event_port_create(be<u32>* id, s32 type, u64 name);             // 0x86
s32 sys_event_port_destroy(u32 id);                                     // 0x87
s32 sys_event_port_connect_local(u32 port, u32 queue);                  // 0x88
s32 sys_event_port_disconnect(u32 port);                                // 0x89
s32 sys_event_port_send(u32 port, u64 data1, u64 data2, u64 data3);     // 0x8a

// lv2 semaphores (semaphore.cpp)
s32 sys_semaphore_create(be<u32>* id, const sys_semaphore_attribute_t* attr, s32 initial, s32 max);   // 0x5a
s32 sys_semaphore_destroy(u32 id);                 // 0x5b
s32 sys_semaphore_wait(u32 id, u64 timeout_us);    // 0x5c
s32 sys_semaphore_trywait(u32 id);                 // 0x5d
s32 sys_semaphore_post(u32 id, s32 count);         // 0x5e
s32 sys_semaphore_get_value(u32 id, be<s32>* value);   // 0x72

// sceNpTrophy (sysutil.cpp): trophies are accepted and logged
s32 sceNpTrophyInit(void* pool, u32 size, u32 container, u64 options);
s32 sceNpTrophyTerm();
s32 sceNpTrophyCreateContext(be<u32>* ctx, const void* comm_id, const void* comm_sign, u64 options);
s32 sceNpTrophyDestroyContext(u32 ctx);
s32 sceNpTrophyCreateHandle(be<u32>* handle);
s32 sceNpTrophyDestroyHandle(u32 handle);
s32 sceNpTrophyRegisterContext(u32 ctx, u32 handle, s32 (*status)(u32 ctx, s32 status, s32 completed, s32 total, void* arg),
                               void* arg, u64 options);
s32 sceNpTrophyGetRequiredDiskSpace(u32 ctx, u32 handle, be<u64>* bytes, u64 options);
s32 sceNpTrophyUnlockTrophy(u32 ctx, u32 handle, s32 trophy_id, be<s32>* platinum_id);

}  // extern "C"

// ---- cellVdec (vdec.cpp): the video decoder the movie player feeds MPEG-2 access units to
namespace gowc::ps3 {
enum : u32 {
    CELL_VDEC_CODEC_TYPE_MPEG2 = 0,
    CELL_VDEC_MSG_TYPE_AUDONE = 0,    // an access unit was taken (its buffer may be reused)
    CELL_VDEC_MSG_TYPE_PICOUT = 1,    // a picture is ready for cellVdecGetPicture
    CELL_VDEC_MSG_TYPE_SEQDONE = 2,   // cellVdecEndSeq finished
    CELL_VDEC_MSG_TYPE_ERROR = 3,
    CELL_VDEC_PICFMT_RGBA32_ILV = 1,
    CELL_VDEC_ERROR_ARG = 0x80610101,
    CELL_VDEC_ERROR_SEQ = 0x80610102,
    CELL_VDEC_ERROR_BUSY = 0x80610103,
    CELL_VDEC_ERROR_EMPTY = 0x80610104,
};
struct CellVdecTypeEx {
    be<u32> codecType;            // 0x00
    be<u32> profileLevel;         // 0x04
    be<u32> codecSpecificInfo;    // 0x08 (MPEG-2: CellVdecMpeg2SpecificInfo)
};
GOWC_SIZE(CellVdecTypeEx, 0x0c);
struct CellVdecMpeg2SpecificInfo {
    be<u32> thisSize;                 // 0x00 8
    be<u16> maxDecodedFrameWidth;     // 0x04
    be<u16> maxDecodedFrameHeight;    // 0x06
};
struct CellVdecAttr {
    be<u32> memSize;            // 0x00 the memory the decoder wants
    u8 cmdDepth;                // 0x04
    u8 _05[3];
    be<u32> decoderVerUpper;    // 0x08
    be<u32> decoderVerLower;    // 0x0c
};
GOWC_SIZE(CellVdecAttr, 0x10);
struct CellVdecResourceEx {
    be<u32> memAddr;              // 0x00
    be<u32> memSize;              // 0x04
    be<s32> ppuThreadPriority;    // 0x08
    be<u32> ppuThreadStackSize;   // 0x0c
    be<s32> spuThreadPriority;    // 0x10
    be<u32> numOfSpus;            // 0x14
    be<u32> spursResource;        // 0x18 {spurs, priorities[8], maxContention}
};
using CellVdecCbMsg = u32(u32 handle, u32 msgType, s32 msgData, void* arg);
struct CellVdecCb {
    bfn<CellVdecCbMsg> cbFunc;    // 0x00
    bep<void> cbArg;              // 0x04
};
struct CellCodecTimeStamp {
    be<u32> upper, lower;         // 0xffffffff both: none
};
struct CellVdecAuInfo {
    be<u32> startAddr;            // 0x00
    be<u32> size;                 // 0x04
    CellCodecTimeStamp pts;       // 0x08
    CellCodecTimeStamp dts;       // 0x10
    be<u64> userData;             // 0x18
    be<u64> codecSpecificData;    // 0x20
};
GOWC_SIZE(CellVdecAuInfo, 0x28);
struct CellVdecPicFormat {
    be<u32> formatType;           // 0x00 CELL_VDEC_PICFMT_*
    be<u32> colorMatrixType;      // 0x04 0 BT.601, 1 BT.709
    u8 alpha;                     // 0x08
};
struct CellVdecMpeg2Info {
    be<u16> horizontal_size;            // 0x00
    be<u16> vertical_size;              // 0x02
    u8 aspect_ratio_information;        // 0x04
    u8 frame_rate_code;                 // 0x05 1 23.976 .. 8 60
    u8 progressive_sequence;            // 0x06
    u8 low_delay;                       // 0x07
    u8 _08[0xd8];                       // the rest of the SDK's structure (not filled)
};
struct CellVdecPicItem {
    be<u32> codecType;                  // 0x00
    be<u32> startAddr;                  // 0x04
    be<u32> size;                       // 0x08
    u8 auNum;                           // 0x0c
    u8 _0d[3];
    CellCodecTimeStamp auPts[2];        // 0x10
    CellCodecTimeStamp auDts[2];        // 0x20
    be<u64> auUserData[2];              // 0x30
    be<s32> status;                     // 0x40
    be<s32> attr;                       // 0x44
    bep<CellVdecMpeg2Info> picInfo;     // 0x48
};
GOWC_SIZE(CellVdecPicItem, 0x50);   // (0x4c + the u64 alignment)
}  // namespace gowc::ps3

extern "C" {
using namespace gowc;
using namespace gowc::ps3;
s32 cellVdecQueryAttrEx(const CellVdecTypeEx* type, CellVdecAttr* attr);
s32 cellVdecOpenEx(const CellVdecTypeEx* type, const CellVdecResourceEx* res, const CellVdecCb* cb, be<u32>* handle);
s32 cellVdecClose(u32 handle);
s32 cellVdecStartSeq(u32 handle);
s32 cellVdecEndSeq(u32 handle);
s32 cellVdecDecodeAu(u32 handle, u32 mode, const CellVdecAuInfo* au);
s32 cellVdecGetPicItem(u32 handle, bep<const CellVdecPicItem>* item);
s32 cellVdecGetPicture(u32 handle, const CellVdecPicFormat* format, u8* out);
}  // extern "C"
