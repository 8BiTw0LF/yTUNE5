// SPDX-License-Identifier: GPL-3.0-or-later
#include "player.h"
#include "words.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>

#include "../vendor/veyamux/app/retro.h"
#include "../vendor/veyamux/external/tinygltf/json.hpp"
#include "decode.h"

namespace music {
using J = nlohmann::json; using vey::logLine; using namespace std::chrono_literals;
namespace {
constexpr double kRate = 48000; constexpr size_t kMost = 2500;
J write(const Song &s) { return { { "id", s.id }, { "title", s.title }, { "artist", s.artist }, { "picture", s.picture }, { "length", s.length } }; }
std::string str(const J &j, const char *k) { if (!j.is_object()) return {}; const auto i = j.find(k); return i != j.end() && i->is_string() ? i->get<std::string>() : ""; }
double num(const J &j, const char *k, double other) { if (!j.is_object()) return other; const auto i = j.find(k); return i != j.end() && i->is_number() ? i->get<double>() : other; }
bool yes(const J &j, const char *k, bool other) { if (!j.is_object()) return other; const auto i = j.find(k); return i != j.end() && i->is_boolean() ? i->get<bool>() : other; }
double seconds(const std::string &t) { double s = 0, part = 0; for (const char c : t) if (c == ':') { s = (s + part) * 60; part = 0; } else if (c >= '0' && c <= '9') part = part * 10 + (c - '0'); return s + part; }
}  // namespace

Player::Player(Service &s, Out &o, std::string file) : service_(s), out_(o), file_(std::move(file)) {
    std::ifstream f(file_); const J j = J::parse(f, nullptr, false);
    if (j.is_object()) {
        if (const auto q = j.find("songs"); q != j.end() && q->is_array()) for (const J &x : *q) if (Song v{ str(x, "id"), str(x, "title"), str(x, "artist"), str(x, "picture"), str(x, "length") }; v.id.size() == 11 && songs_.size() < kMost) songs_.push_back(v);
        list_ = str(j, "list"); name_ = str(j, "name"); shuffle_ = yes(j, "shuffle", false); endless_ = yes(j, "endless", true); repeat_ = std::clamp(int(num(j, "repeat", 0)), 0, 2); volume_ = std::clamp(int(num(j, "volume", 100)), 0, 100);
        const size_t index = size_t(std::max(0., num(j, "index", 0))); if (index < songs_.size()) { place_ = index; from_ = std::max(0., num(j, "at", 0)); written_ = from_; length_ = seconds(songs_[place_].length); } if (shuffle_) mix();
    }
    thread_ = std::thread([this] { run(); });
}
Player::~Player() { keep(); { std::lock_guard l(m_); quit_ = true; cut(true); } cv_.notify_all(); thread_.join(); }

void Player::keep() {
    J j; { std::lock_guard l(m_); J songs = J::array(); for (const Song &s : songs_) songs.push_back(write(s)); j = { { "songs", songs }, { "list", list_ }, { "name", name_ }, { "index", songs_.empty() ? 0 : song(place_) }, { "at", std::max(0., written_ - out_.unheard() / kRate) }, { "shuffle", shuffle_ }, { "endless", endless_ }, { "repeat", repeat_ }, { "volume", volume_ } }; dirty_ = false; }
    std::lock_guard l(fileM_); const std::string part = file_ + ".new"; { std::ofstream f(part, std::ios::binary); f << j.dump(-1, ' ', false, J::error_handler_t::replace); if (!f.flush()) return; } std::rename(part.c_str(), file_.c_str());
}

// ---- the queue (m_ is held in all of these)

void Player::cut(bool stream) { ++round_; if (stream && stream_) { stream_->stop(); dropped_ = true; } out_.flush(); cv_.notify_all(); }
void Player::go(size_t place) { place_ = place; from_ = 0; written_ = 0; length_ = seconds(songs_[song(place)].length); error_.clear(); failures_ = 0; paused_ = false; dirty_ = true; cut(true); }
void Player::mix() {                                   // what plays stays, and the rest comes in any order
    const size_t now = songs_.empty() ? 0 : song(place_); order_.clear(); for (size_t i = 0; i < songs_.size(); ++i) if (i != now) order_.push_back(i);
    std::shuffle(order_.begin(), order_.end(), dice_); if (now < songs_.size()) order_.insert(order_.begin(), now); place_ = 0; ++number_;
}
unsigned Player::play(std::vector<Song> songs, const std::string &list, const std::string &name, size_t index, bool mixed) {
    std::lock_guard l(m_); if (songs.empty()) return token_;
    if (songs.size() > kMost) songs.resize(kMost);
    songs_ = std::move(songs); order_.clear(); list_ = list; name_ = name; shuffle_ = mixed; index = std::min(index, songs_.size() - 1); asked_.clear(); place_ = index; if (mixed) mix();
    ++number_; go(mixed ? 0 : index); return ++token_;
}
void Player::extend(unsigned token, const std::vector<Song> &songs) {
    std::lock_guard l(m_); if (token != token_ || songs.size() <= songs_.size()) return;
    std::vector<size_t> added; for (size_t i = songs_.size(); i < songs.size() && songs_.size() < kMost; ++i) { songs_.push_back(songs[i]); added.push_back(songs_.size() - 1); }
    if (shuffle_) { order_.insert(order_.end(), added.begin(), added.end()); std::shuffle(order_.begin() + long(std::min(place_ + 1, order_.size())), order_.end(), dice_); }
    ++number_; dirty_ = true; cv_.notify_all();
}
void Player::add(const Song &s, bool next) {
    std::lock_guard l(m_); if (s.id.size() != 11 || songs_.size() >= kMost) return;
    ++token_;                                          // (the rest of a list that is still coming is counted by places: it stays away now)
    if (songs_.empty()) { songs_ = { s }; order_.clear(); if (shuffle_) mix(); list_.clear(); name_.clear(); ++number_; go(0); return; }
    if (shuffle_) { songs_.push_back(s); order_.insert(next ? order_.begin() + long(place_ + 1) : order_.end(), songs_.size() - 1); } else songs_.insert(next ? songs_.begin() + long(place_ + 1) : songs_.end(), s);
    list_.clear(); ++number_; dirty_ = true; cv_.notify_all();       // (no longer the list as it was)
}
bool Player::act(const std::string &what, double value, const std::string &id) {
    std::unique_lock l(m_); const size_t n = songs_.size(), last = n ? n - 1 : 0; const double at = std::max(0., written_ - out_.unheard() / kRate);
    if (what == "volume") { volume_ = std::clamp(int(value), 0, 100); dirty_ = true; return true; }
    if (what == "endless") { endless_ = value != 0; dirty_ = true; cv_.notify_all(); return true; }
    if (what == "repeat") { repeat_ = std::clamp(int(value), 0, 2); dirty_ = true; return true; }
    if (what == "shuffle") { const bool on = value != 0; if (on != shuffle_) { if (on) { shuffle_ = true; mix(); } else { place_ = n ? song(place_) : 0; order_.clear(); shuffle_ = false; ++number_; } dirty_ = true; } return true; }
    if (!n) return what == "pause";
    if (what == "toggle") return l.unlock(), act(now().paused ? "play" : "pause", 0, "");
    if (what == "play") { if (paused_) { paused_ = false; if (!error_.empty()) { error_.clear(); failures_ = 0; cut(true); } cv_.notify_all(); } return true; }
    if (what == "pause") { if (!paused_) { paused_ = true; dirty_ = true; from_ = at; written_ = at; ++round_; out_.flush(); out_.hold(); cv_.notify_all(); } return true; }        // (what nobody has heard yet comes again afterwards)
    if (what == "seek") { from_ = std::clamp(value / 1000, 0., length_ > 1 ? length_ - .5 : value / 1000); written_ = from_; cut(false); return true; }
    if (what == "next") { if (place_ < last) go(place_ + 1); else if (repeat_ == All) go(0); else return false; return true; }
    if (what == "prev") { if (at > 4 || (!place_ && repeat_ != All)) { from_ = 0; written_ = 0; paused_ = false; cut(false); } else go(place_ ? place_ - 1 : last); return true; }
    size_t place = size_t(std::max(0., value));       // the page may have shown an older queue: the song counts, not its number
    if (what == "jump" || what == "remove") { if (place >= n || (!id.empty() && songs_[song(place)].id != id)) { for (place = 0; place < n && songs_[song(place)].id != id; ++place) {} if (place >= n) return false; } }
    if (what == "jump") { go(place); return true; }
    if (what == "remove") {
        ++token_; const size_t gone = song(place); songs_.erase(songs_.begin() + long(gone)); if (!order_.empty()) { order_.erase(order_.begin() + long(place)); for (size_t &o : order_) if (o > gone) --o; } ++number_; list_.clear(); dirty_ = true;
        if (songs_.empty()) { place_ = 0; paused_ = true; active_ = false; cut(true); out_.rest(); } else if (place < place_) --place_; else if (place == place_) { const bool was = paused_; go(std::min(place_, songs_.size() - 1)); if (was) { paused_ = true; out_.hold(); } }
        return true;
    }
    if (what == "clear") { ++token_; songs_.clear(); order_.clear(); place_ = 0; list_.clear(); name_.clear(); paused_ = true; active_ = false; ++number_; dirty_ = true; cut(true); out_.rest(); return true; }
    return false;
}
Player::Now Player::now() {
    std::lock_guard l(m_); Now n; n.any = !songs_.empty(); n.active = n.any && active_; n.paused = paused_; n.looking = looking_ && !paused_; n.shuffle = shuffle_; n.endless = endless_; n.repeat = repeat_; n.volume = volume_; n.list = list_; n.name = name_; n.error = error_; n.total = songs_.size(); n.index = place_; n.number = number_; n.length = length_;
    if (n.any) n.song = songs_[song(place_)];
    n.at = std::max(from_, written_ - out_.unheard() / kRate); if (n.length > 0) n.at = std::min(n.at, n.length);
    return n;
}
std::vector<Song> Player::queue(size_t from, size_t count) { std::lock_guard l(m_); std::vector<Song> out; for (size_t i = from; i < songs_.size() && out.size() < count; ++i) out.push_back(songs_[song(i)]); return out; }

// ---- playing

void Player::goOn(Song last, unsigned token) {
    std::thread([this, last, token] {
        const std::vector<Song> more = service_.radio(last.id); std::lock_guard l(m_); if (token != token_ || quit_) return;
        std::vector<size_t> added; for (const Song &s : more) if (songs_.size() < kMost && std::none_of(songs_.begin(), songs_.end(), [&](const Song &o) { return o.id == s.id; })) { songs_.push_back(s); added.push_back(songs_.size() - 1); }
        if (shuffle_) order_.insert(order_.end(), added.begin(), added.end());
        if (!added.empty()) { ++number_; dirty_ = true; } cv_.notify_all();
    }).detach();
}
void Player::onwards() {                                // while a song plays: what comes next is got ready (m_ is not held)
    std::string id; Song last; unsigned token = 0; bool radio = false;
    {
        std::lock_guard l(m_); if (songs_.empty()) return; const size_t next = place_ + 1;
        if (next < songs_.size()) id = songs_[song(next)].id; else if (repeat_ == All) id = songs_[song(0)].id;
        else if (endless_ && repeat_ == Off && asked_ != songs_[song(place_)].id) { last = songs_[song(place_)]; asked_ = last.id; token = token_; radio = true; }
        if (id == aheadId_ || length_ <= 0 || written_ < length_ - 25) id.clear();
    }
    if (radio) goOn(last, token);
    if (!id.empty()) { std::packaged_task<Sound()> t([this, id] { return service_.sound(id, 0); }); std::lock_guard l(m_); aheadId_ = id; ahead_ = t.get_future().share(); std::thread(std::move(t)).detach(); }
}
Sound Player::fetch(const Song &s, unsigned round, double at) {
    std::shared_future<Sound> f; { std::lock_guard l(m_); if (aheadId_ == s.id && ahead_.valid()) f = std::exchange(ahead_, {}); aheadId_.clear(); }
    if (!f.valid() || at > 0) { std::packaged_task<Sound()> t([this, id = s.id, at] { return service_.sound(id, at); }); f = t.get_future().share(); std::thread(std::move(t)).detach(); }        // (a song that is skipped meanwhile is not waited for)
    while (f.wait_for(20ms) != std::future_status::ready) if (round_ != round) return {};
    return f.get();
}
void Player::run() {
    Sound have; std::string of; int again = 0; auto kept = std::chrono::steady_clock::now(); bool resting = true;
    for (;;) {
        Song s; double at; unsigned round;
        {
            std::unique_lock l(m_);
            for (;;) {                                 // nothing to do: what changed is written down, now and then
                if (quit_) return;
                if (const int p = out_.pressed(); p > 0 && paused_ && !songs_.empty() && !resting) paused_ = false;
                if (!paused_ && !songs_.empty()) break;
                if (dirty_ && std::chrono::steady_clock::now() - kept > 3s) { l.unlock(); keep(); kept = std::chrono::steady_clock::now(); l.lock(); continue; }
                cv_.wait_for(l, 200ms);
            }
            s = songs_[song(place_)]; at = from_; round = round_; looking_ = active_ = true; resting = false;
        }
        if (of != s.id || !have.stream) { have = fetch(s, round, at); of = s.id; again = 0; }
        if (round_ != round) { if (!have.stream) of.clear(); continue; }
        std::string error = have.why; End end = End::Failed; double where = at, length = have.length;
        if (have.stream) {
            { std::lock_guard l(m_); if (round_ != round) continue; stream_ = have.stream; dropped_ = false; if (have.length > 0) length_ = have.length; Song &x = songs_[song(place_)]; if (x.title.empty()) x.title = have.title; if (x.artist.empty()) x.artist = have.artist; }
            error.clear(); int count = 0; std::vector<int16_t> loud;
            end = decode(*have.stream, at, [&](const int16_t *pcm, size_t frames, double t) {
                for (size_t done = 0; done < frames;) {
                    if (round_ != round) return false;
                    if (const int p = out_.pressed(); p < 0) { act("pause", 0, ""); return false; }
                    int volume; { std::lock_guard l(m_); volume = volume_; looking_ = false; } const size_t n = std::min<size_t>(frames - done, 1920); loud.assign(pcm + done * 2, pcm + (done + n) * 2);
                    if (volume < 100) { const int g = int(std::lround(std::pow(volume / 100., 1.6) * 32768)); for (int16_t &v : loud) v = int16_t((int(v) * g) >> 15); }       // (the ear hears steps, not amounts)
                    if (!out_.write(loud.data(), n)) { std::this_thread::sleep_for(50ms); continue; }
                    { std::lock_guard l(m_); if (round_ != round) return false; done += n; written_ = t + done / kRate; }
                }
                if (++count % 50 == 0) { onwards(); if (dirty_ && std::chrono::steady_clock::now() - kept > 5s) { keep(); kept = std::chrono::steady_clock::now(); } }
                return true;
            }, where, length, error);
        }
        std::unique_lock l(m_); stream_.reset(); if (have.length <= 0 && length > 0) { have.length = length; if (round_ == round) length_ = length; }
        if (round_ != round) { if (dropped_ || songs_.empty() || songs_[song(place_)].id != of) { have = {}; of.clear(); } continue; }       // (only another place in the same song: its file is still good)
        if (end == End::Stopped) continue;
        if (end == End::Failed) {
            logLine("music: a song at %.0f s: %s", where, error.c_str()); const bool had = bool(have.stream); const int voice = have.voice; bool robot = have.robot; have = {}; of.clear();
            if (had && again < 3) { from_ = where; written_ = where; l.unlock(); service_.broke(voice); const int k = again + 1; have = fetch(s, round, where); of = s.id; again = k; if (have.stream || round_ != round) continue; l.lock(); if (round_ != round) continue; error = have.why; robot = have.robot; }
            // where YouTube takes this network for a robot, the next songs fare no better, and each question makes it worse
            robots_ = robot ? robots_ + 1 : 0; const bool wall = robots_ >= 2; if (wall) error = speak::say("ytRobot");
            error_ = error; looking_ = false; of.clear();
            if (++failures_ >= 4 || wall || (place_ + 1 >= songs_.size() && repeat_ != All)) { paused_ = true; out_.hold(); continue; }
            const std::string why = error_; const int f = failures_; l.unlock(); for (int i = 0; i < 20 && round_ == round; ++i) std::this_thread::sleep_for(50ms); l.lock(); if (round_ != round) continue;
            go(place_ + 1 < songs_.size() ? place_ + 1 : 0); error_ = why; failures_ = f; continue;
        }
        // it was played to its end. The next one follows without throwing away what is still being heard
        failures_ = robots_ = 0; again = 0; if (where > 1) error_.clear();
        const auto follow = [&](size_t place) { place_ = place; from_ = 0; length_ = seconds(songs_[song(place)].length); written_ = out_.unheard() / kRate; from_ = 0; dirty_ = true; ++round_; };
        if (repeat_ == One) { follow(place_); continue; }
        have = {}; of.clear();
        if (place_ + 1 >= songs_.size() && repeat_ == Off && endless_) { const unsigned token = token_; if (asked_ != s.id) { asked_ = s.id; goOn(s, token); } cv_.wait_for(l, 12s, [&] { return quit_ || round_ != round || place_ + 1 < songs_.size(); }); if (round_ != round || quit_) continue; }
        if (place_ + 1 < songs_.size()) follow(place_ + 1); else if (repeat_ == All) follow(0);
        else { l.unlock(); for (int i = 0; i < 80 && out_.unheard() && round_ == round; ++i) std::this_thread::sleep_for(25ms); l.lock(); if (round_ != round) continue; paused_ = true; active_ = false; from_ = 0; written_ = 0; dirty_ = true; resting = true; out_.rest(); }
    }
}
}  // namespace music
