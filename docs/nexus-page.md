# Nexus Mods page

Draft for the mod page. Check everything marked TODO before publishing.

## Settings

- **Name:** Second Screen Map
- **Category:** User Interface
- **Version:** 1.0.0
- **Author:** oichidan
- **Summary:** Shows a live map on your second monitor while you play: your position, discovered places, quest targets and water. Built from your own game files, so it works with worlds added by mods too.
- **Requirements:** SKSE64, Address Library for SKSE Plugins
- **Tags:** *AI-Generated Content*, because AI wrote most of the code. *AI Media* too, if the page keeps the AI-written description or uses `hero.svg`.
- **Permissions:** GPL-3.0-or-later. Others may change and share it if they share the source under the same license.
- **Donation Points:** opt in under the account's donation settings, then for this mod.
- **Images:** `assets/screenshots`, all taken in the game. Use `riverwood.jpg` as the main one.

## Description

```bbcode
[size=5]Second Screen Map[/size]
Skyrim's map covers the game when you open it. This mod puts a map on your second monitor instead, with an arrow that follows you as you walk.

[size=4]What it shows[/size]
[list]
[*]Your position and direction, live
[*]Places you have discovered, and places you have only heard of
[*]Targets of the quests you are following
[*]The marker you placed on the game's own map
[*]Lakes, rivers and the sea
[/list]
The map is put together from the distant-terrain files in your own Data folder, so it also covers worlds added by mods that include them.

[size=4]Controls[/size]
[list]
[*]Page Up / Page Down: zoom
[*]Arrow keys: move the map
[*]Home: back to the player
[/list]
You can change the keys in maps.ini.

[size=4]Requirements[/size]
[list]
[*]Two monitors, and Windows 10 or 11
[*]SKSE64 for your game version
[*]Address Library for SKSE Plugins
[*]About 250 MB of video memory
[/list]
Tested on Anniversary Edition 1.6.1179 (GOG). Other versions, including Steam, have not been tested yet. Skyrim VR is not supported.

[size=4]Installation[/size]
Install it with your mod manager. You can add or remove it at any time; nothing is stored in your saves.

[size=4]Good to know[/size]
[list]
[*]The mod includes a separate program, SecondScreenMapApp.exe, which draws the map. The plugin starts it, and it closes together with the game.
[*]It does not connect to the internet.
[*]With only one monitor, the mod stays off.
[/list]

[size=4]Use of AI[/size]
Most of the code and documentation was written with Claude Code, an AI coding tool. I came up with the mod, decide what it does and test it in the game.

[size=4]Source and help[/size]
[url=https://github.com/aldirafa/skyrim-second-screen-map]Source code[/url] (GPL-3.0-or-later)
[url=https://github.com/aldirafa/skyrim-second-screen-map/wiki]Guide and troubleshooting[/url]

[size=4]Thanks[/size]
The SKSE team, meh321 (Address Library), the CommonLibSSE-NG contributors, Sergii Kudlai (bcdec), and the authors of xLODGen and nifxml, whose public work explains the terrain mesh format.

The mod is free. If you like it, you can find me on [url=https://ko-fi.com/aldirafa]Ko-fi[/url].
```

## Rules to remember

Checked on 23 December 2026; the first two links are Nexus Mods' own rules.

- [AI use must be disclosed](https://help.nexusmods.com/article/180-ai-policy-changes-2026). All rules apply from 2 January 2027.
- [Donation links are allowed](https://help.nexusmods.com/article/77-donation-options-guidelines), but not early access, extra files or favors in return, and no asking for donations.
- TODO: Bethesda's own terms on mods and donations could not be opened automatically. Read them before turning on donations.
- Ko-fi: https://ko-fi.com/aldirafa. Supporters get no extras; names are listed only if they agree.
