// SuperMedo God of War Collection PC - cellSysutil callbacks, cellSysmodule, sceNp and memory containers.
//
// The PC has no system menu, so no system events (XMB open/close, exit request) are ever sent; the
// registered callbacks are kept so cellSysutilCheckCallback has something to call when that changes.
// Modules are part of the program, so loading one does nothing. PSN (sceNp) stays offline.
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include "sdk/libc.h"
#include "sdk/ps3_api.h"
#include "platform/trophies.h"

using namespace gowc;

namespace {

struct SysutilSlot {
    void (*fn)(u64 status, u64 param, void* user);
    void* user;
};
SysutilSlot g_slots[4];
u32 g_next_container = 1;
struct Container { u32 size, used; };
struct ContainerBlock { u32 cid, size; };
std::mutex g_container_mutex;
std::unordered_map<u32, Container> g_containers;
std::unordered_map<u32, ContainerBlock> g_container_blocks;

}  // namespace

extern "C" {

// @sdk cellSysutilRegisterCallback
s32 cellSysutilRegisterCallback(s32 slot, void (*fn)(u64, u64, void*), void* user) {
    if (slot < 0 || slot >= 4) return s32(0x8002b101);   // CELL_SYSUTIL_ERROR_VALUE
    g_slots[slot] = {fn, user};
    return 0;
}

// @sdk cellSysutilUnregisterCallback
s32 cellSysutilUnregisterCallback(s32 slot) {
    if (slot < 0 || slot >= 4) return s32(0x8002b101);
    g_slots[slot] = {};
    return 0;
}

// @sdk cellSysutilCheckCallback
s32 cellSysutilCheckCallback() { return 0; }

// @sdk cellSysmoduleLoadModule
s32 cellSysmoduleLoadModule(u16) { return 0; }

// @sdk cellSysmoduleUnloadModule
s32 cellSysmoduleUnloadModule(u16) { return 0; }

// @sdk sceNpInit
s32 sceNpInit(u32, void*) { return 0; }

// @sdk sceNpTerm
s32 sceNpTerm() { return 0; }

// @sdk sceNpTrophyInit
s32 sceNpTrophyInit(void*, u32, u32, u64) { return 0; }
// @sdk sceNpTrophyTerm
s32 sceNpTrophyTerm() { return 0; }
// @sdk sceNpTrophyCreateContext
// (PC feature) the set is read from the game copy's trophy pack: platform/trophies.h. comm_id is the
// SceNpCommunicationId: 9 characters ("NPWR00950"), a 0, the number
s32 sceNpTrophyCreateContext(be<u32>* ctx, const void* comm_id, const void*, u64) {
    *ctx = 1;
    if (comm_id) {
        const char* c = static_cast<const char*>(comm_id);
        char id[10] = {};
        std::memcpy(id, c, 9);
        gowc::platform::trophies::open_set(id, static_cast<unsigned char>(c[10]));
    }
    return 0;
}
// @sdk sceNpTrophyDestroyContext
s32 sceNpTrophyDestroyContext(u32) { return 0; }
// @sdk sceNpTrophyCreateHandle
s32 sceNpTrophyCreateHandle(be<u32>* handle) {
    *handle = 1;
    return 0;
}
// @sdk sceNpTrophyDestroyHandle
s32 sceNpTrophyDestroyHandle(u32) { return 0; }
// @sdk sceNpTrophyRegisterContext: the trophy set is installed already, so no progress is reported
s32 sceNpTrophyRegisterContext(u32, u32, s32 (*)(u32, s32, s32, s32, void*), void*, u64) { return 0; }
// @sdk sceNpTrophyGetRequiredDiskSpace
s32 sceNpTrophyGetRequiredDiskSpace(u32, u32, be<u64>* bytes, u64) {
    *bytes = 0;
    return 0;
}
// @sdk sceNpTrophyUnlockTrophy
// (PC feature) kept and shown: platform/trophies.h
s32 sceNpTrophyUnlockTrophy(u32, u32, s32 trophy_id, be<s32>* platinum_id) {
    std::printf("trophy %d unlocked\n", trophy_id);
    std::fflush(stdout);
    *platinum_id = gowc::platform::trophies::unlock(trophy_id);
    return 0;
}

// sys_memory_container_create (syscall 0x144): a container id and its size; the memory itself comes from
// the C heap when allocated from it
s32 sys_memory_container_create(be<u32>* cid, u32 size) {
    std::lock_guard<std::mutex> lock(g_container_mutex);
    const u32 id = g_next_container++;
    g_containers[id] = {size, 0};
    *cid = id;
    return 0;
}

// sys_memory_container_destroy (syscall 0x145)
s32 sys_memory_container_destroy(u32 cid) {
    std::lock_guard<std::mutex> lock(g_container_mutex);
    g_containers.erase(cid);
    return 0;
}

// sys_memory_allocate_from_container (syscall 0x15e): size in whole pages (1 MB with flags 0x400, else 64 KB);
// ENOMEM (0x80010004) when the container has no room
s32 sys_memory_allocate_from_container(u32 size, u32 cid, u64 flags, be<u32>* addr) {
    const u32 page = (flags & 0x400) ? 0x100000u : 0x10000u;
    if (size == 0 || size % page) return s32(0x80010002);   // EINVAL
    std::lock_guard<std::mutex> lock(g_container_mutex);
    auto it = g_containers.find(cid);
    if (it == g_containers.end()) return s32(0x80010005);   // ESRCH
    if (it->second.size - it->second.used < size) return s32(0x80010004);
    void* p = gowc::sdk::memalign(page, size);
    if (!p) return s32(0x80010004);
    it->second.used += size;
    g_container_blocks[addr_of(p)] = {cid, size};
    *addr = addr_of(p);
    return 0;
}

// sys_memory_free (syscall 0x15d)
s32 sys_memory_free(u32 addr) {
    std::lock_guard<std::mutex> lock(g_container_mutex);
    auto it = g_container_blocks.find(addr);
    if (it == g_container_blocks.end()) return s32(0x80010002);
    auto c = g_containers.find(it->second.cid);
    if (c != g_containers.end()) c->second.used -= it->second.size;
    gowc::sdk::free(ptr<void>(addr));
    g_container_blocks.erase(it);
    return 0;
}

}  // extern "C"
