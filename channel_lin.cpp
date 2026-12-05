#include "channel.h"
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/select.h>
#include <cstdio>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <string>

namespace channel {

namespace {

int  g_fd      = -1;
bool g_is_writer = false;
std::string g_path;

std::string fifo_path(const std::string& name) {
    return "/tmp/" + name;
}

} // namespace

std::uint64_t now_ms() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<std::uint64_t>(ts.tv_sec) * 1000ull
         + static_cast<std::uint64_t>(ts.tv_nsec) / 1000000ull;
}

// logger
bool open_reader(const std::string& name) {
    if (g_fd >= 0) return true;

    g_path = fifo_path(name);

    if (::mkfifo(g_path.c_str(), 0666) != 0 && errno != EEXIST) {
        std::fprintf(stderr, "mkfifo(%s) failed: %s\n",
                     g_path.c_str(), std::strerror(errno));
        return false;
    }

    int fd = ::open(g_path.c_str(), O_RDONLY);
    if (fd < 0) {
        std::fprintf(stderr, "open(%s) failed: %s\n",
                     g_path.c_str(), std::strerror(errno));
        return false;
    }

    g_fd = fd;
    g_is_writer = false;
    return true;
}

// simulator
bool open_writer(const std::string& name) {
    if (g_fd >= 0) return true;

    g_path = fifo_path(name);

    if (::mkfifo(g_path.c_str(), 0666) != 0 && errno != EEXIST) {
        std::fprintf(stderr, "mkfifo(%s) failed: %s\n",
                     g_path.c_str(), std::strerror(errno));
        return false;
    }

    int fd = ::open(g_path.c_str(), O_WRONLY);
    if (fd < 0) {
        std::fprintf(stderr, "open(%s) failed: %s\n",
                     g_path.c_str(), std::strerror(errno));
        return false;
    }

    g_fd = fd;
    g_is_writer = true;
    return true;
}

bool read_line(std::string& out) {
    if (g_fd < 0) return false;

    out.clear();
    char c;

    while (true) {
        ssize_t n = ::read(g_fd, &c, 1);
        if (n == 0) {
            // EOF - writer dead
            return false;
        }
        if (n < 0) {
            if (errno == EINTR) continue;   // killed by sig
            return false;
        }
        if (c == '\n') return true;
        if (c != '\r') out.push_back(c);
    }
}

bool write_line(const std::string& line) {
    if (g_fd < 0) return false;

    std::string data = line + "\n";
    size_t total = 0;
    while (total < data.size()) {
        ssize_t n = ::write(g_fd, data.data() + total, data.size() - total);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        total += static_cast<size_t>(n);
    }
    return true;
}

void close() {
    if (g_fd >= 0) {
        ::close(g_fd);
        g_fd = -1;
    }
    g_is_writer = false;
}

} // namespace channel