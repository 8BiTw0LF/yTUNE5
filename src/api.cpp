// SPDX-License-Identifier: GPL-3.0-or-later
#include "api.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <thread>

#include "../vendor/qrcodegen/qrcodegen.h"
#include "../vendor/veyamux/app/media/net.h"
#include "../vendor/veyamux/app/retro.h"
#include "../vendor/veyamux/external/tinygltf/json.hpp"
#include "console.h"
#include "game.h"
#include "words.h"

namespace music {
using J = nlohmann::json; using web::Answer; using web::Ask; using vey::logLine;
extern const std::string kPage;                        // page.gen.cpp
namespace {
double clockNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
std::string dump(const J &j) { return j.dump(-1, ' ', false, J::error_handler_t::replace); }
J of(const Song &s) { return { { "id", s.id }, { "title", s.title }, { "artist", s.artist }, { "picture", s.picture }, { "length", s.length } }; }
J of(const std::vector<Song> &v) { J a = J::array(); for (const Song &s : v) a.push_back(of(s)); return a; }
J of(const std::vector<Shelf> &v) { J a = J::array(); for (const Shelf &s : v) { J t = J::array(); for (const Tile &x : s.tiles) t.push_back({ { "kind", x.kind }, { "id", x.id }, { "title", x.title }, { "detail", x.detail }, { "picture", x.picture }, { "length", x.length } }); a.push_back({ { "id", s.id }, { "title", s.title }, { "tiles", t } }); } return a; }
std::string str(const J &j, const char *k, size_t most = 300) { if (!j.is_object()) return {}; const auto i = j.find(k); return i != j.end() && i->is_string() ? i->get<std::string>().substr(0, most) : ""; }
double num(const J &j, const char *k) { if (!j.is_object()) return 0; const auto i = j.find(k); return i != j.end() && i->is_number() ? i->get<double>() : i != j.end() && i->is_boolean() ? double(i->get<bool>()) : 0; }
std::string qr(const std::string &text) {
    uint8_t code[qrcodegen_BUFFER_LEN_MAX], temp[qrcodegen_BUFFER_LEN_MAX]; if (!qrcodegen_encodeText(text.c_str(), temp, code, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, true)) return {};
    const int n = qrcodegen_getSize(code), w = n + 8; std::string p; for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) if (qrcodegen_getModule(code, x, y)) p += "M" + std::to_string(x + 4) + "," + std::to_string(y + 4) + "h1v1h-1z";
    return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 " + std::to_string(w) + " " + std::to_string(w) + "' shape-rendering='crispEdges'><rect width='100%' height='100%' fill='#fff'/><path fill='#000' d='" + p + "'/></svg>";
}
}  // namespace

Api::Api(Service &s, Player &p, Out &o, std::string folder) : service_(s), player_(p), out_(o), folder_(std::move(folder)) {
    std::ifstream f(folder_ + "/key"); f >> key_; if (key_.size() == 6) return;
    std::random_device d; key_.clear(); for (int i = 0; i < 6; ++i) key_ += "23456789ABCDEFGHJKMNPQRSTUVWXYZ"[d() % 31]; std::ofstream(folder_ + "/key") << key_;
}
std::string Api::address() const { const std::string ip = vey::net::here(); return "http://" + (ip.empty() ? std::string("PS5") : ip) + ":" + std::to_string(kPort); }

