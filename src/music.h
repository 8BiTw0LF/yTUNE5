// SPDX-License-Identifier: GPL-3.0-or-later
// YouTube Music, on top of VeyAmux' YouTube (vendor/veyamux/app/tube): the songs' sound without a picture, and the pages with music.
// Where things lie in YouTube Music's answers follows YT Music for PS5 by fynnnnnnn (github.com/fynnnnnnn/homebrew, GPL-3.0).
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "../vendor/veyamux/app/tube/tube.h"

namespace music {

struct Song { std::string id, title, artist, picture, length; };
struct Tile { std::string kind, id, title, detail, picture, length; };         // kind: song, list, album, artist
struct Shelf { std::string id, title; std::vector<Tile> tiles; };
struct List { std::string title, picture; std::vector<Song> songs; bool whole = false, ok = false; };

namespace read {                                       // what the answers say; nothing here asks anyone
std::vector<Shelf> shelves(const std::string &json);   // of both kinds: YouTube Music's own, and the TV app's tiles
std::vector<Song> songs(const std::string &json, bool album, List *about, std::string &more);
std::vector<Song> radio(const std::string &json, const std::string &but);
std::string large(const std::string &picture);         // a cover's address, for a large and square one
}

struct Sound { std::shared_ptr<vey::Stream> stream; double length = 0; std::string title, artist, kind, why; int voice = 0; bool live = false, robot = false; };        // robot: YouTube wanted to see that somebody signs in

class Service : public vey::YouTube {
public:
    void begin(const std::string &folder, int language);
    bool signedIn();
    struct Account { bool in = false, busy = false; std::string code, address, message; };
    Account account();

    std::vector<Shelf> home(bool &whole);                         // the user's own lists first
    std::vector<Shelf> search(const std::string &words, const std::string &kind);          // kind: "", albums, artists, playlists
    std::vector<Shelf> page(const std::string &id);    // an artist
    List list(const std::string &id, const std::function<bool(const List &)> &sofar);      // sofar: page by page; false: enough
    std::vector<Song> radio(const std::string &id);    // what goes on after a song
    bool like(const std::string &id, bool on);
    bool saved(const std::string &id);                 // among the liked songs that were read
    Sound sound(const std::string &id, double at);     // tries YouTube's own apps one after the other, as VeyAmux does
    void broke(int voice);                             // its sound stopped coming: another way for a while

private:
    std::string remix(const char *what, const std::string &fields, int &status);
    std::string tv(const std::string &fields, int &status) { return ask(0, "browse", fields, status, true); }
    std::string visitor_;                              // whom YouTube gave whole files to, as VISIONOS
    std::set<std::string> liked_; std::mutex likedM_;
};

}  // namespace music
