#include "platform.h"
#include "protocol.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <iostream>

namespace {

// Парсит "marcha://host:port/path" → host, port, path
bool parse_url(const std::string& url, std::string& host, int& port, std::string& path) {
    const std::string scheme = "marcha://";
    if (url.rfind(scheme, 0) != 0) return false;

    std::string rest = url.substr(scheme.size());
    auto slash = rest.find('/');
    if (slash == std::string::npos) return false;

    std::string host_port = rest.substr(0, slash);
    path = rest.substr(slash); // "/data/file.blob"

    auto colon = host_port.find(':');
    if (colon == std::string::npos) {
        host = host_port;
        port = marcha::kDefaultPort;
    } else {
        host = host_port.substr(0, colon);
        port = std::atoi(host_port.c_str() + colon + 1);
    }
    return true;
}

bool send_all(platform::socket_t s, const void* data, std::size_t len) {
    const char* p = static_cast<const char*>(data);
    std::size_t total = 0;
    while (total < len) {
        int n = platform::socket_send(s, p + total, len - total);
        if (n <= 0) return false;
        total += static_cast<std::size_t>(n);
    }
    return true;
}

bool recv_line(platform::socket_t s, std::string& out) {
    out.clear();
    char c;
    while (true) {
        int n = platform::socket_recv(s, &c, 1);
        if (n <= 0) return false;
        if (c == '\n') return true;
        if (c != '\r') out.push_back(c);
    }
}

// Прочитать ровно N байт (для тела файла)
bool recv_exact(platform::socket_t s, char* buf, std::size_t n) {
    std::size_t total = 0;
    while (total < n) {
        int r = platform::socket_recv(s, buf + total, n - total);
        if (r <= 0) return false;
        total += static_cast<std::size_t>(r);
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: " << argv[0] << " marcha://host:port/path\n";
        return 1;
    }

    std::string url = argv[1];
    std::string host, path;
    int port = 0;
    if (!parse_url(url, host, port, path)) {
        std::cerr << "invalid URL: " << url << "\n";
        return 1;
    }
    std::cout << "host=" << host << " port=" << port << " path=" << path << "\n";

    if (!platform::socket_init()) return 1;

    platform::socket_t s = platform::socket_create_tcp();
    if (s == platform::kInvalidSocket) {
        std::cerr << "socket create failed\n";
        return 1;
    }

    if (!platform::socket_connect(s, host, port)) {
        std::cerr << "connect failed: " << platform::socket_last_error() << "\n";
        platform::socket_close(s);
        return 1;
    }
    std::cout << "connected\n";

    // Шлём "GET /path\n"
    std::string req = std::string(marcha::kCmdGet) + path + "\n";
    if (!send_all(s, req.data(), req.size())) {
        std::cerr << "send failed\n";
        return 1;
    }

    // Читаем заголовок
    std::string resp;
    if (!recv_line(s, resp)) {
        std::cerr << "no response\n";
        return 1;
    }
    std::cout << "response: " << resp << "\n";

    if (resp.rfind(marcha::kRespErr, 0) == 0) {
        std::cerr << "server error: " << resp << "\n";
        return 1;
    }
    if (resp.rfind(marcha::kRespOk, 0) != 0) {
        std::cerr << "unknown response: " << resp << "\n";
        return 1;
    }

    // Парсим размер
    std::uint64_t size = std::stoull(resp.substr(std::strlen(marcha::kRespOk)));
    std::cout << "file size: " << size << " bytes\n";

    // Имя файла для сохранения — basename из path
    std::string out_name = path.substr(path.find_last_of('/') + 1);
    if (out_name.empty()) out_name = "downloaded_file";

    std::ofstream out(out_name, std::ios::binary);
    if (!out.is_open()) {
        std::cerr << "cannot open " << out_name << "\n";
        return 1;
    }

    // Читаем тело
    char buf[marcha::kChunkSize];
    std::uint64_t total = 0;
    std::uint64_t next_progress = marcha::kProgressStep;

    while (total < size) {
        std::uint64_t remaining = size - total;
        std::size_t to_read = static_cast<std::size_t>(
            remaining < sizeof(buf) ? remaining : sizeof(buf));

        if (!recv_exact(s, buf, to_read)) {
            std::cerr << "recv failed at " << total << " bytes\n";
            return 1;
        }
        out.write(buf, static_cast<std::streamsize>(to_read));
        total += to_read;

        if (total >= next_progress) {
            std::cout << "  received " << total / (1024 * 1024) << " MB\n";
            next_progress += marcha::kProgressStep;
        }
    }

    std::cout << "done: " << total << " bytes saved to " << out_name << "\n";

    out.close();
    platform::socket_close(s);
    platform::socket_cleanup();
    return 0;
}