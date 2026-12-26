# A Nation Unborn — M4 verification history

This file preserves the M4 verification results and AI balance tables after M5.


Recorded on Linux x86-64, Clang 18.1.3, CMake 3.28.3, Ninja, with
`-DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV`.
Base SHA: `73f500e8c4411f4d803576fa92e3549202e551fe`.

### Standalone

- Configure used no FetchContent and wrote no `_deps/` tree.
- `ctest`: **1 / 1 passed** (`NationUnbornTests`, **47 tests, 0 failed**).
- `ldd` for `NationUnbornTests` and `NationUnbornHeadless`: `libstdc++`, `libm`,
  `libgcc_s`, `libc`, loader.
- `nm -C`: no `SDL_` or `Emerald::` symbols.
- ASan/UBSan standalone Debug (`g++`, `-fsanitize=address,undefined`):
  **47 tests, 0 failed**, with no heap-use-after-free or other sanitizer
  reports.

### In-tree CTest

| Config | `EMERALD_BUILD_NATION_UNBORN` | CTest | Result |
| --- | --- | --- | --- |
| Debug | ON | 33 / 33 passed | Emerald 31 + Graveweight + NationUnborn |
| Release | ON | 33 / 33 passed | Emerald 31 + Graveweight + NationUnborn |
| Debug | OFF | 32 / 32 passed | Emerald 31 + Graveweight; NationUnborn absent |
| Release | OFF | 32 / 32 passed | Emerald 31 + Graveweight; NationUnborn absent |

`GraveweightTests` reported `274 tests, 0 failed`.
`NationUnbornTests` reported `47 tests, 0 failed`, covering T01–T27 except the
M5 UI/render portions of T21 and T27, plus T29, T30, M3-01 through M3-04,
M4-01 through M4-03 and M4-06 regression tests, the synthetic fixture, and
smoke tests.

clang-format reported no diffs. clang-tidy on NationUnborn translation units
reported 0 findings.

### M4-05 view lifetime audit

`Battle::GetView()` returns `FactionView` by value. `FindOwn()`,
`FindVisibleEnemy()`, and `FindRemembered()` return pointers into that view.
The M4-01 and M4-02 tests already store the view before calling `FindOwn()`.
The remaining tests were audited for the same pattern. Comparisons that used a
temporary view only inside one full expression were lifetime-safe, and those
sites now also store the view in a local. No remaining test keeps a view
pointer after the temporary would have been destroyed. ASan confirmed the
audited tests.

### AI-vs-AI and stress

The 80-battle matrix is all four Patriot/Crown preset pairs, seeds 1–20.
Default hold remains 2 turns. The four-turn hold is provisional.

#### Baseline `c30aa266`, default hold 2

| Pair | Wins | Reasons | Avg turns |
| --- | --- | --- | --- |
| basic/basic | Crown 20 | time_cap_strength 20 | 12.00 |
| basic/coordinated | Crown 20 | objective_held 20 | 2.00 |
| coordinated/basic | Crown 20 | objective_held 20 | 2.00 |
| coordinated/coordinated | Crown 20 | objective_held 20 | 2.00 |

#### Current branch, default hold 2

| Pair | Wins | Reason | Turns | Volleys | Charges | Ammo A/B | Cas A/B | Routs | Moves | Stalls | Blocked | Morale A/B | Coh A/B |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| basic/basic | Crown 20 | objective_held | 2 | 1492 | 0 | 852/640 | 2213/3012 | 40 | 1780 | 60 | 463 | 60.4/59.0 | 60.0/62.0 |
| basic/coordinated | Crown 20 | objective_held | 2 | 901 | 0 | 621/280 | 614/2238 | 20 | 1840 | 40 | 400 | 70.8/59.0 | 71.0/62.0 |
| coordinated/basic | Crown 20 | objective_held | 2 | 1000 | 0 | 280/720 | 2438/905 | 20 | 1860 | 60 | 380 | 60.0/68.8 | 64.0/70.2 |
| coordinated/coordinated | Crown 20 | objective_held | 2 | 760 | 0 | 400/360 | 860/1135 | 0 | 1840 | 60 | 440 | 68.0/66.5 | 69.0/67.0 |

#### Current branch, provisional hold 4

| Pair | Wins | Reason | Turns | Volleys | Charges | Ammo A/B | Cas A/B | Routs | Moves | Stalls | Blocked | Morale A/B | Coh A/B |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| basic/basic | Crown 20 | objective_held | 8 | 3492 | 0 | 1792/1700 | 5932/5757 | 60 | 2260 | 120 | 5875 | 49.9/50.5 | 47.8/46.3 |
| basic/coordinated | Patriot 20 | time_cap_strength | 12 | 3163 | 49 | 1803/1360 | 3626/5913 | 111 | 3349 | 109 | 2892 | 48.8/28.6 | 38.2/19.8 |
| coordinated/basic | Crown 20 | objective_held | 4 | 2921 | 0 | 1181/1740 | 6909/3589 | 60 | 1860 | 100 | 3297 | 44.0/59.0 | 46.0/63.0 |
| coordinated/coordinated | Crown 20 | objective_held | 4 | 2657 | 20 | 1187/1470 | 5357/3243 | 70 | 2233 | 80 | 940 | 43.9/52.1 | 37.9/45.3 |

Premature objective victories happen because both sides race the central hex
`(12,9)` and a two-turn hold ends the battle as soon as one non-routed unit
occupies it at two consecutive turn boundaries. Distinct destinations reduce
stacking on one hex, but supporting hexes still reach the objective quickly.
Congestion remains visible as blocked moves and stalls, especially under the
four-turn hold where units contest the same approaches for longer.

T27 longer 40-unit engagement, hold disabled for the stress fixture, 12 turns,
hash `5a36d06b2a5fa4b9`: Debug `490 ms`, Release `95 ms`. Both are under the
5 s Release target. The hash changed after deployed artillery began limbering
before withdrawal. Rendering frame metrics remain for M5.

### Hash audit

Previously missing from the canonical hash: unit brigade/type, action duration,
face/form targets, experience, discipline, leadership, surrendered, path size
delimiters, final facing, initial strength, out-of-fight, ammo spent, charge
target, incoming fire, brigade members/objective/stance, fog memory, broken-tick
counters, and initial strength/ammo ledgers. Those fields and collection
delimiters are now included. Intentionally excluded: UI, wall-clock, render
state, presentation randomness, and full rules/scenario tables already identified
by content hashes.

### Deferred M5 notes

These provisional design decisions are recorded for later work. They are not
implemented in M4, and they do not change the global default objective hold of
`2` turns.

- Use the four-turn objective hold only for the M5 playtesting fixture. That
  value is provisional and is not a permanently approved balance setting.
- Carry remaining movement congestion forward as an AI tuning item.
- Investigate why Basic defeated Coordinated in all 40 mixed-preset battles
  under the four-turn hold.
- Isolate reserve deployment, cover preference, formation changes, and
  focus-fire policies individually during subsequent AI tuning.
- Do not introduce artificial difficulty bonuses, intelligence advantages, or
  forced win-rate targets.

Submit M4 for source and design review before starting M5. M5 adds the Emerald
adapter, UI, and rendering. T21 still needs the interactive adapter path, and
T27 still needs rendering frame metrics. T28 remains an M5 playable check.
