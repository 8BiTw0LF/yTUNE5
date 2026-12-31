// SPDX-License-Identifier: GPL-3.0-or-later
#include "covers.h"
#include <cstdio>
#include <cstring>
#include <new>
#include <pthread.h>
#include "sys.h"
#include "talk.h"
#define STBI_ASSERT(x) ((void)0)
#define STBI_MALLOC sys::take
#define STBI_REALLOC sys::resize
#define STBI_FREE sys::give
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_THREAD_LOCALS
#define STBI_MAX_DIMENSIONS 4096
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../vendor/stb/stb_image.h"

namespace covers {
namespace {
enum State : uint8_t { Free, Wanted, Working, There, Failed };
struct One { uint32_t hash = 0; int size = 0; State state = Free; unsigned seen = 0; draw::Picture p; char address[700]; };
constexpr int N = 256; One *all; unsigned turn; bool news; pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; pthread_cond_t some = PTHREAD_COND_INITIALIZER;
uint32_t hashOf(const char *s) { uint32_t h = 2166136261u; for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u; return h; }
void *work(void *) {
    for (;;) {
        pthread_mutex_lock(&m); One *o = nullptr; while (!o) { for (int i = 0; i < N; ++i) if (all[i].state == Wanted && (!o || all[i].seen > o->seen)) o = &all[i]; if (!o) pthread_cond_wait(&some, &m); }       // what is on the screen now comes first
        o->state = Working; const int size = o->size; char path[2300] = "/api/picture?u="; talk::inAddress(path + 15, sizeof(path) - 15, o->address); pthread_mutex_unlock(&m);
        int code, w = 0, h = 0, k; size_t n; char *b = talk::fetch(path, nullptr, code, n); draw::Picture p;
        if (b && code == 200) if (uint8_t *rgb = stbi_load_from_memory(reinterpret_cast<uint8_t *>(b), int(n), &w, &h, &k, 3)) { p = draw::shrink(rgb, w, h, size); stbi_image_free(rgb); }
        sys::give(b); pthread_mutex_lock(&m); o->p = p; o->state = p.p ? There : Failed; news = true; pthread_mutex_unlock(&m);
    }
    return nullptr;
}
}
void start() { all = static_cast<One *>(sys::take(sizeof(One) * N)); if (!all) return; for (int i = 0; i < N; ++i) new (&all[i]) One(); for (int i = 0; i < 4; ++i) sys::thread(work, nullptr); }
const draw::Picture *get(const char *address, int size) {
    if (!all || !address || !*address || strlen(address) >= sizeof(One::address)) return nullptr; const uint32_t h = hashOf(address); const draw::Picture *r = nullptr; pthread_mutex_lock(&m); ++turn; One *old = nullptr; bool here = false;
    for (int i = 0; i < N && !here; ++i) { One &o = all[i]; if (o.state != Free && o.hash == h && o.size == size && strcmp(o.address, address) == 0) { o.seen = turn; here = true; if (o.state == There) r = &o.p; } else if (o.state != Working && (!old || (old->state != Free && (o.state == Free || o.seen < old->seen)))) old = &o; }
    if (!here && old && (old->state == Free || turn - old->seen > 60)) { sys::give(old->p.p); old->p = {}; old->hash = h; old->size = size; old->seen = turn; memcpy(old->address, address, strlen(address) + 1); old->state = Wanted; pthread_cond_signal(&some); }
    pthread_mutex_unlock(&m); return r;                // only the drawing thread takes one away, and never one it has just drawn
}
bool changed() { pthread_mutex_lock(&m); const bool r = news; news = false; pthread_mutex_unlock(&m); return r; }
void again() { pthread_mutex_lock(&m); for (int i = 0; all && i < N; ++i) if (all[i].state == Failed) all[i].state = Free; pthread_mutex_unlock(&m); }
}
