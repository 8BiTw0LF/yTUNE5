// SPDX-License-Identifier: GPL-3.0-or-later
#include "draw.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "sys.h"
#define STBTT_assert(x) ((void)0)
#define STBTT_malloc(n, u) ((void)(u), sys::take(n))
#define STBTT_free(p, u) ((void)(u), sys::give(p))
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC

#pragma GCC diagnostic ignored "-Wunused-function"
#include "../vendor/stb/stb_truetype.h"

namespace draw {
using sys::W; using sys::H;
uint32_t *screen;
static int cx0 = 0, cy0 = 0, cx1 = W, cy1 = H;
static int low(int a, int b) { return a < b ? a : b; }
static int high(int a, int b) { return a > b ? a : b; }
void clip(Box b) { cx0 = high(0, b.x); cy0 = high(0, b.y); cx1 = low(W, b.x + b.w); cy1 = low(H, b.y + b.h); }
void clip() { clip({ 0, 0, W, H }); }
static inline uint32_t mix(uint32_t under, uint32_t c, uint32_t a) {       // a: 0 to 255
    if (a >= 255) return c | 0xff000000u;
    const uint32_t rb = under & 0xff00ff, g = under & 0xff00, k = a + (a >> 7);
    return 0xff000000u | ((rb + ((((c & 0xff00ff) - rb) * k) >> 8)) & 0xff00ff) | ((g + ((((c & 0xff00) - g) * k) >> 8)) & 0xff00);
}
// how much of a pixel lies inside a box with round corners, 0 to 1
static float inside(float x, float y, float w, float h, float r) {
    const float dx = fabsf(x - w / 2) - w / 2 + r, dy = fabsf(y - h / 2) - h / 2 + r;
    const float d = (dx > 0 && dy > 0 ? sqrtf(dx * dx + dy * dy) : dx > dy ? dx : dy) - r; return d <= -.5f ? 1 : d >= .5f ? 0 : .5f - d;
}
template <class F> static void shape(Box b, int r, F put) {
    r = low(r, low(b.w, b.h) / 2);
    for (int y = high(b.y, cy0); y < low(b.y + b.h, cy1); ++y) {
        const bool edge = y - b.y < r || b.y + b.h - y <= r; uint32_t *l = screen + y * W;
        for (int x = high(b.x, cx0); x < low(b.x + b.w, cx1); ++x) {
            float a = 1; if (edge && (x - b.x < r || b.x + b.w - x <= r)) { a = inside(x - b.x + .5f, y - b.y + .5f, float(b.w), float(b.h), float(r)); if (a <= 0) continue; }
            put(l[x], x - b.x, y - b.y, a);
        }
    }
}
void fill(Box b, uint32_t c, int round) { const uint32_t alpha = c >> 24; shape(b, round, [&](uint32_t &p, int, int, float a) { p = mix(p, c, uint32_t(float(alpha) * a)); }); }
void ring(Box b, uint32_t c, int t, int r) {
    for (int y = high(b.y, cy0); y < low(b.y + b.h, cy1); ++y) for (int x = high(b.x, cx0); x < low(b.x + b.w, cx1); ++x) {
        const int i = x - b.x, j = y - b.y; if (i >= t + r && b.w - i > t + r && j >= t && b.h - j > t) { x = b.x + b.w - t - r - 1; continue; }
        const float a = inside(i + .5f, j + .5f, float(b.w), float(b.h), float(r)) - inside(i + .5f - t, j + .5f - t, float(b.w - 2 * t), float(b.h - 2 * t), float(high(0, r - t))); if (a > 0) { uint32_t &p = screen[y * W + x]; p = mix(p, c, uint32_t(255 * a)); }
    }
}
void picture(const Picture &q, int x, int y, int round) { if (q.p) shape({ x, y, q.w, q.h }, round, [&](uint32_t &p, int i, int j, float a) { p = mix(p, q.p[j * q.w + i], uint32_t(255 * a)); }); }
static void mask(const uint8_t *m, int w, int h, int x, int y, uint32_t c) {
    for (int j = high(0, cy0 - y); j < low(h, cy1 - y); ++j) for (int i = high(0, cx0 - x); i < low(w, cx1 - x); ++i) if (const uint8_t a = m[j * w + i]) { uint32_t &p = screen[(y + j) * W + x + i]; p = mix(p, c, a); }
}

// ---- icons
struct Icon { const char *path; int size; uint8_t *m; };
static Icon icons[64]; static int iconCount;
static uint8_t *shapeOf(const char *s, int size) {
    static stbtt_vertex v[256]; int n = 0; float x = 0, y = 0, sx = 0, sy = 0; char op = 0;
    const auto put = [&](int kind, float ax, float ay, float bx, float by, float ex, float ey) { if (n < 256) { stbtt_vertex &q = v[n++]; q.type = uint8_t(kind); q.x = short(ex * 200); q.y = short(ey * 200); q.cx = short(ax * 200); q.cy = short(ay * 200); q.cx1 = short(bx * 200); q.cy1 = short(by * 200); } };
    const auto num = [&] { while (*s == ' ' || *s == ',') ++s; const char *f = s; if (*s == '-') ++s; bool dot = false; while ((*s >= '0' && *s <= '9') || (*s == '.' && !dot)) { dot |= *s == '.'; ++s; } char b[24]; const int k = low(int(s - f), 23); memcpy(b, f, size_t(k)); b[k] = 0; return strtof(b, nullptr); };
    while (*s) {
        while (*s == ' ' || *s == ',') ++s; if (!*s) break; const char *before = s; if ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z')) op = *s++; const bool rel = op >= 'a'; const float ox = rel ? x : 0, oy = rel ? y : 0;
        switch (op | 32) {
            case 'm': x = ox + num(); y = oy + num(); sx = x; sy = y; put(STBTT_vmove, 0, 0, 0, 0, x, y); op = rel ? 'l' : 'L'; break;
            case 'l': x = ox + num(); y = oy + num(); put(STBTT_vline, 0, 0, 0, 0, x, y); break;
            case 'h': x = ox + num(); put(STBTT_vline, 0, 0, 0, 0, x, y); break;
            case 'v': y = oy + num(); put(STBTT_vline, 0, 0, 0, 0, x, y); break;
            case 'c': { const float a = ox + num(), b = oy + num(), c = ox + num(), d = oy + num(); x = ox + num(); y = oy + num(); put(STBTT_vcubic, a, b, c, d, x, y); break; }
            case 'z': x = sx; y = sy; put(STBTT_vline, 0, 0, 0, 0, x, y); break;
            default: return nullptr;
        }
        if (s == before) break;
    }
    auto *m = static_cast<uint8_t *>(sys::take(size_t(size * size))); if (!m) return nullptr; memset(m, 0, size_t(size * size)); stbtt__bitmap b{ size, size, size, m }; const float scale = float(size) / 4800; stbtt_Rasterize(&b, .35f, v, n, scale, scale, 0, 0, 0, 0, 0, nullptr); return m;
}
void icon(const char *path, int x, int y, int size, uint32_t c) {
    for (int i = 0; i < iconCount; ++i) if (icons[i].path == path && icons[i].size == size) { if (icons[i].m) mask(icons[i].m, size, size, x, y, c); return; }
    if (iconCount < 64) { icons[iconCount++] = { path, size, shapeOf(path, size) }; icon(path, x, y, size, c); }
}

// ---- text: the app's own font, and the console's for other scripts
struct Font { stbtt_fontinfo f; bool good; };
static Font own[2], other[4];
struct Glyph { uint32_t what = 0; uint8_t *m = nullptr; int16_t w = 0, h = 0, x = 0, y = 0; float step = 0; };
static Glyph *glyphs; static constexpr uint32_t kGlyphs = 4096; static uint32_t glyphCount;
static bool open(Font &f, const char *folder, const char *name) { char p[200]; snprintf(p, sizeof(p), "%s%s", folder, name); size_t n = 0; char *d = sys::file(p, n); const auto *b = reinterpret_cast<const uint8_t *>(d); f.good = d && n > 1000 && stbtt_GetFontOffsetForIndex(b, 0) >= 0 && stbtt_InitFont(&f.f, b, stbtt_GetFontOffsetForIndex(b, 0)); if (!f.good) { sys::log("font: %s cannot be used", p); sys::give(d); } return f.good; }
bool start() { glyphs = static_cast<Glyph *>(sys::take(sizeof(Glyph) * kGlyphs)); if (!glyphs) return false; memset(static_cast<void *>(glyphs), 0, sizeof(Glyph) * kGlyphs); const char *const names[] = { "SSTJpPro-Regular.otf", "YoonGothicProSIE760.otf", "DFHEI5-SONY.ttf", "SSTThai-Roman.otf" }; for (int k = 0; k < 4; ++k) open(other[k], "/preinst/common/font/", names[k]); return open(own[0], sys::fonts, "figtree-500.ttf") && open(own[1], sys::fonts, "figtree-600.ttf"); }
static uint32_t next(const char *&s);
bool can(const char *s) { while (*s) { const uint32_t cp = next(s); if (cp <= 0x20 || stbtt_FindGlyphIndex(&own[0].f, int(cp))) continue; bool any = false; for (const Font &o : other) any |= o.good && stbtt_FindGlyphIndex(&o.f, int(cp)); if (!any) return false; } return true; }
static const Glyph &glyph(uint32_t cp, int size, Face face) {
    static Glyph none; const uint32_t what = cp | uint32_t(size) << 21 | uint32_t(face) << 30 | 1u << 31; uint32_t i = what * 2654435761u >> 20;
    for (; glyphs[i].what; i = (i + 1) & (kGlyphs - 1)) if (glyphs[i].what == what) return glyphs[i];
    if (glyphCount > kGlyphs * 3 / 4) { for (uint32_t k = 0; k < kGlyphs; ++k) sys::give(glyphs[k].m); memset(static_cast<void *>(glyphs), 0, sizeof(Glyph) * kGlyphs); glyphCount = 0; i = what * 2654435761u >> 20; }
    const Font *f = &own[face]; int g = stbtt_FindGlyphIndex(&f->f, int(cp));
    if (!g && cp > 0x7e) {
        for (const Font &o : other) if (o.good && (g = stbtt_FindGlyphIndex(&o.f, int(cp)))) { f = &o; break; }
    }
    Glyph &q = glyphs[i]; q.what = what; ++glyphCount; if (!g) { if (cp > 0x20) { q.step = 0; } return q; }
    const float s = stbtt_ScaleForMappingEmToPixels(&f->f, float(size)); int a = 0, l = 0, x0, y0, x1, y1; stbtt_GetGlyphHMetrics(&f->f, g, &a, &l); q.step = float(a) * s; stbtt_GetGlyphBitmapBox(&f->f, g, s, s, &x0, &y0, &x1, &y1);
    if (x1 > x0 && y1 > y0 && (q.m = static_cast<uint8_t *>(sys::take(size_t((x1 - x0) * (y1 - y0)))))) { q.w = int16_t(x1 - x0); q.h = int16_t(y1 - y0); q.x = int16_t(x0); q.y = int16_t(y0); stbtt_MakeGlyphBitmap(&f->f, q.m, q.w, q.h, q.w, s, s, g); }
    return q.what ? q : none;
}
static uint32_t next(const char *&s) {
    const uint8_t c = uint8_t(*s++); if (c < 0x80) return c; int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0; uint32_t cp = n ? c & (0x3fu >> n) : 0xfffd; for (; n > 0 && (uint8_t(*s) & 0xc0) == 0x80; --n) cp = cp << 6 | (uint8_t(*s++) & 0x3f); return cp & 0x1fffff;
}
int width(const char *s, int size, Face f) { float x = 0; while (s && *s) x += glyph(next(s), size, f).step; return int(x + .5f); }
int text(const char *s, int x, int y, int size, uint32_t c, Face f, int most) {
    if (!s) return 0; const bool cut = most > 0 && width(s, size, f) > most; const float room = cut ? float(most) - glyph(0x2026, size, f).step : 1e9f; float at = 0;
    const auto put = [&](uint32_t cp) { const Glyph &g = glyph(cp, size, f); if (cut && cp != 0x2026 && at + g.step > room) return false; if (g.m) mask(g.m, g.w, g.h, x + int(at + .5f) + g.x, y + g.y, c); at += g.step; return true; };
    while (*s) if (!put(next(s))) { put(0x2026); break; }
    return int(at + .5f);
}
int lines(const char *s, int x, int y, int size, uint32_t c, int most, int gap, bool show) {        // broken at a space, or anywhere in the scripts that have none
    char l[600]; while (*s) {
        const char *p = s, *good = nullptr; float w = 0; while (*p && p - s < 590) { const char *from = p; const uint32_t cp = next(p); w += glyph(cp, size, Text).step; if (w > float(most) && from > s) { p = from; break; } if (cp == ' ' || (cp >= 0x0e00 && cp < 0x0e80) || cp >= 0x2e80) good = p; if (!*p) good = p; }
        if (!good) good = p; const size_t n = size_t(good - s); memcpy(l, s, n); l[n] = 0; if (show) text(l, x, y, size, c); y += gap; s = good; while (*s == ' ') ++s; } return y;
}

// ---- pictures
Picture shrink(const uint8_t *in, int w, int h, int size) {
    Picture q; const int side = low(w, h); if (side < 1) return q; const int x0 = (w - side) / 2, y0 = (h - side) / 2; q.p = static_cast<uint32_t *>(sys::take(size_t(size * size) * 4)); if (!q.p) return q; q.w = q.h = size; const float step = float(side) / float(size);
    for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) {
        uint32_t c[3];
        if (step > 1) { const int a = int(float(x) * step), b = high(a + 1, low(side, int(float(x + 1) * step + .5f))), d = int(float(y) * step), e = high(d + 1, low(side, int(float(y + 1) * step + .5f))); uint32_t r = 0, g = 0, l = 0, n = 0; for (int j = d; j < e; ++j) for (int i = a; i < b; ++i) { const uint8_t *s = in + ((y0 + j) * w + x0 + i) * 3; r += s[0]; g += s[1]; l += s[2]; ++n; } c[0] = r / n; c[1] = g / n; c[2] = l / n; }
        else { const float fx = fmaxf(0, (float(x) + .5f) * step - .5f), fy = fmaxf(0, (float(y) + .5f) * step - .5f); const int a = int(fx), d = int(fy), b = low(a + 1, side - 1), e = low(d + 1, side - 1); const float u = fx - float(a), v = fy - float(d); for (int k = 0; k < 3; ++k) { const auto s = [&](int i, int j) { return float(in[((y0 + j) * w + x0 + i) * 3 + k]); }; c[k] = uint32_t((s(a, d) * (1 - u) + s(b, d) * u) * (1 - v) + (s(a, e) * (1 - u) + s(b, e) * u) * v); } }
        q.p[y * size + x] = 0xff000000u | c[0] << 16 | c[1] << 8 | c[2];
    }
    return q;
}
void haze(const Picture &p, uint32_t *to) {
    constexpr int G = 8; float g[G + 1][G + 1][3];
    for (int j = 0; j <= G; ++j) for (int i = 0; i <= G; ++i) for (int k = 0; k < 3; ++k) { float sum = 0; int n = 0; if (p.p) for (int y = high(0, (j - 1) * p.h / G); y < low(p.h, (j + 1) * p.h / G); y += 5) for (int x = high(0, (i - 1) * p.w / G); x < low(p.w, (i + 1) * p.w / G); x += 5) { sum += float(p.p[y * p.w + x] >> (16 - 8 * k) & 255); ++n; } g[j][i][k] = n ? sum / float(n) * .30f + (k ? 8.f : 12.f) : k ? 10.f : 16.f; }
    for (int y = 0; y < H; ++y) { const float fy = float(y) * G / H; const int j = low(int(fy), G - 1); const float v = fy - float(j); float row[G + 1][3]; for (int i = 0; i <= G; ++i) for (int k = 0; k < 3; ++k) row[i][k] = g[j][i][k] * (1 - v) + g[j + 1][i][k] * v;
        for (int x = 0; x < W; ++x) { const float fx = float(x) * G / W; const int i = low(int(fx), G - 1); const float u = fx - float(i); static const uint8_t grain[4] = { 0, 128, 192, 64 }; const float d = float(grain[(x & 1) + 2 * (y & 1)]) / 256; uint32_t c = 0xff; for (int k = 0; k < 3; ++k) c = c << 8 | uint32_t(row[i][k] * (1 - u) + row[i + 1][k] * u + d); to[y * W + x] = c; } }
}
}
