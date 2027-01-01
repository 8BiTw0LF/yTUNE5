// SPDX-License-Identifier: GPL-3.0-or-later
#include "light.h"
#include <cmath>
#include <cstring>
#include <immintrin.h>
namespace light {
// Two tables: light of each of the 256 steps, in parts of PQ's 10000 nits, and PQ of such light. The second is asked with the upper bits of the
// number itself: 256 steps for each halving of the light, from 2^-24 on
alignas(32) static float straight[256]; alignas(32) static int32_t curved[24 * 256 + 1];
constexpr uint32_t kFirst = (127 - 24) << 23;
static double pq(double l) { const double p = std::pow(l, .1593017578125); return std::pow((.8359375 + 18.8515625 * p) / (1 + 18.6875 * p), 78.84375); }
void white(int nits) {
    for (int i = 0; i < 256; ++i) straight[i] = float(std::pow(i / 255., 2.2) * nits / 10000);
    for (int i = 1; i <= 24 * 256; ++i) { const uint32_t b = kFirst + ((uint32_t(i - 1) << 15) | 1u << 14); float f; std::memcpy(&f, &b, 4); curved[i] = int32_t(std::lround(pq(f) * 1023)); } curved[0] = 0;
}
#define WIDE __attribute__((target("avx2,fma"), always_inline)) static inline
WIDE __m256 row(__m256 r, __m256 g, __m256 b, float x, float y, float z) { return _mm256_fmadd_ps(r, _mm256_set1_ps(x), _mm256_fmadd_ps(g, _mm256_set1_ps(y), _mm256_mul_ps(b, _mm256_set1_ps(z)))); }
WIDE __m256i code(__m256 l) { const __m256i i = _mm256_sub_epi32(_mm256_srli_epi32(_mm256_castps_si256(l), 15), _mm256_set1_epi32(int(kFirst >> 15) - 1)); return _mm256_i32gather_epi32(curved, _mm256_min_epi32(_mm256_max_epi32(i, _mm256_setzero_si256()), _mm256_set1_epi32(24 * 256)), 4); }
__attribute__((target("avx2,fma"))) void turn(const uint32_t *from, uint32_t *to, int n) {
    const __m256i low = _mm256_set1_epi32(255), solid = _mm256_set1_epi32(int(0xc0000000u));
    __m256i before = _mm256_set1_epi32(0), was = solid;      // (black to begin with)
    for (int i = 0; i < n; i += 8) {
        const __m256i p = _mm256_loadu_si256(reinterpret_cast<const __m256i *>(from + i)); const __m256i same = _mm256_cmpeq_epi32(p, before);
        if (_mm256_movemask_epi8(same) != -1) {
            const __m256 r = _mm256_i32gather_ps(straight, _mm256_and_si256(_mm256_srli_epi32(p, 16), low), 4), g = _mm256_i32gather_ps(straight, _mm256_and_si256(_mm256_srli_epi32(p, 8), low), 4), b = _mm256_i32gather_ps(straight, _mm256_and_si256(p, low), 4);
            const __m256i R = code(row(r, g, b, .627404f, .329283f, .043313f)), G = code(row(r, g, b, .069097f, .919540f, .011363f)), B = code(row(r, g, b, .016391f, .088013f, .895596f));
            was = _mm256_or_si256(_mm256_or_si256(solid, _mm256_slli_epi32(R, 20)), _mm256_or_si256(_mm256_slli_epi32(G, 10), B)); before = p;
        }
        _mm256_storeu_si256(reinterpret_cast<__m256i *>(to + i), was);
    }
}
}
