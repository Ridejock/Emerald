# A Nation Unborn — M2 WEGO clock, orders, movement, and fog

Standalone tactical WEGO prototype on Emerald. This tree is **Milestone M2**:
the planning/commit/resolve clock, order validation, simultaneous movement,
formation and facing timers, and faction-limited views. There is no combat
resolution, AI, UI, or rendering in M2.

Pinned Emerald engine revision: `418918875607a44ec45b029c4c709c6ec70cd0d2`
(`main`, 2026-12-26, *NationUnborn M1: hex grid, content validation, and battle state. (#73)*).

M1 PR #73 is already merged. Standalone configuration verification remains
documented below.

## Locked M0 decisions

1. The game lives at `games/NationUnborn/` inside `Ridejock/Emerald`.
2. M0.5 was scaffolding only. M1 added grid, content, and battle state. M2
   adds the WEGO clock, orders, movement, and fog.
3. Future rendering uses batched hex sprites with polygon outlines. Rendering
   pipelines stay unchanged.
4. Emerald enhancements stay additive and reusable.
5. Names use Emerald PascalCase: `games/NationUnborn/`, `NationUnbornSim`,
   `NationUnbornTests`.
6. Approved design decisions D001–D033 stay unchanged.

**M1+ replay requirement:** the replay format must include scenario and
rules-content hashes, in addition to schema version, rules version, scenario id,
seed, and committed orders. M1 computes and exposes those hashes on loaded
rules, scenarios, and initial battle state.

## Targets

| Target | Kind | Links |
| --- | --- | --- |
| `NationUnbornSim` | static library | C++20 only |
| `NationUnbornTests` | headless CTest executable | `NationUnbornSim` only |

`NationUnbornTests` reuses Emerald's `tests/Test.h` and `tests/TestMain.cpp` harness.
Those files include header-only `Emerald/Math`. The test executable does **not** link
`SDL3` or `Emerald::Emerald`.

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

Provisional gameplay numbers live in `content/rules/phase1_default_v1.json`.
The synthetic 24×18 battlefield lives in
`content/scenarios/synthetic_bilateral_v1.json`.

## M2 WEGO rules

- Planning drafts do not mutate unit positions. Invalid or foreign orders are
  rejected with reason codes and do not commit.
- Resolution starts only after both factions commit. A turn then runs exactly
  `ticks_per_turn` ticks (`30` in the default profile) before the next planning
  boundary. M2 has no terminal combat conditions.
- Tick order is fixed: start/advance actions, collect movement intents from the
  tick-start snapshot, resolve conflicts, apply accepted moves, finish rotate
  and reform, recompute faction visibility, emit ordered events, advance the
  tick. Units iterate by stable id. Destination groups iterate by `(q, r)`.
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
- Fire, Charge, and Rally may be submitted and occupy the action slot. M2 does
  not resolve volleys, casualties, morale, routs, or rally recovery.
- Standing Move/Withdraw orders persist across turns until complete. Otherwise
  the unit stands on Hold.
- Faction views include own units in full. Enemy units appear only when any
  friendly unit has observation range and LOS. Hidden enemy ids, positions,
  orders, paths, and strength are omitted. Remembered contacts age at planning
  boundaries. Path preview blocks only own units and currently visible enemies.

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

With the option OFF, `NationUnbornSim` and `NationUnbornTests` are not generated.
Graveweight and the Emerald engine tests stay in the build.

## M2 verification

Recorded on Linux x86-64, GCC 13.3.0, CMake 3.28.3, Ninja, with
`-DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV`.
Base SHA: `418918875607a44ec45b029c4c709c6ec70cd0d2`.

### Standalone

- Configure used no FetchContent and wrote no `_deps/` tree.
- `ctest`: **1 / 1 passed** (`NationUnbornTests`, **15 tests, 0 failed**).
- `ldd`: `libstdc++`, `libm`, `libgcc_s`, `libc`, loader.
- `nm -C`: no `SDL_` or `Emerald::` symbols.
- Link line: `NationUnbornTests` objects plus `libNationUnbornSim.a` only.
- Standalone Release also configured, built, and passed with no `_deps/`.

### In-tree CTest

| Config | `EMERALD_BUILD_NATION_UNBORN` | CTest | Result |
| --- | --- | --- | --- |
| Debug | ON | 33 / 33 passed | Emerald 31 + Graveweight + NationUnborn |
| Release | ON | 33 / 33 passed | Emerald 31 + Graveweight + NationUnborn |
| Debug | OFF | 32 / 32 passed | Emerald 31 + Graveweight; NationUnborn absent from CTest |
| Release | OFF | 32 / 32 passed | Emerald 31 + Graveweight; NationUnborn absent from CTest |

`GraveweightTests` reported `274 tests, 0 failed`.
`NationUnbornTests` reported `15 tests, 0 failed`:

- `T01_AxialNeighborsAndDistance`
- `T02_HexWorldRoundTripAndPick`
- `T03_WeightedPathsAndDeterministicTies`
- `T04_InvalidScenarioFailsValidation`
- `T05_PlanningDraftsDoNotMutateAndRejectIllegalOrders`
- `T06_ResolutionWaitsForBothCommitsAndRunsThirtyTicks`
- `T07_MoveDurationMatchesFormationTerrainAndFatigue`
- `T08_MovementConflictsWaitAndNeverDoubleOccupy`
- `T09_FormationFacingConsumeTicksAndBlockIncompatibleActions`
- `T18_FogViewOmitsHiddenEnemiesAndDoesNotLeakPaths`
- `T29_EmeraldGraveweightRegressionGate`
- `T30_HeadlessHasNoSdlDependency`
- `SyntheticBattlefieldFixtureLoads`
- `NationUnbornSimSmoke`
- `NationUnbornSimLinksWithoutGraphics`

T29's actual regression evidence is the Emerald 31 + `GraveweightTests` CTest
run above. The named test records that gate and checks the README commands.

In-tree Debug `ldd` of `NationUnbornTests` showed no SDL library. `nm -C` reported
no `SDL_` or `Emerald::` symbols. Debug `GraveweightTests` contained 5451 `SDL_`
symbols as the contrast case.

`clang-format` matches `.clang-format`. `clang-tidy` on the NationUnbornSim
translation units reported no findings.

Visual Studio generator is not available on this Linux host. Windows CI already
configures with the Visual Studio x64 generator.

## Layout

```
games/NationUnborn/
  CMakeLists.txt
  README.md
  content/rules/phase1_default_v1.json
  content/scenarios/synthetic_bilateral_v1.json
  sim/include/NationUnborn/
  sim/src/
  tests/
```

Submit M2 for review before starting M3. M3 adds combat, morale, and battle
outcome.
