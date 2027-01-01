# Night City RED implementation status

## Implemented in the current rules branch

- Portable rules kernel with D10 skill checks, initiative, ranged DV table, weapon damage, armor SP and critical-injury trigger.
- Character and NPC stat blocks (INT, REF, DEX, TECH, COOL, WILL, LUCK, MOVE, BODY, EMP) with range validation; Activity initiative and ranged attacks now read REF/DEX/BODY from the saved stat blocks.
- Death-save resolver with cumulative penalty, natural-10 failure and BODY target; the Activity now rolls a player death save when the next player turn begins after being reduced to 0 HP.
- Critical-injury identity masks and death-save penalty state are represented in the campaign save; player and enemy injury results are recorded in combat state.
- Additional portable attack primitives exist for melee, autofire, suppressive-fire contest and explosive damage. These are not yet exposed as complete in-game actions and still require a rulebook audit.
- NCR3 campaign save codec persists character/NPC stat blocks, death-save state, critical-injury masks, combat state and PRNG state; checksum validation rejects damaged data.
- Backup recovery checks the primary save first, then falls back to a validated backup copy. A previous primary is copied to backup only when its checksum validates.
- Host tests cover rules, stat validation, injury state, NCR3 round-trip, checksum rejection and backup selection.

## UI and campaign flow update

- Added a campaign front menu with New Game, Continue, Player Card, Save Game and Load Game.
- Added a player card showing role, HP, armor, ammo, medkits, eddies, reputation, all ten attributes, key skill ranks, injury masks and death-save penalty.
- The front menu is shown on app launch; the saved gameplay screen is retained separately so Continue and Load can resume the campaign.
- Reworked the 480x800 screen layout with shorter labels, dedicated vertical spacing and bounded event-log line rendering to avoid the previous right-edge overflow and footer collision.
- Manual save uses the existing checksum-validated campaign save and backup mechanism.

## Remaining work — do not call this a complete Cyberpunk RED implementation

- Full character creation and player-facing editing of attributes/skills; the current player card is a read-only summary and role abilities are not implemented.
- Full critical-injury effects, duration, treatment, stabilization and healing. Current injury masks do not model every mechanical effect; the critical-injury tables still need verification against the supplied rulebook.
- Exact rules audit and complete UI integration for melee, autofire, suppressive fire, grenades/explosives, range modifiers, armor ablation edge cases and weapon catalogue.
- Enemy death saves and full NPC action/decision logic; currently enemy AI is a simple scripted turn.
- Netrunning, cyberware, gear, inventory, economy, role progression and campaign advancement.
- Atomic filesystem writes, migration from older save schemas, and physical device validation. Backup recovery is implemented, but two-file writes are not atomic.
- Physical button mapping and on-device 480x800 rendering/interaction have not been verified. The revised layout still requires a firmware build and device smoke test.

## Validation

- Earlier baseline run #52 passed host rules/save tests and X4 Pro firmware build, but that artifact predates the current mechanics work.
- Latest run #75 completed successfully: portable rules tests and X4 Pro firmware build both passed. The firmware artifact `night-city-red-x4pro-firmware` was uploaded (artifact ID `18341706769`; expires 2027-01-07). See https://github.com/Glc23/OA/actions/runs/52991745275.
- No physical X4 Pro device flash or hardware test has been performed.
