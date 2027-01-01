# Night City RED for Xteink X4 Pro

This repository is the isolated build/development workspace for a native, offline RPG activity integrated into CrossPlay's **Games** shelf on Xteink X4 Pro.

## Target
- Base: [ma-r-s/crossplay](https://github.com/ma-r-s/crossplay), branch `xteink`
- Device: Xteink X4 Pro (ESP32-S3, 480×800 portrait, 16 MB flash)
- Build environment: PlatformIO `x4pro`

## Install from scratch over USB

The X4 Pro build workflow publishes two different files in the `night-city-red-x4pro-install-images` artifact:

- **`night-city-red-x4pro-full.bin`** — complete factory-style image for a first install or a USB reflash. It contains the second-stage bootloader at `0x0000`, the partition table at `0x8000`, `boot_app0` at `0xE000`, and the Night City RED / CrossPlay application at `0x10000`. Write this file at offset `0x0`.
- **`firmware.bin`** — app-only image for an existing compatible CrossPlay installation and its OTA/SD-card updater. It is not a full-flash image and must not be written at offset `0x0`.

For the full image, use a computer with Espressif `esptool` installed and an X4 Pro in ROM download mode:

```bash
python -m pip install esptool
python -m esptool --chip esp32s3 --baud 921600 write_flash 0x0 night-city-red-x4pro-full.bin
```

This replaces the device firmware and partition table. Back up the device's existing flash first if you may want to restore the vendor firmware. The SD card is not part of this image and is not intentionally erased by the write above. The full image is for **Xteink X4 Pro only**; do not use it on the plain X4, X3, or another ESP32 board. Some third-party X4 Pro units have USB flashing locked; a full image cannot bypass that hardware/bootloader restriction.

## Build and verification

The GitHub Actions workflow runs the portable rules/save tests, builds the integrated X4 Pro firmware, then assembles the full USB image using the CrossPlay layout:
- bootloader: `0x0000`
- partition table: `0x8000`
- `boot_app0.bin`: `0xE000`
- application: `0x10000`

The workflow checks that the full image is no larger than the device's 16 MB flash and publishes both the full and app-only files. A successful CI build verifies compilation and image assembly; it does not replace a physical flash and on-device smoke test.

## Planned game

Native touch-first, offline, high-contrast turn-based RPG: Russian text, role selection, D10 checks, branching contract, combat/resource tracking, log and campaign saves. This is a staged implementation; every feature must be compiled and tested before it is described as complete.
