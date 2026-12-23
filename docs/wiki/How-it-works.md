The mod has two programs. Drawing the map happens outside the game, so a problem there does not take the game down with it.

| Folder | What it is |
|---|---|
| `plugin/` | The SKSE plugin, a DLL inside the game |
| `app/` | The map window, a normal Windows program (Win32 and Direct2D) |
| `shared/` | The data both of them use |
| `tests/` | A stand-in for the game, and automatic tests |

## In the game
- `PlayerTracker` replaces one entry in the virtual function table of `PlayerCharacter`, so it runs after every `Update`. It reads the position, direction and worldspace. Cities such as Whiterun are worldspaces of their own that use the map of a parent, so it climbs up to the one that owns the map.
- `MarkerTracker` looks for map markers when the worldspace changes, and checks them once per second. Quest targets come from the list that the game keeps for its compass.
- `MapKeys` listens to the keyboard, and counts how long each map key has been held.

## Between the two
`SharedState.h` describes a block of shared memory. It is a *seqlock*: the writer makes a counter odd while it writes, and the reader tries again if the counter was odd or has changed. The game never waits.

## In the map window
`TerrainMap` looks for `textures\terrain\<world>\<world>.<level>.<x>.<y>.dds`, first in the game's `.bsa` archives, then in those of mods, then as loose files. Later finds win. It then:

1. leaves out empty tiles around the land;
2. paints the detailed tiles, and fills gaps with coarser ones;
3. reads the matching `.btr` mesh, and colors every pixel where a water surface lies above the land;
4. limits the picture to 8192 pixels per side, which is about 250 MB of video memory.

Between mods, the real order is the load order, which the app does not know. It uses alphabetical order. If two mods change the same distant terrain inside archives, the map may show the other one.

## Coordinates
x grows to the east and y to the north. One cell is 4096 units. A heading of 0 is north, and 90 is east.
