# Abiotic Menyoo

A standalone mod menu for Abiotic Factor. No other mods needed.

> **Please don't reupload this.** Share the link to this page instead, so people always get the
> latest safe version. Redistribution is not allowed; see [the licence](LICENSE.txt).

## Screenshots

<table>
<tr valign="top">
<td align="center"><img src="screenshots/main-menu.png" width="260" alt="Main menu"><br>Main menu</td>
<td align="center"><img src="screenshots/player.png" width="260" alt="Player options"><br>Player options</td>
<td align="center"><img src="screenshots/weapons.png" width="260" alt="Weapons and gear"><br>Weapons and gear</td>
</tr>
<tr valign="top">
<td align="center"><img src="screenshots/item-spawner.png" width="260" alt="Item spawner"><br>Item spawner</td>
<td align="center"><img src="screenshots/item-list.png" width="260" alt="Item list"><br>Item list</td>
<td align="center"><img src="screenshots/item-search.png" width="260" alt="Item search"><br>Item search</td>
</tr>
<tr valign="top">
<td align="center"><img src="screenshots/spawner.png" width="260" alt="Creature spawner"><br>Creature spawner</td>
<td align="center"><img src="screenshots/world.png" width="260" alt="World options"><br>World options</td>
<td align="center"><img src="screenshots/teleport.png" width="260" alt="Teleport locations"><br>Teleport locations</td>
</tr>
<tr valign="top">
<td align="center"><img src="screenshots/movement.png" width="260" alt="Movement"><br>Movement</td>
<td align="center"><img src="screenshots/crafting.png" width="260" alt="Crafting and building"><br>Crafting and building</td>
<td align="center"><img src="screenshots/settings.png" width="260" alt="Settings, with the purple theme"><br>Settings, with the purple theme</td>
</tr>
</table>

## Install

Download the zip from the [latest release](https://github.com/Wahkah/AbioticFactorMenu/releases/latest)
and copy `dsound.dll` into:

    ...\steamapps\common\AbioticFactor\AbioticFactor\Binaries\Win64\

Start the game. To uninstall, delete `dsound.dll` and the `AbioticMenyoo` folder next to it.

Don't run it together with other cheat mods; both would fight over the same values.

## Controls

| Key | Does |
|---|---|
| Numpad `*` | Show / hide the menu (reopens where you left it) |
| Numpad `8` / `2` | Up / down (hold to scroll faster) |
| Numpad `4` / `6` | Change a value |
| Numpad `5` | Select |
| Numpad `0` | Back |

The game keeps running while the menu is open. Works with Num Lock on or off.
In No Clip, Space goes up and Ctrl goes down.

## Playing with friends

The host needs the mod for most cheats: the game only lets the host change items, enemies,
weather, skills and other players. As host you can give items to a friend or everyone, and
heal, revive, repair for, teleport or make friends invincible from **Players (friends)**.
Friends don't need the mod for that.

## Settings

Everything in the menu, including which cheats are on, saves by itself to
`AbioticMenyoo\settings.ini` and comes back next time. No Clip and Game Speed always start off.
**Settings > Reset Everything To Default** puts it all back.

**Skip Intro & Title** (on by default) goes straight to the main menu: no logo video, no
"press anything" screen.

Saved teleport spots are in `AbioticMenyoo\spots.txt`.

## If something goes wrong

`AbioticMenyoo\log.txt` says what happened. If a feature hits an error it is stopped and
logged instead of crashing the game.

After a big game update the mod may switch itself off until it is updated. The log says so.

Back up your save before using the unlock and skill options; they are permanent.

## Building

Run `build.bat` (Visual Studio 2022 Build Tools with C++). `build.bat test` makes a version
with a scripted self-test driver (`src\selftest.cpp`).

| File | What it is |
|---|---|
| `src/main.cpp` | Loader, hooks, fault handling |
| `src/ue.*` | Access to the Unreal Engine runtime |
| `src/ui.*` | Menu system |
| `src/pages.*` | The menu pages |
| `src/features.*` | The cheats |
| `src/spawnlist.h` | Creature and vehicle list |

## Licence

Copyright (c) 2026 Wahkah. All rights reserved.

You can use it, read the code and make videos about it. You can't reupload, redistribute, sell or
publish changed versions without permission. The full terms are in [LICENSE.txt](LICENSE.txt) and
[NOTICE.txt](NOTICE.txt). Version 1.0.0 was released under the GPL v3 and stays under it.

Unofficial fan project, not connected to the makers of Abiotic Factor.
