[![Terminal Velocity Boosted Edition — Steam library artwork](https://shared.fastly.steamstatic.com/store_item_assets/steam/apps/1956430/library_hero.jpg)](https://store.steampowered.com/app/1956430/)

# TVBE — Terminal Velocity Boosted Enhanced

A single DLL adds dual-stick flight controls, windowed and borderless display modes, a 30–240 FPS limit and save recovery to the existing **Options** menus in [Terminal Velocity: Boosted Edition](https://store.steampowered.com/app/1956430/). Launch the game from Steam as usual. There is no separate launcher.

**Supported version** • Windows Steam build `12219262` • 32-bit game executable • C++20

## Install or update

**A fresh install adds one file, `xinput1_3.dll`. No original game files are replaced.** The supported Steam build ships without this DLL in the game folder. TVBE applies its changes in memory and leaves `terminal_velocity.exe` unchanged on disk.

1. Close the game. Make an independent copy of the `Terminal_Velocity_Boosted_Edition` folder in Documents, including your saves.
2. [Download the TVBE ZIP from the latest published release](https://github.com/cantwalkwontrun/TVBE-TerminalVelocityBoostedEditionMod/releases/latest) or [build it yourself](#build-and-test).
3. In Steam, right-click the game and choose **Manage → Browse local files**.
4. Extract **only** `xinput1_3.dll` beside `terminal_velocity.exe`. If prompted to overwrite a file, proceed only if you know it belongs to an earlier TVBE installation. Otherwise, cancel and check for a conflicting mod.
5. Start the game and open **Options**. Look for **More Graphics**, **Customize Gamepad** and **Saves and Backups**.

Keep the DLL in the game folder. Never put it in a Windows system folder.

## In-game screenshots

Select a screenshot to view it at full size.

<p align="center">
  <a href="screenshots/graphics.png"><img src="screenshots/graphics.png" width="32%" alt="Borderless mode at 2560 x 1440 with a 240 FPS limit"></a>
  <a href="screenshots/button-mapping.png"><img src="screenshots/button-mapping.png" width="32%" alt="Gamepad flight buttons and speed controls"></a>
  <a href="screenshots/saves.png"><img src="screenshots/saves.png" width="32%" alt="Autosave snapshots and restoration options"></a>
</p>

<details>
<summary>Show eight more screenshots of display, controller and sound settings</summary>

<p align="center">
  <a href="screenshots/display.png"><img src="screenshots/display.png" width="24%" alt="Primary display refresh rate and custom window size"></a>
  <a href="screenshots/gamepad.png"><img src="screenshots/gamepad.png" width="24%" alt="Gamepad selection and pitch inversion"></a>
  <a href="screenshots/calibration.png"><img src="screenshots/calibration.png" width="24%" alt="Device detection, dead zone and gain"></a>
  <a href="screenshots/more-buttons.png"><img src="screenshots/more-buttons.png" width="24%" alt="View, radar, pause and menu buttons"></a>
</p>

<p align="center">
  <a href="screenshots/low-rate.png"><img src="screenshots/low-rate.png" width="24%" alt="Music and effects at 8,287 Hz"></a>
  <a href="screenshots/surround.png"><img src="screenshots/surround.png" width="24%" alt="Surround playback at 48,000 Hz"></a>
  <a href="screenshots/mono.png"><img src="screenshots/mono.png" width="24%" alt="Mono playback"></a>
  <a href="screenshots/stereo.png"><img src="screenshots/stereo.png" width="24%" alt="Stereo playback"></a>
</p>

</details>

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

TVBE applies the mode and output size automatically 0.4 seconds after your last adjustment. You can keep cycling sizes without a reset on each keypress. If a switch fails, TVBE attempts to restore the previous mode. The FPS limit takes effect immediately. TVBE checks the primary monitor against Direct3D 9. A temporary fallback leaves your stored mode intact when you edit unrelated settings.

The frame cap leaves the game's simulation step in place. Throttle changes use elapsed game ticks so small stick movements accumulate even at high update rates. The tests compare throttle travel over equal simulated time at different tick counts. They do not establish identical timing across every mission.

### Control Options → Gamepad or Joystick

Set **Control** to **Gamepad**, then open **Customize Gamepad**. **Auto** prefers XInput, including controllers exposed through Steam Input. Pick an XInput slot or a numbered Windows joystick manually if needed. Use **Rescan** after connecting a device.

**Gamepad selected but nothing moves?** The Control row shows your preference. Check **Customize Gamepad → Rescan** for the connection status. A manually selected XInput slot stays selected across launches. If Windows assigned a different slot, choose **Auto** and select **Rescan**. If it still shows **Offline**, check whether the controller responds in Windows or Steam's controller test.

Physical flight sticks have not been tested for this release. For a flight stick, select **Control > Joystick**, then **Customize Joystick**. Choose the numbered device and set its axes and buttons. TVBE reads up to six axes, 32 buttons and the first directional hat through Windows Gaming Input. Existing joystick users may need to remap their controls because Windows can report the axes and buttons in a different order.

An XInput gamepad stays available for menu navigation. When the selected joystick is offline, **Using gamepad** means the gamepad also controls flight. While **Using gamepad** is shown, editing axes, inversion or buttons updates the gamepad profile. The joystick resumes flight control with its own settings when detected. Choose **Gamepad** to return to the previous gamepad selection. While XInput is connected, TVBE leaves devices Windows classifies as gamepads out of the joystick list to prevent duplicate inputs.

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
| `%LOCALAPPDATA%\TVBE\last-mission.txt` | Local diagnostic for the last single-player mission exit, including level, shield and game-over state |
| `%LOCALAPPDATA%\TVBE\Backups` | Save and configuration snapshots |
| `%LOCALAPPDATA%\TVBE\Quarantine` | Original bytes of malformed slots preserved before replacement |

### Mouse controls

Select **Control > Mouse** to use mouse flight controls. In **Customize Mouse**, X and Y sensitivity apply to relative motion. Absolute mode uses the pointer position. Assigning one mouse button to the other button's action swaps their assignments.

### Sound Options

- **Music Freq** changes the internal mix rate for music and effects. Choose 8,287, 11,025, 16,537, 22,050, 44,100 or 48,000 Hz. Lower rates give a softer, more retro sound. TVBE converts the mix back to the game's fixed 48 kHz output to preserve timing.
- **Playback** cycles between Mono, Stereo and Surround. Mono sends the same mix to both front channels. Stereo sends separate left and right mixes. Surround uses the game's original six-channel mix. Existing Front mix users start in Stereo.
- Use **Enter** or **Left/Right** to adjust these settings during play. Music and sound effects have separate switches and volume controls. The game continues to open a six-channel output. Surround depends on your audio device and speaker configuration.

## Recovery and removal

- **Bypass for one launch** — Hold Shift as the game starts to use the original options. This also cancels a pending settings reset if the profile is writable.
- **Restore Settings** — Select this in **Saves and Backups** and confirm **Restore on exit**. Keep playing or choose **Cancel restore** before quitting. On normal exit, TVBE backs up your current settings, restores the verified original configuration files and retires the TVBE profile. This removes custom mappings from active use. An interrupted exit can leave a pending request for the next launch. TVBE rolls back an interrupted file restore at startup. On older installations the initial hashes record the files available at upgrade.
- **Uninstall** — Close the game and remove TVBE's `xinput1_3.dll`. Keep the backup folder until you have verified your saves.

TVBE checks the executable before activating its menu changes. The supported `terminal_velocity.exe` has SHA-256 `33D9FCF67B01EF7673C7E818693DFC207F30164B9EA0156EF5FFF9E0CB8D8585`. Check compatibility after Steam updates. VR and multiplayer remain outside this version's scope.

## Changes in 1.1.0

- Press **F2** to save or **F3** to restore in single-player flight. Click a slot to select it. A simultaneous arrow key no longer moves the selection to a different slot.
- Tunnel checkpoints use slot zero and preserve your selected named save for **F9**. Loading checks shield, destruction and weapon state. Saving is blocked while the ship is destroyed. These changes cannot reconstruct missing data in old saves.
- Absolute mouse steering follows the visible play area. Relative mode limits large movements, and loading resets steering input. Assign **Menu (Esc)** to a controller button to open the pause menu in flight.
- The cockpit bar and pause menu scale with the game view. Narrow windows fit the menu and its pointer targets together. Borderless mode applies during startup. Rapid display changes keep your next choice pending while the current change is tested.
- **Keep 30** leaves unnumbered backups alone because their age cannot be established reliably. Profiles support UTF-8 with or without a byte order mark.

## Changes in 1.0.3

Fixed a thin white border that could remain when starting the game in **Borderless** mode. TVBE now removes the Windows dialog frame at launch and if the game reapplies it during play. Windowed mode keeps its normal frame.

## Changes in 1.0.2

- **Gamepad and joystick** — Replaced the legacy device scan behind the Customize Gamepad crash. Auto prioritises XInput when a pad connects. When a selected joystick disconnects, an available gamepad can navigate menus and fly using its own mappings.
- **Flight and mouse controls** — Corrected Next Weapon, Speed Up and Slow Down. Gamepad pitch now works independently of mouse inversion. Conflicting mouse button assignments swap automatically.
- **Graphics** — Windowed, borderless, fullscreen and custom sizes apply automatically after you stop adjusting them. TVBE validates the size, saves accepted changes and attempts to recover the previous mode if a switch fails.
- **Sound** — Music Freq and Playback now change the live mix. Choose from six mix rates and switch between Mono, Stereo and Surround without restarting.
- **Save recovery** — Rolling cleanup protects the latest readable backup for each slot. Only timestamped legacy backups qualify for restore without a checksum. Cancelling a restore returns to the selected option.
- **Settings recovery** — Restore Settings runs on normal exit. You can cancel the request before quitting.

## Changes in 1.0.1

- Preserved the first button press when automatic detection switches controllers. Back and Escape from **More Buttons** now return to **Button Mapping**.
- Fixed custom sizes after oversized exclusive modes, narrow desktop bounds and preset cycling from a custom size.
- Kept unlocked saves eligible for backup when configuration files are locked. Settings restoration stops if the configuration backup fails.
- Stopped creating duplicate, unchanged profile snapshots when the game's settings file is absent.
- Made the build scripts work from other directories and added an explicit x86 build check.

## Build and test

Install Visual Studio with Desktop development with C++ and the Windows SDK with C++/WinRT headers and WindowsApp.lib. Open an **x86 Native Tools Command Prompt** in the repository and run the following commands.

```bat
build.cmd
checks.cmd
rem Optional read-only executable and patch checks
checks.cmd "D:\SteamLibrary\steamapps\common\Terminal_Velocity_Boosted_Edition\terminal_velocity.exe"
```

The build produces `xinput1_3.dll`. The checks use simulated controller state, test menu memory, temporary files and the local display adapter. They cover save slots, mission state, mouse input, HUD scaling, controller routing, axis inversion, display fallback, backup integrity, interrupted restores, patch rollback and mixer isolation. Physical controllers, live flight timing and speaker output require separate in-game checks.

## Credits

Unofficial community mod. Terminal Velocity™: Boosted Edition was developed by Terminal Reality and published by Ziggurat Interactive. Banner artwork © Ziggurat Interactive, Inc., served by [Steam](https://store.steampowered.com/app/1956430/). The game and its assets are not included in the download.
