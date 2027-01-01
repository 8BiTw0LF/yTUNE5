// SPDX-License-Identifier: GPL-3.0-or-later
// The app on the console: the picture, the controller and the keyboard. The order of the calls, their structures and the layout of the
// picture in memory follow JuiceBox for PS5 (kazunull/JuiceBox, GPL-3.0), which runs on firmware 14.42; the layout is from SDL2's PS5 port (zlib licence).
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <immintrin.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/event.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "draw.h"
#include "light.h"
#include "sys.h"
#include "ui.h"

extern "C" {
uint64_t sceKernelGetProcessTime(void);
int sceKernelDebugOutText(int, const char *);
int sceKernelAllocateMainDirectMemory(size_t, size_t, int, intptr_t *);
int sceKernelMapDirectMemory(void **, size_t, int, int, intptr_t, size_t);
int sceKernelCreateEqueue(void **, const char *);
int sceKernelWaitEqueue(void *, struct kevent *, int, int *, uint32_t *);
int sceSystemServiceHideSplashScreen(void);
int sceSystemServiceLoadExec(const char *, char *const *);
int sceUserServiceInitialize(void *);
int sceUserServiceGetForegroundUser(int *);
int sceUserServiceGetInitialUser(int *);
struct Buffer { void *data; uint64_t rest[3]; };
struct Attribute { uint8_t bytes[80]; };
int sceVideoOutOpen(int, int, int, const void *);
int sceVideoOutSetFlipRate(int, int);
int sceVideoOutIsFlipPending(int);
int sceVideoOutAddFlipEvent(void *, int, void *);
int sceVideoOutSubmitFlip(int, int, unsigned, int64_t);
void sceVideoOutSetBufferAttribute2(Attribute *, uint64_t, uint32_t, uint32_t, uint32_t, uint64_t, uint32_t, uint64_t);
int sceVideoOutSubmitChangeBufferAttribute2(int, int, Attribute *, void *);
int sceVideoOutGetOutputStatus(int, void *);
int sceVideoOutWaitVblank(int);
int sceVideoOutRegisterBuffers2(int, int, int, Buffer *, int, Attribute *, int, void *);
struct Pad { uint32_t buttons; uint8_t lx, ly, rx, ry, l2, r2; uint16_t gap; float motion[10]; uint8_t touch[24]; uint8_t connected; uint8_t rest[360]; };
int scePadInit(void);
int scePadOpen(int, int, int, void *);
int scePadClose(int);
int scePadGetHandle(int, int, int);
int scePadReadState(int, Pad *);
struct Keyboard { int user, type; uint64_t languages; int enter, method; void *filter; uint32_t option, most; char16_t *text; float x, y; int across, down; const char16_t *hint, *title; int8_t rest[16]; };
struct Outcome { int what; int8_t rest[12]; };
int sceSysmoduleLoadModule(uint16_t);
int sceCommonDialogInitialize(void);
int sceImeDialogInit(const Keyboard *, void *);
int sceImeDialogGetStatus(void);
int sceImeDialogGetResult(Outcome *);
int sceImeDialogTerm(void);
}
static_assert(offsetof(Pad, connected) == 76 && offsetof(Keyboard, text) == 40, "the console's own layout");

