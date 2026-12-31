// SPDX-License-Identifier: GPL-3.0-or-later
// A small web server: for the music card's script and the app's page on this console, and for phones on the home network.
#pragma once
#include <functional>
#include <string>

namespace music::web {
struct Ask { bool post = false, here = false; std::string path, query, cookies, body; bool asked = false;      // here: from this console. asked: with our own header, which another site's page cannot send
             std::string arg(const char *name) const; double num(const char *name, double other) const; };
struct Answer { int code = 200; std::string body, kind = "application/json; charset=utf-8", cookie; bool keep = false; };         // keep: the browser may keep it
int open(int port);                                    // -1: taken
void serve(int socket, const std::function<Answer(const Ask &)> &answer);      // comes back when the socket is closed
}
