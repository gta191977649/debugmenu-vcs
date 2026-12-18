# DebugMenu for GTA Vice City Stories 20th Anniversary Edition

This x64 build targets **fast_fix2** (FNV-1a `4c051b2262126954`) and [Plugin Loader v0.5.16, API v2](https://github.com/0xcds4r/gtavcs20-plugin-loader/tree/v0.5.16).
It checks the loader context, executable hash and image size before enabling game integration.

## Installation

Close the game. Install [Plugin Loader v0.5.16](https://github.com/0xcds4r/gtavcs20-plugin-loader/releases/tag/v0.5.16). Back up any existing
`plugins/debugmenu.dll` outside the plugins directory. Extract [release.zip](https://github.com/gta191977649/debugmenu-vcs/releases/latest/download/release.zip)
into the folder containing `gta_vcs.exe`. Keep your existing `plugins/debugmenu.cfg` to preserve bookmarks. Leave the audio proxy, original game executable
and SkyGfx in place. Do not keep multiple copies with a DLL extension in that
directory. To uninstall, exit GTA, remove this DLL and restore any previous one.

Check `plugins/loader.log` for the loader entry, then `plugins/debugmenu.log`
for the v2 script initialization and D3D9 viewport. A loader entry alone
does not verify a supported game version.

## Using the menu

- Press **Ctrl+M** in the game window to open or close the menu.
- Use Up/Down to move, Shift for five entries and Page Up/Down for a page.
  Enter or Right enters a submenu. Backspace returns to the parent.
- Left/Right adjust a value or trigger a command. Enter also runs commands.
  Use the mouse wheel to scroll. Left-click selects or increases a value,
  right-click decreases it.
- **Debug** has three independent switches, all **On** at each launch.
  Use a single click, Enter, Left or Right to turn one off or on again.
  **Show FPS** is green at the top right. **Show Game Version** (yellow) and
  **Show Plugin Status** (white) stay at the bottom left with the menu closed.
  Action notifications expire independently. All overlay text uses the VGA
  bitmap with a black outline and a hard shadow. The plugin draws the overlay
  at Direct3D 9 Present after game post-processing, with point filtering.
- **Debug** also offers XYZ, heading, speed, process working set and a local
  collision overlay. White lines join nearby ground and wall collision samples.
- **Player** restores health, gives armour and adds the signed Cash Amount.
  Set a wanted level, add two stars, clear it or enable Never Wanted.
  God Mode protects health, existing armour, oxygen and your current vehicle.
  It follows you when you change vehicles. Infinite Stamina, Infinite Oxygen
  and Vehicle God Mode can also be used independently.
- **Weapons** offers 37 inventory choices, an ammo amount, three kits, Give
  All Weapons, Infinite Ammo and No Reload. The game keeps one item per slot.
  Giving every item leaves the last item granted in each slot.
  For a mine, select **Land Mine** or **Sea Mine** under **Weapons → Weapon**,
  set **Ammo Amount**, then run **Give Weapon**. Both use the throwable slot.
  Apply a mine last if you also want a weapon kit.
- **World** adjusts traffic, pedestrians, gravity and game speed. Restore
  Defaults resets those four multipliers to 1. **Time** changes the clock,
  its rate and four presets. Freeze Clock only stops the clock.
- **Weather** selects, applies, locks or releases a weather preset.
  **Rendering** controls draw distance, fog, the game HUD, radar and wireframe.
  Disable the distance override to return to the previous setting.
- **Vehicles** can spawn by model ID, repair, flip, protect, repaint, boost
  or delete the vehicle you drive. Repair restores health and runs the garage
  repair routine for cars and bikes. Delete exits first and requires empty
  seats. Avoid deleting mission vehicles.
- **Vehicles** contains 111 entries from the fast_fix2 vehicle table, grouped
  by use. Choose a clear area ahead of the player. Large vehicles require more
  room. Boats, JetSki and Skimmer need a nearby water node. Airtrain is a static,
  non-pilotable aircraft placed 38 metres ahead. Spawning it again replaces
  the previous display aircraft. Use a clear apron or runway.
- **Vehicles > Special Vehicles > Domestobot** provides **Spawn** and
  **Spawn & Control**. Start on foot. Use the game's driving controls,
  then press **F7** or select **Stop Remote Control** to exit. If a native
  takeover returns no remote vehicle, the fallback uses WASD and a follow camera.
  Do not start a remote session during an existing mission remote sequence.

## Travel and free camera

- **Teleport** moves to the map waypoint, six landmarks, a saved location or
  XYZ. Copy Current Position fills the three fields. Step changes the increment.
  Find Ground searches below the selected X and Y. Go to XYZ keeps your Z.
  Teleport Back returns to your previous position for this session.
- **Teleport With Vehicle** starts on. As the driver, turn it off to leave the
  vehicle behind. A passenger must exit before teleporting.
- **Ctrl+B** enters or exits Free Camera. Use the mouse to look, WASD to move,
  Q/E to descend or rise and Shift for five times the speed. Adjust speed,
  sensitivity and field of view in Camera. **Ctrl+C** switches between controlling
  the camera and the player. **Ctrl+H** toggles the game HUD.
- Camera control holds the player or vehicle in place. The world keeps running
  until you choose Freeze World. Close the menu before using camera shortcuts.
  Exit remote control before entering Free Camera and vice versa.
- **Enter** searches for a clear surface under the camera. It can land on a
  bridge and rejects water for land vehicles and pedestrians. Boats require
  open water. **Shift+Enter** uses the exact camera coordinates, bypassing
  surface checks. Expect gravity and collisions when you resume control.
- Saved Locations and Camera Bookmarks have 16 slots each in
  `plugins/debugmenu.cfg`. Select a slot before saving, recalling or deleting.
  A camera bookmark includes orientation and field of view. Recalling one
  leaves the player, clock and weather in place.

Use gameplay commands during active play. Script commands run asynchronously.
The plugin logs readbacks and timeouts. Script changes can affect missions
and saves, so use a separate test session. No saves are written by this DLL.

## Build and test

Use x64 MinGW-w64 with C++17, windres, Git and PowerShell from the repository root.

```powershell
./vcs20/build.ps1 -Test
```

The script clones the pinned SDK into `build/loader` on the first build.
Use `-SDK` to point to an existing Git checkout of the same tag.
The `dist` directory contains the DLL, public header, usage guide and licenses.
The optional tests load the DLL through the public API, check the vehicle IDs,
and render the original font to a D3D9 back buffer at 1x and 2x.
They require a Windows desktop with Direct3D 9. They do not start GTA.

## Integration notes

This target compiles the original menu tree and exports separately from the
32-bit RenderWare builds. Existing x64 clients can include
`debugmenu_public.h`, define one `DebugMenuAPI gDebugMenuAPI{};` and call
`DebugMenuLoad()` before registration. Register from the game thread outside
DllMain and keep addresses, callbacks and string arrays valid for the session.
Use `|` to separate menu levels. See `vcs20/test.cpp` for an API consumer.

The game bridge includes the unmodified v2 SDK. It uses
`VCSPLUGIN_Init`, `vcs_plugin_files_init`, the v2 signature and memory helpers,
`vcs_script_init` and `vcs_script_command`. The device integration follows the WaterFX example, with the
final draw moved to Present, and the model loading and player pose checks follow carspawn.
The bridge validates pool handles and uses the v2 hook installer for camera
FOV, fog, gravity and the parked Airtrain renderer. Game-specific data access is limited to fast_fix2.
Mine grants request the shared throw animation through opcode 0443.
The first Sea Mine grant checks the fast_fix2 firing table and uses the v2
memory helper to route type 15 through the mine throw handler for the rest
of the process. The projectile keeps its original type. The executable on disk
is unchanged.

The port does not ship another loader. The SDK and reference examples are
MIT licensed, copyright (c) 2026 cds4r. See LICENSE-PluginLoader.txt.
