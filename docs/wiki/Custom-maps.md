The map is normally put together from the game's own distant-terrain files. You can use your own picture instead.

1. Put the picture (PNG or JPEG) into `Data/SKSE/Plugins/SecondScreenMap/maps`.
2. Add a section to `maps.ini`, named after the worldspace:

```ini
[Tamriel]
Image=MyMap.png
West=-57
East=62
South=-43
North=51
```

`West`, `East`, `South` and `North` are the edges of your picture in **cells**. One cell is 4096 game units. North and east are positive.

The name of each worldspace you enter is written to the [log](Troubleshooting#the-log), after `map:`. Solstheim, for example, is `DLC2SolstheimWorld`.

## Get the right edges
At the bottom of the map you can see your position (`x`, `y`). Divide by 4096 to get cells.

1. Stand at two places that you can recognize on your picture, far apart, and note both positions.
2. Work out how many pixels one cell is on the picture.
3. From there, work out which cell each edge of the picture is at.

## Export the built-in map
This saves the whole map of a worldspace as a picture, and a report as a `.txt` file next to it. Run it in the folder of `SecondScreenMapApp.exe`:

```bat
SecondScreenMapApp.exe --export-map Tamriel "%USERPROFILE%\Desktop\tamriel.png"
```

The exported picture contains Bethesda's textures (and those of your mods), so do not publish it as your own work.
