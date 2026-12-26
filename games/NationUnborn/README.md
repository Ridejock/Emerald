# A Nation Unborn — M4 AI, shared resolution, and replay

Standalone tactical WEGO prototype on Emerald. This tree is **Milestone M4**:
deterministic brigade and unit AI, manual/delegated/headless controllers,
canonical state hashing, and versioned replay. There is no Emerald adapter,
UI, or rendering in M4.

Pinned Emerald engine revision: `73f500e8c4411f4d803576fa92e3549202e551fe`
(`main`, 2026-12-26, *NationUnborn M3: combat, morale, and battle outcomes (#75)*).

M3 PR #75 is already merged. Standalone configuration verification remains
documented below.

## Locked M0 decisions

1. The game lives at `games/NationUnborn/` inside `Ridejock/Emerald`.
2. M0.5 was scaffolding only. M1 added grid, content, and battle state. M2
   adds the WEGO clock, orders, movement, and fog. M3 adds combat, morale,
   and battle outcomes. M4 adds AI, shared resolution, and replay.
3. Future rendering uses batched hex sprites with polygon outlines. Rendering
   pipelines stay unchanged.
4. Emerald enhancements stay additive and reusable.
5. Names use Emerald PascalCase: `games/NationUnborn/`, `NationUnbornSim`,
   `NationUnbornAi`, `NationUnbornHeadless`, `NationUnbornTests`.
6. Approved design decisions D001–D033 stay unchanged.

**Replay requirement:** the replay format includes scenario and rules-content
hashes, in addition to schema version, rules version, scenario id, seed,
committed orders, and the final canonical hash.

## Targets

| Target | Kind | Links |
| --- | --- | --- |
| `NationUnbornSim` | static library | C++20 only |
| `NationUnbornAi` | static library | `NationUnbornSim` only |
| `NationUnbornHeadless` | CLI executable | `NationUnbornAi` + `NationUnbornSim` |
| `NationUnbornTests` | headless CTest executable | `NationUnbornAi` + `NationUnbornSim` |

`NationUnbornTests` reuses Emerald's `tests/Test.h` and `tests/TestMain.cpp` harness.
Those files include header-only `Emerald/Math`. The test and headless executables
do **not** link `SDL3` or `Emerald::Emerald`.

JSON is parsed by a minimal reader in `sim/src/`. Public headers never mention a
JSON library. Standalone configure does not fetch nlohmann/json, SDL3, Vulkan, or
shadercross.

CMake option `EMERALD_BUILD_NATION_UNBORN` defaults to `ON`. It is honoured only when
`EMERALD_BUILD_GAMES` is on. `EMERALD_BUILD_TESTS` still gates `NationUnbornTests`.

`games/NationUnborn/CMakeLists.txt` also configures as a standalone project. That path
uses the parent Emerald checkout for the test harness and header-only math includes.

## Geometry and determinism

- Axial `(q, r)`, cube `s = -q-r`.
- Neighbor order: `(1,0), (1,-1), (0,-1), (-1,0), (-1,1), (0,1)`. Direction 0 is east.
- Distance: `(abs(dq)+abs(dr)+abs(ds))/2`.
- Pointy-top layout. World `+X` right, `+Y` down.
- Front arc is facing and the two adjacent directions. Rear is the opposite
  direction. The remaining two directions are flanks.
- LOS uses cube-lerp with a documented nudge `(1e-6, 1e-6, -2e-6)` before rounding.
  Endpoints are excluded from blockers. Woods block intermediate cells. An
  intermediate cell whose elevation is strictly greater than both endpoints also
  blocks.
- Pathfinding is integer Dijkstra. Open-set order is `(cost, q, r)`. Neighbors
  expand in canonical direction order. Equal-cost arrivals keep the first parent.
- Rules and scenario hashes are FNV-1a 64-bit over a canonical field walk, not
  raw file bytes, so key order and whitespace do not change identity.
- Combat RNG is SplitMix64. Authoritative draws enumerate volleys by
  `(sourceId, targetId)` and melee pairs by `(minId, maxId)`.
- Canonical battle hash includes turn, tick, phase, seed, RNG, rules/scenario
  ids and hashes, objective, drafts, committed orders, units sorted by id,
  standing orders, brigades, events, faction event logs, and outcome.

Provisional gameplay numbers live in `content/rules/phase1_default_v1.json`.
The synthetic 24×18 battlefield lives in
`content/scenarios/synthetic_bilateral_v1.json`.
AI preset weights live in `content/ai/phase1_ai_v1.json`.

## M2 WEGO rules

- Planning drafts do not mutate unit positions. Invalid or foreign orders are
  rejected with reason codes and do not commit.
- Resolution starts only after both factions commit. A turn then runs exactly
  `ticks_per_turn` ticks (`30` in the default profile) before the next planning
  boundary, unless a terminal combat condition ends the battle sooner.
- Tick order is fixed: start/advance actions, collect movement intents from the
  tick-start snapshot, resolve conflicts, apply accepted moves, finish rotate
  and reform, recompute faction visibility, resolve simultaneous combat,
  process morale/rout/rally, evaluate battle end, emit ordered events, advance
  the tick. Units iterate by stable id. Destination groups iterate by `(q, r)`.
- Movement duration is `ceil(ticks_per_hex * destination_cost * fatigue_modifier)`
  using integer basis points. Fatigue modifier is
  `1 + floor(fatigue / fatigue_move_step) * (fatigue_move_penalty_bp / 10000)`.
- A move auto-rotates toward the next path hex before the hex-step timer starts.
- Conflict resolver: a destination occupied at tick start is refused, including
  swaps. Two or more intents for the same empty hex all wait, with one conflict
  event per destination. After `stall_after_blocks` consecutive blocks the unit
  is marked Stalled.
- Formation changes consume `reform_ticks`. Facing changes consume
  `rotate_ticks_per_step` per facing step. Deployed artillery cannot move. A
  unit has one active action; Move/Form and Fire cannot run together.
- Standing Move/Withdraw/Charge/Rally orders persist across turns until complete.
- Unfinished multi-tick actions keep their progress across tick 30 → planning →
  the next turn: movement, rotation, reform, charge windup, rally, and reload.
- Faction views include own units in full. Enemy units appear only when any
  friendly unit has observation range and LOS. Hidden enemy ids, positions,
  orders, paths, and strength are omitted. Remembered contacts age at planning
  boundaries. Path preview blocks only own units and currently visible enemies.
- Faction event logs omit unspotted enemy actions and never include hidden
  enemy strength or casualty totals. Visibility and redaction are captured when
  each event occurs.

## M3 combat, morale, and outcomes

- Direct fire uses the RulesProfile integer formula with round-half-up at the
  final loss. Range, front arc, LOS, ammo, reload, formation weapon stats,
  cover, and flank/rear modifiers all come from the rules profile.
- Reciprocal volleys and same-tick charges resolve against the post-move combat
  snapshot. Casualties applied later in the tick do not reduce a simultaneous
  return volley or charge. Intent lists are sorted by stable ids.
- One eligible volley spends one ammo and starts reload. Reload becomes eligible
  after exactly `reload_ticks` subsequent ticks. Zero ammo cannot fire.
- Charge requires adjacent line infantry, front arc, morale/cohesion minima, and
  a `charge_windup_ticks` windup. Mutual charges collapse to one pair. A unit
  cannot join two melee pairs in one tick. Charge never enters an occupied hex.
- Morale bands are Steady / Shaken / Disordered / Breaking / Routed from the
  rules profile. Cohesion collapse also routs. Routed units ignore offensive
  orders and retreat toward their own edge. Exiting counts as withdrawn.
- Rally needs `rally_ticks` without adjacent enemies or incoming fire. A routed
  unit returns only at a planning boundary with morale and cohesion at
  `rally_return_min`.
- Battle ends on army destruction, a full-turn army rout, objective hold,
  time cap, or a simultaneous draw. Morale collapse can decide a battle while
  both sides still have substantial remaining strength.
- `Battle::GetReport()` copies exact remaining strength, casualties, ammo,
  fatigue, cohesion, and morale per unit. Battle end does not clamp or reset
  those values.

## M4 AI, controllers, and replay

- `TacticalAi` plans at each planning boundary from a `PlanningContext`: own
  unit views, currently visible enemies, public terrain, objective, commander
  rating, and stance. It never reads raw enemy state or the opposing faction's
  current-turn orders.
- Two behavioral presets, `basic` and `coordinated`, share combat, resource,
  and intelligence rules. Coordinated play uses focus fire, reserve timing,
  cover preference, and flank offsets. Ratings and stance scale utility
  weights; they do not grant hidden bonuses.
- Infantry prefers column while moving and line for combat. Artillery limbers
  before relocation and deploys before firing. Breaking units withdraw. Low
  readiness rallies. Stalled units pick an alternate neighboring hex. Illegal
  candidates fall back to Hold with a reason log.
- Manual, delegated, and immediate controllers submit orders through the same
  `Battle` API. Manual and delegated controllers may override AI unit orders
  at a planning boundary. Explicit legal unit orders replace every delegated
  order for that unit. Routed units keep automatic retreat.
- Both factions plan from the same pre-turn views, then commit. Neither AI
  sees the other faction's draft.
- Replay JSON records `schema_version`, `replay_version`, rules id/version/hash,
  scenario id/hash, seed, committed order sets, and `final_hash`. Load rejects
  malformed JSON, unknown fields, incompatible versions, hash mismatches, and
  illegal committed orders. Mid-resolution full saves remain deferred.

## Headless commands

```sh
./build/nation-unborn-standalone/bin/NationUnbornHeadless \
  --scenario games/NationUnborn/content/scenarios/synthetic_bilateral_v1.json \
  --rules games/NationUnborn/content/rules/phase1_default_v1.json \
  --ai games/NationUnborn/content/ai/phase1_ai_v1.json \
  --seed 1 --preset-a basic --preset-b coordinated \
  --save-replay /tmp/nation_unborn_replay.json

./build/nation-unborn-standalone/bin/NationUnbornHeadless \
  --replay /tmp/nation_unborn_replay.json \
  --scenario games/NationUnborn/content/scenarios/synthetic_bilateral_v1.json \
  --rules games/NationUnborn/content/rules/phase1_default_v1.json

./build/nation-unborn-standalone/bin/NationUnbornHeadless --stress \
  --preset-a coordinated --preset-b coordinated
```

## Build and test

From the Emerald repository root. Linux CI builds SPIR-V only
(`-DEMERALD_SHADER_FORMATS=SPIRV`).

### Standalone zero-SDL build

```sh
cmake -S games/NationUnborn -B build/nation-unborn-standalone -G Ninja -DEMERALD_WARNINGS_AS_ERRORS=ON
cmake --build build/nation-unborn-standalone
ctest --test-dir build/nation-unborn-standalone --output-on-failure
./build/nation-unborn-standalone/bin/NationUnbornTests
```

### Option ON (default)

```sh
cmake --preset debug -DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV
cmake --build --preset debug
ctest --preset debug --output-on-failure

cmake --preset release -DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV
cmake --build --preset release
ctest --preset release --output-on-failure

./build/debug/bin/NationUnbornTests
ctest --preset debug -R NationUnbornTests --output-on-failure
```

### Option OFF

```sh
cmake --preset debug -DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV -DEMERALD_BUILD_NATION_UNBORN=OFF
cmake --build --preset debug
ctest --preset debug --output-on-failure

cmake --preset release -DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV -DEMERALD_BUILD_NATION_UNBORN=OFF
cmake --build --preset release
ctest --preset release --output-on-failure
```

With the option OFF, `NationUnbornSim`, `NationUnbornAi`, `NationUnbornHeadless`,
and `NationUnbornTests` are not generated. Graveweight and the Emerald engine
tests stay in the build. T29 records that Emerald 31 + `GraveweightTests`
regression gate.

## Layout

```
games/NationUnborn/
  CMakeLists.txt
  README.md
  content/ai/phase1_ai_v1.json
  content/rules/phase1_default_v1.json
  content/scenarios/synthetic_bilateral_v1.json
  sim/include/NationUnborn/
  sim/src/
  ai/include/NationUnborn/
  ai/src/
  headless/main.cpp
  tests/
```

## M4 verification

Recorded on Linux x86-64, Clang 18.1.3, CMake 3.28.3, Ninja, with
`-DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV`.
Base SHA: `73f500e8c4411f4d803576fa92e3549202e551fe`.

### Standalone

- Configure used no FetchContent and wrote no `_deps/` tree.
- `ctest`: **1 / 1 passed** (`NationUnbornTests`, **42 tests, 0 failed**).
- `ldd` for `NationUnbornTests` and `NationUnbornHeadless`: `libstdc++`, `libm`,
  `libgcc_s`, `libc`, loader.
- `nm -C`: no `SDL_` or `Emerald::` symbols.

### In-tree CTest

| Config | `EMERALD_BUILD_NATION_UNBORN` | CTest | Result |
| --- | --- | --- | --- |
| Debug | ON | 33 / 33 passed | Emerald 31 + Graveweight + NationUnborn |
| Release | ON | 33 / 33 passed | Emerald 31 + Graveweight + NationUnborn |
| Debug | OFF | 32 / 32 passed | Emerald 31 + Graveweight; NationUnborn absent |
| Release | OFF | 32 / 32 passed | Emerald 31 + Graveweight; NationUnborn absent |

`GraveweightTests` reported `274 tests, 0 failed`.
`NationUnbornTests` reported `42 tests, 0 failed`, covering T01–T27 except the
M5 UI/render portions of T21 and T27, plus T29, T30, M3-01 through M3-04
regression tests, the synthetic fixture, and smoke tests.

clang-format reported no diffs. clang-tidy on NationUnborn translation units
reported 0 findings.

### AI-vs-AI and stress

T24, 20 deterministic seeds, Patriot `basic` vs Crown `coordinated`: all 20
battles terminated in 2 turns by `objective_held`. Summary: Patriot 0, Crown 20,
draws 0. T24 records wins and draws; it does not require symmetry.

| Seed | Winner | Reason | Turns | Hash |
| --- | --- | --- | --- | --- |
| 1 | 2 | objective_held | 2 | 1520295ba8080097 |
| 2 | 2 | objective_held | 2 | 351ddfc79c2e81d7 |
| 3 | 2 | objective_held | 2 | 815eae744202cf88 |
| 4 | 2 | objective_held | 2 | 0bb85219cf95e783 |
| 5 | 2 | objective_held | 2 | dbc03e6a1df65103 |
| 6 | 2 | objective_held | 2 | 48b8a4db03e7aae9 |
| 7 | 2 | objective_held | 2 | 3a87bf280e7b7bc8 |
| 8 | 2 | objective_held | 2 | 012197c02597a672 |
| 9 | 2 | objective_held | 2 | 7c396a0ed146959e |
| 10 | 2 | objective_held | 2 | e2c2d5cdbaae0044 |
| 11 | 2 | objective_held | 2 | bc307bfbac8ee23e |
| 12 | 2 | objective_held | 2 | d6e18b2612f9aefa |
| 13 | 2 | objective_held | 2 | 2a4af36162aeeed3 |
| 14 | 2 | objective_held | 2 | 8bb1f204d6e4ca3c |
| 15 | 2 | objective_held | 2 | f0cbf7093bc47a56 |
| 16 | 2 | objective_held | 2 | 787034b739730320 |
| 17 | 2 | objective_held | 2 | f05912382b7432b7 |
| 18 | 2 | objective_held | 2 | 5a374630ecea42a0 |
| 19 | 2 | objective_held | 2 | 795ec393549087eb |
| 20 | 2 | objective_held | 2 | ae77523b90caf921 |

T27 headless 40-unit stress, coordinated vs coordinated, 3 turns, hash
`6ffea81562f0161d`: Debug `220 ms`, Release `37 ms`. Both are under the 5 s
Release target. Rendering frame metrics remain for M5.

Submit M4 for source and design review before starting M5. M5 adds the Emerald
adapter, UI, and rendering. T21 still needs the interactive adapter path, and
T27 still needs rendering frame metrics. T28 remains an M5 playable check.
