# Whose work this is built on

yTUNE5 is GPL-3.0-or-later (`LICENSE`). Parts of it come from other projects, and keep their own notices:

| Where | From | Licence |
|---|---|---|
| `vendor/veyamux/` | [VeyAmux for PS5](https://github.com/8BiTw0LF/VeyAmux-PS5) at 51dac39: how YouTube is asked, its sound, signing in, the network. Its own sources (SmartTube, PStube, TizenTube) are in `app/tube/NOTICE.txt`. Changed: `private` became `protected` in `tube.h`, `tube.cpp` knows more languages and can fetch a new visitor, `sabr.cpp` notices when YouTube only waits for proof, and `app/retro.h` only declares the log | GPL-3.0-or-later |
| `card/hook.c`, `cave.*`, `remote.h` | [ps5-spotify-card](https://github.com/Maksio2019/ps5-spotify-card) by Maksio2019 at 37df38d, there partly from [ps5-discord-ng](https://github.com/geodox/ps5-discord-ng) by geodox | MIT |
| `card/js/card.js` | ps5-spotify-card (MIT) and [YTune](https://github.com/Tonitsu-oss/YTune) by Tonitsu-oss at 653c3f4, which found out how the card works without the Spotify app | GPL-3.0-or-later |
| `shell/places.hpp`, the menu entry in `shell/worker.cpp` | YTune | GPL-3.0-or-later |
| `shell/`, the tile and the message in `src/console.cpp` | [YT Music for PS5](https://github.com/fynnnnnnn/homebrew) by fynnnnnnn at e7b9994, there from [n-zik-ps5](https://github.com/DevVeda/n-zik-ps5), [librespot-ps5](https://github.com/stupiditytries/librespot-ps5), [shsrv](https://github.com/ps5-payload-dev/shsrv) by John Törnblom, miami-ytradio and BrowserPS5 | GPL-3.0-or-later |
| `src/music.cpp`: where things lie in YouTube Music's answers | YT Music for PS5 | GPL-3.0-or-later |
| `app/light.cpp` and the HDR part of `app/ps5.cpp` | VeyAmux for PS5 (`app/screen.cpp`). That a title must be added to the console with HDR in its description was found by [EVO Player](https://github.com/sainsaji/EVO-PLAYER-PS5) | GPL-3.0-or-later |
| `app/ps5.cpp`: how the picture, the controller and the keyboard are called | [JuiceBox for PS5](https://github.com/kazunull/JuiceBox) by kazunull (GPL-3.0). The picture's layout in memory is from the PS5 port of [SDL2](https://github.com/ps5-payload-dev/SDL) (zlib licence) | GPL-3.0-or-later |
| In the app: its start code, `sce_module/libc.prx`, and the tool that packs it | [ps5-native-app-boilerplate](https://github.com/BlackBearRevived/ps5-native-app-boilerplate) by BlackBearReloaded at 1b8dc01 | GPL-3.0-or-later |
| `vendor/stb/` | [stb_image and stb_truetype](https://github.com/nothings/stb) by Sean Barrett | MIT or public domain |
| `tools/dashboard/archivo-black.woff2`, and the letters on the icon and the background | [Archivo Black](https://github.com/Omnibus-Type/ArchivoBlack) by Omnibus-Type | OFL-1.1 (`OFL-Archivo-Black.txt`) |
| `vendor/figtree/` | [Figtree](https://github.com/erikdkennedy/figtree) by Erik Kennedy | OFL-1.1 (`OFL-Figtree.txt`) |
| `vendor/qrcodegen/` | [QR Code generator](https://www.nayuki.io/page/qr-code-generator-library) by Project Nayuki | MIT |
| `vendor/veyamux/external/tinygltf/json.hpp` | [JSON for Modern C++](https://github.com/nlohmann/json) by Niels Lohmann | MIT |
| Linked in | [FFmpeg](https://ffmpeg.org) 7.1.6 (LGPL-2.1-or-later), [curl](https://curl.se) 8.24.0 (curl licence), [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 3.6.8 (Apache-2.0 or GPL-2.0-or-later), Mozilla's certificate list (MPL-2.0), [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) (GPL-3.0-or-later) | as named |

Not made or endorsed by Google, YouTube, Sony or Spotify. Their names belong to them, and no files of theirs are included.
