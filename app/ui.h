// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
namespace ui {
bool start();
bool frame(uint32_t pressed, uint32_t repeated);       // what was pressed, and that with repeats while held. True: there is a new picture in draw::screen
}
