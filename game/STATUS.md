# Night City RED implementation status

## Current phase: combat turn model and campaign persistence

- [x] Overlay script installs the native activity into the CrossPlay Games shelf.
- [x] Overlay script copies the portable rules kernel into the CrossPlay app source tree.
- [x] D10 skill checks and opposed checks (defender wins ties).
- [x] Ranged-weapon DV lookup for the eight range bands.
- [x] Single-shot ranged attack resolution, optional REF 8+ dodge, and weapon damage dice.
- [x] Initiative rolls, tie rerolls and deterministic ordering; Activity rolls initiative on combat entry and displays both totals.
- [x] One move action and one standard action per turn; movement can be split; Run adds MOVE × 2.
- [x] Armor SP subtraction and SP reduction after penetrating damage.
- [x] Critical-injury trigger: two or more damage dice showing 6.
- [x] Body/head critical-injury 2d6 result names and death-save penalty flags.
- [x] Mortally wounded attack damage and accumulating death-save penalties.
- [x] Host smoke tests and GitHub Actions validation (host tests + X4 Pro firmware build succeeded on commit 1d8aaa0).
- [x] Wire single-shot assault-rifle combat into the Activity prototype using the rules kernel (still uses temporary fixed character stats and one weapon).
- [ ] Full character creation, skill allocation, roles and role abilities.
- [x] Portable alternating-round state machine and host tests for player/enemy action budgets, movement and Run.\n- [x] Wire the state machine into Activity controls: player movement, Run, one standard action, end-turn handoff, enemy movement/attack and alternating initiative order.\n- [ ] Replace the prototype fixed enemy attack and fixed weapon/character stats with complete stat-driven resolution; melee, autofire and explosives.
- [ ] Complete critical-injury effects and treatment.
- [ ] Netrunning, cyberware, gear, economy and healing.
- [x] Versioned campaign snapshot codec with checksum, log escaping and corruption rejection.\n- [x] Activity loads/saves character and campaign fields in `/.crosspoint/nightcityred.sav` on entry and after screen actions.\n- [ ] Persist complete combat round, initiative and dice state; add migration/backup handling.
- [ ] Simulator and 480×800 device interaction verification.
- [x] Successful X4 Pro firmware build on commit 1d8aaa0; artifact still needs inspection and flashing/device verification.

## Validation and safety\n\nThe host rules and campaign-save tests passed in GitHub Actions run #48 on commit `b4323a5`. The Activity overlay/integration checks passed in run #47; its X4 Pro PlatformIO build is still running. Run #49 contains the newest overlay-verification change and is queued.

The host rules tests can pass independently of the firmware build. A firmware artifact is not considered ready until the workflow confirms the app integration step, the PlatformIO x4pro build succeeds, and the resulting image is inspected. Do not flash an unverified artifact.
