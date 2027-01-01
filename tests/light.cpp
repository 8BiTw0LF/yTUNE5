// The colours of app/light.cpp against the sums done slowly, and how long a whole picture takes.
#include "../app/light.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
static double pq(double n) { const double l = std::pow(n / 10000, .1593017578125); return std::pow((.8359375 + 18.8515625 * l) / (1 + 18.6875 * l), 78.84375) * 1023; }
int main() {
    int failed = 0; const auto ok = [&](const char *what, bool yes, double v) { std::printf("%s %s (%.2f)\n", yes ? "ok  " : "FAIL", what, v); failed += !yes; };
    std::vector<uint32_t> in(1920 * 1080), out(in.size()); std::srand(7); for (size_t i = 0; i < in.size(); ++i) in[i] = i < 256 ? uint32_t(i * 0x10101) : i % 9 ? uint32_t(std::rand()) & 0xffffff : in[i - 1];
    for (const int white : { 200, 300, 400 }) {
        light::white(white); light::turn(in.data(), out.data(), int(in.size())); double worst = 0; int grey = 0;
        for (size_t i = 0; i < 300000; ++i) {
            double c[3]; for (int k = 0; k < 3; ++k) c[k] = std::pow((in[i] >> (16 - 8 * k) & 255) / 255., 2.2) * white; const double w[3] = { .627404 * c[0] + .329283 * c[1] + .043313 * c[2], .069097 * c[0] + .919540 * c[1] + .011363 * c[2], .016391 * c[0] + .088013 * c[1] + .895596 * c[2] };
            for (int k = 0; k < 3; ++k) worst = std::max(worst, std::fabs((out[i] >> (20 - 10 * k) & 1023) - (w[k] > 0 ? pq(w[k]) : 0))); if (i < 256) { const int r = out[i] >> 20 & 1023, b = out[i] & 1023, g = out[i] >> 10 & 1023; grey = std::max(grey, std::max(std::abs(r - g), std::abs(b - g))); }
        }
        ok("colours are right within a step of 1023", worst <= 1, worst); ok("grey stays grey", grey <= 1, grey);
    }
    ok("black is black", (out[0] & 0x3fffffff) == 0, 0); int down = 0; for (int i = 1; i < 256; ++i) down += (out[i] & 1023) < (out[i - 1] & 1023); ok("brighter is brighter", down == 0, down);
    const auto a = std::chrono::steady_clock::now(); for (int i = 0; i < 20; ++i) light::turn(in.data(), out.data(), int(in.size())); std::printf("a whole picture of noise: %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count() / 20);
    std::printf(failed ? "FAILED %d\n" : "all well\n", failed); return failed != 0;
}
