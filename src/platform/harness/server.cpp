// SuperMedo God of War Collection PC - PC development feature (no PS3 counterpart): Winsock2 TCP JSON-lines
// server for the agent harness (127.0.0.1 only, accept thread + one thread per client connection).
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <cstdlib>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <pthread.h>
#include <unistd.h>
using SOCKET = int;
constexpr SOCKET INVALID_SOCKET = -1;
constexpr int SOCKET_ERROR = -1;
#define SD_SEND SHUT_WR
inline int closesocket(SOCKET s) { return ::close(s); }
inline int WSAGetLastError() { return errno; }
#define WSAEINTR EINTR
#define WSAEMFILE EMFILE
#define WSAENOBUFS ENOBUFS
inline void Sleep(unsigned ms) { ::usleep(ms * 1000u); }
#endif

#include <cstdint>
#include <cstring>
#include <exception>
#include <string>
#include <string_view>
#include <thread>

#include "gowc/arena.h"
#include "platform/harness/harness.h"
#include "platform/harness/history.h"
#include "platform/harness/internal.h"
#include "platform/harness/json.h"

namespace gowc::harness::detail {
namespace {

constexpr size_t kMaxLineBytes = 1024 * 1024;  // 1 MiB wire limit (AGENT_HARNESS_PROTOCOL.md section 2)

SOCKET g_listen_sock = INVALID_SOCKET;

bool send_all(SOCKET s, const char* data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        const size_t chunk = (len - sent) > 0x40000000u ? 0x40000000u : (len - sent);
        const int n = ::send(s, data + sent, int(chunk),
#ifdef MSG_NOSIGNAL
                             MSG_NOSIGNAL
#else
                             0
#endif
        );
        if (n <= 0) return false;
        sent += size_t(n);
    }
    return true;
}

std::string make_error_line(const std::string* id_json, const std::string& msg) {
    Reply::Impl r;
    r.has_error = true;
    r.error = msg;
    std::string out = r.serialize(id_json);
    out.push_back('\n');
    return out;
}

std::string handle_line(std::string_view line) {
    if (line.empty()) {
        return make_error_line(nullptr, "bad request: empty line");
    }

    JsonValue req;
    std::string parse_err;
    if (!json_parse(line, req, parse_err)) {
        return make_error_line(nullptr, "bad request: " + parse_err);
    }
    if (!req.is_object()) {
        return make_error_line(nullptr, "bad request: expected JSON object");
    }

    std::string id_str;
    const std::string* id_ptr = nullptr;
    if (const JsonValue* id_val = req.find("id")) {
        if (!id_val->is_scalar()) {
            return make_error_line(nullptr, "bad request: id must be a scalar");
        }
        id_str = json_stringify(*id_val);
        id_ptr = &id_str;
    }

    const JsonValue* cmd_val = req.find("cmd");
    if (!cmd_val || !cmd_val->is_string() || cmd_val->s.empty()) {
        return make_error_line(id_ptr, "bad request: missing string 'cmd'");
    }

    const uint64_t history_seq = command_received(cmd_val->s, line);   // PC harness: for the crash report
    CommandEntry entry{};
    if (!find_command(cmd_val->s, entry)) {
        command_finished(history_seq, false);
        return make_error_line(id_ptr, "unknown command: " + cmd_val->s);
    }

    Reply::Impl reply_impl;
    if (entry.where == kAnyThread) {
        Args::Impl a_impl{&req};
        Args args(&a_impl);
        Reply reply(&reply_impl);
        try {
            entry.fn(args, reply);
        } catch (const std::exception& e) {
            reply.fail(e.what());
        } catch (...) {
            reply.fail("internal error");
        }
    } else {
        Args::Impl a_impl{&req};
        Args args(&a_impl);
        Reply reply(&reply_impl);
        int64_t timeout_ms = 10000;
        if (opt_i64_arg(args, "timeout_ms", 10000, timeout_ms, reply)) {
            run_on_game_thread(entry.fn, req, reply_impl, timeout_ms);
        }
    }

    command_finished(history_seq, !reply_impl.has_error);
    std::string out = reply_impl.serialize(id_ptr);
    out.push_back('\n');
    return out;
}

void connection_thread(SOCKET sock) {
    try {
#ifdef _WIN32
        SetThreadDescription(GetCurrentThread(), L"gowc harness conn");
#else
        pthread_setname_np(pthread_self(), "gowc harness c");
#endif
        const int nodelay = 1;
        ::setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));

        std::string buf;
        buf.reserve(4096);
        bool discarding = false;
        char tmp[4096];

