#!/usr/bin/env python3
"""The program as the page and the card use it, against the made-up YouTube: app.py http://127.0.0.1:8960 YOUTUBE.LOG DATA"""
import http.client, json, pathlib, sys, time, urllib.error, urllib.parse, urllib.request
base, log, data = sys.argv[1], pathlib.Path(sys.argv[2]), pathlib.Path(sys.argv[3]); failed = 0
def ask(p, body=None, head={'X-Music': '1'}):
    try:
        with urllib.request.urlopen(urllib.request.Request(base+p, json.dumps(body).encode() if body is not None else None, head), timeout=40) as r: b = r.read(); return json.loads(b) if 'json' in r.headers['Content-Type'] else b
    except urllib.error.HTTPError as e: return e.code
def ok(what, yes, more=''):
    global failed; print(('ok   ' if yes else 'FAIL ')+what, '' if yes else more, flush=True); failed += not yes
def until(f, seconds=15):
    end = time.time()+seconds
    while time.time() < end:
        n = ask('/api/now')
        if f(n): return n
        time.sleep(.05)
    return n
do = lambda what, value=0, id='': ask('/api/do', {'what': what, 'value': value, 'id': id})
sid = lambda n: n['song']['id'] if n.get('song') else None

ok('the page', b'yTUNE5' in ask('/', head={})); ok('the icon', ask('/icon.png', head={})[:4] == b'\x89PNG')
ok("another site's page gets nothing", ask('/api/now', head={}) == 403); ok('nor a name that leads here', ask('/api/about', head={'X-Music': '1', 'Host': 'evil.example'}) == 401)
n = ask('/api/now'); ok('nothing plays at first', not n['any'] and not n['active'])
h = ask('/api/home'); titles = [s['title'] for s in h['shelves']]; ok('home without an account', titles == ['Quick picks', 'New releases', 'Later'] and not h['in'], titles)
ok("people's own videos stay out", [t['title'] for t in h['shelves'][0]['tiles']] == ['A single']); kinds = {t['title']: t for t in h['shelves'][1]['tiles']}; ok('album, list and artist', [kinds[k]['kind'] for k in ('The record', 'Hits', 'Somebody')] == ['album', 'list', 'artist'] and kinds['Hits']['id'] == 'PLpublic'); ok('large covers', kinds['Hits']['picture'].endswith('=w544-h544-l90-rj'), kinds['Hits'])
l = ask('/api/list?id=PLpublic&n=30&all=1'); ok('a long list is whole', l['whole'] and l['total'] == 131 and len(l['songs']) == 30 and l['title'] == 'Hits', l['total']); ok('a song in it', l['songs'][2] == {'id': 'song0000002', 'title': 'Song 2', 'artist': 'An artist', 'length': '3:07', 'picture': 'https://lh3.googleusercontent.com/Song 2=w544-h544-l90-rj'}, l['songs'][2])
a = ask('/api/list?id=MPREalbum1'); ok('an album has its artist and cover', a['total'] == 3 and a['songs'][1]['artist'] == 'The band' and 'record=' in a['songs'][1]['picture'], a)
ok('a list that is not there', ask('/api/list?id=PLnothing') == 502); ok('an id that is none', ask('/api/list?id=../../x') == 502)
s = ask('/api/search?q=blue%20%C3%A6'); ok('search', s['shelves'][0]['tiles'][0]['title'] == 'Found blue æ', s); ok('nothing found', ask('/api/search?q=nothing')['shelves'] == [])

