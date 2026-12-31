# Night City RED for Xteink X4 Pro

This repository is the isolated build/development workspace for a native, offline RPG activity intended to appear in CrossPlay's **Games** shelf on Xteink X4 Pro.

## Target
- Base: [ma-r-s/crossplay](https://github.com/ma-r-s/crossplay), branch `xteink`
- Device: Xteink X4 Pro (ESP32-S3, 480×800 portrait)
- Build environment: PlatformIO `x4pro`
- Build output: GitHub Actions artifact, not a prebuilt firmware checked into this repository.

## Safety / status
A successful stock CrossPlay build is only a toolchain check; it is **not** a game-integrated firmware. Do not flash any artifact unless its run log confirms the Night City RED integration step and the build succeeds. Full-flash images and app-only update images are not interchangeable.

## Planned game
Native touch-first, offline, high-contrast turn-based RPG: Russian text, role selection, D10 checks, branching contract, combat/resource tracking, log and campaign saves. This is a staged implementation; every feature must be compiled and tested before it is described as complete.
