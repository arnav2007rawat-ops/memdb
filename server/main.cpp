#include "cache_manager.hpp"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <netinet/in.h>
#include <optional>
#include <sstream>
#include <string>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

namespace {

struct Statistics {
    std::size_t without_requests = 0;
    std::chrono::nanoseconds without_time{};
};

struct Response {
    int status;
    std::string body;
    std::string content_type = "text/plain; charset=utf-8";
};

std::optional<std::string> read_file(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return std::nullopt;
    }

    std::ostringstream contents;
    contents << input.rdbuf();
    if (!input.good() && !input.eof()) {
        return std::nullopt;
    }
    return contents.str();
}

std::string status_text(int status) {
    switch (status) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    default: return "Internal Server Error";
    }
}

Response make_response(int status, std::string body,
                       std::string content_type = "text/plain; charset=utf-8") {
    return {status, std::move(body), std::move(content_type)};
}

Response handle_without_request(const std::string& file_path, Statistics& stats) {
    const auto started = std::chrono::steady_clock::now();
    ++stats.without_requests;
    const auto contents = read_file(file_path);
    stats.without_time += std::chrono::steady_clock::now() - started;
    return contents
        ? make_response(200, *contents)
        : make_response(404, "File not found\n");
}

bool send_all(int client, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const ssize_t count = send(client, data.data() + sent, data.size() - sent, 0);
        if (count <= 0) {
            return false;
        }
        sent += static_cast<std::size_t>(count);
    }
    return true;
}

Response handle_request(const std::string& request, const std::string& file_path,
                        std::chrono::milliseconds ttl, CacheManager& cache,
                        Statistics& stats) {
    std::istringstream first_line(request);
    std::string method;
    std::string target;
    std::string version;
    if (!(first_line >> method >> target >> version)) {
        return make_response(400, "Malformed HTTP request\n");
    }
    if (method != "GET") {
        return make_response(405, "Only GET is supported\n");
    }

    const auto query_start = target.find('?');
    const std::string path = target.substr(0, query_start);
    if (path == "/dashboard") {
        const auto dashboard = read_file("server/dashboard.html");
        return dashboard
            ? make_response(200, *dashboard, "text/html; charset=utf-8")
            : make_response(404, "Dashboard file not found\n");
    }

    if (path == "/stats" || path == "/api/stats") {
        const auto& cache_stats = cache.timing_stats();
        const std::size_t total = cache_stats.get_hits + cache_stats.get_misses;
        const double hit_rate = total == 0
            ? 0.0
            : static_cast<double>(cache_stats.get_hits) * 100.0 / total;
        const double miss_rate = total == 0
            ? 0.0
            : static_cast<double>(cache_stats.get_misses) * 100.0 / total;
        const double cache_time_ms =
            std::chrono::duration<double, std::milli>(cache_stats.get_time).count();
        const double average_with_ms = cache_stats.get_requests == 0
            ? 0.0
            : cache_time_ms / cache_stats.get_requests;
        const double average_without_ms = stats.without_requests == 0
            ? 0.0
            : std::chrono::duration<double, std::milli>(stats.without_time).count()
                / stats.without_requests;

        std::ostringstream body;
        body << std::fixed << std::setprecision(2)
             << "{\n"
             << "  \"with_requests\": " << cache_stats.get_requests << ",\n"
             << "  \"without_requests\": " << stats.without_requests << ",\n"
             << "  \"cache_hits\": " << cache_stats.get_hits << ",\n"
             << "  \"cache_misses\": " << cache_stats.get_misses << ",\n"
             << "  \"hit_rate_percent\": " << hit_rate << ",\n"
             << "  \"miss_rate_percent\": " << miss_rate << ",\n"
             << "  \"total_with_ms\": "
             << cache_time_ms
             << ",\n"
             << "  \"total_without_ms\": "
             << std::chrono::duration<double, std::milli>(stats.without_time).count()
             << ",\n"
             << "  \"average_with_ms\": " << average_with_ms << ",\n"
             << "  \"average_without_ms\": " << average_without_ms << ",\n"
             << "  \"cached_entries\": " << cache.size() << ",\n"
             << "  \"current_memory_usage_bytes\": "
             << cache.current_memory_usage() << ",\n"
             << "  \"peak_memory_usage_bytes\": "
             << cache.peak_memory_usage() << ",\n"
             << "  \"capacity_evictions\": "
             << cache_stats.capacity_evictions << ",\n"
             << "  \"lru_evictions\": " << cache_stats.lru_evictions << ",\n"
             << "  \"fifo_evictions\": " << cache_stats.fifo_evictions << ",\n"
             << "  \"ttl_expirations\": " << cache_stats.ttl_expirations << "\n"
             << "}\n";
        return make_response(200, body.str(), "application/json; charset=utf-8");
    }

    if (path != "/with" && path != "/without") {
        return make_response(404, "Route not found\n");
    }

    if (path == "/without") {
        return handle_without_request(file_path, stats);
    }

    const auto cached = cache.get(file_path);
    if (cached) {
        // Re-setting the value creates a new expiration record, renewing its TTL.
        cache.set(file_path, *cached, ttl);
        return make_response(200, *cached);
    }

    const auto contents = read_file(file_path);
    if (!contents) {
        return make_response(404, "File not found\n");
    }
    if (!cache.set(file_path, *contents, ttl)) {
        return make_response(500, "Unable to populate cache\n");
    }
    return make_response(200, *contents);
}

