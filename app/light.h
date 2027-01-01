// SPDX-License-Identifier: GPL-3.0-or-later
// The app's picture as an HDR television wants it: 10 bits a colour, BT.2020 with the PQ curve (HDR10), blue lowest. As in VeyAmux.
#pragma once
#include <cstdint>
namespace light {
void white(int nits);                                      // how bright an ordinary picture's white is
void turn(const uint32_t *from, uint32_t *to, int n);      // 0xAARRGGBB in; n: in eights
}
