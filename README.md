# Unreal Tournament 2004 VR

**Open Beta · v55.9-vr-beta · Meta Quest 3 · Android ARM64**

Play Unreal Tournament 2004 in first-person VR on Meta Quest 3. Once you install the APK and transfer your game files, you can unplug the USB cable and play offline. The game runs on the headset.

**You need your own copy of UT2004.** The test installation used the GOG Editor’s Choice Edition with patch 3369. This unofficial port builds on [tib-kpl’s UT2004-Android release 55](https://github.com/tib-kpl/UT2004-Android/releases/tag/55).

[Releases](https://github.com/Yurgil/UT2004-StandaloneVR/releases) · [Installation](#install-on-quest-3) · [Controls](#on-foot-controls) · [Known limitations](#known-limitations) · [Build instructions](#build-from-source)

## What you can play

- Start an Instant Action match against bots or create a Single Player campaign profile in the original UT2004 menus.
- Look around and lean with six degrees of freedom (6DoF). OpenXR renders a separate view for each eye.
- Aim with your right Touch controller while looking elsewhere. Use both fire modes, switch weapons, dodge and adjust weapon size.
- Drive vehicles, operate turrets and fly space fighters with dedicated controls and independent head tracking.

## Install on Quest 3

1. Enable developer mode on your Quest, install Android SDK Platform Tools on your computer and connect the headset over USB. Allow USB debugging inside the headset. Run `adb devices` and check that the headset appears as `device`.
2. Download the APK and `SHA256SUMS` from the same release. On macOS, run `shasum -a 256 -c SHA256SUMS` in the download folder. After the check passes, install the APK.

   ```sh
   adb -d install --no-incremental UT2004-StandaloneVR-v55.9-vr-beta-arm64.apk
   ```

3. Open **Unknown Sources → Unreal Tournament 2004 VR** in your Quest library. On first launch, the app creates its data folder and the `System` subfolder, displays `Install UT2004 game data first` and closes. This is expected.
4. Check free space with `adb -d shell df -h /sdcard`. Allow about 6.05 GB for the tested installation plus at least 1 GiB of free space. Use an ADB file manager to transfer your installed game files to this folder on the headset.

   ```text
   /sdcard/Android/data/org.recompvr.ut2004/files/UT2004/
   ```

   Copy `Animations`, `KarmaData`, `Maps`, `Music`, `Sounds`, `Speech`, `StaticMeshes`, `Textures`, `Web` and `ForceFeedback` where present. Merge the contents of your PC’s `System` folder into the one the app created. Skip EXE files, DLLs, logs, `Default.ini`, `DefUser.ini`, `User.ini` and `UT2004.ini`. Keep existing files. Both `Maps` and `System` should sit directly inside `UT2004`.
5. Launch the app again. If the data warning returns, check for `Maps/NoIntro.ut2`, `Maps/Entry.ut2`, `System/GUI2K4.u` and `System/XGame.u`. For a first match, choose **Instant Action → Deathmatch → DM-Rankin**, add bots and start the match. Seeing the arena in both eyes confirms the app can read the game data.

### Updating safely

For updates signed with the same key, run `adb -d install --no-incremental -r filename.apk` using the new APK filename. Your game files stay in place.

**Uninstalling the app or clearing its data can delete your game files and saves.** Early debug builds used a different signing key. If Android reports a signature mismatch, back up your files and saves before attempting to migrate.

## Known limitations

The current build supports right-handed aiming only. Left-handed controls and a two-handed foregrip are still pending. You may see model seams or aiming offsets near walls, through scopes or in vehicles.

Some weapon and vehicle tests used simulated input. Multiplayer, a full campaign playthrough, sustained 72 FPS and consistent recovery from sleep remain unverified. The [test history](docs/port-status.md) is in Russian and distinguishes earlier Quest builds from this release APK.

## Menus and keyboard

The game opens the original main menu through `NoIntro.ut2`. Choose **Single Player** to create or load a campaign profile, or **Instant Action** to select a mode, map, bots and rules.

The 1920 × 1080 menu panel appears two meters ahead and stays in place as you move. Click the right stick to bring it back in front of you. Reopening the menu during a match also resets its position.

| Touch input | Menu action |
|---|---|
| Point with the right controller | Move the pointer |
| A or right trigger | Select |
| B or left controller menu button | Go back |
| Left trigger | Right-click |
| Grip buttons | Scroll through lists |
| X with a text field selected | Open the keyboard |

If the pointer leaves the panel, release the trigger before selecting again. To type, point at a key and press A or the right trigger. Hold the left trigger for uppercase, press Y to delete a character and use X or B to close the keyboard. The space bar is at the bottom right. The keyboard supports Latin letters, digits and selected symbols. Campaign profiles are stored in `UT2004/Saves/` on the headset.

## On-foot controls

| Input | Action |
|---|---|
| Headset | Look around and lean |
| Right controller | Position and aim the weapon. The yellow dot marks the trace along the barrel |
| Left stick | Move relative to your head direction |
| Flick the left stick twice in the same direction, centering between flicks | Dodge if enabled in UT2004 settings |
| Right stick left / right | Snap turn 30° |
| Right stick up / down | Next / previous weapon. Center the stick before switching again |
| Click right stick | Recenter tracking at your current pose |
| Right trigger | Primary fire |
| Right grip | Alternate fire |
| A or click left stick | Jump |
| B | Crouch |
| X | Use |
| Tap Y | Show the scoreboard |
| Hold Y, then move the right stick down / up | Shrink / enlarge the weapon. Release Y to save |
| Left controller menu button | Open the game menu (Esc) |

Diagonal right-stick movements trigger the command for the stronger axis. Weapon switching uses the original mouse-wheel bindings, so custom profile bindings can change the order. Turning your right hand while holding the left stick does not trigger a second dodge input.

## Vehicles, turrets and space fighters

In Assault and Onslaught, press **X** to enter or exit when the game allows it. Face forward as you enter. Click the right stick to reset your neutral view.

| Input | Action |
|---|---|
| Left stick | Throttle and steering or strafing, depending on the vehicle |
| Right stick | Turn the camera smoothly and aim while looking around freely with your head |
| Left grip | Switch between cockpit and external views where the seat supports `ToggleBehindView` |
| Hold left trigger and move the right stick up / down | Cycle targets, linked turrets or external camera distance. Center the stick between actions |
| Right trigger / right grip | Primary / alternate fire |
| A / B | Jump / crouch commands, which can control ascent and descent in aircraft |

The yellow dot follows the vehicle camera. A gun may take time to rotate, have a limited firing arc or fire projectiles that drop over distance.

## Weapons and stereo rendering

The port uses animated first-person weapon models. The resting lengths of 17 weapons are calibrated against the models carried by characters. Scale defaults to 100% and can be saved from 60% to 140%. The engine mirrors geometry in memory to fill missing faces, which can produce reversed lettering or seams around moving parts.

If the right controller loses tracking, the game hides the weapon and blocks firing. For grenades, the dot shows the launch direction without compensating for drop. Link Gun, Shock Rifle and Lightning Gun beams start at the muzzle and account for nearby obstructions.

Matches render at 1680 × 1760 per eye with separate projections. Campaign 3D scenes fill both views. Menus use a separate 16∶9 OpenXR layer. The renderer uses 16× anisotropic filtering, places team icons, names and health at character depth, and renders the sky using each eye’s orientation without translating the miniature sky scene.

Adjust brightness, contrast and gamma in **Settings → Display**. The original defaults are 0.80, 0.70 and 0.80 respectively. See [graphics settings](docs/graphics.md) in Russian.

## Build from source

The VR implementation lives in `quest/vr/`. The build downloads the source archive and APK from [upstream tag 55](https://github.com/tib-kpl/UT2004-Android/tree/55), verifies both SHA-256 digests and prepares the engine in `.local/upstream/`. Changes to the fork’s top-level `engine/` directory do not automatically enter the VR build.

### macOS development environment

The current scripts require a single game installation at `/Volumes/StandaloneVRProjects/unreal-tournament-2004/UT2004/` on the mounted KINGSTON workspace. Keep `System/`, `Maps/`, `Textures/`, `Sounds/` and the other game folders directly under that directory. From the project root, run

```bash
bash scripts/data-root.sh
```

This checks the path, rejects symlinks and looks for `System/Engine.u`, a map and a texture package. Launch the game to verify compatibility. Bash tools that access game data must run `source scripts/data-root.sh || exit 1` and pass `UT2004_DATA_ROOT` to child processes. Read original files in place. Keep player and test state separate under `.local/player/` and `.local/tests/`.

Set absolute paths for the following variables. The defaults use the JDK and SDK from the neighboring rechan-quest project and OpenXR from battlefront-quest3.

| Variable | Tested configuration |
|---|---|
| `UT_JAVA_HOME` | JDK 17 directory containing `bin/java` |
| `UT_ANDROID_SDK` | Android SDK Platform 35, Build Tools 35.0.0, CMake 3.22.1, NDK 27.0.12077973 |
| `UT_OPENXR_SDK` | OpenXR 1.1.49 headers in `include/openxr/` and Android ARM64 loader in `lib/libopenxr_loader.so` |

Install Python 3.11+, Bash, curl, zip, unzip and the Xcode command line tools. The tested OpenXR loader has SHA-256 `5a6853378430b2cbb75ec34a14e7494ed49cb248e516adfa9fe6bd7032eb7750`.

```bash
bash quest/build.sh
bash scripts/test-quest-vr.sh
```

The local build produces `build/UT2004-VR.apk` using the debug key in `.local/ut-quest.jks`. To test flat mode, run `bash quest/build.sh --flat` and install `build/UT2004-Quest.apk` with `-r` over a local build signed with the same key.

For `bash quest/build.sh --release`, supply your own single-key PKCS12 keystore in `.local/signing/release.p12` and its password in `.local/signing/release.pass`. Restrict both files to the owner and keep a separate backup. Release artifacts go to `build/v55.9-vr-beta/`. Release builds reject benchmark and calibration modes.

### Transfer and verify game data

In the development environment, set `ADB` to the adb executable. After the first launch on an empty headset, run `bash scripts/install-quest-data.sh --install` to transfer files and verify SHA-256 digests. Use `--verify` for a read-only check. Append `--dm` to limit either operation to the Deathmatch set. To add missing maps, close the game and use `--add-maps`.

### Engine changes and tests

- `quest/vr/runtime.cpp` samples both eyes and the right controller at predicted display time. SDL owns the OpenGL ES context. Multiview writes both projections into separate layers of one texture. The renderer can fall back to separate eye passes or copying.
- `quest/vr/prepare.py` restores source files from release 55 before applying patches. Make persistent changes in that script and `quest/vr/engine.h`.
- `quest/vr/space.h` maps OpenXR coordinates to UE2 using (−Z, X, Y). The engine adapter handles eye poses, head tilt, aim, muzzle offsets and collisions.
- `bash scripts/test-quest-vr.sh` runs host tests for transforms, weapons, menus, metrics, program caching and simulated OpenXR calls. The simulation requires NDK and OpenXR headers.
- See the [performance notes](docs/performance.md) in Russian for frame times and arena comparisons. Running `bash scripts/profile-quest.sh --all` only lists arenas.

Use `UT_CALIBRATION=1 bash quest/build.sh` for calibration. Benchmark and calibration builds can simulate a weapon pose and fire automatically when Touch tracking is unavailable. Use the standard VR build for play.

## Credits and rights

This port builds on [UT2004-Android by tib-kpl](https://github.com/tib-kpl/UT2004-Android), which credits [10-p/engine-ut2004](https://github.com/10-p/engine-ut2004) as the engine source. The VR build uses SDL2, GL4ES, OpenAL Soft and OpenXR.

This unofficial project is unaffiliated with Epic Games. All rights to Unreal Tournament 2004 remain with their respective owners. The APK excludes game packages, maps, music and saves.
