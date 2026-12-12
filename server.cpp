#include "platform.h"
#include "protocol.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <iostream>

namespace {

// Отправить все данные (обрабатывает частичные send)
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

// Прочитать одну строку (до \n), без \r\n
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

void handle_client(platform::socket_t client) {
    std::string req;
    if (!recv_line(client, req)) {
        std::cerr << "failed to read request\n";
        return;
    }
    std::cout << "request: " << req << "\n";

    // Ожидаем "GET /path"
    if (req.rfind(marcha::kCmdGet, 0) != 0) {
        std::string err = std::string(marcha::kRespErr) + "400 Bad Request\n";
        send_all(client, err.data(), err.size());
        return;
    }

    std::string path = req.substr(std::strlen(marcha::kCmdGet));
    if (!path.empty() && path[0] == '/') {
        path = path.substr(1);   // "data/small.txt"
    }

    // Открываем файл
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        std::string err = std::string(marcha::kRespErr) + "404 Not Found\n";
        send_all(client, err.data(), err.size());
        std::cerr << "file not found: " << path << "\n";
        return;
    }

    // Размер файла
    file.seekg(0, std::ios::end);
    std::streamoff size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::cout << "sending file: " << path << " (" << size << " bytes)\n";

    // Заголовок OK <size>\n
    std::string header = std::string(marcha::kRespOk)
                       + std::to_string(static_cast<std::uint64_t>(size)) + "\n";
    if (!send_all(client, header.data(), header.size())) {
        std::cerr << "failed to send header\n";
        return;
    }

    // Передача тела
    char buf[marcha::kChunkSize];
    std::uint64_t total_sent = 0;
    std::uint64_t next_progress = marcha::kProgressStep;

    while (file) {
        file.read(buf, sizeof(buf));
        std::streamsize n = file.gcount();
        if (n <= 0) break;

        if (!send_all(client, buf, static_cast<std::size_t>(n))) {
            std::cerr << "send failed after " << total_sent << " bytes\n";
            return;
        }
        total_sent += static_cast<std::uint64_t>(n);

        if (total_sent >= next_progress) {
            std::cout << "  sent " << total_sent / (1024 * 1024) << " MB\n";
            next_progress += marcha::kProgressStep;
        }
    }

    std::cout << "done, total sent: " << total_sent << " bytes\n";
}

} // namespace

int main(int argc, char** argv) {
    int port = marcha::kDefaultPort;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--port" && i + 1 < argc) port = std::atoi(argv[++i]);
    }

    if (!platform::socket_init()) {
        std::cerr << "socket init failed\n";
        return 1;
    }

    platform::socket_t srv = platform::socket_create_tcp();
    if (srv == platform::kInvalidSocket) {
        std::cerr << "socket create failed: " << platform::socket_last_error() << "\n";
        return 1;
    }

    if (!platform::socket_bind_and_listen(srv, port)) {
        std::cerr << "bind/listen failed: " << platform::socket_last_error() << "\n";
        platform::socket_close(srv);
        return 1;
    }

    std::cout << "server listening on port " << port << "\n";

    while (true) {
        platform::socket_t client = platform::socket_accept(srv);
        if (client == platform::kInvalidSocket) {
            std::cerr << "accept failed: " << platform::socket_last_error() << "\n";
            continue;
        }
        std::cout << "client connected\n";
        handle_client(client);
        platform::socket_close(client);
        std::cout << "client disconnected\n";
    }

    platform::socket_cleanup();
    return 0;
}