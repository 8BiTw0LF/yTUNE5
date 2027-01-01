// SPDX-License-Identifier: GPL-3.0-or-later
// The queue and what plays. Every function may be called from any thread.
#pragma once
#include <atomic>
#include <condition_variable>
#include <future>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "music.h"
#include "out.h"

namespace music {
class Player {
public:
    enum Repeat { Off, One, All };                     // (Sony's numbers)
    struct Now { bool any = false, active = false, paused = true, looking = false, shuffle = false, endless = true; Song song; std::string list, name, error; size_t index = 0, total = 0; double at = 0, length = 0; int repeat = 0, volume = 100; unsigned number = 0; };        // number: counts up when the queue is another

    Player(Service &s, Out &o, std::string file); ~Player();
    unsigned play(std::vector<Song> songs, const std::string &list, const std::string &name, size_t index, bool mixed);         // what it returns is for extend()
    void extend(unsigned token, const std::vector<Song> &songs);       // the rest of a list that was still coming
    void add(const Song &s, bool next);
    bool act(const std::string &what, double value, const std::string &id);      // next, prev, play, pause, toggle, seek (ms), volume, shuffle, repeat, endless, jump, remove, clear
    Now now(); std::vector<Song> queue(size_t from, size_t count);     // in the order it is played
    void keep();                                       // writes down what is to be there the next time

private:
    void run(); void go(size_t place); void mix(); void cut(bool stream); void onwards(); void goOn(Song last, unsigned token); Sound fetch(const Song &s, unsigned round, double at);
    size_t song(size_t place) const { return order_.empty() ? place : order_[place]; }
    Service &service_; Out &out_; std::string file_; std::mutex m_; std::condition_variable cv_; std::thread thread_;
    std::vector<Song> songs_; std::vector<size_t> order_; size_t place_ = 0; std::string list_, name_, error_; bool paused_ = true, shuffle_ = false, endless_ = true, looking_ = false, quit_ = false, dropped_ = false, active_ = false; int repeat_ = 0, volume_ = 100, failures_ = 0, robots_ = 0;
    unsigned number_ = 1, token_ = 0; double from_ = 0, length_ = 0; std::string asked_; std::atomic<unsigned> round_{ 1 }; std::atomic<double> written_{ 0 }; std::atomic<bool> dirty_{ false };
    std::shared_ptr<vey::Stream> stream_; std::string aheadId_; std::shared_future<Sound> ahead_; std::mutex fileM_; std::mt19937 dice_{ std::random_device{}() };
};
}