cover = lambda u: ask('/api/picture?u='+urllib.parse.quote(u, safe='')); ok('a cover for the app under Games', cover(kinds['Hits']['picture'])[:4] == b'\x89PNG'); ok('but nothing from elsewhere', all(cover(u) == 404 for u in ('https://evil.example/a', 'http://lh3.googleusercontent.com/a', 'https://evil.example#.ytimg.com/', 'https://a@evil.example/.ytimg.com', 'https://ytimg.com.evil.example/a', 'file:///etc/passwd')))
w = ask('/words', head={}); tongue = json.loads((pathlib.Path(__file__).parent.parent/'lang/en.json').read_text()); ok("the texts are in the console's language", w == {'language': 'en', 'words': tongue} and ask('/api/about')['language'] == 'en' and ask('/api/about')['card']['now'] == tongue['nowPlaying'])
g = data/'data/homebrew/PPSA98960'; a = ask('/api/about'); ok('the app under Games is not there unless asked for', a['canGame'] and not a['game'] and not g.exists()); on = lambda x: ask('/api/game', {'on': x})
ok('it can be added', on(True) == {'ok': True} and ask('/api/about')['game'] and json.loads((g/'sce_sys/param.json').read_text())['applicationCategoryType'] == 0 and (g/'eboot.bin').stat().st_mode & 0o111 and not list(g.rglob('*.new')))
meta = data/'user/appmeta/PPSA98960'; meta.mkdir(parents=True); (meta/'pic0.dds').write_text('old'); (meta/'icon0.png').write_text('its own'); art = pathlib.Path(__file__).parent.parent/'app/sce_sys'
ok('its background is there, 4K', all((g/f'sce_sys/{n}.dds').read_bytes() == (art/f'{n}.dds').read_bytes() and (art/f'{n}.dds').stat().st_size == 148+3840*2160 for n in ('pic0', 'pic1'))); on(True); ok("and goes into the console's own copy, and nothing else does", (meta/'pic0.dds').read_bytes() == (art/'pic0.dds').read_bytes() and sorted(p.name for p in meta.iterdir()) == ['icon0.png', 'pic0.dds', 'pic1.dds'] and (meta/'icon0.png').read_text() == 'its own')
(g/'eboot.bin').write_text('old'); (g/'mine.txt').write_text('mine'); ok('an old file is replaced', on(True) == {'ok': True} and (g/'eboot.bin').read_text() != 'old'); ok("it can be taken away, and somebody else's file stays", on(False) == {'ok': True} and not ask('/api/about')['game'] and [p.name for p in g.rglob('*')] == ['mine.txt']); (g/'mine.txt').unlink(); ok('and is whole when it comes back', on(True) == {'ok': True} and on(False) == {'ok': True} and not g.exists())
on(True); p = g/'sce_sys/param.json'; new = p.read_text(); ok('it is added as one with HDR', json.loads(new)['attribute'] == 0x20000000); p.write_text('{"attribute": 0}'); ok('one that is there keeps the description it was added with', on(True) == {'ok': True} and p.read_text() == '{"attribute": 0}'); on(False); ok('and gets the new one when it is added anew', on(True) == {'ok': True} and p.read_text() == new); on(False)
ask('/api/tile', {'on': True}); on(True); a = ask('/api/about'); both = a['tile'] and a['game']; ask('/api/app', {}); time.sleep(.5); a = ask('/api/about'); ok('the tile under Media goes when the app is opened for the first time', both and a['game'] and not a['tile'], a)
ask('/api/tile', {'on': True}); ask('/api/app', {}); time.sleep(.5); ok('but not again, if somebody wants both', ask('/api/about')['tile']); ask('/api/tile', {'on': False}); ok('and comes back when the app is taken away', on(False) == {'ok': True} and ask('/api/about')['tile'] and not g.exists())
on(True); ok('the app can ask for it itself', ask('/api/game', {'on': 0, 'inside': 1}) == {'ok': True} and g.exists()); time.sleep(8.6); ok('and is gone after it has closed', not g.exists() and ask('/api/about')['tile']); ask('/api/app', {}); ok('nothing happens without it', ask('/api/about')['tile'])
ok('a list plays from its third song', ask('/api/play', {'list': 'PLpublic', 'index': 2, 'id': 'song0000002'}) == {'ok': True}); n = until(lambda n: n['at'] > 300); ok('it is heard', sid(n) == 'song0000002' and n['index'] == 2 and n['total'] == 131 and n['list'] == 'PLpublic' and n['name'] == 'Hits' and n['active'], n); ok('its length is the real one', abs(n['length']-24000) < 100, n['length'])
do('next'); n = until(lambda n: sid(n) == 'song0000003' and n['at'] > 200); ok('next', sid(n) == 'song0000003'); do('prev'); n = until(lambda n: sid(n) == 'song0000002' and n['at'] > 100); ok('previous', sid(n) == 'song0000002')
do('seek', 15000); n = until(lambda n: n['at'] > 15200 and not n['looking']); ok('seeking', 15000 < n['at'] < 17500, n['at']); do('pause'); a = ask('/api/now'); time.sleep(.6); b = ask('/api/now'); ok('paused stays where it is', b['paused'] and a['at'] == b['at'] and b['active'], (a['at'], b['at']))
do('toggle'); n = until(lambda n: n['at'] > b['at']+200); ok('and goes on there', not n['paused'] and b['at'] < n['at'] < b['at']+4000, (b['at'], n['at'])); do('prev'); n = until(lambda n: n['at'] < 3000); ok('previous late in a song starts it over', sid(n) == 'song0000002')
do('seek', 22500); n = until(lambda n: sid(n) == 'song0000003', 20); ok('the next one follows by itself', sid(n) == 'song0000003' and not n['paused'], n); do('repeat', 1); do('seek', 23000); time.sleep(2.2); n = ask('/api/now'); ok('repeat one', sid(n) == 'song0000003', n); do('repeat', 0)
do('shuffle', 1); n = ask('/api/now'); q = ask('/api/queue?n=500'); ids = [x['id'] for x in q['songs']]; ok('shuffle keeps what plays and all songs', sid(n) == 'song0000003' and ids[0] == 'song0000003' and len(set(ids)) == 131 and ids != sorted(ids), ids[:5]); do('shuffle', 0); n = ask('/api/now'); ok('and back in order', n['index'] == 3 and [x['id'] for x in ask('/api/queue?n=3')['songs']] == ['song0000000', 'song0000001', 'song0000002'], n)
song = {'id': 'found000001', 'title': 'Found', 'artist': 'Me'}; ask('/api/song', {**song, 'where': 'next'}); q = ask('/api/queue?from=3&n=3'); ok('play next', [x['id'] for x in q['songs']] == ['song0000003', 'found000001', 'song0000004'], q); do('jump', 4, 'found000001'); n = until(lambda n: sid(n) == 'found000001' and n['at'] > 100); ok('jumping', n['index'] == 4); do('remove', 99, 'found000001'); n = ask('/api/now'); ok('removing what plays goes on with the next', sid(n) == 'song0000004' and n['total'] == 131, n); ok('removing what is not there', do('remove', 3, 'nosuchsong1') == 400)
do('volume', 40); ok('volume', ask('/api/now')['volume'] == 40); do('volume', 100)

