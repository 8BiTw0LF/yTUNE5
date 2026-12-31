// SPDX-License-Identifier: GPL-3.0-or-later
#include "game.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../vendor/veyamux/app/retro.h"
#include "console.h"

namespace music::game {
using vey::logLine;
static std::mutex work; static const char kId[] = "PPSA98960";
#if defined(PS5_HOST_REFERENCE)
static std::string root() { const char *f = std::getenv("VEYM_DATA"); return f ? f : "/tmp/ytune5"; }
#else
static std::string root() { return ""; }
#endif
static std::string folder() { return root() + "/data/homebrew/" + kId + "/"; }
static std::string mark() {
#if defined(PS5_HOST_REFERENCE)
    return root() + "/game";
#else
    return "/data/ytune5/game";
#endif
}
static bool is(const std::string &p) { struct stat s; return stat(p.c_str(), &s) == 0; }
static bool runs(const File &f) { const size_t n = std::strlen(f.name); return n > 4 && (std::strcmp(f.name + n - 4, ".bin") == 0 || std::strcmp(f.name + n - 4, ".prx") == 0); }
static bool same(const File &f, const std::string &at) {
    const int d = open(at.c_str(), O_RDONLY); if (d < 0) return false; struct stat s; bool ok = fstat(d, &s) == 0 && size_t(s.st_size) == f.size && (!runs(f) || (s.st_mode & 0111)); static char b[65536];
    for (size_t p = 0; ok && p < f.size;) { const ssize_t n = read(d, b, sizeof(b)); ok = n > 0 && size_t(n) <= f.size - p && std::memcmp(b, f.data + p, size_t(n)) == 0; p += size_t(n > 0 ? n : 0); } close(d); return ok;
}
static bool put(const File &f, const std::string &at) {    // whole or not at all
    const std::string part = at + ".new"; for (size_t p = at.find('/', 1); p != std::string::npos; p = at.find('/', p + 1)) mkdir(at.substr(0, p).c_str(), 0777);
    const int d = open(part.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644); if (d < 0) return false; bool ok = true;
    for (size_t p = 0; ok && p < f.size;) { const ssize_t n = write(d, f.data + p, f.size - p); ok = n > 0; p += size_t(n > 0 ? n : 0); }
    ok = fchmod(d, runs(f) ? 0755 : 0644) == 0 && ok; ok = fsync(d) == 0 && ok; ok = close(d) == 0 && ok; ok = ok && rename(part.c_str(), at.c_str()) == 0; if (!ok) { const int e = errno; unlink(part.c_str()); errno = e; } return ok;
}
static bool lay(std::string &why) {
    int fresh = 0; for (int i = 0; i < kFileCount; ++i) { const std::string at = folder() + kFiles[i].name; if (same(kFiles[i], at)) continue; if (!put(kFiles[i], at)) { why = std::string(kFiles[i].name) + ": " + std::strerror(errno); logLine("game: %s", why.c_str()); return false; } ++fresh; }
    close(open(mark().c_str(), O_WRONLY | O_CREAT, 0644)); logLine("game: %d of %d files are new in %s", fresh, kFileCount, folder().c_str()); return true;
}
bool can() { for (int i = 0; i < kFileCount; ++i) if (std::strcmp(kFiles[i].name, "eboot.bin") == 0) return true; return false; }
bool there() { return is(folder() + "sce_sys/param.json"); }
bool add(std::string &why) { std::lock_guard l(work); if (!can()) { why = "eboot.bin"; return false; } return lay(why); }
bool opened() {                                        // (the mark is empty until then)
    std::lock_guard l(work); struct stat s; if (stat(mark().c_str(), &s) != 0 || s.st_size > 0) return false;
    const int d = open(mark().c_str(), O_WRONLY); if (d < 0) return false; const bool ok = write(d, "opened\n", 7) == 7; close(d); return ok;
}
bool remove(std::string &why) {
    std::lock_guard l(work); unlink(mark().c_str()); if (!there()) return true;
    std::string no; if (!console::uninstall(kId, no)) logLine("game: it was not on the home screen, or stays there: %s", no.c_str());
    for (int i = kFileCount; i-- > 0;) { const std::string at = folder() + kFiles[i].name; if (unlink(at.c_str()) != 0 && errno != ENOENT) { why = std::string(kFiles[i].name) + ": " + std::strerror(errno); logLine("game: %s", why.c_str()); return false; } }
    for (const char *d : { "sce_sys", "sce_module", "fonts", "" }) (void)!rmdir((folder() + d).c_str());
    logLine("game: taken away"); return true;      // (a folder with something of somebody else's in it stays)
}
void keep() { std::lock_guard l(work); if (!can() || !is(mark())) return; if (!there()) { logLine("game: it was deleted, and stays away"); unlink(mark().c_str()); return; } std::string why; lay(why); }
}
