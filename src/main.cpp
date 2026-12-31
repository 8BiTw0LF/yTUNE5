// SPDX-License-Identifier: GPL-3.0-or-later
// yTUNE5: starts everything, and ends when a newer copy is loaded.
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <mutex>
#include <thread>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../vendor/veyamux/app/media/net.h"
#include "../vendor/veyamux/app/retro.h"
#include "api.h"
#include "console.h"
#if defined(PS5_HOST_REFERENCE)
#include "out_pc.h"
#else
#include <ps5/kernel.h>
#include <sys/syscall.h>
#include "../card/hook.h"
#include "out_ps5.h"
#endif

extern const unsigned char kCertificates[]; extern const unsigned long kCertificatesSize;
using vey::logLine;
namespace {
constexpr int kControl = 8961;                         // UDP, only from this console
#if defined(PS5_HOST_REFERENCE)
std::string folder() { const char *f = std::getenv("VEYM_DATA"); return f ? f : "/tmp/ytune5"; }
#else
std::string folder() { return "/data/ytune5"; }
#endif
std::mutex logM; std::string logFile;
bool danish() { return music::console::language() == 1; }
int control() { const int s = socket(AF_INET, SOCK_DGRAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(kControl); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); if (s >= 0 && bind(s, reinterpret_cast<sockaddr *>(&a), sizeof(a)) == 0) return s; if (s >= 0) close(s); return -1; }
int alone() {                                          // the newest copy counts: the one before it is asked to leave
    int s = control(); const int to = socket(AF_INET, SOCK_DGRAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(kControl); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    for (int i = 0; i < 100 && s < 0; ++i) { if (i % 25 == 0) sendto(to, "leave", 5, 0, reinterpret_cast<sockaddr *>(&a), sizeof(a)); usleep(100000); s = control(); }
    close(to); return s;
}
}  // namespace

void vey::logLine(const char *format, ...) {
    char text[1400]; va_list a; va_start(a, format); std::vsnprintf(text, sizeof(text), format, a); va_end(a); std::lock_guard l(logM); if (logFile.empty()) return;
    struct stat s; if (stat(logFile.c_str(), &s) == 0 && s.st_size > 1 << 20) std::rename(logFile.c_str(), (logFile + ".old").c_str());
    if (std::FILE *f = std::fopen(logFile.c_str(), "a")) { const time_t now = time(nullptr); tm t{}; localtime_r(&now, &t); std::fprintf(f, "%02d:%02d:%02d %s\n", t.tm_hour, t.tm_min, t.tm_sec, text); std::fclose(f); }
}

#if !defined(PS5_HOST_REFERENCE)
static music::ShellOut *out; static music::Api *api; static bool cardOn = false, told = false;
static void hookSays(const char *line) { logLine("card: %s", line); }
static void hookShows(const char *line) { music::console::say(line); }
static void tell(int what) {
    using music::console::say; const bool da = danish(); if (what == CARD_READY) cardOn = true; else if (what == CARD_FAILED || what == CARD_GAVE_UP) { cardOn = false; say(da ? "yTUNE5: musik-kortet kunne ikke sættes ind. Appen virker stadig." : "yTUNE5: the music card could not be put in. The app still works."); }
    // The menus went down soon after our sound came in: the entry in the console's own menu is the most daring part of it, and is taken out again if it was asked for
    static time_t ready = 0; if (what == CARD_READY) ready = time(nullptr); else if (what == CARD_CRASHED && told && ready && time(nullptr) - ready < 180) { logLine("card: the menus went down soon after the sound came in"); unlink("/data/ytune5/entry"); }
}
static void every(int pid, int settled) {
    out->look(pid, settled != 0); if (told || !settled || !pid) return;
    told = true; if (!out->ready()) music::console::say(danish() ? "yTUNE5: ingen lyd. Se loggen i /data/ytune5." : "yTUNE5: no sound. See the log in /data/ytune5.");
    std::thread([on = cardOn] {                        // (adding a tile can take a while, and the card is looked after here)
        const bool da = danish(); std::string why; if (!music::console::keepTile(music::kPort, why)) music::console::say((da ? "yTUNE5: flisen kunne ikke tilføjes: " : "yTUNE5: the tile could not be added: ") + why);
        const std::string text = (on ? da ? "Klar under Medier og i musik-kortet. Mobil: " : "Ready under Media and in the music card. Phone: " : da ? "Klar under Medier. Mobil: " : "Ready under Media. Phone: ") + api->address() + (da ? "  Kode: " : "  Code: ") + api->key();
        if (!music::console::offer("yTUNE5", text, music::kPort)) music::console::say("yTUNE5: " + text);
    }).detach();
}
static void spotifyLeaves() {                          // Spotify's card stands in the same place: it is asked to stop, in the way it knows
    struct stat s; if (stat("/data/spotify-card/running", &s) != 0) return;
    std::ifstream f("/data/spotify-card/running"); long pid = 0; f >> pid; if (pid <= 1 || kill(pid_t(pid), 0) != 0) return;
    logLine("card: the Spotify card is asked to stop"); std::ofstream("/data/spotify-card/stop").flush(); for (int i = 0; i < 50 && kill(pid_t(pid), 0) == 0; ++i) usleep(200000); unlink("/data/spotify-card/stop");
}
#endif

int main() {
    signal(SIGPIPE, SIG_IGN);
#if !defined(PS5_HOST_REFERENCE)
    syscall(SYS_thr_set_name, -1, "yTUNE5.elf");
#endif
    const std::string at = folder(); mkdir(at.c_str(), 0777); const int only = alone();
    if (only < 0) { music::console::say(danish() ? "yTUNE5: en anden kopi svarer ikke. Genstart konsollen." : "yTUNE5: another copy does not answer. Restart the console."); return 1; }
    std::rename((at + "/log.txt").c_str(), (at + "/log.before.txt").c_str()); logFile = at + "/log.txt";
#if !defined(PS5_HOST_REFERENCE)
    logLine("yTUNE5 %s, firmware %08x", music::kVersion, unsigned(kernel_get_fw_version()));
#endif
    { std::ofstream f(at + "/cacert.pem", std::ios::binary); f.write(reinterpret_cast<const char *>(kCertificates), long(kCertificatesSize)); } vey::net::start(at + "/cacert.pem");
    int door = -1; for (int i = 0; i < 50 && door < 0; ++i) { door = music::web::open(music::kPort); if (door < 0) usleep(100000); }
    if (door < 0) { music::console::say("yTUNE5: port 8960 is taken"); return 2; }

    static music::Service service; service.begin(at + "/youtube", music::console::language());
#if defined(PS5_HOST_REFERENCE)
    static music::PcOut sound; music::Out &to = sound;
#else
    static music::ShellOut sound; music::Out &to = sound; out = &sound;
#endif
    static music::Player player(service, to, at + "/queue.json"); static music::Api interface(service, player, to, at);
    std::thread([only] { char b[8]; for (;;) { const ssize_t n = recv(only, b, sizeof(b), 0); if (n == 5 && std::memcmp(b, "leave", 5) == 0) { logLine("a newer copy takes over"); player.keep();
#if !defined(PS5_HOST_REFERENCE)
        sound.leave();
#endif
        _exit(0); } if (n < 0) usleep(100000); } }).detach();
    std::thread([] { interface.warm(); }).detach();
#if !defined(PS5_HOST_REFERENCE)
    api = &interface; std::thread([] { spotifyLeaves(); card_run(hookSays, hookShows, tell, every); }).detach();
#endif
    music::web::serve(door, [](const music::web::Ask &q) { return interface.answer(q); });
    return 3;
}
