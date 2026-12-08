// SuperMedo God of War Collection PC: core types shared by all decompiled code.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace gowc {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using s8 = std::int8_t;
using s16 = std::int16_t;
using s32 = std::int32_t;
using s64 = std::int64_t;
using f32 = float;
using f64 = double;

template <class T>
inline T bswap(T v) {
    static_assert(std::is_trivially_copyable_v<T>);
    if constexpr (sizeof(T) == 1) {
        return v;
    } else {
        using U = std::conditional_t<sizeof(T) == 2, u16, std::conditional_t<sizeof(T) == 4, u32, u64>>;
        U u;
        std::memcpy(&u, &v, sizeof(T));
        if constexpr (sizeof(T) == 2) u = __builtin_bswap16(u);
        if constexpr (sizeof(T) == 4) u = __builtin_bswap32(u);
        if constexpr (sizeof(T) == 8) u = __builtin_bswap64(u);
        std::memcpy(&v, &u, sizeof(T));
        return v;
    }
}

// Big-endian scalar field of a PS3 data structure.
template <class T>
struct be {
    T raw;   // stored big-endian
    be() = default;
    be(T v) : raw(bswap(v)) {}
    operator T() const { return bswap(raw); }
    be& operator=(T v) { raw = bswap(v); return *this; }
    be& operator+=(T v) { return *this = T(*this) + v; }
    be& operator-=(T v) { return *this = T(*this) - v; }
    be& operator|=(T v) { return *this = T(*this) | v; }
    be& operator&=(T v) { return *this = T(*this) & v; }
    be& operator^=(T v) { return *this = T(*this) ^ v; }
    be& operator++() { return *this = T(*this) + 1; }
    be& operator--() { return *this = T(*this) - 1; }
    T operator++(int) { T o = *this; *this = o + 1; return o; }
    T operator--(int) { T o = *this; *this = o - 1; return o; }
};
static_assert(sizeof(be<u32>) == 4 && alignof(be<u32>) == 4);

// Big-endian 32-bit pointer field. Game memory lives in the low-4 GB arena, so the stored value is the
// native address. Behaves like T*.
template <class T>
struct bep {
    be<u32> addr;
    bep() = default;
    bep(std::nullptr_t) : addr(0) {}
    bep(T* p) : addr(to_addr(p)) {}
    bep& operator=(T* p) { addr = to_addr(p); return *this; }
    T* get() const { return reinterpret_cast<T*>(static_cast<std::uintptr_t>(u32(addr))); }
    operator T*() const { return get(); }
    T* operator->() const { return get(); }
    explicit operator bool() const { return u32(addr) != 0; }
    static u32 to_addr(T* p);
};
static_assert(sizeof(bep<int>) == 4);

void fatal_pointer_above_4g(const void* p);

template <class T>
u32 bep<T>::to_addr(T* p) {
    auto v = reinterpret_cast<std::uintptr_t>(p);
    if (v >> 32) fatal_pointer_above_4g(p);
    return static_cast<u32>(v);
}

// Big-endian 32-bit function pointer field: PS3 data that holds a function descriptor (OPD) address, such
// as registration records, callback tables or factory slots filled in at run time. The port stores the
// native function's address; the exe image is mapped below 4 GB, so it fits. F is a function type
// (bfn<void*(u32)>); the field behaves like F*.
template <class F>
struct bfn {
    static_assert(std::is_function_v<F>, "bfn<F>: F is a function type");
    be<u32> addr;
    bfn() = default;
    bfn(std::nullptr_t) : addr(0) {}
    bfn(F* f) : addr(to_addr(f)) {}
    bfn& operator=(F* f) { addr = to_addr(f); return *this; }
    F* get() const { return reinterpret_cast<F*>(static_cast<std::uintptr_t>(u32(addr))); }
    operator F*() const { return get(); }
    explicit operator bool() const { return u32(addr) != 0; }
    static u32 to_addr(F* f) {
        auto v = reinterpret_cast<std::uintptr_t>(f);
        if (v >> 32) fatal_pointer_above_4g(reinterpret_cast<const void*>(v));
        return static_cast<u32>(v);
    }
};
static_assert(sizeof(bfn<void()>) == 4);

// Address (u32) <-> pointer helpers for code that does pointer arithmetic on 32-bit addresses.
template <class T = void>
inline T* ptr(u32 addr) { return reinterpret_cast<T*>(static_cast<std::uintptr_t>(addr)); }
inline u32 addr_of(const void* p) {
    auto v = reinterpret_cast<std::uintptr_t>(p);
    if (v >> 32) fatal_pointer_above_4g(p);
    return static_cast<u32>(v);
}

}  // namespace gowc

// Field-offset check against the PS3 layout: GOWC_OFFSET(Type, field, 0x1c);
#define GOWC_OFFSET(T, f, off) static_assert(offsetof(T, f) == (off), #T "::" #f " offset")
#define GOWC_SIZE(T, n) static_assert(sizeof(T) == (n), #T " size")
