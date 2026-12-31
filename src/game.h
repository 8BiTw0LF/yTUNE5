// SPDX-License-Identifier: GPL-3.0-or-later
// The app under Games (app/): a folder in /data/homebrew, which ShadowMountPlus and the like show on the home screen. Only put there when asked for.
#pragma once
#include <cstddef>
#include <string>
namespace music::game {
struct File { const char *name; const unsigned char *data; size_t size, packed; };       // packed: zlib
extern const File kFiles[]; extern const int kFileCount;       // build/*/files.gen.cpp
bool can();                                            // is it part of this program?
bool there();
bool add(std::string &why);
bool opened();                                         // the app says that it runs. True the first time since it was added
bool remove(std::string &why);                         // only the files that we put there
bool pictures(const std::string &folder);              // what is behind the tile on the home screen, into a folder that is there
void refresh();                                        // the console keeps a copy from when a title was installed: the new ones into that too
void keep();                                           // at start: a newer one takes the place of an older. One that was deleted on the home screen stays away
}
