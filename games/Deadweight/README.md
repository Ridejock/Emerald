# Deadweight — Phase 1.2b

A single-arena prototype of Deadweight's weight-driven combat. Everything you carry makes you
stronger and heavier. This build exists to prove that Light, Heavy Armor, and Overloaded fights
feel different before rooms, loot tables, or meta-progression.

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

Weapon swap: `C` on keyboard or `RB` on controller. `Q` stays Draught, `R` stays arena reset, and
`1`/`2`/`3` stay Light / Heavy / Overloaded. `Z`/`X`/`V` toggle sword / shield / armor, `G` drops
the last item, Enter quits from pause.

Tab / D-pad Down opens the interactive inventory. The dungeon keeps running. WASD / arrows /
D-pad move the selection, Enter / A / E confirm, left/right pick Equip, Unequip, Transfer, Drop,
or Close, and mouse clicks select rows and actions. Movement and attacks are locked while the
panel is open. Taking a hit closes it.

## Validation scenarios

1. **Light** (`1`): almost nothing carried. Fast movement, long dodge, quick swings, fast stamina.
2. **Heavy Armor** (`2`): sword, shield, and heavy armor equipped. Slower committed swings, shorter
   hop, stronger block and damage reduction.
3. **Overloaded** (`3`): heavy armor plus the chest treasure. Sluggish movement, dodge becomes a
   braced guard, long recovery. `F` dumps the pack and the fight immediately lightens.

Organic play starts with the sword equipped and one draught. Shield and armor lie near spawn; the
chest is on the east wall. Goblins seek dropped treasure and slow down under the same weight tiers
as the player.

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
- `Movement` — eight-directional acceleration and arena collision
- `Combat` / `Attacks` — per-attack data (windup, active, recovery, damage, stamina, knockback,
  stagger). The Phase 0 sword moveset is Horizontal Slash and Overhead Slash. Stamina regen is
  20/sec after a 0.6s delay; reaching 0 enters Exhausted (no dodge or heavy, weaker block,
  light attacks still work with longer recovery). Dodge grants 0.12s i-frames, block reduces
  incoming damage by 70% for 8 stamina and guard-breaks at 0, and armor uses diminishing
  returns `defense / (defense + K)` so it never reaches 100% mitigation.
- `InputMap` — mouse cursor and right-stick aim resolve into the same `PlayerCommand`
