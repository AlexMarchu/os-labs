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

// ---------------------------------------------------------------------------
// now_ms
// ---------------------------------------------------------------------------

std::uint64_t now_ms() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<std::uint64_t>(ts.tv_sec) * 1000ull
         + static_cast<std::uint64_t>(ts.tv_nsec) / 1000000ull;
}

// ---------------------------------------------------------------------------
// open_reader — открываем FIFO на чтение (logger)
// ---------------------------------------------------------------------------

bool open_reader(const std::string& name) {
    if (g_fd >= 0) return true;

    g_path = fifo_path(name);

    // Создаём FIFO, если ещё нет.
    if (::mkfifo(g_path.c_str(), 0666) != 0 && errno != EEXIST) {
        std::fprintf(stderr, "mkfifo(%s) failed: %s\n",
                     g_path.c_str(), std::strerror(errno));
        return false;
    }

    // O_RDONLY блокируется, пока не подключится писатель.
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

// ---------------------------------------------------------------------------
// open_writer — открываем FIFO на запись (simulator)
// ---------------------------------------------------------------------------

bool open_writer(const std::string& name) {
    if (g_fd >= 0) return true;

    g_path = fifo_path(name);

    if (::mkfifo(g_path.c_str(), 0666) != 0 && errno != EEXIST) {
        std::fprintf(stderr, "mkfifo(%s) failed: %s\n",
                     g_path.c_str(), std::strerror(errno));
        return false;
    }

    // O_WRONLY блокируется, пока не подключится читатель.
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

// ---------------------------------------------------------------------------
// read_line — читает байт за байтом до '\n'
// ---------------------------------------------------------------------------

bool read_line(std::string& out) {
    if (g_fd < 0) return false;

    out.clear();
    char c;

    while (true) {
        ssize_t n = ::read(g_fd, &c, 1);
        if (n == 0) {
            // конец файла (writer закрыл pipe)
            return false;
        }
        if (n < 0) {
            if (errno == EINTR) continue;   // прервано сигналом
            return false;
        }
        if (c == '\n') return true;
        if (c != '\r') out.push_back(c);
    }
}

// ---------------------------------------------------------------------------
// write_line
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// close
// ---------------------------------------------------------------------------

void close() {
    if (g_fd >= 0) {
        ::close(g_fd);
        g_fd = -1;
    }
    // FIFO-файл не удаляем: он должен переживать перезапуски
    // (симулятор и логгер могут работать в разное время).
    g_is_writer = false;
}

} // namespace channel