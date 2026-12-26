# A Nation Unborn — M0.5 scaffolding

Standalone tactical WEGO prototype on Emerald. This tree is **Milestone M0.5 only**:
CMake targets, a zero-SDL simulation library, a headless smoke test, and recorded
baseline results. There is no gameplay, rendering, or Emerald core change in M0.5.

Pinned Emerald engine revision: `32ff4054ba5e3cb5181413903f40a0bac1b6ed63`
(`main`, 2026-12-24, *Graveweight: add a local knight animation player for F6 sandbox testing. (#71)*).

## Locked M0 decisions

1. The game lives at `games/NationUnborn/` inside `Ridejock/Emerald`.
2. M0.5 is scaffolding only. Gameplay systems and rendering start in later milestones.
3. Future rendering (M1+) uses batched hex sprites with polygon outlines. Rendering
   pipelines stay unchanged.
4. Emerald enhancements stay additive and reusable. Optional engine helpers wait until
   they are needed.
5. Names use Emerald PascalCase: `games/NationUnborn/`, `NationUnbornSim`,
   `NationUnbornTests`.
6. Approved design decisions D001–D033 stay unchanged.

**M1+ replay requirement:** the replay format must include scenario and rules-content
hashes, in addition to schema version, rules version, scenario id, seed, and committed
orders.

## Targets

| Target | Kind | Links |
| --- | --- | --- |
| `NationUnbornSim` | static library | C++20 only |
| `NationUnbornTests` | headless CTest executable | `NationUnbornSim` only |

`NationUnbornTests` reuses Emerald's `tests/Test.h` and `tests/TestMain.cpp` harness.
Those files include header-only `Emerald/Math`. The test executable does **not** link
`SDL3` or `Emerald::Emerald`.

CMake option `EMERALD_BUILD_NATION_UNBORN` defaults to `ON`. It is honoured only when
`EMERALD_BUILD_GAMES` is on. `EMERALD_BUILD_TESTS` still gates `NationUnbornTests`.

## Build and test

From the Emerald repository root. Linux CI builds SPIR-V only
(`-DEMERALD_SHADER_FORMATS=SPIRV`) because a GCC 13-built shadercross can abort while
emitting DXIL. Windows CI covers DXIL.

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

## Zero SDL / rendering dependency

Verified on this M0.5 tree after a GCC 13.3 Debug and Release build:

- `games/NationUnborn` sources include only `NationUnborn/Sim.h`, `Test.h`, and `<cstring>`.
- Ninja link line for `NationUnbornTests`:
  `LINK_LIBRARIES = lib/libNationUnbornSim.a`
- `NationUnbornSim` archive rule lists only `sim/src/Sim.cpp.o`.
- `ldd build/debug/bin/NationUnbornTests` and the Release binary show `libstdc++`,
  `libgcc_s`, `libc`, `libm`, and the loader. No SDL library appears.
- `nm -C` on `NationUnbornTests` and `libNationUnbornSim.a` reports no `SDL_` or
  `Emerald::` symbols. `GraveweightTests` on the same Debug build contains thousands of
  `SDL_` symbols, which is the contrast case.

`NationUnbornSim` and `NationUnbornTests` therefore build and run without SDL or
Emerald rendering.

## Baseline regression results

Recorded on Linux x86-64, GCC 13.3.0, CMake 3.28.3, Ninja, with
`-DEMERALD_WARNINGS_AS_ERRORS=ON -DEMERALD_SHADER_FORMATS=SPIRV`.
Pinned `main` SHA: `32ff4054ba5e3cb5181413903f40a0bac1b6ed63`.

CTest target counts:

| Suite | CTest targets |
| --- | --- |
| Emerald engine | 31 (`MathTests` through `HelloDocMatches`, including `RenderSmoke`) |
| Graveweight | 1 (`GraveweightTests`, 274 checks) |
| NationUnborn (option ON) | 1 (`NationUnbornTests`, 2 checks) |

### Before M0.5 (unmodified `main`)

| Config | CTest | Result |
| --- | --- | --- |
| Debug | 32 / 32 passed | Emerald 31 + `GraveweightTests` |
| Release | 32 / 32 passed | Emerald 31 + `GraveweightTests` |

`RenderSmoke` passed on both configs. `GraveweightTests` reported `274 tests, 0 failed`.

### After M0.5

| Config | `EMERALD_BUILD_NATION_UNBORN` | CTest | Result |
| --- | --- | --- | --- |
| Debug | ON (default) | 33 / 33 passed | Emerald 31 + Graveweight + NationUnborn |
| Release | ON | 33 / 33 passed | Emerald 31 + Graveweight + NationUnborn |
| Debug | OFF | 32 / 32 passed | Emerald 31 + Graveweight; NationUnborn targets absent |
| Release | OFF | 32 / 32 passed | Emerald 31 + Graveweight; NationUnborn targets absent |

`NationUnbornTests` reported `2 tests, 0 failed` in Debug and Release.

Also checked:

- Ninja Multi-Config configure succeeded; Debug `NationUnbornSim`, `NationUnbornTests`,
  and `GraveweightTests` built; `NationUnbornTests` passed.
- Visual Studio generator is not available on this Linux host. Windows CI already
  configures with the Visual Studio x64 generator.
- `clang-format` matches `.clang-format`.
- `clang-tidy` on `sim/src/Sim.cpp` and `tests/SmokeTests.cpp` reported no findings.

## Layout

```
games/NationUnborn/
  CMakeLists.txt
  README.md
  sim/include/NationUnborn/Sim.h
  sim/src/Sim.cpp
  tests/SmokeTests.cpp
```

M1 adds hex grid, pathfinding, rules/scenario loading, and battle state on these
targets. Submit M0.5 for review before starting M1.
