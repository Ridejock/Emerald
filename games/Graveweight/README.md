# Graveweight — Phase 1.8

Merchant and Smelter services on the Phase 1.5 loot floor. CMake targets are `Graveweight` /
`GraveweightTests`. Each floor is one persistent simulation.
The carry decision is the signature: valuable loot is weighed against pack space, encumbrance,
and build impact. The Start sanctuary now hosts a Merchant and a Smelter so the loop is
Explore -> Fight -> Loot -> Return -> Reinvest.

Craftsmanship (`Worn` / `Standard` / `Fine` / `Masterwork`) lives on each equipment instance.
Treasure now spans compact high-ratio valuables and bulky high-payout pieces. Chests, room
caches, and enemy death drops roll from the floor seed and a stable spawn identity, so visit
or kill order never changes the result. Cursed artifacts show benefits, drawbacks, and the
`Bound` flag before pickup, and they still activate only when equipped.

Stand next to the Merchant or Smelter and press `E` / controller interact. Those service panels
freeze the whole simulation; `Esc` / controller cancel closes them and discards paused time.
Tab inventory still keeps the dungeon running. Gold is weightless and shown on the HUD.
Treasure sells at 100% of its Phase 1.5 value, plus 50% with an equipped Greed Amulet.
Merchant stock is six equipment listings plus three Draughts, generated once per floor.
The Smelter pays `InstanceWeight * MaterialRate`, capped at 80% of the merchant purchase
price, and can cleanse a bound cursed artifact for 175 gold without unequipping it.

The boss room holds the Iron Warden on every floor until later bosses exist. The entrance is
marked, and the gate seals once the player is fully inside. The Warden sheds Heavy, then Medium,
then Light armor as its health crosses 66% and 33%, and the defeat drops a Masterwork Warhammer
and the Warden's Reliquary on the floor. Defeat unlocks the staircase in that chamber. It does
not end the floor.

Descend from the unlocked staircase with `E` / controller Interact, then confirm. Stay leaves
the floor untouched. Descend keeps equipped gear (and its craftsmanship), the worn pack and its
contents, other carried items, gold, the equipped artifact and its binding, and current health
and stamina. Abandoned packs, loose floor loot, the old layout, and the old merchant stock stay
behind. There is no free heal. Each floor seed is derived from the run seed and the 1-based floor
index, so the same run rebuilds the same floors. Enemy health and damage are not scaled.

At 0 health the run ends once, the simulation stops, open panels close, and the summary offers
Begin New Run. That start restores the existing loadout, a new seed unless one was supplied, and
empty statistics. `R` restarts the current floor without retiring the run. `N` begins a new run.

Phase 1.8 does not include crafting, scrap materials, craftsmanship improvement, dynamic
difficulty, the Hoarder, permanent unlocks, or save and resume. `F6` still opens the original
combat sandbox. `LoadDungeon(seed)` keeps the layout-only path and does not start a run. The
game boots into a run with encounters enabled.

The Phase 1 gameplay and performance baseline is tag `v0.1.0-alpha` at commit `f6adb87`. Known
limitations for that snapshot, including provisional enemy and boss AI, are in
[docs/v0.1.0-alpha-baseline.md](docs/v0.1.0-alpha-baseline.md). Historical Phase 1 ticket IDs
(`DW-P1-001` through `DW-P1-008`) and test names (`DWP100x_*`) stay unchanged.

GW-P2-001 adds a shared Utility AI + FSM foundation under `src/Sim/Ai/`. Each enemy keeps an
independent blackboard, evaluates eligible behaviors on a deterministic 10 Hz schedule, and
executes the chosen behavior at 120 Hz. Personality data stays immutable and separate from
runtime state. `F8` toggles the read-only AI Inspector; `F9` and `F10` cycle the inspected enemy.

GW-P2-002 adds shared vision, hearing, awareness, and target memory. Enemies see through a
directional cone plus close-proximity awareness, hear discrete noise events, and search a frozen
last-known position after contact is lost. Utility evaluation consumes perceived information only.
`F11` toggles the optional read-only world-space perception overlay.

GW-P2-003 adds shared combat positioning and attack selection. Engagement distances come from
each attack's hit geometry and actor radii. Enemies HoldPosition, Reposition, or CreateDistance
instead of always chasing, and attacks must pass range, alignment, stamina, and path checks
before utility scoring. Observable player recovery and stagger raise attack opportunity after a
0.20s reaction delay. The F8 inspector shows live attack scores and rejection reasons; F11 also
draws preferred ranges and candidate destinations.

GW-P2-004 adds immutable personality preferences for Skeleton, Goblin, Rat, and Iron Warden.
Utility scores are scaled by `M = 0.5 + P` after eligibility, danger uses perceived threat,
recent damage, and the enemy's own stamina, and goblins/rats can enter shared Retreat with
hysteresis. Skeletons and the Warden stay fearless. The F8 inspector reports live traits,
danger, stamina threat, retreat thresholds, and per-behavior base, modifier, and final scores.

## Build and run

From the Emerald repository root:

```sh
cmake --preset debug
cmake --build --preset debug --target Graveweight GraveweightTests
./build/debug/bin/Graveweight
./build/debug/bin/GraveweightTests
```

Headless checks also run with `ctest --preset debug -R GraveweightTests`.

## Controls

Mouse + keyboard and twin-stick share one action/aim state, so you can switch devices mid-fight.
Escape / Start opens a pause overlay with this same help.

