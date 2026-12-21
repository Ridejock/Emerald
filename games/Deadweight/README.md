# Deadweight — Phase 1.6

Merchant and Smelter services on the Phase 1.5 loot floor. The public title is **Graveweight**;
internal targets stay `Deadweight` / `DeadweightTests`. Each floor is one persistent simulation.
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

The first floor's boss room holds the Iron Warden. The entrance is marked, and the gate seals
once the player is fully inside. The Warden sheds Heavy, then Medium, then Light armor as its
health crosses 66% and 33%, and the defeat drops a Masterwork Warhammer and the Warden's Reliquary
on the floor.

Phase 1.6 does not include crafting, scrap materials, craftsmanship improvement, dynamic
difficulty, floor transitions, or safe-room dungeon rerolling. `F6` still opens the original
combat sandbox. `LoadDungeon(seed)` keeps the Phase 1.3 layout-only path; the game boots with
encounters enabled.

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
Phase 0/1.2 combat sandbox, and `F7` toggles the developer minimap role reveal. Standing next
to a ground item shows its weight, gold value, g/wt ratio, craftsmanship, cursed text, and a
Before -> After carry preview. Tab / D-pad Down opens the same sacrifice preview for the
selected pack item.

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
