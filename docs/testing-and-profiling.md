# Testing and profiling

Unit tests, ThreadSanitizer and benchmarks, the in-game profiler, Tracy and AddressSanitizer.

[Back to the README](../README.md)

- [Tests](#tests)
- [Profiling (Tracy)](#profiling-tracy)
- [AddressSanitizer](#addresssanitizer)

## Tests

`EMERALD_BUILD_TESTS=ON` (default) builds small test executables using a minimal harness
(`tests/Test.h`) and registers them with CTest:

| Test | Covers |
|---|---|
| `MathTests` | vectors, scalar helpers, `Mat4` multiply/transforms/inverse/ortho/perspective/look-at, HLSL layout, scalar-vs-SSE agreement |
| `MathTestsScalar` | the same tests compiled with `EMERALD_MATH_SIMD=0` (only added when the option is on) |
| `LogTests` | log file creation, truncation, relative paths, empty path, failure fallback |
| `ThreadPoolTests` | futures return values, exceptions through futures, `WaitIdle`, shutdown with pending tasks, `ParallelFor` covers every index once |
| `MemoryTests` | frame arena reset/alignment/overflow, many resets stay in the buffer, pmr containers use their resource, tracking counts, pools (incl. the synchronized pool from many threads) |
| `InputTests` | key down/pressed/released edges, taps within one frame, fixed-step edges, `ReleaseAll`; actions with several keys, action taps across fixed steps, axes, rebinding, lockout prevention, snapshot / restore; the mouse wheel; saving bindings (key / button names round trip, save + load through a save file, missing values keep defaults, unknown names skipped), the key / button pressed this frame; gamepads (synthetic pads, no hardware): deadzone math (per-axis, radial), trigger/stick virtual buttons with hysteresis, button edges across fixed steps, several pads, labels, gamepad bindings and largest-magnitude axes; `FixedTimestep` accumulation, average rate at 144 fps / 120 Hz, slow-frame clamp |
| `SaveTests` | save values (types, fallbacks, escaping, key checks, rename); floats independent of the locale (and older `+` / decimal-comma text); the text format round trip and hand-written files (no checksum, CRLF), old body-only crc32 files, the header checksum, BOM and CRLF; newer saves moved aside; a missing .sav falling back to .bak; non-finite floats and Windows device names; save/load on disk, replacing a save and the `.bak`; a v1 -> v3 migration chain (order, partial chains, a missing step); newer data versions refused; every truncated prefix and a flipped byte rejected; falling back to the backup; a failed write (temp path blocked) and a leftover partial temp file keeping the old save; independent slots with listing, metadata, delete and bad names; a high-score table |
| `DialogueTests` | condition/effect terms (D3's `has:` / `not:` / `hp-1` spellings too); ports of D3's samples as behaviour (the simple walk, the flag sample with visited-card flags and guarded text, the tag sample: an automatic start card, a once-only answer, a tag set by another deck, a menu card); numbers gating answers; missing cards, loops of automatic cards and broken files logged, never a crash; flags and the current card through `SaveSystem` (and refused restores: other deck, removed card); a hot-reloaded deck (changed text, removed current card); `WrapText`; `DialogueBox` typewriter (finish at once, then advance), keyboard and mouse answer picking |
| `EditorTests` | particle effect files: a JSON round trip with every field changed (and the defaults), saving again gives the same text, missing keys keep defaults, 3-number colors, broken values rejected, revisions, files, deep copies that keep the config's address; with ImGui (`debug-full`): `Tweak` registration, the tweaks file round trip, wrong kinds skipped, values remembered across unregister / register and loaded before registration, unknown entries kept, `Save` / `Load` / `SetFile`, `ResetAll`; the entity inspector's registration (engine, custom and tag components), `Inspect`, `SelectAt` and a destroyed selection; without ImGui: tweaks are plain values and the stand-ins do nothing |
| `ProfileTests` | in-game profiler without a GPU: nested scopes (self time excludes direct children, calls aggregate), the disabled path does not sample the clock or record, Chrome trace JSON (complete events, frame counters, escaped names, GPU sample), overlay text records sprites |
| `AudioExtrasTests` | spatial attenuation/pan math; mixer groups mute and volume ramps; spatial voices following the listener; MP3/OGG `MusicStream` constant ring memory; crossfade between two tracks; file open for sandbox OGG loops |
| `AudioTests` | MP3 decoding from an embedded 809-byte file (length, level, channels, pitch after resampling), garbage rejected, WAV loading, `LoadSound` by extension incl. unknown/missing files, `MakeSound` conversion; mixer handles (stale handles, reuse, releasing samples), fade-in/out and volume ramps without clicks, looping, pitch, pan, master volume/mute, voice stealing, soft limiter; synth waveforms (length, no NaN, peak), envelopes, lowpass |
| `Renderer2DTests` | `Renderer2D` batching and shape generation on the CPU (no GPU), `Transform2D`, color packing; sprite quads (UVs, rotation, origin, flips, pixel snap), draw order across lines/sprites/texture switches and blend modes, lighting captured per draw (lit world and unlit HUD in one frame), atlas JSON parsing; `ShadowMath::HeightFactor` (ground, below, halfway, at and beyond max, non-positive max) and `DrawShadow` (quad size, tint and alpha fade, offset, pixel snap, flip, one unlit alpha command with lighting and blend restored, blob texture, empty source draws nothing); `Camera2D` (pixel-space default, letterboxing, zoom/rotation, `ScreenToWorld` round trips against the GPU matrix, bounds clamp, follow dead zone and step-size independent damping, shake decay); atlas `"animations"` parsing (patterns, lists, durations, modes, missing frames reported), `Animator` loop / once / ping-pong timing at several dt, speed, stop/resume, finish and loop events, drawing a frame with flip and tint; `CrtEffect` afterglow decay, uniforms and bloom spread; `--gpu` parsing and driver names |
| `RenderSmoke` | one GPU frame on the normal path (`Renderer::Init`, `Renderer2D` quads with tint, alpha and additive blending, a nearest-filtered sprite), read back with `RequestScreenshot` and compared to `tests/data/render_smoke.png` (2 levels of tolerance per channel). No Vulkan device: exit 77, CTest skips it. Not run under ThreadSanitizer. See [GPU render smoke](#gpu-render-smoke) |
| `FontTests` | stb_truetype fonts with the sandbox's demo font: metrics, measuring, layout and `DrawString`; built-in debug text (measure, wrap, uppercase, glyph coverage) |
| `ParticleTests` | particle spawning (shapes, ranges, base velocity), capacity limit, drag/gravity step, swap-remove, continuous rate, color/size fade when drawing, scalar and SSE updates agreeing over 240 steps |
| `CollisionTests` | circle/circle, circle/AABB, AABB/AABB and SAT polygon contacts (normals, depths, touching = none, concentric circles, center inside a box, containment, winding, degenerate input); raycasts against circles, boxes and polygons (hits, misses, parallel, max distance, starting inside); `SpatialHash` insert/update/remove/query/pairs, wrap-around, brute-force equivalence on random data |
| `AssetTests` | asset manager bookkeeping with a GPU-less loader: dedupe (same path, `..` paths, absolute paths; other options or types are other assets), handle copy/move/reset reference counts, unloading on `Update` and reviving before it, placeholders for missing and broken files (texture, atlas, font, sound), hot reload in place (textures, atlas image + JSON with sprites and animators keeping their pointers, fonts, real WAVs, dialogue decks with a conversation in progress, particle effects keeping their config's address), broken reloads keeping the old version, placeholders replaced when the file appears, reloads through `Update` on the thread pool within a couple of seconds |
| `TilemapTests` | the sample room from Tiled JSON: layer order and kinds, external `.tsj` and embedded tilesets (GID lookup, sprite regions), objects (shapes, class, position, size, properties), the collision grid from tile properties and classes (non-colliding layer), tile ranges with touching edges, `OverlapsSolid`, `MoveAndCollide` (flush stops, no tunneling, sliding along walls, one-way from above / below / inside); all 8 flip-bit combinations against Tiled's transform; missing and broken files (JSON, sizes, infinite, isometric, missing/XML tileset, missing image, base64, bad cells) logged and failing cleanly, unknown tile ids left empty; a tileset's `normalMap` (missing or the wrong size: ignored; watched; drawn with the tiles only while lighting is on); through the asset manager: placeholder for a missing map, hot reload of the map and of its external tileset, broken edits keeping the last version |
| `SceneTests` | the scene stack without a GPU: requests applied only at the end of `Update`, hook order for push / pop / replace / clear / `ReplaceAll` (pause, resume, exit, destruction), requests from inside a scene's own hooks, `DrawBelow` / `UpdateBelow` chains (which scenes draw and update, in which order), fade timing (change at full cover, then uncover, requests queued meanwhile), fading into an empty stack, custom transition `Draw`, input blocked below the top and during transitions (and the app's own block kept), empty-stack pops, exiting every scene on destruction |
| `EntityTests` | add / get / has / remove and replacing components, deferred destroy (skipped by `Each`, invalid at once, destructors at `Flush`, stale handles after slot reuse), `Clear`; spawning, adding and destroying inside `Each`; churn of 400,000 spawns without leaks (destructor counts, bounded storage); movement, animation (an `OnFinished` that destroys); collisions (circle / circle normal and depth, circle / box, layer masks, destroyed and collider-less entities leaving the broadphase); `DrawSprites` order by layer and y, culling |
| `PlatformerTests` | slope tiles from the tileset (heights, flipped cells mirrored, floor heights, never blocking sideways); walking right and left over 45 and 22.5 degree hills grounded every step with the feet on the floor and always moving (no bounce, no sticking); landing on a slope and jumping along it; jumping up through a one-way platform and landing on it, down + jump dropping through to the ground, down + jump on solid ground being a jump; coyote time (in time, too late, off, longer) and the jump buffer (pressed early enough, too early, off, longer); variable jump height; walls and ceilings; a scripted 50 s run on the sandbox level replayed twice with the same positions bit for bit |
| `ReplayTests` | `--frames` / `--screenshot` / `--capture` / `--record` / `--replay` parsing (both spellings, bad numbers); recording text round trip (floats exact) and broken files; `Input` answering from a replayed sample (other bindings, blocking still wins); a scripted platformer run on the sandbox level with uneven frame times, recorded and replayed twice with bit-identical positions, no divergence; a replay at another fixed rate refused |
| `ToolsTests` | the Python tools: `check_assets.py` (good assets pass; palette, atlas and map problems found; PNG filters) and `textmap.py` (neighbours, variants, legends, the written JSON); needs Python 3 |
| `SandboxAssets` | `check_assets.py` on `sandbox/assets` |
| `LightingTests` | light attenuation and spot-cone factor, point/spot shade with ambient, `LightingUniforms` packing (extras dropped), post-effect chain Add/Move/Remove/Find order (fake effects, no GPU) |
| `UiTests` | UI widgets without a GPU: ids (`##` suffixes, `PushId` scopes), panel layout in whole units (rows, columns tiling exactly, title row, pivot with last frame's height), focus starting on the first widget, Up / Down wrapping, Left / Right between columns and wrapping in a row, Down from a wide button into columns and back, buttons activating once per press, toggle / slider / choice values from Left / Right / Accept (steps snapped, clamped, choices wrapping), held-direction repeat and stick holds, mouse hover focus, click = press + release over the widget, slider dragging, focus moving off a removed widget, the focus highlight easing, `ReadUiInput` from actions (rebinding, blocked input, prompt glyphs), drawing and 9-slice sprite counts; pop-ups: focus moves in and returns to the opener, stacked pop-ups each restore their opener, a long list scrolls with a thumb shorter than its track, Back and a click outside close the top one without also leaving the screen or pressing the opener, a second Back during the close fade still does not leave, a click inside keeps it open, anchor under the opener or in the center, the list still scrolls when a panel sits under it, prompt bar text, open fade, `LoadUiStyle` (missing keys, bad values, missing file) |
| `TweenTests` | every easing curve at 0, 0.5 and 1, Out mirroring In and InOut symmetry, clamping; tweens of f32 / Vec2 / Vec4 with delay, start values, repeat and yoyo, endless tweens, cancelling (chains included, no callbacks), chaining with leftover time, completion firing exactly once, callbacks starting and clearing tweens, `CancelTarget` from a destructor, `Run`, stale ids; one big step vs many uneven ones giving the same result; timers `After` / `Every` / cancel (also from their own callback), callbacks adding timers, frame-rate independence with uneven dt |
| `GraveweightTests` | Graveweight: 186 headless checks covering weight tiers and stat scaling, inventory / chest / drop / backpack theft seams, combat hitboxes, blocking, armor, goblin loot weight, stamina regen, wall collision, Phase 1.3 seeded dungeon generation and a 1,000-seed connectivity sweep, Phase 1.4 encounters, loot chests, sanctuary, room states, scavengers, and multi-room goblin theft, Phase 1.5 craftsmanship, seeded loot tables, cursed inspect, and carry-sacrifice previews, Phase 1.6 merchant stock, treasure sale, weight-based smelting, curse cleansing, and frozen service panels, Iron Warden armor stages and telegraphs, and Phase 1.8 floor completion and run lifecycle. Historical test names keep the `DWP100x_*` prefixes. |

```sh
cmake --build --preset debug
ctest --preset debug            # output on failure, 10 min timeout per test
build/debug/bin/EmeraldAssetTests HotReload   # only the cases whose name contains "HotReload"
```

### GPU render smoke

`RenderSmoke` needs a Vulkan device. SDL's `offscreen` video driver is enough: it creates a
swapchain with SwiftShader (the `dummy` driver does not). Xvfb also works, and the pixels match.
The test prints the backend (`vulkan`) and the device name, then compares the frame to
`tests/data/render_smoke.png`. Without a device it exits 77 and CTest records a skip. CI sets
`SDL_VIDEODRIVER=offscreen`, `EMERALD_REQUIRE_GPU=1` and `EMERALD_REQUIRE_SWIFTSHADER=1`, so there
a missing device, or any device whose name does not contain `SwiftShader`, fails the job.

CI does not build SwiftShader and does not ship it. `tools/ci/setup-swiftshader.sh` downloads the
ICD from Chrome for Testing 152.0.7977.54 (SwiftShader revision
`5b0479bd2d15058aaa9eb490e364f920ff824a8c`, Apache-2.0) into
the CI cache and prints its json path. The workflow sets both `VK_DRIVER_FILES` and
`VK_ICD_FILENAMES` to that path and sets `VK_ADD_DRIVER_FILES` empty. Those two variables are the
whole driver list (the second name is what older loaders read), so Mesa's lavapipe is not
selected even though `mesa-vulkan-drivers` is installed. The render test checks the device name
and fails if it is not SwiftShader. The Linux package does not contain the ICD.

The reference image is that SwiftShader's output. To replace it, select the same ICD and run:

```sh
icd=$(bash tools/ci/setup-swiftshader.sh)
VK_DRIVER_FILES="$icd" VK_ICD_FILENAMES="$icd" VK_ADD_DRIVER_FILES= \
  SDL_VIDEODRIVER=offscreen \
  EMERALD_UPDATE_RENDER_REFERENCE=1 ./build/debug/bin/EmeraldRenderSmoke
```

That overwrites `tests/data/render_smoke.png`. The update is refused unless the device name
contains `SwiftShader`, so a machine GPU or lavapipe cannot replace the file. On Windows, set
`SDL_VULKAN_LIBRARY` to the `vulkan-1.dll` that sits next to the ICD (SDL does not find that
loader from `PATH` alone) and run the same command.

ThreadSanitizer and UndefinedBehaviorSanitizer runs (GCC/Clang; see
[Sanitizers](#addresssanitizer)):

```sh
cmake --preset debug-tsan && cmake --build --preset debug-tsan && ctest --preset debug-tsan
cmake --preset debug-ubsan && cmake --build --preset debug-ubsan && ctest --preset debug-ubsan
cmake --preset debug-asan-ubsan && cmake --build --preset debug-asan-ubsan && ctest --preset debug-asan-ubsan
```

Benchmark (release build recommended; numbers vary a lot between machines):

```sh
cmake --preset release -DEMERALD_BUILD_BENCH=ON
cmake --build --preset release
./build/release/bin/EmeraldMathBench
./build/release/bin/EmeraldParticleBench
./build/release/bin/EmeraldCollisionBench
./build/release/bin/EmeraldEntityBench
```

## In-game profiler

`EM_PROFILE_SCOPE` (see [Profiling (Tracy)](#profiling-tracy) for the same macro under Tracy) also feeds a
small profiler that runs in ordinary debug and release builds (`EMERALD_PROFILER=ON`, the default).
Recording is off until you ask for it, and a disabled scope is one relaxed load and a branch. With
`-DEMERALD_PROFILER=OFF` the macro compiles to nothing.

```sh
./build/debug/bin/Sandbox --profile                  # overlay from the first frame
./build/debug/bin/Sandbox --profile-trace trace.json # and write a Chrome trace on exit
```

F3 shows or hides the overlay. F4 writes `profile.json` next to the executable (or the
`--profile-trace` path). Open that file in `chrome://tracing` or [Perfetto](https://ui.perfetto.dev).
The panel is an ImGui window when ImGui is up, and a small text panel otherwise. It shows the frame-time
graph (the dim line is 16.7 ms), the heaviest main-thread scopes, Renderer2D draw calls / lines / sprites,
and frame-arena plus pool usage.

SDL GPU 3.4 has no timestamp queries, so the GPU line stays `n/a` on Vulkan, D3D12 and Metal. A backend
that can measure a frame calls `Profiler::ReportGpuTime`.

```cpp
#include <Emerald/Core/Profile.h>

void UpdateEnemies(World& world)
{
    EM_PROFILE_SCOPE("UpdateEnemies"); // recorded while the overlay or a trace is active
}
```

The engine already zones wait, events, assets, fixed steps, update, audio and render.

## Profiling (Tracy)

The `profile` preset builds with the [Tracy](https://github.com/wolfpld/tracy) profiler client
(v0.14.1, fetched by CMake like the other dependencies; nothing to install):

```sh
cmake --preset profile
cmake --build --preset profile
./build/profile/bin/Sandbox --swarm          # then connect the Tracy viewer
```

Get the **viewer** prebuilt from the same release,
[Tracy v0.14.1](https://github.com/wolfpld/tracy/releases/tag/v0.14.1) (`windows-0.14.1.zip`:
`tracy-profiler.exe`; there are Linux and macOS zips too). The viewer and the client must be the
same version, so when the pin in `cmake/Dependencies.cmake` moves, download the matching viewer.
Start the game, open the viewer and connect to `127.0.0.1` (it lists running games on the local
network). The client is built on demand (`TRACY_ON_DEMAND`): nothing is collected until a viewer
connects, so a profile build can run without one.

Every frame is marked, and the main loop shows as zones: `Events`, `Assets`, `FixedUpdate` (each
step), `Update` and `Render`, `Wait for display` (the vsync wait at the top of the frame), plus the entity systems
(`UpdateMovement`, `UpdateAnimation`, `CollisionSystem::Update`, `DrawSprites`), `StepPlatformer`
and the sandbox swarm's `Swarm::Simulate`. Thread pool workers carry their names. Add zones in a
game with `Emerald/Core/Profile.h`:

```cpp
#include <Emerald/Core/Profile.h>

void UpdateEnemies(World& world)
{
    EM_PROFILE_FUNCTION();              // a zone named UpdateEnemies, or
    EM_PROFILE_SCOPE("Enemies: think"); // a named zone until the end of the block
}
```

Without `EMERALD_PROFILE` Tracy is not downloaded. The macros still feed the in-game profiler when
`EMERALD_PROFILER` is on (the default); set that off too and they compile to nothing.
Tracy's headers are SYSTEM includes and its one source file is compiled with its own flags, so
its warnings never count against ours.

## AddressSanitizer

The `debug-asan` preset builds the engine, its dependencies, the tests and the sandbox with
AddressSanitizer, which stops a program at the first out-of-bounds access, use after free or
double free with both call stacks (and on Linux reports leaks at exit). It runs about 2x slower.
`EMERALD_ASAN` also puts the flags on the `Emerald` target's interface, so a game that links
Emerald and turns the option on is instrumented too.

```sh
cmake --preset debug-asan
cmake --build --preset debug-asan
ctest --test-dir build/debug-asan --output-on-failure
```

**UBSan and TSan** (GCC and Clang only; MSVC has neither): `debug-ubsan` (`EMERALD_UBSAN`) adds
UndefinedBehaviorSanitizer with `float-cast-overflow` (signed overflow, bad shifts, misaligned or
null access, float-to-int casts out of range) and stops at the first report. `debug-tsan`
(`EMERALD_TSAN`) adds ThreadSanitizer for data races (the ThreadPool, the hot-reload file checks
on it). Like ASan, the flags go on everything and on the `Emerald` target's interface. Their test
presets set `UBSAN_OPTIONS` / `TSAN_OPTIONS` (stack traces, stop at the first report). On kernels
with high ASLR entropy TSan fails to start ("unexpected memory mapping"):
`sudo sysctl vm.mmap_rnd_bits=28` fixes it until the next reboot. Linux CI runs UBSan and TSan
with GCC and Clang (`.github/workflows/linux.yml`). `.github/workflows/sanitizers.yml` runs
Clang again with ASan and UBSan in one build (`debug-asan-ubsan`), and TSan in its own job,
because the two sanitizers cannot be linked together. `cmake/tsan.supp` is loaded by the
`debug-tsan` test preset. It only lists third-party noise (PulseAudio's mutex during
`SDL_Init`, a lavapipe mutex race inside `libvulkan_lvp.so`, and the LLVM JIT race
inside `libLLVM.so` on those same llvmpipe threads, and an SDL Vulkan lock-order
report in `SDL_gpu_vulkan.c` while the window is released, and a libdbus lock-order
report across `SDL_Init` / `SDL_Quit`); Emerald frames are not suppressed.

- **GCC / Clang:** `-fsanitize=address -fno-omit-frame-pointer`. On Linux with Mesa's drivers the
  sandbox reports about 50 KB of leaks from inside the unloaded GPU driver ("unknown module") at
  exit; they are not ours, so run it with `ASAN_OPTIONS=detect_leaks=0` (the tests don't need it).
- **MSVC:** `/fsanitize=address`, with incremental linking (`/INCREMENTAL:NO`) and the `/RTC`
  run-time checks taken out of the Debug flags (ASan does not work with either). Needs the
  **C++ AddressSanitizer** component: Visual Studio Installer > Modify > Individual components.
  The programs need its runtime DLL (`clang_rt.asan_dynamic-x86_64.dll`, or the `_dbg_` one for
  the debug runtime); configuring copies those from next to `cl.exe` into `build/debug-asan/bin`,
  so the sandbox and `ctest` run without changing `PATH`. If configure warns that it found no DLL,
  the component is missing. When debugging in Visual Studio, an ASan report breaks into the
  debugger at the faulty line.
