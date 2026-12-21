# GTA6RPC

Discord Rich Presence for Grand Theft Auto VI story mode, as a ViceHook `.asi` plugin.

```
Playing Grand Theft Auto VI
Jason · VODKA 0.8.1
Jason's House · Chapter 1 · $6,234 · 3/148 missions
[ VODKA 0.8.1 ]                      <- one button, linking to the layer's page
```

On a mission, the second line names it instead of the place:

```
Tourist Trap · Chapter 1 · $6,234 · 3/148 missions
```

Discord shows the elapsed time under the card, counted from the moment the game process started. One image asset is
all the card needs: the layer is a button, not a picture, so nothing has to be uploaded per fork.

| Shown | Where it comes from |
|---|---|
| who you are playing | the player ped's 64-bit model key against the two story leads, and the ped's sex for Jason or Lucia |
| where you are | `GET_ENTITY_COORDS` against gtadb.org's landmark list: the landmark you are standing at within 60 m ("Jason's House"), else its neighbourhood ("Washington Beach, Vice Beach"), else the town or county |
| the mission you are on | a mission whose own script is a running script thread and whose flow node is active |
| layer and its version, the button | ViceHook's `getLayerName`, the layer exe's file version, the table below |
| finished missions | the flow's finished nodes, counted over the 148 distinct mission names in it |
| game build | `getGameVersion` (notice, log and About only) |
| elapsed time | the game process's creation time (Discord draws the timer) |

## Requirements

- GTA VI story mode on the Xbox Series build **1.0.2.1** (`game_scarlett_master.exe`) under VIctory, darner, larp,
  VODKA or a fork of them.
- A plugin host with the ViceHook ABI: **ViceHook 0.6.0 or newer** (0.9.0 is the current release), or **VISE**. VISE is
  a host of its own, separate from ViceHook and from any layer: it runs over whatever layer you use (VODKA, larp,
  darner, VIctory, a fork) and hosts ViceHook-ABI plugins through a compatibility layer of its own
  (`vise_compat_vicehook_*` in `vise_core.dll`). Everything the card needs is looked up with `GetProcAddress`, so a
  host that lacks an export loses only that line: VISE's compatibility layer has no `getLayerName`, and the layer is
  then read from the exe the game runs as (`vodka.exe`, `larp.exe`, …). `flowRun` (progress and the mission line) is in
  ViceHook 0.6.0 and later.
- Discord's desktop client, running on the same PC.

## Install

The plugin needs a **plugin host**, not a particular layer. Two exist, and either one works over any layer that
supports mods (VIctory, larp, darner, VODKA, foxhound, a fork of them):

**With ViceHook**

