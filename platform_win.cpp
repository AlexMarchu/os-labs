#include "platform.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <cstring>
#include <cstdio>

#pragma comment(lib, "ws2_32.lib") // на случай MSVC; для MinGW нужен CMake

namespace platform {

namespace {
bool g_wsa_initialized = false;
}

bool socket_init() {
    if (g_wsa_initialized) return true;

    WSADATA wsa_data;
    int rc = WSAStartup(MAKEWORD(2, 2), &wsa_data);
    if (rc != 0) {
        std::fprintf(stderr, "WSAStartup failed: %d\n", rc);
        return false;
    }
    g_wsa_initialized = true;
    return true;
}

void socket_cleanup() {
    if (g_wsa_initialized) {
        WSACleanup();
        g_wsa_initialized = false;
    }
}

socket_t socket_create_tcp() {
    SOCKET s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return kInvalidSocket;
    return static_cast<socket_t>(s);
}

void socket_close(socket_t s) {
    if (s != kInvalidSocket) {
        ::closesocket(static_cast<SOCKET>(s));
    }
}

bool socket_bind_and_listen(socket_t s, int port) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<u_short>(port));

    if (::bind(static_cast<SOCKET>(s),
               reinterpret_cast<sockaddr*>(&addr),
               sizeof(addr)) == SOCKET_ERROR) {
        return false;
    }
    if (::listen(static_cast<SOCKET>(s), SOMAXCONN) == SOCKET_ERROR) {
        return false;
    }
    return true;
}

socket_t socket_accept(socket_t s) {
    SOCKET client = ::accept(static_cast<SOCKET>(s), nullptr, nullptr);
    if (client == INVALID_SOCKET) return kInvalidSocket;
    return static_cast<socket_t>(client);
}

bool socket_connect(socket_t s, const std::string& host, int port) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(port));

    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        // Попробуем resolve через getaddrinfo (для "localhost")
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* res = nullptr;
        if (::getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || !res) {
            return false;
        }
        addr.sin_addr = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr;
        ::freeaddrinfo(res);
    }

    return ::connect(static_cast<SOCKET>(s),
                     reinterpret_cast<sockaddr*>(&addr),
                     sizeof(addr)) != SOCKET_ERROR;
}

int socket_send(socket_t s, const void* data, std::size_t len) {
    int rc = ::send(static_cast<SOCKET>(s),
                    static_cast<const char*>(data),
                    static_cast<int>(len), 0);
    return rc == SOCKET_ERROR ? -1 : rc;
}

int socket_recv(socket_t s, void* data, std::size_t len) {
    int rc = ::recv(static_cast<SOCKET>(s),
                    static_cast<char*>(data),
                    static_cast<int>(len), 0);
    return rc == SOCKET_ERROR ? -1 : rc;
}

std::string socket_last_error() {
    int code = WSAGetLastError();
    char buf[256];
    std::snprintf(buf, sizeof(buf), "WSAError %d", code);
    return std::string(buf);
}

} // namespace platform