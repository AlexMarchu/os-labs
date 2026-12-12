#ifndef PLATFORM_H
#define PLATFORM_H

#include <cstdint>
#include <cstddef>
#include <string>

namespace platform {

// Кроссплатформенный тип сокета
#if defined(_WIN32)
    using socket_t = unsigned long long; // SOCKET = unsigned __int64
    constexpr socket_t kInvalidSocket = static_cast<socket_t>(~0ull);
#else
    using socket_t = int;
    constexpr socket_t kInvalidSocket = -1;
#endif

// Инициализация (на Windows — WSAStartup, на Linux — пустышка)
bool socket_init();
void socket_cleanup();

// Создать TCP-сокет
socket_t socket_create_tcp();
void     socket_close(socket_t s);

// Сервер: bind + listen
bool socket_bind_and_listen(socket_t s, int port);
// Сервер: accept
socket_t socket_accept(socket_t s);

// Клиент: connect
bool socket_connect(socket_t s, const std::string& host, int port);

// Отправка/получение данных (возвращают число байт или -1)
int socket_send(socket_t s, const void* data, std::size_t len);
int socket_recv(socket_t s, void* data, std::size_t len);

// Получить текст последней ошибки (для отладки)
std::string socket_last_error();

} // namespace platform

#endif