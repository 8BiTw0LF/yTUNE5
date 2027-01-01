// SPDX-License-Identifier: GPL-3.0-or-later
// What the app asks of the machine it runs on: the console (ps5.cpp) or a PC, for tests (pc.cpp).
#pragma once
#include <cstddef>
#include <cstdint>
namespace sys {
enum Key : uint32_t { Up = 1, Down = 2, Left = 4, Right = 8, Cross = 16, Circle = 32, Square = 64, Triangle = 128, L1 = 256, R1 = 512, L2 = 1024, R2 = 2048, Options = 4096, Touch = 8192 };
constexpr int W = 1920, H = 1080;
void log(const char *format, ...) __attribute__((format(printf, 1, 2)));
double now();                                          // seconds
void rest(double seconds);
void *take(size_t bytes);                              // like malloc, but large pieces come from the system: a title's own heap is small
void give(void *p);
void *resize(void *p, size_t bytes);
char *file(const char *path, size_t &size);            // give() it back; nullptr: not there
void keep(const char *name, const char *data, size_t size);       // the app's own small files
char *kept(const char *name, size_t &size);
[[noreturn]] void leave(const char *why);               // ends the app
bool thread(void *(*run)(void *), void *with);
bool keyboard(const char *title, const char *first);   // opens the console's own
int keyboardSays(char *text, size_t room);             // 0: still open, 1: text is there, -1: closed
// The picture in HDR, if the console gives it to this title and the television takes it
enum Light { LightOff, LightOn, LightTried, LightNo, LightClosed };       // No: the television gets ordinary colour. Closed: the app was added to the console without HDR
void light(bool want, int nits);                       // nits: how bright white is
Light lit();
extern const char *const fonts;                        // the folder of the app's own
}
