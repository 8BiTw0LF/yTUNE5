// SPDX-License-Identifier: GPL-3.0-or-later
// The app draws its picture itself, a pixel at a time: no graphics library to go wrong on another firmware.
#pragma once
#include <cstdint>
namespace draw {
struct Picture { uint32_t *p = nullptr; int w = 0, h = 0; };
struct Box { int x, y, w, h; };
extern uint32_t *screen;                               // 1920 x 1080, 0xAARRGGBB
bool start();                                          // the fonts
void clip(Box b); void clip();
void fill(Box b, uint32_t c, int round = 0);
void ring(Box b, uint32_t c, int thick, int round);
void picture(const Picture &p, int x, int y, int round);
void icon(const char *path, int x, int y, int size, uint32_t c);       // an SVG path in a square of 24
bool can(const char *s);                               // is there a letter for all of it?
enum Face { Text, Strong };
int width(const char *s, int size, Face f = Text);
int text(const char *s, int x, int y, int size, uint32_t c, Face f = Text, int most = 0);       // y: the baseline. most: cut with an ellipsis. Gives the width
int lines(const char *s, int x, int y, int size, uint32_t c, int most, int gap, bool show = true);        // wrapped; gives the y after it
Picture shrink(const uint8_t *rgb, int w, int h, int size);            // the middle of it, as a square
void haze(const Picture &p, uint32_t *to);             // a dark, soft version that fills the screen
}
