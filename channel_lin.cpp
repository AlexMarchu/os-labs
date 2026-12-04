#include "channel.h"
#include <ctime>

namespace channel {
bool open_reader(const std::string&)  { return false; }
bool open_writer(const std::string&)  { return false; }
bool read_line(std::string&)          { return false; }
bool write_line(const std::string&)   { return false; }
void close()                          {}
std::uint64_t now_ms() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<std::uint64_t>(ts.tv_sec) * 1000ull
         + static_cast<std::uint64_t>(ts.tv_nsec) / 1000000ull;
}
} // namespace channel