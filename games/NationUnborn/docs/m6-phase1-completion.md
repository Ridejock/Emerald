# A Nation Unborn — Phase 1 M6 completion report

Milestone M6 is verification and handoff. This report records the Phase 1
audit against the approved Technical Specification and GDD decisions
D001–D033. M6 introduces no gameplay mechanics, balance changes, or campaign
systems.

Submit this handoff for final Lead Designer review before Phase 2.

## Build identity

| Item | Value |
| --- | --- |
| M6 baseline / engine commit | `0c7530b40cc4f6746c82bdea2abffc31b7125c70` |
| Baseline subject | NationUnborn M5: Emerald adapter and playable UI (#77) |
| M5 measurement head | `2be91ea0e82c43237a6fa5a5fd9ae6b2089f1188` |
| Phase 1 engine parent | `32ff4054ba5e3cb5181413903f40a0bac1b6ed63` |
| Rules | `phase1_default_v1` / `1.0.0`, content hash `98c2635b2729d971` |
| Default scenario | `synthetic_bilateral_v1`, seed `1`, hold `2`, hash `1f98f98078319d95` |
| Playtesting scenario | `synthetic_bilateral_playtest_v1`, seed `1`, hold `4` |
| Replay schema | `schema_version` 1, `replay_version` 1 |

The M6 documentation commit is the handoff revision on top of that baseline.
Gameplay, AI, content, and engine sources are unchanged from the baseline.

## Machine and toolchain

M6 verification on this Linux agent:

| Item | Value |
| --- | --- |
| OS | Linux 6.12.120+, x86-64, KVM guest |
| CPU | Intel Xeon Processor, 4 cores |
| RAM | 15 GiB visible to the guest |
| Compiler | Clang 18.1.3 |
| CMake | 3.28.3 |
| Generator | Ninja 1.11.1 |
| Flags | `-DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV` |
| GPU for rendered runs | llvmpipe (LLVM 20.1.2), Vulkan, X11 |

This Linux GPU is not the RTX 4050 laptop target. Windows MSVC configure was
not re-run on this agent.

Windows T27 GPU numbers below were recorded from the M5 completion run on
Ervin's main PC.

## Commands executed

Standalone Debug, from the Emerald repository root:

```sh
cmake -S games/NationUnborn -B build/nation-unborn-standalone -G Ninja -DEMERALD_WARNINGS_AS_ERRORS=ON
cmake --build build/nation-unborn-standalone
ctest --test-dir build/nation-unborn-standalone --output-on-failure
./build/nation-unborn-standalone/bin/NationUnbornTests
```

Standalone Release, used for the headless T27 timing:

```sh
cmake -S games/NationUnborn -B build/nation-unborn-standalone-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DEMERALD_WARNINGS_AS_ERRORS=ON
cmake --build build/nation-unborn-standalone-release
./build/nation-unborn-standalone-release/bin/NationUnbornTests
```

In-tree Debug and Release, NationUnborn ON:

```sh
cmake --preset debug -DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV
cmake --build --preset debug
ctest --preset debug --output-on-failure
./build/debug/bin/NationUnbornTests
ctest --preset debug -R NationUnbornTests --output-on-failure

cmake --preset release -DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV
cmake --build --preset release
ctest --preset release --output-on-failure
./build/release/bin/NationUnbornTests
```

In-tree option OFF:

```sh
cmake --preset debug -DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV -DEMERALD_BUILD_NATION_UNBORN=OFF
cmake --build --preset debug
ctest --preset debug --output-on-failure

cmake --preset release -DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV -DEMERALD_BUILD_NATION_UNBORN=OFF
cmake --build --preset release
ctest --preset release --output-on-failure
```

Headless fixtures:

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

Playable smoke launch:

```sh
./build/debug/bin/NationUnborn --auto-complete --side patriot --save-replay /tmp/anu_playtest.json --frames 30
```

Windows commands remain in `games/NationUnborn/README.md`. They were not
re-run on this Linux agent.

## Pass / fail / skipped / manual counts

No test count in this report is estimated. Each number is the printed result
of the named executable or CTest run.

| Suite | Result |
| --- | --- |
| Standalone Debug CTest | 1 / 1 passed |
| Standalone Debug `NationUnbornTests` | 59 tests, 0 failed, 0 skipped |
| Standalone Release `NationUnbornTests` | 59 tests, 0 failed, 0 skipped |
| In-tree Debug CTest, NationUnborn ON | 33 / 33 passed |
| In-tree Release CTest, NationUnborn ON | 33 / 33 passed |
| In-tree Debug `NationUnbornTests` | 59 tests, 0 failed, 0 skipped |
| In-tree Release `NationUnbornTests` | 59 tests, 0 failed, 0 skipped |
| In-tree Debug CTest, NationUnborn OFF | 32 / 32 passed |
| In-tree Release CTest, NationUnborn OFF | 32 / 32 passed |
| `GraveweightTests` Debug and Release | 274 tests, 0 failed, 0 skipped |
| Emerald engine CTest executables | 31 / 31 passed in each ON and OFF run |

`NationUnbornTests` contains 59 registered tests. T01–T27, T29, and T30 are
automated passes. T28 has an automated delegated-completion check and a
separate human acceptance check. The human check is pending.

| Count class | T01–T30 |
| --- | --- |
| Automated pass | T01–T27, T29, T30, plus the automated T28 delegated finish |
| Automated fail | 0 |
| Skipped | 0 |
| Manual / pending | T28 human acceptance; Director qualitative checklist |

## T01–T30 evidence

| ID | Evidence | Result |
| --- | --- | --- |
| T01 | `T01_AxialNeighborsAndDistance` | Pass |
| T02 | `T02_HexWorldRoundTripAndPick` | Pass |
| T03 | `T03_WeightedPathsAndDeterministicTies` | Pass |
| T04 | `T04_InvalidScenarioFailsValidation` | Pass |
| T05 | `T05_PlanningDraftsDoNotMutateAndRejectIllegalOrders` | Pass |
| T06 | `T06_ResolutionWaitsForBothCommitsAndRunsThirtyTicks` | Pass |
| T07 | `T07_MoveDurationMatchesFormationTerrainAndFatigue` | Pass |
| T08 | `T08_MovementConflictsWaitAndNeverDoubleOccupy` | Pass |
| T09 | `T09_FormationFacingConsumeTicksAndBlockIncompatibleActions` | Pass |
| T10 | `T10_FireRangeLosArcAndFormationRestrictions` | Pass |
| T11 | `T11_AmmoReloadExactBoundaryAndNoDoubleFire` | Pass |
| T12 | `T12_SeededVolleyNumbersAndClamps` | Pass |
| T13 | `T13_SimultaneousReciprocalVolleysAndOrderIndependence` | Pass |
| T14 | `T14_ChargeWindupEligibilityAndMutualDedup` | Pass |
| T15 | `T15_MoraleBandsRoutOverrideRetreatAndWithdraw` | Pass |
| T16 | `T16_FatigueRallyAndPressureRules` | Pass |
| T17 | `T17_DelegationOverrideAndRoutedCommandScope` | Pass |
| T18 | `T18_FogViewOmitsHiddenEnemiesAndDoesNotLeakPaths`, `T18_AiUsesOnlyAllowedFactionView` | Pass |
| T19 | `T19_ObjectiveHoldRoutDefeatDrawAndTimeCap` | Pass |
| T20 | `T20_RepeatedOrderTraceKeepsIdenticalHashAndEvents` | Pass |
| T21 | `T21_ManualDelegatedAndHeadlessCommittedTraceHashesMatch`, `T21_InteractiveAdapterCommittedTraceMatchesHeadless`, `T21_AdapterMultiTurnMoveAndCombatSequence` | Pass |
| T22 | `T22_ReorderedConstructionAndCommandsKeepCanonicalResult` | Pass |
| T23 | `T23_ReplaySaveLoadAndRejectIncompatibleData` | Pass |
| T24 | `T24_AiVsAiTwentySeedsTerminateCleanly` | Pass |
| T25 | `T25_DelegationRejectsHiddenTargetsAndDoesNotDuplicateOverrides` | Pass |
| T26 | `T26_LedgerAmmoAndLiveEventIds` | Pass |
| T27 | `T27_HeadlessFortyUnitStressRuntime` plus recorded GPU metrics | Headless pass; GPU numbers recorded |
| T28 | `T28_AutomatedBothFactionsCanFinishPlaytestBattle` | Automated pass; **PENDING HUMAN ACCEPTANCE** |
| T29 | `T29_EmeraldGraveweightRegressionGate` plus Emerald and Graveweight CTest | Pass |
| T30 | `T30_HeadlessHasNoSdlDependency`, `ldd`/`nm`, README commands | Pass |

Supporting tests that are not T-ids: `SyntheticBattlefieldFixtureLoads`,
`NationUnbornSimSmoke`, `NationUnbornSimLinksWithoutGraphics`, M3-01 through
M3-04, M4-01 through M4-03, M4-06, and the M5 adapter/playtest tests,
including `M5_PlaytestFixtureUsesFourTurnHoldAndDefaultStaysTwo`.

## Milestone gates M0–M6

| Gate | Evidence | Status |
| --- | --- | --- |
| M0 | Zero-SDL sim, repository layout, baseline tests | Complete |
| M1 | Synthetic fixture, grid/path tests, validated rules | Complete |
| M2 | Dual commit, 30-tick turns, movement and fog tests | Complete |
| M3 | Combat, morale, objective, reconciled after-action counts | Complete |
| M4 | AI-vs-AI end, delegation, shared hashes | Complete |
| M5 | Playable adapter, either faction automated finish | Complete for automation; human T28 still pending |
| M6 | This report, hashes, regression, benchmarks, known issues | Submitted for Lead Designer review |

## Deterministic replays (T20–T23)

Fixture: `synthetic_bilateral_v1`, rules `phase1_default_v1`, seed `1`.

### T20 — 100 repeats

Orders: Patriot unit 102 moves to `(4,8)`; Crown unit 202 moves to `(19,8)`.
One committed turn, then resolution to the next planning boundary.

- Canonical hash: `a143537842141438`
- Event count: 110
- 100 repeats: identical hash and event list
- After-action ledger reconciled: yes

### T21 — interactive / delegated / headless parity

Hold trace: units 101–105 and 201–205 Hold for turn 0.

- Manual committed-trace hash: `bd8bbb51f5496ec2`
- Delegated committed-trace hash: `bd8bbb51f5496ec2`
- Headless committed-trace hash: `bd8bbb51f5496ec2`

Observed delegation versus immediate AI, presets basic / coordinated:

- Observed hash: `721e6445e67e9375`
- Immediate hash: `721e6445e67e9375`

The M5 adapter tests also match the headless committed-trace hash, including
the multi-turn move and combat sequence.

### T22 — construction and command permutation

Orders: Patriot 101 moves to `(3,6)` and 102 Holds; Crown 201 Holds and 202
moves to `(20,8)`. The second run reverses unit construction order, command
order, and commit order.

- First hash: `8602ff27ff63f3d4`
- Reversed hash: `8602ff27ff63f3d4`

### T23 — save / reload / version rejection

Orders: Patriot 102 moves to `(5,8)`; Crown 201 Holds.

- Live hash: `740fd8c4b4fe710e`
- Replay hash: `740fd8c4b4fe710e`
- Clean-process headless replay of the T23 file printed `replay hash 740fd8c4b4fe710e`
- `replay_version` 99 rejected
- Malformed JSON, missing fields, rules-hash mismatch, and incomplete faction
  turns rejected

Default AI-vs-AI seed 1, presets basic / coordinated:

- Hash `721e6445e67e9375`
- Winner Crown, reason `objective_held`, 2 turns, reconciled yes
- Replay of the saved file reproduced `721e6445e67e9375`

Playtesting fixture seed 1, presets basic / coordinated:

- Hash `5152d33ea79e3930`
- Winner Patriot, reason `time_cap_strength`, 12 turns, reconciled yes
- Replay reproduced `5152d33ea79e3930`
- `--auto-complete --side patriot` saved the same hash

## Manpower conservation (T26)

`T26_LedgerAmmoAndLiveEventIds` passed. After reciprocal fire, the report
reconciled:

`initial strength = fit active + fit-but-routed + withdrawn alive + out of fight`

Ammo stayed non-negative. Event unit ids remained live. Per-unit remaining
strength, casualties, ammo, fatigue, cohesion, and morale matched battle
state.

The T23 one-turn move/hold fixture also reconciled:

| Side | Initial | Fit active | Fit routed | Withdrawn alive | Out of fight | Ammo spent | Ammo remaining |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Patriot | 940 | 940 | 0 | 0 | 0 | 0 | 100 |
| Crown | 940 | 940 | 0 | 0 | 0 | 0 | 100 |

T24, T27, and the automated T28 finishes all reported `reconciled yes`.

## Faction-limited intelligence (T18, T25)

Passed checks:

- Opening Patriot view contains own unit 101 and omits hidden Crown unit 201.
- Opening Crown view omits hidden Patriot unit 101.
- Path preview cost does not change because of a hidden enemy on the route.
- A contact that leaves sight becomes a remembered report with age of at
  least 1 turn.
- AI planning context contains own views and currently visible enemies only.
  Hidden ids do not appear in AI orders or reason logs.
- Fire at hidden unit 201 is rejected with `hidden_target`.
- Manual overrides replace delegated orders and are not duplicated.

## T24 AI-vs-AI, default hold 2

Presets basic / coordinated, seeds 1–20:

- Patriot wins: 0
- Crown wins: 20
- Draws: 0
- Every seed ended in 2 turns by `objective_held`
- Seed 1 hash: `721e6445e67e9375`

Win counts are recorded as observed. They are not a balance target.

## T27 stress and rendering

Headless 40-unit fixture `synthetic_stress_40`, 40×30 open map, hold disabled
(`99`), 12-turn cap, presets coordinated / coordinated:

| Run | Runtime | Turns | Hash | Reconciled |
| --- | --- | --- | --- | --- |
| Standalone Debug test | 687 ms | 12 | `5a36d06b2a5fa4b9` | yes |
| Standalone Debug CLI | 1483 ms | 12 | `5a36d06b2a5fa4b9` | yes |
| Standalone Release test | 195 ms | 12 | `5a36d06b2a5fa4b9` | yes |
| Standalone Release CLI | 325 ms, then 326 ms, then 251 ms | 12 | `5a36d06b2a5fa4b9` | yes |
| In-tree Debug test | 3439 ms | 12 | `5a36d06b2a5fa4b9` | yes |
| In-tree Release test | 155 ms | 12 | `5a36d06b2a5fa4b9` | yes |
| In-tree Release CLI | 333 ms, then 181 ms | 12 | `5a36d06b2a5fa4b9` | yes |

All recorded headless runtimes are under the 5 second Release target. The
in-tree Debug 3439 ms sample ran while other configure work was active; the
hash still matched. No crash or stall beyond the cap occurred.

### Windows RTX 4050 GPU metrics, recorded from the M5 completion run

These numbers were captured on Ervin's main PC, NVIDIA GeForce RTX 4050
Laptop GPU, 64-bit MSVC Release, at M5 head
`2be91ea0e82c43237a6fa5a5fd9ae6b2089f1188`, squash-merged into
`0c7530b40cc4f6746c82bdea2abffc31b7125c70`. They are the M5 Windows record.
M6 did not remeasure that laptop.

| Resolution | Frames | `p50_ms` | `p95_ms` |
| --- | --- | --- | --- |
| 1920×1080 | 180 | 6.7219 | 13.1993 |
| 1280×720 | 180 | 6.9032 | 10.5895 |

### M6 Linux llvmpipe rendering, recorded separately

Release playtesting fixture, `--side patriot --metrics --frames 180`, vsync,
llvmpipe:

| Resolution | Frames | `p50_ms` | `p95_ms` |
| --- | --- | --- | --- |
| 1280×720 | 180 | 73.7338 | 104.125 |
| 1920×1080 | 180 | 94.3902 | 250 |

These software-renderer numbers are not the RTX 4050 target. They are
recorded so the M6 Linux run is not confused with the M5 Windows GPU record.

## T29 regression

Emerald original CTest and `GraveweightTests` stayed green before and after
NationUnborn integration:

- NationUnborn ON: 33 / 33 CTest, Graveweight 274 / 0, NationUnborn 59 / 0
- NationUnborn OFF: 32 / 32 CTest, Graveweight 274 / 0, NationUnborn targets
  absent

No pre-existing Emerald or Graveweight failures were observed on this agent.

## T30 zero-SDL boundary

`NationUnbornSim` and `NationUnbornHeadless` have zero SDL/render dependency.

- Standalone and in-tree `ldd` for `NationUnbornTests` and
  `NationUnbornHeadless`: `libstdc++`, `libm`, `libgcc_s`, `libc`, loader
- `nm -C`: no `SDL_` or `Emerald::` symbols
- Standalone configure fetched no SDL3, Vulkan, shadercross, or JSON package
- README standalone, in-tree, headless, replay, and playable commands ran
  successfully on this Linux agent

## D001–D033 and fixture hold

Approved decisions D001–D033 remain unchanged. Phase 1 still implements the
tactical subset: hex WEGO, hybrid command, placeholder 2D formations,
behavioral AI, unified resolution, and Emerald. Campaign, recruitment,
politics, logistics, naval, and strategic systems remain out of scope.

`synthetic_bilateral_playtest_v1` still uses a provisional **4-turn**
objective hold. Global rules and `synthetic_bilateral_v1` remain at **2**
turns. `M5_PlaytestFixtureUsesFourTurnHoldAndDefaultStaysTwo` passed.

## Engine diff, Phase 1 M0–M6

Compared with the Phase 1 parent `32ff405`, files outside
`games/NationUnborn/` changed as follows:

| Path | Change |
| --- | --- |
| `.clang-tidy` | Add `games/NationUnborn/` to the header filter |
| `CMakeLists.txt` | `EMERALD_BUILD_GAMES` mentions NationUnborn; add `EMERALD_BUILD_NATION_UNBORN` |
| `games/CMakeLists.txt` | Add NationUnborn when the option is on |
| `include/Emerald/Renderer/Camera2D.h` | `ZoomAtScreenPoint`; include order |
| `src/Renderer/Camera2D.cpp` | `ZoomAtScreenPoint` implementation |
| `include/Emerald/UI/UI.h` | `Ui::IsPointerOver` |
| `src/UI/UI.cpp` | `IsPointerOver` implementation |
| `tests/CameraTests.cpp` | `CameraZoomAtScreenPointKeepsWorldPoint` |
| `tests/UiTests.cpp` | `UiIsPointerOverPanelsAndWidgets` |

That is 9 files, 64 insertions, 3 deletions. Graveweight sources are
unchanged. Simulation and Emerald boundaries remain clean: only the
`NationUnborn` adapter links `Emerald::Emerald`.

M6 itself changes documentation only.

## T28 and Director acceptance — PENDING HUMAN ACCEPTANCE

T28 is **not** marked passed.

Automated T28 only shows that a delegated playtesting battle can finish as
Patriot (`5152d33ea79e3930`, `time_cap_strength`) and as Crown
(`0fd8e9e75f2320d4`, `objective_held`).

A human still needs to complete a battle as both Patriot and Crown and
confirm:

- selection, pan, zoom, order cancellation, and commit
- grid and counter toggles
- after-action report

Director qualitative checklist, also **PENDING HUMAN ACCEPTANCE**:

- Battle feels understandable: planning, actions, collisions, and morale are
  readable without developer logs.
- Both sides feel subject to identical rules, and the player can intervene in
  delegation.
- Lines trade fire better; columns travel faster; artillery must deploy;
  ammunition and fatigue meaningfully influence play.
- AI does not cheat, and observable/headless paths do not produce different
  outcomes for the same orders.
- No campaign feature creep; simulation and Emerald boundaries remain clean.

## Known limitations

- Prototype constants in `phase1_default_v1` are experimental, not historical
  balance.
- Hex scale and one-unit occupancy abstract historical frontage.
- LOS and routing are simplified: woods and higher intermediate cells block,
  with no smoke, weather, or partial cover.
- The conservative collision resolver can stall units at chokepoints.
- Placeholder programmatic visuals, not historical art.
- Mid-resolution full saves remain deferred. Replay stores setup, seed, and
  committed orders.
- No campaign layer, strategic map, recruitment, logistics, or politics.
- Default two-turn objective hold still produces short AI-vs-AI battles on
  the synthetic map.
- Four-turn playtesting hold remains provisional.
- Windows Visual Studio was not re-run on this Linux M6 agent.

## Deferred design improvements

Carried forward from M4/M5. None of these are implemented in M6.

- Commander-dependent rallying and regrouping effectiveness.
- Soldier experience, morale, and fatigue modifiers to recovery.
- Additional AI balancing and movement congestion improvements.
- Battle duration tuning.
- Tutorials and contextual guidance.
- Historical artwork, animation, audio, and further interface polish.
- Investigate why Basic defeated Coordinated in mixed-preset battles under
  the four-turn hold.
- Isolate reserve deployment, cover preference, formation changes, and
  focus-fire policies individually during later AI tuning.
- Do not introduce artificial difficulty bonuses, intelligence advantages, or
  forced win-rate targets.

Section 12 risks that remain open: hex frontage readability, experimental
combat and morale numbers, conservative collision stalls, simplified LOS and
routing, later AI and renderer review, and undelivered historical research,
original art, title clearance, and campaign architecture.

## Handoff

Phase 1 automation is green on this Linux agent. T28 human acceptance and
the Director qualitative checklist remain pending. M6 is submitted for final
Lead Designer review. Phase 2 should not start from this draft.
