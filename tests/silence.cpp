// When a pause of the silent source is somebody's wish (shell/silence.hpp).
#include "../shell/silence.hpp"
#include <cstdio>
using shell::Silence; static int failed = 0; static void ok(const char *what, bool yes) { std::printf("%s %s\n", yes ? "ok  " : "FAIL", what); failed += !yes; }
int main() {
    Silence s; int n = 0; for (int i = 0; i < 10; ++i) n += s.look(true, false); ok("playing is nothing", n == 0); ok("a pause after it is a press", s.look(false, true) == Silence::Pressed);
    s.begin(); ok("13.60: paused from the first look is tried again", s.look(false, true) == Silence::Again); s.look(true, false); ok("and once more", s.look(false, true) == Silence::Again); n = 0; for (int i = 0; i < 200; ++i) n += s.look(false, true); ok("and then left alone, without stopping the music", n == 0);
    for (int i = 0; i < 4; ++i) s.look(true, false); ok("a source that came back counts again", s.look(false, true) == Silence::Pressed); s.begin(); ok("one that is only loading is nothing", s.look(false, false) == 0 && s.look(true, true) == 0);
    std::printf(failed ? "FAILED %d\n" : "all well\n", failed); return failed != 0;
}