ask('/api/song', {**song, 'where': 'now'}); n = until(lambda n: n['total'] > 1); ok('one song goes on with songs like it', sid(n) == 'found000001' and n['total'] == 6 and ask('/api/queue?from=1&n=1')['songs'][0]['artist'] == 'A friend', n)
before = log.read_text().count('watch'); ask('/api/song', {'id': 'wall0000001', 'title': 'Wall', 'artist': 'Me', 'where': 'now'}); n = until(lambda n: sid(n) == 'wall0000001' and n['at'] > 300, 25); ok('another visitor is given the whole file', sid(n) == 'wall0000001' and 'opus, as VISIONOS' in (data/'log.txt').read_text().splitlines()[-1], (data/'log.txt').read_text().splitlines()[-4:]); do('seek', 11000); n = until(lambda n: n['at'] > 11500, 25); ok('and it goes on past the end of the pieces', sid(n) == 'wall0000001' and 11000 < n['at'] < 14000 and not n['error'], n)
ask('/api/song', {'id': 'given000001', 'title': 'Given', 'artist': 'Me', 'where': 'now'}); n = until(lambda n: sid(n) == 'given000001' and n['at'] > 300, 25); ok('who YouTube names while it refuses is let in', sid(n) == 'given000001' and not n['error'], n)
ask('/api/play', {'list': 'PLrobot', 'index': 0}); n = until(lambda n: n['paused'] and n['error'], 30); ok('where YouTube sees a robot, the list is not run through', sid(n) == 'robot000001' and n['paused'] and 'VPN' in n['error'], n)
ask('/api/song', {'id': 'dryup000001', 'title': 'Dry', 'artist': 'Me', 'where': 'now'}); n = until(lambda n: sid(n) == 'dryup000001' and n['at'] > 300, 25); n = until(lambda n: n['at'] > 11000, 30); ok('pieces that dry up: another way goes on where it stopped', sid(n) == 'dryup000001' and 11000 < n['at'] < 13000 and not n['error'], n)
ask('/api/play', {'list': 'PLparts', 'index': 0}); n = until(lambda n: n['at'] > 500, 25); ok('sound in pieces (SABR)', sid(n) == 'pieces00001', n); do('seek', 12000); n = until(lambda n: n['at'] > 12300, 25); ok('seeking in pieces', 12000 < n['at'] < 15000 and not n['error'], n); do('pause'); time.sleep(.2); do('play'); n = until(lambda n: n['at'] > 13500, 20); ok('pausing in pieces', sid(n) == 'pieces00001' and not n['error'], n)
do('next'); n = until(lambda n: sid(n) == 'parts000001' and n['at'] > 500, 30); ok('sound in parts (HLS)', sid(n) == 'parts000001' and not n['paused'], n); do('seek', 10000); n = until(lambda n: n['at'] > 10300, 25); ok('seeking in parts', 10000 <= n['at'] < 13500, n)
do('next'); n = until(lambda n: sid(n) != 'gone0000001' and n['at'] > 100, 40); ok('a song that is gone is skipped, with a word about it', sid(n) == 'half0000001' and 'unavailable' in n['error'], n)
ask('/api/signin', {}); a = {}
for _ in range(100):
    a = ask('/api/about')
    if a['code']: break
    time.sleep(.1)