namespace sys {
const char *const fonts = "/app0/fonts/"; static int out = -1, user = -1, pad = -1; static pthread_mutex_t writing = PTHREAD_MUTEX_INITIALIZER;
void log(const char *f, ...) {                         // the kernel log, and /download0/log.txt
    char t[600]; va_list a; va_start(a, f); vsnprintf(t, sizeof(t) - 1, f, a); va_end(a); char l[640]; const int n = snprintf(l, sizeof(l), "[yTUNE5] %.2f %s\n", now(), t); sceKernelDebugOutText(0, l); pthread_mutex_lock(&writing); if (out >= 0 && n > 0) (void)!write(out, l, strlen(l)); pthread_mutex_unlock(&writing);
}
double now() { return double(sceKernelGetProcessTime()) / 1e6; }
void rest(double s) { usleep(useconds_t(s * 1e6)); }
// Every piece begins with its size. From 64 KB on, the pages come straight from the system.
struct alignas(16) Head { size_t size; size_t large; }; constexpr size_t kLarge = 65536, kPage = 16384;
void *take(size_t n) { if (n > size_t(1) << 32) return nullptr; const bool large = n >= kLarge; const size_t all = large ? (n + sizeof(Head) + kPage - 1) & ~(kPage - 1) : n + sizeof(Head); void *b = large ? mmap(nullptr, all, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0) : malloc(all); if (!b || b == MAP_FAILED) return nullptr; auto *h = static_cast<Head *>(b); h->size = n; h->large = large ? all : 0; return h + 1; }
void give(void *p) { if (!p) return; Head *h = static_cast<Head *>(p) - 1; if (h->large) munmap(h, h->large); else free(h); }
void *resize(void *p, size_t n) { if (!p) return take(n); void *q = take(n); if (!q) return nullptr; const size_t had = (static_cast<Head *>(p) - 1)->size; memcpy(q, p, had < n ? had : n); give(p); return q; }
char *file(const char *path, size_t &size) { size = 0; const int f = open(path, O_RDONLY); struct stat s; if (f < 0) return nullptr; if (fstat(f, &s) != 0 || s.st_size < 1 || s.st_size > 64 << 20) { close(f); return nullptr; } auto *b = static_cast<char *>(take(size_t(s.st_size) + 1)); while (b && size < size_t(s.st_size)) { const ssize_t n = read(f, b + size, size_t(s.st_size) - size); if (n <= 0) break; size += size_t(n); } close(f); if (b) b[size] = 0; return b; }
void keep(const char *n, const char *d, size_t size) { char p[100], q[104]; snprintf(p, sizeof(p), "/download0/%s", n); snprintf(q, sizeof(q), "%s.new", p); const int f = open(q, O_WRONLY | O_CREAT | O_TRUNC, 0644); if (f < 0) return; const bool all = write(f, d, size) == ssize_t(size); close(f); if (all) rename(q, p); else unlink(q); }
char *kept(const char *n, size_t &size) { char p[100]; snprintf(p, sizeof(p), "/download0/%s", n); return file(p, size); }
bool thread(void *(*run)(void *), void *with) { pthread_attr_t a; pthread_t t; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 512 << 10); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED); const int rc = pthread_create(&t, &a, run, with); pthread_attr_destroy(&a); if (rc) log("thread: %d", rc); return rc == 0; }

