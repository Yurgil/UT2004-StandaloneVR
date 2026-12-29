# Unreal Tournament 2004 VR — Open Beta

Play UT2004 in first-person VR on **Meta Quest 3**. Start a bot match, look around in stereo and aim with your right Touch controller independently of your head. Once setup is complete, unplug the USB cable and play offline.

**You need your own copy of Unreal Tournament 2004.** Testing used the GOG Editor’s Choice Edition with patch 3369. The APK does not include the game data.

## Get started

1. Download `UT2004-StandaloneVR-v55.9-vr-beta-arm64.apk` and verify it against `SHA256SUMS`.
2. Install the APK using ADB. Launch **Unreal Tournament 2004 VR** from **Unknown Sources** once. The app creates its folders, displays a missing-data message and closes.
3. Follow the [game data transfer instructions](https://github.com/Yurgil/UT2004-StandaloneVR/blob/v55.9-vr-beta/README.md#install-on-quest-3), then launch the game again. Try **Instant Action → Deathmatch → DM-Rankin** with bots.

**Upgrading from an early test build?** This release uses a different signing key. If Android reports a signature mismatch, back up your game files and saves before removing anything. Uninstalling can erase both.

## What to try

- Lean around cover with 6DoF head tracking. Keep your weapon pointed at a target while you look to the side.
- Move with the left stick. Flick the right stick sideways to turn 30° or up and down to switch weapons. Press the right trigger for primary fire, squeeze the right grip for alternate fire and press A to jump.
- Select a text field and press X to open the keyboard when creating a campaign profile. During a match, press X to enter a vehicle. Try a turret or a space fighter with independent head tracking.

[On-foot controls](https://github.com/Yurgil/UT2004-StandaloneVR/blob/v55.9-vr-beta/README.md#on-foot-controls) · [Vehicle controls](https://github.com/Yurgil/UT2004-StandaloneVR/blob/v55.9-vr-beta/README.md#vehicles-turrets-and-space-fighters)

## Known limitations and feedback

Aiming is right-handed. Two-handed weapon grips are still pending. Frame rates can dip, and some weapons and vehicle seats have only been tested with simulated input.

Feedback on scopes, firing near walls, turret alignment, flight and resuming from sleep is especially useful. Please include your Quest software version, map, game mode, weapon or vehicle seat, steps to reproduce, and what you expected and observed.

`v55.9-vr-beta` · ARM64 · `org.recompvr.ut2004` · Based on [UT2004-Android 55 by tib-kpl](https://github.com/tib-kpl/UT2004-Android/releases/tag/55). This unofficial project is unaffiliated with Epic Games.
