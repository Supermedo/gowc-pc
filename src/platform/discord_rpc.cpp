// PC feature (no PS3 counterpart): Discord local IPC Rich Presence.
#include "platform/discord_rpc.h"

#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "gowc/arena.h"
#include <nlohmann/json.hpp>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace gowc::platform::discord_rpc {
namespace {

std::atomic<bool> g_stopping{true};
std::thread g_thread;

// Set this to the Discord application's ID to enable Rich Presence.
constexpr char GOWC_DISCORD_CLIENT_ID[] = "1585451686053417053";

bool valid_client_id(const char* id) {
    if (!id || !*id) return false;
    uint64_t value = 0;
    const char* end = id + std::strlen(id);
    const auto parsed = std::from_chars(id, end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end && value != 0;
}

void sleep_while_running(std::chrono::milliseconds duration) {
    constexpr auto interval = std::chrono::milliseconds(100);
    while (!g_stopping.load() && duration.count() > 0) {
        const auto pause = duration < interval ? duration : interval;
        std::this_thread::sleep_for(pause);
        duration -= pause;
    }
}

class IpcConnection {
public:
    IpcConnection() = default;
    IpcConnection(const IpcConnection&) = delete;
    IpcConnection& operator=(const IpcConnection&) = delete;
    ~IpcConnection() { close(); }

    bool connect() {
#ifdef _WIN32
        for (unsigned i = 0; i < 10 && !g_stopping.load(); ++i) {
            wchar_t path[64];
            swprintf(path, sizeof(path) / sizeof(path[0]), L"\\\\.\\pipe\\discord-ipc-%u", i);
            if (!WaitNamedPipeW(path, 100)) continue;
            handle_ = CreateFileW(path, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (handle_ != INVALID_HANDLE_VALUE) return true;
        }
#else
        for (const std::string& path : socket_paths()) {
            sockaddr_un address{};
            if (g_stopping.load() || path.size() >= sizeof(address.sun_path)) continue;
            const int fd = socket(AF_UNIX, SOCK_STREAM, 0);
            if (fd < 0) continue;

            address = {};
            address.sun_family = AF_UNIX;
            std::memcpy(address.sun_path, path.c_str(), path.size() + 1);
            if (::connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
                ::close(fd);
                continue;
            }
            const int flags = fcntl(fd, F_GETFL, 0);
            if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
                ::close(fd);
                continue;
            }
            fd_ = fd;
            return true;
        }
#endif
        return false;
    }

    bool send_packet(uint32_t opcode, const std::string& payload) {
        uint8_t header[8];
        write_u32(header, opcode);
        write_u32(header + 4, static_cast<uint32_t>(payload.size()));
        return write_all(header, sizeof(header)) && write_all(
            reinterpret_cast<const uint8_t*>(payload.data()), payload.size());
    }

    bool receive_ready(std::chrono::milliseconds timeout) {
        using clock = std::chrono::steady_clock;
        const auto deadline = clock::now() + timeout;
        while (!g_stopping.load() && clock::now() < deadline) {
            uint8_t bytes[1024];
            const int count = read_some(bytes, sizeof(bytes));
            if (count < 0) return false;
            if (count > 0) received_.insert(received_.end(), bytes, bytes + count);
            while (received_.size() >= 8) {
                const uint32_t opcode = read_u32(received_.data());
                const uint32_t length = read_u32(received_.data() + 4);
                if (length > 1024 * 1024) return false;
                if (received_.size() < static_cast<size_t>(length) + 8) break;
                const std::string payload(received_.begin() + 8, received_.begin() + 8 + length);
                received_.erase(received_.begin(), received_.begin() + 8 + length);
                if (opcode == 3) {
                    if (!send_packet(4, payload)) return false;
                } else if (opcode == 1) {
                    return true;
                } else if (opcode == 2) {
                    return false;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return false;
    }

    bool drain() {
        uint8_t bytes[1024];
        for (;;) {
            const int count = read_some(bytes, sizeof(bytes));
            if (count < 0) return false;
            if (count == 0) break;
            received_.insert(received_.end(), bytes, bytes + count);
        }
        while (received_.size() >= 8) {
            const uint32_t opcode = read_u32(received_.data());
            const uint32_t length = read_u32(received_.data() + 4);
            if (length > 1024 * 1024) return false;
            if (received_.size() < static_cast<size_t>(length) + 8) break;
            const std::string payload(received_.begin() + 8, received_.begin() + 8 + length);
            received_.erase(received_.begin(), received_.begin() + 8 + length);
            if (opcode == 3 && !send_packet(4, payload)) return false;
            if (opcode == 2) return false;
        }
        return true;
    }

    void close() {
#ifdef _WIN32
        if (handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
            handle_ = INVALID_HANDLE_VALUE;
        }
#else
        if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
        }
#endif
    }

private:
    static void write_u32(uint8_t* bytes, uint32_t value) {
        bytes[0] = static_cast<uint8_t>(value);
        bytes[1] = static_cast<uint8_t>(value >> 8);
        bytes[2] = static_cast<uint8_t>(value >> 16);
        bytes[3] = static_cast<uint8_t>(value >> 24);
    }

    static uint32_t read_u32(const uint8_t* bytes) {
        return static_cast<uint32_t>(bytes[0]) |
               (static_cast<uint32_t>(bytes[1]) << 8) |
               (static_cast<uint32_t>(bytes[2]) << 16) |
               (static_cast<uint32_t>(bytes[3]) << 24);
    }

    bool write_all(const uint8_t* bytes, size_t length) {
        size_t written = 0;
        while (written < length) {
#ifdef _WIN32
            DWORD count = 0;
            const DWORD amount = static_cast<DWORD>(length - written);
            if (!WriteFile(handle_, bytes + written, amount, &count, nullptr) || count == 0) return false;
            written += count;
#else
            int flags = 0;
#ifdef MSG_NOSIGNAL
            flags = MSG_NOSIGNAL;
#endif
            const ssize_t count = ::send(fd_, bytes + written, length - written, flags);
            if (count < 0 && errno == EINTR) continue;
            if (count <= 0) return false;
            written += static_cast<size_t>(count);
#endif
        }
        return true;
    }

    int read_some(uint8_t* bytes, size_t capacity) {
#ifdef _WIN32
        DWORD available = 0;
        if (!PeekNamedPipe(handle_, nullptr, 0, nullptr, &available, nullptr)) return -1;
        if (available == 0) return 0;
        DWORD count = 0;
        const DWORD amount = available < capacity ? available : static_cast<DWORD>(capacity);
        if (!ReadFile(handle_, bytes, amount, &count, nullptr)) return -1;
        return static_cast<int>(count);
#else
        const ssize_t count = ::recv(fd_, bytes, capacity, MSG_DONTWAIT);
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return 0;
        return count == 0 ? -1 : static_cast<int>(count);
#endif
    }

#ifndef _WIN32
    static std::vector<std::string> socket_paths() {
        std::vector<std::string> bases;
        if (const char* runtime = std::getenv("XDG_RUNTIME_DIR"); runtime && *runtime)
            bases.emplace_back(runtime);
        bases.emplace_back("/tmp");
        bases.emplace_back("/run/user/" + std::to_string(static_cast<unsigned long>(getuid())));

        std::vector<std::string> paths;
        for (const std::string& base : bases) {
            for (unsigned i = 0; i < 10; ++i) {
                paths.emplace_back(base + "/discord-ipc-" + std::to_string(i));
            }
        }
        return paths;
    }

    int fd_ = -1;
#else
    HANDLE handle_ = INVALID_HANDLE_VALUE;
#endif
    std::vector<uint8_t> received_;
};

uint32_t process_id() {
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return static_cast<uint32_t>(getpid());
#endif
}

std::string activity_payload(int game) {
    const char* name = game == 1 ? "God of War" : "God of War II";
    const char* asset = game == 1
        ? "https://raw.githubusercontent.com/Supermedo/gowc-pc/refs/heads/main/res/gow1_256.png"
        : "https://raw.githubusercontent.com/Supermedo/gowc-pc/refs/heads/main/res/gow2_256.png";
    nlohmann::json payload = {
        {"cmd", "SET_ACTIVITY"},
        {"args", {
            {"pid", process_id()},
            {"activity", {
                {"type", 0},
                {"details", std::string("Playing ") + name},
                {"assets", {
                    {"large_image", asset},
                    {"large_text", name}
                }},
                {"buttons", nlohmann::json::array({
                    nlohmann::json{{"label", "GitHub"}, {"url", "https://github.com/Supermedo/gowc-pc"}}
                })}
            }}
        }},
        {"nonce", "gowc-presence"}
    };
    return payload.dump();
}

std::string clear_payload() {
    nlohmann::json payload = {
        {"cmd", "SET_ACTIVITY"},
        {"args", {
            {"pid", process_id()},
            {"activity", nullptr}
        }},
        {"nonce", "gowc-presence-clear"}
    };
    return payload.dump();
}

void run(int game, std::string client_id) {
    bool unavailable_reported = false;
    while (!g_stopping.load()) {
        IpcConnection connection;
        if (!connection.connect()) {
            if (!unavailable_reported) {
                gowc::log("[discord] Discord desktop client is unavailable; Rich Presence will retry\n");
                unavailable_reported = true;
            }
            sleep_while_running(std::chrono::seconds(5));
            continue;
        }

        const std::string handshake = std::string("{\"v\":1,\"client_id\":\"") + client_id + "\"}";
        if (!connection.send_packet(0, handshake) ||
            !connection.receive_ready(std::chrono::seconds(5)) ||
            !connection.send_packet(1, activity_payload(game))) {
            gowc::log("[discord] Discord IPC handshake or activity update failed; retrying\n");
            sleep_while_running(std::chrono::seconds(5));
            continue;
        }

        unavailable_reported = false;
        gowc::log("[discord] Rich Presence connected for %s\n", game == 1 ? "God of War" : "God of War II");
        bool alive = true;
        while (!g_stopping.load() && alive) {
            alive = connection.drain();
            if (alive) sleep_while_running(std::chrono::milliseconds(200));
        }
        if (alive) connection.send_packet(1, clear_payload());
        if (!g_stopping.load()) gowc::log("[discord] Discord IPC disconnected; retrying\n");
    }
}

}  // namespace

void start(int game) {
    const char* client_id = GOWC_DISCORD_CLIENT_ID;
    if (!client_id || !*client_id) return;
    if (!valid_client_id(client_id)) {
        gowc::log("[discord] GOWC_DISCORD_CLIENT_ID must be a numeric Discord application ID\n");
        return;
    }
    g_stopping.store(false);
    g_thread = std::thread(run, game, std::string(client_id));
}

void stop() {
    g_stopping.store(true);
    if (g_thread.joinable()) g_thread.join();
}

}  // namespace gowc::platform::discord_rpc