// the keyboard is a module of its own, and its functions are empty until it has been loaded
static bool ready, shown; static double since; static char16_t typed[200], heading[40];
static void wide(const char *s, char16_t *to, size_t room) { size_t n = 0; while (*s && n + 2 < room) { uint32_t c = uint8_t(*s++); int k = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0; if (k) c &= 0x3fu >> k; for (; k > 0 && (uint8_t(*s) & 0xc0) == 0x80; --k) c = c << 6 | (uint8_t(*s++) & 63); if (c >= 0x10000) { to[n++] = char16_t(0xd800 + ((c - 0x10000) >> 10)); c = 0xdc00 + (c & 0x3ff); } to[n++] = char16_t(c); } to[n] = 0; }
static void narrow(const char16_t *s, char *to, size_t room) { size_t n = 0; while (*s && n + 5 < room) { uint32_t c = *s++; if (c >= 0xd800 && c < 0xdc00 && *s >= 0xdc00 && *s < 0xe000) c = 0x10000 + ((c - 0xd800) << 10) + (uint32_t(*s++) - 0xdc00); if (c < 0x80) to[n++] = char(c); else { if (c < 0x800) to[n++] = char(0xc0 | c >> 6); else { if (c < 0x10000) to[n++] = char(0xe0 | c >> 12); else { to[n++] = char(0xf0 | c >> 18); to[n++] = char(0x80 | (c >> 12 & 63)); } to[n++] = char(0x80 | (c >> 6 & 63)); } to[n++] = char(0x80 | (c & 63)); } } to[n] = 0; }
static __attribute__((noinline)) int missing() { void *volatile f; int n = 0; f = reinterpret_cast<void *>(sceImeDialogInit); n += !f; f = reinterpret_cast<void *>(sceImeDialogGetStatus); n += !f; f = reinterpret_cast<void *>(sceImeDialogGetResult); n += !f; f = reinterpret_cast<void *>(sceImeDialogTerm); n += !f; return n; }
static void keyboardStart() { const int c = sceCommonDialogInitialize(), l = sceSysmoduleLoadModule(0x0096), n = missing(); ready = n == 0 && (c >= 0 || unsigned(c) == 0x80b80002u); log("keyboard: %08x %08x, missing %d", unsigned(c), unsigned(l), n); }
bool keyboard(const char *title, const char *first) { if (!ready || shown) return false; wide(title, heading, 40); wide(first, typed, 200); Keyboard k; memset(&k, 0, sizeof(k)); k.user = user; k.text = typed; k.most = 120; k.x = 960; k.y = 540; k.across = k.down = 1; k.title = heading; const int rc = sceImeDialogInit(&k, nullptr); if (rc < 0) log("keyboard: %08x", unsigned(rc)); shown = rc >= 0; since = now(); return shown; }
int keyboardSays(char *text, size_t room) { if (!shown) return -1; const int s = sceImeDialogGetStatus(); if (s == 1 || (s == 0 && now() - since < 3)) return 0; Outcome o; memset(&o, 0, sizeof(o)); const bool good = s == 2 && sceImeDialogGetResult(&o) >= 0 && o.what == 0; if (good) narrow(typed, text, room); sceImeDialogTerm(); shown = false; return good ? 1 : -1; }

