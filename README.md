[![Terminal Velocity Boosted Edition — Steam library artwork](https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/1956430/library_hero.jpg)](https://store.steampowered.com/app/1956430/)

# TVBE — Terminal Velocity Boosted Enhanced

A single DLL adds dual-stick flight controls, windowed and borderless display modes, a 30–240 FPS limit and save recovery to the existing **Options** menus in [Terminal Velocity: Boosted Edition](https://store.steampowered.com/app/1956430/). Launch the game from Steam as usual. There is no separate launcher.

**Supported version** • Windows Steam build `12219262` • 32-bit game executable • C++17

## Install or update

**A fresh install adds one file, `xinput1_3.dll`. No original game files are replaced.** The supported Steam build ships without this DLL in the game folder. TVBE applies its changes in memory and leaves `terminal_velocity.exe` unchanged on disk.

1. Close the game. Make an independent copy of the `Terminal_Velocity_Boosted_Edition` folder in Documents, including your saves.
2. [Download TVBE 1.0.1](https://github.com/cantwalkwontrun/TVBE/releases/download/v1.0.1/TVBE-1.0.1.zip) or [build it yourself](#build-and-test).
3. In Steam, right-click the game and choose **Manage → Browse local files**.
4. Extract **only** `xinput1_3.dll` beside `terminal_velocity.exe`. If prompted to overwrite a file, proceed only if you know it belongs to an earlier TVBE installation. Otherwise, cancel and check for a conflicting mod.
5. Start the game and open **Options**. Look for **More Graphics**, **Customize Gamepad** and **Saves and Backups**.

Keep the DLL in the game folder. Never put it in a Windows system folder.

## What TVBE adds

### Graphics Options

| Setting | What it does |
| --- | --- |
| Mode | **Windowed** uses a normal window. **Borderless** fills the primary desktop. **Fullscreen** uses exclusive display modes supported by the game adapter. |
| Size | Cycles through available output resolutions. Changing the size in borderless mode switches to windowed mode. |
| More Graphics → Custom Window Size | Set width and height separately. Left and Right change one pixel at a time. Enter advances ten. **Desktop Size** copies the primary screen dimensions. |
| More Graphics → desktop dimensions and Hz | Reads the primary display. Select this row to use its size and target its refresh rate within the FPS range. **Display Defaults** also selects borderless mode. |
| FPS limit | Adjusts the frame cap from 30 to 240 FPS. Left and Right change it by one. Enter advances five. The limiter changes immediately. |
| Render | Keeps the game's VGA and SVGA choices. A larger output scales the image. Internal 3D detail remains limited by the original renderer. |

Restart after changing the output mode or dimensions. TVBE checks the primary monitor against Direct3D 9. A temporary fallback leaves your stored mode intact when you edit unrelated settings.

The frame cap leaves the game's simulation step in place. Throttle changes use elapsed game ticks so small stick movements accumulate even at high update rates. The tests compare throttle travel over equal simulated time at different tick counts. They do not establish identical timing across every mission.

### Control Options → Gamepad

Set **Control** to **Gamepad**, then open **Customize Gamepad**. **Auto** prefers XInput, including controllers exposed through Steam Input. Pick an XInput slot or a numbered Windows joystick manually if needed. Use **Rescan** after connecting a device.

| Default XInput control | Action |
| --- | --- |
| Left stick X / Y | Turn / pitch |
| Right stick X / Y | Roll / throttle |
| Right trigger | Fire |
| X / right bumper | Weapon / next weapon |
| A / B | Speed up / slow down in flight, confirm / back in menus |
| Y / Back / Start | View / radar / pause |
| Left stick or D-pad | Navigate menus |

- **Flight Axes** assigns each flight action to an available axis or turns it off. **Invert Axes** reverses turn, pitch, roll and throttle independently. Inversion and gain affect flight only. Menu directions stay consistent.
- **Dead zone** ignores small movements around centre. **Gain** adjusts response. Try increasing the dead zone if your ship drifts.
- **Button Mapping** and **More Buttons** let you change flight and menu actions. Assigning Confirm to the current Back button swaps them. **Pad Defaults** restores the selected device's mappings.
- Windows joystick support depends on the axes, buttons and directional controls the driver reports. Use the keyboard for menu navigation if fewer than two buttons are available.

### Saves and Backups

TVBE checks `save0.dat` through `save7.dat` at startup and after the game finishes writing a save. Slot 0 is the autosave. **Back Up Now** also captures available configuration files. Unchanged data can reuse a previous snapshot.

1. Choose a **Slot**, then cycle through its snapshots, newest first.
2. Choose **Restore Slot**, check the selection and confirm. A **Legacy save?** prompt indicates an older snapshot without a checksum.
3. Use **New autos** to select **Keep all** (default) or **Keep 30**. The limit applies to newly captured rolling snapshots. Manual and startup copies, older unmarked backups and the latest copy of each slot stay protected.

TVBE checks the observed 124,517-byte save format and verifies SHA-256 records on restore. A checksum detects changes since capture. It cannot prove that a campaign was valid before capture. Skipped slot numbers identify locked or unrecognised files. **Skip config** means a settings file could not be backed up. Close programs holding the files open and retry **Back Up Now**.

| Location | Contents |
| --- | --- |
| `%LOCALAPPDATA%\TVBE\profile.ini` | TVBE settings and controller profiles |
| `%LOCALAPPDATA%\TVBE\Backups` | Save and configuration snapshots |
| `%LOCALAPPDATA%\TVBE\Quarantine` | Original bytes of malformed slots preserved before replacement |

### Sound Options → Front mix

This experimental option routes the mix to the front two channels after a restart. The game still opens a six-channel output. TVBE keeps the temporary playback mix separate from the mixer values the game writes to disk.

## Recovery and removal

- **Bypass for one launch** — Hold Shift as the game starts to use the original options. This also cancels a pending settings reset if the profile is writable.
- **Restore Settings** — Select this in **Saves and Backups**, confirm and restart. TVBE verifies the original configuration pair, restores it and exits. An interrupted restore is rolled back on the next startup. On older installations the initial hashes record the files available at upgrade.
- **Uninstall** — Close the game and remove TVBE's `xinput1_3.dll`. Keep the backup folder until you have verified your saves.

TVBE checks the executable before activating its menu changes. The supported `terminal_velocity.exe` has SHA-256 `33D9FCF67B01EF7673C7E818693DFC207F30164B9EA0156EF5FFF9E0CB8D8585`. Check compatibility after Steam updates. VR, multiplayer and campaign progression fixes are outside this version's scope.

## Changes in 1.0.1

- Preserved the first button press when automatic detection switches controllers. Back and Escape from **More Buttons** now return to **Button Mapping**.
- Fixed custom sizes after oversized exclusive modes, narrow desktop bounds and preset cycling from a custom size.
- Kept unlocked saves eligible for backup when configuration files are locked. Settings restoration stops if the configuration backup fails.
- Stopped creating duplicate, unchanged profile snapshots when the game's settings file is absent.
- Made the build scripts work from other directories and added an explicit x86 build check.

## Build and test

Install Visual Studio with Desktop development with C++ and the Windows SDK. Open an **x86 Native Tools Command Prompt** in the repository and run the following commands.

```bat
build.cmd
checks.cmd
```

The build produces `xinput1_3.dll`. The checks use simulated controller state, test menu memory, temporary files and the local display adapter. They cover controller routing, axis inversion, display fallback, backup integrity, interrupted restores, patch rollback and mixer isolation. Physical controllers, live flight timing and speaker output require separate in-game checks.

## Credits

Unofficial community mod. Terminal Velocity™: Boosted Edition was developed by Terminal Reality and published by Ziggurat Interactive. Banner artwork © Ziggurat Interactive, Inc., served by [Steam](https://store.steampowered.com/app/1956430/). The game and its assets are not included in the download.
