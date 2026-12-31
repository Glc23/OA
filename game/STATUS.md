# Night City RED implementation status

## Acceptance checklist
- [ ] Native `Activity` registered in `src/apps_local/Shelf.cpp` under `kGames`
- [ ] Russian title and touch-first navigation
- [ ] Role selection and campaign start
- [ ] Branching contract and skill checks
- [ ] Turn-based combat, initiative, HP, armor, ammo, healing, money and inventory
- [ ] Companion AI for solo play; 1–4 player design only if the device/network API supports it
- [ ] Event log with per-entry deletion and clear
- [ ] Save/restore complete campaign state across restart
- [ ] Portrait layout verified at 480×800; no animation; readable E Ink contrast
- [ ] PlatformIO build succeeds
- [ ] Simulator interaction sequence and screenshots pass
- [ ] Final firmware artifact type and installation method verified

## Important
The initial workflow currently builds the unmodified upstream CrossPlay source to validate cloud toolchain setup. It is intentionally named as not game-integrated. It must not be presented or installed as the finished game firmware.