1. Install [ViceHook](https://github.com/0x000NULL/vicehook/releases) into your layer and run the game once.
2. Copy `GTA6RPC.asi` into the layer's mods folder, the one holding `ViceHook.dll`:

   | Layer | Mods folder |
   |---|---|
   | VIctory and its forks | `%LOCALAPPDATA%\victory\mods` |
   | darner | `%DARNER_HOME%\mods`, else `%LOCALAPPDATA%\darner\mods` |
   | larp | the `mods` folder beside `larp.exe`, or `%LARP_MODS_DIR%` |
   | VODKA | `%LOCALAPPDATA%\VODKA\mods`, or the folder in `LARP_MODS_DIR` |

**With VISE**

VISE is a host of its own, independent of ViceHook and of any layer: its files (`vise_core.dll`, `xinput1_4.dll`,
`vise.ini`) sit in the layer's folder and it hosts that layer's plugins, whatever the layer is. Its plugins are the
`.asi` files in the `plugins` folder beside `vise_core.dll`, so copy `GTA6RPC.asi` there: with VISE in the VODKA
folder that is `%LOCALAPPDATA%\VODKA\plugins`. Setting `enable_plugin_watch = true` in `vise.ini` makes VISE reload a
plugin when its file changes, so a new `.asi` takes effect without restarting the game.

**Then**, with either host: start the game (or press **Insert** to reload plugins). `GTA6RPC.ini` is written beside the
`.asi` when the host keeps plugins in their own folder (VISE does); a ViceHook that copies plugins to `%TEMP%` puts it
beside `ViceHook.dll` instead. `ViceHook.log` says which folder was used: `GTA6RPC 1.2.0: settings in ...`.

## Discord application

Presence belongs to a Discord application, and the id of one has to be known. A build can carry it, so players have
nothing to set up:

- **A build shipped with an id** (`build.bat <app id>`, see *Ship it for other players*) needs nothing: start the game.
- **A build without one** asks for your own application:
  1. Open <https://discord.com/developers/applications> and make an application. Its name is what Discord shows as the
     game title, so call it `Grand Theft Auto VI`.
  2. Copy **Application ID** into `clientId=` in `GTA6RPC.ini`. An id Discord does not know is answered with
     `4000 Invalid Client ID`, which the plugin writes to `ViceHook.log` and then retries.
  3. Optional: under **Rich Presence → Art Assets**, upload an image with the key `gta6` (the large one). Set
     `largeImage=` to another key, or to empty for no image.

## Ship it for other players

A Discord application id is public: it travels in the handshake on every player's PC and only decides which app's
name and art the card wears. So the build carries yours and players need nothing at all.

**Once, on your side**

1. <https://discord.com/developers/applications> → **New Application**. Its name is the title players see, so
   `Grand Theft Auto VI`; a name that claims to be the game itself may not survive review, `GTA VI (mod)` always does.
2. **Rich Presence → Art Assets** → upload one image with the key `gta6`. That is the only picture the card needs: the
   layer is a button, not an asset per fork.
3. Copy **Application ID** (17 to 20 digits) from **General Information**.

**Then, per release**

```
release.bat 123456789012345678
```

which builds with `-DGTA6RPC_APP_ID=<id>`, refuses an id that is not digits, refuses a build whose binary does not
contain it, and writes `dist\GTA6RPC-1.0.0.zip` holding `GTA6RPC.asi`, `README.md`, `NOTICE.md` and `LICENSE`. Bump
`GTA6RPC_VERSION` in `src/version.h` for the next one.

**What a player does**

1. Unzip, copy `GTA6RPC.asi` into the mods folder that holds `ViceHook.dll` (needs ViceHook 0.9.0, which they already
   have to run the game at all).
2. Start the game.

No Discord app, no `GTA6RPC.ini`, no key press: the plugin writes the ini itself and uses the id in the build. A
player who wants their own card title can still put their own id in `clientId=`, that wins.

**What breaks it**

Deleting or renaming the application stops the card for every player at once, and Discord answers a dead id with
`4000 Invalid Client ID`, which the plugin logs once and retries. Keep the app on an account you keep, and keep the
ini override working as the escape hatch.

## The layer button

The card carries one button naming what you are running under, and it links to that project. The names are the ones
people use: `vodka`, `vodka-rdna`, `minixs`, `larp-amd`, `victory-rx580`, `thanos-larp`, `kestrel`, `smoothlarp`, and so
on, 45 builds plus the five layer families (`larp`, `VODKA`, `darner`, `foxhound`, `VIctory`).

It comes from the Lab build list at <https://portwatch-vi.xyz/api/lab/builds>, and a build is only here if it is still
being tested (`testing` or `held`), has a GitHub repository, and that repository answers today. A build with no
repository (`gimmzy`), with only a nominated or retired entry, whose repository is gone (`larp-xmem` returns 404), or
whose name is too short to tell apart gets **no button**: the card then shows no button at all.

Matching uses what the plugin can see: the path of the exe it runs in (the folder is usually named after the build) and
ViceHook's layer line, which names the layer's exe. The longest name wins, which is what separates them:

- `vodka-rdna` before `vodka`, and `vodka` before the `larp-image-*.dll` VODKA maps;
- `minixs`, `larp-amd`, `larp-amd-rdna1`, `thanos-larp` and `kestrel-next` before `larp` and `victory`;
- a build called `larp` (Smoothlarp) is matched by `smoothlarp`, since plain `larp` means the upstream layer.

| Button | Links to |
|---|---|
| `larp-amd-rx6000-21x9-custom` | https://github.com/Jarvis-69/larp-amd-rx6000-21x9-custom |
| `hoopee-basado-en-victory` | https://github.com/josebas33223/hoopee-basado-en-victory |
| `GTA-VI-PORT-LATOR` | https://github.com/liam281648-web/GTA-VI-PORT-LATOR |
| `VIctory-SandBar` | https://github.com/SandBar-developer/VIctory-SandBar |
| `victory-sauque1` | https://github.com/xavisauque1/victory-sauque1 |
| `LimberDev-main` | https://github.com/rxmanocontact-del/LimberDev-main |
| `ProjectMattia` | https://github.com/wehatemattia/ProjectMattia |
| `DarlingLucia` | https://github.com/Praisser/DarlingLucia |
| `Project-Kovak` | https://github.com/wagnur/Project-Kovak |
| `larp-amd-rdna1` | https://github.com/my-git-mirrors/larp-amd-rdna1 |
| `port-gellhorn` | https://github.com/luannzin/port-gellhorn |
| `victory-bogdy` | https://github.com/ByBogdy/victory-bogdy |
| `victory-rx580` | https://github.com/bymsec/victory-rx580 |
| `DelusionFix` | https://github.com/DelusionalWizard/DelusionFix |
| `VIctory-xmem` | https://github.com/lobomfz/VIctory-xmem |
| `kestrel-next` | https://github.com/niansi12580/kestrel-next |
| `Smoothlarp` | https://github.com/a76374915-coder/smoothlarp |
| `clancy-larp` | https://github.com/ka1qux/clancy-larp |
| `kilo-nvidia` | https://github.com/Kiloutre/kilo-nvidia |
| `thanos-larp` | https://github.com/LovelyCrybaby/thanos-larp |
| `hyperport` | https://github.com/mr-zetra/hyperport |
| `miamiVice` | https://github.com/arshiatxd/miamiVice |
| `vigilante` | https://github.com/vi-gilante/vigilante |
| `vodka-rdna` | https://github.com/VGLALALA/vodka-rdna |
| `JustCity` | https://github.com/JustNowaa/JustCity |
| `K0rruptt` | https://github.com/Korruptt-cd/K0rruptt |
| `LarpCity` | https://github.com/larpcity/larp |
| `Palmline` | https://github.com/DismalWraps/Palmline |
| `Port.live` | https://github.com/t11248729-crypto/Port.live |
| `ReVive` | https://github.com/VictoryX-dev/Revive |
| `VIvid-8GB` | https://github.com/Awakelol/VIvid-8GB |
| `fatality` | https://github.com/MiguelSilva34/fatality |
| `foxhound` | https://github.com/readmet3xt-lab/foxhound |
| `sixmoon2` | https://github.com/srmooon/sixmoon2 |
| `Flint-VI` | https://github.com/VexFlint/Flint-VI |
| `Kestrel` | https://github.com/AGVibecoder/Kestrel |
| `VIctory` | no page left to link |
| `bandaid` | https://github.com/dasidk/bandaid |
| `larp-amd` | https://github.com/iceboerg00/larp-amd |
| `Darner` | https://git.gtahub.st/TrustNo1/Darner |
| `MiniXS` | https://github.com/Androtim/MiniXS |
| `ravana` | https://github.com/iamsandakelum/ravana |
| `yotikz` | https://github.com/Kosko4578/yotikz |
| `Boxon` | https://github.com/CaullenOmdahl/Boxon |
| `VI-AIO` | https://github.com/elaaabozak/VI-AIO |
| `VODKA` | https://github.com/skuza-oss/vodka |
| `ctavi` | https://github.com/hacktymusprime/ctavi |
| `larp` | https://github.com/larpcity/larp |
| `nocx` | https://github.com/wtalal7025/nocx |
| `vcrr` | https://github.com/sh4rron/vcrr |

The version after the name comes from the file version of the exe the layer line names. `vodka.exe` carries none, so
VODKA's own `vodka-launcher.exe` in the same folder is used, which reports `0.7.0`.

`src/layers.inc` is generated; `python tools/gen_layers.py` reads the live build list, checks each repository and
rewrites it (`--no-check` skips the fetch, `--file tools/portwatch-builds.json` uses the saved copy in `tools/`).

**If you cannot see the button on your own card**, that is Discord, not the plugin: the desktop client hides custom
buttons on your own profile (you cannot click your own link), and its compact profile layout hides them too. Others
see the button, and the mobile client shows it. The plugin logs what Discord actually took, so `ViceHook.log` reads
`GTA6RPC: Discord has the button: https://github.com/skuza-oss/vodka` once the activity is in. Discord echoes the
activity back with the URL it resolved, and the plugin writes that line from the echo.

## The place line

`src/places.inc` is generated too: `python tools/gen_places.py` downloads gtadb.org's GTA VI landmark list
(`map/data/6/landmarks.json`, CC BY 4.0), keeps the 5,724 landmarks that carry a position, and writes each one's own
name, its neighbourhood and its wider area. At run time the plugin takes the player's `GET_ENTITY_COORDS` position and
picks the nearest entry within 1.5 km: within 60 m of it the landmark's own name (`Jason's House`), otherwise its
neighbourhood (`Washington Beach, Vice Beach`), otherwise the town or county (`Port Gellhorn`). `--file
tools/gtadb-landmarks-6.json` uses the saved copy.

`src/missions.inc` is generated by `python tools/gen_missions.py` from ViceHook's `menu/storylist.h`
(`tools/vicehook-storylist.h`): each flow node with its title and its content id as a joaat hash. The hash is what a
running mission's script thread is matched against; 98 of the 182 nodes carry one.

## GTA6RPC.ini

Written beside the `.asi` on the first run, and read again at the next game start (Insert, or VISE's plugin watcher,
reloads it without a restart).

```ini
[discord]
clientId=                  ; your own Discord application id; empty = the one this build ships with
largeImage=gta6            ; asset key uploaded to that application; empty = no image
smallImage=                ; second, smaller asset key
refreshSeconds=15          ; shortest gap between two presence updates; 5 is the floor
showProgress=1             ; finished missions in the second line
noticeAtStart=1            ; the corner notice with the layer and game build
```

`;` notes are for reading only: in the file, a comment is a whole line starting with `;`, so leave them out.

## What it does not show

- **A mission that is only on offer.** `flow active` lists every node the story flow has open, including missions
  merely *on offer* that stay listed right through someone else's mission. So the card names a mission only while
  ViceHook's `getFlowState` says the runner is held (`ticking` FALSE), and takes the node that was active before the
  run and has left the active set: the game takes a mission's own node out of the flow while it runs, offers stay in.
  If none left (a mission that starts by itself within one poll), it falls back to the story's next unfinished
  Story-kind mission. Each pick is written to `ViceHook.log`:
  `GTA6RPC: mission Girls' Trip (node 0x33EE17F7, Story, left the offers)`.
- **Time played, session or total.** Discord counts the session itself, from the card's start timestamp, and the game
  keeps no playtime a script can read: the save's `Stats_2` block holds 23,760 stats and none of them is a playtime
  counter (its `totaltime` metric does not move between autosaves), and no screen in the game shows one either. The
  plugin therefore tracks no time at all.
- **The in-game clock.** Removed: it read as a session time rather than the game's clock. Discord shows the session's
  own elapsed time from the card's start timestamp.
- **A place name from the game itself.** The 6,829 native ids of build 1.0.2.1 have no zone, district or area-name
  getter, and `GET_STREET_NAME_AT_COORD` returns hashes with no name lookup native beside them. The place comes from
  community-placed landmarks instead: it is the nearest one within 1.5 km, so into the wilderness it names the town or
  county rather than a neighbourhood, and a spot far from every landmark shows no place at all.
- **Bank balance.** `GET_PED_MONEY` is the carried cash, which the game caps at $20,000, so it says little about
  progress.


## How it works

- `scriptRegister` gives the plugin a fiber on the game's script update thread. It ticks four times a second: reads
  the player ped, its model, whether it is male and its position, builds the activity text
  and hands it to the RPC thread. Natives are only ever called from that fiber.
- The story flow is read through ViceHook's `flow` command (`flowRun`, the console's own `flow`), 10 s apart for the
  active node and 60 s apart for the finished list: each call scans the game's script heaps, so it is not run every
  frame, and a read that comes back empty backs the finished list off to 8 minutes until one works (the flow is not
  there yet at the main menu). A build other than 1.0.2.1 answers `flow only knows build 1.0.2.1`; the plugin then
  stops asking and drops the chapter and progress parts.
