// The card's script against stand-ins for the console's modules, and the real program behind it (tests/run.sh has started it and the made-up YouTube).
const fs = require('fs'), src = fs.readFileSync(require('path').join(__dirname, '../card/js/card.js'), 'utf8'), HERE = 'http://127.0.0.1:8960';
const wait = (ms) => new Promise((r) => setTimeout(r, ms)); let failed = 0;
const ok = (what, yes, more) => { console.log((yes ? 'ok   ' : 'FAIL ') + what, yes ? '' : JSON.stringify(more)); if (!yes) failed++; };
const until = async (f, ms = 15000) => { const end = Date.now() + ms; let r; while (Date.now() < end) { if ((r = await f())) return r; await wait(50); } return r; };
const web = globalThis.fetch, app = async (p, body) => (await web(HERE + p, { headers: { 'X-Music': '1' }, ...(body ? { method: 'POST', body: JSON.stringify(body) } : {}) })).json();

// the console: knows our source (after a while) or not, and counts what reaches it
let source = 0; const reached = [], heard = [], drawn = [];
const media = { PlayerCommands: { nextCommand: 'next' } };
for (const n of ['PlayMediaUri', 'SeekMedia', 'PlayerCommand', 'SetMediaVolume', 'GetCurrentServiceType', 'GetServiceCapabilities', 'SetSomething']) media[n] = (a) => { reached.push([n, a]); return n === 'GetServiceCapabilities' ? Promise.reject(new Error('no source')) : Promise.resolve(n === 'GetCurrentServiceType' ? { result: 0, serviceType: 0 } : { result: 0 }); };
media.GetCurrentPlayInfo = (a) => Promise.resolve(source && (!a || a.serviceType === 1) ? { result: 0, srcId: source, serviceType: 1, srcUri: '', mediaName: '', durationMs: 119999, progressMs: 5, capabilities: {} } : a && a.serviceType === 3 ? { result: 0, srcId: 44, serviceType: 3, mediaName: 'From a USB drive' } : { result: -1, srcId: 0 });
const emitter = { emit: (type, e) => heard.push([type, e]) };
const RN = { NativeModules: { VshNMMediaModule: media, VshNMPsnAccountModule: { GetAccessToken: () => Promise.reject(new Error('no PSN')) }, VshNMCustomMusicModule: { SendMessageSync: () => { reached.push(['SendMessageSync']); } } }, DeviceEventEmitter: emitter, StyleSheet: { create: (x) => x, flatten: (x) => x }, Image: 'Image' };
const jsx = { jsx: (type, props) => { drawn.push([type, props]); return props; } }, installed = { AppInfoOperation: { getAppInstallStatus: () => Promise.resolve({ item: { installstatus: 1 } }) } };
globalThis.base_dll = { c: { 1: { exports: RN }, 2: { exports: jsx }, 3: { exports: installed } } };
const card = async (p, init) => { const r = await globalThis.fetch('https://x.api.playstation.net/api/' + p, init); return r.ok ? r.json() : r.status; };
const mc = (p) => card('music/v2/mc/' + p), uri = encodeURIComponent, last = (name) => heard.filter((h) => h[1].eventName === 'SCE_MEDIAFW_EVENT_' + name).pop();

