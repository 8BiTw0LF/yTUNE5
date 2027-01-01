// SPDX-License-Identifier: GPL-3.0-or-later
// What a pause of the silent source means. On firmware 14.42 it is somebody who pressed pause in a menu of the console. On 13.60 the source stops
// by itself two seconds after each start, and the music has to go on without it.
#pragma once
namespace shell {
struct Silence {
    enum { Nothing, Pressed, Again };
    int steady = 0, again = 0;
    void begin() { steady = again = 0; }
    int look(bool playing, bool paused) {                  // twice a second while music plays
        if (playing || !paused) { if (playing && !paused && steady < 1000) ++steady; return Nothing; }
        if (steady >= 4) return Pressed;
        steady = 0;
        return again < 2 ? (++again, Again) : Nothing;
    }
};
}
