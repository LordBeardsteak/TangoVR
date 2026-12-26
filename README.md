# TangoVR: Star Wars Bounty Hunter in VR

An unofficial VR mod for the PC version of *Star Wars: Bounty Hunter* (2024 release). It adds a true stereo 3D view, head tracking and a
tracked pistol in each hand, using OpenXR. No game files are changed.

**Early release.** Played on one setup so far: Quest 3 through Virtual Desktop (VDXR), Windows 10, RTX 5070 Ti, Steam version, at 90 fps.
Other OpenXR headsets may work but have not been tried.

## Features
- First person, with a real 3D view for each eye and full head movement
- One pistol per hand, each with its own trigger
- Rifles can be held with both hands; darts and cable are aimed with your hand
- Right stick up / down to jump and crouch
- Optional third person on ledges and ladders
- Menus and movies on a large screen in front of you
- In-headset menu for gun placement, eye height, turning, HUD and graphics

## You need
- *Star Wars: Bounty Hunter* on Steam, current version as of October 2024 or later with the same `TangoPC.exe`. The mod checks and stays off if the game is different.
- A PC VR headset with an OpenXR runtime (for Quest: Virtual Desktop with VDXR)

## Install
1. Download `TangoVR-v0.1.0.zip` from the **Releases** page.
2. In Steam, right-click the game, then **Manage > Browse local files**.
3. Copy `version.dll` and `TangoVR.dll` from the zip into that folder, next to `TangoPC.exe`.
4. In the game's video options, choose 2560x1440. That is the size drawn for each eye.
5. Keep the game's **Controller Preset** on *Modern*.
6. Connect the headset, then start the game from Steam.

To remove the mod, delete `version.dll` and `TangoVR.dll`.

## Controls (Quest names)
| Control | Action |
|---|---|
| Left / right trigger | Fire that hand's pistol. Hold to repeat |
| Left stick | Walk where you look |
| Right stick left / right | Turn |
| Right stick up / down | Jump / crouch and roll |
| A / B | Jump / crouch and roll. In menus: select / back |
| X / Y | Action / scanner |
| Left grip | Jetpack |
| Right grip | Choose a weapon. With right stick left / right: previous / next |
| Right stick click | Lock on |
| Left menu button, tap | Start |
| Left stick click | Back |
| **Left menu button, hold** | **VR menu** (or click both sticks) |

**Rifles:** put your other hand on the front of the rifle (small buzz) and hold its grip.
**Darts and cable:** point your hand; either trigger fires. A dot shows where you aim.

Buttons can be changed in the `[Controls]` section of `TangoVR.ini`, which appears after the first run.

## Placing the guns
VR menu > *Right gun* > **HOLD A**. The gun freezes; move your hand to where the grip should be, then let go of A.
*Copy to left gun* mirrors it.

## Known limits
- Two-handed rifles, darts and the cable are new and have had little or no play time.
- Cutscenes play on a flat screen.
- The game's flashlight is switched off.
- Motion blur and temporal anti-aliasing are off in 3D.

## If something goes wrong
Every run writes a log to `TangoVR_logs` in the game folder. Please open an issue, say what you saw, and attach the newest log.
It lists your graphics card, headset, settings and the buttons pressed. It holds no account details.

- **Flat, not VR:** start the headset link before the game, and check that your OpenXR runtime is set.
- **Play without VR for a while:** create `TangoVR_loader.ini` next to the game with:
  ```ini
  [loader]
  use=off
  ```
- **Antivirus warning:** `version.dll` loads the mod by standing in for a Windows file of the same name, which some scanners distrust.
  The full source is here, and `build.sh` rebuilds both files.

## Building
On Linux or WSL with `git`, `cmake` and `g++-mingw-w64-x86-64-posix`:
```
bash build.sh
```
The results are in `dist/`. How the game works inside is in [docs/ENGINE_NOTES.md](docs/ENGINE_NOTES.md).

## Credits and legal
Uses the [OpenXR loader](https://github.com/KhronosGroup/OpenXR-SDK) by the Khronos Group (Apache-2.0) and JsonCpp; see `licenses/`.

This is a fan project. It is not made, endorsed or supported by the game's developers or publishers, Lucasfilm or Disney. It contains no game files;
you need your own copy of the game. Star Wars and related names belong to their owners.
