## You need
- Visual Studio 2026 (18.13 or later) with the *Desktop development with C++* workload, including CMake and vcpkg
- Git

Older compilers may work too, but then CommonLibSSE-NG is built from source, which takes much longer.

## Build
In the **x64 Native Tools Command Prompt for VS**:

```bat
git clone --recurse-submodules https://github.com/aldirafa/skyrim-second-screen-map.git
cd skyrim-second-screen-map
cmake --preset release
cmake --build --preset install
```

`dist` then has the same layout as Skyrim's `Data` folder. After an update, run `git pull --recurse-submodules` and the last command again.

## Try it without Skyrim
Started by hand, `SecondScreenMapApp.exe` plays a demo route on the second monitor.

| Option | Effect |
|---|---|
| `--window` | Use a normal window. Works with one monitor. |
| `--data "<folder>"` | Where Skyrim's `Data` folder is. Not needed if the app is installed there. |
| `--snapshot <file.png>` | Save one frame and quit |
| `--export-map <world> <file.png>` | Save the whole map, and a report as `.txt` |

## Tests
They are in `build/release/tests`:

- `TerrainMapTest <empty folder>` writes a small made-up `Data` folder and checks the map built from it.
- `ViewControlTest` checks zooming and moving.
- `FakeGame <app.exe> <scene> <seconds> [app options]` plays the part of Skyrim, using the plugin's own connection code.

[GitHub Actions](https://github.com/aldirafa/skyrim-second-screen-map/actions) runs all of them on every change. What they cannot check is the code that reads from the real game.
