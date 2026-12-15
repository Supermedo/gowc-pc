#pragma once

#include <cctype>
#include <cerrno>
#include <cstring>
#include <string>
#include <string_view>

#ifndef _WIN32
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace gowc::util {

inline char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + ('a' - 'A')) : c;
}

inline bool iequals_ascii(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    }
    return true;
}

inline bool istarts_with_ascii(std::string_view s, std::string_view prefix) {
    if (s.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i) {
        if (ascii_lower(s[i]) != ascii_lower(prefix[i])) return false;
    }
    return true;
}

inline bool ends_with_ci_ascii(std::string_view s, std::string_view suffix) {
    if (s.size() < suffix.size()) return false;
    return iequals_ascii(s.substr(s.size() - suffix.size()), suffix);
}

inline bool icontains_ascii(std::string_view hay, std::string_view needle) {
    if (needle.empty()) return true;
    if (needle.size() > hay.size()) return false;
    for (size_t i = 0; i + needle.size() <= hay.size(); ++i) {
        size_t j = 0;
        while (j < needle.size() && ascii_lower(hay[i + j]) == ascii_lower(needle[j])) ++j;
        if (j == needle.size()) return true;
    }
    return false;
}

inline bool iless_ascii(std::string_view a, std::string_view b) {
    const size_t n = a.size() < b.size() ? a.size() : b.size();
    for (size_t i = 0; i < n; ++i) {
        char ca = ascii_lower(a[i]);
        char cb = ascii_lower(b[i]);
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

inline std::string to_lower_ascii(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = ascii_lower(c);
    return out;
}

inline std::string_view trim_sv(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

inline bool is_all_digits(std::string_view s) {
    if (s.empty()) return false;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

#ifndef _WIN32
inline bool fast_is_dir_cstr(const char* p) {
    struct stat st;
    return ::stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

inline bool fast_is_file_cstr(const char* p) {
    struct stat st;
    return ::stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

inline bool fast_exists_cstr(const char* p) {
    struct stat st;
    return ::stat(p, &st) == 0;
}

inline std::string fast_realpath_str(const std::string& p) {
    char buf[PATH_MAX];
    if (::realpath(p.c_str(), buf)) return std::string(buf);
    return p;
}

inline bool fstatat_is_dir(int dirfd, const char* rel) {
    struct stat st;
    return ::fstatat(dirfd, rel, &st, 0) == 0 && S_ISDIR(st.st_mode);
}

inline bool fstatat_is_file(int dirfd, const char* rel) {
    struct stat st;
    return ::fstatat(dirfd, rel, &st, 0) == 0 && S_ISREG(st.st_mode);
}

inline bool read_openat_to_string(int dirfd, const char* rel, std::string& out) {
    int fd = ::openat(dirfd, rel, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    out.clear();
    constexpr size_t kStackChunk = 8192;
    char buf[kStackChunk];
    ssize_t n = 0;
    do {
        n = ::read(fd, buf, kStackChunk);
    } while (n < 0 && errno == EINTR);
    if (n < 0) {
        ::close(fd);
        return false;
    }
    size_t got = static_cast<size_t>(n);
    out.assign(buf, got);
    if (got == kStackChunk) {
        while (true) {
            ssize_t r = ::read(fd, buf, kStackChunk);
            if (r < 0) {
                if (errno == EINTR) continue;
                ::close(fd);
                out.clear();
                return false;
            }
            if (r == 0) break;
            out.append(buf, static_cast<size_t>(r));
        }
    }
    ::close(fd);
    return true;
}
#endif

}  // namespace gowc::util