// ---- the picture: two buffers in the video chip's own order
static int video = -1, turn; static void *queue; static Buffer buffers[2]; static int64_t flips; constexpr size_t kRoom = 64u << 20; constexpr uint32_t TW = 512, TH = 128; constexpr uint64_t kPlain = 0x8000000022000000, kDeep = 0x8100070400000000;      // 8 bits, red first; 10 bits, blue first, BT.2020 with PQ
static bool bad(const char *what, int rc) { if (rc) log("video: %s: %08x", what, unsigned(rc)); return rc != 0; }
static bool videoStart() {
    video = sceVideoOutOpen(0xff, 0, 0, nullptr); if (video < 0) return !bad("open", video); intptr_t where = 0; void *m = nullptr; Attribute a; memset(&a, 0, sizeof(a));
    if (bad("memory", sceKernelAllocateMainDirectMemory(kRoom, 0x20000, 3, &where)) || bad("map", sceKernelMapDirectMemory(&m, kRoom, 0x33, 0, where, 0x20000))) return false; memset(m, 0, kRoom); memset(buffers, 0, sizeof(buffers)); buffers[0].data = m; buffers[1].data = static_cast<char *>(m) + kRoom / 2;
    if (bad("queue", sceKernelCreateEqueue(&queue, "ytune5")) || bad("event", sceVideoOutAddFlipEvent(queue, video, nullptr)) || bad("rate", sceVideoOutSetFlipRate(video, 0))) return false;
    sceVideoOutSetBufferAttribute2(&a, kPlain, 0, W, H, 0, 0, 0); return !bad("buffers", sceVideoOutRegisterBuffers2(video, 0, 0, buffers, 2, &a, 0, nullptr));
}
// HDR: the buffers stay, the console only reads them as 10 bits of BT.2020 with PQ from the next picture on. From VeyAmux (app/screen.cpp); that a title has
// to be added to the console with 0x20000000 in "attribute" was found by EVO Player.
static bool want, changed, deep, wary; static int nits = 300; static Light state; static double turned;
void light(bool on, int n) { static bool said; if (!said) { said = true; if (wary) { wary = false; if (on) { log("light: it went wrong the last time, so it stays off until it is chosen again"); on = false; } } } want = on; if (n != nits || !deep) light::white(nits = n); changed = true; }
Light lit() { return state; }
static void tried(bool now) { keep("light.tried", now ? "1" : "0", 1); }
static bool depth(bool on) {
    sceVideoOutWaitVblank(video); sceVideoOutWaitVblank(video); Attribute a; memset(&a, 0, sizeof(a)); sceVideoOutSetBufferAttribute2(&a, on ? kDeep : kPlain, 0, W, H, 0, 0, 0);
    const int rc = sceVideoOutSubmitChangeBufferAttribute2(video, 0, &a, nullptr); log("light: %s: %08x", on ? "HDR" : "ordinary colour", unsigned(rc)); if (rc == 0) { deep = on; turned = now(); } else if (on) state = unsigned(rc) == 0x80290003u ? LightClosed : LightNo; return rc == 0;
}
static bool lights() {                                 // once for each picture's time. True: the picture has to be shown anew
    static double began; if (!flips) return false; if (!began) began = now(); if (now() - began < .7) return false;      // (the console changes over at a picture: there must have been some)
    if (changed) { changed = false; if (want == deep) return deep; if (want) { tried(true); state = LightTried; } else state = LightOff; const bool ok = depth(want); if (!ok) tried(false); return ok; }
    if (state != LightTried || now() - turned < .5) return false;
    struct { uint32_t size, range; uint64_t rate, flags, more[13]; } s; memset(&s, 0, sizeof(s)); const int rc = sceVideoOutGetOutputStatus(video, &s); const bool hdr = rc == 0 && (s.range == 2 || (s.flags & 1)); if (!hdr && now() - turned < 10) return false;
    tried(false); log("light: the television gets %s (%08x, %u, %llx)", hdr ? "HDR" : "ordinary colour", unsigned(rc), s.range, (unsigned long long)s.flags); if (hdr || rc || s.range != 1) { state = LightOn; return false; }
    state = LightNo; return depth(false);
}
static uint32_t place(uint32_t x, uint32_t y) { return (x & 1) | (x >> 1 & 1) << 1 | (y & 1) << 2 | (y >> 1 & 1) << 3 | (y >> 2 & 1) << 4 | (x >> 2 & 1) << 5 | ((x >> 3 ^ y >> 3) & 1) << 6 | ((x >> 4 ^ y >> 4) & 1) << 7 | ((x >> 6 ^ y >> 5) & 1) << 8 | ((x >> 5 ^ y >> 6) & 1) << 9 | (y >> 3 & 1) << 10 | (x >> 4 & 1) << 11 | (y >> 6 & 1) << 12 | (x >> 6 & 1) << 13 | (x >> 7 & 1) << 14 | (x >> 8 & 1) << 15; }
__attribute__((target("ssse3"))) static void present() {
    for (int i = 0; i < 6 && sceVideoOutIsFlipPending(video) > 0; ++i) { struct kevent e; int n = 0; uint32_t wait = 20000; sceKernelWaitEqueue(queue, &e, 1, &n, &wait); } if (sceVideoOutIsFlipPending(video) > 0) return;
    auto *to = static_cast<uint32_t *>(buffers[turn].data); const __m128i swap = _mm_setr_epi8(2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
    alignas(32) static uint32_t eight[8 * W]; const __m128i as = deep ? _mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15) : swap;
    for (uint32_t y = 0; y < H; y += 8) { const uint32_t *from = draw::screen + size_t(y) * W; if (deep) { light::turn(from, eight, 8 * W); from = eight; } uint32_t *band = to + size_t(y / TH) * TH * W; const uint32_t row = place(0, y % TH); for (uint32_t x = 0; x < W; x += 4) { const uint32_t *s = from + x; uint32_t *d = band + (x / TW) * TW * TH + (place(x % TW, 0) ^ row); for (int k = 0; k < 8; ++k, s += W, d += 4) _mm_stream_si128(reinterpret_cast<__m128i *>(d), _mm_shuffle_epi8(_mm_loadu_si128(reinterpret_cast<const __m128i *>(s)), as)); } }
    _mm_sfence(); static int said; const int rc = sceVideoOutSubmitFlip(video, turn, 1, flips++); if (rc && said++ < 10) log("video: flip: %08x", unsigned(rc)); if (!rc) turn ^= 1; if (flips == 1 && !rc) { sceSystemServiceHideSplashScreen(); log("the first picture"); }
}

