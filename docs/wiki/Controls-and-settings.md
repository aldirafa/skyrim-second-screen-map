## While playing

| Key | Action |
|---|---|
| `Page Up` / `Page Down` | Zoom in / out |
| Arrow keys | Move the map |
| `Home` | Back to the player |

The keys do nothing while a menu, a conversation or the console is open. The game still receives them too, so if you use one for something else, choose another key here.

## In the map window
Switch to it with `Alt`+`Tab`, because Skyrim holds the mouse while you play. The keys above work here as well, plus:

- Mouse wheel: zoom
- Drag: move the map
- Double-click: back to the player
- `Esc`: close the map until the next time you start the game

## Symbols

| Symbol | Meaning |
|---|---|
| Yellow arrow | You. Gray while you are indoors. |
| Blue diamond | Target of a quest you are following |
| Pink diamond | The marker you placed on the game's map |
| Large circle | City |
| Small circle | Town or other place |
| Triangle | Cave, mine, grove or dragon lair |
| Pentagon | Fort or camp |
| Hexagon | Ruin |

Filled: you have been there. Hollow: you only know about it.

Names that would overlap are hidden. Zoom in to see them.

- Quest targets in another world are not shown, for example one on Solstheim while you are in Skyrim.
- Your own marker appears once you close the game's map, because the game pauses while that map is open.

## Settings
Edit `Data/SKSE/Plugins/SecondScreenMap/maps/maps.ini`.

- `CellsAcross` in `[View]`: how much of the map fits across the screen at the start. Smaller is closer. The default is 24. This one works right away.
- `[Keys]`: numbers are DirectInput scan codes, listed on the [Creation Kit wiki](https://ck.uesp.net/wiki/Input_Script). `0` turns a key off. Restart the game after a change.
