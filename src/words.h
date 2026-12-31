// SPDX-License-Identifier: GPL-3.0-or-later
// What yTUNE5 says, in the language the console is set to: lang/*.json, made part of the program by tools/embed.py.
#pragma once
#include <string>
namespace music::speak {
struct Tongue { const char *tag, *youtube, *text; };   // text: the file, as it is
extern const Tongue kTongues[]; extern const int kCount;       // English first, then in the order console::language() counts
int begin(int language);                               // once, before anything is said. Gives the one it became: English for what we do not have
const Tongue &tongue();
std::string say(const char *key);                      // English for what is missing
std::string say(const char *key, const std::string &address, const std::string &code);
}
