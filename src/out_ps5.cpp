// SPDX-License-Identifier: GPL-3.0-or-later
// The console mutes what a payload in the background plays, but not SceShellUI, where the menus' own sounds come from. So a small helper in
// there (shell/worker.cpp) plays what it gets over a local connection, and the music goes on over any game. After YT Music for PS5.
#include "out_ps5.h"

#include <algorithm>
#include <chrono>
#include <cstring>

#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../card/hook.h"
#include "../vendor/veyamux/app/retro.h"

namespace music {
using vey::logLine; using Clock = std::chrono::steady_clock;
namespace { double clockNow() { return std::chrono::duration<double>(Clock::now().time_since_epoch()).count(); } constexpr double kFull = 24000 + 2 * 32768 / 4; }       // half a second in the helper, and what the connection holds

void ShellOut::look(int pid, bool settled) {            // from the one thread that touches SceShellUI
    if (pid > 0 && pid == pid_) return;
    if (pid_ && !lost_) { logLine("sound: SceShellUI is another one now"); lost_ = true; std::lock_guard l(m_); usable_ = false; drop(); }
    if (pid <= 0 || !settled || tried_ == pid) return;
    const int lock = card_lock(); if (lock < 0) return;    // (it is tried again)
    tried_ = pid; std::string info; struct stat s; const bool entry = stat("/data/ytune5/entry", &s) == 0; const bool ok = host_.start(info, entry); card_unlock(lock);
    std::lock_guard l(m_); again_ = lost_ && !ok; usable_ = ok; lost_ = false; pid_ = pid; started_ = false; info_ = info; presses_ = 0; again2_ = 0; logLine("sound: %s (%s)", ok ? "ready" : "FAILED", info.c_str()); when_ = clockNow();
}
void ShellOut::drop() { if (fd_ >= 0) ::close(fd_); fd_ = -1; level_ = 0; at_ = clockNow(); }
double ShellOut::level() { const double t = clockNow(); level_ = std::max(0., level_ - (t - at_) * 48000); at_ = t; return level_; }

bool ShellOut::write(const int16_t *pcm, size_t frames) {
    int fd; unsigned turn; bool begin;
    { std::lock_guard l(m_); if (!usable_) return false; turn = turn_; begin = !started_; if (begin) { host_.command(shell::Pcm, shell::Source); started_ = true; drop(); } }
    if (begin) for (int i = 0; i < 60; ++i) {           // the helper looks for commands every 100 ms, and a new source takes up to 3 s. Nobody else waits for that
        usleep(100000); std::lock_guard l(m_); if (turn != turn_ || !usable_) return false;
        shell::Status s; if (i < 2 || !host_.status(s) || s.action != shell::Pcm || !s.playing) continue;
        if ((fd_ = host_.connect_pcm()) >= 0) break;
    }
    { std::lock_guard l(m_); if (turn != turn_) return false; if (fd_ < 0) fd_ = host_.connect_pcm(); fd = fd_; }
    const char *p = reinterpret_cast<const char *>(pcm); size_t n = frames * 4; bool ok = fd >= 0;
    while (ok && n) { const ssize_t k = send(fd, p, n, MSG_NOSIGNAL); if (k <= 0) ok = false; else { p += k; n -= size_t(k); } }      // (a full buffer sets the pace)
    std::lock_guard l(m_); if (ok && fd == fd_) { failed_ = 0; level_ = std::min(kFull, level() + double(frames)); return true; }
    if (fd == fd_) { drop(); if (++failed_ >= 3) { shell::Status s; if (host_.status(s)) logLine("sound: once more (open %08x output %08x)", unsigned(s.rc_open), unsigned(s.rc_output)); else logLine("sound: the helper does not answer"); started_ = false; failed_ = 0; } }
    return false;
}
size_t ShellOut::unheard() { std::lock_guard l(m_); return fd_ >= 0 ? size_t(level()) : 0; }
void ShellOut::flush() { std::lock_guard l(m_); if (fd_ >= 0) { shutdown(fd_, SHUT_RDWR); drop(); } }        // (a new connection makes the helper throw away the old sound)
void ShellOut::hold() { std::lock_guard l(m_); ++turn_; drop(); if (usable_ && started_) { host_.command(shell::Hold, shell::Source); started_ = false; } }
void ShellOut::rest() { std::lock_guard l(m_); ++turn_; drop(); if (usable_) { host_.command(shell::Stop, shell::Source); started_ = false; } }
int ShellOut::pressed() {
    std::lock_guard l(m_); const double t = clockNow(); if (!usable_ || t - asked_ < .4) return 0;
    asked_ = t; shell::Status s; if (!host_.status(s)) return 0;
    if (s.src_again > again2_) { again2_ = s.src_again; if (again2_ < 6) logLine("sound: the silent source stopped by itself; the music goes on"); }
    if (s.presses == presses_) return 0;
    presses_ = s.presses; logLine("sound: the console %s", s.pressed < 0 ? "paused" : "went on"); if (s.pressed < 0) started_ = false; return s.pressed;
}
std::string ShellOut::state() { std::lock_guard l(m_); shell::Status s; const bool a = usable_ && host_.status(s); return std::string(usable_ ? "ready" : lost_ || !pid_ ? "waiting" : "failed") + (info_.empty() ? "" : ", " + info_) + (a ? ", menu entry " + std::string(s.entry ? "yes" : "no") + ", dry " + std::to_string(s.underruns) : ""); }
void ShellOut::leave() { { std::lock_guard l(m_); drop(); if (!usable_) return; usable_ = false; host_.command(shell::Stop, shell::Direct); } usleep(700000); }      // (time to close before the heartbeat ends)
}
