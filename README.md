# GTA6RPC

Discord Rich Presence for Grand Theft Auto VI story mode, as a ViceHook `.asi` plugin.

```
Playing Grand Theft Auto VI
Jason · Chapter 2
Lab Fees · 14:32 · 47/148 missions
```

Hovering the large image adds the layer: `larp 0.5.5 · 1.0.2.1`. Discord shows the elapsed time under it, counted
from the moment the game process started.

| Shown | Where it comes from |
|---|---|
| who you are playing | the player ped's 64-bit model key against the two story leads, and the ped's sex for Jason or Lucia |
| chapter | highest chapter with a finished mission, from the story flow |
| the mission you are on | the active flow nodes matched against the 182 named missions of build 1.0.2.1 |
| in-game clock | `GET_CLOCK_HOURS`, `GET_CLOCK_MINUTES` |
| finished missions | the flow's finished nodes, counted over the 148 distinct mission names in it |
| driving or on foot | `IS_PED_IN_ANY_VEHICLE` |
| layer, its version, game build | ViceHook's `getLayerName`, the layer exe's file version, `getGameVersion` |
| elapsed time | the game process's creation time |

## Requirements

- GTA VI story mode on the Xbox Series build **1.0.2.1** (`game_scarlett_master.exe`) under VIctory, darner, larp,
  VODKA or a fork of them.
- **ViceHook 0.7.0 or newer** for the layer name, 0.6.0 for the mission and progress lines. Older builds load the
  plugin too: it looks the newer exports up with `GetProcAddress` and simply leaves those lines out.
- Discord's desktop client, running on the same PC.

## Install

1. Install [ViceHook](https://github.com/0x000NULL/vicehook/releases) and run the game once under your layer.
2. Copy `GTA6RPC.asi` into the layer's mods folder, the one holding `ViceHook.dll`:

   | Layer | Mods folder |
   |---|---|
   | VIctory and its forks | `%LOCALAPPDATA%\victory\mods` |
   | darner | `%DARNER_HOME%\mods`, else `%LOCALAPPDATA%\darner\mods` |
   | larp, VODKA | the `mods` folder beside `larp.exe` / `vodka.exe`, or the one ViceHook's `install.bat` found |

3. Start the game, or press **Insert** in game to reload every plugin. The plugin writes `GTA6RPC.ini` there on its
   first run and says so in a corner notice: `GTA6RPC: set clientId in GTA6RPC.ini (larp · 1.0.2.1)`.
4. Fill in `clientId` (below) and press Insert again, or restart the game.

## Discord application

Rich Presence is per Discord application, and only you can make one, so the plugin ships without an id:

1. Open <https://discord.com/developers/applications> and make an application. Its name is what Discord shows as the
   game title, so call it `Grand Theft Auto VI`.
2. Copy **Application ID** into `clientId=` in `GTA6RPC.ini`. An id Discord does not know is answered with
   `4000 Invalid Client ID`, which the plugin writes to `ViceHook.log` and then retries.
3. Optional: under **Rich Presence → Art Assets**, upload an image with the key `gta6` (the large one). Set
   `largeImage=` to another key, or to empty for no image. With an image set, hover it to see the layer line; without
   one Discord ignores the text beside it, and the layer only appears in the corner notice and in `ViceHook.log`.

## GTA6RPC.ini

Written beside `ViceHook.dll` on the first run, and read again at the next game start (Insert reloads the plugin, so
it picks up edits without a restart).

```ini
[discord]
clientId=                  ; your Discord application id; empty = presence off
largeImage=gta6            ; asset key uploaded to that application; empty = no image
smallImage=                ; second, smaller asset key
refreshSeconds=15          ; shortest gap between two presence updates; 5 is the floor
showClock=1                ; the in-game clock in the second line
showProgress=1             ; finished missions in the second line
showVehicle=1              ; "Driving" instead of "Free roam"
noticeAtStart=1            ; the corner notice with the layer and game build
```

`;` notes are for reading only: in the file, a comment is a whole line starting with `;`, so leave them out.

## What it does not show

- **Where you are on the map.** The 6,829 native ids of build 1.0.2.1 have no zone, district or area-name getter,
  and `GET_STREET_NAME_AT_COORD` returns hashes with no name lookup native beside them. Naming a district would mean
  reading the game's text tables and its zone geometry, which this plugin does not do; the mission and chapter lines
  are the location it shows.
- **Bank balance.** `GET_PED_MONEY` is the carried cash, which the game caps at $20,000, so it says little about
  progress.
- **Total playtime across saves.** The game exposes no playtime stat to scripts; the elapsed time Discord shows is
  this session.

## How it works

- `scriptRegister` gives the plugin a fiber on the game's script update thread. It ticks four times a second: reads
  the player ped, its model, whether it is male, whether it is in a vehicle, and the clock, builds the activity text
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
```

It checks the handshake, the payload (lead, chapter, mission, clock, finished missions, layer line), the PONG answer,
that a clock change inside the refresh window is held back and then sent, that the presence comes back after Discord
hangs up, that a missing `GTA6RPC.ini` is written from the template, and that nothing is sent while `clientId` is
empty. What it cannot check is the game itself: the natives, the flow and the layer are stand-ins.

## Credits

ViceHook and its SDK by 0x000NULL (MIT). Native names from the GTA VI NativeDB (CC BY 4.0). Mission node ids and
titles from ViceHook's story list, which comes from the GTA VI save editor. See `NOTICE.md`.
