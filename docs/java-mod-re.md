# Java `[TACZ] - Leaning` reverse-engineering notes

## Status

This is a **behavioral reference**, not a bytecode-level reverse engineering report yet. The Java mod's JAR was not present in the workspace or the connected Drive files I found, and the CurseForge file page exposes metadata rather than source/bytecode. No Java code has been copied into this port.

## Publicly documented behavior

The CurseForge project is Nwkey's Forge mod for Minecraft 1.20.1. Its public description says it adds leaning to TaCZ, defaults to **Q** and **E** (configurable), works in third person, and is server-compatible. The release page describes the 1.0 file as `taczleaning-1.0.jar` (file ID 7472681) and says its changelog is “Made leaning smoother and fixed some issues which were caused by players getting stuck while leaning.”

These are author/listing claims; they do not establish internal implementation details or prove the exact camera/entity transforms.

## Port mapping in this repository

| Public Java behavior | Bedrock/Levi implementation here |
| --- | --- |
| Lean left/right, Q/E defaults | Mod Menu keybinds and hold HUD buttons |
| Smooth lean/release | Time-based smoothing in `include/taczlean/LeanMath.hpp` |
| Lean rotation | Adjustable `Lean rotation` slider |
| Peek/side movement | Adjustable camera side-offset slider |
| Third-person support | Applies to the local camera in either perspective; no body-bone writes |

The 17° initial value and earlier 0.25/0.85 tuning notes came from the existing Bedrock port reference and project notes, not from a fresh disassembly of the Java JAR. They remain port defaults rather than verified Java constants.

## To complete bytecode analysis

Please provide the exact `taczleaning-1.0.jar` file (or the earlier 0.01 JAR you want compared) in the workspace. With that artifact, the next pass can enumerate classes/resources, inspect Forge metadata and config/keybind declarations, and trace the camera/third-person hooks and smoothing values. Until then, claims beyond the public behavior above are intentionally marked unknown.
