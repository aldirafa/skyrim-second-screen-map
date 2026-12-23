## You need
- Skyrim Special Edition or Anniversary Edition. The mod is developed on 1.6.1179 (GOG); other versions are untested. Skyrim VR is not supported.
- [SKSE64](https://skse.silverlock.org/) for your game version
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
- Windows 10 or 11
- Two monitors, set to **Extend these displays** in the Windows display settings

## Install
**With a mod manager:** install the zip like any other mod.

**By hand:** copy the `SKSE` folder from the zip into Skyrim's `Data` folder. You should then have:

```
Data/SKSE/Plugins/SecondScreenMap.dll
Data/SKSE/Plugins/SecondScreenMap/SecondScreenMapApp.exe
Data/SKSE/Plugins/SecondScreenMap/maps/maps.ini
```

Start the game through SKSE, as with any SKSE mod. The map window opens on the monitor that is not your main display, and waits until you load a save.

## Update
Replace **all** the files. The `.dll` and the `.exe` must come from the same version. If you changed `maps.ini`, keep a copy.

## Remove
Delete the files above, or remove the mod in your mod manager. Nothing is stored in your saves, so you can do this at any time.
