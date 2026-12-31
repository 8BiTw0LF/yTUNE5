// SPDX-License-Identifier: GPL-3.0-or-later
// What is asked of the console itself. On a PC (tests) these only write to the log.
#pragma once
#include <string>

namespace music::console {
int language();                                        // the place in speak::kTongues of what the console is set to; 0, English, for what we do not have
void say(const std::string &text);                     // a short message in the corner
bool offer(const std::string &title, const std::string &text, int port);       // the same with a button that opens the app beside a game
bool openPage(const std::string &url);
// the app's own tile, under Media on the home screen: a folder in /user/app that opens this console's own page
bool uninstall(const char *id, std::string &why);       // takes a title off the home screen
bool tile();                                           // is it there?
bool tileTakesAll();                                   // this firmware can only add every folder in /user/app at once
bool addTile(int port, std::string &why); bool removeTile(std::string &why);       // removed: it stays away until somebody adds it again
bool keepTile(int port, std::string &why);             // at each start: added the first time, and renewed when it changed. false: it was wanted, and could not be added
extern const std::string icon;                         // icon.gen.cpp
}