void serve_client(int client, const std::string& file_path,
                  std::chrono::milliseconds ttl, CacheManager& cache,
                  Statistics& stats) {
    char buffer[8192];
    const ssize_t received = recv(client, buffer, sizeof(buffer) - 1, 0);
    if (received <= 0) {
        close(client);
        return;
    }
    buffer[received] = '\0';

    const Response response = handle_request(
        std::string(buffer, static_cast<std::size_t>(received)), file_path, ttl,
        cache, stats);
    std::ostringstream headers;
    headers << "HTTP/1.1 " << response.status << ' ' << status_text(response.status)
            << "\r\nContent-Type: " << response.content_type
            << "\r\nContent-Length: " << response.body.size()
            << "\r\nConnection: close\r\n\r\n";
    send_all(client, headers.str());
    send_all(client, response.body);
    close(client);
}

bool parse_positive(const char* text, int& value) {
    char* end = nullptr;
    const long parsed = std::strtol(text, &end, 10);
    if (*text == '\0' || *end != '\0' || parsed <= 0 || parsed > 65535) {
        return false;
    }
    value = static_cast<int>(parsed);
    return true;
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 4) {
        std::cerr << "Usage: memdb_app <file> [port] [ttl_ms]\n";
        return 1;
    }

    int port = 8080;
    int ttl_ms = 10000;
    if (argc >= 3 && !parse_positive(argv[2], port)) {
        std::cerr << "Port must be an integer from 1 to 65535.\n";
        return 1;
    }
    if (argc == 4 && !parse_positive(argv[3], ttl_ms)) {
        std::cerr << "TTL must be a positive number of milliseconds.\n";
        return 1;
    }

    const int server = socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0) {
        std::cerr << "Unable to create socket: " << std::strerror(errno) << '\n';
        return 1;
    }
    std::signal(SIGPIPE, SIG_IGN);

    int reuse = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(static_cast<uint16_t>(port));
    if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0 ||
        listen(server, 16) < 0) {
        std::cerr << "Unable to listen on port " << port << ": "
                  << std::strerror(errno) << '\n';
        close(server);
        return 1;
    }

    CacheManager cache(1);
    Statistics stats;
    const auto ttl = std::chrono::milliseconds(ttl_ms);
    std::cout << "MemDB HTTP server listening on port " << port
              << ", serving " << argv[1] << " (TTL " << ttl_ms << " ms)\n";

    while (true) {
        const int client = accept(server, nullptr, nullptr);
        if (client < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::cerr << "Accept failed: " << std::strerror(errno) << '\n';
            break;
        }
        serve_client(client, argv[1], ttl, cache, stats);
    }

    close(server);
    return 0;
}
