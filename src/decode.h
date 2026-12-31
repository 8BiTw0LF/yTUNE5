// SPDX-License-Identifier: GPL-3.0-or-later
// A stream's sound, made into 48 kHz stereo.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "../vendor/veyamux/app/media/stream.h"

namespace music {
using Sink = std::function<bool(const int16_t *pcm, size_t frames, double at)>;        // at: where in the song the first of them lies; false: enough
enum class End { Whole, Stopped, Failed };
// From `at` seconds on. where: how far it came. length: filled in when the file says it and nobody knew.
End decode(vey::Stream &s, double at, const Sink &sink, double &where, double &length, std::string &error);
}
