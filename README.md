<p align="center"><img src="web/icon.png" width="128" alt="yTUNE5"></p>
<h1 align="center">yTUNE5</h1>

YouTube Music without advertisements in the PS5's own music card, and as an app on the home screen. **[Download `ytune5.elf`](ytune5.elf)**. The music goes on over any game.

> **Status: 0.1.1, first tries.** On a PS5 Pro with 14.42 it starts, and the card's script and the sound's helper get in. The rest has not been confirmed on a console. Everything that can be tried on a PC is (`tests/run.sh`), against a made-up YouTube. The parts it is built on are confirmed by others: the
> card's hook on 9.20 to 14.42, the sound on 14.40, the card without the Spotify app on 13.20.

## What it does
- **In the music card** (PS button → Music): your playlists, albums and liked songs, and what YouTube Music suggests. Shuffle play, seeking, repeat, volume, the heart, and the small player.
- **The app:** a tile under **Media** on the home screen that opens a page with search, the queue and the settings. The same page works on a phone or a PC on your network.
- **Sign in** with a code, as on a television. Without an account there are still search, albums and public playlists.
- **Goes on** with music like the last song when the queue ends (can be turned off).

You do not need the Spotify app. yTUNE5 takes Spotify's place in the card, so it cannot run together with ps5-spotify-card: that one is asked to stop.

## Start
1. Save and close your game: the menus start anew once.
2. Load your kernel payload as usual, and send `ytune5.elf` to the ELF loader (port 9021).
3. After about half a minute a message says that it is ready, with an **Open** button and the address for your phone.
4. *Settings → Sign in to YouTube*, and enter the code on your phone. The tile lies under **Media**, and comes by itself the first time. Take it away under *Settings*, or delete it on the home screen, and it stays away.

Load it again after each restart of the console, or put it in your payload manager's autoload. Loading a newer one replaces the one that runs.

## If something is wrong
| | |
|---|---|
| The card shows nothing, or its buttons do nothing | Send `/data/ytune5/log.txt`. Lines that begin with `card:` say what the card asked for |
| No sound | *Settings* shows the state at the bottom. The helper's own log is `/data/ytune5/shell/worker.log` |
| The small player in the Control Center does not come | Make an empty file `/data/ytune5/entry` and load the ELF again: then the music is also entered in the console's own quick menu. Experimental; if the menus crash soon after, the file is deleted again |
| The app is not under Media | `log.txt` has a line `console: the tile under Media`, with the reason |
| The menus are stuck | Hold the power button until the second beep. Nothing is changed for good: without the ELF everything is as before |

**Never share** `/data/ytune5/youtube/account.json`: it is your sign-in. The logs hold song ids and the card's questions, but no keys.

## How it is made
| Folder | |
|---|---|
| `src/` | the program: YouTube Music (`music`), the queue and the player (`player`, `decode`), the page's and the card's server (`web`, `api`), the tile (`console`) |
| `card/` | the hook into SceShellUI, and the script that runs in Sony's card (`js/card.js`) |
| `shell/` | the helper inside SceShellUI that plays the sound: the console mutes payloads in the background, but not its own menus |
| `web/` | the page |
| `vendor/veyamux/` | YouTube, as VeyAmux for PS5 has it |
| `tests/` | a made-up YouTube, and stand-ins for the console's modules |

```sh
./build.sh ps5     # ytune5.elf. Fetches the SDK, FFmpeg, curl and Mbed TLS the first time
tests/run.sh       # needs g++, ffmpeg, python3 and node. SANITIZE=address,undefined or thread for more
```

## Licence
GPL-3.0-or-later. **[Whose work this is built on](NOTICE.md)**. You are responsible for following YouTube's terms.
