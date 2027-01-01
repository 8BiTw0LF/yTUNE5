#!/usr/bin/env python3
"""yTUNE5 loaded before the network is there, by somebody who is signed in: late.py DATA. app.py has signed in; YouTube is away at first (#1)"""
import json, os, pathlib, subprocess, sys, time, urllib.request
data = pathlib.Path(sys.argv[1]); failed = 0
def ask(p, base='http://127.0.0.1:8960'):
    with urllib.request.urlopen(urllib.request.Request(base+p, None, {'X-Music': '1'}), timeout=40) as r: b = r.read(); return json.loads(b) if b else None
def ok(what, yes, more=''):
    global failed; print(('ok   ' if yes else 'FAIL ')+what, '' if yes else more, flush=True); failed += not yes
away = lambda on: ask('/away?on=%d' % on, 'http://127.0.0.1:18800'); ids = lambda h: [t['id'] for t in h['shelves'][0]['tiles']] if h['shelves'] else []
away(1); app = subprocess.Popen(['build/pc/ytune5'], stderr=open(data.parent/'late.err', 'w'))
try:
    time.sleep(2); h = ask('/api/home'); ok('without the network there is only what is always there, and it says so', h['in'] and ids(h) == ['LM'] and not h['whole'], h)
    away(0); end = time.time()+12
    while time.time() < end and not h['whole']: time.sleep(.3); h = ask('/api/home')
    ok('the own lists come when the network does', h['in'] and h['whole'] and ids(h) == ['LM', 'PLown'] and len(h['shelves']) > 3, h)
    away(1); ask('/api/home?fresh=1'); time.sleep(1); h = ask('/api/home'); ok('and stay when it goes', ids(h) == ['LM', 'PLown'], h); away(0)
finally: app.kill()
err = (data.parent/'late.err').read_text(); ok('no errors', 'Sanitizer' not in err and 'runtime error' not in err, err[-1500:]); print('FAILED' if failed else 'all well', failed); sys.exit(bool(failed))