- The RPC thread speaks Discord's IPC protocol itself: `\\.\pipe\discord-ipc-0` to `-9`, the op-0 handshake, then
  `SET_ACTIVITY` op-1 frames, answering `PING` with `PONG`. It reconnects when Discord restarts, sends nothing faster
  than `refreshSeconds` (Discord takes 5 updates per 20 s), and refreshes an unchanged presence once a minute. All of
  it happens off the game thread, so a closed Discord never stalls the game.

## Build

Visual Studio 2022 with the C++ workload. The SDK headers and `ViceHook.lib` are in `SDK/`, from a ViceHook release.

```
build.bat
```

writes `build\GTA6RPC.asi`. It builds with `/W4 /WX`, the static C runtime, and links only `ViceHook.lib` and
`version.lib`, so nothing has to be installed alongside it.

## Test

`tests/smoke` runs the plugin without the game: a stand-in `ViceHook.dll` answers the natives with a known game
state, and a stand-in Discord client checks the frames that arrive. Its `build.bat` compiles the plugin again from
`src/` with `-DGTA6RPC_TEST_PIPES`, which moves it to `\\.\pipe\gta6rpc-test-0`, so a real Discord client running
on the same PC cannot answer instead.

```
tests\smoke\build.bat
cd tests\smoke
smoketest.exe normal
smoketest.exe noflow
smoketest.exe noini
smoketest.exe reconnect
smoketest.exe vodka
smoketest.exe fork
smoketest.exe shipped
smoketest.exe mission
```

It checks the handshake, the payload (lead, layer, place or mission, chapter, cash, finished missions, the layer button), the PONG
answer, that VODKA is named over the larp image it maps and takes its version from `vodka-launcher.exe`, that a Lab
build (MiniXS) is linked instead of the layer under it, that a build with an application id baked in uses it when the
ini has none, that a cash change inside the refresh window is held back and then sent, that the presence comes back after Discord
hangs up, that a missing `GTA6RPC.ini` is written from the template, and that nothing is sent while `clientId` is
empty. What it cannot check is the game itself: the natives, the flow and the layer are stand-ins.

## Credits

ViceHook and its SDK by 0x000NULL (MIT). Native names from the GTA VI NativeDB (CC BY 4.0). Mission node ids and
titles from ViceHook's story list, which comes from the GTA VI save editor. Place names from gtadb.org's landmark data
(CC BY 4.0) and the build list from portwatch-vi.xyz. See `NOTICE.md`.
