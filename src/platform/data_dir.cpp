// SuperMedo God of War Collection PC - PC feature: where the port keeps the player's files (platform/data_dir.h).
#include "platform/data_dir.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <cstdlib>
#include "platform/linux_compat.h"
#endif

#include <string>

namespace fs = std::filesystem;

namespace gowc::data_dir {

namespace {

#ifdef _WIN32
fs::path env(const wchar_t* name) {
    std::wstring buf(32768, L'\0');
    const DWORD n = GetEnvironmentVariableW(name, buf.data(), DWORD(buf.size()));
    buf.resize(n < buf.size() ? n : 0);
    return fs::path(buf);
}
#define GOWC_ENV(name) env(L"" name)

fs::path exe_dir() {
    std::wstring buf(32768, L'\0');
    buf.resize(GetModuleFileNameW(nullptr, buf.data(), DWORD(buf.size())));
    return fs::path(buf).parent_path();
}
#else
fs::path env(const char* name) {
    const char* v = std::getenv(name);
    return v ? fs::path(v) : fs::path();
}
#define GOWC_ENV(name) env(name)

fs::path exe_dir() { return linux_compat::exe_dir(); }
#endif

}  // namespace

const fs::path& launcher_data() {
    static const fs::path dir = [] {
        fs::path d = GOWC_ENV("RECOMPLAUNCHER_DATA");
        std::error_code ec;
        if (!d.empty()) fs::create_directories(d, ec);
        return d;
    }();
    return dir;
}

const fs::path& path() {
    static const fs::path dir = launcher_data().empty() ? exe_dir() : launcher_data();
    return dir;
}

bool under_launcher() {
    static const bool yes = !GOWC_ENV("RECOMPLAUNCHER").empty();
    return yes;
}

}  // namespace gowc::data_dir
