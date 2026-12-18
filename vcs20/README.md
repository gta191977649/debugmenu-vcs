# DebugMenu for GTA Vice City Stories 20th Anniversary Edition

This x64 build targets **fast_fix2** (FNV-1a `4c051b2262126954`) and [Plugin Loader v0.5.16, API v2](https://github.com/0xcds4r/gtavcs20-plugin-loader/tree/v0.5.16).
It checks the loader context, executable hash and image size before enabling game integration.

## Installation

Close the game. With the v2 loader already installed, back up any existing
`plugins/debugmenu.dll` outside the plugins directory and copy the new
`debugmenu.dll` into `plugins`. Leave the audio proxy, original game executable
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
- **Player** restores 100 health or adjusts wanted level within game limits.
  **Time** sets hours and minutes. **Weather** selects a preset. Use
  **Apply Weather** to reapply it and **Release Weather** to resume natural weather.
- **Vehicles** contains 111 entries from the fast_fix2 vehicle table, grouped
  by use. Choose a clear area ahead of the player. Large vehicles require more
  room. Boats, JetSki and Skimmer need a nearby water node. An entry in the
  table does not guarantee that a scripted vehicle such as Airtrain can be flown.
- **Vehicles > Special Vehicles > Domestobot** provides **Spawn** and
  **Spawn & Control**. Start on foot. Use the game's driving controls,
  then press **F7** or select **Stop Remote Control** to exit. If a native
  takeover returns no remote vehicle, the fallback uses WASD and a follow camera.
  Do not start a remote session during an existing mission remote sequence.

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
Additional read-only checks validate player and vehicle handles for fast_fix2.
The port does not ship another loader. The SDK and reference examples are
MIT licensed, copyright (c) 2026 cds4r. See LICENSE-PluginLoader.txt.
