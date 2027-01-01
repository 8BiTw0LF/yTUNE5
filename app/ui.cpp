// SPDX-License-Identifier: GPL-3.0-or-later
// The app's pages. Everything it knows comes from ytune5.elf, so the music card, a phone and this app always agree.
#include "ui.h"
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <new>
#include <pthread.h>
#include "covers.h"
#include "draw.h"
#include "sys.h"
#include "talk.h"

namespace ui {
using namespace sys; using draw::Box; using draw::Strong; using talk::Doc; using talk::Node; using talk::num; using talk::str;
namespace {
constexpr uint32_t kGround = 0xff100a0b, kRaised = 0xff1f1416, kLine = 0xff40282b, kInk = 0xfffff7f6, kQuiet = 0xffcbb0b1, kRed = 0xffe5131d, kHot = 0xffff6d62;
constexpr int kSide = 96, kTop = 132, kBar = 148, kTile = 232, kGap = 28, kRowsH = H - kTop - kBar;
// What the app says: the console's language, from ytune5.elf (lang/). It is kept, so that the app can speak it before that is there.
struct Word { const char *key, *say; Word *next; static Word *first; Word(const char *k, const char *english) : key(k), say(english), next(first) { first = this; } const char *operator()() const { return say; } }; Word *Word::first;
Word tTile{ "tile", "The app under Media" }, tTileOn{ "tileOn", "The tile is under Media on the home screen." }, tTileText{ "tileText", "Adds yTUNE5 under Media on the PS5’s home screen. The tile opens this page. The music needs ytune5.elf to be loaded after each restart." }, tTileAdd{ "tileAdd", "Add the tile" }, tTileGone{ "tileGone", "Remove the tile" }, tGame{ "game", "The app under Games" }, tGameBack{ "gameBack", "The tile under Media comes back, and this app closes." }, tGameGone{ "gameGone", "Remove the app" },
    tHome{ "home", "Home" }, tSearch{ "search", "Search" }, tQueue{ "queue", "Queue" }, tSettings{ "settings", "Settings" },
    tPlay{ "play", "Play" }, tShuffle{ "shuffle", "Shuffle" }, tLoading{ "loading", "Fetching…" }, tEmpty{ "empty", "YouTube sent nothing. Try again in a moment." },
    tRetry{ "retry", "Try again" }, tNoQueue{ "noQueue", "The queue is empty. Pick a song or a playlist, and it shows here." }, tClear{ "clear", "Empty the queue" }, tFind{ "find", "Search for music" },
    tSongs{ "songs", "Songs" }, tAlbums{ "albums", "Albums" }, tLists{ "playlists", "Playlists" }, tArtists{ "artists", "Artists" },
    tNoHits{ "noHits", "Nothing found for “%”" }, tNSongs{ "nSongs", "% songs" }, tNext{ "playNext", "Play next" }, tEnd{ "addEnd", "Add to the queue" },
    tRemove{ "remove", "Remove from the queue" }, tAdded{ "added", "Added to the queue" }, tFailed{ "failed", "That did not work" }, tNoLike{ "noLike", "Sign in to like songs" },
    tAway{ "notLoaded", "yTUNE5 is not loaded" }, tAwayText{ "notLoadedText", "Send ytune5.elf to the PS5, as after every restart. This app goes on by itself when it is there." }, tSignedOut{ "signedOut", "Sign in to see your playlists and liked songs." }, tSignIn{ "signin", "Sign in to YouTube" },
    tSignOut{ "signout", "Sign out" }, tIsIn{ "isIn", "Signed in to YouTube" }, tInText{ "inText", "Your playlists, albums and liked songs are in the music card and here." }, tWait{ "wait", "Asking YouTube for a code…" },
    tCode{ "codeText", "Open the address on your phone or PC, and enter the code:" }, tPhone{ "phone", "Control it from your phone" }, tPhoneText{ "phoneText", "Scan the code on the same network, or open the address and enter the key." }, tEndless{ "endless", "Go on with similar music when the queue ends" },
    tPlayback{ "playing", "Playback" }, tSound{ "state", "Sound output" }, tGoesOn{ "goesOn", "The music goes on when you close this app or start a game." }, hOpen{ "choose", "Choose" },
    hBack{ "back", "Back" }, hNow{ "nowPlaying", "Playing now" }, hPause{ "playPause", "Play / pause" }, hMore{ "more", "More" },
    tHdrText{ "hdrText", "Brighter, richer colours on an HDR TV." }, tHdrAuto{ "hdrAuto", "Automatic" }, tHdrOff{ "hdrOff", "Off" }, tHdrLight{ "hdrLight", "Brightness in HDR" }, tHdrNo{ "hdrNo", "The TV does not get HDR right now. Check HDR in the PS5’s settings." },
    tHdrClosed{ "hdrClosed", "This app was added to the PS5 without HDR. Remove it here, open yTUNE5 under Media, and add it again in Settings." }, hSong{ "songs", "Songs" }, hPages{ "pages", "Pages" };
const char *const iPlay = "M8 5v14l11-7z", *const iPause = "M6 5h4v14H6zM14 5h4v14h-4z", *const iNext = "M6 18l8.5-6L6 6zM16 6h2v12h-2z", *const iPrev = "M6 6h2v12H6zM9.5 12L18 18V6z", *const iMix = "M10.6 9.2L5.4 4 4 5.4l5.2 5.2zM14.5 4l2 2L4 18.6 5.4 20 18 7.5l2 2V4zM14.8 13.4l-1.4 1.4 3.1 3.2-2 2H20v-5.5l-2 2z",
    *const iAgain = "M7 7h10v3l4-4-4-4v3H5v6h2zM17 17H7v-3l-4 4 4 4v-3h12v-6h-2z", *const iHeart = "M12 21l-1.5-1.3C5.4 15.1 2 12 2 8.3 2 5.3 4.4 3 7.4 3 9.1 3 10.8 3.8 12 5.1c1.2-1.3 2.9-2.1 4.6-2.1C19.6 3 22 5.3 22 8.3c0 3.7-3.4 6.8-8.5 11.4z", *const iNote = "M14 17c0 2.2-1.8 4-4 4-2.2 0-4-1.8-4-4 0-2.2 1.8-4 4-4 2.2 0 4 1.8 4 4zM12 3h6v4h-4v10h-2z", *const iFind = "M14.2 15.6l1.4-1.4 5.2 5.2-1.4 1.4z";

void filled(char *to, size_t room, const char *s, const char *with) { const char *p = strchr(s, '%'); if (p) snprintf(to, room, "%.*s%s%s", int(p - s), s, with, p + 1); else snprintf(to, room, "%s", s); }
// ---- what plays
struct Now { bool any = false, paused = false, looking = false, shuffle = false, liked = false, endless = true; int index = 0, total = 0, repeat = 0, number = -1; double at = 0, length = 0, when = 0; char id[64] = "", title[300] = "", artist[300] = "", picture[700] = "", error[300] = "", name[200] = ""; };
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; pthread_cond_t some = PTHREAD_COND_INITIALIZER;
Now now_, heard; bool fresh; int gone;                 // heard: from the thread that asks. now_: the drawing thread's
void copy(char *to, size_t room, const char *s) { size_t n = strlen(s); if (n >= room) { n = room - 1; while (n && (uint8_t(s[n]) & 0xc0) == 0x80) --n; } memcpy(to, s, n); to[n] = 0; }
template <size_t N> void copy(char (&to)[N], const char *s) { copy(to, N, s); }
void look() {
    Doc d = talk::ask("/api/now"); Now n; const bool ok = d.code == 200 && d.root; const Node *r = d.root;
    if (ok) { const auto is = [&](const char *k) { return num(r, k) != 0; }; n.any = is("any"); n.paused = is("paused"); n.looking = is("looking"); n.shuffle = is("shuffle"); n.liked = is("liked"); n.endless = is("endless"); n.index = int(num(r, "index")); n.total = int(num(r, "total")); n.repeat = int(num(r, "repeat")); n.number = int(num(r, "number")); n.at = num(r, "at") / 1000; n.length = num(r, "length") / 1000; n.when = sys::now(); const Node *s = talk::at(r, "song"); copy(n.id, str(s, "id")); copy(n.title, str(s, "title")); copy(n.artist, str(s, "artist")); copy(n.picture, str(s, "picture")); copy(n.error, str(r, "error")); copy(n.name, str(r, "name")); }
    talk::drop(d); pthread_mutex_lock(&m); if (ok) { heard = n; fresh = true; gone = 0; } else ++gone; pthread_mutex_unlock(&m);
}
bool reload, knows;                                    // knows: which language the console has
bool speak(char *text) {                               // takes it over. Arabic needs its letters joined and turned, which the app's own drawing cannot: English there
    static Doc now; Doc d = talk::read(text, 200); const Node *w = talk::at(d.root, "words"); if (!w) { talk::drop(d); return false; } if (strcmp(str(d.root, "language"), "ar") == 0) { talk::drop(d); return true; }
    for (Word *x = Word::first; x; x = x->next) if (!draw::can(str(w, x->key))) { sys::log("%s: no letters for it here, so English it is", str(d.root, "language")); talk::drop(d); return true; }       // (rather that than empty places)
    for (Word *x = Word::first; x; x = x->next) if (*str(w, x->key)) x->say = str(w, x->key); now = d; return true;       // (the one before is not given back: a page may still show it)
}
void language() { int code; size_t n; char *t = talk::fetch("/words", nullptr, code, n); if (code != 200 || !t) { give(t); return; } keep("words.json", t, n); pthread_mutex_lock(&m); knows = speak(t); reload = true; pthread_mutex_unlock(&m); give(talk::fetch("/api/app", "{}", code, n)); }
void *looking(void *) { for (;;) { look(); if (!knows) language(); rest(1); } return nullptr; }

// ---- things to do, one after another
struct Task { char path[40]; char *body; const char *good; const char *bad; bool redraw; }; Task tasks[16]; int taskCount; const char *said; int left;
void *doing(void *) {
    for (;;) {
        pthread_mutex_lock(&m); while (!taskCount) pthread_cond_wait(&some, &m); const Task t = tasks[0]; memmove(tasks, tasks + 1, sizeof(Task) * size_t(--taskCount)); pthread_mutex_unlock(&m);
        int code; size_t n; give(talk::fetch(t.path, t.body, code, n)); give(t.body); look(); pthread_mutex_lock(&m); said = code == 200 ? t.good : t.bad; if (strcmp(t.path, "/api/game") == 0) left = code == 200 ? 1 : -1; reload |= t.redraw; pthread_mutex_unlock(&m);
    }
    return nullptr;
}
void post(const char *path, char *body, const char *good = nullptr, const char *bad = nullptr, bool redraw = false) { pthread_mutex_lock(&m); if (body && taskCount < 16) { Task &t = tasks[taskCount++]; copy(t.path, path); t.body = body; t.good = good; t.bad = bad ? bad : tFailed(); t.redraw = redraw; body = nullptr; pthread_cond_broadcast(&some); } pthread_mutex_unlock(&m); give(body); }
char *print(const char *format, ...) __attribute__((format(printf, 1, 2)));
char *print(const char *format, ...) { auto *b = static_cast<char *>(take(8192)); if (!b) return nullptr; va_list a; va_start(a, format); vsnprintf(b, 8192, format, a); va_end(a); return b; }
void act(const char *what, double value = 0, const char *id = "", bool redraw = false) { post("/api/do", print("{\"what\":\"%s\",\"value\":%.0f,\"id\":\"%s\"}", what, value, id), nullptr, nullptr, redraw); }

// ---- pages
enum Kind { HOME, SEARCH, QUEUE, SETTINGS, LIST, ARTIST };
enum Type { HEAD, TEXT, SHELF, SONG, TOP, BUTTONS, CODE, TOGGLE };
bool hdr = true; int nits = 300; void lights() { char t[20]; snprintf(t, sizeof(t), "%d %d", hdr, nits); keep("light", t, strlen(t)); light(hdr, nits); }
enum Do { RETRY = 1, SIGNIN, SIGNOUT, TOSETTINGS, CLEAR, PLAY, SHUFFLE, FIELD, KIND, ENDLESS, TILE, GAMEGONE, HDR, NITS };
struct Button { const char *text; int what, arg; };
struct Row { Type type; const char *text = "", *more = "", *code = "", *qr = ""; const Node *item[24] = {}; int n = 0, col = 0, index = 0, h = 0; float slide = 0; bool on = false; Button b[6] = {}; };
struct Page { Kind kind; char id[200] = "", title[300] = "", picture[700] = ""; Doc docs[64]; int docCount = 0; Row *rows = nullptr; int rowCount = 0, room = 0, focus = 0, serial = 0, total = 0, from = 0, number = -1, filter = 0; float scroll = 0; bool busy = false, whole = false, failed = false; double again = 0; };
Page *stack[24]; int deep; Page tabs[4] = { { HOME }, { SEARCH }, { QUEUE }, { SETTINGS } }; Page *page = &tabs[0]; int serials; char query[200];
struct Load { Page *page; int serial; char path[900]; Doc doc; bool done, used; }; Load loads[8];
void *loading(void *) {
    for (;;) {
        pthread_mutex_lock(&m); Load *l = nullptr; while (!l) { for (Load &x : loads) if (x.used && !x.done && x.serial > 0 && (!l || x.serial > l->serial)) l = &x; if (!l) pthread_cond_wait(&some, &m); } const int serial = l->serial; l->serial = -serial; char path[900]; copy(path, l->path); pthread_mutex_unlock(&m);
        const Doc d = talk::ask(path); pthread_mutex_lock(&m); l->doc = d; l->serial = serial; l->done = true; pthread_mutex_unlock(&m);
    }
    return nullptr;
}
void load(Page &p, const char *path) { pthread_mutex_lock(&m); Load *l = nullptr; for (Load &x : loads) if (!x.used) l = &x; if (l) { l->page = &p; l->serial = p.serial = ++serials; copy(l->path, path); l->done = false; l->used = true; p.busy = true; pthread_cond_broadcast(&some); } else { p.again = sys::now() + 1; } pthread_mutex_unlock(&m); }
void forget(Page &p) { for (int i = 0; i < p.docCount; ++i) talk::drop(p.docs[i]); p.docCount = p.rowCount = 0; p.total = p.from = 0; p.whole = false; }
Row &add(Page &p, Type type, int h) {
    if (p.rowCount == p.room) { const int more = p.room ? p.room * 2 : 32; auto *r = static_cast<Row *>(take(sizeof(Row) * size_t(more))); if (!r) return p.rows[p.rowCount - 1]; if (p.rowCount) memcpy(static_cast<void *>(r), p.rows, sizeof(Row) * size_t(p.rowCount)); give(p.rows); p.rows = r; p.room = more; }
    Row &r = *new (&p.rows[p.rowCount++]) Row{ type }; r.h = h; return r;
}
void words(Page &p, const char *s) { const int h = draw::lines(s, 0, 0, 27, 0, W - 2 * kSide, 38, false); add(p, TEXT, h + 22).text = s; }
void buttons(Page &p, Button a, Button b = {}, Button c = {}, Button d = {}, Button e = {}) { Row &r = add(p, BUTTONS, 96); for (const Button &x : { a, b, c, d, e }) if (x.text) r.b[r.n++] = x; }
void ask(Page &p) {
    char path[900], a[620]; p.again = 0;
    switch (p.kind) {
        case HOME: copy(path, "/api/home"); break;
        case SETTINGS: copy(path, "/api/about"); break;
        case QUEUE: p.number = now_.number; p.from = now_.index > 30 ? now_.index - 30 : 0; snprintf(path, sizeof(path), "/api/queue?n=300&from=%d", p.from); break;
        case SEARCH: { if (!*query) return; static const char *const kinds[] = { "", "albums", "playlists", "artists" }; talk::inAddress(a, sizeof(a), query); snprintf(path, sizeof(path), "/api/search?q=%s&kind=%s", a, kinds[p.filter]); break; }
        case ARTIST: talk::inAddress(a, sizeof(a), p.id); snprintf(path, sizeof(path), "/api/artist?id=%s", a); break;
        case LIST: talk::inAddress(a, sizeof(a), p.id); snprintf(path, sizeof(path), "/api/list?id=%s&from=%d&n=100", a, p.from); break;
    }
    load(p, path);
}
void searchRows(Page &p) { p.rowCount = 0; Row &f = add(p, BUTTONS, 100); f.n = 1; f.b[0] = { *query ? query : tFind(), FIELD, 0 }; buttons(p, { tSongs(), KIND, 0 }, { tAlbums(), KIND, 1 }, { tLists(), KIND, 2 }, { tArtists(), KIND, 3 }); }
void tilesOf(Page &p, const Node *shelves, bool grid) {
    for (const Node *s = shelves ? shelves->child : nullptr; s; s = s->next) {
        const Node *t = talk::at(s, "tiles"); if (!t || !t->child) continue; bool songs = true; for (const Node *x = t->child; x; x = x->next) songs &= strcmp(str(x, "kind"), "song") == 0;
        if (grid && songs) { for (const Node *x = t->child; x; x = x->next) { Row &r = add(p, SONG, 88); r.item[0] = x; r.n = 1; r.index = -1; } continue; }
        if (!grid && *str(s, "title")) add(p, HEAD, 64).text = str(s, "title"); const int most = grid ? 6 : 24; Row *r = nullptr; for (const Node *x = t->child; x; x = x->next) { if (!r || r->n == most) { if (r && !grid) break; r = &add(p, SHELF, kTile + 108); } r->item[r->n++] = x; }
    }
}
bool can(const Row &r) { return r.type == SHELF || r.type == SONG || r.type == TOP || r.type == BUTTONS || r.type == TOGGLE; }
void settle(Page &p) { if (p.focus >= p.rowCount) p.focus = p.rowCount - 1; if (p.focus < 0) p.focus = 0; for (int i = p.focus; i < p.rowCount; ++i) if (can(p.rows[i])) { p.focus = i; return; } for (int i = p.focus; i-- > 0;) if (can(p.rows[i])) { p.focus = i; return; } }
void arrived(Page &p, Doc d) {
    p.busy = false; p.failed = d.code != 200 || !d.root; if (p.failed) { talk::drop(d); if (p.kind == LIST && p.docCount) { p.whole = true; return; } forget(p); if (p.kind == SEARCH) searchRows(p); words(p, tEmpty()); buttons(p, { tRetry(), RETRY, 0 }); settle(p); return; }
    const Node *r = d.root;
    if (p.kind == LIST) {
        if (p.docCount == 64) { talk::drop(d); p.whole = true; return; } p.docs[p.docCount++] = d; const Node *songs = talk::at(r, "songs"); int n = 0; if (p.docCount == 1) { p.rowCount = 0; if (*str(r, "title")) copy(p.title, str(r, "title")); if (*str(r, "picture") && !*p.picture) copy(p.picture, str(r, "picture")); Row &t = add(p, TOP, 330); t.n = 2; t.b[0] = { tPlay(), PLAY, 0 }; t.b[1] = { tShuffle(), SHUFFLE, 0 }; }
        for (const Node *s = songs ? songs->child : nullptr; s; s = s->next, ++n) { if (!*p.picture) copy(p.picture, str(s, "picture")); Row &x = add(p, SONG, 88); x.item[0] = s; x.n = 1; x.index = p.from + n; }
        p.from += n; p.total = int(num(r, "total")); p.whole = !n || (num(r, "whole") != 0 && p.from >= p.total); settle(p); if (!p.whole) ask(p); return;
    }
    const int focus = p.focus, col = p.rowCount && p.focus < p.rowCount ? p.rows[p.focus].col : 0; const bool first = p.docCount == 0; const int from = p.from; const bool stay = p.kind == SETTINGS || (p.kind == QUEUE && !first); forget(p); p.from = from; p.docs[p.docCount++] = d;
    if (p.kind == HOME) { if (num(r, "whole") == 0) p.again = sys::now() + 5; if (num(r, "in") == 0) { words(p, tSignedOut()); buttons(p, { tSignIn(), SIGNIN, 0 }); } tilesOf(p, talk::at(r, "shelves"), false); if (p.rowCount < 3) { words(p, tEmpty()); buttons(p, { tRetry(), RETRY, 0 }); } }
    else if (p.kind == ARTIST) { tilesOf(p, talk::at(r, "shelves"), false); if (!p.rowCount) { words(p, tEmpty()); buttons(p, { tRetry(), RETRY, 0 }); } }
    else if (p.kind == SEARCH) { searchRows(p); const int before = p.rowCount; tilesOf(p, talk::at(r, "shelves"), true); if (p.rowCount == before) { static char none[500]; filled(none, sizeof(none), tNoHits(), query); words(p, none); } p.focus = p.rowCount > before && can(p.rows[before]) ? before : 0; p.scroll = 0; settle(p); return; }
    else if (p.kind == QUEUE) {
        p.total = int(num(r, "total")); const Node *songs = talk::at(r, "songs"); int n = 0, at = 0; if (!p.total) words(p, tNoQueue()); else { add(p, HEAD, 64).text = tQueue(); buttons(p, { tClear(), CLEAR, 0 }); for (const Node *s = songs ? songs->child : nullptr; s; s = s->next, ++n) { Row &x = add(p, SONG, 88); x.item[0] = s; x.n = 1; x.index = p.from + n; if (x.index == now_.index) at = p.rowCount - 1; } }
        p.focus = stay ? focus : at; settle(p); return;
    } else {
        const bool in = num(r, "in") != 0;
        add(p, HEAD, 64).text = in ? tIsIn() : tSignIn();
        if (in) { words(p, tInText()); buttons(p, { tSignOut(), SIGNOUT, 0 }); }
        else if (*str(r, "code")) { Row &c = add(p, CODE, 230); c.text = tCode(); c.more = str(r, "where"); c.code = str(r, "code"); c.qr = str(r, "codeQr"); }
        else if (num(r, "busy") != 0) words(p, tWait()); else { if (*str(r, "message")) words(p, str(r, "message")); buttons(p, { tSignIn(), SIGNIN, 0 }); }
        if (!in && (*str(r, "code") || num(r, "busy") != 0)) p.again = sys::now() + 2.5;
        add(p, HEAD, 84).text = tPlayback(); Row &t = add(p, TOGGLE, 88); t.text = tEndless(); t.n = 1; words(p, tGoesOn());
        if (*str(r, "phone")) { add(p, HEAD, 84).text = tPhone(); Row &c = add(p, CODE, 230); c.text = tPhoneText(); c.more = str(r, "phone"); c.code = str(r, "key"); c.qr = str(r, "phoneQr"); }
        add(p, HEAD, 84).text = "HDR"; words(p, !hdr ? tHdrText() : lit() == LightClosed ? tHdrClosed() : lit() == LightNo ? tHdrNo() : tHdrText()); buttons(p, { tHdrAuto(), HDR, 1 }, { tHdrOff(), HDR, 0 });
        if (hdr && lit() != LightClosed && lit() != LightNo) { words(p, tHdrLight()); buttons(p, { "200 nits", NITS, 200 }, { "250 nits", NITS, 250 }, { "300 nits", NITS, 300 }, { "400 nits", NITS, 400 }); }
        if (talk::at(r, "tile")) { const bool on = num(r, "tile") != 0; add(p, HEAD, 84).text = tTile(); words(p, on ? tTileOn() : tTileText()); if (*str(r, "tileWhy")) words(p, str(r, "tileWhy")); buttons(p, { on ? tTileGone() : tTileAdd(), TILE, !on }); }
        if (num(r, "game") != 0) { add(p, HEAD, 84).text = tGame(); words(p, tGameBack()); buttons(p, { tGameGone(), GAMEGONE, 0 }); }
        static char about[200]; snprintf(about, sizeof(about), "yTUNE5 %s. %s: %s", str(r, "version"), tSound(), str(r, "sound")); words(p, about);
    }
    if (stay) { p.focus = focus; settle(p); if (p.rowCount) p.rows[p.focus].col = col < p.rows[p.focus].n ? col : 0; } else { p.focus = 0; settle(p); }
}

// ---- moving about
bool big; int bigFocus = 3; char toast[200]; double toastUntil; bool dirty = true; int typing;
bool closing;                                          // the app is on its way out, once ytune5.elf has said yes
struct Menu { bool open = false; int focus = 0, n = 0, index = 0; bool queue = false; Node song; const Node *item = nullptr; char title[300]; } menu;
void say(const char *s) { copy(toast, s); toastUntil = sys::now() + 3; dirty = true; }
void show(Page *p) { page = p; if (!p->busy && (!p->docCount || p->failed || p->kind == SETTINGS || (p->kind == QUEUE && p->number != now_.number))) { if (p->kind == SEARCH && !p->rowCount) searchRows(*p); ask(*p); } dirty = true; }
int tab() { const Page *p = deep ? stack[0] : page; return int(p - tabs); }
void close(Page *p) { pthread_mutex_lock(&m); for (Load &l : loads) if (l.used && l.page == p) l.page = nullptr; pthread_mutex_unlock(&m); forget(*p); give(p->rows); give(p); }
void to(int i) { while (deep) { if (page >= tabs && page < tabs + 4) break; Page *p = page; page = stack[--deep]; close(p); } deep = 0; show(&tabs[(i + 4) % 4]); }
void enter(Kind kind, const Node *x) { if (deep == 24) return; void *at = take(sizeof(Page)); if (!at) return; Page *p = new (at) Page{ kind }; copy(p->id, str(x, "id")); copy(p->title, str(x, "title")); copy(p->picture, str(x, "picture")); stack[deep++] = page; show(p); }
void back() { if (big) { big = false; dirty = true; return; } if (!deep) return; Page *p = page; page = stack[--deep]; close(p); dirty = true; }
void song(const Node *x, const char *where) {
    char id[200], t[1200], a[1200], p[1500], l[40], artist[300]; const char *who = str(x, "artist"); if (!*who) { copy(artist, str(x, "detail")); if (char *c = strstr(artist, " • ")) *c = 0; who = artist; }
    talk::escaped(id, sizeof(id), str(x, "id")); talk::escaped(t, sizeof(t), str(x, "title")); talk::escaped(a, sizeof(a), who); talk::escaped(p, sizeof(p), str(x, "picture")); talk::escaped(l, sizeof(l), str(x, "length"));
    post("/api/song", print("{\"id\":\"%s\",\"title\":\"%s\",\"artist\":\"%s\",\"picture\":\"%s\",\"length\":\"%s\",\"where\":\"%s\"}", id, t, a, p, l, where), strcmp(where, "now") ? tAdded() : nullptr);
}
void playList(const char *list, int index, const char *id, bool mixed) { char a[400], b[200]; talk::escaped(a, sizeof(a), list); talk::escaped(b, sizeof(b), id); post("/api/play", print("{\"list\":\"%s\",\"index\":%d,\"id\":\"%s\",\"shuffle\":%s}", a, index, b, mixed ? "true" : "false")); }
void press(const Button &b) {
    switch (b.what) {
        case RETRY: ask(*page); break; case SIGNIN: post("/api/signin", print("{}"), nullptr, nullptr, true); if (page->kind != SETTINGS) to(3); break; case SIGNOUT: post("/api/signout", print("{}"), nullptr, nullptr, true); forget(tabs[0]); break;
        case CLEAR: act("clear", 0, "", true); break; case PLAY: playList(page->id, 0, "", false); break; case SHUFFLE: playList(page->id, 0, "", true); break;
        case HDR: hdr = b.arg; lights(); ask(*page); break; case NITS: nits = b.arg; lights(); dirty = true; break;
        case TILE: post("/api/tile", print("{\"on\":%d}", b.arg), nullptr, nullptr, true); break; case GAMEGONE: post("/api/game", print("{\"on\":0,\"inside\":1}"), "", nullptr); closing = true; break;
        case FIELD: typing = keyboard(tFind(), query) ? 1 : 0; if (!typing) say(tFailed()); break; case KIND: page->filter = b.arg; ask(*page); break; default: break;
    }
}
void choose() {
    if (!page->rowCount) return; Row &r = page->rows[page->focus]; const Node *x = r.item[r.col];
    if (r.type == SHELF) { const char *k = str(x, "kind"); if (!strcmp(k, "song")) song(x, "now"); else enter(!strcmp(k, "artist") ? ARTIST : LIST, x); }
    else if (r.type == SONG) { if (page->kind == LIST) playList(page->id, r.index, str(x, "id"), false); else if (page->kind == QUEUE) act("jump", r.index, str(x, "id")); else song(x, "now"); }
    else if (r.type == BUTTONS || r.type == TOP) press(r.b[r.col]); else if (r.type == TOGGLE) { now_.endless = !now_.endless; act("endless", now_.endless); }
}
bool isSong() { if (!page->rowCount) return false; const Row &r = page->rows[page->focus]; return r.type == SONG || (r.type == SHELF && !strcmp(str(r.item[r.col], "kind"), "song")); }
void more() { if (!isSong() || page->busy) return; const Row &r = page->rows[page->focus]; const Node *x = r.item[r.col]; menu.open = true; menu.focus = 0; menu.item = x; menu.queue = page->kind == QUEUE; menu.index = r.index; menu.n = menu.queue ? 3 : 2; copy(menu.title, str(x, "title")); }
double place() { const double p = now_.at + (now_.paused || now_.looking ? 0 : sys::now() - now_.when); return now_.length > 0 && p > now_.length ? now_.length : p; }
void seek(double by) { if (now_.length <= 0) return; double t = place() + by; t = t < 0 ? 0 : t > now_.length - 1 ? now_.length - 1 : t; now_.at = t; now_.when = sys::now(); act("seek", t * 1000); }
void like() { char id[200]; talk::escaped(id, sizeof(id), now_.id); post("/api/like", print("{\"id\":\"%s\",\"on\":%s}", id, now_.liked ? "false" : "true"), nullptr, tNoLike()); }
void toggle() { if (!now_.any) return; const double p = place(); now_.at = p; now_.when = sys::now(); now_.paused = !now_.paused; act(now_.paused ? "pause" : "play"); }
void keys(uint32_t k, uint32_t r) {
    if (k & Square) toggle(); if (k & L2) act("prev"); if (k & R2) act("next");
    if (menu.open) { if (r & Up) menu.focus = (menu.focus + menu.n - 1) % menu.n; if (r & Down) menu.focus = (menu.focus + 1) % menu.n; if (k & (Circle | Options)) menu.open = false; if (k & Cross) { menu.open = false; if (menu.focus == 2) act("remove", menu.index, str(menu.item, "id"), true); else song(menu.item, menu.focus ? "end" : "next"); } return; }
    if (k & Triangle && now_.any) { big = !big; bigFocus = 3; }
    if (big) {
        if (k & Circle) big = false; if (bigFocus < 0) { if (r & Left) seek(-10); if (r & Right) seek(10); if (k & Down) bigFocus = 3; return; }
        if (r & Left && bigFocus > 0) --bigFocus; if (r & Right && bigFocus < 5) ++bigFocus; if (k & Up) bigFocus = -1;
        if (k & Cross) switch (bigFocus) { case 0: like(); break; case 1: now_.shuffle = !now_.shuffle; act("shuffle", now_.shuffle); break; case 2: act("prev"); break; case 3: toggle(); break; case 4: act("next"); break; case 5: now_.repeat = now_.repeat == 0 ? 2 : now_.repeat == 2 ? 1 : 0; act("repeat", now_.repeat); break; default: break; }
        return;
    }
    if (k & L1) return to(tab() + 3); if (k & R1) return to(tab() + 1); if (k & Touch) { to(1); return press({ "", FIELD, 0 }); } if (k & Circle) return back();
    if (page->rowCount) { Row &x = page->rows[page->focus]; if (r & Left && x.col > 0) --x.col; if (r & Right && x.col < x.n - 1) ++x.col; if (r & Up) for (int i = page->focus; i-- > 0;) if (can(page->rows[i])) { page->focus = i; break; } if (r & Down) for (int i = page->focus + 1; i < page->rowCount; ++i) if (can(page->rows[i])) { page->focus = i; break; } }
    if (k & Options) more(); if (k & Cross) choose();
}

// ---- drawing
void art(const char *url, int x, int y, int size, int round) { if (const draw::Picture *p = covers::get(url, size)) draw::picture(*p, x, y, round); else { draw::fill({ x, y, size, size }, 0xff3a1216, round); draw::icon(iNote, x + size / 4, y + size / 4, size / 2, 0xff7a2a31); } }
void qr(const char *svg, int x, int y, int size) { const char *v = strstr(svg, "viewBox='0 0 "); const int n = v ? atoi(v + 13) : 0; if (n < 10) return; const int s = size / n, o = (size - s * n) / 2; draw::fill({ x, y, size, size }, 0xffffffff, 10); if (!(v = strstr(v, " d='"))) return; for (v += 4; *v == 'M';) { const int a = atoi(++v); while (*v != ',' && *v) ++v; const int b = *v ? atoi(++v) : 0; draw::fill({ x + o + a * s, y + o + b * s, s, s }, 0xff000000); while (*v && *v != 'M' && *v != '\'') ++v; } }
int buttonsAt(const Row &r, int x, int y, bool on, int filter) { for (int i = 0; i < r.n; ++i) { const Button &b = r.b[i]; const bool field = b.what == FIELD, strong = b.what == PLAY || b.what == SIGNIN || (b.what == KIND && b.arg == filter) || (b.what == HDR && b.arg == hdr) || (b.what == NITS && b.arg == nits); const int w = field ? 900 : draw::width(b.text, 28, Strong) + 56; draw::fill({ x, y, w, 64 }, strong ? kRed : kRaised, 14); if (!strong) draw::ring({ x, y, w, 64 }, kLine, 2, 14); if (field) { draw::icon(iFind, x + 20, y + 15, 34, kQuiet); draw::ring({ x + 23, y + 18, 23, 23 }, kQuiet, 3, 12); } draw::text(b.text, x + (field ? 72 : 28), y + 42, 28, field && !*query ? kQuiet : kInk, field ? draw::Text : Strong, field ? 800 : 0); if (on && i == r.col) draw::ring({ x - 7, y - 7, w + 14, 78 }, kInk, 4, 20); x += w + 20; } return x; }
void clock(char *b, size_t n, double s) { const int t = s > 0 ? int(s) : 0; if (t >= 3600) snprintf(b, n, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60); else snprintf(b, n, "%d:%02d", t / 60, t % 60); }
void row(Page &p, Row &r, int y, bool on) {
    switch (r.type) {
        case HEAD: draw::text(r.text, kSide, y + r.h - 22, 34, kInk, Strong, W - 2 * kSide); break;
        case TEXT: draw::lines(r.text, kSide, y + 34, 27, kQuiet, W - 2 * kSide, 38); break;
        case SHELF: { const float want = r.col > 5 ? float((r.col - 5) * (kTile + kGap)) : 0; if (fabsf(want - r.slide) > .5f) { r.slide += (want - r.slide) * .28f; dirty = true; } else r.slide = want;
            for (int i = 0; i < r.n; ++i) { const int x = kSide + i * (kTile + kGap) - int(r.slide); if (x > W || x < -kTile) continue; const Node *t = r.item[i]; const bool round = !strcmp(str(t, "kind"), "artist"), here = on && i == r.col; art(str(t, "picture"), x, y + 10, kTile, round ? kTile / 2 : 14); if (here) draw::ring({ x - 8, y + 2, kTile + 16, kTile + 16 }, kInk, 5, round ? kTile / 2 + 8 : 21); const uint32_t c = !strcmp(str(t, "id"), now_.id) && now_.any ? kHot : here ? 0xffffffff : kInk; draw::text(str(t, "title"), x, y + kTile + 48, 26, c, Strong, kTile); draw::text(str(t, "detail"), x, y + kTile + 80, 22, kQuiet, draw::Text, kTile); } break; }
        case SONG: { const Node *s = r.item[0]; const bool plays = now_.any && !strcmp(str(s, "id"), now_.id) && (p.kind != QUEUE || r.index == now_.index); if (on) { draw::fill({ kSide - 16, y + 2, W - 2 * kSide + 32, 84 }, kRaised, 14); draw::ring({ kSide - 16, y + 2, W - 2 * kSide + 32, 84 }, kInk, 4, 14); } int x = kSide; if (r.index >= 0) { char n[16]; snprintf(n, sizeof(n), "%d", r.index + 1); draw::text(n, x + 56 - draw::width(n, 24), y + 53, 24, plays ? kHot : kQuiet); x += 84; } art(str(s, "picture"), x, y + 12, 64, 8); x += 88; const char *who = *str(s, "artist") ? str(s, "artist") : str(s, "detail"); draw::text(str(s, "title"), x, y + 39, 27, plays ? kHot : kInk, Strong, W - kSide - 140 - x); draw::text(who, x, y + 70, 22, kQuiet, draw::Text, W - kSide - 140 - x); const char *l = str(s, "length"); draw::text(l, W - kSide - 8 - draw::width(l, 24), y + 53, 24, kQuiet); break; }
        case TOP: { art(p.picture, kSide, y + 14, 280, 16); draw::text(p.title, kSide + 324, y + 110, 58, kInk, Strong, W - 2 * kSide - 330); char n[60]; if (p.total) { char k[12]; snprintf(k, sizeof(k), "%d", p.total); filled(n, sizeof(n), tNSongs(), k); draw::text(n, kSide + 324, y + 162, 28, kQuiet); } buttonsAt(r, kSide + 324, y + 216, on, 0); break; }
        case BUTTONS: buttonsAt(r, kSide, y + 12, on, p.filter); break;
        case TOGGLE: { if (on) draw::ring({ kSide - 16, y + 2, 1180, 84 }, kInk, 4, 14); draw::fill({ kSide + 4, y + 26, 68, 36 }, now_.endless ? kRed : kLine, 18); draw::fill({ kSide + (now_.endless ? 40 : 8), y + 30, 28, 28 }, kInk, 14); draw::text(r.text, kSide + 100, y + 54, 28, kInk); break; }
        case CODE: qr(r.qr, kSide, y + 10, 200); draw::text(r.text, kSide + 236, y + 58, 27, kQuiet); draw::text(r.more, kSide + 236, y + 106, 32, kInk, Strong); draw::text(r.code, kSide + 236, y + 176, 54, kInk, Strong); break;
    }
}
int hint(int kind, const char *text, int right) {      // 0 cross, 1 circle, 2 square, 3 triangle, else its name. Gives where the next one ends
    static const char *const names[] = { "", "", "", "", "OPTIONS", "L1  R1", "L2  R2" }; const int w = draw::width(text, 22); int x = right - w; draw::text(text, x, H - 22, 22, kQuiet);
    if (kind < 4) { x -= 42; static const char *const s[] = { "M7 5.600L5.600 7l5 5-5 5L7 18.400l5-5 5 5 1.400-1.400-5-5 5-5L17 5.600l-5 5z", "", "M6 6h12v12H6zM8 8v8h8V8z", "M12 4l9 15H3zM12 8L6.500 17h11z" }; draw::ring({ x, H - 45, 32, 32 }, kQuiet, 2, 16); if (kind == 1) draw::ring({ x + 8, H - 37, 16, 16 }, kInk, 2, 8); else draw::icon(s[kind], x + 5, H - 40 - (kind == 3 ? 1 : 0), 22, kInk); }
    else { const int n = draw::width(names[kind], 18, Strong) + 20; x -= n + 10; draw::ring({ x, H - 44, n, 30 }, kQuiet, 2, 8); draw::text(names[kind], x + 10, H - 23, 18, kInk, Strong); }
    return x - 34;
}
void progress(int x, int y, int w, int h, bool on) { draw::fill({ x, y, w, h }, kLine, h / 2); if (now_.length > 0) { const int f = int(place() / now_.length * w); draw::fill({ x, y, f > h ? f : h, h }, kRed, h / 2); if (on) draw::fill({ x + f - 14, y + h / 2 - 14, 28, 28 }, kInk, 14); } }
void drawBig() {
    static uint32_t *behind; static char whose[700] = "?"; static bool done; if (!behind) behind = static_cast<uint32_t *>(take(size_t(W) * H * 4)); const draw::Picture *c = covers::get(now_.picture, 600);
    if (behind) { if (strcmp(whose, now_.picture) || (c && !done)) { copy(whose, now_.picture); done = c != nullptr; draw::haze(c ? *c : draw::Picture(), behind); } memcpy(draw::screen, behind, size_t(W) * H * 4); } else draw::fill({ 0, 0, W, H }, kGround);
    art(now_.picture, 150, 200, 600, 24); const int x = 850, w = W - x - 150; if (*now_.name) draw::text(now_.name, x, 300, 28, kQuiet, Strong, w); draw::text(now_.title, x, 400, 68, kInk, Strong, w); draw::text(now_.artist, x, 462, 38, kQuiet, draw::Text, w); if (*now_.error) draw::text(now_.error, x, 520, 26, kHot, draw::Text, w);
    char t[24]; progress(x, 576, w, 10, bigFocus < 0); if (bigFocus < 0) draw::ring({ x - 14, 552, w + 28, 58 }, kInk, 4, 20); clock(t, sizeof(t), place()); draw::text(t, x, 640, 24, kQuiet); clock(t, sizeof(t), now_.length); draw::text(t, x + w - draw::width(t, 24), 640, 24, kQuiet);
    const char *const icons[] = { iHeart, iMix, iPrev, now_.paused ? iPlay : iPause, iNext, iAgain }; const bool lit[] = { now_.liked, now_.shuffle, false, false, false, now_.repeat > 0 };
    for (int i = 0; i < 6; ++i) { const int s = i == 3 ? 112 : 84, cx = x + 50 + i * (w - 100) / 5, y = 762; if (i == 3) draw::fill({ cx - s / 2, y - s / 2, s, s }, kInk, s / 2); const int z = i == 3 ? 60 : 46; draw::icon(icons[i], cx - z / 2, y - z / 2, z, i == 3 ? kGround : lit[i] ? kHot : i == 2 || i == 4 ? kInk : kQuiet); if (i == 5 && now_.repeat == 1) draw::text("1", cx + 24, y - 14, 22, kHot, Strong); if (i == bigFocus) draw::ring({ cx - s / 2 - 8, y - s / 2 - 8, s + 16, s + 16 }, kInk, 4, s / 2 + 8); }
    int r = W - kSide; r = hint(1, hBack(), r); r = hint(0, hOpen(), r); r = hint(6, hSong(), r); hint(2, hPause(), r);
}
void drawAll() {
    draw::clip(); if (gone > 2) { draw::fill({ 0, 0, W, H }, kGround); draw::fill({ W / 2 - 70, 300, 140, 140 }, kRed, 30); draw::icon(iNote, W / 2 - 45, 325, 90, kInk); draw::text(tAway(), (W - draw::width(tAway(), 52, Strong)) / 2, 530, 52, kInk, Strong); draw::lines(tAwayText(), W / 2 - 420, 600, 30, kQuiet, 840, 44); return; }
    if (big && now_.any) { drawBig(); } else {
        draw::fill({ 0, 0, W, H }, kGround); draw::clip({ 0, kTop, W, kRowsH }); Page &p = *page; int total = 0, at = 0; for (int i = 0; i < p.rowCount; ++i) { if (i == p.focus) at = total; total += p.rows[i].h; }
        if (p.rowCount) { int first = at; for (int i = p.focus; i-- > 0 && !can(p.rows[i]);) first -= p.rows[i].h; float want = float(at + p.rows[p.focus].h / 2 - kRowsH / 2); if (want > float(first - 20)) want = float(first - 20); if (float(at + p.rows[p.focus].h - kRowsH) > want) want = float(at + p.rows[p.focus].h - kRowsH + 10); if (p.rows[p.focus].type == SONG) want = float(at + 44 - kRowsH / 2); const float most = float(total + 30 - kRowsH); if (want > most) want = most; if (want < 0) want = 0; if (fabsf(want - p.scroll) > .5f) { p.scroll += (want - p.scroll) * .25f; dirty = true; } else p.scroll = want; }
        int y = kTop + 14 - int(p.scroll); for (int i = 0; i < p.rowCount; y += p.rows[i++].h) if (y < H - kBar && y + p.rows[i].h > kTop) row(p, p.rows[i], y, i == p.focus && !menu.open);
        if (p.busy && (!p.rowCount || (p.kind == SEARCH && !p.docCount))) draw::text(tLoading(), kSide, y + 60, 30, kQuiet);
        draw::clip(); draw::fill({ 0, 0, W, kTop - 12 }, kGround); draw::fill({ 0, kTop - 12, W, 2 }, kLine); draw::fill({ kSide, 32, 56, 56 }, kRed, 14); draw::text("yT", kSide + 9, 73, 32, 0xffffffff, Strong); int x = kSide + 92; const Word *const names[] = { &tHome, &tSearch, &tQueue, &tSettings }; for (int i = 0; i < 4; ++i) { const int w = draw::width((*names[i])(), 28, Strong); if (i == tab()) draw::fill({ x - 4, 34, w + 44, 54 }, kRaised, 12); draw::text((*names[i])(), x + 18, 70, 28, i == tab() ? kInk : kQuiet, Strong); x += w + 56; }
        if (deep && p.kind == ARTIST) draw::text(p.title, x + 30, 70, 28, kQuiet, draw::Text, W - x - 130);
        draw::fill({ 0, H - kBar, W, kBar }, kRaised); draw::fill({ 0, H - kBar, W, 2 }, kLine);
        if (now_.any) { progress(0, H - kBar - 2, W, 6, false); art(now_.picture, kSide, H - 130, 112, 10); draw::text(now_.title, kSide + 136, H - 90, 28, kInk, Strong, 640); draw::text(*now_.error ? now_.error : now_.artist, kSide + 136, H - 56, 23, *now_.error ? kHot : kQuiet, draw::Text, 640); char a[24], b[24], t[52]; clock(a, sizeof(a), place()); clock(b, sizeof(b), now_.length); snprintf(t, sizeof(t), "%s / %s", a, b); draw::icon(now_.paused ? iPause : iPlay, W - kSide - 40, H - 124, 40, kInk); draw::text(t, W - kSide - 60 - draw::width(t, 24), H - 96, 24, kQuiet); }
        int r = W - kSide; if (deep) r = hint(1, hBack(), r); r = hint(0, hOpen(), r); if (now_.any) { r = hint(3, hNow(), r); r = hint(2, hPause(), r); } if (isSong()) r = hint(4, hMore(), r); hint(5, hPages(), r);
    }
    if (menu.open) { draw::fill({ 0, 0, W, H }, 0xa0000000); const int w = 640, h = 130 + menu.n * 76, x = (W - w) / 2, y = (H - h) / 2; draw::fill({ x, y, w, h }, 0xff2b1a1d, 20); draw::ring({ x, y, w, h }, kLine, 2, 20); draw::text(menu.title, x + 36, y + 62, 30, kInk, Strong, w - 72); const Word *const e[] = { &tNext, &tEnd, &tRemove }; for (int i = 0; i < menu.n; ++i) { const Box b{ x + 20, y + 96 + i * 76, w - 40, 68 }; if (i == menu.focus) { draw::fill(b, kLine, 12); draw::ring(b, kInk, 4, 12); } draw::text((*e[i])(), b.x + 24, b.y + 44, 28, kInk); } }
    if (sys::now() < toastUntil) { const int w = draw::width(toast, 28) + 64; const Box b{ (W - w) / 2, H - kBar - 96, w, 68 }; draw::fill(b, 0xff2b1a1d, 16); draw::ring(b, kLine, 2, 16); draw::text(toast, b.x + 32, b.y + 44, 28, kInk); }
}
}

bool start() {
    draw::screen = static_cast<uint32_t *>(take(size_t(W) * H * 4)); if (!draw::screen || !draw::start()) return false;
    size_t n; if (char *t = kept("light", n)) { int on = 1, v = 300; if (sscanf(t, "%d %d", &on, &v) == 2) { hdr = on != 0; nits = v < 200 ? 200 : v > 400 ? 400 : v; } give(t); } light(hdr, nits);
    if (char *t = kept("words.json", n)) speak(t); language(); reload = false; look();
    covers::start(); bool ok = sys::thread(looking, nullptr) && sys::thread(doing, nullptr); for (int i = 0; i < 2; ++i) ok &= sys::thread(loading, nullptr); return ok;
}
bool frame(uint32_t pressed, uint32_t repeated) {
    static bool first = true, away = false; static double drawn = 0; pthread_mutex_lock(&m); const int was = now_.number; const bool out = gone > 2;
    if (fresh) { char old[64]; copy(old, now_.id); now_ = heard; fresh = false; dirty = true; } Load done[8]; int n = 0; for (Load &l : loads) if (l.used && l.done) { done[n++] = l; l.used = false; } if (left && closing) { if (left > 0) sys::leave("taken off the home screen"); closing = false; left = 0; } if (said) { const char *s = said; said = nullptr; say(s); } const bool redo = reload; reload = false; pthread_mutex_unlock(&m);
    if (first) { first = false; show(&tabs[0]); }
    if (away && !out) { covers::again(); if (!page->busy) ask(*page); dirty = true; } if (away != out) dirty = true; away = out;
    for (int i = 0; i < n; ++i) { if (done[i].page && done[i].page->serial == done[i].serial) { if (menu.open && done[i].page == page) menu.open = false; arrived(*done[i].page, done[i].doc); } else talk::drop(done[i].doc); dirty = true; }
    static Light lit = sys::lit(); if (lit != sys::lit()) { lit = sys::lit(); if (page->kind == SETTINGS && !page->busy) ask(*page); }
    if (redo || (page->kind == QUEUE && was != now_.number && !page->busy) || (page->again > 0 && sys::now() > page->again && !page->busy)) ask(*page);
    if (big && !now_.any) big = false; if (covers::changed()) dirty = true;
    if (typing) { char t[200]; const int k = keyboardSays(t, sizeof(t)); if (k) { typing = 0; dirty = true; if (k > 0 && *t) { copy(query, t); Page &p = tabs[1]; p.filter = 0; if (page != &p) to(1); searchRows(p); ask(p); } } }
    else if ((pressed | repeated) && !out) { keys(pressed, repeated); dirty = true; }
    static double toasted = 0; if (toasted != toastUntil && sys::now() > toastUntil) { toasted = toastUntil; dirty = true; }
    if (!dirty && sys::now() - drawn < (now_.any && !now_.paused ? .25 : 1)) return false;
    dirty = false; drawn = sys::now(); drawAll(); return true;
}
}
