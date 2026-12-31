// SPDX-License-Identifier: GPL-3.0-or-later
#include "words.h"
#include "../vendor/veyamux/external/tinygltf/json.hpp"
namespace music::speak {
using J = nlohmann::json; static int now = 0; static J own, english;
int begin(int language) { now = language > 0 && language < kCount ? language : 0; english = J::parse(kTongues[0].text, nullptr, false); own = J::parse(kTongues[now].text, nullptr, false); return now; }
const Tongue &tongue() { return kTongues[now]; }
std::string say(const char *key) { for (const J *j : { &own, &english }) if (j->is_object()) if (const auto i = j->find(key); i != j->end() && i->is_string()) return i->get<std::string>(); return key; }
std::string say(const char *key, const std::string &address, const std::string &code) { std::string s = say(key); for (const auto &[mark, with] : { std::pair<const char *, const std::string &>{ "{address}", address }, { "{key}", code } }) if (const size_t p = s.find(mark); p != std::string::npos) s.replace(p, std::char_traits<char>::length(mark), with); return s; }
}
