#ifndef CHANNEL_H
#define CHANNEL_H

#include <string>
#include <cstdint>

namespace channel {

// Открыть канал для чтения (logger) или для записи (simulator).
bool open_reader(const std::string& name);
bool open_writer(const std::string& name);

// Прочитать одну строку (без '\n'). Блокируется до появления данных.
// Возвращает false, если канал закрыт или ошибка.
bool read_line(std::string& out);

// Записать строку (добавляет '\n').
bool write_line(const std::string& line);

// Закрыть.
void close();

// Утилита: имя канала по умолчанию.
inline const char* default_name() { return "temp_sim"; }

// Монотонное время в миллисекундах (для таймеров).
std::uint64_t now_ms();

} // namespace channel

#endif