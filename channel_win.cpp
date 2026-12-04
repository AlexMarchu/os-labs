#include "channel.h"
#include <windows.h>
#include <string>
#include <cstdio>

namespace channel {

namespace {

HANDLE g_pipe = INVALID_HANDLE_VALUE;
bool   g_is_server = false;

} // namespace

// ---------------------------------------------------------------------------
// now_ms
// ---------------------------------------------------------------------------

std::uint64_t now_ms() {
    return static_cast<std::uint64_t>(GetTickCount64());
}

// ---------------------------------------------------------------------------
// open_reader — клиент, подключается к существующему pipe
// ---------------------------------------------------------------------------

bool open_reader(const std::string& name) {
    if (g_pipe != INVALID_HANDLE_VALUE) return true;

    std::string full_name = "\\\\.\\pipe\\" + name;

    // Ждём появления pipe до 5 секунд (сервер может ещё не стартовать).
    if (!WaitNamedPipeA(full_name.c_str(), 5000)) {
        std::fprintf(stderr, "WaitNamedPipe failed: %lu\n", GetLastError());
        return false;
    }

    HANDLE h = CreateFileA(
        full_name.c_str(),
        GENERIC_READ,
        0,
        nullptr,
        OPEN_EXISTING,
        0,
        nullptr);

    if (h == INVALID_HANDLE_VALUE) {
        std::fprintf(stderr, "CreateFile(pipe) failed: %lu\n", GetLastError());
        return false;
    }

    g_pipe      = h;
    g_is_server = false;
    return true;
}

// ---------------------------------------------------------------------------
// open_writer — сервер, создаёт pipe и ждёт подключения клиента
// ---------------------------------------------------------------------------

bool open_writer(const std::string& name) {
    if (g_pipe != INVALID_HANDLE_VALUE) return true;

    std::string full_name = "\\\\.\\pipe\\" + name;

    HANDLE h = CreateNamedPipeA(
        full_name.c_str(),
        PIPE_ACCESS_OUTBOUND,
        PIPE_TYPE_BYTE | PIPE_WAIT,
        1,
        4096, 4096,
        0,
        nullptr);

    if (h == INVALID_HANDLE_VALUE) {
        std::fprintf(stderr, "CreateNamedPipe failed: %lu\n", GetLastError());
        return false;
    }

    BOOL ok = ConnectNamedPipe(h, nullptr);
    DWORD err = GetLastError();
    if (!ok && err != ERROR_PIPE_CONNECTED) {
        std::fprintf(stderr, "ConnectNamedPipe failed: %lu\n", err);
        CloseHandle(h);
        return false;
    }

    g_pipe      = h;
    g_is_server = true;
    return true;
}

// ---------------------------------------------------------------------------
// read_line — читает байт за байтом до '\n'
// ---------------------------------------------------------------------------

bool read_line(std::string& out) {
    if (g_pipe == INVALID_HANDLE_VALUE) return false;

    out.clear();
    char buf[1];
    DWORD bytes_read = 0;

    while (true) {
        BOOL ok = ReadFile(g_pipe, buf, 1, &bytes_read, nullptr);
        if (!ok || bytes_read == 0) {
            return false;
        }
        if (buf[0] == '\n') {
            return true;
        }
        if (buf[0] != '\r') {
            out.push_back(buf[0]);
        }
    }
}

// ---------------------------------------------------------------------------
// write_line
// ---------------------------------------------------------------------------

bool write_line(const std::string& line) {
    if (g_pipe == INVALID_HANDLE_VALUE) return false;

    std::string data = line + "\n";
    DWORD written = 0;
    BOOL ok = WriteFile(g_pipe, data.data(),
                        static_cast<DWORD>(data.size()),
                        &written, nullptr);
    return ok && written == data.size();
}

// ---------------------------------------------------------------------------
// close
// ---------------------------------------------------------------------------

void close() {
    if (g_pipe != INVALID_HANDLE_VALUE) {
        if (g_is_server) {
            FlushFileBuffers(g_pipe);
            DisconnectNamedPipe(g_pipe);
        }
        CloseHandle(g_pipe);
        g_pipe = INVALID_HANDLE_VALUE;
    }
    g_is_server = false;
}

} // namespace channel