ok('a code to sign in with', a['code'] == 'ABC-DEF-GHI' and a['where'] == 'www.youtube.com/activate' and a['codeQr'].startswith('<svg'), a)
for _ in range(100):
    a = ask('/api/about')
    if a['in']: break
    time.sleep(.1)
ok('signed in', a['in']); h = ask('/api/home'); titles = [s['title'] for s in h['shelves']]; ok('the own lists come first', titles[:2] == ['Your playlists', 'Your albums'] and [t['id'] for t in h['shelves'][0]['tiles']] == ['LM', 'PLown'] and h['shelves'][1]['tiles'][0]['kind'] == 'album', h['shelves'][:2])
l = ask('/api/list?id=LM'); ok('liked songs', l['total'] == 4 and l['songs'][0]['artist'] == 'A singer' and ask('/api/liked?ids=song0000300,song0000001') == {'song0000300': True, 'song0000001': False}, l); ok('a private list', ask('/api/list?id=PLown')['title'] == 'My own')
ok('like', ask('/api/like', {'id': 'song0000001', 'on': True}) == {'ok': True} and ask('/api/liked?ids=song0000001') == {'song0000001': True}); ok('the key is only readable for its owner', (data/'youtube/account.json').stat().st_mode & 0o77 == 0)
seen = log.read_text(); ok('no key goes where it does not belong', 'BAD' not in seen); ok('nothing that is not known', 'nothing at' not in seen, [x for x in seen.splitlines() if 'nothing at' in x][:3]); own = (data/'log.txt').read_text(); ok('no key in the log', 'ACCESS' not in own and 'REFRESH' not in own and 'ABC-DEF' not in own)
print('FAILED' if failed else 'all well', failed); sys.exit(bool(failed))
