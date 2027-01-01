// SPDX-License-Identifier: GPL-3.0-or-later
// The app on a PC, for tests: app KEYS. Words: a key's name, wait:SECONDS, type:TEXT (what the keyboard gives next), shot:FILE.ppm
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <string>
#include <unistd.h>
#include "draw.h"
#include "sys.h"
#include "ui.h"
namespace sys {
const char *const fonts = "vendor/figtree/"; static std::string typed; static int state = -1;
void log(const char *f, ...) { va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a); fputc('\n', stderr); }
double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void rest(double s) { usleep(unsigned(s * 1e6)); }
void *take(size_t n) { return malloc(n); } void give(void *p) { free(p); } void *resize(void *p, size_t n) { return realloc(p, n); }
char *file(const char *path, size_t &size) { FILE *f = fopen(path, "rb"); if (!f) return nullptr; fseek(f, 0, SEEK_END); size = size_t(ftell(f)); rewind(f); auto *b = static_cast<char *>(malloc(size + 1)); size = fread(b, 1, size, f); b[size] = 0; fclose(f); return b; }
static std::string own(const char *n) { const char *d = getenv("APP_DATA"); return std::string(d ? d : "/tmp") + "/" + n; }
void keep(const char *n, const char *d, size_t size) { if (FILE *f = fopen(own(n).c_str(), "wb")) { fwrite(d, 1, size, f); fclose(f); } }
char *kept(const char *n, size_t &size) { return file(own(n).c_str(), size); }
void leave(const char *why) { log("left: %s", why); _exit(0); }
bool thread(void *(*run)(void *), void *with) { pthread_t t; if (pthread_create(&t, nullptr, run, with)) return false; pthread_detach(t); return true; }
static Light is; void light(bool want, int nits) { const char *e = getenv("APP_LIGHT"); is = want ? Light(e ? atoi(e) : int(LightOn)) : LightOff; log("light: %d, %d nits", want, nits); } Light lit() { return is; }
bool keyboard(const char *, const char *) { state = 1; return true; }
int keyboardSays(char *t, size_t room) { snprintf(t, room, "%s", typed.c_str()); return state; }
}
int main(int n, char **v) {
    if (!ui::start()) return 1; double slowest = 0;
    const auto run = [&](uint32_t k, double seconds) { const double end = sys::now() + seconds; do { const double a = sys::now(); const bool drew = ui::frame(k, k); if (drew && sys::now() - a > slowest) slowest = sys::now() - a; k = 0; sys::rest(.012); } while (sys::now() < end); };
    run(0, .3); static const char *const names[] = { "up", "down", "left", "right", "cross", "circle", "square", "triangle", "l1", "r1", "l2", "r2", "options", "touch" };
    for (int i = 1; i < n; ++i) {
        const std::string w = v[i]; if (w.rfind("wait:", 0) == 0) { run(0, atof(w.c_str() + 5)); continue; } if (w.rfind("type:", 0) == 0) { sys::typed = w.substr(5); continue; }
        if (w.rfind("shot:", 0) == 0) { run(0, .5); FILE *f = fopen(w.c_str() + 5, "wb"); fprintf(f, "P6 1920 1080 255\n"); for (int p = 0; p < sys::W * sys::H; ++p) { const uint32_t c = draw::screen[p]; const unsigned char b[3] = { uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c) }; fwrite(b, 1, 3, f); } fclose(f); continue; }
        int k = 0; while (k < 14 && w != names[k]) ++k; if (k == 14) { sys::log("what is %s?", v[i]); return 2; } run(1u << k, .1);
    }
    sys::log("slowest picture: %.1f ms", slowest * 1000); return 0;
}