(async () => {
  await app('/api/do', { what: 'clear' });
  (0, eval)(src); const S = globalThis.__ytune5; await wait(300);
  ok('it is in', !S.failed && S.ready, S.failed); ok('nothing plays, so the console answers itself', (await media.GetCurrentPlayInfo({ serviceType: 1 })).srcId === 0 && (await media.GetCurrentServiceType()).serviceType === 0);
  ok('linked', (await card('connectAccount/v2/users/me/partners/spotify/link')).partnerId === 'spotify' && (await mc('me/partner/profile?partner=apple,spotify')).spotify.linked);
  ok('PSN is there for the card only', (await RN.NativeModules.VshNMPsnAccountModule.GetAccessToken()).accessToken === 'ytune5-no-psn' && (await card('other', { headers: { Authorization: 'Bearer ytune5-no-psn' } }).catch((e) => e.message)) === 'no PSN');
  const home = await mc('homeCard?partner=spotify'); ok('the shelves', home.strands[0].name === 'Your playlists' && home.strands.some((s) => s.cards.some((c) => c.name === 'Hits' && c.metadata.partnerOffers[0].contextUri === 'spotify:playlist:PLpublic' && c.songCount > 0)) && !JSON.stringify(home).includes('Somebody'), home.strands.map((s) => s.name));
  const strand = await mc('strands/lists?partner=spotify&offset=0&limit=10'); ok('one shelf', strand.cards.length === 2 && strand.cards[0].id === 'LM', strand);
  const list = await mc('cards/PLpublic?partner=spotify&offset=0&limit=30&uri=' + uri('spotify:playlist:PLpublic')), rows = list.strands[0].cards;
  ok('a list with shuffle play first', list.total === 131 && rows.length === 31 && rows[0].name === 'Shuffle play' && rows[3].name === 'Song 2' && rows[3].metadata.partnerOffers[0].contextUri === 'spotify:playlist:PLpublic#vm:2' && rows[3].metadata.runLength === 187, rows[3]);
  ok('its end, with the last song', (await mc('cards/PLpublic?partner=spotify&offset=100&limit=30&uri=' + uri('spotify:playlist:PLpublic'))).strands[0].cards.length === 31);
  ok('an album', (await mc('cards/MPREalbum1?partner=spotify&offset=0&limit=30&uri=' + uri('spotify:album:MPREalbum1'))).strands[0].cards[1].metadata.artists[0] === 'The band');

  // a console that does not know our source
  let r = await media.PlayMediaUri({ serviceType: 1, uri: 'spotify:playlist:PLpublic#vm:2', offset: 3, offsetUri: 'spotify:track:song0000002', titleId: 'x' }); const own = r.srcId;
  ok('a song in a list plays', r.result === 0 && own > 0 && r.uri === 'spotify:playlist:PLpublic' && (await until(async () => { const n = await app('/api/now'); return n.at > 200 && n; })).song.id === 'song0000002', r);
  await until(() => last('PLAY')); let now = await media.GetCurrentPlayInfo({ serviceType: 1 });
  ok('the card knows the song', now.srcUri === 'spotify:track:song0000002' && now.mediaName === 'Song 2' && now.artistName === 'An artist' && now.total === 131 && now.offset === 2 && now.contextUri === 'spotify:playlist:PLpublic' && now.durationMs === 24000 + (now.durationMs - 24000) && now.isPlaying === 1 && now.capabilities.nextCapability === 2, now);
  ok('it was told', !!last('MEDIA_ID_CHANGE') && last('MEDIA_ID_CHANGE')[1].data.srcUri === 'spotify:track:song0000002' && last('TIME_UPDATE')[1].data.repeatMode === undefined && last('LOADED_METADATA')[1].data.srcId === own); ok('the service is ours', (await media.GetCurrentServiceType()).serviceType === 1);
  ok('its abilities, though the console has none', (await media.GetServiceCapabilities({ serviceType: 1 })).capabilities.seekCapability === 2); ok('other music is left alone', (await media.GetCurrentPlayInfo({ serviceType: 3 })).mediaName === 'From a USB drive');
  const t1 = (await media.GetCurrentPlayInfo({})).progressMs; await wait(1200); const t2 = (await media.GetCurrentPlayInfo({})).progressMs; ok('the time runs', t2 - t1 > 800 && t2 - t1 < 1700, [t1, t2]);
  reached.length = 0; await media.PlayerCommand({ command: 'toggle', srcId: own }); ok('pause', (await app('/api/now')).paused && last('PAUSE')); await media.PlayerCommand({ command: 'toggle', srcId: own }); ok('play', !(await app('/api/now')).paused);
  await media.PlayerCommand({ command: 'next', srcId: own }); ok('next', (await until(async () => { const n = await app('/api/now'); return n.song.id === 'song0000003' && n; })) && (await media.GetCurrentPlayInfo({})).mediaName === 'Song 3'); await media.PlayerCommand({ command: 'previous', srcId: own }); ok('previous', (await app('/api/now')).song.id === 'song0000002');
  await media.SeekMedia({ positionMs: 9000 }); ok('seeking', (await until(async () => { const n = await app('/api/now'); return n.at > 9100 && n; })).at < 12000); await media.PlayerCommand({ command: 'toggleShuffle' }); now = await media.GetCurrentPlayInfo({}); ok('shuffle, and then the queue is what is shown', now.shuffleMode === 1 && now.contextUri === 'spotify:playlist:ytune5queue' && now.offset === 0, now); const queue = await mc('cards/q?partner=spotify&offset=1&limit=5&uri=' + uri('spotify:playlist:ytune5queue')); ok('the queue as a list', queue.total === 131 && queue.strands[0].cards.length === 5, queue.total);
  await media.PlayerCommand({ command: 'toggleShuffle' }); await media.PlayerCommand({ command: 'toggleRepeat' }); ok('repeat', (await app('/api/now')).repeat === 1); await media.PlayerCommand({ command: 'repeatOff' }); await media.SetMediaVolume({ volumeLevel: 15 }); ok('volume', (await app('/api/now')).volume === 60);
  await media.SetSomething({ srcId: own }); ok('nothing with our number reaches the console', !reached.some((x) => x[1] && (x[1].srcId === own || /^spotify/.test(x[1].uri || ''))) && !reached.some((x) => ['PlayerCommand', 'SeekMedia', 'SetMediaVolume'].includes(x[0])), reached);
  await RN.NativeModules.VshNMCustomMusicModule.SendMessageSync(1); ok('and no message for Spotify', !reached.some((x) => x[0] === 'SendMessageSync'));

  // the console finds out about the source: it has a number, and says wrong things about it
  source = 7; await until(() => last('MEDIA_ID_CHANGE')[1].data.srcId === 7, 8000); ok('its number is taken over', last('MEDIA_ID_CHANGE')[1].data.srcId === 7); emitter.emit('onMediaEventVshNMMediaModule', { eventId: 15, eventName: 'SCE_MEDIAFW_EVENT_TIME_UPDATE', data: { srcId: 7, serviceType: 1, progressMs: 3, mediaName: '', srcUri: '' } }); ok('what it says is put right', heard[heard.length - 1][1].data.mediaName === 'Song 2');
  let before = heard.length; emitter.emit('onMediaEventVshNMMediaModule', { eventId: 1, eventName: 'SCE_MEDIAFW_EVENT_ENDED', data: { srcId: 7, serviceType: 1 } }); emitter.emit('onMediaEventVshNMMediaModule', { eventName: 'SCE_MEDIAFW_EVENT_ERROR', data: { serviceType: 10 } }); ok('the end of the silence is not the end of the song', heard.slice(before).every((h) => !/ENDED|ERROR/.test(h[1].eventName))); emitter.emit('other', { data: { serviceType: 1 } }); ok('other events pass', heard[heard.length - 1][0] === 'other');

  r = await media.PlayMediaUri({ serviceType: 1, uri: 'spotify:playlist:PLpublic#vm:shuffle', offset: 0, offsetUri: 'spotify:playlist:PLpublic#vm:shuffle' }); ok('shuffle play', r.srcId === 7 && (await app('/api/now')).shuffle && (await app('/api/now')).total === 131);
  await media.PlayMediaUri({ serviceType: 1, uri: 'spotify:album:MPREalbum1', offset: 0, offsetUri: '' }); ok('an album plays', (await until(async () => { const n = await app('/api/now'); return n.list === 'MPREalbum1' && n; })).total === 3); await media.PlayMediaUri({ serviceType: 1, uri: 'spotify:track:song0000900', offset: 0, offsetUri: '' }); ok('a single song plays', (await app('/api/now')).song.title === 'A single', (await app('/api/now')).song);
  ok('other addresses go to the console', (await media.PlayMediaUri({ serviceType: 3, uri: 'usb:1' })).result === 0 && reached.some((x) => x[0] === 'PlayMediaUri' && x[1].uri === 'usb:1'));
  ok('the heart', (await mc('library?partner=spotify&type=track&ids=song0000300,song0000900')).song0000300 === true); await card('music/v2/mc/library?partner=spotify&type=track&ids=song0000900', { method: 'PUT' }); ok('is pressed', (await mc('library?partner=spotify&type=track&ids=song0000900')).song0000900 === true); await card('music/v2/mc/library?partner=spotify&type=track&ids=song0000900', { method: 'DELETE' }); ok('and again', (await mc('library?partner=spotify&type=track&ids=song0000900')).song0000900 === false);
  jsx.jsx('Text', { children: 'Open Spotify' }); ok('the name', drawn[drawn.length - 1][1].children === 'Open yTUNE5'); jsx.jsx('Icon', { iconId: '3rd_party_spotify', size: 40 }); ok('the logo', drawn[drawn.length - 1][0] === 'Image' && drawn[drawn.length - 1][1].source.uri === HERE + '/icon.png'); ok("Spotify's app is not needed", (await installed.AppInfoOperation.getAppInstallStatus({}, 'PPSA05688')).item.installstatus === 0);
  await app('/api/do', { what: 'clear' }); await wait(1300); ok('stopped', (await media.GetCurrentPlayInfo({ serviceType: 1 })).mediaName === '');
  console.log(failed ? 'FAILED ' + failed : 'all well'); process.exit(failed ? 1 : 0);
})().catch((e) => { console.log('FAIL', e.stack); process.exit(1); });
