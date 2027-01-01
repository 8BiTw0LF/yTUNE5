// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <mutex>

#include "../shell/host.hpp"
#include "out.h"

namespace music {
class ShellOut : public Out {
public:
    void look(int pid, bool settled); void leave(); bool gone() { std::lock_guard l(m_); return again_; } bool ready() { std::lock_guard l(m_); return usable_; }
    bool write(const int16_t *pcm, size_t frames) override; size_t unheard() override; void flush() override; void hold() override; void rest() override; int pressed() override; std::string state() override;

private:
    void drop(); double level();
    shell::Host host_; std::mutex m_; bool usable_ = false, started_ = false, lost_ = false, again_ = false; int pid_ = 0, tried_ = 0, fd_ = -1, failed_ = 0, presses_ = 0, again2_ = 0; unsigned turn_ = 0; double level_ = 0, at_ = 0, asked_ = 0, when_ = 0; std::string info_;
};
}
