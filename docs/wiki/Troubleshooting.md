## The log
Most answers are in `SecondScreenMap.log`:

- Steam: `Documents\My Games\Skyrim Special Edition\SKSE`
- GOG: `Documents\My Games\Skyrim Special Edition GOG\SKSE`

## No map window
| Log | What to do |
|---|---|
| There is no log | SKSE did not load the mod. Start the game through SKSE, and check the [installation](Installation). |
| `Only one monitor found` | Set Windows to **Extend these displays**, then restart the game. |
| `Could not start SecondScreenMapApp.exe` | The `.exe` is missing. An antivirus program may have removed it. |
| `Map app started.` | The window did open. Look for it with `Alt`+`Tab`. It closes when you press `Esc` in it or disconnect the second monitor. |

## The window says something else
| Message | Meaning |
|---|---|
| `Waiting for a game to load` | Load a save. |
| `go outside to show the map` | Your save started indoors. The map appears once you are outdoors. |
| `building the map...` | This takes a few seconds the first time you enter a world. |
| `the game has no distant terrain for ...` | This world has no distant-terrain files. You get a grid instead. You can add [your own picture](Custom-maps). |

## The map looks wrong
- **Blurry when zoomed in:** the map uses the textures that the game shows for distant land. A mod with sharper terrain LOD also makes this map sharper, up to a point.
- **Black squares, or missing water:** [export the map](Custom-maps#export-the-built-in-map) and look for `FAILED` in the `.txt` report.
- **It does not match the game after installing landscape mods:** the distant terrain itself is out of date. Generate it again with a tool such as xLODGen.

## The keys do nothing
They only work during play, not in menus. Another mod may also take them first. Try [other keys](Controls-and-settings#settings).

## Report a problem
Open an [issue](https://github.com/aldirafa/skyrim-second-screen-map/issues) with your game version, the log, and a screenshot if the picture is wrong. If the map itself is wrong, add the report from `--export-map` too.
