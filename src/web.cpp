// SPDX-License-Identifier: GPL-3.0-or-later
#include "web.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <thread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

namespace music::web {
namespace {
std::string decoded(const std::string &s) {
    std::string o; for (size_t i = 0; i < s.size(); ++i) { if (s[i] == '+') o += ' '; else if (s[i] == '%' && i + 2 < s.size() && std::isxdigit(uint8_t(s[i + 1])) && std::isxdigit(uint8_t(s[i + 2]))) { o += char(std::strtol(s.substr(i + 1, 2).c_str(), nullptr, 16)); i += 2; } else o += s[i]; } return o;
}
std::string header(const std::string &head, const char *name) {
    const size_t n = std::strlen(name); for (size_t p = head.find("\r\n"); p != std::string::npos; p = head.find("\r\n", p + 2)) if (strncasecmp(head.c_str() + p + 2, name, n) == 0 && head[p + 2 + n] == ':') { size_t f = p + 3 + n; while (f < head.size() && head[f] == ' ') ++f; return head.substr(f, head.find("\r\n", f) - f); } return {};
}
void one(int c, bool here, const std::function<Answer(const Ask &)> &answer) {
    const timeval wait = { 15, 0 }; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait)); setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof(wait)); std::string in; char b[8192];
    for (bool open = true; open;) {                    // several questions may come over one connection
        size_t end; while ((end = in.find("\r\n\r\n")) == std::string::npos) { const ssize_t n = recv(c, b, sizeof(b), 0); if (n <= 0 || in.size() > 32768) return; in.append(b, size_t(n)); }
        const std::string head = in.substr(0, end + 2); in.erase(0, end + 4); Ask q; q.here = here; const size_t a = head.find(' '), z = head.find(' ', a + 1); if (a == std::string::npos || z == std::string::npos) return;
        const std::string method = head.substr(0, a); q.path = head.substr(a + 1, z - a - 1); if (const size_t m = q.path.find('?'); m != std::string::npos) { q.query = q.path.substr(m + 1); q.path.erase(m); }
        q.post = method == "POST"; q.cookies = header(head, "cookie"); q.asked = !header(head, "x-music").empty(); const long length = std::atol(header(head, "content-length").c_str()); if (length < 0 || length > 65536) return;
        while (in.size() < size_t(length)) { const ssize_t n = recv(c, b, sizeof(b), 0); if (n <= 0) return; in.append(b, size_t(n)); }
        q.body = in.substr(0, size_t(length)); in.erase(0, size_t(length));
        // a page elsewhere whose name suddenly leads here is not this console's own page
        if (here) { std::string host = header(head, "host"); host = host.substr(0, host.find(':')); if (host != "127.0.0.1" && host != "localhost") q.here = false; }
        Answer r; if (method != "GET" && method != "POST") r.code = 405; else r = answer(q);
        open = strcasecmp(header(head, "connection").c_str(), "close") != 0;
        std::string out = "HTTP/1.1 " + std::to_string(r.code) + (r.code < 400 ? " OK" : " No") + "\r\nContent-Type: " + r.kind + "\r\nContent-Length: " + std::to_string(r.body.size()) + "\r\nCache-Control: " + (r.keep ? "public, max-age=86400" : "no-store") + "\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nReferrer-Policy: no-referrer\r\nConnection: " + (open ? "keep-alive" : "close") + "\r\n";
        if (!r.cookie.empty()) out += "Set-Cookie: " + r.cookie + "; Path=/; Max-Age=31536000; HttpOnly; SameSite=Strict\r\n";
        out += "\r\n" + r.body; for (size_t sent = 0; sent < out.size();) { const ssize_t n = send(c, out.data() + sent, out.size() - sent, MSG_NOSIGNAL); if (n <= 0) return; sent += size_t(n); }
    }
}
}  // namespace

std::string Ask::arg(const char *name) const {
    const std::string k = std::string(name) + "="; for (size_t p = 0; p < query.size();) { const size_t e = std::min(query.find('&', p), query.size()); if (query.compare(p, k.size(), k) == 0) return decoded(query.substr(p + k.size(), e - p - k.size())); p = e + 1; } return {};
}
double Ask::num(const char *name, double other) const { const std::string s = arg(name); if (s.empty()) return other; const double v = std::strtod(s.c_str(), nullptr); return v == v && v > -1e12 && v < 1e12 ? v : other; }

int open(int port) {
    const int s = socket(AF_INET, SOCK_STREAM, 0); if (s < 0) return -1;
    const int on = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(uint16_t(port)); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, reinterpret_cast<sockaddr *>(&a), sizeof(a)) != 0 || listen(s, 32) != 0) { ::close(s); return -1; }
    return s;
}
void serve(int s, const std::function<Answer(const Ask &)> &answer) {
    static std::atomic<int> busy{ 0 };
    for (int failed = 0; failed < 50;) {
        sockaddr_in from{}; socklen_t n = sizeof(from); const int c = accept(s, reinterpret_cast<sockaddr *>(&from), &n); if (c < 0) { ++failed; usleep(100000); continue; }
        failed = 0; if (busy >= 40) { ::close(c); continue; }
        ++busy; const bool here = (ntohl(from.sin_addr.s_addr) >> 24) == 127; std::thread([c, here, &answer] { one(c, here, answer); ::close(c); --busy; }).detach();
    }
}
}
