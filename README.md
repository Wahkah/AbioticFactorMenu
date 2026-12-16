# Abiotic Menyoo

A standalone mod menu for Abiotic Factor. No other mods needed.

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
| `src/menu.*` | Menu system |
| `src/submenus.cpp` | The menu pages |
| `src/features.*` | The cheats |
| `src/spawnlist.h` | Creature and vehicle list |

## Licence

GPL v3 or later, see `LICENSE.txt`. Menu system copyright (C) 2019 MAFINS.