// ---- the controller; the left stick counts as the arrows
static void padOpen() { int u = -1; if (sceUserServiceGetForegroundUser(&u) == 0 && u > 0) user = u; pad = scePadOpen(user, 0, 0, nullptr); if (pad < 0) pad = scePadGetHandle(user, 0, 0); }
static uint32_t held() {
    static double again; static uint32_t stick; Pad p; memset(&p, 0, sizeof(p)); const int rc = pad < 0 ? -1 : scePadReadState(pad, &p);
    if (rc < 0) { if (now() > again) { again = now() + 2; if (pad >= 0) scePadClose(pad); padOpen(); if (pad < 0) log("controller: %08x", unsigned(pad)); } return 0; } if (!p.connected) return 0;
    static const struct { uint32_t is, key; } keys[] = { { 0x10, Up }, { 0x40, Down }, { 0x80, Left }, { 0x20, Right }, { 0x4000, Cross }, { 0x2000, Circle }, { 0x8000, Square }, { 0x1000, Triangle }, { 0x400, L1 }, { 0x800, R1 }, { 0x100, L2 }, { 0x200, R2 }, { 8, Options }, { 0x100000, Touch } };
    uint32_t k = 0; for (const auto &e : keys) if (p.buttons & e.is) k |= e.key; const int x = p.lx - 128, y = p.ly - 128; const auto on = [&](int v, uint32_t key) { return v > (stick & key ? 45 : 80) ? key : 0u; }; stick = on(-x, Left) | on(x, Right) | on(-y, Up) | on(y, Down); return k | stick;
}
[[noreturn]] void leave(const char *why) { log("%s", why); sceSystemServiceLoadExec("exit", nullptr); for (;;) usleep(1000000); }
}
int main() {
    using namespace sys; rename("/download0/log.txt", "/download0/log.before.txt"); out = open("/download0/log.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644); log("the app starts");
    sceUserServiceInitialize(nullptr); if (sceUserServiceGetForegroundUser(&user) != 0 || user <= 0) sceUserServiceGetInitialUser(&user); scePadInit(); padOpen(); log("user %08x, controller %d", unsigned(user), pad); keyboardStart();
    if (!videoStart()) leave("no picture"); { size_t n; if (char *t = kept("light.tried", n)) { wary = *t == '1'; give(t); } } if (!ui::start()) leave("the app could not start");
    uint32_t before = held(); double since[32] = {}, last[32] = {};
    for (;;) {
        const double t = now(); const uint32_t k = held(); uint32_t repeated = k & ~before; for (int i = 0; i < 32; ++i) if (k >> i & 1) { if (!(before >> i & 1)) since[i] = last[i] = t; else if (t - since[i] > .35 && t - last[i] > .075) { last[i] = t; repeated |= 1u << i; } }
        const uint32_t pressed = k & ~before; before = k; const bool fresh = ui::frame(pressed, repeated), other = lights(); if (fresh || other) present(); const double used = now() - t; if (used < .0155) rest(.0155 - used);
    }
}
