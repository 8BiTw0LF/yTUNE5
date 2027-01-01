/*
 * Runs inside the PS5's own music card, before Sony's code.
 *
 * Sony's card asks Sony's servers what Spotify has to show, and the console what plays. This script answers both with what
 * yTUNE5 has: its lists and songs, what plays now, and where in the song it is. The card's buttons go to yTUNE5,
 * and its name and logo stand where Spotify's stood. Everything that is drawn stays Sony's own code. The placeholder PSN token never
 * leaves the console: a request that carries it and is not answered here fails with the original sign-in error.
 *
 * After ps5-spotify-card by Maksio2019 (MIT, see LICENSE.ps5-spotify-card), and YTune by Tonitsu-oss (GPL-3.0), which found out how the
 * card works without the Spotify app. New here: the card does not depend on what the console says about the silent source, so play and
 * pause, the time and the names are right also where the console does not know the source (firmware 14); shuffle play; and the heart.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
(function (g) {
  'use strict';
  if (g.__ytune5) return;
  try { install(g); } catch (e) { g.__ytune5 = g.__ytune5 || { failed: String(e) }; }

  function install(g) {

  var HERE = 'http://127.0.0.1:8960', NAME = 'yTUNE5', LOGO = HERE + '/icon.png'; /* kPort in src/api.h */
  var P = 'apple';                                   /* whose place it takes: Sony's name for the service, and what our addresses begin with */
  var FAKE_PSN = 'ytune5-no-psn';
  var realFetch = g.fetch;
  var psnError = null;
  var S = g.__ytune5 = { version: 1, log: [] };

  function log() {
    var line = [].slice.call(arguments).join(' ');
    S.log.push(line);
    if (S.log.length > 200) S.log.shift();
    if (S.onLog) try { S.onLog(line); } catch (e) {}
  }

  /* yTUNE5 on this console. */
  function ask(p, body) {
    var init = { headers: { 'X-Music': '1' } };
    if (body) { init.method = 'POST'; init.body = JSON.stringify(body); init.headers['Content-Type'] = 'application/json'; }
    return within(realFetch.call(g, HERE + p, init), 25000, NAME).then(function (r) {
      if (!r.ok) { var e = new Error(p.split('?')[0] + ' answered ' + r.status); e.status = r.status; throw e; }
      return r.json();
    });
  }

  function within(promise, ms, what) {
    return new Promise(function (ok, bad) {
      var t = setTimeout(function () { bad(new Error(what + ' timed out')); }, ms);
      promise.then(function (v) { clearTimeout(t); ok(v); }, function (e) { clearTimeout(t); bad(e); });
    });
  }

  function uriType(uri) {
    if (/^apple:(user:[^:]+:)?collection(:|$)/.test(uri)) return /your-episodes/.test(uri) ? 'episodes' : 'liked';
    var m = /^apple:(?:user:[^:]+:)?(playlist|album|artist|show|track|episode):/.exec(uri || '');
    return m ? m[1] : null;
  }

  /* ---- Plain items to the card's format ---- */

  var CARD_TYPE = { liked: 'liked_songs_collection', episodes: 'episode_collection' };

  function card(item, contextUri, index) {
    var track = item.type === 'track' || item.type === 'episode';
    var out = {
      id: lastPart(item.uri), name: item.name, cardType: CARD_TYPE[item.type] || item.type,
      metadata: {
        artists: item.artists,
        partnerOffers: [{
          partnerName: P, contextUri: contextUri || item.uri, explicit: !!item.explicit, inLibrary: false,
          isPlayable: item.playable !== false, partnerDeepLink: item.uri
        }]
      }
    };
    if (track) out.metadata.partnerOffers[0].trackUri = item.uri;
    if (item.image) out.metadata.imagePrimary = { url: item.image };
    if (item.total != null) out.total = out.songCount = item.total;
    if (item.duration) out.metadata.runLength = item.duration;
    if (item.description) out.metadata.descriptionShort = item.description;
    return out;
  }

  function homeCard(shelves) {
    return { partnerName: P, strands: shelves.map(function (s) {
      return { id: s.id, name: s.name, partnerName: P, cards: s.items.map(function (i) { return card(i); }) };
    }) };
  }

  /* ---- yTUNE5's lists and songs. YouTube's ids stand in Spotify's addresses: the card only takes those ---- */

  var QUEUE = 'ytune5queue', MARK = '#vm:', shelves = null, lists = {}, songs = {}, songCount = 0;
  function lastPart(uri) { return uri.split('#')[0].split(':').pop(); }
  function songItem(x) { return { uri: P + ':track:' + x.id, name: x.title || x.id, type: 'track', artists: x.artist ? [x.artist] : [], image: x.picture, playable: true, duration: seconds(x.length) }; }
  function seconds(t) { return String(t || '').split(':').reduce(function (n, x) { return n * 60 + (+x || 0); }, 0); }
  function listItem(kind, id, name, image, by, total) {
    var out = { uri: P + ':' + (kind === 'album' ? 'album' : 'playlist') + ':' + id, name: name, type: kind === 'album' ? 'album' : 'playlist', artists: by ? [by] : [], image: image || LOGO, playable: true };
    if (total != null) out.total = total;
    return out;
  }
  function remember(i) {
    if (songCount > 4000) { songs = {}; songCount = 0; }
    if (!songs[i.uri]) songCount++;
    songs[i.uri] = i;
  }
  function findItem(uri) {
    if (lists[uri]) return lists[uri];
    var hit = null;
    (shelves || []).some(function (s) { return s.items.some(function (i) { if (i.uri === uri) hit = i; return !!hit; }); });
    return hit;
  }
  function loadShelves() {
    return Promise.all([ask('/api/home'), ask('/api/now').catch(function () { return {}; })]).then(function (r) {
      var out = [], now = r[1];
      if (now.any) out.push({ id: 'now', name: S.nowText || 'Playing now', items: [listItem('list', QUEUE, now.name || S.queueText || 'Queue', now.song && now.song.picture, '', now.total)] });
      (r[0].shelves || []).forEach(function (s) {
        var items = s.tiles.filter(function (t) { return t.kind !== 'artist'; }).map(function (t) {
          if (t.kind === 'song') { var one = songItem({ id: t.id, title: t.title, artist: t.detail.split(' \u2022 ')[0], picture: t.picture, length: t.length }); remember(one); return one; }
          return listItem(t.kind, t.id, t.title, t.picture, t.detail, lists[(t.kind === 'album' ? P + ':album:' : P + ':playlist:') + t.id] ? lists[(t.kind === 'album' ? P + ':album:' : P + ':playlist:') + t.id].total : 1); /* The card does not open a list of no songs, and how many there are is only known later. */
        });
        if (items.length) out.push({ id: s.id, name: s.title, items: items.slice(0, 60) });
      });
      if (!out.length) out.push({ id: 'none', name: NAME, items: [listItem('list', QUEUE, r[0].in ? S.awayText || 'YouTube does not answer' : S.beginText || 'Open the ' + NAME + ' app to begin', null, '', 1)] });
      shelves = out;
      return out;
    });
  }
  function loadSongs(uri, offset, limit) {
    var id = lastPart(uri);
    return ask(id === QUEUE ? '/api/queue?from=' + offset + '&n=' + limit : '/api/list?all=1&id=' + encodeURIComponent(id) + '&from=' + offset + '&n=' + limit).then(function (j) {
      return { title: j.title, picture: j.picture, total: j.total || 0, items: (j.songs || []).map(songItem) };
    });
  }
  function shuffles(uri, total) { return lastPart(uri) !== QUEUE && total > 1; }
  function detail(uri, offset, limit, opened) {
    uri = uri.split('#')[0];
    if (uriType(uri) === 'track') {
      var known = songs[uri] || findItem(uri);
      return (known ? Promise.resolve(known) : ask('/api/now').then(function (n) { return n.song && P + ':track:' + n.song.id === uri ? songItem(n.song) : null; }).catch(function () { return null; })).then(function (song) {
        /* A card without name and artists makes Sony's code keep the ones the player told; empty ones would blank them. */
        song = song || { uri: uri, type: 'track' };
        var one = Object.assign(card(song), { partnerName: P });
        if (!(song.artists || []).length) delete one.metadata.artists;
        if (opened) { one.total = one.songCount = 1; one.strands = [{ id: 'tracks', name: song.name, partnerName: P, total: 1, cards: offset ? [] : [card(song, uri)] }]; }
        return one;
      });
    }
    return loadSongs(uri, offset, limit).then(function (t) {
      /* The card stops once it has as many rows as there are songs. With the extra row that would leave out a last page of one song. */
      if (!shuffles(uri, t.total) || t.total !== offset + limit + 1) return t;
      return loadSongs(uri, offset + limit, 1).then(function (last) { t.items = t.items.concat(last.items); return t; });
    }).then(function (t) {
      t.items.forEach(remember);
      var old = findItem(uri), item = listItem(uriType(uri) === 'album' ? 'album' : 'list', lastPart(uri), (old && old.name) || t.title || '', (old && old.image !== LOGO && old.image) || t.picture || (t.items[0] && t.items[0].image), old && old.artists[0], t.total);
      lists[uri] = item;
      var out = card(item);
      out.strands = [{ id: 'tracks', name: item.name, partnerName: P, total: t.total, cards: t.items.map(function (i, n) { return card(i, uri + MARK + (offset + n)); }) }];
      if (shuffles(uri, t.total) && !offset) {
        var first = card({ uri: uri + MARK + 'shuffle', name: S.shuffleText || 'Shuffle play', type: 'track', artists: [item.name], image: item.image, playable: true }, uri + MARK + 'shuffle');
        first.id = 'ytune5-shuffle';
        out.strands[0].cards.unshift(first);
      }
      out.partnerName = P;
      return out;
    });
  }

  /* null for a request that is not about the music, otherwise a promise of {status, body}. */
  function answer(url, method, under) {
    var m = /^https:\/\/[^\/?#]+\.playstation\.net(\/api\/[^?#]*)/.exec(url);
    if (!m) return null;
    var p = m[1], q = query(url), n = /\/connectAccount\/v\d+\/users\/[^\/]+\/partners\/apple\/(link|token)$/.exec(p);
    function ok(b) { return { status: 200, body: b }; }
    if (n) {
      if (method !== 'GET') return Promise.resolve({ status: 403, body: NOT_LINKED });
      return Promise.resolve(ok(n[1] === 'token' ? { accessToken: 'ytune5' } : { accountId: 'me', partnerAccountId: 'ytune5', partnerId: P }));
    }
    /* The card treats the user as signed out when it cannot get this list. */
    if (/\/connectAccount\/v\d+\/countryConfig\/[A-Za-z]{2}$/.test(p) && method === 'GET') return Promise.resolve(ok({ partners: ['spotify', 'apple', 'twitch', 'youtube'] }));
    if (p.indexOf('/api/music/v2/mc/') !== 0) return null;
    /* Asked once for "apple,spotify". Without it every press in the card opens Sony's account linking. */
    if (/\/mc\/me\/partner\/profile$/.test(p) && method === 'GET') return spotifys(url, under).then(function (s) { return ok({ apple: { partner: 'apple', linked: true, explicitSettings: true, explicitContentPolicy: 'allowed', musicVideosDisabled: false }, spotify: s }); });
    var partner = q.partner || q.partnerName || q.partnerId;
    if (partner && partner !== P) return null;
    if (/\/mc\/homeCard$/.test(p)) return partner === P ? loadShelves().then(function (s) { return ok(homeCard(s)); }) : null;
    if (/\/mc\/strands\//.test(p)) {
      if (partner !== P) return null;
      var id = decodeURIComponent(p.split('/').pop());
      return (shelves ? Promise.resolve(shelves) : loadShelves()).then(function (all) {
        var s = all.filter(function (x) { return x.id === id; })[0], from = +q.offset || 0;
        if (!s) return { status: 404, body: {} };
        return ok({ id: s.id, name: s.name, partnerName: P, total: s.items.length, cards: s.items.slice(from, from + (+q.limit || 25)).map(function (i) { return card(i); }) });
      });
    }
    if (/\/mc\/cards\//.test(p)) {
      /* For Apple Music the card often names only the id, or puts the whole address in its place. */
      if (!uriType(q.uri) && partner === P) { var at = decodeURIComponent(p.split('/').pop()); q.uri = uriType(at) ? at : P + (/^MPRE/.test(at) ? ':album:' : /^[\w-]{11}$/.test(at) && at !== QUEUE ? ':track:' : ':playlist:') + at; }
      if (!uriType(q.uri)) return partner === P ? Promise.resolve({ status: 404, body: {} }) : null;
      return detail(q.uri, +q.offset || 0, +q.limit || 25, !!q.limit).then(ok);
    }
    if (partner !== P) return null;
    if (/\/mc\/library$/.test(p)) {
      var ids = (q.ids || '').split(',').filter(Boolean), none = {};
      ids.forEach(function (i) { none[i] = false; });
      if (q.type && q.type !== 'track') return Promise.resolve(method === 'GET' ? ok(none) : { status: 403, body: {} });
      if (method === 'GET') return ask('/api/liked?ids=' + encodeURIComponent(ids.join(','))).then(ok, function () { return ok(none); });
      return Promise.all(ids.map(function (i) { return ask('/api/like', { id: i, on: method !== 'DELETE' }); })).then(function () { return ok({}); });
    }
    return Promise.resolve({ status: 404, body: {} });
  }

  function before(under) { return function (input, init) {
    var url = typeof input === 'string' ? input : input && (input.url || input.href) || String(input);
    var method = String(init && init.method || input && input.method || 'GET').toUpperCase(), a = null;
    try { a = answer(url, method, under); } catch (e) { log('answer:', e.message); a = Promise.resolve({ status: 502, body: {} }); }
    if (a) {
      var what = method + ' ' + url.split('?')[0].replace(/^https:\/\/[^\/]+/, '');
      return a.then(function (r) { log(what, r.status); return reply(r.status, r.body, url); },
        function (e) { log(what, 'failed:', e && e.message); return reply(502, { error: { message: NAME + ' does not answer' } }, url); });
    }
    if (carriesFake(init && init.headers) || carriesFake(input && input.headers)) return Promise.reject(psnError || new Error('not signed in'));
    return under.apply(this === undefined ? g : this, arguments);
  }; }
  /* Spotify's own card (ps5-spotify-card) may run beside this one. It says that Apple is not linked, so this one stands in front of it, and
     asks it about Spotify. */
  var front = g.fetch = before(realFetch);
  function spotifys(url, under) {
    var no = { partner: 'spotify', linked: false }; if (!g.__spcard) return Promise.resolve(no);
    return within(Promise.resolve(under.call(g, url, { method: 'GET' })).then(function (r) { return r.json(); }), 4000, 'the Spotify card').then(function (b) { return b && b.spotify || no; }, function () { return no; });
  }
  (function inFront() { if (g.fetch !== front) { front = g.fetch = before(g.fetch); log('in front again'); } setTimeout(inFront, 1000); })();


  /* ---- Requests answered here instead of by Sony ---- */

  function reply(status, body, url) {
    var text = body == null ? '' : JSON.stringify(body);
    var r = {
      ok: status >= 200 && status < 300, status: status, statusText: '', url: url, type: 'default', redirected: false, bodyUsed: false,
      headers: { get: function (k) { return String(k).toLowerCase() === 'content-type' ? 'application/json' : null; }, has: function (k) { return String(k).toLowerCase() === 'content-type'; },
        forEach: function (f) { f('application/json', 'content-type'); }, map: { 'content-type': 'application/json' } },
      json: function () { try { return Promise.resolve(JSON.parse(text)); } catch (e) { return Promise.reject(e); } },
      text: function () { return Promise.resolve(text); },
      clone: function () { return reply(status, body, url); }
    };
    return r;
  }

  function query(url) {
    var out = {};
    (url.split('?')[1] || '').split('#')[0].split('&').forEach(function (p) {
      if (!p) return;
      var i = p.indexOf('=');
      out[decodeURIComponent(i < 0 ? p : p.slice(0, i))] = i < 0 ? '' : decodeURIComponent(p.slice(i + 1).replace(/\+/g, ' '));
    });
    return out;
  }

  var NOT_LINKED = { error: { code: 1064968, message: 'Not linked' } };

  function carriesFake(h) {
    if (!h) return false;
    var v = typeof h.get === 'function' ? h.get('Authorization') : h.Authorization || h.authorization;
    return typeof v === 'string' && v.indexOf(FAKE_PSN) >= 0;
  }

  /* ---- PSN token: without PSN the card gives up before it sends any request ---- */

  function wrapToken(owner, name) {
    var real = owner && owner[name];
    if (typeof real !== 'function' || real.__ytune5) return false;
    var wrapped = function () {
      return Promise.resolve(real.apply(this, arguments)).then(function (r) {
        if (r && r.accessToken) return r;
        return { accessToken: FAKE_PSN };
      }, function (e) { psnError = e; return { accessToken: FAKE_PSN }; });
    };
    wrapped.__ytune5 = true;
    try { owner[name] = wrapped; } catch (e) { return false; }
    return owner[name] === wrapped;
  }

  function nativeModules() {
    if (S.NM) return S.NM;
    var c = g.base_dll && g.base_dll.c;
    if (c) for (var k in c) { var x = c[k] && c[k].exports; if (x && x.NativeModules && x.NativeModules.VshNMPsnAccountModule) return (S.NM = x.NativeModules); }
    return g.nativeModuleProxy || null;
  }

  /* Webpack sets `require.m` while it starts. Catching that is how we reach the card's own modules. */
  function catchRequire(done) {
    Object.defineProperty(Function.prototype, 'm', { configurable: true, set: function (mods) {
      Object.defineProperty(this, 'm', { value: mods, writable: true, enumerable: true, configurable: true });
      if (Array.isArray(mods) || (mods && typeof mods === 'object')) S.req = this;
    } });
    Promise.resolve().then(function () { delete Function.prototype.m; done(); });
  }

  /* Without PSN, Sony's music page only says "You're not signed in", unless a USB drive is connected.
     This page alone is told that PSN is signed in; the other menus keep the real state. */
  function withoutPsn(Page, React) {
    return function (props) {
      var now = props && props.connectionStatus;
      if (now && now.signedIn === 'no' && now.connected !== 'no') props = Object.assign({}, props, { connectionStatus: Object.assign({}, now, { signedIn: 'yes' }) });
      return React.createElement(Page, props);
    };
  }

  /* The page loads when the user first opens it. Its module number differs between firmwares and it
     exports nothing but an unnamed component, so it is recognised by the styles it creates. */
  function watchMusicPage() {
    var m = S.req && S.req.m, c = S.req && S.req.c, React = null, styles = null, loading = [];
    if (!m || !c) return false;
    [g.base_dll && g.base_dll.c, c].forEach(function (cache) { for (var k in cache) {
      var x = cache[k] && cache[k].exports;
      try {
        if (!React && x && typeof x.createElement === 'function' && typeof x.useMemo === 'function' && !x.NativeModules) React = x;
        if (!styles && x && x.NativeModules && x.StyleSheet && typeof x.StyleSheet.create === 'function') styles = x.StyleSheet;
      } catch (e) {}
    } });
    if (!React || !styles) return false;
    var create = styles.create;
    function watched(o) {
      if (o && o.fcMusic && o.connectionStatus && loading.length) loading[loading.length - 1].music = true;
      return create.apply(this, arguments);
    }
    try { styles.create = watched; } catch (e) {}
    if (styles.create !== watched) return false;
    Object.keys(m).forEach(function (k) {
      var make = m[k];
      if (c[k] || typeof make !== 'function') return;
      m[k] = function (module) {
        var me = { music: false };
        loading.push(me);
        try { var r = make.apply(this, arguments); } finally { loading.pop(); }
        if (me.music) {
          try { module.exports.default = withoutPsn(module.exports.default, React); log('music page opens without PSN'); }
          catch (e) { log('music page:', e.message); }
        }
        return r;
      };
    });
    return true;
  }

  catchRequire(function () {
    var ok = false, c = S.req && S.req.c;
    if (c) for (var k in c) {
      var x = c[k] && c[k].exports;
      try { if (x && x.Account && typeof x.Account.getAccessToken === 'function' && typeof x.Account.isSignedIn === 'function') ok = wrapToken(x.Account, 'getAccessToken') || ok; } catch (e) {}
    }
    var page = watchMusicPage(), nm = nativeModules();
    if (!ok && nm && nm.VshNMPsnAccountModule) ok = wrapToken(nm.VshNMPsnAccountModule, 'GetAccessToken');
    S.ready = ok;
    var plays = takePlayer(nm && nm.VshNMMediaModule);
    log('installed, token hook', ok ? 'ok' : 'MISSING', 'play hook', plays ? 'ok' : 'MISSING', 'page hook', page ? 'ok' : 'MISSING');
  });

  /* ---- What plays ----
     The console may know our silent source, and then it has a number for it (`src`). Where it does not, the card gets a number of our own
     (OWN), and nothing that carries it is ever handed to the console. Either way what the card hears about the music comes from here. */

  var TITLE = 'PPSA03622', SERVICE = 3, OWN = 910001, second = 1000;
  function emitter() {
    var c = g.base_dll && g.base_dll.c;
    if (c) for (var k in c) { var x = c[k] && c[k].exports; try { if (x && x.NativeModules && x.DeviceEventEmitter) return x.DeviceEventEmitter; } catch (e) {} }
    return null;
  }
  function pause(ms) { return new Promise(function (ok) { setTimeout(ok, ms); }); }
  function show(v) {
    var t;
    if (v instanceof Error || (v && v.message && !Object.keys(v).length)) t = 'ERROR ' + (v.code || '') + ' ' + v.message;
    else try { t = typeof v === 'string' ? v : JSON.stringify(v); } catch (e) { t = String(v); }
    return String(t).replace(/[A-Za-z0-9_\-.]{60,}/g, function (x) { return '<' + x.length + ' characters hidden>'; });
  }
  var me = Math.random().toString(36).slice(2, 6);
  S.onLog = function (line) { ask('/api/log', { text: '[' + me + '] ' + line }).catch(function () {}); };

  ask('/api/about').then(function (a) { var w = a.card || {}; S.nowText = w.now; S.queueText = w.queue; S.shuffleText = w.shuffle; S.beginText = w.begin; S.awayText = w.away; }).catch(function () {});

  function takePlayer(media) {
    if (!media || typeof media.PlayMediaUri !== 'function') return false;
    var real = {}, now = null, at = 0, src = 0, told = '', shown = '', seen = {};
    /* What the console's modules are asked for is logged, a few times each: another firmware may ask differently. */
    function note(name, args) { var n = seen[name] = (seen[name] || 0) + 1; if (n <= 6 || !/^Get/.test(name)) log('call', name, show([].slice.call(args)).slice(0, 300)); }
    Object.keys(media).forEach(function (name) {
      if (typeof media[name] !== 'function') return;
      real[name] = media[name];
      try {
        media[name] = function (a) {
          note(name, arguments);
          if (a && (a === OWN || a.srcId === OWN)) return Promise.resolve({ result: 0 }); /* It does not know that number. */
          return real[name].apply(media, arguments);
        };
      } catch (e) {}
    });

    function active() { return !!(now && now.active && now.song); }
    var played = false; function again() { var p = active() && !now.paused; if (p && !played) other = false; played = p; }
    function position() { return now ? Math.max(0, Math.round(Math.min(now.at + (now.paused || now.looking ? 0 : Date.now() - at), now.length || 1e9))) : 0; }
    function abilities() { return { nextCapability: 2, previousCapability: 2, shuffleCapability: 2, seekCapability: 2, durationCapability: 2, loopModeCapability: 2, isLiveStreamingCapability: 0 }; }
    /* In a list as it is, the card shows that list and what comes next in it. Mixed, or with songs of other lists in between, it shows the queue. */
    function context() { return now.list && !now.shuffle ? P + ':' + (/^MPRE/.test(now.list) ? 'album' : 'playlist') + ':' + now.list : P + ':playlist:' + QUEUE; }
    function whole() {
      var s = now.song;
      return { result: 0, srcId: src || OWN, serviceType: SERVICE, playbackSource: 1, contextUri: context(), srcUri: P + ':track:' + s.id, mediaId: s.id, mediaName: s.title, artistName: s.artist, albumName: '',
        coverArtUri: s.picture, durationMs: now.length || 0, progressMs: position(), isPlaying: now.paused ? 0 : 1, shuffleMode: now.shuffle ? 1 : 0, repeatMode: now.repeat, volumeLevel: now.volume / 4, total: now.total, offset: now.index, capabilities: abilities() };
    }
    var IDS = { LOADED_METADATA: 5, LOADED_DATA: 6, DURATION_CHANGE: 14, TIME_UPDATE: 15, PLAY: 16, PAUSE: 17, MEDIA_ID_CHANGE: 23, SHUFFLE_CHANGE: 24 };
    var other = false; /* another player was started last: what is asked without a name is about that one */
    var ours = false; /* an event of ours is on its way: it is not changed again */
    /* From Sony's card code (found by YTune): the full player copies everything in a TIME_UPDATE into what it shows; the small card copies
       MEDIA_ID_CHANGE, and empties itself if that one has no srcUri. So all of them carry the whole song. */
    function tell(name) {
      var em = emitter(), data = active() && whole();
      if (!em || !data) return;
      if (name === 'TIME_UPDATE') delete data.repeatMode; /* the full player would show the bare number */
      ours = true;
      try { em.emit('onMediaEventVshNMMediaModule', { eventId: IDS[name], eventName: 'SCE_MEDIAFW_EVENT_' + name, data: data }); } catch (e) { log('event', name, e.message); }
      ours = false;
    }
    S.tell = tell;
    function take(n) {
      var before = now, was = active();
      now = n; at = Date.now();
      if (!active()) { if (was) { tell2('PAUSE', before); } shown = ''; return; }
      var sign = n.song.id + '|' + n.song.title + '|' + n.song.artist + '|' + n.song.picture + '|' + (n.length > 0) + '|' + context() + '|' + (src || OWN);
      if (sign !== shown) {
        var first = !shown;
        shown = sign;
        log('song', n.song.id, 'source', src || OWN, src ? '' : '(not known to the console)');
        (first ? ['LOADED_METADATA', 'LOADED_DATA', 'TIME_UPDATE', 'MEDIA_ID_CHANGE'] : ['TIME_UPDATE', 'MEDIA_ID_CHANGE']).forEach(function (name, i) { setTimeout(function () { if (shown === sign) tell(name); }, i * 200); });
        setTimeout(function () { if (shown === sign) tell(now.paused ? 'PAUSE' : 'PLAY'); }, 900);
      } else if (before && before.paused !== n.paused) tell(n.paused ? 'PAUSE' : 'PLAY');
      if (before && before.shuffle !== n.shuffle) tell('SHUFFLE_CHANGE');
      if (!n.paused) tell('TIME_UPDATE');
    }
    function tell2(name, last) { var keep = now; now = Object.assign({}, last, { paused: true, active: true }); tell(name); now = keep; }
    function refresh() { return ask('/api/now').then(function (n) { var r = take(n); again(); return r; }, function (e) { if (told !== e.message) log('now:', told = e.message); }); }
    /* The console gives the source a new number now and then. */
    function number() {
      return Promise.resolve().then(function () { return real.GetCurrentPlayInfo.call(media, { serviceType: SERVICE }); }).then(function (i) { src = i && i.srcId > 0 && (i.serviceType === undefined || i.serviceType === SERVICE) ? i.srcId : 0; }, function () { src = 0; });
    }
    var round = 0;
    function watch() { (round++ % 3 ? Promise.resolve() : number()).then(refresh).then(null, function (e) { log('watch:', e.message); }).then(function () { setTimeout(watch, second); }); }
    watch();
    S.refresh = refresh;

    /* ---- what the card asks the console ---- */
    function wrap(name, make) { if (typeof real[name] !== 'function') return; try { media[name] = make; } catch (e) { log('wrap', name, e.message); } }
    function aboutUs(a) { return !!a && typeof a === 'object' && (a.serviceType === SERVICE || a.srcId === OWN) || !other && (!a || typeof a !== 'object' || a.serviceType === undefined); }
    wrap('GetCurrentPlayInfo', function (a) {
      note('GetCurrentPlayInfo', arguments);
      var args = arguments;
      return (now ? Promise.resolve() : refresh()).then(function () {
        if (active() && aboutUs(a)) return whole();
        return real.GetCurrentPlayInfo.apply(media, args);
      });
    });
    wrap('GetServiceCapabilities', function (a) {
      var args = arguments;
      return Promise.resolve().then(function () { return a && a.srcId === OWN ? {} : real.GetServiceCapabilities.apply(media, args); }).catch(function (e) { if (!aboutUs(a)) throw e; return {}; }).then(function (r) {
        if (!aboutUs(a)) return r;
        var out = Object.assign({ result: 0 }, r);
        out.capabilities = Object.assign({}, out.capabilities, abilities());
        return out;
      });
    });
    wrap('GetCurrentServiceType', function () {
      var args = arguments;
      return Promise.resolve().then(function () { return real.GetCurrentServiceType.apply(media, args); }).catch(function () { return { result: 0 }; }).then(function (r) {
        if (!active() || other) return r;
        return r && typeof r === 'object' ? Object.assign({}, r, { serviceType: SERVICE }) : SERVICE;
      });
    });

    /* What the console itself says about our source is empty or about the silence in it. */
    var em = emitter();
    if (em && typeof em.emit === 'function') {
      var emit = em.emit;
      try {
        em.emit = function (type, ev) {
          var d = ev && ev.data;
          if (!ours && d && typeof d === 'object' && /SCE_MEDIAFW_EVENT_/.test(ev.eventName || '')) {
            if (ev.eventName === 'SCE_MEDIAFW_EVENT_ERROR' && d.serviceType === 10) { log('an error of the silent source is kept from the card', d.errorState); return; }
            if (d.serviceType && d.serviceType !== SERVICE && d.serviceType !== 10 && /_(PLAY|PLAYING)$/.test(ev.eventName) && !other) { other = true; log('another player starts, type', d.serviceType); if (active() && !now.paused) press('pause'); }
            if (active() && d.serviceType === SERVICE) {
              if (/_(ERROR|ENDED|EMPTIED|PAUSE|PLAY|PLAYING)$/.test(ev.eventName)) { note(ev.eventName, []); refresh(); return; } /* Whether it plays is yTUNE5's to say. */
              if (d.srcId > 0) src = d.srcId;
              ev = Object.assign({}, ev, { data: Object.assign({}, d, whole()) });
              if (/TIME_UPDATE$/.test(ev.eventName)) delete ev.data.repeatMode;
            }
          }
          var args = [].slice.call(arguments);
          if (args.length > 1) args[1] = ev;
          return emit.apply(em, args);
        };
      } catch (e) { log('events:', e.message); }
    }

    /* ---- the buttons ---- */
    function press(what, value) {
      return ask('/api/do', { what: what, value: value }).then(function () { return refresh(); }, function (e) { log('press', what, e.message); }).then(function () { return { result: 0 }; });
    }
    function seek(a) {
      var to = typeof a === 'number' ? a : null;
      if (a && typeof a === 'object') ['positionMs', 'progressMs', 'seekTimeMs', 'timeMs', 'seekTime', 'position', 'time'].forEach(function (k) { if (to == null && a[k] != null) to = +a[k]; });
      log('seek', show(a), to);
      return to == null || isNaN(to) ? Promise.resolve({ result: 0 }) : press('seek', Math.round(to));
    }
    ['SeekMedia', 'SetMediaTime'].forEach(function (name) { wrap(name, function (a) { return active() && aboutUs(a) ? seek(a) : real[name].apply(media, arguments); }); });
    wrap('PlayerCommand', function (c) {
      var what = String(c && c.command || '');
      note('PlayerCommand', arguments);
      if (!active() || !aboutUs(c)) return real.PlayerCommand.apply(media, arguments);
      if (/seek/i.test(what)) return seek(c);
      if (/repeat|loop/i.test(what)) return press('repeat', /off|none/i.test(what) ? 0 : /one|track|single/i.test(what) ? 1 : /all|context|list/i.test(what) ? 2 : (now.repeat + 1) % 3);
      if (/shuffle/i.test(what)) return press('shuffle', /off/i.test(what) ? 0 : /on$/i.test(what) ? 1 : c.shuffleMode != null ? +c.shuffleMode : now.shuffle ? 0 : 1).then(function (r) { setTimeout(function () { tell('SHUFFLE_CHANGE'); }, 300); return r; });
      if (/next/i.test(what)) return press('next');
      if (/prev/i.test(what)) return press('prev');
      if (/toggle/i.test(what)) return press(now.paused ? 'play' : 'pause');
      if (/pause|stop/i.test(what)) return press('pause');
      if (/play|resume/i.test(what)) return press('play');
      log('a command nobody knows:', what);
      return Promise.resolve({ result: 0 });
    });
    wrap('SetMediaVolume', function (v) { /* One step of the card's slider is 0.04 of the full volume. */
      if (!active() || !v || v.volumeLevel == null) return real.SetMediaVolume.apply(media, arguments);
      return press('volume', Math.max(0, Math.min(100, Math.round(v.volumeLevel * 4))));
    });

    /* ---- a song or a list is chosen ---- */
    var busy = null, busyKey = '';
    function start(a) {
      other = false;
      var uri = a.uri, mark = uri.indexOf(MARK), where = mark < 0 ? '' : uri.slice(mark + MARK.length), clean = mark < 0 ? uri : uri.slice(0, mark), id = lastPart(clean), song = a.offsetUri && a.offsetUri.indexOf(MARK) < 0 ? lastPart(a.offsetUri) : '';
      if (String(a.offsetUri || '').indexOf(MARK + 'shuffle') >= 0) where = 'shuffle';
      var place = /^\d+$/.test(where) ? +where : +a.offset || 0, p;
      if (uriType(clean) === 'track') { var s = songs[clean] || {}; p = ask('/api/song', { where: 'now', id: id, title: s.name || '', artist: (s.artists || [])[0] || '', picture: s.image || '' }); }
      else if (id === QUEUE) p = ask('/api/do', { what: 'jump', value: place, id: song });
      else p = ask('/api/play', { list: id, index: place, id: song, shuffle: where === 'shuffle' });
      return p.then(refresh).then(function () { return known(3); }).then(function () {
        return { result: 0, srcId: src || OWN, serviceType: SERVICE, playbackSource: a.playbackSource, uri: clean, offset: a.offset, offsetUri: a.offsetUri, titleId: a.titleId, coreName: a.coreName };
      });
    }
    function known(times) { return number().then(function () { return src || times < 2 ? null : pause(400).then(function () { return known(times - 1); }); }); }
    media.PlayMediaUri = function (a) {
      log('play', show(a).slice(0, 300));
      if (!a || !/^apple:/.test(a.uri || '')) return real.PlayMediaUri.apply(media, arguments);
      var key = a.uri + ' ' + a.offset + ' ' + a.offsetUri;
      if (busy && busyKey === key) return busy;
      busyKey = key;
      var mine = busy = start(a);
      mine.then(function () { if (busy === mine) busy = null; }, function (e) { log('play:', e.message); if (busy === mine) busy = null; });
      return mine;
    };

    /* Apple Music plays in a web page of its own, which is not there. What the card says to that ends here. */
    var nms = nativeModules() || {};
    ['VshNMWebMusicCoreModule', 'VshNMWebMusicCoreMessageModule'].forEach(function (n) { var w = nms[n]; if (!w) return;
      Object.keys(w).forEach(function (name) { if (typeof w[name] !== 'function' || /listener|constants|callback/i.test(name)) return; try { w[name] = function () { note(n + '.' + name, arguments); return Promise.resolve({ result: 0 }); }; } catch (e) {} }); });
    return true;
  }

  /* The small player in the Control Center: Sony takes it away when PSN reports "signed out", which it does once after each start
     of the menus. From ps5-spotify-card. */
  function keepMiniPlayer(Service) {
    var proto = Service && Service.prototype, real = proto && proto.onContextChange;
    if (typeof real !== 'function' || typeof proto.removeCard !== 'function' || typeof proto.musicCoreReleased !== 'function' || real.__ytune5) return;
    proto.onContextChange = function (x) {
      var c = x && x.connectionStatus;
      if (c && c.signedIn === 'no' && c.connected !== 'no') x = Object.assign({}, x, { connectionStatus: Object.assign({}, c, { signedIn: 'yes' }) });
      return real.call(this, x);
    };
    proto.onContextChange.__ytune5 = true;
    log('the small player stays without PSN');
  }

  /* Sony's player for Apple Music hands a song to Apple's own page, which is not there, and gives up. Here it goes the way of the other
     services, to PlayMediaUri. What was pressed is kept whole: the card would only pass on its id. */
  function playsHere(x) {
    var build = x.buildAppleContextUri, C = x.ApplePlayer, proto = C && C.prototype;
    if (typeof build === 'function' && !build.__ytune5) {
      var w = function (context, offset, item) {
        var here = [item && item.context, context, item && item.uri].filter(function (u) { return typeof u === 'string' && uriType(u); })[0];
        return here || build.apply(this, arguments);
      };
      w.__ytune5 = true; x.buildAppleContextUri = w; if (x.buildAppleContextUri === w) log('what is pressed is kept whole');
    }
    if (proto && typeof proto.play === 'function' && !proto.play.__ytune5) {
      var real = proto.play, play = function (uri, title, offset) {
        var me = this, media = (nativeModules() || {}).VshNMMediaModule, clean = String(uri || ''), m = /^\{"id":"([^"]+)"/.exec(clean);
        if (m) clean = P + ':track:' + m[1];
        if (!uriType(clean) || !media) return real.apply(this, arguments);
        return media.PlayMediaUri({ serviceType: SERVICE, uri: clean, offset: +offset || 0, offsetUri: '', playbackSource: 1, titleId: title || TITLE }).then(function (r) {
          try { if (r && r.srcId) me.srcId = r.srcId; me.uri = r && r.uri || clean; } catch (e) {} return r;
        });
      };
      play.__ytune5 = true; proto.play = play; log('its player plays here');
    }
  }

  (function brand() {
    var ID = '3rd_party_applemusic';
    var KEEP = ['serviceName', 'telemetryName', 'testID', 'key', 'id', 'uri', 'url', 'partner'];
    var ICON_ONLY = ['iconId', 'style', 'size', 'color', 'testID', 'allowFontScaling', 'accessible'];
    var MSGID = /^msgid_(now_playing_)?apple_music$/;
    var drawn = '';
    var done = typeof WeakSet === 'function' ? new WeakSet() : null, rounds = 0, RN = null;
    function word(v) {
      if (typeof v !== 'string') return v;
      if (MSGID.test(v)) return NAME;
      return v.indexOf('Apple Music') >= 0 ? v.split('Apple Music').join(NAME) : v;
    }
    /* One rule for everything the card draws, however deep it sits in the data: every "Spotify" becomes
       the name and every Spotify icon the logo. The icon id itself is left alone until it is drawn. */
    var seen = typeof WeakMap === 'function' ? new WeakMap() : null, icons = [];
    function plain(o) {
      if (Array.isArray(o)) return true;
      if (!o || typeof o !== 'object' || o.$$typeof) return false;
      var p = Object.getPrototypeOf(o);
      return p === null || Object.getPrototypeOf(p) === null;
    }
    function value(v, k, depth) {
      if (KEEP.indexOf(k) >= 0) return v;
      if (typeof v === 'string') return word(v);
      return depth < 4 && plain(v) ? dressed(v, depth + 1) : v;
    }
    function same(a, b) {
      var keys = Object.keys(a);
      return keys.length === Object.keys(b).length && keys.every(function (k) { return a[k] === b[k]; });
    }
    function dressed(o, depth) {
      if (!plain(o)) return o;
      /* Sony changes its card data in place, so an earlier copy is only given back while it still matches. */
      var old = seen && seen.get(o);
      if (old === o) return o;
      if (seen) seen.set(o, o);
      var copy = null, list = Array.isArray(o);
      function put(k, v) { copy = copy || (list ? o.slice() : Object.assign({}, o)); copy[k] = v; }
      Object.keys(o).forEach(function (k) {
        var d = Object.getOwnPropertyDescriptor(o, k);
        if (!d || d.get) return;
        var n = value(d.value, k, depth || 0);
        if (n !== d.value) put(k, n);
      });
      /* the Spotify row of the services list: never "Download" */
      if (o.iconId === ID && o.installed === false) put('installed', true);
      /* a title that sits next to the icon need not contain the word */
      if (o.titleLeftIcon === ID) put('title', NAME);
      if (o.cardIconId === ID) put('cardTitle', NAME);
      /* headers handed to the console are drawn there, which takes a picture address instead */
      if (o.identifierIcon1Id === ID) { put('identifierIcon1Id', ''); put('identifierIcon1Uri', LOGO); put('title', NAME); }
      copy = copy || o;
      if (old && same(old, copy)) copy = old;
      if (seen) seen.set(o, copy);
      return copy;
    }
    /* Whatever draws the icon gets the logo picture instead. Rows that merely carry an icon keep their shape. */
    function picture(type, props) {
      if (!RN || !props || props.iconId !== ID) return null;
      if (icons.indexOf(type) < 0 &&
          !Object.keys(props).every(function (k) { return ICON_ONLY.indexOf(k) >= 0 || props[k] === undefined; })) return null;
      var flat = (RN.StyleSheet.flatten && RN.StyleSheet.flatten(props.style)) || {};
      var n = typeof props.size === 'number' ? props.size : (flat.fontSize || flat.width || 32);
      return { source: { uri: LOGO }, style: [props.style, { width: n, height: n }] };
    }
    function element(real) {
      return function (type, props) {
        var args = [].slice.call(arguments);
        try {
          if (props && typeof props.mediaName === 'string') {
            var now = props.mediaName + ' | ' + props.artistName + ' | ' + props.contextName;
            if (now !== drawn) { drawn = now; log('draws', now); }
          }
          var shot = picture(type, props);
          if (shot) { args[0] = RN.Image; args[1] = shot; }
          else if (args.length > 1) args[1] = dressed(props, 0);
          for (var i = 2; i < args.length; i++) args[i] = word(args[i]);
        } catch (e) {}
        return real.apply(this, args);
      };
    }
    function wrap(o, f, make) {
      if (o && typeof o[f] === 'function' && !o[f].__ytune5) { var w = make(o[f]); w.__ytune5 = true; try { o[f] = w; } catch (e) {} }
    }
    /* The card's header is plain data handed to the console, not something drawn here. */
    function header(h) {
      if (!h || !('identifierIcon1Id' in h) || (done && done.has(h))) return;
      var id = h.identifierIcon1Id, uri = h.identifierIcon1Uri;
      Object.defineProperty(h, 'identifierIcon1Id', { enumerable: true, configurable: true,
        get: function () { return id === ID ? '' : id; }, set: function (v) { id = v; } });
      Object.defineProperty(h, 'identifierIcon1Uri', { enumerable: true, configurable: true,
        get: function () { return id === ID ? LOGO : uri; }, set: function (v) { uri = v; } });
      if (done) done.add(h);
    }
    function patch(x) {
      if (!x || (typeof x !== 'object' && typeof x !== 'function')) return;
      if (!RN && x.StyleSheet && x.NativeModules && x.Image) RN = x;
      if (x.default) keepMiniPlayer(x.default);
      try { playsHere(x); } catch (e) { log('player:', e.message); }
      if (x.IconPS && icons.indexOf(x.IconPS) < 0) icons.push(x.IconPS);
      ['jsx', 'jsxs', 'createElement'].forEach(function (f) { wrap(x, f, element); });
      [x, x.default].forEach(function (o) {
        if (!o) return;
        wrap(o, 'getServiceNowPlayingString', function (real) { return function () { return word(real.apply(this, arguments)); }; });
        wrap(o.I18nPS, 't', function (real) { return function () { return word(real.apply(this, arguments)); }; });
        if (o.data) header(o.data.header);
      });
      [x, x.default].forEach(function (o) {
        wrap(o, 'getServiceTitleId', function (real) {
          return function (type) {
            if (type === SERVICE) { log('title id answered for', TITLE); return Promise.resolve(TITLE); }
            return real.apply(this, arguments);
          };
        });
      });
      /* Sony's card stops after 10 pages of 30 songs. Lists have up to 2000 songs here. */
      if (x.DEFAULT_TRACKLIST_PAGE_SIZE === 30) { x.DEFAULT_TRACKLIST_PAGE_SIZE = 200; log('200 songs a page'); }
      /* Before playing, the card asks if Spotify is an outdated PS4 app (3) and then only says "update". */
      wrap(x.NativeApp, 'getPs4AppCategory', function (real) {
        return function (title) {
          if (title === TITLE) { log('app category answered for', TITLE); return Promise.resolve(0); }
          return real.apply(this, arguments);
        };
      });
      wrap(x.AppInfoOperation, 'getAppInstallStatus', function (real) {
        log('install check answered for', TITLE);
        return function (ctx, title) {
          if (title === TITLE) return Promise.resolve({ item: { installstatus: 0 } });
          return real.apply(this, arguments);
        };
      });
    }
    /* The card's parts load at different moments, so this looks again for a while. */
    function look() {
      [g.base_dll && g.base_dll.c, S.req && S.req.c].forEach(function (cache) {
        for (var k in cache || {}) { try { patch(cache[k] && cache[k].exports); } catch (e) {} }
      });
      if (++rounds < 600) setTimeout(look, rounds < 100 ? 200 : 2000);
    }
    setTimeout(look, 0);
  })();

  (function noApp() {
    var define = Object.defineProperty, said = false;
    var props = { name: NAME, installed: true, compatible: true, explicitDisabled: false, installedTitleId: TITLE };
    var totals = { hasInstalledStreamingServices: true, hasCompatibleStreamingServices: true };
    function spotify(s) { try { return !!(s && s._serviceData) && s.serviceName === P; } catch (e) { return false; } }
    function answer(key, d) {
      if (!d) return d;
      var real;
      if (Object.prototype.hasOwnProperty.call(props, key) && typeof d.get === 'function') {
        real = d.get;
        var store = d.set;
        return Object.assign({}, d, { set: store && function (v) { store.call(this, spotify(this) ? props[key] : v); }, get: function () {
          if (!spotify(this)) return real.call(this);
          try { if (this._serviceData.name !== props.name) this._serviceData.name = props.name; } catch (e) {}
          if (!said) { said = true; log('its service reported as installed'); }
          return props[key];
        } });
      }
      if (Object.prototype.hasOwnProperty.call(totals, key) && typeof d.value === 'function') {
        real = d.value;
        return Object.assign({}, d, { value: function () {
          return typeof this.getServiceByName === 'function' ? totals[key] : real.apply(this, arguments);
        } });
      }
      return d;
    }
    /* The card's own totals are plain fields its service manager sets to false, and to true only when it finds the
       app on the console. These names exist nowhere else: an accessor higher up takes the writes and answers yes. */
    Object.keys(totals).forEach(function (k) {
      define.call(Object, Object.prototype, '_' + k, { configurable: true, enumerable: false,
        get: function () { return true; }, set: function () {} });
    });
    Object.defineProperty = function (o, key, d) {
      try { d = answer(key, d); } catch (e) {}
      return define.call(Object, o, key, d);
    };
  })();

  }
})(globalThis);
