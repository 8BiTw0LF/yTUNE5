// SPDX-License-Identifier: GPL-3.0-or-later
// What the music card's script and the page ask for, over HTTP.
#pragma once
#include <condition_variable>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "player.h"
#include "web.h"

namespace music {
constexpr int kPort = 8960;
constexpr const char *kVersion = "0.1.6";
class Api {
public:
    Api(Service &s, Player &p, Out &o, std::string folder);
    web::Answer answer(const web::Ask &q);
    void warm() { home(true); }                        // the first shelves are there before anyone looks
    std::string key() const { return key_; }           // what a phone needs once
    std::string address() const;

private:
    struct Kept { List list; bool whole = false, busy = false; double when = 0; };
    std::shared_ptr<Kept> list(const std::string &id, size_t upTo, double seconds, bool fresh = false);       // waits until so many songs are there, or all
    std::vector<Shelf> home(bool fresh); web::Answer get(const web::Ask &q); web::Answer post(const web::Ask &q); web::Answer picture(std::string address); bool playList(const std::string &id, size_t index, const std::string &song, bool mixed);
    Service &service_; Player &player_; Out &out_; std::string folder_, key_, tileWhy_, gameWhy_;
    std::mutex m_; std::condition_variable cv_; std::map<std::string, std::shared_ptr<Kept>> lists_; std::vector<Shelf> home_; double homeWhen_ = -1e9; bool homeBusy_ = false, homeIn_ = false; unsigned choice_ = 0; std::mutex pairing_, pictures_; std::list<std::pair<std::string, std::string>> kept_; size_t keptSize_ = 0;
};
}
