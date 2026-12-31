// SPDX-License-Identifier: GPL-3.0-or-later
// Asks ytune5.elf, which has the music, over 127.0.0.1, and reads its answers (JSON).
#pragma once
#include <cstddef>
#include <cstdint>
namespace talk {
struct Node { char kind = 0; const char *key = "", *s = ""; double n = 0; Node *child = nullptr, *next = nullptr; };       // kind: s n b { [ or 0 for null
struct Doc { int code = 0; char *text = nullptr; Node *nodes = nullptr; const Node *root = nullptr; };       // code 0: nobody answered
Doc ask(const char *path, const char *body = nullptr);                   // waits. body: a POST
char *fetch(const char *path, const char *body, int &code, size_t &size);       // give() it back
Doc read(char *text, int code);                                          // takes the text over
void drop(Doc &d);
const Node *at(const Node *n, const char *key);
const char *str(const Node *n, const char *key);
double num(const Node *n, const char *key);
size_t escaped(char *to, size_t room, const char *s);                    // for a JSON string, without the quotes
size_t inAddress(char *to, size_t room, const char *s);
}