std::vector<Shelf> Api::home(bool fresh) {
    std::unique_lock l(m_); const bool in = service_.signedIn();
    if (homeBusy_) { if (!home_.empty() && in == homeIn_) return home_; cv_.wait_for(l, std::chrono::seconds(40), [&] { return !homeBusy_; }); return home_; }
    const double age = clockNow() - homeWhen_; const bool good = !home_.empty() && in == homeIn_ && homeWhole_; if (!fresh && (good ? age < 600 : !home_.empty() && in == homeIn_ && age < 30)) return home_;
    homeBusy_ = true; const auto load = [this, in] {       // (what came while the network was away never takes the place of what is whole)
        bool whole = false; std::vector<Shelf> h = service_.home(whole); std::lock_guard g(m_);
        if (!h.empty() && (whole || !homeWhole_ || homeIn_ != in || home_.empty())) { home_ = std::move(h); homeWhen_ = clockNow(); homeIn_ = in; homeWhole_ = whole; } else if (homeIn_ != in) { home_.clear(); homeWhole_ = false; } homeBusy_ = false; cv_.notify_all();
    };
    if (good) { std::thread(load).detach(); return home_; }       // the older ones at once, new ones for the next time
    l.unlock(); load(); l.lock(); return home_;
}
void Api::warm() {                                     // the first shelves are there before anyone looks. Loaded by itself after a restart, yTUNE5 is there before the network is
    for (int i = 0; i < 60; ++i) {
        home(true); { std::lock_guard l(m_); if (homeWhole_) { if (i) logLine("music: the lists came at try %d", i + 1); return; } }
        for (int k = 0; k < (i < 24 ? 10 : 60); ++k) { std::this_thread::sleep_for(std::chrono::milliseconds(500)); std::lock_guard l(m_); if (homeWhole_) return; }
    }
}
std::shared_ptr<Api::Kept> Api::list(const std::string &id, size_t upTo, double seconds, bool fresh) {
    std::unique_lock l(m_); std::shared_ptr<Kept> k = lists_[id];
    if (!k || (!k->busy && (fresh || clockNow() - k->when > 600 || k->list.songs.empty()))) {
        k = std::make_shared<Kept>(); k->busy = true; lists_[id] = k;
        while (lists_.size() > 24) { auto old = lists_.end(); for (auto i = lists_.begin(); i != lists_.end(); ++i) if (i->first != id && !i->second->busy && (old == lists_.end() || i->second->when < old->second->when)) old = i; if (old == lists_.end()) break; lists_.erase(old); }
        std::thread([this, k, id] {
            List whole = service_.list(id, [&](const List &sofar) { std::lock_guard g(m_); k->list = sofar; cv_.notify_all(); return true; });
            std::lock_guard g(m_); if (whole.ok) k->list = std::move(whole); k->whole = true; k->busy = false; k->when = clockNow(); cv_.notify_all();
        }).detach();
    }
    cv_.wait_for(l, std::chrono::duration<double>(seconds), [&] { return k->whole || k->list.songs.size() >= upTo; });
    auto copy = std::make_shared<Kept>(); copy->list = k->list; copy->whole = k->whole; copy->busy = k->busy; return copy;
}
bool Api::playList(const std::string &id, size_t index, const std::string &song, bool mixed) {
    unsigned mine; { std::lock_guard l(m_); mine = ++choice_; }
    std::shared_ptr<Kept> k = list(id, index + 1, 20); if (k->list.songs.empty()) return false;
    { std::lock_guard l(m_); if (choice_ != mine) return true; }       // something else was chosen while this one was still coming
    if (!song.empty() && (index >= k->list.songs.size() || k->list.songs[index].id != song)) { const auto i = std::find_if(k->list.songs.begin(), k->list.songs.end(), [&](const Song &s) { return s.id == song; }); if (i != k->list.songs.end()) index = size_t(i - k->list.songs.begin()); }
    if (mixed) index = std::random_device{}() % k->list.songs.size();
    const unsigned token = player_.play(k->list.songs, id, k->list.title, index, mixed);
    if (!k->whole) std::thread([this, id, token] { const auto all = list(id, size_t(-1), 240); player_.extend(token, all->list.songs); }).detach();
    return true;
}

// Covers for the app under Games, which has no browser to fetch them. Only from where YouTube keeps its pictures.
Answer Api::picture(std::string u) {
    const std::string host = u.compare(0, 8, "https://") == 0 ? u.substr(8, u.find_first_of("/?#:@\\", 8) - 8) : ""; bool known = false; for (const char *e : { ".googleusercontent.com", ".ytimg.com", ".ggpht.com" }) { const std::string end = e; known |= host.size() > end.size() && host.compare(host.size() - end.size(), end.size(), end) == 0; }
    if (!known || u.size() > 2000 || u[8 + host.size()] != '/') return { 404, "{}" };
    if (const size_t w = u.find("/vi_webp/"); w != std::string::npos) { u.replace(w, 9, "/vi/"); if (const size_t e = u.find(".webp"); e != std::string::npos) u.replace(e, 5, ".jpg"); }
    const auto kind = [](const std::string &b) { return b.compare(0, 3, "\xff\xd8\xff") == 0 ? "image/jpeg" : b.compare(0, 4, "\x89PNG") == 0 ? "image/png" : ""; };
    { std::lock_guard l(pictures_); for (auto i = kept_.begin(); i != kept_.end(); ++i) if (i->first == u) { kept_.splice(kept_.begin(), kept_, i); return { 200, i->second, kind(i->second), "", true }; } }
    vey::net::Request r; r.url = u; if (const char *t = std::getenv("VEYAMUX_TUBE")) r.url = std::string(t) + "/picture?u=" + vey::net::escape(u);
    vey::net::Reply a = vey::net::fetch(r); if (!a.ok() || !*kind(a.body) || a.body.size() > (4u << 20)) return { 502, "{}" };
    std::lock_guard l(pictures_); keptSize_ += a.body.size(); kept_.emplace_front(u, a.body); while (keptSize_ > (12u << 20)) { keptSize_ -= kept_.back().second.size(); kept_.pop_back(); }
    return { 200, a.body, kind(a.body), "", true };
}

