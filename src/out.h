// SPDX-License-Identifier: GPL-3.0-or-later
// Where the sound goes: 48 kHz, stereo. Only the player's thread writes; the rest may be called from anywhere.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace music {
class Out {
public:
    virtual ~Out() = default;
    virtual bool write(const int16_t *pcm, size_t frames) = 0;     // waits as long as the sound takes; false: not possible right now
    virtual size_t unheard() = 0;                      // of what was written: how many frames nobody has heard yet
    virtual void flush() = 0;                          // they are thrown away (another song, another place)
    virtual void hold() = 0;                           // paused: the console keeps the music's place
    virtual void rest() = 0;                           // nothing more to play
    virtual int pressed() { return 0; }                // the console itself paused (-1) or went on (1), once each
    virtual std::string state() { return {}; }         // for the settings page and the log
};
}
