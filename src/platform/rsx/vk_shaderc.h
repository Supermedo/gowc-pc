// SuperMedo God of War Collection PC - PC feature (no PS3 counterpart):
// Self-contained dynamic loader for shaderc_shared.dll / libshaderc_shared.dll (HLSL -> Vulkan 1.2 SPIR-V compiler).
#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

namespace gowc::rsx::shaderc {

struct Compiler;
struct CompileOptions;
struct CompilationResult;

enum ShaderKind : int {
    kVertexShader = 0,
    kFragmentShader = 1,
    kComputeShader = 2,
};

enum SourceLanguage : int {
    kLangGLSL = 0,
    kLangHLSL = 1,
};

enum TargetEnv : int {
    kEnvVulkan = 0,
};

enum OptimizationLevel : int {
    kOptZero = 0,
    kOptSize = 1,
    kOptPerformance = 2,
};

enum UniformKind : int {
    kUniformImage = 0,
    kUniformSampler = 1,
    kUniformTexture = 2,
    kUniformBuffer = 3,
    kUniformStorageBuffer = 4,
    kUniformUAV = 5,
};

enum CompilationStatus : int {
    kStatusSuccess = 0,
};

struct Api {
    HMODULE lib = nullptr;
    bool ok = false;

    Compiler* (*compiler_initialize)() = nullptr;
    void (*compiler_release)(Compiler*) = nullptr;
    CompileOptions* (*compile_options_initialize)() = nullptr;
    void (*compile_options_release)(CompileOptions*) = nullptr;
    void (*set_source_language)(CompileOptions*, int) = nullptr;
    void (*set_target_env)(CompileOptions*, int, uint32_t) = nullptr;
    void (*set_optimization_level)(CompileOptions*, int) = nullptr;
    void (*set_hlsl_io_mapping)(CompileOptions*, bool) = nullptr;
    void (*set_hlsl_offsets)(CompileOptions*, bool) = nullptr;
    void (*set_auto_map_locations)(CompileOptions*, bool) = nullptr;
    void (*set_binding_base)(CompileOptions*, int, uint32_t) = nullptr;
    CompilationResult* (*compile_into_spv)(const Compiler*, const char*, size_t, int, const char*, const char*, const CompileOptions*) = nullptr;
    void (*result_release)(CompilationResult*) = nullptr;
    int (*result_get_status)(const CompilationResult*) = nullptr;
    size_t (*result_get_length)(const CompilationResult*) = nullptr;
    const char* (*result_get_bytes)(const CompilationResult*) = nullptr;
    const char* (*result_get_error_message)(const CompilationResult*) = nullptr;

    static HMODULE try_load() {
        wchar_t exe[MAX_PATH]{};
        const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring dir;
        if (n > 0 && n < MAX_PATH) {
            std::wstring p(exe, n);
            const size_t slash = p.find_last_of(L"\\/");
            if (slash != std::wstring::npos) dir = p.substr(0, slash + 1);
        }
        auto load_one = [](const std::wstring& path) -> HMODULE {
            return path.empty() ? nullptr : LoadLibraryW(path.c_str());
        };
        if (!dir.empty()) {
            if (HMODULE h = load_one(dir + L"shaderc_shared.dll")) return h;
            if (HMODULE h = load_one(dir + L"libshaderc_shared.dll")) return h;
        }
        if (HMODULE h = LoadLibraryW(L"shaderc_shared.dll")) return h;
        if (HMODULE h = LoadLibraryW(L"libshaderc_shared.dll")) return h;
        wchar_t sdk[MAX_PATH]{};
        const DWORD sn = GetEnvironmentVariableW(L"VULKAN_SDK", sdk, MAX_PATH);
        if (sn > 0 && sn < MAX_PATH) {
            std::wstring base(sdk, sn);
            if (!base.empty() && base.back() != L'\\' && base.back() != L'/') base += L'\\';
            if (HMODULE h = load_one(base + L"Bin\\shaderc_shared.dll")) return h;
            if (HMODULE h = load_one(base + L"Bin\\libshaderc_shared.dll")) return h;
        }
        return nullptr;
    }