Answer Api::get(const Ask &q) {
    if (q.path == "/api/picture") return q.here ? picture(q.arg("u")) : Answer{ 404, "{}" };
    if (q.path == "/api/now") {
        const Player::Now n = player_.now(); J j = { { "any", n.any }, { "active", n.active }, { "paused", n.paused }, { "looking", n.looking }, { "index", n.index }, { "total", n.total }, { "at", int64_t(n.at * 1000) }, { "length", int64_t(n.length * 1000) }, { "shuffle", n.shuffle }, { "repeat", n.repeat }, { "endless", n.endless }, { "volume", n.volume }, { "list", n.list }, { "name", n.name }, { "error", n.error }, { "number", n.number } };
        if (n.any) { j["song"] = of(n.song); j["liked"] = service_.saved(n.song.id); } return { 200, dump(j) };
    }
    if (q.path == "/api/queue") { const size_t from = size_t(std::max(0., q.num("from", 0))); const Player::Now n = player_.now(); return { 200, dump({ { "total", n.total }, { "from", from }, { "number", n.number }, { "songs", of(player_.queue(from, size_t(std::clamp(q.num("n", 200), 1., 500.)))) } }) }; }
    if (q.path == "/api/home") { const std::vector<Shelf> h = home(q.num("fresh", 0) != 0); std::unique_lock l(m_); const bool whole = homeWhole_; l.unlock(); return { 200, dump({ { "in", service_.signedIn() }, { "whole", whole }, { "shelves", of(h) } }) }; }
    if (q.path == "/api/search") { const std::string w = q.arg("q").substr(0, 200); return { 200, dump({ { "shelves", w.empty() ? J::array() : of(service_.search(w, q.arg("kind"))) } }) }; }
    if (q.path == "/api/artist") return { 200, dump({ { "shelves", of(service_.page(q.arg("id"))) } }) };
    if (q.path == "/api/list") {
        const size_t from = size_t(std::max(0., q.num("from", 0))), count = size_t(std::clamp(q.num("n", 100), 1., 500.)); const bool all = q.num("all", 0) != 0;       // all: wait for the whole list if that does not take long (the card wants to know how long it is)
        const auto k = list(q.arg("id"), all ? size_t(-1) : from + count, all ? 8 : 20, q.num("fresh", 0) != 0); if (k->list.songs.empty()) return { 502, dump({ { "error", "empty" } }) };
        const auto &s = k->list.songs; const size_t a = std::min(from, s.size()), z = std::min(a + count, s.size()); return { 200, dump({ { "title", k->list.title }, { "picture", k->list.picture }, { "total", s.size() }, { "whole", k->whole }, { "songs", of(std::vector<Song>(s.begin() + long(a), s.begin() + long(z))) } }) };
    }
    if (q.path == "/api/liked") { J j = J::object(); const std::string ids = q.arg("ids") + ","; for (size_t p = 0, e; (e = ids.find(',', p)) != std::string::npos; p = e + 1) if (e > p) j[ids.substr(p, e - p)] = service_.saved(ids.substr(p, e - p)); return { 200, dump(j) }; }
    if (q.path == "/api/about") {
        const Service::Account a = service_.account(); std::string why, gameWhy; { std::lock_guard l(m_); why = tileWhy_; gameWhy = gameWhy_; }
        J j = { { "version", kVersion }, { "here", q.here }, { "language", speak::tongue().tag }, { "card", { { "now", speak::say("nowPlaying") }, { "queue", speak::say("queue") }, { "shuffle", speak::say("shuffle") }, { "begin", speak::say("begin") }, { "away", speak::say("ytAway") } } }, { "in", a.in }, { "busy", a.busy }, { "code", a.code }, { "where", a.address }, { "message", a.message }, { "sound", out_.state() }, { "tile", console::tile() }, { "tileAll", console::tileTakesAll() }, { "tileWhy", why }, { "canGame", game::can() }, { "game", game::there() }, { "gameWhy", gameWhy } };
        if (!a.code.empty()) j["codeQr"] = qr("https://" + a.address);
        if (q.here) { j["phone"] = address(); j["key"] = key_; j["phoneQr"] = qr(address() + "/?k=" + key_); }
        return { 200, dump(j) };
    }
    return { 404, "{}" };
}
Answer Api::post(const Ask &q) {
    const J j = J::parse(q.body, nullptr, false); bool ok = false; if (!j.is_object()) return { 400, "{\"ok\":false}" };
    if (q.path == "/api/do") ok = player_.act(str(j, "what"), num(j, "value"), str(j, "id"));
    else if (q.path == "/api/play") ok = playList(str(j, "list"), size_t(std::max(0., num(j, "index"))), str(j, "id"), num(j, "shuffle") != 0);
    else if (q.path == "/api/song") {
        const Song s{ str(j, "id"), str(j, "title"), str(j, "artist"), str(j, "picture", 1000), str(j, "length") }; const std::string where = str(j, "where"); ok = s.id.size() == 11; if (ok && where != "now") player_.add(s, where == "next");
        else if (ok) { { std::lock_guard l(m_); ++choice_; } player_.play({ s }, "", s.title, 0, false); }       // (and songs like it follow by themselves)
    }
    else if (q.path == "/api/like") { ok = service_.like(str(j, "id"), num(j, "on") != 0); if (ok) { std::lock_guard l(m_); if (const auto i = lists_.find("LM"); i != lists_.end() && !i->second->busy) lists_.erase(i); } }
    else if (q.path == "/api/signin") { service_.signIn(); ok = true; }
    else if (q.path == "/api/signout") { service_.signOut(); std::lock_guard l(m_); home_.clear(); homeWhen_ = -1e9; lists_.clear(); ok = true; }
    else if (q.path == "/api/tile" && q.here) { std::string why; ok = num(j, "on") != 0 ? console::addTile(kPort, why) : console::removeTile(why); std::lock_guard l(m_); tileWhy_ = why; }
    else if (q.path == "/api/game" && q.here) { std::string why; const bool inside = num(j, "inside") != 0;
        if (num(j, "on") != 0) ok = game::add(why);
        else if (!console::addTile(kPort, why)) ok = false;            // never without either of them
        else if (!inside) ok = game::remove(why); else { ok = true; std::thread([] { std::this_thread::sleep_for(std::chrono::seconds(8)); std::string no; game::remove(no); }).detach(); }       // the app asks for it itself, and closes first
        std::lock_guard l(m_); gameWhy_ = why; }
    else if (q.path == "/api/app" && q.here) { ok = true; if (game::opened() && console::tile()) std::thread([this] { std::string why; const bool gone = console::removeTile(why); logLine("game: opened for the first time; the tile under Media: %s", gone ? "gone" : why.c_str()); std::lock_guard l(m_); tileWhy_ = why; }).detach(); }
    else if (q.path == "/api/log" && q.here) { logLine("card: %s", str(j, "text", 900).c_str()); ok = true; }
    return { ok ? 200 : 400, ok ? "{\"ok\":true}" : "{\"ok\":false}" };
}
Answer Api::answer(const Ask &q) {
    if (q.path == "/icon.png") return { 200, console::icon, "image/png", "", true };
    const std::string mark = "ytune5=" + key_; const auto known = [&] { for (size_t p = q.cookies.find(mark); p != std::string::npos; p = q.cookies.find(mark, p + 1)) if ((p == 0 || q.cookies[p - 1] == ' ' || q.cookies[p - 1] == ';') && (p + mark.size() == q.cookies.size() || q.cookies[p + mark.size()] == ';')) return true; return false; };
    if (q.path == "/words") return { 200, std::string("{\"language\":\"") + speak::tongue().tag + "\",\"words\":" + speak::tongue().text + "}" };       // nothing in it but the program's own texts
    if (q.path == "/") { Answer a{ 200, kPage, "text/html; charset=utf-8" }; if (!q.here && q.arg("k") == key_) a.cookie = mark; return a; }
    if (q.path.compare(0, 5, "/api/") != 0) return { 404, "{}" };
    if (!q.asked) return { 403, "{}" };
    if (q.path == "/api/pair" && q.post) {             // one try a second, from whoever it is
        std::lock_guard l(pairing_); std::string k = str(J::parse(q.body, nullptr, false), "key"); for (char &c : k) c = char(std::toupper(uint8_t(c))); if (k == key_) return { 200, "{\"ok\":true}", "application/json", mark }; std::this_thread::sleep_for(std::chrono::seconds(1)); return { 403, "{\"ok\":false}" };
    }
    if (!q.here && !known()) return { 401, "{}" };
    return q.post ? post(q) : get(q);
}
}
