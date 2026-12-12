#include "platform.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <cstring>

namespace platform {

bool socket_init()    { return true; }
void socket_cleanup() {}

socket_t socket_create_tcp() {
    int s = ::socket(AF_INET, SOCK_STREAM, 0);
    return s < 0 ? kInvalidSocket : s;
}

void socket_close(socket_t s) {
    if (s != kInvalidSocket) ::close(s);
}

bool socket_bind_and_listen(socket_t s, int port) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) return false;
    if (::listen(s, SOMAXCONN) < 0) return false;
    return true;
}

socket_t socket_accept(socket_t s) {
    int c = ::accept(s, nullptr, nullptr);
    return c < 0 ? kInvalidSocket : c;
}

bool socket_connect(socket_t s, const std::string& host, int port) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* res = nullptr;
        if (::getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || !res) return false;
        addr.sin_addr = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr;
        ::freeaddrinfo(res);
    }
    return ::connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0;
}

int socket_send(socket_t s, const void* data, std::size_t len) {
    ssize_t rc = ::send(s, data, len, 0);
    return rc < 0 ? -1 : static_cast<int>(rc);
}

int socket_recv(socket_t s, void* data, std::size_t len) {
    ssize_t rc = ::recv(s, data, len, 0);
    return rc < 0 ? -1 : static_cast<int>(rc);
}

std::string socket_last_error() {
    return std::string(std::strerror(errno));
}

} // namespace platform