        while (true) {
            const int n = ::recv(sock, tmp, int(sizeof tmp), 0);
            if (n <= 0) break;

            size_t pos = 0;
            const size_t avail = size_t(n);
            while (pos < avail) {
                const void* nl_ptr = std::memchr(tmp + pos, '\n', avail - pos);
                if (!nl_ptr) {
                    const size_t chunk = avail - pos;
                    if (!discarding) {
                        if (buf.size() + chunk > kMaxLineBytes) {
                            buf.clear();
                            discarding = true;
                        } else {
                            buf.append(tmp + pos, chunk);
                        }
                    }
                    break;
                }

                const size_t seg_len = size_t(static_cast<const char*>(nl_ptr) - (tmp + pos));
                if (discarding) {
                    discarding = false;
                    buf.clear();
                    const std::string err = make_error_line(nullptr, "bad request: line exceeds 1 MiB");
                    if (!send_all(sock, err.data(), err.size())) goto done;
                } else if (buf.size() + seg_len > kMaxLineBytes) {
                    buf.clear();
                    const std::string err = make_error_line(nullptr, "bad request: line exceeds 1 MiB");
                    if (!send_all(sock, err.data(), err.size())) goto done;
                } else {
                    buf.append(tmp + pos, seg_len);
                    if (!buf.empty() && buf.back() == '\r') buf.pop_back();

                    const std::string reply = handle_line(buf);
                    buf.clear();
                    const bool sent = send_all(sock, reply.data(), reply.size());

                    int quit_code = 0;
                    if (consume_pending_quit(quit_code)) {
                        if (sent) ::shutdown(sock, SD_SEND);
                        ::closesocket(sock);
                        remove_discovery_file();
#ifdef _WIN32
                        ExitProcess(UINT(quit_code));
#else
                        std::_Exit(quit_code);
#endif
                    }
                    if (!sent) goto done;
                }
                pos += seg_len + 1;
            }
        }
    } catch (...) {
        // Never allow an exception to escape a detached worker thread.
    }

done:
    ::closesocket(sock);
}

void accept_thread(SOCKET listen_sock) {
    try {
#ifdef _WIN32
        SetThreadDescription(GetCurrentThread(), L"gowc harness");
#else
        pthread_setname_np(pthread_self(), "gowc harness");
#endif
        while (true) {
            SOCKET client = ::accept(listen_sock, nullptr, nullptr);
            if (client == INVALID_SOCKET) {
                const int err = WSAGetLastError();
                if (err == WSAEINTR) continue;
                if (err == WSAEMFILE || err == WSAENOBUFS) {
                    Sleep(50);
                    continue;
                }
                break;
            }
            try {
                std::thread(connection_thread, client).detach();
            } catch (...) {
                ::closesocket(client);
            }
        }
    } catch (...) {
        // Never allow an exception to escape the accept thread.
    }
    ::closesocket(listen_sock);
}

}  // namespace

bool server_bind(int port, int& bound_port) {
#ifdef _WIN32
    WSADATA wsa{};
    const int wsa_err = WSAStartup(MAKEWORD(2, 2), &wsa);
    if (wsa_err != 0) {
        gowc::log("[harness] WSAStartup failed (%d), staying disabled\n", wsa_err);
        return false;
    }
#endif

    SOCKET s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        gowc::log("[harness] socket() failed (%d), staying disabled\n", WSAGetLastError());
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }

    // SO_REUSEADDR lets a fast relaunch after `quit` rebind over TIME_WAIT sockets under Wine/Linux.
    const int reuse = 1;
    ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(uint16_t(port));

    if (::bind(s, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        gowc::log("[harness] bind 127.0.0.1:%d failed (%d), staying disabled\n", port, WSAGetLastError());
        ::closesocket(s);
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }

    if (::listen(s, SOMAXCONN) == SOCKET_ERROR) {
        gowc::log("[harness] listen 127.0.0.1:%d failed (%d), staying disabled\n", port, WSAGetLastError());
        ::closesocket(s);
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }

    sockaddr_in actual{};
#ifdef _WIN32
    int actual_len = sizeof(actual);
#else
    socklen_t actual_len = sizeof(actual);
#endif
    if (::getsockname(s, reinterpret_cast<sockaddr*>(&actual), &actual_len) == 0) {
        bound_port = int(ntohs(actual.sin_port));
    } else {
        bound_port = port;
    }

    g_listen_sock = s;
    return true;
}

void server_launch() {
    if (g_listen_sock == INVALID_SOCKET) return;
    SOCKET s = g_listen_sock;
    g_listen_sock = INVALID_SOCKET;
    std::thread(accept_thread, s).detach();
}

}  // namespace gowc::harness::detail