| Action | Mouse + Keyboard | Twin-stick controller |
|---|---|---|
| Move | WASD | Left stick |
| Aim | Mouse | Right stick (falls back to move when neutral) |
| Light attack | Left click | Right trigger |
| Heavy attack | Right click | Left trigger |
| Dodge | Space | A / Cross (South) |
| Block (hold) | Shift | Y / Triangle (North) |
| Interact (chest / pickup) | E | B / Circle (East) |
| Consumable | Q | X / Square (West) |
| Drop backpack (Desperate Escape) | F | Back / Select or LB |
| Inventory | Tab | D-pad Down or RB |
| Pause | Escape | Start |

Weapon swap: `C` on keyboard or `RB` on controller. `Q` stays Draught. `1`/`2`/`3` load
Skirmisher / Adventurer / Juggernaut. `Z`/`X`/`V` toggle sword / shield / armor, `G` drops the
last item, Enter quits from pause.

Playtest keys: `N` rolls a new dungeon seed, `R` resets the current floor, `F6` toggles the
Phase 0/1.2 combat sandbox, `F7` toggles the developer minimap role reveal, and `F8` toggles
the AI Inspector (`F9` / `F10` cycle the inspected enemy), and `F11` toggles the
read-only perception overlay. Standing next
to a ground item shows its weight, gold value, g/wt ratio, craftsmanship, cursed text, and a
Before -> After carry preview. Tab / D-pad Down opens the same sacrifice preview for the
selected pack item.

## Validation scenarios

1. **Skirmisher** (`1`): Light Armor and Dagger.
2. **Adventurer** (`2`): Medium Armor, Sword, and Shield.
3. **Juggernaut** (`3`): Heavy Armor and Warhammer.

The default boot is a seeded dungeon floor. `F6` returns to the original arena encounter used by
the Phase 0–1.2 combat tests.

## Local knight animations

Approved knight animation frames stay private and uncommitted. Drop the RGBA PNGs into
`assets/local_anim/` next to the executable (or the working directory). A Release build looks
in `build/release/bin/assets/local_anim/`. Override the folder with `GRAVEWEIGHT_ANIM_DIR`.
Missing frames fall back to the existing static idle sprites, so public builds and CI stay
green without private art.

Expected filename stems:

- `knight_heavy_attack_heavy_s_00..03`
- `knight_heavy_dodge_roll_e_00..03`
- `knight_heavy_dodge_hop_e_00..02`
- `knight_heavy_dodge_braced_e_00..01`
- `knight_heavy_dodge_braced_s_00..01`
- `knight_heavy_hit_s_00..01`
- `knight_heavy_death_se_00..03`
- `knight_heavy_drop_pack_s_00..02`

Optional shield overlays: `item_shield_kite.png` or `knight_heavy_shield.png`.

In the F6 sandbox, `1` / `2` / `3` switch loadouts, pick up extra loot to reach Overloaded,
`RMB` plays the heavy attack, `Space` plays roll / hop / braced guard by weight tier, `X`
toggles the kite shield, `F` drops the pack, and `E` picks it back up. The HUD reports the
current clip, direction, frame, and whether local art or the idle fallback is drawing.

## Systems

Phase 0 is split so later work can extend the signature mechanic without rewriting the core:

- `Weight` — shared load `W = We + Wb + Wc`. Named tiers stay for HUD and combat thresholds;
  movement speed interpolates Ervin's encumbrance anchors (`E = W / C`: 1.15 / 1.00 / 0.90 /
  0.75 / 0.55 / 0.35), and accel / decel follow the same curve. Total `E` also drives stamina
  and dodge. Weapon windup / active / recovery stay on the `AttackDef`; equipped armor adds
  only a slight attack-speed penalty, while backpack weight and treasure do not rewrite swings.
- `Inventory` / backpack spec — Leather / Ironbound / Expedition / Enchanted packs with capacity,
  base weight, rat-proofing, and contents weight multiplier. Dropped packs stay in the world with
  contents intact; recovering one restores `Wb`. Light / Medium / Heavy armor are data-driven
  (weight, defense, poise, timing, knockback resist, block-chip resist). Cursed artifacts apply
  only from the dedicated Artifact slot. Equipment instances keep craftsmanship through equip,
  drop, theft, and death.
- `Loot` — physical ground items, pickup, drop, greed thresholds, and instance weight
- `LootTables` — seeded chest, room, and enemy-death rolls keyed by floor seed and spawn identity
- `Entity` — player, skeleton, and goblin share body, vitals, combat, and carry weight.
  Creature presets set capacity (Rat 5, Skeleton 20, Goblin 30, Armored Knight 60, Ogre 120)
  and `WeightTolerance` (default 1.0). Goblins steal one eligible item from an abandoned pack,
  refresh encumbrance, then flee.
- `Movement` — eight-directional acceleration and wall collision
- `Dungeon` — seeded room graph (6–8 rooms), corridors, doorways, tile queries, and wall sliding
- `Encounters` — deterministic room packs, loot caches, doorway-clear spawn validation, and
  room state (`Undiscovered` / `Discovered` / `Contested` / `Cleared`)
- `Combat` / `Attacks` — per-attack data (windup, active, recovery, damage, stamina, knockback,
  stagger). The Phase 0 sword moveset is Horizontal Slash and Overhead Slash. Stamina regen is
  20/sec after a 0.6s delay; reaching 0 enters Exhausted (no dodge or heavy, weaker block,
  light attacks still work with longer recovery). Dodge grants 0.12s i-frames, block reduces
  incoming damage by 70% for 8 stamina and guard-breaks at 0, and armor uses diminishing
  returns `defense / (defense + K)` so it never reaches 100% mitigation.
- `InputMap` — mouse cursor and right-stick aim resolve into the same `PlayerCommand`
