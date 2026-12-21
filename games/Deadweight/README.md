# Deadweight — Phase 1.4

Room encounters, loot placement, and multi-room emergence on the Phase 1.3 seeded dungeon.
Each floor is one persistent simulation: rooms, corridors, dropped packs, and loose items stay
in place while you walk the whole layout. Doorways stay open during combat so you can retreat,
kite, or chase a fleeing goblin. Retreating never resets enemy HP, stamina, stolen items, or
positions, and more than one room can be `Contested` at once. Enemy awareness stays local:
5-tile line of sight and 3-tile wall-blocked combat noise. Crossing a doorway does not wake a
whole room or the rest of the floor. Goblins and rats keep scavenging with the shared weight
system: stolen loot slows them, Ironbound packs stay rat-proof, and leaving the camera or
current room never despawns an enemy.

The `Start` room is a sanctuary. Hostile enemies cannot cross its entrance, attacks cannot
damage across that boundary, and retreating into `Start` does not heal the player or reset
enemy HP. Safe-room rerolling is reserved for a later phase; `N` still rolls a playtest seed
and `R` resets the current floor. The `Boss` chamber stays empty until Phase 1.7.

Phase 1.4 does not include boss combat, merchant services, randomized loot progression,
enemy reinforcements, dynamic difficulty scaling, faction warfare, dungeon rerolling, or
floor transitions. `F6` still opens the original combat sandbox for isolated mechanical tests.
`LoadDungeon(seed)` keeps the Phase 1.3 layout-only path; the game boots with encounters enabled.

## Build and run

From the Emerald repository root:

```sh
cmake --preset debug
cmake --build --preset debug --target Deadweight DeadweightTests
./build/debug/bin/Deadweight
./build/debug/bin/DeadweightTests
```

Headless checks also run with `ctest --preset debug -R DeadweightTests`.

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
Phase 0/1.2 combat sandbox, and `F7` toggles the developer minimap role reveal. By default the
minimap hides undiscovered room roles behind faint dashed gray silhouettes. Discovered Start
rooms are green, Loot rooms gold, Contested rooms crimson, and Cleared rooms slate with a white
check. Corridors are muted gray, the player is a white dot, and dropped packs stay marked. `F7`
restores the full role-colored debug map. Combat rooms use the
Bone Patrol / Rat Nest / Goblin Ambush / Mixed Patrol / Infested Guardroom / Treasure Raiders
templates. Loot rooms hold a treasure chest with the existing fixed chest contents and at most
two light guards. Opened chests stay open for the rest of the floor. Randomized loot tables and
equipment upgrades stay in Phase 1.5.

Tab / D-pad Down opens the interactive inventory. The dungeon keeps running at 50% speed. WASD /
arrows / D-pad move the selection, Enter / A / E confirm, left/right pick Equip, Unequip,
Transfer, Drop, or Close, and mouse clicks select rows and actions. Movement and attacks are
locked while the panel is open. Taking a hit closes it.

## Validation scenarios

1. **Skirmisher** (`1`): Light Armor and Dagger.
2. **Adventurer** (`2`): Medium Armor, Sword, and Shield.
3. **Juggernaut** (`3`): Heavy Armor and Warhammer.

The default boot is a seeded dungeon floor. `F6` returns to the original arena encounter used by
the Phase 0–1.2 combat tests.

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
  only from the dedicated Artifact slot.
- `Loot` — physical ground items, pickup, drop, and greed thresholds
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
