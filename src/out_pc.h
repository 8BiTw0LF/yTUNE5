// SPDX-License-Identifier: GPL-3.0-or-later
// For tests on a PC: takes the sound at the pace it would be heard (VEYM_SPEED times as fast), and writes it to VEYM_PCM.
#pragma once
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>
#include "out.h"
namespace music {
class PcOut : public Out {
public:
    PcOut() { if (const char *s = std::getenv("VEYM_SPEED")) speed_ = std::atof(s); if (const char *f = std::getenv("VEYM_PCM")) file_ = std::fopen(f, "wb"); }
    bool write(const int16_t *pcm, size_t n) override { for (;;) { { std::lock_guard l(m_); if (level() + double(n) < 24000) { level_ += double(n); if (file_) { std::fwrite(pcm, 4, n, file_); std::fflush(file_); } return true; } } std::this_thread::sleep_for(std::chrono::milliseconds(2)); } }
    size_t unheard() override { std::lock_guard l(m_); return size_t(level()); }
    void flush() override { std::lock_guard l(m_); level_ = 0; } void hold() override { flush(); } void rest() override { flush(); } std::string state() override { return "PC"; }
private:
    double level() { const auto t = std::chrono::steady_clock::now(); level_ = std::max(0., level_ - std::chrono::duration<double>(t - at_).count() * 48000 * speed_); at_ = t; return level_; }
    std::mutex m_; double level_ = 0, speed_ = 1; std::chrono::steady_clock::time_point at_ = std::chrono::steady_clock::now(); std::FILE *file_ = nullptr;
};
}
