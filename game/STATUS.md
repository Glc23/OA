# Night City RED implementation status

## Implemented

- CrossPlay native Activity overlay and shelf registration.
- Portable C++17 rules kernel: D10 skill/opposed checks, ranged DV table, weapon damage dice, REF 8+ dodge, armor SP, critical-injury trigger and death-save helpers.
- Initiative rolls and tie rerolls.
- Alternating player/enemy round model with split movement, standard action, Run and turn hand-off.
- Activity combat controls: move, Run, shoot, tactical action, medkit, reload, end turn and event log.
- Player attacks use the ranged-weapon resolver; enemy attacks now roll pistol damage and apply armor SP rather than subtracting fixed HP.
- Campaign save schema v2 with checksum, log escaping, corruption rejection and persistence of player/campaign fields, combat phase, initiative, movement/action budgets and PRNG state.
- Host rules and save tests in GitHub Actions.

## Still incomplete (do not treat as full Cyberpunk RED implementation)

- Player/enemy stats and skill values are still partly fixed in the Activity.
- Death-save state and accumulated critical-injury penalties/effects are not yet persisted or fully applied to both combatants.
- Critical injury names/effects need a full page-by-page rules audit against the supplied rulebook.
- Melee, autofire, suppressive fire, grenades/explosives, armor ablation edge cases and full weapon catalogue.
- Character creation, role abilities, complete skills, netrunning, cyberware, gear, economy, healing and campaign progression.
- Backup/atomic save recovery and migration from earlier save formats.
- Physical button mapping, simulator checks and on-device 480x800 rendering/interaction.

## Validation

- GitHub Actions run #52 passed both host rules/save tests and the X4 Pro PlatformIO firmware build on commit `26a1737`.
- Firmware artifact was uploaded as `night-city-red-x4pro-firmware` (run #52); it has not been flashed or tested on physical hardware.
- Changes after run #52 require a fresh Actions run before they can be considered validated.