    Api() {
        lib = try_load();
        if (!lib) return;
        auto load = [&](auto& fn, const char* name) -> bool {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(reinterpret_cast<void*>(GetProcAddress(lib, name)));
            return fn != nullptr;
        };
        ok = load(compiler_initialize, "shaderc_compiler_initialize") &&
             load(compiler_release, "shaderc_compiler_release") &&
             load(compile_options_initialize, "shaderc_compile_options_initialize") &&
             load(compile_options_release, "shaderc_compile_options_release") &&
             load(set_source_language, "shaderc_compile_options_set_source_language") &&
             load(set_target_env, "shaderc_compile_options_set_target_env") &&
             load(set_optimization_level, "shaderc_compile_options_set_optimization_level") &&
             load(set_hlsl_io_mapping, "shaderc_compile_options_set_hlsl_io_mapping") &&
             load(set_hlsl_offsets, "shaderc_compile_options_set_hlsl_offsets") &&
             load(set_auto_map_locations, "shaderc_compile_options_set_auto_map_locations") &&
             load(set_binding_base, "shaderc_compile_options_set_binding_base") &&
             load(compile_into_spv, "shaderc_compile_into_spv") &&
             load(result_release, "shaderc_result_release") &&
             load(result_get_status, "shaderc_result_get_compilation_status") &&
             load(result_get_length, "shaderc_result_get_length") &&
             load(result_get_bytes, "shaderc_result_get_bytes") &&
             load(result_get_error_message, "shaderc_result_get_error_message");
    }
};

inline const Api& api() {
    static const Api instance;
    return instance;
}

// Descriptor binding bases matching our Vulkan RSX pipeline layout:
//   Set 0: b0..b2   -> bindings 0..2   (UBO: VpConst, DrawCB, FpConst)
//          t0..t15  -> bindings 10..25 (SAMPLED_IMAGE: fragment textures)
//          t16..t19 -> bindings 26..29 (SAMPLED_IMAGE: vertex textures)
//          s0..s15  -> bindings 40..55 (SAMPLER: fragment samplers)
//          s16..s19 -> bindings 56..59 (SAMPLER: vertex samplers)
//          s20..s35 -> bindings 60..75 (SAMPLER: shadow compare samplers)
//   Set 1: t0,space1 -> binding 10    (STORAGE_BUFFER: vbuf ByteAddressBuffer)
constexpr uint32_t kBaseBuffer = 0;
constexpr uint32_t kBaseTexture = 10;
constexpr uint32_t kBaseSampler = 40;
constexpr uint32_t kBaseStorage = 0;

// Thread-safe HLSL -> Vulkan 1.2 SPIR-V compile. Uses a per-thread shaderc_compiler_t.
inline bool compile_hlsl(const std::string& hlsl, ShaderKind kind, const char* entry, const char* name,
                         std::vector<uint8_t>& out_spv, std::string& out_err, bool use_rsx_bases = true,
                         bool optimize = true) {
    const Api& a = api();
    if (!a.ok) {
        out_err = "shaderc_shared.dll not available";
        return false;
    }
    thread_local struct ThreadCompiler {
        Compiler* c = nullptr;
        ThreadCompiler() { if (api().ok) c = api().compiler_initialize(); }
        ~ThreadCompiler() { if (c && api().ok) api().compiler_release(c); }
    } tc;
    if (!tc.c) {
        out_err = "shaderc_compiler_initialize failed";
        return false;
    }
    CompileOptions* opt = a.compile_options_initialize();
    a.set_source_language(opt, kLangHLSL);
    a.set_target_env(opt, kEnvVulkan, (1u << 22) | (2u << 12));   // Vulkan 1.2
    a.set_optimization_level(opt, optimize ? kOptPerformance : kOptZero);
    a.set_hlsl_io_mapping(opt, true);
    a.set_hlsl_offsets(opt, true);
    a.set_auto_map_locations(opt, true);
    if (use_rsx_bases) {
        a.set_binding_base(opt, kUniformBuffer, kBaseBuffer);
        a.set_binding_base(opt, kUniformTexture, kBaseTexture);
        a.set_binding_base(opt, kUniformSampler, kBaseSampler);
        a.set_binding_base(opt, kUniformStorageBuffer, kBaseStorage);
    }
    CompilationResult* res = a.compile_into_spv(tc.c, hlsl.data(), hlsl.size(), int(kind), name, entry, opt);
    a.compile_options_release(opt);
    if (!res) {
        out_err = "shaderc_compile_into_spv returned null";
        return false;
    }
    const int status = a.result_get_status(res);
    if (status != kStatusSuccess) {
        const char* msg = a.result_get_error_message(res);
        out_err = msg ? msg : "unknown shaderc error";
        a.result_release(res);
        return false;
    }
    const size_t len = a.result_get_length(res);
    const char* bytes = a.result_get_bytes(res);
    out_spv.assign(reinterpret_cast<const uint8_t*>(bytes), reinterpret_cast<const uint8_t*>(bytes) + len);
    a.result_release(res);
    return true;
}

}  // namespace gowc::rsx::shaderc
