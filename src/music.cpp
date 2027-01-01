// SPDX-License-Identifier: GPL-3.0-or-later
#include "music.h"
#include "words.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <sys/stat.h>

#include "../vendor/veyamux/app/media/hls.h"
#include "../vendor/veyamux/app/retro.h"
#include "../vendor/veyamux/app/tube/sabr.h"
#include "../vendor/veyamux/external/tinygltf/json.hpp"

namespace music {
using J = nlohmann::json;
using vey::logLine;
namespace net = vey::net;
namespace {
enum { Tv, Vision, OldTv, Web, Phone };
constexpr size_t kMost = 2000;                         // songs of one list
const J &none() { static const J j; return j; }
const J &at(const J &j, const char *key) { if (!j.is_object()) return none(); const auto i = j.find(key); return i == j.end() ? none() : *i; }
const J &at(const J &j, std::initializer_list<const char *> way) { const J *p = &j; for (const char *k : way) p = &at(*p, k); return *p; }
std::string str(const J &j, const char *key) { const J &v = at(j, key); return v.is_string() ? v.get<std::string>() : std::string(); }
int num(const J &j, const char *key) { const J &v = at(j, key); return v.is_number() ? int(v.get<double>()) : 0; }
std::string words(const J &j) {
    if (j.is_string()) return j.get<std::string>();
    std::string s = str(j, "simpleText"); if (!s.empty()) return s;
    if (const J &r = at(j, "runs"); r.is_array()) for (const J &x : r) s += str(x, "text");
    return s;
}
bool starts(const std::string &s, const char *with) { return s.compare(0, std::strlen(with), with) == 0; }
bool isSong(const std::string &id) { return id.size() == 11 && id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos; }
bool isId(const std::string &id) { return !id.empty() && id.size() < 160 && id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos; }
bool isLength(const std::string &s) { return s.size() >= 4 && s.find(':') != std::string::npos && s.find_first_not_of("0123456789:") == std::string::npos; }
const std::string kDot = " \xe2\x80\xa2 ";
std::string text(const std::string &s) { return J(s).dump(-1, ' ', false, J::error_handler_t::replace); }

using Hits = std::vector<std::pair<std::string, const J *>>;
void gather(const J &j, std::initializer_list<const char *> names, Hits &out, int depth = 0) {
    if (depth > 60 || out.size() > 5000 || !j.is_structured()) return;
    if (j.is_array()) { for (const J &x : j) gather(x, names, out, depth + 1); return; }
    for (auto i = j.begin(); i != j.end(); ++i) {
        if (i->is_object() && std::any_of(names.begin(), names.end(), [&](const char *n) { return i.key() == n; })) out.push_back({ i.key(), &*i }); else gather(*i, names, out, depth + 1);
    }
}
Hits all(const J &j, std::initializer_list<const char *> names) { Hits h; gather(j, names, h); return h; }
const J &first(const J &j, const char *name) { const Hits h = all(j, { name }); return h.empty() ? none() : *h[0].second; }
std::string further(const J &j) {
    for (const auto &h : all(j, { "nextContinuationData" })) if (const std::string t = str(*h.second, "continuation"); !t.empty()) return t;
    for (const auto &h : all(j, { "continuationItemRenderer" })) if (const std::string t = str(first(*h.second, "continuationCommand"), "token"); !t.empty()) return t;
    return {};
}
std::string pictureOf(const J &holder) {               // the largest one
    std::string best; int wide = -1;
    for (const char *key : { "thumbnail", "thumbnailRenderer", "tileHeaderRenderer" }) {
        const J *from = &at(holder, key); if (!from->is_object()) from = &first(holder, key);
        const J *list = &at(*from, "thumbnails"); if (!list->is_array()) { const J &t = first(*from, "thumbnail"); list = &at(t, "thumbnails"); if (!list->is_array()) list = &at(first(t, "thumbnail"), "thumbnails"); }
        if (list->is_array()) for (const J &t : *list) { std::string u = str(t, "url"); if (starts(u, "//")) u = "https:" + u; if (starts(u, "https://") && num(t, "width") > wide) { best = u; wide = num(t, "width"); } }
        if (!best.empty()) break;
    }
    return best;
}

void whither(const J &go, Tile &t) {                   // what choosing it does
    if (const J &b = at(go, "browseEndpoint"); b.is_object()) {
        const std::string id = str(b, "browseId");
        if (starts(id, "MPRE")) { t.kind = "album"; t.id = id; } else if (starts(id, "VL")) { t.kind = "list"; t.id = id.substr(2); }
        else if (starts(id, "UC")) { t.kind = "artist"; t.id = id; } else if (starts(id, "MPLAUC")) { t.kind = "artist"; t.id = id.substr(4); }
    } else if (const J &w = at(go, "watchEndpoint"); w.is_object()) { t.id = str(w, "videoId"); t.kind = isSong(t.id) ? "song" : ""; }
    else if (const J &p = at(go, "watchPlaylistEndpoint"); p.is_object()) { t.id = str(p, "playlistId"); t.kind = "list"; }
    if (!isId(t.id)) t.kind.clear();
}
bool isMusic(const J &go) {                            // YouTube Music also has people's own videos and podcasts in its rows
    const std::string type = str(at(go, { "watchEndpoint", "watchEndpointMusicSupportedConfigs", "watchEndpointMusicConfig" }), "musicVideoType");
    return type.empty() || type == "MUSIC_VIDEO_TYPE_ATV" || type == "MUSIC_VIDEO_TYPE_OMV" || type == "MUSIC_VIDEO_TYPE_OFFICIAL_SOURCE_MUSIC";
}
Tile card(const J &j) {                                // a square with a picture
    Tile t; const J &go = at(j, "navigationEndpoint"); whither(go, t); if (t.kind == "song" && !isMusic(go)) return {};
    t.title = words(at(j, "title")); t.detail = words(at(j, "subtitle")); t.picture = pictureOf(j); return t;
}
Tile line(const J &j, bool inList) {                   // a line with columns. inList: the user's own list keeps all that is in it
    Tile t; const J &play = at(j, { "overlay", "musicItemThumbnailOverlayRenderer", "content", "musicPlayButtonRenderer", "playNavigationEndpoint" }), &go = at(j, "navigationEndpoint");
    t.id = str(at(j, "playlistItemData"), "videoId"); if (t.id.empty()) t.id = str(at(play, "watchEndpoint"), "videoId");
    if (go.is_object()) whither(go, t); else t.kind = isSong(t.id) ? "song" : "";
    if (!inList && t.kind == "song" && (!isMusic(go) || !isMusic(play))) return {};
    const J &columns = at(j, "flexColumns"); const auto column = [&](size_t i) -> const J & { return columns.is_array() && i < columns.size() ? at(columns[i], { "musicResponsiveListItemFlexColumnRenderer", "text" }) : none(); };
    t.title = words(column(0));
    if (const J &runs = at(column(1), "runs"); runs.is_array()) for (const J &r : runs) { const std::string s = str(r, "text"); if (isLength(s)) t.length = s; else t.detail += s; }
    while (t.detail.size() >= kDot.size() && t.detail.compare(t.detail.size() - kDot.size(), kDot.size(), kDot) == 0) t.detail.erase(t.detail.size() - kDot.size());
    if (const J &fixed = at(j, "fixedColumns"); fixed.is_array() && !fixed.empty()) if (const std::string s = words(at(fixed[0], { "musicResponsiveListItemFixedColumnRenderer", "text" })); isLength(s)) t.length = s;
    t.picture = pictureOf(j); return t;
}
Tile tile(const J &j) {                                // the TV app's
    Tile t; const J &go = at(j, "onSelectCommand"); whither(go, t);
    if (str(j, "contentType") == "TILE_CONTENT_TYPE_PLAYLIST" && t.kind != "album") if (const std::string l = str(at(go, "watchEndpoint"), "playlistId"); isId(l)) { t.kind = "list"; t.id = l; }        // (the TV starts a mix at once; here it is opened as a list)
    if (t.kind == "song" && !isMusic(go)) return {};
    const J &meta = at(j, { "metadata", "tileMetadataRenderer" }); t.title = words(at(meta, "title"));
    if (const J &lines = at(meta, "lines"); lines.is_array()) for (size_t i = 0; i < lines.size() && (i == 0 || t.kind != "song"); ++i) if (const J &items = at(lines[i], { "lineRenderer", "items" }); items.is_array()) for (const J &x : items) { const std::string s = words(at(x, { "lineItemRenderer", "text" })); if (!s.empty() && s != "\xe2\x80\xa2") t.detail += (t.detail.empty() ? "" : kDot) + s; }
    t.length = words(at(first(at(j, "header"), "thumbnailOverlayTimeStatusRenderer"), "text")); if (!isLength(t.length)) t.length.clear();
    t.picture = pictureOf(at(j, "header")); return t;
}
void tilesOf(const J &j, std::vector<Tile> &out) {
    for (const auto &h : all(j, { "musicTwoRowItemRenderer", "musicResponsiveListItemRenderer", "tileRenderer", "adSlotRenderer", "promotedVideoRenderer" })) {
        Tile t = h.first == "musicTwoRowItemRenderer" ? card(*h.second) : h.first == "musicResponsiveListItemRenderer" ? line(*h.second, false) : h.first == "tileRenderer" ? tile(*h.second) : Tile();
        if (t.kind.empty() || t.title.empty() || std::any_of(out.begin(), out.end(), [&](const Tile &o) { return o.id == t.id; })) continue;
        t.picture = read::large(t.picture); out.push_back(std::move(t));
    }
}
Song song(const Tile &t) {
    std::string by = t.detail; if (const size_t p = by.find(kDot); p != std::string::npos) by.erase(p);       // "artist • album • year"
    return { t.id, t.title, by, t.picture.empty() ? "https://i.ytimg.com/vi/" + t.id + "/hqdefault.jpg" : t.picture, t.length };
}
std::string musicRoot() {
#if defined(PS5_HOST_REFERENCE)
    if (const char *t = std::getenv("VEYAMUX_TUBE")) return t;
#endif
    return "https://music.youtube.com";
}
double clockNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
}  // namespace

// ---- what the answers say

std::string read::large(const std::string &u) {        // Google's picture servers cut to any size that is asked for
    const size_t host = u.find("googleusercontent.com/"), other = u.find("ggpht.com/"), cut = u.rfind('=');
    if ((host != std::string::npos || other != std::string::npos) && cut != std::string::npos && cut > 20) return u.substr(0, cut) + "=w544-h544-l90-rj";
    return u;
}
std::vector<Shelf> read::shelves(const std::string &json) {
    std::vector<Shelf> out; const J j = J::parse(json, nullptr, false); if (!j.is_object()) return out;
    for (const auto &h : all(j, { "musicCarouselShelfRenderer", "musicShelfRenderer", "gridRenderer", "shelfRenderer", "musicPlaylistShelfRenderer", "musicCardShelfRenderer" })) {
        Shelf s; const J &j2 = *h.second; const J *head = &at(j2, "header"); if (!head->is_object()) head = &at(j2, "headerRenderer");
        if (head->is_object()) for (const J &x : *head) { s.title = words(at(x, "title")); if (s.title.empty()) s.title = words(at(first(x, "avatarLockupRenderer"), "title")); if (!s.title.empty()) break; }
        if (s.title.empty() && h.first != "musicCardShelfRenderer") s.title = words(at(j2, "title"));
        tilesOf(j2, s.tiles); if (!s.tiles.empty()) out.push_back(std::move(s));
    }
    if (out.empty()) { Shelf s; tilesOf(j, s.tiles); if (!s.tiles.empty()) out.push_back(std::move(s)); }
    return out;
}
std::vector<Song> read::songs(const std::string &json, bool album, List *about, std::string &more) {
    std::vector<Song> out; more.clear(); const J j = J::parse(json, nullptr, false); if (!j.is_object()) return out;
    std::string artist, cover;
    for (const auto &h : all(j, { "musicResponsiveHeaderRenderer", "musicDetailHeaderRenderer", "entityMetadataRenderer" })) {
        artist = words(at(*h.second, "straplineTextOne")); cover = large(pictureOf(*h.second)); if (about) { about->title = words(at(*h.second, "title")); about->picture = cover; } break;
    }
    // only the list itself, and not what is suggested below it
    const J *body = &first(j, album ? "musicShelfRenderer" : "musicPlaylistShelfRenderer"); if (!body->is_object()) body = &j;
    for (const auto &h : all(*body, { "musicResponsiveListItemRenderer", "tileRenderer" })) {
        Tile t = h.first == "tileRenderer" ? tile(*h.second) : line(*h.second, true); if (t.kind != "song" || t.title.empty()) continue;
        t.picture = large(t.picture); if (album) { if (!cover.empty()) t.picture = cover; if (t.detail.empty() || t.detail.find_first_of("0123456789") == 0) t.detail = artist; }
        out.push_back(song(t));
    }
    if (!album) more = further(*body);
    return out;
}
std::vector<Song> read::radio(const std::string &json, const std::string &but) {
    std::vector<Song> out; const J j = J::parse(json, nullptr, false); if (!j.is_object()) return out; std::set<std::string> seen{ but };
    for (const auto &h : all(j, { "playlistPanelVideoRenderer", "tileRenderer" })) {
        const J &x = *h.second; Tile t; if (h.first == "tileRenderer") { t = tile(x); if (t.kind != "song") continue; } else { if (!isMusic(at(x, "navigationEndpoint"))) continue; t = { "song", str(x, "videoId"), words(at(x, "title")), words(at(x, "longBylineText")), pictureOf(x), words(at(x, "lengthText")) }; }
        if (!isSong(t.id) || t.title.empty() || !seen.insert(t.id).second) continue;
        t.picture = large(t.picture); out.push_back(song(t));
    }
    return out;
}

// ---- asking

void Service::begin(const std::string &folder, int language) {
    { std::lock_guard l(m_); folder_ = folder; } language_ = language; mkdir(folder.c_str(), 0777); mkdir((folder + "/pictures").c_str(), 0777); load();
}
bool Service::signedIn() { std::lock_guard l(m_); return !refresh_.empty(); }
Service::Account Service::account() { std::lock_guard l(m_); Account a; a.in = !refresh_.empty(); a.busy = view_.busy && !a.in && view_.code.empty(); a.code = view_.code; a.address = view_.address; if (!a.in && view_.message && !a.busy && (view_.message == &vey::tr::tubeAway || view_.message == &vey::tr::mediaFailed)) a.message = speak::say(view_.message == &vey::tr::tubeAway ? "ytAway" : "signFailed"); return a; }

std::string Service::remix(const char *what, const std::string &fields, int &status) {
    static const char *const agent = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/138.0.0.0 Safari/537.36";
    net::Request r; r.url = musicRoot() + "/youtubei/v1/" + what + "?prettyPrint=false"; r.post = true; r.seconds = 15; r.stop = &quit_;
    r.headers = { "Content-Type: application/json", std::string("User-Agent: ") + agent, "Origin: https://music.youtube.com", "Referer: https://music.youtube.com/", "Cookie: SOCS=CAI" };
    r.body = std::string("{\"context\":{\"client\":{\"clientName\":\"WEB_REMIX\",\"clientVersion\":\"1.20260114.01.00\",\"hl\":\"") + speak::tongue().youtube + "\"}}," + fields + "}";
    const net::Reply a = net::fetch(r); status = a.status; if (!a.ok()) logLine("music: %s: %d", what, a.status); return a.ok() ? a.body : std::string();
}

std::vector<Shelf> Service::home(bool &whole) {      // whole: everything that was asked for was answered
    std::vector<Shelf> out; int status = 0; whole = true; const auto came = [&] { if (status == 0 || status == 401 || status == 403 || status == 429 || status >= 500) whole = false; }; const auto add = [&](std::vector<Shelf> more, size_t most) { for (Shelf &s : more) { if (out.size() >= most) return; if (s.title.empty()) s.title = speak::say("forYou"); if (std::none_of(out.begin(), out.end(), [&](const Shelf &o) { return o.title == s.title; })) out.push_back(std::move(s)); } };
    if (signedIn()) {
        Shelf mine; mine.id = "lists"; mine.title = speak::say("yourLists"); mine.tiles.push_back({ "list", "LM", speak::say("liked"), "", "", "" });
        for (Shelf &s : read::shelves(tv("\"browseId\":\"FEmusic_liked_playlists\"", status))) for (Tile &t : s.tiles) if (t.kind == "list" && t.id != "LM" && t.id != "WL") mine.tiles.push_back(std::move(t));
        came(); out.push_back(std::move(mine));
        Shelf albums; albums.id = "albums"; albums.title = speak::say("yourAlbums"); for (Shelf &s : read::shelves(tv("\"browseId\":\"FEmusic_liked_albums\"", status))) for (Tile &t : s.tiles) if (t.kind != "song" && t.kind != "artist") albums.tiles.push_back(std::move(t));
        came(); if (!albums.tiles.empty()) out.push_back(std::move(albums));
        add(read::shelves(tv("\"browseId\":\"FEtopics_music\"", status)), 12); came();
    }
    std::string more, body = remix("browse", "\"browseId\":\"FEmusic_home\"", status); came();
    for (int i = 0; i < 3 && !body.empty() && out.size() < 16; ++i) { add(read::shelves(body), 16); more = further(J::parse(body, nullptr, false)); if (more.empty()) break; body = remix("browse", "\"continuation\":" + text(more), status); }
    for (size_t i = 0; i < out.size(); ++i) if (out[i].id.empty()) out[i].id = "shelf" + std::to_string(i);
    return out;
}
std::vector<Shelf> Service::search(const std::string &w, const std::string &kind) {
    int status = 0; const char *k = kind == "albums" ? "IY" : kind == "artists" ? "Ig" : kind == "playlists" ? "Io" : "II";
    std::vector<Shelf> found = read::shelves(remix("search", "\"query\":" + text(w) + ",\"params\":\"EgWKAQ" + k + "AWoMEA4QChADEAQQCRAF\"", status)); Shelf one; one.id = "found"; one.title = w;
    for (Shelf &s : found) for (Tile &t : s.tiles) one.tiles.push_back(std::move(t));
    if (one.tiles.empty()) return {};
    return { one };
}
std::vector<Shelf> Service::page(const std::string &id) { int status = 0; if (!isId(id)) return {}; std::vector<Shelf> s = read::shelves(remix("browse", "\"browseId\":" + text(id), status)); for (size_t i = 0; i < s.size(); ++i) s[i].id = "shelf" + std::to_string(i); return s; }

List Service::list(const std::string &id, const std::function<bool(const List &)> &sofar) {
    List l; if (!isId(id)) return l;
    const bool album = starts(id, "MPRE"), in = signedIn(); std::set<std::string> seen, ways; int status = 0;
    const auto through = [&](bool mine) {              // by YouTube Music for everyone, or as the user's TV
        const auto get = [&](const std::string &fields) { return mine ? tv(fields, status) : remix("browse", fields, status); };
        std::string more, body = get("\"browseId\":" + text(album ? id : "VL" + id)); l.songs.clear(); seen.clear(); ways.clear();
        for (int i = 0; i < 400 && !body.empty(); ++i) {
            for (Song &s : read::songs(body, album, i ? nullptr : &l, more)) if (l.songs.size() < kMost && seen.insert(s.id).second) l.songs.push_back(std::move(s));
            if (l.songs.empty()) return false;
            l.ok = true; if (!sofar(l)) return true;
            if (more.empty() || l.songs.size() >= kMost || !ways.insert(more).second) { l.whole = true; return true; }
            const std::string next = more; body.clear(); for (int t = 0; t < 3 && body.empty() && !quit_; ++t) { if (t) std::this_thread::sleep_for(std::chrono::milliseconds(700 * t)); body = get("\"continuation\":" + text(next)); }
        }
        return l.ok;                                   // (it broke off: what is here still counts)
    };
    const bool ok = id == "LM" ? in && through(true) : through(false) || (in && !album && through(true));
    if (!ok && starts(id, "RD")) { l.songs = read::radio(remix("next", "\"playlistId\":" + text(id) + ",\"params\":\"wAEB\",\"isAudioOnly\":true", status), ""); l.ok = l.whole = !l.songs.empty(); }
    if (id == "LM") { if (l.title.empty()) l.title = speak::say("liked"); std::lock_guard g(likedM_); if (l.whole) liked_.clear(); for (const Song &s : l.songs) liked_.insert(s.id); }
    logLine("music: a list with %zu songs%s", l.songs.size(), l.whole ? "" : l.ok ? ", not whole" : ", failed"); return l;
}
std::vector<Song> Service::radio(const std::string &id) {
    if (!isSong(id)) return {};
    int status = 0; std::vector<Song> s = read::radio(remix("next", "\"videoId\":" + text(id) + ",\"playlistId\":" + text("RDAMVM" + id) + ",\"params\":\"wAEB\",\"isAudioOnly\":true", status), id); logLine("music: %zu songs that go on", s.size()); return s;
}
bool Service::like(const std::string &id, bool on) {
    if (!isSong(id) || !signedIn()) return false;
    int status = 0; ask(Tv, on ? "like/like" : "like/removelike", "\"target\":{\"videoId\":" + text(id) + "}", status, true); if (status != 200) return false;
    std::lock_guard g(likedM_); if (on) liked_.insert(id); else liked_.erase(id); return true;
}
bool Service::saved(const std::string &id) { std::lock_guard g(likedM_); return liked_.count(id) != 0; }

// ---- a song's sound

void Service::broke(int voice) { if (voice < 0 || voice > 4) return; std::lock_guard l(m_); shut_[voice] = clockNow() + 600; if (voice == Vision) visitor_.clear(); logLine("music: %s's sound stopped coming", kVoices[voice].tag); }

Sound Service::sound(const std::string &id, double from) {
    Sound out; out.why = speak::say("ytCannot"); if (!isSong(id)) return out;
    bool in; { std::lock_guard l(m_); in = !refresh_.empty(); } net::Line lines[2], file; lines[1].cookies = true; Sound spare; std::vector<int> failed; std::string reason;
    // Yes to a question is not yes to its sound: a voice counts only when the first of it comes
    const auto comes = [&](const std::string &url, const std::vector<std::string> &as, int64_t start, int64_t count) { net::Request r; r.url = url; r.headers = as; r.headers.push_back("Range: bytes=" + std::to_string(start) + "-" + std::to_string(start + count - 1)); r.stop = &quit_; r.line = &file; r.seconds = 10; const int s = net::fetch(r).status; return s == 206 || s == 200; };
    const auto whole = [&](const vey::tube::Format &f, const std::vector<std::string> &as) { return comes(f.url, as, 0, std::min<int64_t>(f.size, 256 << 10)) && (f.size < 1 << 20 || comes(f.url, as, f.size / 2, 64 << 10)); };      // (a few bytes come even when the rest does not)
    const auto done = [&](Sound s, int voice) { std::lock_guard l(m_); for (const int f : failed) shut_[f] = clockNow() + 600; lastVoice_ = voice; s.voice = voice; s.why.clear(); logLine("music: %s, as %s", s.kind.c_str(), kVoices[voice].tag); return s; };
    // VISIONOS gives whole files, but not to every visitor: some get pieces, and those end after a minute. So a new visitor asks once more, and then
    // the television's. The others give pieces at best
    static const int order[5] = { Vision, Tv, OldTv, Web, Phone }; int guest = 0; std::unique_ptr<net::Line> own; std::string given;        // (given: whom it names while it refuses; it may let that one in)
    std::vector<int> later; bool stop = false;         // (those that refused a short while ago are asked last)
    for (size_t k = 0; !stop && !quit_ && k < 5 + later.size(); ++k) {
        const int voice = k >= 5 ? later[k - 5] : order[k]; const bool mine = in && (voice == Tv || voice == OldTv);
        if (k >= 5 && spare.stream && voice != Vision) continue;
        if (k < 5) { std::lock_guard l(m_); if (shut_[voice] > clockNow()) { later.push_back(voice); continue; } }
        about(lines[mine], mine); Known known; { std::lock_guard l(m_); known = known_[mine]; }
        net::Line *line = &lines[mine]; std::string who = known.visitor;
        if (voice == Vision && guest < 2) {
            who.clear(); if (!guest) { std::lock_guard l(m_); who = visitor_; }
            if (guest == 1 && !given.empty()) { who = given; if (own) line = own.get(); }
            if (who.empty()) { own = std::make_unique<net::Line>(); own->cookies = true; line = own.get(); who = visitor(Vision, id, *own); if (who.empty()) { line = &lines[0]; who = known.visitor; guest = 2; } }
        }
        const auto another = [&] { if (voice != Vision || guest >= 2) return false; ++guest; --k; std::lock_guard l(m_); visitor_.clear(); return true; };
        std::string stamp; if ((known.stamp >= 10000 && known.stamp <= 99999) || (voice == Tv && known.stamp >= 10000000)) stamp = ",\"signatureTimestamp\":" + std::to_string(known.stamp);
        const std::string fields = "\"playbackContext\":{\"contentPlaybackContext\":{\"html5Preference\":\"HTML5_PREF_WANTS\",\"lactMilliseconds\":60000" + stamp + "},\"devicePlaybackCapabilities\":{\"supportsVp9Encoding\":true,\"supportXhr\":" + (voice == Tv || voice == OldTv ? "false" : "true") + "}},\"videoId\":" + text(id);
        int status = 0; const vey::tube::Answer a = vey::tube::understand(ask(voice, "player", fields, status, mine, 12, who, line));
        if (status == 0) { out.why = speak::say("ytAway"); continue; }
        if (!a.visitor.empty()) { std::lock_guard l(m_); if (known_[mine].visitor.empty()) known_[mine].visitor = a.visitor; }
        if (a.status != "OK") {
            logLine("music: as %s: %s%s%.60s", kVoices[voice].tag, a.status.c_str(), a.reason.empty() ? "" : ", ", a.reason.c_str()); if (voice == Vision && a.status == "LOGIN_REQUIRED") { out.robot = true; given = a.visitor == who ? "" : a.visitor; } if (!a.reason.empty()) reason = a.reason;
            if (a.status == "LOGIN_REQUIRED" && another()) continue;
            if (a.status == "LOGIN_REQUIRED" || a.status == "AGE_CHECK_REQUIRED" || a.status == "AGE_VERIFICATION_REQUIRED" || a.status == "CONTENT_CHECK_REQUIRED") { if (in && !mine) continue; if (!in) out.why = speak::say("ytSignIn"); stop = true; }      // (YouTube wants to know who is listening: that is for the user to answer)
            continue;
        }
        if (a.id != id) continue;
        Sound s; s.length = a.live ? 0 : a.length; s.title = a.title; s.artist = a.channel; s.live = a.live; const std::vector<std::string> as = { std::string("User-Agent: ") + kVoices[voice].agent };
        if ((a.live || (!spare.stream && voice != Vision)) && !a.hls.empty()) {        // a broadcast, or the last way out: its smallest picture, as the sound often lies in it
            net::Request r; r.url = a.hls; r.headers = as; r.stop = &quit_; r.seconds = 10; const net::Reply m = net::fetch(r); const auto c = vey::Hls::choices(m.body, a.hls, 240);
            if (!c.empty()) { s.stream = std::make_shared<vey::Hls>(c[0].sound.empty() ? c[0].url : c[0].sound, as, !a.live); s.kind = a.live ? "a broadcast" : "in parts"; if (a.live) return done(s, voice); s.voice = voice; spare = s; }
        }
        if (a.live) continue;
        const vey::tube::Format *best = nullptr, *any = nullptr; const auto worth = [](const vey::tube::Format &f) { return (f.first ? 1 << 24 : 0) + (f.kind == "opus" ? f.bits * 5 / 4 : f.bits); };
        for (const auto &f : a.formats) if ((f.kind == "opus" || f.kind == "aac") && !f.dubbed) { if (!f.url.empty() && !f.locked && f.size > 0 && (!best || worth(f) > worth(*best))) best = &f; if (f.tag > 0 && (!any || worth(f) > worth(*any))) any = &f; }
        if (best && whole(*best, as)) { s.stream = std::make_shared<vey::WebFile>(best->url, as, 1 << 20, size_t(12) << 20); s.kind = best->kind; if (voice == Vision) { std::lock_guard l(m_); visitor_ = who; shut_[Vision] = 0; } return done(s, voice); }
        if (another()) { logLine("music: VISIONOS gives no whole file; it is asked as somebody else"); continue; }
        if (const std::string config = vey::sabr::bytes(a.config); any && !config.empty() && vey::sabr::google(a.sabr)) {
            const vey::tube::Format *p = nullptr; for (const auto &f : a.formats) if ((f.kind == "vp9" || f.kind == "h264") && f.height > 0 && (!p || f.height < p->height)) p = &f;       // (it wants to hear of a picture, too; none is asked for)
            vey::sabr::Track t; t.url = a.sabr; t.agent = kVoices[voice].agent; t.config = config; t.video = a.id; t.version = voice == Tv && !known.version.empty() ? known.version : kVoices[voice].version; t.client = unsigned(std::atoi(kVoices[voice].number));
            t.sound = vey::sabr::format(unsigned(any->tag), any->modified, any->tags); t.soundTag = unsigned(any->tag); t.soundBitrate = unsigned(std::max(1, any->bits)); if (p) { t.picture = vey::sabr::format(unsigned(p->tag), p->modified, p->tags); t.pictureTag = unsigned(p->tag); t.bitrate = unsigned(std::max(1, p->bits)); t.height = unsigned(p->height); }
            auto pieces = std::make_shared<vey::sabr::Pieces>(t, true); std::string no;
            if (pieces->begin(std::max(0., from), no)) { s.stream = pieces; s.kind = any->kind + " in pieces"; if (voice == Vision) failed.push_back(voice); else if (!pieces->unsure() && std::find(later.begin(), later.end(), int(Vision)) == later.end()) return done(s, voice); if (!spare.stream || spare.kind == "in parts") { s.voice = voice; spare = s; } continue; }
        } else if (!best) { logLine("music: as %s: nothing to play in %zu formats", kVoices[voice].tag, a.formats.size()); continue; }
        logLine("music: %s's sound does not come; another way is tried", kVoices[voice].tag); out.why = speak::say("ytRefused"); failed.push_back(voice);
    }
    if (spare.stream) return done(spare, spare.voice);
    if (!reason.empty()) out.why += " " + reason;
    return out;
}

}  // namespace music
