# VCS20 v0.2.0 test results

Release DLL SHA-256 `019A0A1B9025FCDF6287A4A90CCD7C3DAFD184EF4C7B6EC2B97363B89AE1B350`

Target was fast_fix2 x64, image size 0x2609000, FNV-1a 4c051b2262126954. The build used the unmodified v0.5.16 SDK at e1582f4c0b139321e7b45b3b31515e0624762c81.

The isolated copy ran with a separate user folder, SkyGfx radiosity on, four filter passes and two render passes. A test-only plugin invoked menu callbacks, prepared fixtures and recorded independent game state. Keyboard, mouse, firing, camera and F7 checks used game input. No test code or test configuration is included in the installed DLL.

## Release checks

- In a fresh game, selecting Land Mine and using Give Weapon before any grenade grant equipped type 14. Two throws reduced ammo from 10 to 9 to 8. Both mines were visible on the ground.
- Switching to Sea Mine equipped type 15. Throwing it reduced ammo from 10 to 9 without the previous runtime check for uninitialized `fired`. Switching back to Land Mine and throwing twice also worked. These tests cover equipping and throwing. Underwater detonation and mission-specific triggers were not tested.
- An offline test ran the grant queue against a copy of the fast_fix2 dispatch bytes with simulated streaming and script commands. It verified all 37 IDs in order, three kits, animation timeouts, rejected signatures, failed writes and repeated grants.
- The API consumer and the 1x/2x Direct3D tests passed with the release source.

## Full feature run before the mine fixes

The following results were recorded on DLL SHA-256 `93E83D34D453E9B6A486F4DCAE0093C8C73730BF2624C4F16B62DAB125745B4D`. The subsequent changes updated mine labels, animation loading and the Sea Mine firing entry. The release checks above cover those changes.

| Area | Expected behavior | Observed result |
| --- | --- | --- |
| Debug | Toggle each default independently. Draw after post-processing. | All eight HUD combinations and 1x/2x D3D9 tests passed. At 2880x1800 the VGA glyphs, outlines and hard shadows had zero mismatched pixels on the three default lines. Mouse and keyboard toggles worked. XYZ, heading, speed, memory, wall and ground samples displayed. |
| Player | Restore health and armour, suppress damage, preserve independent settings. | With protection off, a pistol hit reduced health to 92.1 and later armour to 92.1. With protection on, the native damage handler left both at 100 for pistol, bat, fire, explosion, impact and fall. Swimming retained health and the oxygen override. Stamina and oxygen survived disabling the master switch when separately enabled. Cash reached $5000. Wanted readbacks were 2, 0, 1 and 0 after Never Wanted. |
| Weapons | Grant single weapons, all weapons and kits. Fire past a magazine without reloading. | Three 10-item kits and all 37 inventory items completed. Verified the ten remaining slots. MP5 total ammo dropped from 3700 to 3654 over continuous fire with the clip at 30. Infinite Ammo restored 9999. |
| Teleport | Respect vehicle choice, surface and session history. | Tested missing and active waypoint via the native map marker routine, all six landmarks, XYZ, ground lookup, return, saved positions and deletion. Both bike and car arrived at the marker. With vehicle transfer off, the player arrived alone at the camera. Enter landed at bridge height 26.2. Open water was refused on foot. A Speeder accepted a water destination and refused a land destination. |
| Camera | Move independently, freeze and restore, preserve exact coordinates. | Ctrl+B, Ctrl+C, Ctrl+H, mouse, WASD, Q/E, speed, sensitivity, field of view and bookmark navigation worked. The projection half-width changed from 0.315 to 1.000 at 35 and 90 degrees. The player stayed fixed. While frozen, Shift+Enter matched XYZ at -1612.92, -138.65, 23.60. Time scale returned from 0 to 1 on release. |
| Vehicles | Spawn by category and ID, repair, turn upright, protect, paint, accelerate, delete. | Bike 252 and Admiral 171 recovered from 485 to 1000. Protection followed the driver, independent vehicle protection stayed on, then restored the original bits. Paint changed to 12/33. Forward speed increased. Inverted up vector returned from -1 to +1. Deletion left the player on foot and removed the vehicle from the pool. |
| World | Change traffic, crowds, game speed and gravity independently. | Read back 0.40, 0.30 and 0.50. At zero gravity the airborne player stayed at 23.60 after releasing the camera. Restore Defaults returned the multipliers to 1 and the player fell to ground. |
| Time | Apply presets and independent rate and lock. | Read back 06:00, 12:00, 18:00, 00:00 and 11:22. Clock interval changed from 1000 to 333 ms and back. |
| Weather | Select presets, apply, lock and release. | All six preset requests executed. Foggy remained in effect at noon until release. |
| Rendering | Change fog, draw distance, HUD, radar and wireframe without affecting the overlay. | Draw distance changed from 1.20 to 2.50 and back. Fog start changed from -31 to 918.99 and back with a visible skyline change. HUD and radar flags changed independently. Wireframe left the overlay readable. |

## Regression and persistence

- The game returned valid vehicle pool handles for all 111 distinct IDs from 170 to 280 through the grouped menu. This test checks creation. It does not establish drivability for every model. Airtrain is a single static display aircraft. It remained visible during a mission with normal air traffic disabled. A second spawn replaced the previous aircraft.
- Three native Domestobot sessions exited via F7 or the menu. The remote pointer and delayed cleanup flag were both clear after the original crash interval. A separate isolated run used a test fixture to decline the native takeover once. The simulated controller moved the robot from (-1662.51, -218.38) to (-1667.47, -215.18). F7 restored player control.
- On restart with the same DLL, slot 15 restored the saved camera at (-1611.32, -143.22, 27.12) and 90 degrees, and the saved location at (-322, 42, 26.54). Teleport Back was empty before the first trip. The empty-slot and invalid-landing messages in the log came from deliberate rejection tests.
- With Teleport With Vehicle off, Shift+Enter put the player and camera at (-1619.40, -129.63, 28.43) after leaving the motorcycle. Losing focus released the camera and player lock and restored time scale to 1. Menu Enter did not teleport the player.
- The activation tests used the opening mission and selected outdoor locations. Exact teleport bypasses safety checks. Mission scripts, interiors and other graphics mods can have their own behavior.
