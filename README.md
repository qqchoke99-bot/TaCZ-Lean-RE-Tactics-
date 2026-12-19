# TaCZ: Lean (RE-Tactics)

A focused **Levi native mod** experiment for Minecraft Bedrock `1.26.62.1`. It ports the documented Q/E lean behavior with adjustable camera roll and side offset, using the guarded 1.26.62.1 camera-matrix path. It does not include or reuse the Java mod's code. See [`docs/java-mod-re.md`](docs/java-mod-re.md) for what is and is not yet verified about the Java mod.

## What it does

- Hold **Q** to lean left and **E** to lean right by default.
- Change each keyboard bind from a **touch-selectable list** in Levi's Mod Menu (`None`, Q, E, R, F, Z, X, C, V, G, H, or T); a hardware keyboard is not needed to remap it.
- Provides **L/R hold-style on-screen buttons** for touch controls.
- The Mod Menu exposes two requested adjustments:
  - **Lean rotation:** `0–45°`, default `17°`.
  - **Camera side offset:** `0–0.60` blocks, default `0.22`.
- Smoothly returns the camera to neutral on release.
- Applies to the local rendered camera in first or third person. It does not rotate third-person body bones or alter player aim, movement, entity pose, or server state.

If both lean directions are held at once, they cancel to neutral. Keyboard and HUD-button holds are tracked independently, so releasing one input does not cancel the other. Mod Menu modules and buttons inherit the preloader's current lifecycle owner ID; this avoids rejecting registration when Levi derives a different runtime mod ID from the installed package folder.

## Version-specific binding and safety

The camera setup hook, view-matrix getter, camera refresh function, perspective check, and local-player getter use the signatures/RVAs supplied in the Drive SDK reference. Those fingerprints were checked against `libminecraftpe.so` from the `26_62_lib.zip` parts in `qqchoke99-bot/super-winner`; its SHA-256 is:

```text
4de40e1dcbbca6d4773af57fa6753afd991b95878bc5d51dcceaebf0d65283d8
```

The mod compares the expected bytes before installing the hook. If any guarded function differs, the hook is refused rather than guessed. The helper script checks the same guards against a local library file:

```sh
./scripts/verify-target.py /path/to/libminecraftpe.so
```

This is deliberately **limited to the matching `1.26.62.1` library**. A matching fingerprint only validates the build target; actual device behavior still needs testing.

The hook is left installed but passive when the mod is disabled, because unloading native code while the game can call the hook would be unsafe. Restart Levi/Minecraft after changing or removing the native library.

## Build

The Android build uses **CMake 3.22+**, **Ninja**, Python 3, and Android NDK **r27c or r28c** (either is suitable; the script detects an installed NDK or accepts `ANDROID_NDK_ROOT` / `ANDROID_NDK_HOME`). It targets `arm64-v8a` with Android API 28.

The LeviLauncher Android `v1.7.3` source identifies its preloader as a Git submodule, pinned at `LiteLDev/preloader-android` commit `cc08b40a31471d3e2dedb267f5f17b28da2b0604`. The launcher source archive itself omits submodule contents. This project's CMake build fetches that exact preloader source and builds/links its `preloader` target; it does not require a separately installed `libpreloader.so`. GitHub access is needed on the first configure to fetch the preloader and its declared dependencies. To use an existing compatible checkout instead, set `PRELOADER_ANDROID_ROOT`.

```sh
ANDROID_NDK_ROOT=/path/to/android-ndk-r27c \
./scripts/build-android.sh
```

The result is `build/libTaczLeanRE.so`, packaged as `build/TaCZ-Lean-RE-Tactics.levipack`. Import it in Levi and fully restart Minecraft before testing. This workspace still has no Android NDK, CMake, or Ninja installed, so the Android build and device test remain outstanding.

For a host-only CMake test build:

```sh
cmake -S . -B build/host -DTACZLEAN_BUILD_TESTS=ON
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## Host-side tests

```sh
./scripts/test-host.sh
```

These tests cover the lean direction mapping, adjustment bounds, smoothing, matrix transform, input-source release handling, and invalid numeric data. They do **not** exercise Android hooks or prove the camera axes on a device.

## Current validation status

- SDK fingerprints match the supplied `1.26.62.1` game library.
- Host math/state tests are available.
- Android build and in-game testing have not been run in this workspace (no Android NDK/preloader toolchain was present during implementation).
- Third-person body animation and server-side state are intentionally out of scope; only the local camera is changed.
