#ifndef CHANNEL_H
#define CHANNEL_H

#include <string>
#include <cstdint>

namespace channel {

bool open_reader(const std::string& name);
bool open_writer(const std::string& name);

bool read_line(std::string& out);

bool write_line(const std::string& line);

void close();

inline const char* default_name() { return "temp_sim"; }

std::uint64_t now_ms();

} // namespace channel

#endif