# Unreal Tournament 2004 VR — Open Beta 2 for Quest 3

This update adds a weapon wheel, a choice of turn and display settings, and new flight controls. If you're coming from the first beta, **Y now enters and exits vehicles**, **X shows the scoreboard on foot**, and **B dodges while moving**.

## What's changed since v55.9-vr-beta

- **Weapon wheel.** Hold the left grip, point the right stick at a weapon and release the grip to equip it. Center the stick before releasing to cancel. You can still flick the right stick up or down to cycle weapons. Each weapon now uses a fixed size.
- **Movement.** Hold the left trigger to crouch. Press B while moving the left stick to dodge. The original double-tap dodge still works when dodging is enabled.
- **VR Options.** Open the panel in the top right of the main or in-game menu. Choose 30°, 45° or 60° snap turns, or smooth turning from 45° to 240° per second. Choose 72, 90 or 120 Hz where supported. The panel shows the active refresh rate and FPS cap. Actual frame rates depend on the scene and headset.
- **Text entry.** Select a player name, wager or other editable field to bring up the Quest keyboard. Press X for the fallback keyboard.
- **Flight.** Aim with both axes of the right stick. Click it to switch views. Use the left trigger to climb and the left grip to descend. These controls pitch the nose up or down in space fighters. Hold X and move the right stick up or down to cycle targets where supported.
- **Free spectator.** Push the left stick forward to fly where you look, including up and down. The left trigger and grip move you vertically.
- **Aiming.** Minigun tracers now use the path recorded for each local shot. Vehicle target markers account for head rotation and stereo depth. The Cicada still locks a world position, and the Raptor checks eligible targets at missile launch.

[Full controls](https://github.com/Yurgil/UT2004-StandaloneVR/blob/v55.10-vr-beta/README.md#on-foot-controls) · [Flight and turrets](https://github.com/Yurgil/UT2004-StandaloneVR/blob/v55.10-vr-beta/README.md#vehicles-turrets-and-space-fighters) · [VR Options](https://github.com/Yurgil/UT2004-StandaloneVR/blob/v55.10-vr-beta/README.md#vr-options)

## Install or update

Download the ARM64 APK and `SHA256SUMS` from this release. **You need your own copy of UT2004.** The APK contains no game data.

**Updating from the public v55.9 beta?** Close the game, connect your Quest and run the following commands on macOS from the download folder. The update uses the same signing key and keeps your game files and saves in place.

```sh
shasum -a 256 -c SHA256SUMS &&
  adb -d install --no-incremental -r UT2004-StandaloneVR-v55.10-vr-beta-arm64.apk
```

**First install?** Follow the [Quest 3 setup and game data transfer guide](https://github.com/Yurgil/UT2004-StandaloneVR/blob/v55.10-vr-beta/README.md#install-on-quest-3). Try **Instant Action → Deathmatch → DM-Rankin** with bots.

**Using a development build?** Its signature differs from this release. If Android reports a signature mismatch, back up game files and saves before attempting migration. Uninstalling or clearing app data can erase both.

## Known limitations and feedback

Aiming is right-handed. Two-handed foregrips are still pending. Multiplayer, extended play at each refresh rate and recovery from sleep need more testing. If a tracer or marker looks wrong, please include the map, weapon or vehicle seat, camera view, and whether you were moving your head or aiming hand.

`v55.10-vr-beta` · `org.recompvr.ut2004` · Based on [tib-kpl’s UT2004-Android 55](https://github.com/tib-kpl/UT2004-Android/releases/tag/55). This unofficial project is unaffiliated with Epic Games.
