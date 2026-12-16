# Abiotic Menyoo

A standalone mod menu for Abiotic Factor. No other mods needed.

## Two downloads

| Download | What you get |
|---|---|
| `AbioticMenyoo-x.x.x.zip` | The full menu: cheats, spawners, teleports and all the graphics options |
| `AbioticMenyoo-Graphics-x.x.x.zip` | Only the graphics options: Potato Mode, quality, upscaling and frame generation. No cheats are in it |

Install one or the other, not both. To switch, extract the other zip over it; your settings are kept.
Both are on the [latest release](https://github.com/Wahkah/AbioticFactorMenu/releases/latest) page.

> **Please don't reupload this, or copy it into another menu.** Share the link to this page
> instead, so people always get the latest safe version. This is not open source; see
> [the licence](LICENSE.txt).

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
<tr valign="top">
<td align="center"><img src="screenshots/graphics.png" width="260" alt="Graphics settings"><br>Graphics settings</td>
<td align="center"><img src="screenshots/frame-generation.png" width="260" alt="Frame generation"><br>Frame generation</td>
<td align="center"><img src="screenshots/advanced-graphics.png" width="260" alt="Advanced graphics"><br>Advanced graphics</td>
</tr>
<tr valign="top">
<td align="center"><img src="screenshots/graphics-edition.png" width="260" alt="The graphics-only edition"><br>The graphics-only edition</td>
</tr>
</table>

## Install

### The easy way (graphics-only menu)

1. Download **Install-Menyoo-Graphics.bat** from the [latest release](https://github.com/Wahkah/AbioticFactorMenu/releases/latest).
2. Double-click it. It finds the game, downloads the menu and puts it in.
3. Start the game and press `*` on the number pad.

If Windows says it protected your PC, click **More info**, then **Run anyway**. To take the menu out again,
run **Remove-Menyoo-Graphics.bat** from the same page. Turn Potato Mode off first, or the low graphics stay.

### By hand (either menu)

Download one of the two zips from the [latest release](https://github.com/Wahkah/AbioticFactorMenu/releases/latest)
and extract everything in it into:

    ...\steamapps\common\AbioticFactor\AbioticFactor\Binaries\Win64\

`dsound.dll` should end up next to the game's `.exe`, with the `AbioticMenyoo` folder beside it.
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

**Skip Intro & Title** (on by default in the full menu, off in the graphics-only edition) goes straight to the main menu: no logo video, no
"press anything" screen.

Saved teleport spots are in `AbioticMenyoo\spots.txt`.

## Graphics

**Settings > Graphics** (the first page in the graphics-only edition) has the game's own video settings plus extra ones. Changes made here show
up on the game's Video page, and the other way round.

- **Potato Mode** turns everything down for the most FPS. Turning it off puts back what you had.
- **Upscaling** and **Advanced** cover render scale, sharpening, shadows, fog, reflections and more.
- **Frame Generation** adds generated frames between the real ones, so motion looks smoother.
  It does not make the game respond faster. Pick a type, then restart the game:

| Type | Works on | Frames |
|---|---|---|
| AMD FSR | DirectX 12 cards from any brand | 2x |
| NVIDIA DLSS | GeForce RTX 40 (2x) and RTX 50 (more), with GPU scheduling on in Windows | 2x and up |

It needs TSR or TAA anti aliasing. The page says why if it can't run on your PC.

## If something goes wrong

`AbioticMenyoo\log.txt` says what happened. If a feature hits an error it is stopped and
logged instead of crashing the game.

After a big game update the mod may switch itself off until it is updated. The log says so.

Back up your save before using the unlock and skill options; they are permanent.

## Licence

Copyright (c) 2026 Wahkah. All rights reserved. This is not open source.

You can use it and make videos about it. Without permission you can't reupload it, sell it, copy
its code or menu pages, or use it as the base for another menu. The full terms are in
[LICENSE.txt](LICENSE.txt) and [NOTICE.txt](NOTICE.txt). Version 1.0.0 was released under the
GPL v3 and stays under it.

Frame generation uses AMD FSR, and NVIDIA DLSS with NVIDIA Reflex. Those files belong to AMD and
NVIDIA and come with their own licences.

Unofficial fan project, not connected to the makers of Abiotic Factor, AMD or NVIDIA.
