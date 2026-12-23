<p align="center">
  <img src="./assets/readme/hero.svg" width="100%" alt="Second Screen Map: play Skyrim on one monitor and see where you are on the other">
</p>

Skyrim's map covers the game when you open it. **Second Screen Map** puts a map
on your second monitor instead, with an arrow that follows you as you walk.

> [!NOTE]
> Version 1.0 has been tested on the GOG edition (1.6.1179). It is not on Nexus Mods yet.

<p align="center">
  <img src="./assets/screenshots/riverwood.jpg" width="100%" alt="Left: the live map, with an arrow by the river near Riverwood. Right: the game, with the player standing at that river.">
</p>

## What it shows

- Your position and direction, live
- Places you have discovered (filled symbols) and places you have only heard of (hollow symbols)
- Targets of the quests you are following; faraway ones sit at the edge of the screen, in their direction
- The marker you placed on the game's own map
- Lakes, rivers and the sea

Indoors, the arrow stays at the place where you went in.

The mod finds the second monitor by itself. With only one monitor it stays off.

## Controls

These work while you play, without leaving the game.

| Key | Action |
|---|---|
| `Page Up` / `Page Down` | Zoom in / out |
| Arrow keys | Move the map |
| `Home` | Back to the player |

If you switch to the map window with `Alt`+`Tab`, you can also use the mouse:
wheel to zoom, drag to move, double-click to return to the player. `Esc` closes
the map. Keys can be [changed](https://github.com/aldirafa/skyrim-second-screen-map/wiki/Controls-and-settings).

## Requirements

- Skyrim Special Edition or Anniversary Edition. Developed on **1.6.1179 (GOG)**; other versions are untested. Skyrim VR is not supported.
- [SKSE64](https://skse.silverlock.org/) for your game version
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
- Windows 10 or 11 and two monitors
- About 250 MB of video memory

To install, put the `SKSE` folder into Skyrim's `Data` folder, or install the zip
with a mod manager. [Step-by-step guide](https://github.com/aldirafa/skyrim-second-screen-map/wiki/Installation)

## How it works

```mermaid
flowchart LR
  G["Skyrim + SKSE plugin"] -- "position, markers, keys<br>(shared memory)" --> A["Map app<br>on monitor 2"]
  D["Your game's own<br>distant-terrain files"] --> A
```

- The **plugin** reads your position every frame and the markers once per second.
- The **map app** is a separate program. It puts the map together from the terrain textures and meshes in your `Data` folder, so it also covers worlds added by mods that include them. No game files are shipped with the mod.
- Neither part connects to the internet or changes your saves.

[More details](https://github.com/aldirafa/skyrim-second-screen-map/wiki/How-it-works)

## Build it yourself

You need Git and Visual Studio 2026 with the *Desktop development with C++*
workload, including CMake and vcpkg. In the **x64 Native Tools Command Prompt**:

```bat
git clone --recurse-submodules https://github.com/aldirafa/skyrim-second-screen-map.git
cd skyrim-second-screen-map
cmake --preset release
cmake --build --preset install
```

The mod is then in `dist`. See [Building](https://github.com/aldirafa/skyrim-second-screen-map/wiki/Building)
for tests and command-line options.

## Made with AI

Most of the code and documentation, and the drawing at the top, were made with
Claude Code, an AI coding tool. oichidan came up with the mod, decides what it
does and tests it in the game.

## License

[GPL-3.0-or-later](LICENSE), with the modding exceptions of CommonLibSSE-NG.
Libraries and their licenses are listed in [NOTICE.md](NOTICE.md).

This is an unofficial fan project that is not connected to Bethesda.
