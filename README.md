<p align="center"><img src="web/icon.png" width="128" alt="yTUNE5"></p>
<h1 align="center">yTUNE5</h1>

YouTube Music without advertisements in the PS5's own music card, and as an app on the home screen. **[Download `ytune5.elf`](ytune5.elf)**. The music goes on over any game.

**Or get it in [Payload Manager](https://github.com/itsPLK/ps5-payload-manager)**, always the newest release: under **Settings → Manage Sources → Add Source**, enter

```
https://raw.githubusercontent.com/8BiTw0LF/yTUNE5/main/payloads.json
```

yTUNE5 then lies in the repository list under **Media**.

<p align="center"><img src="docs/app.jpg" width="860" alt="The app: shelves of playlists and albums, and what plays at the bottom"></p>
<p align="center"><img src="docs/card.jpg" height="300" alt="yTUNE5 in the PS5's own music card, with a song playing and its shelves on the left"> <img src="docs/small.jpg" height="300" alt="The small player in the Control Center"> <img src="docs/phone.jpg" height="300" alt="The same app on a phone"></p>

> **Works on a PS5 Pro with firmware 14.42 and on the first PS5 model with 13.60** (0.1.7): the app, the sound and the music card. Other firmwares have not been tried: the parts it is built on are
> confirmed by others from 9.20 (the card's hook) and on 14.40 (the sound).

## What it does
- **In the music card** (PS button → Music): your playlists, albums and liked songs, and what YouTube Music suggests. Shuffle play, seeking, repeat, volume, the heart, and the small player.
- **The app:** a tile under **Media** on the home screen that opens a page with search, the queue and the settings. The same page works on a phone or a PC on your network.
- **An app of its own under Games** (*Settings → The app under Games*): the same music on a screen made for the controller, without a browser. It is off until you add it, needs ShadowMountPlus or something else that shows apps from `/data/homebrew`, and
  closes the game you are in when it opens. The music card and the music in the background work as before. The tile under Media goes away when the app is opened for the first time, and comes back when you take the app away; the app has the buttons for both.
  On an HDR TV it can show its picture in HDR (*Settings* in the app). An app that was added before 0.1.7 has to be taken away and added again for that.
- **Sign in** with a code, as on a television. Without an account there are still search, albums and public playlists.
- **In your language:** everything follows the language the PS5 is set to. There are [27 translations](lang), which cover the console's 30 choices; other languages get English. A better word is welcome.
- **Goes on** with music like the last song when the queue ends (can be turned off).

You need neither the Spotify app nor Apple Music. yTUNE5 takes Apple Music's place in Sony's card, and Spotify's stays free: it should be able to run beside ps5-spotify-card, but that has not been tried on a console yet. Load the other one first and yTUNE5 last. If something else restarts the PS5's menus afterwards, load yTUNE5 again to get the sound back.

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
| The small player in the Control Center does not come | Make an empty file `/data/ytune5/entry` and load the ELF again: then the music is also entered in the console's own quick menu, where the firmware is recognised (14.42 is not, and does not need it). Experimental; if the menus crash soon after, the file is deleted again |
| The app is not under Media | `log.txt` has a line `console: the tile under Media`, with the reason |
| The menus are stuck | Hold the power button until the second beep. Nothing is changed for good: without the ELF everything is as before |

**Never share** `/data/ytune5/youtube/account.json`: it is your sign-in. The logs hold song ids and the card's questions, but no keys.

## How it is made
| Folder | |
|---|---|
| `src/` | the program: YouTube Music (`music`), the queue and the player (`player`, `decode`), the page's and the card's server (`web`, `api`), the tile (`console`) |
| `card/` | the hook into SceShellUI, and the script that runs in Sony's card (`js/card.js`) |
| `shell/` | the helper inside SceShellUI that plays the sound: the console mutes payloads in the background, but not its own menus |
| `app/` | the app under Games. `tools/app.sh` packs it, and `ytune5.elf` carries it |
| `web/` | the page |
| `lang/` | what it says, one file for each language |
| `vendor/veyamux/` | YouTube, as VeyAmux for PS5 has it |
| `tests/` | a made-up YouTube, and stand-ins for the console's modules |

```sh
./build.sh ps5     # ytune5.elf. Fetches the SDK, FFmpeg, curl and Mbed TLS the first time
tests/run.sh       # needs g++, ffmpeg, python3 and node. SANITIZE=address,undefined or thread for more
```

## Licence
GPL-3.0-or-later. **[Whose work this is built on](NOTICE.md)**. You are responsible for following YouTube's terms.
