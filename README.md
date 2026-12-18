# DebugMenu for VCS 20th Anniversary Edition

An in-game debug menu for **GTA Vice City Stories 20th Anniversary Edition** on Windows x64. This fork of [aap/debugmenu](https://github.com/aap/debugmenu) supports the **fast_fix2** executable and [Plugin Loader v0.5.16 (API v2)](https://github.com/0xcds4r/gtavcs20-plugin-loader/releases/tag/v0.5.16).

## Install or update

1. Close the game and install the loader if needed.
2. Download [release.zip](https://github.com/gta191977649/debugmenu-vcs/releases/latest/download/release.zip). Back up the old `plugins/debugmenu.dll` outside the game folder.
3. Extract the ZIP next to `gta_vcs.exe`. The DLL belongs at `plugins/debugmenu.dll`. Keep your existing `plugins/debugmenu.cfg` to preserve bookmarks.
4. Start the game and press **Ctrl+M**. Use the mouse or arrow keys, **Enter** and **Backspace**.

## What's in v0.2.0

- **Player and Weapons** — God Mode, armour, stamina, oxygen, money, wanted level, 37 weapon choices, three kits, Infinite Ammo and No Reload.
- **Camera and Teleport** — Free Camera, Freeze World, adjustable FOV, waypoints, coordinates, six landmarks, 16 saved locations and 16 camera bookmarks. Drivers take their vehicle by default.
- **Vehicles** — 111 entries by category, spawn by ID, repair, flip, repaint, boost, protection and deletion. Airtrain is a static display aircraft. Choose **Special Vehicles → Domestobot → Spawn & Control** on foot.
- **World, Time, Weather and Rendering** — traffic, pedestrians, gravity, game speed, clock, weather, draw distance, fog, HUD, radar and wireframe.
- **Debug** — XYZ, heading, speed, memory and nearby collision surfaces. FPS, version and plugin status start enabled. Toggle each with one click.

To equip a **Land Mine**, open **Weapons → Weapon**, select **Land Mine**, set **Ammo Amount** and choose **Give Weapon**. Sea Mine is a separate choice. Both share the throwable slot, so use Give Weapon after applying a kit.

## Shortcuts

| Keys | Action |
| --- | --- |
| Ctrl+M | Open or close DebugMenu |
| Ctrl+B | Enter or leave Free Camera |
| WASD, Q/E, mouse, Shift | Move, descend or rise, look around, move faster |
| Ctrl+C / Ctrl+H | Switch camera and player control / toggle the game HUD |
| Enter in Free Camera | Find a clear landing below the camera |
| Shift+Enter in Free Camera | Teleport to the exact camera position, including altitude |
| F7 | Stop Domestobot remote control |

Close the menu before using camera shortcuts. Exact teleport bypasses ground checks. Use a separate save when experimenting with missions.

[Full controls and build instructions](vcs20/README.md) · [Test results](vcs20/TEST-RESULTS.md)
