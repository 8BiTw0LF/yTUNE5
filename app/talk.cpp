// SPDX-License-Identifier: GPL-3.0-or-later
#include "talk.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include "sys.h"

namespace talk {
char *fetch(const char *path, const char *body, int &code, size_t &size) {
    code = 0; size = 0; const int s = socket(AF_INET, SOCK_STREAM, 0); if (s < 0) return nullptr;
    const timeval wait = { 45, 0 }; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait)); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof(wait));
    sockaddr_in a; memset(&a, 0, sizeof(a)); a.sin_family = AF_INET; a.sin_port = __builtin_bswap16(8960); a.sin_addr.s_addr = __builtin_bswap32(0x7f000001);
    char head[2400]; const size_t n = body ? strlen(body) : 0; int h = snprintf(head, sizeof(head), "%s %s HTTP/1.1\r\nHost: 127.0.0.1\r\nX-Music: 1\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n", body ? "POST" : "GET", path, n);
    char *in = nullptr; size_t have = 0, room = 0; bool ok = h > 0 && size_t(h) < sizeof(head) && connect(s, reinterpret_cast<sockaddr *>(&a), sizeof(a)) == 0 && send(s, head, size_t(h), 0) == h;
    for (size_t sent = 0; ok && sent < n;) { const ssize_t k = send(s, body + sent, n - sent, 0); if (k <= 0) ok = false; else sent += size_t(k); }
    while (ok) {
        if (room - have < 32768) { room = room ? room * 2 : 131072; char *more = room > 64u << 20 ? nullptr : static_cast<char *>(sys::resize(in, room)); if (!more) { ok = false; break; } in = more; }
        const ssize_t k = recv(s, in + have, room - have - 1, 0); if (k < 0) ok = false; if (k <= 0) break; have += size_t(k);
    }
    close(s); if (in) in[have] = 0; const char *b = ok && in ? strstr(in, "\r\n\r\n") : nullptr; if (!b || strncmp(in, "HTTP/1.1 ", 9) != 0) { sys::give(in); return nullptr; }
    const char *l = strstr(in, "Content-Length: "); b += 4; const size_t got = have - size_t(b - in), length = l && l < b ? size_t(strtoul(l + 16, nullptr, 10)) : got; if (got < length) { sys::give(in); return nullptr; }
    code = atoi(in + 9); size = length; memmove(in, b, length); in[length] = 0; return in;
}

namespace {
struct Reader {
    char *p; Node *nodes; size_t used, room; int depth = 0;
    void space() { while (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') ++p; }
    static void put(char *&o, unsigned c) { if (c < 0x80) *o++ = char(c); else if (c < 0x800) { *o++ = char(0xc0 | c >> 6); *o++ = char(0x80 | (c & 63)); } else if (c < 0x10000) { *o++ = char(0xe0 | c >> 12); *o++ = char(0x80 | (c >> 6 & 63)); *o++ = char(0x80 | (c & 63)); } else { *o++ = char(0xf0 | c >> 18); *o++ = char(0x80 | (c >> 12 & 63)); *o++ = char(0x80 | (c >> 6 & 63)); *o++ = char(0x80 | (c & 63)); } }
    bool hex(unsigned &v) { v = 0; for (int i = 0; i < 4; ++i, ++p) { const char c = *p; const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (d < 0) return false; v = v << 4 | unsigned(d); } return true; }
    const char *string() {                             // in its own place: what is read is never shorter than what is written
        if (*p != '"') return nullptr; char *const start = ++p, *o = start;
        while (*p != '"') {
            if (!*p) return nullptr; if (*p != '\\') { *o++ = *p++; continue; }
            ++p; const char c = *p; if (!c) return nullptr; ++p; if (c != 'u') { *o++ = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' || c == 'b' || c == 'f' ? ' ' : c; continue; }
            unsigned u, l; if (!hex(u)) return nullptr; if (u >= 0xd800 && u < 0xdc00 && p[0] == '\\' && p[1] == 'u') { p += 2; if (!hex(l)) return nullptr; u = 0x10000 + ((u - 0xd800) << 10) + ((l - 0xdc00) & 0x3ff); } if (u) put(o, u);
        }
        ++p; *o = 0; return start;
    }
    Node *value() {
        space(); if (used >= room || depth > 40) return nullptr; Node *n = &nodes[used++]; *n = Node(); const char c = *p;
        if (c == '"') { n->kind = 's'; n->s = string(); return n->s ? n : nullptr; }
        if (c == '{' || c == '[') {
            n->kind = c; const char end = c == '{' ? '}' : ']'; ++p; ++depth; space(); Node **last = &n->child; if (*p == end) { ++p; --depth; return n; }
            for (;;) { const char *key = ""; space(); if (c == '{') { key = string(); space(); if (!key || *p++ != ':') return nullptr; } Node *v = value(); if (!v) return nullptr; v->key = key; *last = v; last = &v->next; space(); if (*p == ',') { ++p; continue; } if (*p++ != end) return nullptr; --depth; return n; }
        }
        if (strncmp(p, "true", 4) == 0) { n->kind = 'b'; n->n = 1; p += 4; return n; } if (strncmp(p, "false", 5) == 0) { n->kind = 'b'; p += 5; return n; } if (strncmp(p, "null", 4) == 0) { p += 4; return n; }
        char *e; n->kind = 'n'; n->n = strtod(p, &e); if (e == p) return nullptr; p = e; return n;
    }
};
}
Doc read(char *text, int code) {
    Doc d; d.code = code; d.text = text; if (!text) return d; size_t most = 2; for (const char *s = text; *s; ++s) most += *s == ',' || *s == '[' || *s == '{';
    d.nodes = static_cast<Node *>(sys::take(most * sizeof(Node))); if (d.nodes) { Reader r{ text, d.nodes, 0, most }; d.root = r.value(); } return d;
}
Doc ask(const char *path, const char *body) { int code; size_t size; char *t = fetch(path, body, code, size); return read(t, code); }
void drop(Doc &d) { sys::give(d.text); sys::give(d.nodes); d = Doc(); }
const Node *at(const Node *n, const char *key) { if (n) for (const Node *c = n->child; c; c = c->next) if (strcmp(c->key, key) == 0) return c; return nullptr; }
const char *str(const Node *n, const char *key) { const Node *c = at(n, key); return c && c->kind == 's' ? c->s : ""; }
double num(const Node *n, const char *key) { const Node *c = at(n, key); return c ? c->n : 0; }
size_t escaped(char *to, size_t room, const char *s) { size_t o = 0; for (; *s && o + 7 < room; ++s) { const auto c = uint8_t(*s); if (c == '"' || c == '\\') { to[o++] = '\\'; to[o++] = char(c); } else if (c < 0x20) o += size_t(snprintf(to + o, room - o, "\\u%04x", c)); else to[o++] = char(c); } to[o] = 0; return o; }
size_t inAddress(char *to, size_t room, const char *s) { size_t o = 0; for (; *s && o + 4 < room; ++s) { const auto c = uint8_t(*s); if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') to[o++] = char(c); else o += size_t(snprintf(to + o, room - o, "%%%02X", c)); } to[o] = 0; return o; }
}
