// SPDX-License-Identifier: GPL-3.0-or-later
// Covers, fetched and made to size beside the drawing. The ones not seen for longest go first.
#pragma once
#include "draw.h"
namespace covers {
void start();
const draw::Picture *get(const char *address, int size);       // nullptr: not there (yet)
bool changed();                                                // one came since the last time
void again();                                                  // ytune5.elf is back: ask once more for what failed
}
