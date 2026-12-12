#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <cstdint>

namespace marcha {

// Порт по умолчанию
constexpr int kDefaultPort = 8080;

// Размер куска для передачи файла (64 КБ)
constexpr std::size_t kChunkSize = 64 * 1024;

// Прогресс: печатать каждые N байт
constexpr std::uint64_t kProgressStep = 10 * 1024 * 1024; // 10 МБ

// Префиксы протокола
constexpr const char* kCmdGet  = "GET ";
constexpr const char* kRespOk  = "OK ";
constexpr const char* kRespErr = "ERR ";

} // namespace marcha

#endif