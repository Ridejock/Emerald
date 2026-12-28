# A Nation Unborn — M5 Emerald adapter and playable UI

Standalone tactical WEGO prototype on Emerald. This tree is **Milestone M5**:
the Emerald adapter, battlefield visualization, player controls, order
planning, WEGO resolution, and readable unit-state information.

M5 baseline (M4 squash-merge on `main`):
`0b31a08c6c66e4ddf463f58b2334ae2859bcced3`
(*NationUnborn M4: AI, shared resolution, and replay (#76)*).

Pinned Emerald engine revision for this milestone is that same M4 merge.
Emerald changes in M5 are additive: `Ui::IsPointerOver` and
`Camera2D::ZoomAtScreenPoint`. Rendering pipelines are unchanged.

## Locked M0 decisions

1. The game lives at `games/NationUnborn/` inside `Ridejock/Emerald`.
2. M0.5 was scaffolding only. M1 added grid, content, and battle state. M2
   adds the WEGO clock, orders, movement, and fog. M3 adds combat, morale,
   and battle outcomes. M4 adds AI, shared resolution, and replay. M5 adds
   the Emerald adapter and playable UI.
3. Rendering uses batched hex sprites with polygon outlines. Rendering
   pipelines stay unchanged.
4. Emerald enhancements stay additive and reusable.
5. Names use Emerald PascalCase: `games/NationUnborn/`, `NationUnbornSim`,
   `NationUnbornAi`, `NationUnbornHeadless`, `NationUnborn`, `NationUnbornTests`.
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
| `NationUnborn` | playable executable | `NationUnbornAi` + `NationUnbornSim` + `Emerald::Emerald` |

`NationUnbornTests` reuses Emerald's `tests/Test.h` and `tests/TestMain.cpp` harness.
Those files include header-only `Emerald/Math`. The test and headless executables
do **not** link `SDL3` or `Emerald::Emerald`. Only the `NationUnborn` adapter
links Emerald and SDL.

JSON is parsed by a minimal reader in `sim/src/`. Public headers never mention a
JSON library. Standalone configure does not fetch nlohmann/json, SDL3, Vulkan, or
shadercross, and it does not build the `NationUnborn` windowed executable.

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
The M5 playtesting fixture is
`content/scenarios/synthetic_bilateral_playtest_v1.json`.
M4 verification tables are preserved in `docs/m4-verification.md`.
The UI typeface is Liberation Sans, redistributed under the SIL Open Font
License 1.1 in `assets/fonts/LiberationSans-OFL.txt`.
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
  readiness rallies. Units claim distinct destinations and supporting hexes.
  Hold-reserve brigades keep their current hexes. Stalled units keep stall
  state across planning boundaries and reroute. Illegal candidates fall back
  to Hold with a reason log.
- Manual, delegated, and immediate controllers submit orders through the same
  `Battle` API. Manual brigade objectives are applied before subordinate unit
  orders are generated. Explicit legal regiment orders still override AI unit
  orders. Changing an unfinished move, form, or charge starts the new order
  instead of continuing the obsolete destination or target. Routed units keep
  automatic retreat. Explicit brigade withdrawal suppresses autonomous fire
  and charges and issues `Withdraw` orders. Deployed artillery queues
  `Form(Limbered)` before `Withdraw`. Reserve units may fire in
  self-defense and do not initiate charges.
- Both factions plan from the same pre-turn views, then commit. Neither AI
  sees the other faction's draft.
- Replay JSON records `schema_version`, `replay_version`, rules id/version/hash,
  scenario id/hash, seed, committed order sets, and `final_hash`. Load rejects
  malformed JSON, unknown fields, incompatible versions, hash mismatches,
  illegal committed orders, and incomplete or duplicate faction turns.
  Mid-resolution full saves remain deferred.
- Default objective hold remains `2` turns in rules and the synthetic scenario.
  `--hold-turns 4` remains a provisional investigation override and is not the
  branch default.

## M5 adapter, UI, and playtesting fixture

- The playable target is `NationUnborn`. `BattleSession` is the zero-SDL
  interactive adapter path used by the UI and by T21. Rendering reads faction
  views and never mutates battle state.
- Default launch uses the playtesting fixture. That fixture is the synthetic
  bilateral map with a **provisional four-turn objective hold**. The global
  rules default and `synthetic_bilateral_v1` stay at two turns. When a loaded
  scenario's hold differs from the rules profile, the session copies the
  scenario hold onto the rules used for that battle and recomputes the rules
  hash so replays of the playtesting fixture reproduce the same rules.
- `--synthetic` starts the original two-turn fixture.
- The player can start as Patriot or Crown, plan with mouse and keyboard, and
  finish a battle. Manual control still delegates unordered units through the
  same AI. Delegated control accepts explicit overrides at the planning
  boundary.
- The battle screen uses a top bar, left brigade sidebar, clipped central
  battlefield, right regiment sidebar, bottom battle log, and a separate
  Commit Turn panel. The UI font is Liberation Sans.
- Controls: left-click select, right-click contextual move/fire/charge,
  mouse-wheel zoom toward the cursor, middle-drag or WASD pan, Esc cancel,
  Space commit (second press confirms when no explicit orders are set),
  F facing preview, G grid, C counters, M morale indicators. Explicit Move,
  Fire, and Charge targeting sit beside Hold, Hold Fire, Formation, Rally,
  and Withdraw. Units may queue up to `max_actions_per_unit` legal actions.
  A rejected replacement leaves the previous queue unchanged.
- Friendly counters show the authoritative simulation morale band during
  planning and resolution. Steady is a green horizontal line, Shaken is a
  yellow `!`, Disordered is an orange `!!`, Breaking is a red `!!!`, and
  Routed is a gray retreat arrow. The badge sits on the right side of its
  own counter, with the formation cross kept to the left, so crowded units
  do not cover neighboring strength, formation, facing, or other badges.
  Badge size stays readable at the default battlefield zoom. Enemy counters
  never show morale. Significant friendly band changes are highlighted in
  the battle log after each resolution tick, including immediate resolution
  and loaded replays. Morale thresholds, recovery, and combat rules are
  unchanged.
- Queued movement treats `(0,0)` as a legal destination. Predicted hexes
  and generated paths use that origin as a real destination. Withdraw
  without a destination still means the nearest retreat edge.
- Placeholder art is generated at runtime: a pointy-top hex fill sprite plus
  `DrawPolygon` outlines, rectangular faction counters, terrain marks, a
  dashed path preview, and a prominent objective hold marker. No PNG files
  are committed.
- Animation advances one simulation tick at a time. Render speed may change
  playback delay; it does not skip ticks or change hashes.

## Playable launch

From the Emerald repository root after an in-tree build.

### Linux

```sh
./build/debug/bin/NationUnborn
./build/debug/bin/NationUnborn --side patriot
./build/debug/bin/NationUnborn --side crown --delegated
./build/debug/bin/NationUnborn --synthetic --side patriot
./build/debug/bin/NationUnborn --side patriot --width 1920 --height 1080
./build/release/bin/NationUnborn --side patriot --metrics --metrics-out /tmp/anu_metrics.txt --frames 180
./build/debug/bin/NationUnborn --auto-complete --side patriot --save-replay /tmp/anu_playtest.json --frames 30
```

### Windows

Use a 64-bit Developer PowerShell. From a Visual Studio install, launch it
with:

```powershell
& "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64
```

Then, from the repository root:

```powershell
cmake --preset debug -DEMERALD_WARNINGS_AS_ERRORS=ON
cmake --build --preset debug
.\build\debug\bin\NationUnborn.exe
.\build\debug\bin\NationUnborn.exe --side patriot
.\build\debug\bin\NationUnborn.exe --side crown --delegated
.\build\debug\bin\NationUnborn.exe --side patriot --width 1920 --height 1080

cmake --preset release -DEMERALD_WARNINGS_AS_ERRORS=ON
cmake --build --preset release
.\build\release\bin\NationUnborn.exe --side patriot
```

Ninja presets on Windows use the same `build/<preset>/bin/NationUnborn.exe`
layout when configured with `-G Ninja`. Press `M` during battle to toggle
friendly morale indicators.

### T27 rendering metrics on the RTX 4050 laptop

Formal T27 rendering numbers still need to be recorded on the Game
Director's Windows laptop. This Linux agent measured llvmpipe only. A
previous Windows x64 Release smoke run of `9fdd305` on that laptop used
Direct3D12 and showed roughly `6.9 ms` median frame time; that smoke run
was not a formal T27 measurement.

In the same 64-bit Developer PowerShell, after a Release build:

```powershell
.\build\release\bin\NationUnborn.exe --side patriot --metrics --metrics-out $env:TEMP\anu_t27_metrics.txt --frames 180
Get-Content $env:TEMP\anu_t27_metrics.txt
```

Record the printed `p50_ms` and `p95_ms`, the GPU backend from the Emerald
log, and whether the run used the playtesting fixture. Repeat at 1920×1080
if that is the Director's normal review resolution:

```powershell
.\build\release\bin\NationUnborn.exe --side patriot --width 1920 --height 1080 --metrics --metrics-out $env:TEMP\anu_t27_metrics_1920.txt --frames 180
```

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

./build/nation-unborn-standalone/bin/NationUnbornHeadless \
  --scenario games/NationUnborn/content/scenarios/synthetic_bilateral_playtest_v1.json \
  --rules games/NationUnborn/content/rules/phase1_default_v1.json \
  --seed 1 --preset-a basic --preset-b coordinated \
  --save-replay /tmp/nation_unborn_playtest_replay.json

./build/nation-unborn-standalone/bin/NationUnbornHeadless \
  --replay /tmp/nation_unborn_playtest_replay.json \
  --scenario games/NationUnborn/content/scenarios/synthetic_bilateral_playtest_v1.json \
  --rules games/NationUnborn/content/rules/phase1_default_v1.json

./build/nation-unborn-standalone/bin/NationUnbornHeadless --stress \
  --preset-a coordinated --preset-b coordinated

./build/nation-unborn-standalone/bin/NationUnbornHeadless --matrix --hold-turns 2
./build/nation-unborn-standalone/bin/NationUnbornHeadless --matrix --hold-turns 4
```

Headless replay of the playtesting fixture applies the scenario's four-turn
hold to the loaded rules before hash checks, matching the adapter.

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

Windows standalone:

```bat
cmake -S games/NationUnborn -B build/nation-unborn-standalone -DEMERALD_WARNINGS_AS_ERRORS=ON
cmake --build build/nation-unborn-standalone --config Release
ctest --test-dir build/nation-unborn-standalone -C Release --output-on-failure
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

Windows in-tree:

```bat
cmake --preset debug -DEMERALD_WARNINGS_AS_ERRORS=ON
cmake --build --preset debug
ctest --preset debug --output-on-failure

cmake --preset release -DEMERALD_WARNINGS_AS_ERRORS=ON
cmake --build --preset release
ctest --preset release --output-on-failure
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
`NationUnborn`, and `NationUnbornTests` are not generated. Graveweight and the
Emerald engine tests stay in the build. T29 records that Emerald 31 +
`GraveweightTests` regression gate.

## Layout

```
games/NationUnborn/
  CMakeLists.txt
  README.md
  content/ai/phase1_ai_v1.json
  content/rules/phase1_default_v1.json
  content/scenarios/synthetic_bilateral_v1.json
  content/scenarios/synthetic_bilateral_playtest_v1.json
  assets/fonts/LiberationSans-Regular.ttf
  assets/fonts/LiberationSans-OFL.txt
  docs/m4-verification.md
  sim/include/NationUnborn/
  sim/src/
  ai/include/NationUnborn/
  ai/src/
  headless/main.cpp
  app/
  tests/
```

## M5 verification

Recorded on Linux x86-64, Clang 18.1.3, CMake 3.28.3, Ninja, with
`-DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV`.
M5 baseline SHA: `0b31a08c6c66e4ddf463f58b2334ae2859bcced3`.
GPU for screenshots and frame metrics: llvmpipe (LLVM 20.1.2), 1280×720,
Vulkan. This is not the RTX 4050 laptop target.

### Standalone

- Configure used no FetchContent and wrote no `_deps/` tree.
- `ctest`: **1 / 1 passed** (`NationUnbornTests`, **59 tests, 0 failed**).
- Standalone ASan/UBSan (`g++`, `-fsanitize=address,undefined`): **59 tests, 0 failed**.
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
`NationUnbornTests` reported `59 tests, 0 failed`.

clang-format reported no diffs on the M5 sources. clang-tidy on the changed
NationUnborn translation units reported 0 remaining findings. In-tree ASan and
ASan+UBSan ran `NationUnbornTests` with **59 tests, 0 failed**. Planning and
resolution, and morale-demo UI paths under ASan completed with no
heap-use-after-free. Friendly morale-band log lines match across tick
resolution, immediate resolution, and loaded replays.

### Automated vs human checks

| ID | Automated result | Human playtesting |
| --- | --- | --- |
| T21 | Adapter committed-trace hash matches headless. The multi-turn adapter sequence asserts a formation change and a combat event, then matches the headless committed-trace hash. Limber-then-move and two consecutive moves execute from predicted state. The origin test queues a move to `(0,0)` then `(1,0)` and verifies the unit occupies `(0,0)` before reaching `(1,0)`. Existing manual/delegated/headless controller hashes still match. | Hands-on confirmation that interactive orders feel the same as the adapter path. |
| T27 | Headless 40-unit Release `95 ms`, hash `5a36d06b2a5fa4b9`. Rendered playtest fixture, 180 frames: p50 `20.82 ms`, p95 `24.35 ms` on llvmpipe. | Formal frame timing on the Director's RTX 4050 laptop is still outstanding. The earlier Direct3D12 smoke run of about `6.9 ms` median was informal. |
| T28 | Delegated playtest battles finished as Patriot (`5152d33ea79e3930`, `time_cap_strength`) and Crown (`0fd8e9e75f2320d4`, `objective_held`). | Initial Director feedback is positive. The notes do not record which factions were completed or whether a human finished a full battle. |

Playtesting-fixture replay reproduced the four-turn hold and the same final
hash. Default synthetic hold remains 2 turns. T24 seed 1 hash remains
`721e6445e67e9375`.

### Known issues

- Placeholder geometry, not final artwork.
- Conservative collision resolver still produces stalls at chokepoints.
- Windows Visual Studio configure was not re-run on this Linux agent.
- Formal T27 rendering metrics on the RTX 4050 laptop are still outstanding.
- Human T28 acceptance is incomplete: faction coverage and full-battle
  completion by a human are not recorded.

## T28 human playtesting checklist

Automated T28 only proves that a delegated session can finish the playtesting
fixture as Patriot and as Crown. Initial Game Director feedback after
`9fdd305` reported that WEGO resolution is satisfying, tactical AI feels
competent, controls become intuitive after a learning curve, battle pacing
feels good though slightly short, morale was hard to read without selecting
individual regiments, and the game is beginning to develop a one-more-turn
feeling. That feedback does not specify which factions were played or whether
a full battle was completed by a human.

The Game Director and Lead Designer still need to complete a hands-on battle
as each faction and confirm:

- selection, pan, zoom, order cancellation, and commit
- grid, facing, counter, and morale-indicator toggles
- readable strength, ammo, reload, morale, cohesion, fatigue, stall, and rout
- friendly morale badges during planning and resolution, without hidden-enemy
  morale
- path preview without hidden-enemy leaks, including a move to `(0,0)`
- after-action report after the battle ends
- a completed battle as Patriot and as Crown

Keep the M5 pull request in draft until that human acceptance and Lead
Designer sign-off.

## Deferred design items

These remain deferred. They are not implemented in M5, and they do not change
the global default objective hold of `2` turns.

- Commander-dependent rallying and regrouping effectiveness.
- Soldier experience, morale, and fatigue modifiers to recovery.
- Additional AI balancing and movement congestion improvements.
- Battle duration tuning.
- Tutorials and contextual guidance.
- Historical artwork, animation, audio, and further interface polish.
- Carry remaining movement congestion forward as an AI tuning item.
- Investigate why Basic defeated Coordinated in mixed-preset battles under the
  four-turn hold.
- Isolate reserve deployment, cover preference, formation changes, and
  focus-fire policies individually during subsequent AI tuning.
- Do not introduce artificial difficulty bonuses, intelligence advantages, or
  forced win-rate targets.

Submit M5 for source and design review before starting M6. M6 is verification
and handoff, not additional gameplay scope.
