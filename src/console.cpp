// SPDX-License-Identifier: GPL-3.0-or-later
// The tile and the message with a button are done as in YT Music for PS5 (fynnnnnnn/homebrew, GPL-3.0), after miami-ytradio and BrowserPS5.
#include "console.h"
#include "words.h"
#include "game.h"

#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iterator>
#include <mutex>

#include <sys/stat.h>
#include <unistd.h>
#if !defined(PS5_HOST_REFERENCE)
#include <ps5/kernel.h>
#include <ps5/nid.h>
#endif

#include "../vendor/veyamux/app/media/net.h"
#include "../vendor/veyamux/app/retro.h"
#include "../vendor/veyamux/external/tinygltf/json.hpp"

namespace music::console {
using J = nlohmann::json; using vey::logLine;
static std::string message(const std::string &title, const std::string &text, int port) {
    const std::string own = "http://127.0.0.1:" + std::to_string(port), link = "pscontrolcenter:main?target=action-card&type=ActionCardWebBrowser&mode=selected&anchor=" + vey::net::escape("{\"vertical\":\"center\",\"horizontal\":\"center\"}") +
        "&param=" + vey::net::escape(J{ { "url", own + "/?beside=1" }, { "userAgent", "" }, { "enableSplitScreen", true }, { "enablePinP", true } }.dump());
    const J icon = { { "type", "Url" }, { "parameters", { { "url", own + "/icon.png" } } } }; char when[40]; const time_t now = time(nullptr); tm t{}; gmtime_r(&now, &t); strftime(when, sizeof(when), "%Y-%m-%dT%H:%M:%S.000Z", &t);
    return J{ { "rawData", { { "viewTemplateType", "InteractiveToastTemplateB" }, { "channelType", "Downloads" }, { "useCaseId", "IDC" }, { "toastOverwriteType", "Always" }, { "isImmediate", true }, { "priority", 100 },
        { "viewData", { { "icon", icon }, { "message", { { "body", title } } }, { "subMessage", { { "body", text } } }, { "actions", J::array({ { { "actionName", speak::say("open") }, { "actionType", "DeepLink" }, { "defaultFocus", true }, { "parameters", { { "actionUrl", link } } } } }) } } },
        { "platformViews", { { "previewDisabled", { { "viewData", { { "icon", icon }, { "message", { { "body", title } } } } } } } } } } }, { "createdDateTime", when }, { "localNotificationId", std::to_string(static_cast<long long>(now)) } }.dump();
}
static std::string about(int port) {                    // param.json of the tile
    return J{ { "applicationCategoryType", 65536 } /* Media, not Games: as Payload Manager's */, { "titleId", "YTNE00005" }, { "deeplinkUri", "http://127.0.0.1:" + std::to_string(port) + "/" }, { "localizedParameters", { { "defaultLanguage", "en-US" }, { "en-US", { { "titleName", "yTUNE5" } } }, { "da-DK", { { "titleName", "yTUNE5" } } } } } }.dump();
}
#if defined(PS5_HOST_REFERENCE)
int language() { const char *l = std::getenv("VEYM_LANG"); return l ? std::atoi(l) : 0; }
void say(const std::string &t) { logLine("console: %s", t.c_str()); }
bool offer(const std::string &title, const std::string &text, int port) { logLine("console: %s: %s (%zu)", title.c_str(), text.c_str(), message(title, text, port).size()); return true; }
bool openPage(const std::string &) { return false; }
static bool there = false;
bool uninstall(const char *id, std::string &) { logLine("console: %s is uninstalled", id); return true; }
bool tile() { return there; } bool tileTakesAll() { return true; } bool addTile(int port, std::string &) { there = !about(port).empty(); return true; } bool removeTile(std::string &) { there = false; return true; } bool keepTile(int port, std::string &why) { return addTile(port, why); }
#else
struct Request { char head[45], text[3075]; };
extern "C" {
int sceKernelSendNotificationRequest(int, Request *, size_t, int);
int sceKernelLoadStartModule(const char *, size_t, const void *, uint32_t, void *, int *);
int sceSystemServiceParamGetInt(int, int *);
int sceUserServiceInitialize(void *);
int sceAppInstUtilInitialize(void);
int sceAppInstUtilTerminate(void);
int sceAppInstUtilAppInstallAll(void *);
}
int language() {                                       // the console's numbers: ja en fr es de it nl pt ru ko zh-Hant zh-Hans fi sv da no pl pt-BR en-GB tr es-419 ar fr-CA cs hu el ro th vi id
    static const signed char ours[] = { 19, 0, 4, 3, 2, 8, 9, 10, 7, 20, 22, 21, 12, 5, 1, 6, 13, 11, 0, 17, 3, 26, 4, 14, 15, 18, 16, 23, 24, 25 }; int v = -1; return sceSystemServiceParamGetInt(1, &v) == 0 && v >= 0 && v < int(sizeof(ours)) ? ours[v] : 0;
}
void say(const std::string &t) { Request r{}; std::snprintf(r.text, 1024, "%s", t.c_str()); sceKernelSendNotificationRequest(0, &r, sizeof(r), 0); }
// looked up while running, so that a firmware without it still starts the program
static intptr_t function(const char *lib, const char *name) { uint32_t h = 0; if (kernel_dynlib_handle(getpid(), lib, &h) || !h) return 0; intptr_t f = kernel_dynlib_dlsym(getpid(), h, name); char nid[12] = {}; if (!f && nid_encode(name, nid)) f = kernel_dynlib_resolve(getpid(), h, nid); return f; }
bool offer(const std::string &title, const std::string &text, int port) {
    static const auto send = [] { for (const char *d : { "/system/common/lib/", "/system/priv/lib/", "/system_ex/common_ex/lib/" }) { sceKernelLoadStartModule((std::string(d) + "libSceNotification.sprx").c_str(), 0, nullptr, 0, nullptr, nullptr); if (const intptr_t f = function("libSceNotification.sprx", "sceNotificationSend")) return reinterpret_cast<int (*)(int, bool, const char *)>(f); } return static_cast<int (*)(int, bool, const char *)>(nullptr); }();
    const int rc = send ? send(0xfe, true, message(title, text, port).c_str()) : -1; logLine("console: the message with a button: %08x", unsigned(rc)); return rc >= 0;
}
bool openPage(const std::string &url) { sceUserServiceInitialize(nullptr); const auto f = reinterpret_cast<int (*)(const char *, void *)>(function("libSceSystemService.sprx", "sceSystemServiceLaunchWebBrowser")); const int rc = f ? f(url.c_str(), nullptr) : -1; logLine("console: the browser: %08x", unsigned(rc)); return rc >= 0; }

static std::mutex work;
static const char kId[] = "YTNE00005", kPlace[] = "/user/app/YTNE00005/sce_sys", kMark[] = "/data/ytune5/tile", kNo[] = "/data/ytune5/no-tile";
using One = int (*)(const char *, const char *, void *);           // gone on 14.40
static One one() { static const One f = reinterpret_cast<One>(function("libSceAppInstUtil.sprx", "sceAppInstUtilAppInstallTitleDir")); return f; }
bool tileTakesAll() { return !one(); }
bool tile() { struct stat s; return stat((std::string(kPlace) + "/param.json").c_str(), &s) == 0 && stat(kMark, &s) == 0; }
static std::string get(const std::string &file) { std::ifstream f(file, std::ios::binary); return { std::istreambuf_iterator<char>(f), {} }; }
static bool put(const std::string &file, const std::string &what) { std::ofstream f(file, std::ios::binary); f << what; return bool(f.flush()); }
static bool said(const char *what, int rc, std::string &why) { logLine("console: %s: %08x", what, unsigned(rc)); if (rc) { char t[96]; std::snprintf(t, sizeof(t), "%s: %08x", what, unsigned(rc)); why = t; } return rc == 0; }
bool addTile(int port, std::string &why) {
    std::lock_guard l(work); unlink(kNo); if (tile() && get(std::string(kPlace) + "/param.json") == about(port) && get(std::string(kPlace) + "/icon0.png") == icon) { game::pictures(kPlace); return true; }
    mkdir("/user/app/YTNE00005", 0755); mkdir(kPlace, 0755); if (!put(std::string(kPlace) + "/param.json", about(port)) || !put(std::string(kPlace) + "/icon0.png", icon) || !game::pictures(kPlace)) { why = "cannot write to /user/app"; return false; }
    if (!said("sceAppInstUtilInitialize", sceAppInstUtilInitialize(), why)) return false;
    const int rc = one() ? one()(kId, "/user/app/", nullptr) : sceAppInstUtilAppInstallAll(nullptr); sceAppInstUtilTerminate(); return said(one() ? "sceAppInstUtilAppInstallTitleDir" : "sceAppInstUtilAppInstallAll", rc, why) && put(kMark, "1");
}
bool uninstall(const char *id, std::string &why) {      // (only ever one of our own two)
    const auto gone = reinterpret_cast<int (*)(const char *, int *)>(function("libSceAppInstUtil.sprx", "sceAppInstUtilAppUnInstall")); if (!gone) { why = "sceAppInstUtilAppUnInstall is missing"; return false; }
    if (!said("sceAppInstUtilInitialize", sceAppInstUtilInitialize(), why)) return false;
    int more = 0; const int rc = gone(id, &more); sceAppInstUtilTerminate(); return said("sceAppInstUtilAppUnInstall", rc, why);
}
bool removeTile(std::string &why) {
    std::lock_guard l(work); struct stat s; put(kNo, "1"); if (stat(kPlace, &s) != 0) { unlink(kMark); return true; }
    if (!uninstall(kId, why)) return false;
    unlink(kMark); return true;
}
bool keepTile(int port, std::string &why) {
    struct stat s; if (stat(kNo, &s) == 0) return true;
    if (stat(kMark, &s) == 0 && stat((std::string(kPlace) + "/param.json").c_str(), &s) != 0) { logLine("console: the tile was deleted on the home screen, and stays away"); put(kNo, "1"); unlink(kMark); return true; }
    const bool ok = addTile(port, why); logLine("console: the tile under Media: %s", ok ? "there" : why.c_str()); return ok;
}
#endif
}
