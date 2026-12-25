# Mu Online 0.97k — source code reconstruction

[![Project website](https://img.shields.io/badge/project%20website-mu--linux.com-0ea5e9?logo=googlechrome&logoColor=white)](https://mu-linux.com/es/)

[🇪🇸 Español](README.md) | 🇺🇸 English | [🇧🇷 Português](README.pt-BR.md)

C++ port of the **Mu Online 0.97k** client (`main.exe`, MD5
`eb95ac0785e40a7ad60c9ddb5d8bef34`), reconstructed by reverse engineering the
original binary.

The compiled client **behaves like the original binary**: same login flow, same
rendering, same packets. It is not a rewrite or a client "inspired by": every
function is a port of its counterpart in the binary, and deliberate deviations
are documented in a comment next to the code.

On top of that base, the features of the `Main.dll` injection DLL were
integrated (Phase 2), Linux support was added (Phase 3), and the client moved
to 64 bits with real timing, a modern renderer and Unicode text (Phase 4).

---

## Status

**The reconstruction is complete.** There are no functions of the binary left
to port. A latent bug may still show up when an uncommon path gets exercised,
and it gets fixed by comparing against IDA, but the reverse-engineering base is
done (tag `0.97.00`).

The client starts, connects, logs in, picks a character, enters the world and
plays: terrain, characters, NPCs and monsters, inventory, equipment, shop,
vault, trade, chat, party, guild, combat, skills, effects, events, sound and
music.

| Platform | Renderer | Status |
|---|---|---|
| Windows x64 | OpenGL 3.3 and WebGPU (DirectX 12, DirectX 11, Vulkan) | Complete; this is the published build |
| Linux x64 | OpenGL 3.3 and WebGPU (Vulkan) | Complete; this is the published build |
| Browser | WebGPU | Beta (the site's `/jugar`) |

### What's new in 0.97.54

- **Experience bar:** uses the server's curve and goes back to 0 on level up.
- **High level cap:** with the cap at 1000 there are no more white squares on
  the orbs, the AG bar and the buttons. Experience is shown unsigned.
- **Map (Tab):** double-click a walkable spot and the character walks there on
  its own.

**Compatibility: client 0.97.54 ↔ [server 0.97.53 or 0.97.54](../README.en.md).**
The protocol stays at version 15.

### What's new in 0.97.53

- **No more `item.bmd` or `skill.bmd`:** item and skill names and data come only
  from the catalog the server sends.
- **Web client:** a background tab no longer disconnects or speeds up the game
  when you come back.
- Fixes: a crash when skins loaded while packets were arriving.

**Compatibility: client 0.97.53 ↔ [server 0.97.53](../README.en.md).** The
protocol stays at version 15, but the client needs a 0.97.53 server for skill
and item names.

### What's new in 0.97.52

- **Monitor resolutions:** the desktop client and the launcher only offer the
  ones the monitor has; if the saved one is missing, the largest one that fits
  is used on startup. The web client still offers all of them.

**Compatibility: client 0.97.52 ↔ [server 0.97.52](../README.en.md).** The
protocol stays at version 15: it also connects to a 0.97.51 server.

### What's new in 0.97.51

- **Skins:** K window with sets, wings, pets and weapons, a rotating preview and
  unlocking by code.
- **Celestial Warden** (Noria): weapon skill and glow tinted with Glow Crystals,
  with a recipe guide in the chaos box.
- **`/ware` warehouses** with arrows in the panel title.
- **`MU_VERSION`** and the 0.97 scenes in `src/scenes/v097/` (see
  [Compiled version](#compiled-version-mu_version)).
- Fixes: NPCs frozen after coming back into the viewport; in the web version,
  emoji as boxes and the screenshot.

**Compatibility: client 0.97.51 ↔ [server 0.97.51](../README.en.md).** The
protocol stays at version 15: it also joins a 0.97.50 server, without the new
features.

### What's new in 0.97.50 — end of Phase 5

- **64 bits only:** SDL3 with WebGPU (DirectX 12, DirectX 11 or Vulkan) and
  OpenGL as fallback. The x86 build, `mu97k.sln` and the Win32 backend are
  removed.
- **Launcher.** It installs and updates the client and lets you play while it
  downloads. See [Launcher](../docs/launcher.en.md).
- **MU-Guard.** The client guardian runs when the server asks for it. See
  [MU-Guard](../docs/mu-guard.md).
- **Encrypted content:** the `.toml` files of `Content/` go in packs.
- **Server data** instead of the 0.97k values: Chaos recipes, item
  requirements, durability and prices, skill damage, quests, warehouse tax
  and the physical damage in the character panel.
- **Web version** (`/jugar`) with touch and gamepad controls, and **control
  mode for the Steam Deck**.
- No word filter in chat or names.

**Compatibility: client 0.97.50 ↔ [server 0.97.50](../README.en.md).** The
protocol moves to version 15: it cannot join older servers, and older clients
cannot join a 0.97.50 server.

### What's new in 0.97.46

- **Server identity.** With `ServerPublicKey` compiled in, that key is the root:
  an edited `server.pub` no longer replaces it and rotations are verified by
  signature (`User/Cache/server-<key>.chain`). A fake refusal before the
  handshake no longer leaves the connection unencrypted, with a compiled key
  the ConnectServer must be encrypted, and on a clean install first contact
  saves the key. See [Server identity](../docs/identidad-del-server.md).
- **Item tooltip** with the options and percentages the server sends; without
  them the 0.97k values remain.
- **Improved water and lighting** with WebGPU, which can be turned off in
  *Advanced > Lighting*. Per-map profiles in `Content/map/maps.toml`.
- Effect fixes after a map change, Mana Shield, Flame and Hellfire.

**Compatibility: client 0.97.46 ↔ [server 0.97.46](../README.en.md).** The
protocol does not change: it also joins a 0.97.45 server.

### What's new in 0.97.45 — Phase 5, first part

- **Content per entity.** `Data/` becomes `Content/` (one folder per item,
  monster, NPC, set, map and effect, with its `.toml`) and `System/` (the
  minimum needed to start); the player's settings, cache and logs go to
  `User/`. See [Data layers](#data-layers). An old client with `Data/` is moved
  to the new layout with `tools/migrar_data.py`.
- **HD pack.** The client ships a ×2 texture pack (`HDTextures = 1`). See
  [HD pack](#hd-pack).
- **Encrypted channel** with the GameServer and with the ConnectServer,
  authenticated with each server's identity, which the client remembers in
  `User/Cache/`.
- **Content from the server.** On the logo screen, the client downloads from the
  ConnectServer the `.toml` files that differ from its own. If the server does
  not answer, it keeps what it has.
- **Catalog:** gates, mana, AG and range of skills, item stacking and prices,
  the `/move` list and music per map come from the server, cached on the client.
- **Data in tables.** Monster, item, character and skill models, interface
  textures, sounds and each map's loads come from `.toml` files; the network
  dispatcher is a table and the code is organized by layer (`src/app`,
  `assets`, `audio`, `game`, `net`, `platform`, `render`, `rhi`, `scenes`,
  `ui`).
- **From the server:** monster life, details of your own buffs (the C panel
  shows what each one adds), other players' attack speed, explicit rejections
  and the GM and administrator sign above the head.
- **Fonts:** `.ttc` collections, system CJK fonts and simulated bold.
- **Release builds without test tools:** F9 (benchmark) and F12 (FPS and render
  profile) only in Debug or with `-DMU_BENCHMARK=ON`. `debug.log` and
  `fonts.log` go to `User/` and are deleted on exit if there were no errors.

**Compatibility: client 0.97.45 ↔ [server 0.97.45](../README.en.md).** The
protocol moved to version 13 and is negotiated on connect: with a server of
another version, login shows *"wrong version"*.

### What's new in 0.97.40 — end of Phase 4

- **64 bits.** The client is built and published as x64. The 32-bit layouts of
  the original binary (entities, models, pools, pointers stored in integers)
  were migrated to their native sizes.
- **Real timing.** The simulation runs at 25 steps per second, like the
  original, and drawing is separate: more FPS don't speed the game up. FPS
  limit and VSync are configurable.
- **Modern renderer.** OpenGL 3.3 core with shaders instead of the 0.97k's fixed
  pipeline, and a second WebGPU backend (Dawn) on DirectX 12, DirectX 11 or
  Vulkan. See [Rendering](#rendering).
- **New graphics options**, all off by default: texture quality, sharpening,
  antialiasing (FXAA and 4x MSAA), cast shadows, draw distance, and an optional
  HD texture pack.
- **Unicode text.** The client types, draws and sends UTF-8: character and
  guild names in any script, color emoji, chat up to 200 bytes and fallback
  fonts for Chinese, Japanese, Korean, Arabic, Hebrew, Thai and Devanagari. See
  [Text, languages and Unicode](#text-languages-and-unicode).
- **Text sent by the server.** Item, monster and skill names, the tooltip lines
  of custom items and the client's own texts arrive from the server translated
  into the player's language.
- **Interface.** Paged event panel (H key), buff bar with time left and who cast
  it, chat with a history of the last messages, emoji picker, wide screens up to
  3440x1440 with the interface anchored to the edges, fog with per-map
  distances defined by the server.
- **Linux x64** with WebGPU on Vulkan, on X11 and Wayland.

**Compatibility: client 0.97.40 ↔ [server 0.97.40](../README.en.md).**
The protocol changed (40-byte names and 200-byte chat), so client and server
have to be updated together: an older client no longer gets into a 0.97.40
server, and vice versa.

---

## What you need

- **The assets are already included** in `bin/Client/Content/` and
  `bin/Client/System/` (~375 MB with the HD pack: `.bmd` models, `.ozj`/`.ozt`
  textures, maps, sounds, music and the fallback fonts). Clone, build, and it
  runs.
- **A graphics card with OpenGL 3.3**, with its driver installed. WebGPU also
  needs DirectX 12, DirectX 11 or Vulkan; if the device can't be created, the
  client keeps going with OpenGL.
- **A 0.97.45 or later server.** The port is validated against
  [MuEmu - Linux](../README.en.md) (season
  0.97k), which is the authoritative source for the packet format. Each client
  Release says which server version it works with. 0.97k servers without the
  0.97.40 changes (for example,
  [MuEmu - Kayito](https://github.com/nicomuratona/MuEmu-0.97k-kayito)) use
  10-byte names and are not compatible with this client.

---

## Building

The client uses **SDL3** for window, input, sound and networking, and
FreeType, HarfBuzz and SheenBidi for text. Everything is downloaded at
configure time, at pinned versions, so the first configure needs internet.

There is a single path: **SDL3 with WebGPU, 64-bit**, for Windows, Linux and
the browser. The x86 builds and the original binary's `Win32` backend (with its
`mu97k.sln`) were removed: they confused first-time builders and nobody tested
them. The tests that compare against the original binary, which is 32-bit,
still build their own test programs as x86.

### Windows x64

Requires **Visual Studio 2022** with the C++ desktop toolset (it ships CMake)
and [vcpkg](https://github.com/microsoft/vcpkg) for Dawn, the WebGPU backend.
The `VCPKG_ROOT` environment variable has to point at a vcpkg copy (the one
that comes with Visual Studio or your own `git clone` both work):

```
cmake --preset windows-sdl3-x64-release
cmake --build --preset windows-sdl3-x64-release
```

The first configure takes a while: vcpkg builds Dawn and then keeps it in its
cache. Everything links statically, with the static C++ runtime (`/MT`), so the
exe ships no DLLs of its own and doesn't need the Visual C++ redistributable.
The Dawn version is pinned by the baseline in `vcpkg-configuration.json`; to
move to the newest: `vcpkg x-update-baseline`. The custom triplet lives in
`cmake/triplets/`.

Output: `bin/Client/main.exe` (plus `main.map` to resolve crash stacks). The
project links straight into `bin/Client/`, where the assets and `Config.ini`
live, so there is no intermediate copy and no risk of ending up running a stale
binary.

### Linux x64

You need Git, CMake 3.25+, Ninja, Python 3, pkg-config, GCC/G++ and vcpkg (with
`VCPKG_ROOT` pointing at it), plus the desktop development libraries:

- **Debian/Ubuntu:** `build-essential cmake ninja-build git python3 pkg-config
  libx11-dev libx11-xcb-dev libxext-dev libxrandr-dev libxinerama-dev
  libxcursor-dev libxi-dev libgl1-mesa-dev libegl-dev libasound2-dev
  libpulse-dev libwayland-dev libxkbcommon-dev libdecor-0-dev wayland-protocols
  libvulkan-dev`. Ubuntu 22.04 ships CMake 3.22: install CMake 3.25+ before
  configuring. On other distributions, the equivalent packages.

```sh
cmake --preset linux-x64-release
cmake --build --preset linux-x64-release
```

The executable ends up in `build/linux-x64-release/bin/main` (not in
`bin/Client/`, so it doesn't mix with the Windows one). To run it against the
repo's assets, point `MU_ASSET_ROOT` at `bin/Client` (see
[Running on Linux](#running-on-linux)).

### Windows x64 with MinGW

An alternative to Visual Studio: it builds with MinGW-w64 (GCC), with SDL3. The
presets cross-compile from Linux; on Debian/Ubuntu you need
`g++-mingw-w64-x86-64-posix` and `ninja-build`. There are two:

- `mingw-x64-release`: OpenGL only, no vcpkg.
- `mingw-x64-webgpu-release`: OpenGL and WebGPU, with Dawn from vcpkg (needs
  `VCPKG_ROOT`, like the Linux x64 one, and MinGW-w64 12 or newer: Debian 13 or
  Ubuntu 25.04 onwards). With MinGW, Dawn is built **with the
  Vulkan backend only**: the Direct3D ones need headers MinGW doesn't ship. The
  Options menu doesn't offer DirectX 11 or DirectX 12, and a `d3d12`/`d3d11`
  saved in `Config.ini` is read as automatic WebGPU, which uses Vulkan.

```sh
cmake --preset mingw-x64-webgpu-release
cmake --build --preset mingw-x64-webgpu-release --target mu97k
```

The executable ends up in `build/<preset>/bin/main.exe` and is fully
static (it doesn't need the toolchain DLLs); copy it into `bin/Client/` to play.
GCC has no `__try`/`__except`: the places that catch an invalid access with
MSVC run without that guard, as on Linux. Building with MSYS2 on Windows is not
tested yet.

### For contributors

- A new `.cpp` is added to `CMakeLists.txt` (the list is explicit). CI fails
  if an entry is repeated or missing on disk; you can check locally with
  `python .github/scripts/check_cmake_sources.py`.
- Dependencies included in the repo: `lib/stb` (`.ozj`/`.ozt` textures and
  screenshots), `lib/miniaudio` (music), `lib/utf8proc` (Unicode
  normalization) and `lib/libunibreak` (where a line may break). SDL3,
  FreeType, HarfBuzz and SheenBidi are downloaded at configure time; Dawn, with
  vcpkg.
- CI builds Windows x64 and Linux x64 with WebGPU, runs the unit and isolated
  tests, and builds the Linux packages.

---

## Configuring and playing

### Pointing it at your server

The server address and identity are **compiled into the client**, as in MU 5.2:
there is no config file to ship. They live in `src/Config/ServerConfig.h` and
point to the project's reference server; to use yours, edit that file and
rebuild.

The address can be an IP or a host name (the client resolves it through DNS,
like the original). A name is better: no public IP is hardcoded and the server
can move without a rebuild. If the domain is on Cloudflare, the record must be
**unproxied** ("DNS only"): the proxy only lets web traffic through and cuts the
game connections.

```cpp
constexpr char           ConnectServerIP[]   = "mu.server-pups.space";
constexpr unsigned short ConnectServerPort   = 44405;   // 0 = no ConnectServer
constexpr char           GameServerIP[]      = "mu.server-pups.space";
constexpr unsigned short GameServerPort      = 55901;
constexpr char           CustomerName[]      = "MuLinux";
constexpr char           ServerSerial[]      = "TbYehR2hFUPBKgZj";
constexpr char           ClientVersion[]     = "0.97.40";
```

**Addresses.** With a non-zero `ConnectServerPort` the ConnectServer flow is
used: the client requests the real list (`F4/02`), the server answers with names
and load, and picking one sends `F4/03`, which redirects to the GameServer; if
the ConnectServer does not answer, it connects to the GameServer. With `0` it
connects straight to the GameServer and the server-select shows a fixed entry.

> The server-select **always** shows up, even when pointing straight at the
> GameServer: it is a screen of the original flow, not a sign that you are
> reaching the ConnectServer.

**Server identity.** All three values must match the GameServer's
(`MuServer/GameServer/DATA/GameServerInfo - StartUp.dat`). If any of them does
not match, the client **connects but never gets in**, with no useful message:

| Value | Where it comes from | What happens if it doesn't match |
|---|---|---|
| `CustomerName` | `CustomerName=` in the `.dat` | The client connects, decrypts garbage and hangs on *"connecting to the GameServer"* forever |
| `ServerSerial` | `ServerSerial=` in the `.dat` | Same as above, **and** the login returns *"wrong version"* |
| `ClientVersion` | `ServerVersion=` in the `.dat` | Login rejected with *"wrong version"* |

`CustomerName` and `ServerSerial` feed the encryption key, which the GameServer
derives from both combined (`GameServer/HackCheck.cpp::InitHackCheck`).
`ServerSerial` does double duty: it goes into that derivation and the server
also compares it byte by byte at login. `ClientVersion` accepts `0.97.40` or
`09740`.

**To troubleshoot**, `debug.log` records the address in use and the derived key
at startup:

```
ServerConfig: ConnectServer=mu.server-pups.space:44405 GameServer=mu.server-pups.space:55901 version='09740'
MuEmu: InitKeys CustomerName='MuLinux' Serial='TbYehR2hFUPBKgZj' -> EncDecKey1=0xC2 EncDecKey2=0x01 (xor=0xC2 add=0xC2)
```

If the client hangs while connecting, that line is the first thing to check:
compare it with the server's `CustomerName`.

### Player options

Preferences are read from **`Config.ini`**, with the same sections and keys the
`Main.dll` injection DLL used, so the `Config.ini` you already have works. On
Windows it is `bin/Client/User/Config.ini` (the `Config.ini` next to the exe is
the template copied there on first start; `Macro.txt`, `Cache/`, `Screenshots/`
and `debug.log` also live in `User/`); on Linux, `~/.local/share/mu97k/Config.ini`.
Most of them can also be changed from the in-game options menu, which saves them
to the same file.

On Windows, if a key is missing from `Config.ini` the registry wins (where the
original 0.97k kept what the official launcher configured) and, if it is not
there either, the binary's default. What was applied is logged to `debug.log`
(`Config.ini: ...` line).

| Key | Default | Notes |
|---|---|---|
| `[Window] WindowMode` | — (deviation) | `1` = windowed, `0` = fullscreen. The 0.97k only runs fullscreen and looks for a 16-bit video mode that does not exist on Windows 10/11. |
| `[Window] Borderless` | — (deviation) | `1` = no title bar or border. Windowed mode only. |
| `[Window] Resolution` | `0` (640x480) | DLL indices: `0` 640x480, `1` 800x600, `2` 1024x768, `3` 1280x1024, `4` 1280x720, `5` 1366x768, `6` 1600x900, `7` 1920x1080, and `8` 3440x1440 (deviation). Note: `4` is not the registry's `4` (there it is 1600x1200). On wide screens the interface and notices are anchored to the edges. |
| `[Window] RenderBackend` | `opengl` | Rendering backend; see [Rendering](#rendering), which also lists the graphics options (`TextureQuality`, `Sharpness`, `Antialiasing`, `Shadows`, `DrawDistance`, `HDTextures`). |
| `[Window] RenderDecoupled` | `1` | Decouples rendering; `0` restores the 40 ms cap. Simulation stays at 25 Hz. |
| `[Window] FpsLimit` | `60` | FPS cap while rendering is decoupled; `0` = unlimited. Options → Screen offers 25/30/60/120/144/unlimited. |
| `[Window] VSync` | `0` | Vertical synchronization. Decoupling, VSync and FPS changes apply immediately and are saved from Options → Screen. VSync also caps unlimited rendering at the display refresh rate. F12 toggles the FPS counter on the left inside the game, including fullscreen; it starts hidden. |
| `[Sound] EnableSound` | `1` | Sound effects. |
| `[Sound] EnableMusic` | `0` (off) | The repo's `Config.ini` ships it as `1`. The login theme is `Data\Music\MuTheme.mp3`, which the pack does not include (as in the original). |
| `[Sound] SoundLevel`, `MusicLevel` | — (deviation) | Volume from `0` (muted) to `9` (original volume); like the DLL, each level is 6.25 dB. |
| `[Input] WalkMode` | `0` (deviation) | `0` = walk with the mouse and the keyboard (WASD), `1` = keyboard only, `2` = mouse only, like the original. Also in Options → View and keyboard. |
| `[Input] LookSpeed` | `5` (deviation) | How fast the arrow keys and the mouse turn the camera, from `1` to `9`. Also in Options → View and keyboard. |
| `[Camera] View`, `Zoom` | `0`, `100` (deviation) | Camera view (`0` = normal, `1` = close, `2` = far, `3` = first person) and distance in % of the normal one (`40` to `170`). Changed with **Z**, the mouse wheel or Options → View and keyboard. |
| `[User] Username` | — | Prefills the login username field. |
| `[Language] LangSelection` | — (`Text.bmd`, which here is the Spanish variant) | Interface language: `Eng`, `Spn` or `Por`. Picks among the `Text_*.bmd` and `Dialog_*.bmd` in `Data/Local/`, and is the language the client asks the server for item, monster and skill names; see [Text, languages and Unicode](#text-languages-and-unicode). It is also the launcher language (Spanish when unset). |
| `[MiniMap] Alpha`, `ZoomLevel` | `10`, `0` | Minimap transparency (`3` to `10`) and zoom (`0` to `6`). |
| `[Antilag] Delete…` | `0` | Turn off parts of the rendering for slow machines: `DeleteShadows`, `DeleteObjects`, `DeleteFloor`, `DeleteSkills`, `DeleteStaticEffects`, `DeleteDynamicEffects`, `DeleteWings`, `DeleteHealthBar`, `DeleteInterface`, `DeleteWeather`, `DeleteGlow`. |
| `[Font] FontName`, `FontHeight`, `FontBold`, `FontItalic`, `FontCharset`, `FontWidth`, `FontUnderline`, `FontQuality`, `FontStrikeOut` | Arial, height by resolution | Like the DLL: fixed height (capped at 25) and the big font at twice the size. The repo's `Config.ini` ships Verdana 13. If the whole `[Font]` section is removed, the client goes back to the original font. |
| `[Font] TextShadow`, `TextOutline`, `ColorEmoji` | `0`, `0`, `1` | Text shadow and outline, and color emoji (deviations). Also in Options → Font. |

### Shortcuts that are not in the original

| Key | What it does |
|---|---|
| **W A S D** | Walk towards that side of the screen. With **Shift** the hero stays in place |
| **F** / **T** (hold) | Normal hit / selected skill on the nearest monster |
| **R** | The second potion, which is on **W** in the original. With `WalkMode=2` it goes back to **W** |
| **Z** | Changes the view: normal, close, first person, far. On reaching the normal one the camera goes back to its usual angle |
| **←** **→** / **↑** **↓** | Turn the camera around the hero / tilt it up and down, in any view. Dragging with the middle button does the same |
| **X** | The mouse turns the camera, and again gives the cursor back. While it turns, the left button works as **F** and the right one as **T** |
| **Q**, in the far view | Lets the camera tour the map while the hero stays: **W A S D** move it (with **Shift**, faster), and the mouse, the arrows and the wheel turn it and bring it closer; a double click on the **Tab** map takes it there. **Q** again comes back. While fighting, or with life missing, it is still the potion |
| Mouse, in first person | Turns the view, with the crosshair in the center. **X**, **Esc**, a window or the chat free the cursor, and a click on the world looks around again |
| Mouse wheel | Moves the camera closer or farther; over the chat, scrolls it |
| **F10** / **F11** | Same as **X** / puts the camera back to normal, as in the injection DLL |
| **F12** | Shows or hides the FPS |
| **H** | Event panel |
| **Ctrl+V** | Pastes into the text field |

### Running on Windows

Run `bin/Client/main.exe`.

### Running on Linux

Each Release ships the Linux x64 package (in CI, the
`mu97k-linux-x64-release` artifact): the `.tar.gz`, its SHA256 and the library
inventory. It contains `main`, `Data`, licenses, README and `launch.sh`; it does
not carry the developer's `Config.ini`.

The executable is **ELF64 x86-64**, built on Ubuntu 24.04 (it uses no glibc
symbols newer than 2.39). SDL3, FreeType, HarfBuzz, SheenBidi, miniaudio and
Dawn are linked statically; OpenGL, Vulkan, glibc and the desktop libraries
(X11, Wayland, ALSA/PulseAudio) come from the system. On a desktop with the
graphics driver installed they are usually already there; if one is missing,
`ldd ./main` shows it. WebGPU needs the Vulkan loader (`libvulkan1` on
Debian/Ubuntu, `vulkan-icd-loader` on Arch) and the card's Vulkan driver.

Extract the `.tar.gz` on a Linux partition (on NTFS the execute permissions are
lost) and run `./launch.sh` from a terminal, without sudo. Configuration,
screenshots and `debug.log` are stored in
`${XDG_DATA_HOME:-$HOME/.local/share}/mu97k`; `MU_CLIENT_ROOT` picks another
directory. The first start creates a windowed 1024×768 configuration and never
overwrites existing preferences.

To read the assets from another folder without copying them (for example, an
NTFS disk or the repo's `bin/Client`), point `MU_ASSET_ROOT` at the folder
**that contains `Data`**:

```sh
MU_ASSET_ROOT='/run/media/user/HDD/path/Client' ./launch.sh
```

Without `SDL_VIDEODRIVER`, a Wayland session tries Wayland and then
X11/XWayland; the chosen backend and renderer are printed to stderr and
`debug.log` at startup. To force one: `SDL_VIDEODRIVER=x11 ./launch.sh` or
`SDL_VIDEODRIVER=wayland ./launch.sh`. WebGPU works on both.

Other Linux details:

- `libdecor` provides client-side window decorations. Without it, a compositor
  that doesn't decorate server-side may show the window without a frame.
- On HiDPI the game's logical resolution is kept and the compositor scales the
  image, which may look less sharp.
- Color emoji come from Noto Color Emoji, if it is installed (`noto-fonts-emoji`
  on Arch, `fonts-noto-color-emoji` on Debian/Ubuntu).
- Screenshots are taken with **Print Screen**. On KDE, Spectacle grabs it before
  it reaches the game.

---

## Rendering

The 0.97k draws with OpenGL 1.x's fixed pipeline, vertex by vertex. The client
keeps what you see (the same models, textures, blends and effects), but sends
it to the GPU through buffers and shaders. There are two backends, picked in
**Options → Screen → Advanced → Graphics** (`[Window] RenderBackend` in
`Config.ini`) and applied on restart:

| Backend | Key | What it uses |
|---|---|---|
| OpenGL | `opengl` (default) | OpenGL 3.3 core context. Available in every build. |
| WebGPU | `auto` | [Dawn](https://dawn.googlesource.com/dawn) chooses: on Windows it prefers Vulkan, and otherwise DirectX 12 or 11; on Linux, Vulkan. |
| DirectX 12 / DirectX 11 / Vulkan | `d3d12` / `d3d11` / `vulkan` | WebGPU forced onto that API. DirectX only on Windows. |

WebGPU only exists in the x64 builds. If the device can't be created, the
client keeps going with OpenGL. With WebGPU the models stay resident on the GPU
and skinning (deforming the mesh with the bones) runs on the GPU.

The active backend and the card are written to `debug.log` at startup (for
example `WebGPU: Vulkan | NVIDIA GeForce RTX 3080 Ti`).

> **NVIDIA and DirectX:** NVIDIA's driver ships a profile for executables named
> `main.exe` that caps DirectX 11 and 12 at 60 FPS. Vulkan doesn't have it; that
> is why `auto` prefers it on Windows.

### Graphics options

They are all deviations from the original and, except for `Brightness`, start off:
with it at `0` and the rest at their defaults it looks like the 0.97k. They are changed
from the same submenu, **Options → Screen → Advanced → Graphics** (`Brightness`, under
**Lighting**), and saved under `[Window]`.

| Key | Values | What it does |
|---|---|---|
| `TextureQuality` | `0` original, `1` mipmaps, `2` mipmaps + bicubic | Distant textures without shimmering. Switching to mipmaps applies on restart. |
| `Sharpness` | `0` to `3` | Edge sharpening on the 3D image; `3` is AMD CAS's maximum. |
| `Antialiasing` | `0` off, `1` FXAA, `2` 4x MSAA, `3` 4x MSAA + FXAA | MSAA applies on restart. |
| `Shadows` | `0` the original's flat shadow, `1` soft, `2` strong | Cast shadows with a shadow map. |
| `DrawDistance` | `0` to `3` (×1, ×1.3, ×1.6, ×2) | Draw range when the horizon is in sight: at normal, the fog closes 42 tiles past the hero. |
| `Brightness` | `0` original, `1` bright, `2` brighter, `3` brightest | Lifts the dark parts of the map (characters, objects and ground) without blowing out the light ones. |
| `HDTextures` | `0` / `1` | Uses the `-hd` versions found next to the files (see [HD pack](#hd-pack)). The repo ships a ×2 texture pack; applies on restart. |

The **views** (**Z** or the mouse wheel) move the camera closer or farther, and the
**arrow keys** turn and tilt it around the hero; the normal one, not turned, is the
original camera and sees what it sees. Tilting it until the horizon shows, or first
person, brings in the sky, the draw distance and a depth fog that hides the edge of
the map. That fog replaces the one of each map, which is set by the server
(`MapFog.txt`).

### HD pack

High-definition versions go **next to the classic file**, in the same folder
and the same format, with a `-hd` suffix before the extension:

- **Textures.** `Data/Object1/house.OZJ` → `house-hd.OZJ`, and the same with `.OZT`. They are the same image upscaled by an integer factor
  (×2, ×4…), so the model's UVs do not change; one that is not an integer
  multiple is ignored. The classic one loads first and the HD one replaces it a
  few frames later.
- **Models.** `Data/Player/ArmorMale04.bmd` → `ArmorMale04-hd.bmd`. A remade
  model can ask for its own textures: they go next to it with a normal name and
  can have their own `-hd` in turn.

They are used with `HDTextures = 1`; with `0` no extra file is looked up. It is visual only: the server is not involved.
Since 0.97.45 the client ships a ×2 texture pack in `Content/` (about 1800
`-hd` textures for maps, items, effects and interface, ~90 MB).

### Data layers

The code asks for files with `Data/...` paths (the original 0.97k layout).
`Data` is no longer a folder: the client looks for each file in these folders
next to `main.exe`, in this order (the first one that has it wins):

1. `Servers/<ip>_<port>/`: content of the server you are connected to.
2. `Packs/<name>/`: the player's optional packs, in alphabetical order.
3. `Content/`: game content in the new layout.
4. `System/`: the minimum needed to start (fonts, network keys, macro
   template). An old install with `Data/` is still read as this layer;
   `tools/migrar_data.py` moves it to the new layout.

All four mirror the inside of `Data`: `Packs/MyPack/Object8/house.OZJ`
replaces `Data/Object8/house.OZJ`. `Content/alias.toml` maps old folders to the
new ones (`"Object8" = "map/atlans/objects"`). A `-hd` version is only used if
it is in the same layer as the classic file or in one that wins: a pack can
ship only `-hd` files, but the `-hd` in `Data` does not override what a pack
replaced. Layers are read at startup and logged in `User/debug.log`.

Items, monsters, NPCs and armor sets are already per entity: each one is a folder
(`Content/item/00-swords/000/`, `Content/monster/01-BullFighter/`, `Content/npc/251-HanzoTheBlacksmith/`,
`Content/set/01-Dragon/`) with its model, textures and a `.toml` of its type
(`item.toml`, `monster.toml`, `npc.toml`, `set.toml`) naming the Data folder it replaces (`source`). The skeleton, class
bodies, wings and helpers are in `Content/player/base/`. At
startup every file in those folders answers for `Data/<source>/<file>`, so no
alias has to be written by hand.

The rest of `Content/`:

- `text/<language>/` (`spn`, `eng`, `por`, `kor`): `Text.bmd`, `Dialog.bmd` and
  `NPCName.txt` for each language, without a suffix in the name.
- Tables live with their topic: `map/Gate.bmd` and `quest/quest.bmd`, which
  are also the fallback for what the server sends in the catalog. The item and
  skill tables (`item.bmd`, `skill.bmd`) no longer exist: only the server sends
  them.
- `audio/sound/<kind>/`: sounds split into `ambient`, `effect`, `interface`,
  `monster`, `npc`, `player` and `skill`.
- `monster/unused/`, `npc/unused/`, `player/unused/` and `item/unused/`:
  models and textures the 0.97k does not load, from later versions (monsters
  grouped by the 5.2 map that creates them: Kalima, Aida, Castle Siege,
  Crywolf...; `player/unused/` holds the Dark Lord and `item/unused/` its
  items, the elemental rings and necklaces, Kundun...). They stay
  registered, so they remain available for custom content.

---

## Text, languages and Unicode

The 0.97k stores and draws text in Windows-1252: Latin alphabet only, and
character names are 10 bytes. Since 0.97.40 **client and server use UTF-8 end to
end**.

### What you can type

- **Character and guild names** in any script: up to 10 characters for a
  character and 8 for a guild (each counts the way the player sees it, even if
  it takes several bytes). Letters, marks and digits are accepted; the server
  applies the same rule and stores them normalized (NFC). Accounts and passwords
  stay ASCII.
- **Chat, whispers, guild notices and `/post`** up to 200 bytes.
- **Input:** the system keyboard (with an IME for Chinese, Japanese or Korean)
  and **Ctrl+V** to paste.
- **Emoji** in color, with the system font (Segoe UI Emoji on Windows, Noto
  Color Emoji on Linux). There is a picker next to the chat field, and the codes
  `:D`, `<3` and `:fire:` are replaced with their emoji. With
  `[Font] ColorEmoji=0` they come out black and white.

### How it is drawn

Text goes through HarfBuzz (glyph shaping, ligatures), SheenBidi (right-to-left
scripts such as Arabic and Hebrew) and libunibreak (where a line may break in
chat, bubbles and dialogs). Whatever the chosen font lacks is looked up,
character by character, in the fallback fonts in `bin/Client/System/Font/`
(Chinese, Japanese, Korean, Arabic, Hebrew, Thai, Devanagari and emoji) and then
in the system's. More `.ttf` or `.otf` files can be added to that folder; the
details are in [`Respaldo-README.md`](bin/Client/System/Font/Respaldo-README.md).

`[Font]` in `Config.ini` picks the main font, its size, the smoothing
(`FontQuality`), a shadow (`TextShadow=1`) and an outline (`TextOutline=1`); it
can also be changed from Options → Font.

### Languages and texts sent by the server

`[Language] LangSelection` (`Eng`, `Spn` or `Por`) chooses two things:

1. **The client's texts**, as in the original: the `Text_*.bmd` and
   `Dialog_*.bmd` in `Data/Local/`.
2. **The texts it asks the server for.** On connecting, the client tells the
   server its language, and the server sends it, along with the content
   catalog, the translations for that language:

| Server file | What it translates |
|---|---|
| `Data/Text/<language>/Item.txt` | item names |
| `Data/Text/<language>/Monster.txt` | monster and NPC names |
| `Data/Text/<language>/Skill.txt` | skill names |
| `Data/Text/<language>/Tooltip.txt` | tooltip lines of custom items |
| `Data/Text/<language>/Client.txt` | the client's own texts (options, event panel, buff bar, window title) |

Anything not translated comes from the client's `.bmd` files (or, for
`Client.txt`, from the English built into it). This way a server can translate
its custom items, or fix a translation, without shipping a new client. In
`Client.txt`, each line's `%d`/`%s` must be the same as the English ones and in
the same order: otherwise the client discards the line and uses its own.

The files are edited by hand (UTF-8 without BOM) or from the translation editor
in the server's web panel, which validates the same things as the client. The
format is explained in each file's header.

---

## How to add custom items

With the injected `Main.dll`, a custom item was added on both sides: the server
defined it in its `Item.txt`, and the client needed a regenerated `item.bmd`
plus the `Encoder` `.txt` files (`CustomItem.txt`, `CustomGlow.txt`, etc.)
packed into `ClientInfo.bmd`. If client and server did not match, the item
looked wrong or the server rejected it.

Now **the server is the only source**. On login it sends the client a catalog
with every definition (items, monsters, effects, pets). The client **only needs
the model files** (`.bmd` and textures). There is no `item.bmd` to regenerate
and no code to touch.

On the server, an item lives in two places:

| Where | What |
|---|---|
| `Data/Item/Item.txt` | the item row: name, stats, classes, size and slot |
| `Data/Items/NN-section.toml` | everything else: model, glow, bow, wing, pose, effects, tooltip, pet, stacking and price |

There is one file per section (`00-swords.toml`, `13-helpers.toml`, …) with one
table per item, by its index: `[020]` is item `0,20`. Only items that need more
than their `Item.txt` row have a table. Each file's header lists every key.

On the client, an item's model goes in **the item's folder**:
`bin/Client/Data/Item/NN-section/III/` (the `.bmd` and its textures together).
Adding an item means creating that folder with its number and putting the model
inside.

### Indexes: the classic range and the extended one

Each item section (swords, axes, …, jewels) has **32 indexes** (0 to 31) in
0.97k. Each section also accepts indexes **32 to 511**: these are *added*
items. They travel with 13 bits in the protocol (the item uses 7 bytes instead
of 5), so they fit without overwriting any vanilla item.

An added item has to say **which vanilla item it imitates** (the *Behavior*
column of `Item.txt`): that decides the logic 0.97k has written per item type
(whether it is a bow and uses arrows, a wing, a jewel, which excellent options it
can have). Everything else comes from its own row and table.

### Example 1: the Knight Blade with another model

The item is inside the classic range (`0,20`):

```toml
# Data/Items/00-swords.toml
[020]
model = { name = "Sword21" }
glow = [191, 165, 127]
```

Client assets: `bin/Client/Data/Item/00-swords/020/` (`sword21.bmd` and its
textures). Without `folder`, the model is looked up in that folder.

### Example 2: the Crimson Knight Blade, outside the classic range

The same model as an added item (`0,32`), all in one row of
`Data/Item/Item.txt`. After the usual columns come: behavior, model folder and
name, and the glow color (RGB):

```
32	0	22	1	4	1	1	0	"Crimson Knight Blade"	...	00,020	"Item\00-swords\020\"	"Sword21"	255	40	40
```

It behaves like the Knight Blade (`00,020`), uses the `Sword21` model and glows
red. Test command: `/make 0 32`.

### Example 3: the Great Dragon set

Five pieces at index `21` of sections 7 to 11. Since the five share textures,
the model points to a folder of its own for the set:

```toml
# Data/Items/07-helms.toml
[021]
model = { folder = "Player/Custom/21/", name = "HelmMale22" }
```

and the same in `08-armors.toml`, `09-pants.toml`, `10-gloves.toml` and
`11-boots.toml`. Client assets: `bin/Client/Data/Player/Custom/21/`.

### Example 4: custom effects and inventory pose

`effects` adds effects the client draws on the model's bones, and `inventory`
the item's pose in the grid. For example, wings with the sparkles of the 5.2
Wings of Illusion:

```toml
# Data/Items/12-wings.toml
[032]
effects = [
	{ on = "equipped", type = "sprite", texture = "Effect/Flare.jpg", bones = [5, 6, 7, 8, 18, 19], color = [0.5, 0, 0], scale = 0.6, pulse = { speed = 0.002, scale = 0.2, color = 0.4 } },
	{ on = "equipped", type = "particle", particle = 1230, bones = [13, 31], chance = 2, color = [0.8, 0.8, 0.3], scale = 0.5 },
]
```

`on` says where the effect shows: `"equipped"` (worn, the default), `"ground"`
(dropped on the floor) or `"inventory"` (in the inventory, vault, shop or
trade). It takes a list too, for example `on = ["equipped", "ground"]`.
`inventory` only takes sprites: particles are drawn in the world and would not
show in the grid.

The server repo has a real case: `[000]` in `03-spears.toml` fixes the position
of the (vanilla) Light Spear in its slot, with the 5.2 correction.

### Example 5: a custom pet (Pet Rudolph)

The 5.2 Rudolph as a pet that circles the player and picks up nearby zen. It
uses a high index (`13,400`) on purpose, as an example of the extended range:

| Where | File | Defines |
|---|---|---|
| client | `bin/Client/Data/Item/13-helpers/400/` | the `xmas_deer.bmd` model and its textures |
| server | `Data/Item/Item.txt` | the item row: `Slot` 8 (helper), behavior `*` (it does not imitate a vanilla pet) and the model |
| server | `Data/Items/13-helpers.toml` | the pose, the tooltip and the pet |

```toml
[400]
inventory = { position = [0, -0.05], rotation = [270, 40, 0], scale = 0.0015 }
tooltip = [{ color = "gold", text = "Zen picker" }]

[400.pet]
abilities = [{ delay = 1500, interval = 1000, range = 3, type = "pickup", what = "zen" }]
blendMesh = 0
movement = { height = 20, period = 4000, radius = 50, type = "orbit" }
```

The client draws the movement; the abilities (picking up zen) run on the
server, which decides. Test command: `/make 13 400`.

### Example 6: a custom monster (Karane)

As with the DLL, with `Data/Custom/Encoder/CustomMonster.txt` (index, type
`0`=NPC `1`=monster, golden, scale, folder and model):

```
152		1		1		2.0		"Monster\\Karane\\"		"Karane"		// Karane
```

Or directly in `Data/Monster/Monster.txt`, with the same columns at the end of
the monster row:

```
152	0	"Karane"	...	0	0	1	1	2.0	"Monster\Karane\"	"Karane"
```

Client assets: `bin/Client/Data/Monster/Karane/`.

### Reference

Keys of each item in `Data/Items/NN-section.toml`:

| Key | Example | Does |
|---|---|---|
| `model` | `{ name = "Sword21" }` | own model; without `folder` it goes in `Data/Item/NN-section/III/` |
| `glow` | `[255, 40, 40]` | glow color per level |
| `bow` | `"crossbow"` | custom bow (`"bow"`) or crossbow |
| `wing` | `{ defense = 2, inc_damage = [25, 2], dec_damage = [20, 1] }` | constants of a custom wing (up to 7) |
| `inventory` | `{ position = [0, 0.05], rotation = [0, 90, 20], scale = 0.0025 }` | pose in the grid (`scale` 0 = vanilla) |
| `tooltip` | `[{ text = "Zen picker", color = "gold" }]` | up to 6 own lines under the name |
| `effects` | see example 4 | effects on the bones |
| `[NNN.pet]` | see example 5 | movement and abilities of a pet (slot 8) |
| `stack` | `255` or `[{ level = 1, max = 3, create = "14,22" }]` | stacking (server only) |
| `value` | `[{ level = 0, buy = 100, sell = 20 }]` | buy and sell price (server only) |

Tooltip colors: `white`, `blue`, `red`, `gold`, `green`, `darkred`, `purple`,
`darkblue`, `darkgold`.

Optional columns at the end of each `Item.txt` row (`*` = no value). If a value
is in both places, the `Item.txt` column wins:

| Column | Example | Does |
|---|---|---|
| Behavior | `00,020` | vanilla item it imitates in the logic |
| Folder and model | `"Item\00-swords\020\" "Sword21"` | model in the inventory, on the ground and on the character |
| Glow | `255 40 40` | glow color per level |
| Equipped folder and model | `"Item\Custom\FenrirMount\" "fenril_black"` | only if the item looks different when equipped (a mount) |
| Gate | `22` | for scrolls: always takes to that gate |

`mu-data validate <Data>` checks the files without starting the server. On
startup, an item with errors is not applied (none of its keys) and the reason is
written to `GameServer/LOG`. The web panel edits these tables from the custom
items editor and the price and stacking editor.

**Servers with the old files.** If `Data/Items` has no section file, the server
keeps reading `Custom/Encoder` (`CustomItem`, `CustomGlow`, `CustomBow`,
`ItemPosition`), `Item/CustomWing.txt`, `Item/ItemStack.txt`,
`Item/ItemValue.txt` and the `Custom/Items` and `Custom/Pets` JSON. To move them
to the new format:

```bash
mu-data import-items /opt/mu/Data
mu-data check-items /opt/mu/Data
```

`check-items` compares both sources and lists the old files that can be
deleted. `MapFog.txt` and `CustomMonster.txt` stay in `Custom/Encoder`.

---

## Layout

```
mu97k-src/
├── CMakeLists.txt       client build (SDL3 + WebGPU, x64 and browser)
├── CMakePresets.json    Windows and Linux presets
├── vcpkg.json           Dawn (WebGPU), only for the x64 builds
├── cmake/               CMake modules, toolchains and the vcpkg triplet
├── tests/               unit tests run by CI
├── lib/stb/             decodes the .ozj/.ozt textures and saves screenshots
├── lib/miniaudio/       plays the music
├── lib/utf8proc/        Unicode normalization
├── lib/libunibreak/     line breaking (UAX #14)
└── src/
    ├── WinMain.cpp      entry point + message loop
    ├── Platform/        platform interfaces and their backends (SDL3/, Posix/, Win32/)
    ├── Render/Backend/  rendering backends (OpenGL 3.3 and WebGPU)
    ├── Text/            UTF-8 text: measuring, shaping, line breaking and emoji
    ├── globals.{h,cpp}  global state; identified DATs keep their IDA traceability
    ├── functions.h      shared declarations and the IDA origin of renamed symbols
    ├── structs.h        struct layouts verified against IDA
    ├── ghidra_compat.h  macros the decompiler takes for granted (qmemcpy, LODWORD, ...)
    │
    ├── Combat/  Config/  Core/    Entity/  Game/     GameGuard/ Input/ Item/
    ├── Local/   Math/    Model/   Monster/ Net/       Party/     Path/  Physics/
    └── Render/  Scene/   Sound/   Terrain/ Text/      Trade/     UI/    Util/
```

Modules are grouped by responsibility. The address in the binary is still an
important clue to verify a function or resolve a symbol, but it does not decide
where the ported code lives.

---

## Roadmap

Each `XX.XX.00` version matches a Webzen version: `0.97.00` is 0.97k, `0.99.00`
will be 0.99, and so on with each Season. The tags in between are the path to
the next version.

### The 0.97 line

Tag `0.97.00` closes the faithful reconstruction: the client behaves like the
original binary. On top of that base, the 0.97 line is worked in engineering
phases; each closed phase is a version.

```mermaid
flowchart TD
    F0["0.97.00 · Faithful reconstruction (base)"] --> F1
    F1["0.97.10 · Phase 1: engineering base<br/>CMake, CI, code and comment cleanup, protocol mirror"] --> F2
    F2["0.97.20 · Phase 2: native integration of Main.dll + modularization<br/>customs built into the base logic; Webzen switches and defines → tables and enums"] --> F3
    F3["0.97.30 · Phase 3: platform abstraction + Linux"] --> F4
    F4["0.97.40 · Phase 4: real timing + modern renderer + Unicode<br/>simulation decoupled from rendering, high fps without speeding up the game, OpenGL 3.3, WebGPU, x64 and UTF-8 text"] --> F5
    F5["0.97.50 · Phase 5: content shared by client + server, server authority and security<br/>0.97.5x: launcher, updater and other improvements"] --> F6
    F6["0.97.60 → 0.97.8x · new content and features"] --> F9
    F9["0.97.9x · 97+99: 0.99 items and maps on top of 0.97"] --> V99
    V99["0.99.00 · full 0.99 version, with the Dark Lord"]
```

Each phase's number is the version planned when it closes; the scope of each one
may be adjusted along the way.

### After 0.97

Engineering phases belong to the 0.97 line. From `0.99.00` on, the tags in
between add what each Webzen version brings, following its patches, until the
next one is complete: Season 1, then Season 2 (which arrives with the Summoner),
and so on.

### Versioning

Versions are `XX.XX.YZ`, always two digits at the end.

| Tag | What it is |
|---|---|
| `0.97.00` | faithful-reconstruction base (equivalent to 0.97k) |
| `0.97.01`, `0.97.02`… | fixes on top of the base |
| `0.97.10` | Phase 1 closes |
| `0.97.11`, `0.97.12`… | fixes and improvements on top of Phase 1 |
| `0.97.20` … `0.97.50` | the following phases close, and so on |
| `0.97.9x` | 97+99: 0.99 content on top of 0.97 |
| `0.99.00` | full 0.99 version |

In the 0.97 line, **Y** is the phase and **Z** the fix or improvement. In the
following lines, the tags in between mark the progress toward the next Webzen
version.

The client and the [server](../README.en.md) use
the same numbering, but the server only gets a new tag when it changes. Each
client Release states which server tag it works with (for example, client
`0.97.32` works with server `0.97.30`).

### Compiled version (`MU_VERSION`)

The tag says where the project is; `MU_VERSION` says which Webzen version the
code reproduces. It is defined in `src/app/config/MuVersion.h`, the same file in
the client and the server (`server/Source/MuServer/Common/`).

```cpp
#if MU_VERSION >= MU_VERSION_099
    // what 0.99 adds (Dark Lord)
#endif
```

- Always compare with `>=`, so each version inherits everything before it.
- The scale leaves room for intermediate versions (`9700` is 0.97, `9800`,
  `9900` is 0.99, `10100` is Season 1...).
- The whole `0.97.xx` line builds with `MU_VERSION_097`, the only one
  implemented for now.

Interface code that changes between versions lives in its own folders:
`src/scenes/v097/` holds the 0.97 intro, loading screen, login, server select and
character select. What an admin can pick without rebuilding (interface, content)
is not gated by `MU_VERSION`: it goes as a profile in the data.

### Branches

```mermaid
gitGraph
    commit id: "base" tag: "0.97.00"
    branch fase/1
    checkout fase/1
    commit id: "PR topic A"
    commit id: "PR topic B"
    checkout main
    branch hotfix
    checkout hotfix
    commit id: "fix"
    checkout main
    merge hotfix tag: "0.97.01"
    checkout fase/1
    merge main id: "brings the fix"
    checkout main
    merge fase/1 tag: "0.97.10"
    branch fase/2
    checkout fase/2
    commit id: "PR topic C"
```

- `main` only receives phase closings and fixes; each merge gets its tag and its
  Release.
- Each phase is worked on in `fase/N`. Topic branches (`fix/…`, `feat/…`,
  `chore/…`) branch off `fase/N` and come back through a PR.
- A fix on a published version branches off the affected tag, is merged into
  `main` with its new tag and also into the phase in progress.
- `line/0.97` keeps the 0.97 line once `main` moves on to 0.99: 0.97 fixes
  branch off it and go back to it, with their own tag.

---

## License

MIT — see [LICENSE](LICENSE).

The license covers **the code**: everything under `src/`.

It does **not** cover the assets in `bin/Client/Data/`, which are copyright of
WebZen Inc.

Third-party libraries keep their own licenses: stb and miniaudio (public domain /
MIT-0), utf8proc (MIT), libunibreak (zlib), SDL3 (zlib), FreeType (FreeType
License), HarfBuzz (MIT), SheenBidi (Apache 2.0) and Dawn (BSD 3-Clause). The
fonts in `bin/Client/System/Font/` carry theirs next to them (SIL OFL 1.1 or
Apache 2.0). The Linux package includes the licenses in `licenses/`.

The launcher designs (`src/launcher/themes/`) are by **kayito** (NicoMuratona),
taken from his
[kayito-MuLauncher](https://github.com/nicomuratona/kayito-MuLauncher), which in
turn follows the original Webzen launchers. His repository has no license: they
are used with his permission and are **not** covered by the MIT license. The
launcher also credits him in Options > About.

---

## Appendix: the reconstruction

This part is for anyone who wants to verify a port against the binary or follow
the history of the reverse engineering. You do not need it to build or play.

### The original binary

The original `main.exe` is not in the repo: you only need it to decompile it and
compare a port against it. It comes with any 0.97k client distribution. Check the
MD5 (`eb95ac0785e40a7ad60c9ddb5d8bef34`) before comparing addresses: there are
many patched variants around and they don't match.

### The main rule: faithful to the binary

The order of authority to settle any doubt:

1. **IDA / the original binary.** It is the truth. If the decompile says
   something odd, the decompile is probably right and our intuition is not.
2. **The MuEmu server**, for anything related to the packet format.
3. **The injection DLL**, as a second behavior reference.
4. **The Mu Online 5.2 source**, only as semantic and naming support when the
   current context allows it. No implementation is copied and no 5.2 behavior is
   brought in: the UI, definitions and features may differ from 0.97k.

What is not in any of those sources is not made up. If a deviation is needed
(because a path of the original is unreachable, or depends on something not yet
ported), it is implemented **and documented in a comment right there**,
explaining what the original does and why we depart from it.

The only thing skipped on purpose is the anti-tamper noise: the interleaved
hash-table operations, the unreachable blocks and the XOR scrambling of the
protected build. They are not game logic.

### Names and comments in the code

**The code and comments are in Spanish.** Symbols that could be identified are
named by responsibility; their canonical definition keeps a
`// IDA: <name> (<address>)` comment to preserve traceability to the binary.

The `FUN_*` and `DAT_*` still present in the code are not, by themselves,
renaming debt. Some describe infrastructure, CRT, GameGuard, binary layouts,
pools or compatibility; others need research before they can get a safe semantic
name. Nor are the aliases and ABI bridges left in `functions.h`/`globals.h`
debt: they keep the original contract of the ports that use them.

Comments describe **the current code**: the IDA reference, the layout of a
struct or packet, the deviations from the binary that are in effect, and the
warnings that keep something from breaking. The story of how a fix was reached
(dates, probes, discarded attempts, what the old port did) goes in the commit
message. The development comments that were in the code and the IDA decompiles
that were never activated (formerly in `src/stubs_IDA_ports.cpp`) are archived in
`docs/` of tag `0.97.21`; the full original text is still in tag `0.97.00`.

### Known pitfalls

These cost whole debugging sessions. All of them came back more than once.

**1. Duplicate symbols.** The same name defined twice: an old stub and the real
port. C++ may accept it as an overload if the signatures differ, and then each
caller resolves to a different copy. Typical symptom: a value gets corrupted and
no writer explains it. Before auditing any function, make sure you are reading
**the copy that gets compiled** — not one inside `#if 0`. Corollary: a diagnostic
probe placed in dead code yields zero results, and that silence looks like
evidence that there is no bug.

**2. Locals that Ghidra split.** The decompile emits as separate variables what
was a contiguous block in the original frame, and the code walks them as if they
were (`&local_XX` of a scalar passed as a `vec3`). The compiler does not
guarantee that layout. Symptom: the first component comes out right and the rest
is garbage (values around 1e9). It is fixed by rebuilding the frame as one
contiguous array and mapping the names by offset.

**3. Integer fields read as float.** Ghidra types the slot as `float*` and then
*every* access comes out as float, including the fields that are integers or
pointers. `(float)(uintptr_t)ptr` converts numerically what had to be
reinterpreted bit by bit. Symptom: not a crash, but functionality that simply
does not happen — comparisons that are never true, null pointers, stuck
counters. Hint: values around 1e9 that, read as bits, give small and reasonable
floats. Correct and broken accesses often coexist in the same file; that mix is
the sign.

**4. Struct padding in packets.** The server sends C structs with their
alignment padding. Reading fields at a "logical" offset instead of the real one
returns convincing garbage. It already bit the stats, the guild list and the
damage numbers.

**5. Offset labels lie.** Several fields of the entity struct were mislabeled
for months (`+0x1BC` is not movement flags: it is the character class; `+0x34E`
is not "dead": it is SafeZone). Before trusting an offset's name, look for who
**writes** it in the binary.

**6. Similar function names with opposite effects.** The recurring case is the
OpenGL state family: `EnableAlphaTest` (0x511680), `EnableAlphaBlend`
(0x511710, additive) and `DisableTexture` (0x511590, which turns texturing off).
Mixing them up paints white squares over half the frame, because GL state sticks
and contaminates everything drawn afterwards.

**7. Made-up bounds and clears.** Guards the binary doesn't have that, instead of
trimming, **discard the whole input**. It showed up on both sides: in the network
handlers (`count > 30` threw away the 41 monsters of a viewport; the symptom
read as a spawn bug, with a cascade of `key not found` in the log) and in the
input tick (an `else` that, when the debounce blocked, did
`MouseLButtonPush = 0; MouseLButton = 0;`, i.e. it lost the click: you had to
click several times to walk). Rule: any `= 0` or `clear` the port adds on the
*"not yet"* path is suspicious — the binary almost always leaves the state
pending for the next tick.

### Protocol deviations

They are documented in the code, but worth knowing if you point it at another
server:

- **`C3:1E` (duration skill) is sent with 11 bytes, not 9.** The vanilla 0.97k
  does not include `index[]`, but MuEmu's `CGDurationSkillAttackRecv` always
  reads it (`SkillManager.cpp:2047`): with 9 bytes the server takes those two
  bytes from outside the packet and the skill hits another entity. The injection
  DLL does the same (`CPatchs::SendRequestMagicContinue`).
- **Triple Shot sends the `angle` byte.** The server builds the cone from
  `angle`, not from `dir` (`SkillManager.cpp:1185`).
- **UTF-8 text (0.97.40).** 40-byte character names, 32-byte guild names and
  200-byte chat, instead of the 0.97k's 10 bytes in Windows-1252. Packets that
  go over 255 bytes with those lengths (character list, party, Devil Square
  ranking) travel with a C2 header. A server without these changes is not
  compatible.
- **F3/12 when entering the world.** Without that ACK the server leaves `RegenOk`
  at 1 and rejects every later `/move`, besides not sending the map's entities.
