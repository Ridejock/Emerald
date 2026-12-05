# Emerald API reference for AI coding assistants

Generated from the local checkout (git HEAD 6877b3b, clean tree) on 2026-12-05. Source of truth: `include/Emerald/**` (public headers); usage confirmed in `src/`, `sandbox/src/`, `tests/`, `docs/`. Signatures below are copied from the headers; `[[nodiscard]]` is omitted (nearly all getters have it). If a name is not in this file, grep `include/` before using it. Do not invent APIs.

## 1. What Emerald is, and how a game uses it

- C++20 (CMake 3.24+; GCC 11+, Clang 14+, MSVC 2022). Static library `Emerald::Emerald`; header-only math `Emerald::Math`. Umbrella header: `#include <Emerald/Emerald.h>` (everything below except `Math/Common.h` internals; individual headers are `Emerald/<Module>/<Name>.h`).
- Platform layer: SDL3 (window, input, audio device, GPU). Rendering is **SDL GPU only** (Vulkan / D3D12 / Metal). There is no OpenGL, no software renderer, no 3D renderer. Shaders are **HLSL**, compiled at build time by SDL_shadercross to SPIR-V / DXIL / MSL through the CMake function `emerald_add_shaders(target)` (which defines `EMERALD_SHADER_FORMATS`).
- Other deps: spdlog (logging), stb (image/truetype/write), nlohmann/json (private; atlases, Tiled maps, dialogue, particles), EnTT (**always linked**: entity storage behind `World`/`Entity`; `EMERALD_WITH_ENTT` is always 1), Dear ImGui (**optional**: CMake option `EMERALD_USE_IMGUI`, preset `debug-full`; macro `EMERALD_WITH_IMGUI` is 0/1 and is a public compile definition).
- CMake options seen: `EMERALD_USE_IMGUI` (OFF), `EMERALD_MATH_SIMD` (ON), `EMERALD_PROFILER` (ON; `EM_PROFILE_*` + overlay), `EMERALD_PROFILE` (OFF; Tracy), `EMERALD_ASAN/UBSAN/TSAN`, `EMERALD_BUILD_SANDBOX/TESTS/BENCH`. Presets: `debug`, `release`, `debug-full`, `profile`, `debug-asan`, `debug-ubsan`, `debug-tsan`, `linux-release`. Build: `cmake --preset debug && cmake --build --preset debug`; sandbox: `build/debug/bin/Sandbox`.
- Using it from a game: `FetchContent_Declare(Emerald GIT_REPOSITORY https://github.com/Ridejock/Emerald.git GIT_TAG <hash>)`, `FetchContent_MakeAvailable(Emerald)`, `target_link_libraries(MyGame PRIVATE Emerald::Emerald)`, `emerald_add_shaders(MyGame)`.
- Engine-level features that exist: window + batched 2D renderer (lines, sprites, text, lights, post-effects/CRT), atlases + animation, `Camera2D`, tilemaps (Tiled `.tmj/.tsj`), platformer physics, collision + `SpatialHash`, EnTT-backed `World`, scene stack with transitions, immediate-mode `Ui`, dialogue decks, audio (mixer, music streaming, synth), saves, tweens/timers, particles, action-based input with record/replay, ImGui editor tools, profiler.
- Not present (do not use): ECS systems scheduler, 3D, physics engine beyond tile/AABB/circle/polygon helpers, scripting, networking, parent/child transform hierarchy ("an entity that follows another copies its position").

### Lifecycle (derive from `Emerald::Application`, override what you need)

```
Application(spec) -> Run():
  init SDL/window/GPU/audio/assets -> OnStart()
  per frame:
    wait for display (WaitForDisplayBeforeInput) -> poll events -> OnEvent(e) then GetScenes().OnEvent(e)
    0..N fixed steps:  OnFixedUpdate(dt)   // dt constant = 1/FixedUpdateRate (default 120 Hz), max 8 steps/frame
    OnUpdate(frameDt)                      // once per frame, real time capped at MaxFrameSeconds (0.25)
    (scenes' FixedUpdate/Update hooks run after the app's own, bottom to top)
    OnRender2D(Renderer2D&)  // record shapes/sprites (CPU only, before the render pass)
    render pass: OnRender(GpuRenderPass*) (raw GPU draws), then the recorded 2D, then ImGui on top
  Quit() / window close -> OnShutdown()   // renderer still alive here
```
- Put game logic/physics in `OnFixedUpdate(f32 dt)`; put per-frame UI/animation/camera smoothing in `OnUpdate(f32 dt)`; draw only in `OnRender2D`/`OnRender`. `OnRender2D`/`OnRender` are not called on skipped frames (e.g. minimized).
- `Run()` returns a process exit code. Command-line engine options (when `spec.Args` is set): `--gpu vulkan|d3d12|direct3d12|metal|auto`, `--frames N`, `--screenshot file`, `--capture dir`, `--record file`, `--replay file`, `--profile`, `--profile-trace file` (see `DevOptions`).
- Games usually push a first `Scene` in `OnStart` (`GetScenes().Push(std::make_unique<TitleScene>(*this))`); an app with no scenes just uses its own hooks and `GetWorld()`.
- The `On*` hooks are `protected virtual` in `Application`; the sandbox overrides them in a `protected:` section.

## 2. Conventions (all visible in the code)

- **Namespace**: everything is in `Emerald`. Sub-namespaces: `Emerald::Edit` (ImGui-free widgets), `Emerald::Paths`, `Emerald::Synth`, `Emerald::LightMath`, `Emerald::detail` (internal), `Emerald::Math` / `Emerald::Math::Detail` (SIMD/scalar impl; not for games). No `using namespace` in headers.
- **Scalar aliases** (`Core/Defines.h`): `u8 u16 u32 u64`, `i8 i16 i32 i64`, `f32 f64`, `usize` (= `std::size_t`), `isize`, and `b8` (= `bool`). They are **global** (declared outside `namespace Emerald`) so code writes `f32`, not `float`. Code uses plain `bool` for booleans, not `b8`.
- **Naming**: types, functions, methods, enumerators, public struct fields: `PascalCase` (`GetPosition()`, `WasActionPressed`, `Transform::Position`). Private members `m_PascalCase` (`m_World`). Constants `kPascalCase` (`kMaxLights`, `kEasingCount`). Getters `GetX()`, setters `SetX()`, booleans `IsX()` / `HasX()` / `WasXPressed()`. Enums are `enum class` with an explicit underlying type (`enum class Easing : u8`). Math component fields are lowercase `x y z w`. Macros: `EM_*` / `EMERALD_*`.
- **Style**: 4-space indent, function-body brace on its own line, `[[nodiscard]]` on getters, `override` on virtual hooks, `explicit` single-arg ctors, `= delete` copy on resource owners, C++20 designated initializers for option/component structs (`{.Position = p, .Rotation = a}`; **fields must be written in declaration order**).
- **Public headers are free of third-party types**, with these real exceptions: `entt::registry` / `entt::entity` in `Entity/World.h` (`World::GetRegistry()`, `Entity::GetId()`, `Application::GetRegistry()`), `spdlog::logger` from `Log::Core()/Client()`. GPU objects are opaque forward-declared structs (`GpuDevice`, `GpuTexture`, `GpuCommandBuffer`, `GpuRenderPass`, ... in `Renderer/Gpu.h`), never `SDL_GPU*` types. (Some prose in `docs/` still says `SDL_GPUDevice*`; the headers say `GpuDevice*`.)
- **Errors**: loaders return `std::optional<T>` (empty on failure, failure logged) or `bool`; `Assets::Load<T>` never fails (returns a placeholder handle, see Assets). Engine code does not `throw`; internal `assert(...)` guards programmer errors (e.g. action names must be letters, digits and `. _ -`). `Application::Run()` returns nonzero if init failed.
- **Logging** (`Core/Log.h`): macros forwarding to spdlog with `{}` fmt formatting. Engine logger: `EM_CORE_TRACE/INFO/WARN/ERROR(...)`. **Game logger: `EM_TRACE/INFO/WARN/ERROR(...)`**, e.g. `EM_INFO("Loaded {} sprites", n);`. `Log::Init(file)`/`Shutdown()` are called by `Application`; log file path = `ApplicationSpec::LogFile` (default `logs/Emerald.log` next to the exe, truncated each run, empty path = console only).
- **Profiling macros** (`Core/Profile.h`, no-ops when disabled): `EM_PROFILE_SCOPE(name)`, `EM_PROFILE_FUNCTION()`, `EM_PROFILE_FRAME()`, `EM_PROFILE_THREAD(name)`. Use `EM_PROFILE_FUNCTION();` as the first statement of hot functions (the engine does in `UpdateMovement`, `StepPlatformer`, ...). There is **no** `EM_ASSERT` macro; use `assert`.
- **Memory** (`Memory/`): `std::pmr` helpers. Aliases `PmrVector<T>`, `PmrDeque<T>`, `PmrString`, `PmrUnorderedMap<K,V>`, `PmrUnorderedSet<K>`, `PmrMap<K,V>`. `Application::GetFrameAllocator()` = per-frame arena (pointer bump, reset at start of each frame, **main thread only, never keep across frames**; overflow falls back to heap with one warning; size `ApplicationSpec::FrameArenaSize`, default 1 MiB). `GetPoolAllocator()` = unsynchronized pool for long-lived objects (main thread). `GetSharedPoolAllocator()` = synchronized pool (any thread). Example: `PmrVector<Vec2> points(GetFrameAllocator());`.
- **Threading**: `ThreadPool` (worker `std::jthread`s, queue + `std::condition_variable_any`), owned by `Application` (`GetThreadPool()`, size `ApplicationSpec::WorkerThreads`, 0 = hw threads - 1). Everything else (renderer, input, assets, ECS, audio calls, UI) is main-thread unless a header says otherwise. Don't call `WaitIdle()`/`ParallelFor()` from inside a pool task. Queued tasks are dropped at pool destruction; `Application` calls `WaitIdle()` before `OnShutdown()`.
- **Ownership**: GPU/asset resource classes are move-only (`Texture`, `Font`, `TextureAtlas`, `Tilemap`); loaded through `Assets` they are reference-counted `AssetHandle<T>`. `Sprite` holds a raw `const Texture* Source`: keep the owning handle alive (in a scene: `Keep(handle)`). Scenes are owned by the `SceneStack` as `std::unique_ptr<Scene>`. `Entity` is a cheap copyable handle (world pointer + id), not an owner. Singleton-ish systems (`Renderer`, `Input`, `Audio`, `Assets`, `SceneStack`, `World`, `ThreadPool`) are owned by `Application` and fetched by getters, returned as references.
- **Units/coordinates**: angles are **radians** everywhere (`Transform2D::Rotation`, `SpriteOptions::Rotation`, `Camera2D::SetRotation`, `Light` angles, particle `Angle`); positive rotation turns +X toward +Y = clockwise on screen in y-down pixel space. Colors are `Vec4` RGBA floats 0..1 (`Vec3` RGB for lights/ambient/transition; `Color{R,G,B,A}` struct only for `ClearColor`). Time in seconds (`f32`), except Profiler values (ms) and audio fades (`fadeMs`, milliseconds). `Mat4`: column vectors, column-major, left-handed, depth 0..1. 2D rendering uses `Mat4::OrthoPixelSpace(w, h)`: (0,0) top-left, **+Y down**; mouse/window coordinates use the same space.

## 3. Module API

Include path `Emerald/<Module>/<File>.h`. All in `namespace Emerald` unless stated. Types are in the order a game meets them.

### 3.1 Core

**Application** (`Core/Application.h`)
```cpp
struct ApplicationSpec {
  WindowSpec Window; Color ClearColor{0.07f,0.094f,0.086f,1.0f};
  ShaderFormat ShaderFormats = Spirv|Dxil|Msl;   // set: ShaderFormatFromMask(EMERALD_SHADER_FORMATS)
  std::span<char* const> Args;                   // spec.Args = {argv, static_cast<usize>(argc)}; must outlive ctor
  u64 MaxFrames = 0;  f64 FixedUpdateRate = 120.0;  u32 MaxFixedStepsPerFrame = 8;  f32 MaxFrameSeconds = 0.25f;
  bool WaitForDisplayBeforeInput = true;  bool InterpolateRendering = true;
  std::filesystem::path LogFile = Log::DefaultFile;  u32 WorkerThreads = 0;  usize FrameArenaSize = 1024*1024;
};
class Application {
  explicit Application(const ApplicationSpec& spec = {});  virtual ~Application();
  int Run();  void Quit();
  Window& GetWindow();  Renderer& GetRenderer();  Renderer2D& GetRenderer2D();  Input& GetInput();  Audio& GetAudio();  Assets& GetAssets();
  SceneStack& GetScenes();  PostChain& GetPostChain();  World& GetWorld();  entt::registry& GetRegistry();  ThreadPool& GetThreadPool();
  void SetTextInputEnabled(bool enabled);  std::span<const std::string> GetTextInput() const;   // UTF-8 strings committed since last frame
  u64 GetFrameCount() const;  const DevOptions& GetDevOptions() const;  u64 GetSeed() const;  bool IsReplaying() const;
  bool IsImGuiVisible() const;  void SetImGuiVisible(bool visible);                          // F1 toggles; no-ops without ImGui
  bool SetCrtEnabled(bool enabled);  bool IsCrtEnabled() const;  CrtParams& GetCrtParams();
  Vec2i GetWindowSize() const;  Vec2i GetWindowSizeInPixels() const;                        // window units / pixels (differ on HiDPI)
  f32 GetFixedDeltaSeconds() const;  f32 GetFixedUpdateAlpha() const;  f32 GetRenderAlpha() const;
  void SetInterpolateRendering(bool on);  bool IsInterpolatingRendering() const;
  std::pmr::memory_resource* GetFrameAllocator();  const FrameArena& GetFrameArena() const;
  std::pmr::memory_resource* GetPoolAllocator();  std::pmr::memory_resource* GetSharedPoolAllocator();  TrackingResource::Stats GetPoolStats() const;
protected:   // hooks (all optional, default empty)
  virtual void OnStart();  virtual void OnEvent(const Event&);  virtual void OnFixedUpdate(f32 dt);  virtual void OnUpdate(f32 dt);
  virtual void OnRender2D(Renderer2D&);  virtual void OnRender(GpuRenderPass*);  virtual void OnImGui();  virtual void OnShutdown();
};
```
- `GetSeed()`: seed your RNGs from it so `--replay` runs match. `GetRenderAlpha()` = fixed alpha, or 1 with interpolation off; pass it to `DrawSprites`/`Camera2D::SetRenderAlpha`.
- Example window size: `const Vec2 size(GetWindowSize());` (`Vec2i` converts to `Vec2` with an explicit cast).

**Window** (`Core/Window.h`): `struct WindowSpec { std::string Title = "Emerald"; u32 Width = 1280; u32 Height = 720; bool Resizable = true; bool VSync = true; bool Fullscreen = false; };` `class Window { explicit Window(const WindowSpec&); bool IsValid() const; NativeWindow* GetNativeWindow() const; bool SetCursorVisible(bool); bool IsCursorVisible() const; const WindowSpec& GetSpec() const; Vec2i GetSize() const; Vec2i GetSizeInPixels() const; bool SetFullscreen(bool); bool IsFullscreen() const; bool SetIcon(const Image&); void SetTextInputEnabled(bool); bool IsTextInputEnabled() const; };`

**Events** (`Core/Event.h`): `OnEvent(const Event& e)`; check `e.Type` then the matching union member.
```cpp
enum class EventType : u8 { None, Quit, WindowCloseRequested, WindowResized, WindowFocusGained, WindowFocusLost, WindowMouseEntered,
  WindowMouseLeft, WindowFullscreenChanged, KeyDown, KeyUp, TextInput, MouseButtonDown, MouseButtonUp, MouseMoved, MouseWheel,
  GamepadAdded, GamepadRemoved, GamepadButtonDown, GamepadButtonUp, GamepadAxisMoved };
struct Event { EventType Type; union { KeyEvent Key; TextEvent Text; MouseButtonEvent MouseButton; MouseMotionEvent MouseMotion;
  MouseWheelEvent Wheel; GamepadDeviceEvent Gamepad; GamepadButtonEvent GamepadButton; GamepadAxisEvent GamepadAxis;
  WindowSizeEvent WindowSize; FullscreenEvent Fullscreen; }; };
struct KeyEvent { Key Code; KeyMod Mods; bool Down; bool Repeat; };   struct TextEvent { const char* Text; };
struct MouseButtonEvent { MouseButton Button; Vec2 Position; u8 Clicks; bool Down; };   struct MouseMotionEvent { Vec2 Position; Vec2 Delta; };
struct MouseWheelEvent { Vec2 Notches; };   struct WindowSizeEvent { i32 Width; i32 Height; };   struct FullscreenEvent { bool Fullscreen; };
struct GamepadDeviceEvent { GamepadId Id; };  struct GamepadButtonEvent { GamepadId Id; GamepadButton Button; bool Down; };  struct GamepadAxisEvent { GamepadId Id; GamepadAxis Axis; f32 Value; };
```
Union members are named like their types (`e.Key.Code == Key::Escape` works; inside `Event` scope the name `Key` is the member). Prefer action-based `Input` over raw events for gameplay.

**FixedTimestep** (`Core/FixedTimestep.h`, used by Application): `u64 ClampFrameTime(u64 elapsedNs, f32 maxSeconds)`; `class FixedTimestep { explicit FixedTimestep(f64 rateHz = 120.0, u32 maxSteps = 8); u32 Advance(u64 elapsedNs); u64 GetStepNanoseconds() const; f32 GetStepSeconds() const; f32 GetAlpha() const; };`

**DevOptions** (`Core/DevOptions.h`): `struct DevOptions { u64 Frames; std::filesystem::path Screenshot, CaptureDir; f64 CaptureFps = 60.0; std::filesystem::path Record, Replay; bool Profile; std::filesystem::path ProfileTrace; };` `DevOptions ParseDevOptions(std::span<char* const> args);`

**Paths** (`Core/Paths.h`, `namespace Emerald::Paths`): `std::filesystem::path GetBasePath();` (exe folder, where assets live) `std::filesystem::path GetPrefPath(std::string_view org, std::string_view app);` (per-user writable folder; empty on failure). `Core/Platform.h`: `bool IsSteamDeck();`

**Log** (`Core/Log.h`): `class Log { static constexpr const char* DefaultFile = "logs/Emerald.log"; static void Init(const std::filesystem::path& file = DefaultFile); static void Shutdown(); static std::shared_ptr<spdlog::logger>& Core(); static std::shared_ptr<spdlog::logger>& Client(); static const std::filesystem::path& GetFilePath(); };` plus the `EM_*` macros from section 2.

**ThreadPool** (`Core/ThreadPool.h`):
```cpp
class ThreadPool { explicit ThreadPool(u32 threadCount = 0, std::string namePrefix = "Emerald-W");
  static u32 DefaultThreadCount();  u32 GetThreadCount() const;
  template <typename F> std::future<std::invoke_result_t<std::decay_t<F>&>> Submit(F&& task);   // any callable -> future
  void WaitIdle();  template <typename F> void ParallelFor(usize count, F&& fn); };               // fn(usize i); caller runs a chunk too
```
**Profiler** (`Core/Profiler.h`; singleton `Profiler::Get()`; overlay toggled with F3 and Chrome trace with F4 in the sandbox): `SetEnabled/IsEnabled`, `SetOverlayVisible/IsOverlayVisible/ToggleOverlay`, `SetTracePath(std::filesystem::path)`, `const ProfileSnapshot& GetSnapshot() const` (`FrameMs`, `AverageMs`, `GpuMs`, `DrawCalls`, `Lines`, `Sprites`, `ArenaBytes`, `PoolBytes`, ...), `std::string ExportChromeTrace() const`, `bool SaveChromeTrace(const std::filesystem::path&) const`, `DrawImGui()`, `DrawOverlay(Renderer2D&, f32 pixelWidth, f32 pixelHeight) const`, `Clear()`. Use the `EM_PROFILE_*` macros rather than `BeginScope/EndScope`.

### 3.2 Memory (`Memory/`)
`FrameArena final : std::pmr::memory_resource { explicit FrameArena(usize capacity); void Reset(); Stats GetStats() const; struct Stats { Capacity, BytesUsed, Allocations, LastFrameBytes, PeakBytes, OverflowBytes (usize); u64 OverflowFrames; }; }`. `TrackingResource final : std::pmr::memory_resource { explicit TrackingResource(std::pmr::memory_resource* upstream = std::pmr::new_delete_resource()); Stats GetStats() const; std::pmr::memory_resource* GetUpstream() const; struct Stats { BytesInUse, PeakBytes, AllocationsInUse, TotalAllocations }; }`. Aliases in `PmrTypes.h` (see section 2). `Memory/Memory.h` is an umbrella header only.

### 3.3 Math (`Math/`, header-only, `namespace Emerald`, `#include <Emerald/Math/Math.h>`)
- Constants: `Pi`, `TwoPi`, `HalfPi` (f32), `Epsilon = 1e-5f`. Scalars: `constexpr f32 ToRadians(f32 degrees)`, `ToDegrees(f32 radians)`, `template <typename T> constexpr T Clamp(T value, T lo, T hi)`, `Min(T,T)`, `Max(T,T)`, `constexpr f32 Lerp(f32 a, f32 b, f32 t)`, `bool NearlyEqual(f32 a, f32 b, f32 epsilon = Epsilon)`, `NearlyEqualRelative(...)`, `NearlyZero(f32 value, f32 epsilon = Epsilon)`, `f32 LerpAngle(f32 a, f32 b, f32 t)`.
- `Vec2 {f32 x, y}`: ctors `Vec2()`, `Vec2(f32 x, f32 y)`, `explicit Vec2(f32 s)`; `+= -= *= (f32) /= (f32)`, `==`. Free: `+ - (binary and unary) * / (Vec2*Vec2 and Vec2*f32, f32*Vec2, Vec2/f32)`, `f32 Dot(a,b)`, `f32 Cross(a,b)` (2D scalar), `f32 LengthSquared(v)`, `f32 Length(v)`, `f32 Distance(a,b)`, `Vec2 Normalize(v)`, `Vec2 Lerp(a,b,t)`, `Vec2 Min(a,b)`, `Vec2 Max(a,b)` (component-wise), `bool NearlyEqual(a,b,epsilon)`. `Vec2i {i32 x, y}`: `Vec2i(i32,i32)`, `+= -=`, `==`, `explicit operator Vec2() const`, free `+ - * (i32)`.
- `Vec3 {x,y,z}`: ctors `Vec3()`, `Vec3(x,y,z)`, `explicit Vec3(f32 s)`, `Vec3(const Vec2& xy, f32 z)`; `Vec2 XY() const`; same operators/functions as Vec2 but `Vec3 Cross(a,b)`. `Vec4 {x,y,z,w}` (`alignas(16)`, SSE): ctors `Vec4(x,y,z,w)`, `explicit Vec4(f32 s)`, `Vec4(const Vec3& xyz, f32 w)`, `Vec4(const Vec2& xy, f32 z, f32 w)`; `XY()`, `XYZ()`; same operator set plus `Dot, LengthSquared, Length, Normalize, Lerp, Min, Max, NearlyEqual`.
- `Mat4` (`alignas(16)`, `f32 Elements[16]`, column-major): `Mat4()` = identity, `Mat4(c0,c1,c2,c3)` (Vec4 columns); statics `FromRows(r0..r3)`, `Identity()`, `Translate(Vec3|Vec2)`, `Scale(Vec3|Vec2|f32)`, `RotateZ(f32 radians)`, `Rotate(f32 radians, const Vec3& axis)`, `Ortho(left,right,bottom,top,zNear=-1,zFar=1)`, `OrthoPixelSpace(f32 width, f32 height)`, `Perspective(fovY, aspect, zNear, zFar)`, `LookAt(eye,target,up)`; members `Vec4 Column(usize) const`, `Vec4 Row(usize) const`, `void SetColumn(usize, const Vec4&)`. Free: `Mat4 * Mat4`, `Mat4 * Vec4`, `*=`, `Vec3 TransformPoint(const Mat4&, const Vec3&)`, `TransformDirection`, `void TransformBatch(const Mat4&, std::span<const Vec4> in, std::span<Vec4> out)`, `Transpose`, `Determinant`, `Inverse`, `NearlyEqual(Mat4,Mat4,epsilon)`. Compose right-to-left: `Projection * Translate * RotateZ * Scale`.
- `Interpolated<T>` (render interpolation helper): `Interpolated()`, `explicit Interpolated(const T&)`, `void BeginStep()` (Previous = Current; call at the start of each fixed step), `void Set(const T&)` (Current), `void Snap(const T&)` / `Snap()` (no blend; teleports), `T Get(f32 alpha) const`; fields `Previous`, `Current`. `InterpolatedAngle : Interpolated<f32>` (shortest-arc `Get`).

### 3.4 Input (`Input/`)
Action-based: bind names to devices once, query names in game code. Get it with `Application::GetInput()` (type `Input&`). Action/axis names: letters, digits, `. _ -` only (debug assert; they are also the save-file keys). Unknown names are "not down"/0.

```cpp
class Input {   // Input(const Keyboard&, Gamepads&, const Mouse* = nullptr) is built by Application
  // bind (several calls add more keys/pairs to the same name)
  void BindAction(std::string_view action, std::initializer_list<Key> keys);          // also {GamepadButton...} and {MouseButton...}
  void BindAxis(std::string_view axis, Key negative, Key positive);                    // -1 / +1
  void BindAxis(std::string_view axis, GamepadButton negative, GamepadButton positive);
  void BindAxis(std::string_view axis, GamepadAxis analog, f32 scale = 1.0f);          // deadzoned stick/trigger
  // rebind (replaces only that device kind's bindings for the name; pad stays when you rebind keys)
  void RebindAction(std::string_view action, std::initializer_list<Key> keys);         // + GamepadButton / MouseButton / std::span<const T> overloads
  void RebindAxis(std::string_view axis, Key negative, Key positive);                  // + GamepadButton pair, GamepadAxis, spans of AxisPair<T>
  void Unbind(std::string_view name);
  bool TryRebindAction(std::string_view action, std::span<const Key> keys);            // refuses if the action would have nothing on any device; also GamepadButton/MouseButton spans
  bool IsActionBound(std::string_view action) const;
  Snapshot SaveSnapshot() const;  void RestoreSnapshot(const Snapshot& snapshot, std::span<const std::string_view> names = {});
  std::span<const Key> GetActionKeys(std::string_view action) const;  // also GetActionButtons (GamepadButton), GetActionMouseButtons
  std::span<const AxisPair<Key>> GetAxisKeyPairs(std::string_view axis) const;  // also GetAxisButtonPairs, GetAxisAnalogs -> AxisAnalog
  std::vector<std::string_view> FindActionsUsing(Key key) const;                        // also GamepadButton / MouseButton overloads
  // query
  bool IsActionDown(std::string_view action) const;        // held
  bool WasActionPressed(std::string_view action) const;    // went down since last frame (OnUpdate) / last fixed step (OnFixedUpdate)
  bool WasActionReleased(std::string_view action) const;
  f32  GetAxis(std::string_view axis) const;               // -1..+1 (keys give -1/0/+1)
  void SetBlocked(bool blocked);  bool IsBlocked() const;  // SceneStack blocks it for unfocused scenes
  void Rumble(f32 low, f32 high, u32 milliseconds);        // motors 0..1
  const Keyboard& GetKeyboard() const;  const Mouse& GetMouse() const;  Gamepads& GetGamepads();  const Gamepads& GetGamepads() const;
  // record/replay plumbing: InputNames GetNames() const; InputSample Capture(const InputNames&) const; void SetReplay(const InputSample*, const InputNames*); bool IsReplaying() const;
};
template <typename T> struct AxisPair { T Negative; T Positive; };    struct AxisAnalog { GamepadAxis Axis; f32 Scale; };
```
- "Pressed/released" follow `ButtonStates` rules: since the previous frame inside `OnUpdate`, since the previous fixed step inside `OnFixedUpdate`. Query the same kind of event in the same hook you consume it in (e.g. jump press in `OnFixedUpdate` for physics).
- `ButtonStates<usize Count>` (internal helper): `IsDown(i)`, `WasPressed(i)`, `WasReleased(i)`, `Set(i, down)`, `ReleaseAll()`, `BeginFrame()`, `BeginFixedStep()`, `EndFixedStep()`.
- `Keyboard`: `bool IsKeyDown(Key) const`, `WasKeyPressed(Key)`, `WasKeyReleased(Key)`, `std::optional<Key> GetPressedKey() const` (rebind UIs). `Mouse`: `IsButtonDown(MouseButton)`, `WasButtonPressed(MouseButton)`, `WasButtonReleased(MouseButton)`, `Vec2 GetPosition() const` (window units), `bool HasMoved() const`, `bool IsInWindow() const`, `Vec2 GetWheel() const`. (`On*`/`BeginFrame`/`ReleaseAll` members are fed by Application.)
- `enum class Key : u16`: `Unknown`, `A`..`Z` (4..29, contiguous), `Num1`..`Num9`, `Num0`, `Enter`, `Escape`, `Backspace`, `Tab`, `Space`, `Minus`, `Semicolon`, `Apostrophe`, `Comma`, `F1`..`F12`, `Right`, `Left`, `Down`, `Up`, `KpEnter`, `LeftCtrl`, `LeftShift`, `LeftAlt`, `RightCtrl`, `RightShift`, `RightAlt`. Numbers are stable (saved bindings). `constexpr Key LetterKey(i32 index)` (0 = A). `kKeyCount = 512`. `enum class KeyMod : u16 { None, LShift, RShift, Level5, LCtrl, RCtrl, LAlt, RAlt, LGui, RGui, Num, Caps, Mode, Scroll, Ctrl, Shift, Alt, Gui }` with `|`, `&`, `bool HasKeyMod(KeyMod mods, KeyMod flag)`.
- `enum class MouseButton : u8 { Left = 1, Middle, Right, X1, X2 }`.
- `enum class GamepadButton : u8 { South, East, West, North, Back, Guide, Start, LeftStick, RightStick, LeftShoulder, RightShoulder, DPadUp, DPadDown, DPadLeft, DPadRight, Misc1, RightPaddle1, LeftPaddle1, RightPaddle2, LeftPaddle2, Touchpad, Misc2..Misc6, LeftTrigger, RightTrigger, LeftStickUp, LeftStickDown, LeftStickLeft, LeftStickRight, RightStickUp, RightStickDown, RightStickLeft, RightStickRight, Count }` (South = A/Cross, East = B/Circle, West = X/Square, North = Y/Triangle). `enum class GamepadAxis : u8 { LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger, Count }` (stick +Y is down). `using GamepadId = u32`.
- `Gamepads` (via `input.GetGamepads()`): `IsButtonDown(GamepadButton)`, `WasButtonPressed`, `WasButtonReleased`, `std::optional<GamepadButton> GetPressedButton() const`, `f32 GetAxis(GamepadAxis)` (deadzoned, any pad), `usize GetCount() const`, `const PadInfo& GetInfo(usize pad) const` (`PadInfo { GamepadId Id; std::string Name; GamepadType Type; }`), `f32 GetRawAxis(usize pad, GamepadAxis)`, `f32 GetAxis(usize pad, GamepadAxis)`, `GamepadType GetLastUsedType() const`, `bool LastUsedIsSteamDeck() const`, `const char* GetButtonLabel(GamepadButton) const` (per-controller label), `void Rumble(f32 low, f32 high, u32 ms)`, `const GamepadSettings& GetSettings() const`, `void SetSettings(const GamepadSettings&)`. `GamepadSettings { f32 StickDeadzone = 0.2f; bool RadialDeadzone = true; f32 TriggerDeadzone = 0.1f; f32 ButtonThreshold = 0.5f; }`. `enum class GamepadType : i32 { Unknown, Standard, Xbox360, XboxOne, PS3, PS4, PS5, SwitchPro, JoyConLeft, JoyConRight, JoyConPair, GameCube }`. Free: `f32 ApplyDeadzone(f32 value, f32 deadzone)`, `Vec2 ApplyRadialDeadzone(Vec2 stick, f32 deadzone)`, `const char* GetGamepadTypeName(GamepadType)`, `const char* GetGamepadButtonLabel(GamepadButton, GamepadType)`, `bool IsSteamDeckGamepad(std::string_view name, u16 vendor = 0, u16 product = 0)`, `const char* GetSteamDeckButtonLabel(GamepadButton)`.
- **InputBindings.h** (settings persistence): `std::string GetKeyName(Key)`, `std::optional<Key> FindKey(std::string_view)`, `std::string_view GetGamepadButtonName(GamepadButton)`, `FindGamepadButton`, `GetMouseButtonName`, `FindMouseButton`, `std::string GetKeyLabel(Key)`, `bool SaveBindings(const Input&, SaveData&, std::span<const std::string_view> actions, std::string_view prefix = "input")`, `bool LoadBindings(Input&, const SaveData&, std::span<const std::string_view> actions, std::string_view prefix = "input")`, `SaveAxisBindings`, `LoadAxisBindings` (same shape, `axes`).
- **InputRecording.h** (deterministic record/replay, driven by `--record/--replay`; rarely touched by games): `InputRecording` (`ToText()`, `FromText`, `Save(path)`, `Load(path)`), `InputSession` (`StartRecording`, `StartReplay`, `Stop`, `IsRecording`, `IsReplaying`, `HasDiverged`), `InputNames`, `InputSample`.

### 3.5 Entity / ECS (`Entity/`, backed by EnTT)
`World` owns entities; `Entity` is a handle. A scene usually owns its own `World m_World;` (non-copyable, non-movable); `Application::GetWorld()` is an app-wide one.
```cpp
class Entity {   // default-constructed = invalid
  bool IsValid() const;  explicit operator bool() const;   // exists and not doomed
  template <typename T, typename... Args> decltype(auto) Add(Args&&... args) const;   // add OR replace; returns T& (nothing for empty tag structs)
  template <typename T> T& Get() const;        // must exist
  template <typename T> T* TryGet() const;     // null if missing
  template <typename T> bool Has() const;
  template <typename T> void Remove() const;
  void Destroy() const;                        // deferred (see World::Destroy)
  World* GetWorld() const;  entt::entity GetId() const;  u32 ToU32() const;   // ToU32: unique among living entities; for logs, maps, SpatialHash
  bool operator==(const Entity&) const = default;
};
class World {
  Entity Spawn();
  void Destroy(Entity entity);   // marks: IsValid() false, Each skips it, components stay until Flush; safe inside Each
  void Flush();                  // really destroys marked entities; call once per frame where nothing iterates
  void Clear();                  // destroys all now (not from inside Each)
  void SnapTransform(Entity entity);   // render interpolation: draw at Transform now (after teleport)
  template <typename... Ts, typename Fn> void Each(Fn&& fn);   // fn(Entity, Ts&...) for living entities having ALL Ts
  Entity Wrap(entt::entity id);  usize GetCount() const;  usize GetPendingDestroyCount() const;
  u64 GetSpawnedTotal() const;  u64 GetDestroyedTotal() const;
  entt::registry& GetRegistry();  const entt::registry& GetRegistry() const;   // escape hatch
};
```
- `Each` callback signature: `[&](Emerald::Entity e, Transform& t, const Velocity& v) { ... }` (components after the entity; `const` refs ok). Component data types only in `Ts`; test empty tag structs with `e.Has<Tag>()`. Order unspecified.
- A kept handle (a target, a parent) must be checked with `IsValid()`, not `TryGet()`: a destroyed-but-unflushed entity still answers `Get/TryGet/Has` until `Flush`.

**Built-in components** (`Entity/Components.h`; component = plain struct): `using Transform = Transform2D;` (`Vec2 Position; f32 Rotation (radians); Vec2 Scale{1,1}`; `Vec2 Apply(const Vec2& point) const`), `PreviousTransform { Transform Value; bool Valid; }` (opt-in interpolation), `Velocity { Vec2 Linear; f32 Angular; }` (units/s and rad/s), `SpriteRenderer { Sprite Image; SpriteOptions Options; i32 Layer = 0; }` (an `Animator` on the same entity overrides `Image`), `Collider { ColliderShape Shape (Circle|Box); f32 Radius; Vec2 HalfSize; Vec2 Offset; u32 Layer = 1u; u32 Mask = ~0u; static Collider MakeCircle(f32 radius, u32 layer = 1u, u32 mask = ~0u); static Collider MakeBox(Vec2 halfSize, u32 layer = 1u, u32 mask = ~0u); Aabb GetBounds(Vec2 position) const; }`, and `Animator` (Renderer/Animation.h) is itself a component.

**Systems** (`Entity/Systems.h`, free functions you call yourself, there is no scheduler):
```cpp
void StorePreviousTransforms(World& world);   // PreviousTransform = Transform; start of each fixed step, before moving
void UpdateMovement(World& world, f32 dt);    // Transform += Velocity * dt (position and rotation)
void UpdateAnimation(World& world, f32 dt);   // advances every Animator (fires OnFinished/OnLoop)
struct CollisionEvent { Entity A; Entity B; Contact Hit; };   // Hit.Normal points A->B; moving B by Normal*Depth separates; A has smaller id
class CollisionSystem { explicit CollisionSystem(f32 cellSize = 64.0f, std::optional<Vec2> wrapSize = std::nullopt);
  std::span<const CollisionEvent> Update(World& world);   // sorted by (A,B), valid until next Update; colliders touch when each Layer is in the other's Mask
  std::span<const CollisionEvent> GetEvents() const;  const SpatialHash& GetBroadphase() const;  usize GetCandidateCount() const; };
struct DrawSpritesOptions { bool SortByY = true; std::optional<Rect2D> Visible{}; std::pmr::memory_resource* Scratch = nullptr; f32 Alpha = 1.0f; f32 SnapDistance = 512.0f; };
u32 DrawSprites(World& world, Renderer2D& r, const DrawSpritesOptions& options = {});   // every Transform+SpriteRenderer, by Layer then y; returns count drawn; call between r.Begin/End
```

### 3.6 Renderer (`Renderer/`)
**Renderer2D** (`Application::GetRenderer2D()`; you only record in `OnRender2D`). Draw in call order (later = on top); consecutive same-kind draws batch (group sprites by texture/atlas). Straight alpha blending, optional additive; no depth buffer. All colors `const Vec4&` RGBA 0..1.
```cpp
struct Transform2D { Vec2 Position{}; f32 Rotation = 0.0f; Vec2 Scale{1.0f,1.0f}; Vec2 Apply(const Vec2& point) const; };   // world = Position + Rotate(point*Scale, Rotation)
enum class BlendMode : u8 { Alpha, Additive };
class Renderer2D {
  void Begin(const Mat4& viewProjection, const PixelRect& clip = {});   // a batch: one projection + optional pixel clip
  void Begin(const Camera2D& camera);                                   // camera VP, clipped to its viewport
  void End();
  void SetBlendMode(BlendMode mode);  BlendMode GetBlendMode() const;   // Begin resets to Alpha
  void DrawLine(const Vec2& a, const Vec2& b, const Vec4& color);
  void DrawPolyline(std::span<const Vec2> points, const Vec4& color, const Transform2D& transform = {}, bool closed = false);
  void DrawPolygon(std::span<const Vec2> points, const Vec4& color, const Transform2D& transform = {});   // closed outline
  void DrawCircle(const Vec2& center, f32 radius, const Vec4& color, u32 segments = 32);                  // outline
  void DrawRect(const Vec2& topLeft, const Vec2& size, const Vec4& color);                                // outline
  void FillRect(const Vec2& topLeft, const Vec2& size, const Vec4& color);                                // filled (a sprite)
  void FillPanel(const Vec2& topLeft, const Vec2& size, const Vec4& fill, const Vec4& edge);
  void DrawMeter(const Vec2& topLeft, const Vec2& size, f32 amount, const Vec4& color);                   // amount 0..1
  void DrawFrame(const Vec2& topLeft, const Vec2& size, f32 thickness, const Vec4& color);                // band outside the rect
  void DrawSprite(const Sprite& sprite, const Vec2& position, const SpriteOptions& options = {});         // also (const Texture&, ...) and (const Animator&, ...)
  void DrawString(const Font& font, std::string_view text, const Vec2& position, const Vec4& color, f32 scale = 1.0f, TextAlign align = TextAlign::Left);
  // lighting (off by default): sprites drawn while enabled are lit; lines are not
  void SetLightingEnabled(bool enabled);  bool IsLightingEnabled() const;  void SetAmbient(const Vec3& rgb);  const Vec3& GetAmbient() const;
  void ClearLights();  bool AddLight(const Light& light);  std::span<const Light> GetLights() const;   // false at kMaxLights (8)
  u32 GetLineCount() const; u32 GetLastFrameLineCount() const; u32 GetSpriteCount() const; u32 GetLastFrameSpriteCount() const; u32 GetLastFrameDrawCalls() const;
  static u32 PackColor(const Vec4& color);
  // engine-side: Init(GpuDevice*, GpuTextureFormat), Shutdown(), Upload(GpuCommandBuffer*), Render(...), Clear()
};
```
- `DrawSprite`: `position` is where the sprite's `Origin` (default center) goes. `DrawString`: `position` is top-left for `Left`, top-center/top-right for `Center`/`Right`; `'\n'` starts a new line; UTF-8.
- Typical frame: `r.Begin(camera); world draws; r.End(); r.Begin(Mat4::OrthoPixelSpace(w, h)); HUD; r.End();`.

**Sprite / Texture / Atlas**
```cpp
struct TextureRegion { Vec2 Position{}; Vec2 Size{}; };     // pixels, top-left origin
struct Sprite { const Texture* Source = nullptr; TextureRegion Region{}; static Sprite FromTexture(const Texture& texture); Sprite Crop(const Vec2& offset, const Vec2& size) const; };
struct SpriteOptions { Vec2 Size{}; Vec2 Scale{1,1}; f32 Rotation = 0; Vec2 Origin{0.5f,0.5f}; Vec4 Tint{1,1,1,1}; bool FlipX = false; bool FlipY = false; bool PixelSnap = false; const Texture* NormalMap = nullptr; };   // declaration order matters for designated init; Size 0 = region size * Scale
enum class TextureFilter : u8 { Nearest, Linear };  enum class TextureWrap : u8 { Clamp, Repeat };
struct TextureOptions { TextureFilter Filter = TextureFilter::Nearest; TextureWrap Wrap = TextureWrap::Clamp; };
class Texture {   // move-only
  static std::optional<Texture> Create(GpuDevice* device, const Image& image, const TextureOptions& options = {});
  static std::optional<Texture> Load(GpuDevice* device, const std::filesystem::path& path, const TextureOptions& options = {});
  static Texture CreateWithoutGpu(u32 width, u32 height);
  u32 GetWidth() const; u32 GetHeight() const; Vec2 GetSize() const; u32 GetId() const; bool HasGpuTexture() const; GpuTexture* GetGpuTexture() const; GpuSampler* GetSampler() const; };
class TextureAtlas {   // PNG + JSON {"name": {"x":,"y":,"w":,"h":}} (+ optional "animations")
  static std::optional<TextureAtlas> Load(GpuDevice* device, const std::filesystem::path& image, const std::filesystem::path& json, const TextureOptions& options = {});
  static TextureAtlas Create(Texture texture, RegionMap regions, const AnimationDefMap& animations = {});   static TextureAtlas CreatePlaceholder(Texture texture);
  std::optional<Sprite> Find(std::string_view name) const;  Sprite Get(std::string_view name) const;  bool Contains(std::string_view name) const;
  const Animation* FindAnimation(std::string_view name) const;  const Animation& GetAnimation(std::string_view name) const;
  const AnimationMap& GetAnimations() const;  const std::vector<std::string>& GetMissingFrames() const;  const Texture& GetTexture() const;  const RegionMap& GetRegions() const;  bool IsPlaceholder() const;
  void ReplaceWith(TextureAtlas&& other);  static std::optional<RegionMap> ParseRegions(std::string_view json);  static AnimationDefMap ParseAnimations(std::string_view json); };
struct Image { i32 Width, Height; std::vector<u8> Pixels; static std::optional<Image> LoadFromFile(const std::filesystem::path&); static std::optional<Image> LoadFromMemory(const u8* data, usize size); bool SavePNG(const std::filesystem::path&) const; };   // Assets/Image.h
```
Atlas JSON animations: `"animations": { "walk": { "pattern": "hero_walk_{}", "duration": 0.12 }, "idle": { "frames": ["a","b"], "durations": [1.6, 0.12] }, "jump": { ..., "mode": "once" } }` (`mode`: loop | once | pingpong). `AnimationDef { Frames, Pattern, From = 0, To = -1, Duration = 0.1f, Durations, Mode }`.

**Animation** (`Renderer/Animation.h`)
```cpp
enum class AnimationMode : u8 { Loop, Once, PingPong };
struct AnimationFrame { Sprite Image; f32 Duration = 0.1f; };
struct Animation { std::string Name; std::vector<AnimationFrame> Frames; AnimationMode Mode = AnimationMode::Loop; f32 GetCycleDuration() const; };
class Animator {   // also an ECS component
  void Play(const Animation& animation, bool restart = false);   // no restart if already playing it
  void Stop(); void Resume(); void SetSpeed(f32 speed); f32 GetSpeed() const; void Update(f32 dt);
  bool IsPlaying() const; bool IsFinished() const; const Animation* GetAnimation() const;
  u32 GetFrameIndex() const; f32 GetFrameTime() const; u32 GetLoopCount() const; Sprite GetSprite() const;
  std::function<void(const Animation&)> OnFinished;  std::function<void(const Animation&)> OnLoop; };
```
The `Animator` stores a pointer to the `Animation`; keep the atlas alive (hot reload keeps pointers valid).

**Camera2D** (`Renderer/Camera2D.h`): looks at `Position` (view center), shows `ViewSize` world units at zoom 1, fitted + letterboxed into the target. `struct Rect2D { Vec2 Min{}; Vec2 Max{}; };` `struct Viewport { Vec2 Position, Size; };`
```cpp
class Camera2D { explicit Camera2D(const Vec2& viewSize = {1280.0f, 720.0f});
  struct FollowParams { Vec2 DeadZone{}; f32 Damping = 8.0f; };  struct ShakeParams { f32 MaxOffset = 12.0f; f32 MaxAngle = 0.04f; f32 Frequency = 18.0f; f32 Decay = 1.5f; bool Enabled = true; };
  void SetPosition(const Vec2&); Vec2 GetPosition() const; void SetZoom(f32); f32 GetZoom() const; void SetRotation(f32 radians); f32 GetRotation() const;
  void SetViewSize(const Vec2&); Vec2 GetViewSize() const; void SetTargetSize(const Vec2& pixels); Vec2 GetTargetSize() const;   // target = render target in pixels
  void SetBounds(const Rect2D&); void ClearBounds(); const std::optional<Rect2D>& GetBounds() const;
  FollowParams& GetFollowParams(); ShakeParams& GetShakeParams();
  void Follow(const Vec2& target, f32 dt);  void AddTrauma(f32 amount);  f32 GetTrauma() const;  void Update(f32 dt);     // call Follow then Update each fixed step
  void SetRenderAlpha(f32 alpha); void ClearRenderAlpha(); void Snap(); void SetPixelSnap(bool); bool GetPixelSnap() const;
  Vec2 GetEyePosition() const; Vec2 GetEyePosition(f32 alpha) const; f32 GetEyeRotation() const; Viewport GetViewport() const; PixelRect GetClip() const; f32 GetPixelsPerUnit() const;
  Mat4 GetView() const; Mat4 GetViewProjection() const; Vec2 ScreenToWorld(const Vec2& pixel) const; Vec2 WorldToScreen(const Vec2& world) const; Rect2D GetVisibleBounds() const; };
```
**Text**: `struct GlyphRange { u32 First, Count; }`, `kAsciiGlyphs{32,95}`, `kLatin1Glyphs{160,96}`, `enum class TextAlign : u8 { Left, Center, Right }`, `struct FontOptions { f32 Size = 32.0f; std::vector<GlyphRange> Ranges{kAsciiGlyphs}; u32 Oversample = 2; TextureFilter Filter = TextureFilter::Linear; }`, `class Font` (move-only, stb_truetype baked atlas): `static std::optional<Font> Load(GpuDevice*, const std::filesystem::path&, const FontOptions& = {})`, `LoadFromMemory(GpuDevice*, std::span<const u8>, const FontOptions& = {})`, `static Font CreatePlaceholder(GpuDevice*, const FontOptions&)`, `f32 GetSize()/GetAscent()/GetDescent()/GetLineHeight() const`, `Vec2 MeasureText(std::string_view text, f32 scale = 1.0f) const`, `f32 GetKerning(u32 left, u32 right) const`, `const Glyph* FindGlyph(u32 codepoint) const`, `void LayoutText(std::string_view, TextAlign, std::vector<PlacedGlyph>& out) const`, `const Texture& GetTexture() const`, `bool IsPixelFont() const`, `static u32 DecodeUtf8(std::string_view text, usize& pos)`. Pixel font: `{.Size = 16.0f, .Oversample = 1, .Filter = TextureFilter::Nearest}`.
**DebugText** (built-in 5x7 bitmap font, no assets): `f32 DrawDebugText(Renderer2D&, const Vec2& position, std::string_view text, const Vec4& color, i32 scale = 1, f32 maxWidth = 0.0f)`, `Vec2 MeasureDebugText(std::string_view, i32 scale = 1, f32 maxWidth = 0.0f)`, `bool DebugTextHasGlyph(char)`, `std::string FitDebugText(std::string_view, i32 scale, f32 maxWidth)`, `std::string ClipDebugText(std::string_view, i32 scale, f32 maxWidth, f32 maxHeight)`, `constexpr f32 DebugTextLineHeight(i32 scale)`, consts `kDebugTextColumns`, `kDebugTextRows`, `kDebugTextAdvance`, `kDebugTextLineHeight`.
**Lights** (`Light.h`): `constexpr u32 kMaxLights = 8`, `enum class LightKind : u8 { Point, Spot }`, `struct Light { LightKind Kind = Point; Vec2 Position; f32 Z = 40.0f; Vec3 Color{1,1,1}; f32 Intensity = 1.0f; f32 Radius = 200.0f; f32 Falloff = 1.0f; Vec2 Direction{0,1}; f32 InnerAngle = 0.3f; f32 OuterAngle = 0.7f; };` (angles radians). `LightMath::{Attenuation, SpotFactor, DirectionTo, ShadeLight, Shade}` and `LightingUniforms::Make` are CPU mirrors of the shader (tests).
**Post effects** (`PostEffect.h`, `CrtEffect.h`): `class PostEffect { virtual bool Init(GpuDevice*, GpuTextureFormat) = 0; virtual void Shutdown() = 0; virtual bool Apply(GpuCommandBuffer*, GpuTexture* source, GpuTexture* target, u32 width, u32 height, f32 deltaSeconds) = 0; virtual std::string_view GetName() const = 0; }`; `class PostChain { usize Add(std::unique_ptr<PostEffect>); void Remove(usize); void Clear(); void Move(usize from, usize to); usize GetCount() const; PostEffect* Get(usize); PostEffect* Find(std::string_view name); bool IsEmpty() const; static constexpr usize npos; }` (`GetPostChain().Add(std::make_unique<TintEffect>())`); `TintEffect final : PostEffect` with `TintParams { Vec3 Color{1,1,1}; f32 Vignette = 0; }` via `GetParams()/SetParams()`; CRT: `SetCrtEnabled(true); CrtParams& crt = GetCrtParams();` fields `Curvature 0.07, Bloom 2.0, BloomRadius 1.0, Vignette 0.35, ChromaticOffset 1.0, Afterglow 0.035, Scanlines 0, ScanlineCount 360, Mask 0, Brightness 1`.
**Renderer** (`Application::GetRenderer()`, mostly engine-driven): `FrameStatus BeginFrame()`, `GpuRenderPass* BeginRenderPass(const Color& clearColor)`, `BeginRenderPass(GpuTexture* target, const Color&, bool clear = true)`, `EndRenderPass()`, `bool EndFrame()`, `GpuBuffer* CreateBuffer(GpuBufferUsage, const void* data, u32 size)`, `RequestScreenshot(std::filesystem::path)`, `SetVSync(bool)/IsVSync()`, `GpuDevice* GetDevice() const`, `GetCommandBuffer()`, `GetRenderPass()`, `GetRenderTarget()`, `GpuTextureFormat GetSwapchainFormat() const`, `u32 GetFrameWidth() const`, `u32 GetFrameHeight() const` (target pixels), `std::string_view GetDriverName() const`. `enum class FrameStatus : u8 { Ready, Skipped, Failed }`. **Raw GPU** (`Gpu.h`, `Pipeline.h`, `Shader.h`; only for custom `OnRender`): opaque `Gpu*` structs; `Color{R,G,B,A}`, `PixelRect{X,Y,W,H}`, `ShaderFormat` flags, `GpuTextureFormat`, `GpuBufferUsage`, `VertexElementFormat`, `PrimitiveType`, `VertexBufferDesc`, `VertexAttribute`, `GpuBufferBinding`; `BindGraphicsPipeline(GpuRenderPass*, GpuGraphicsPipeline*)`, `BindVertexBuffers(pass, firstSlot, std::span<const GpuBufferBinding>)`, `DrawPrimitives(pass, vertexCount, instanceCount = 1, firstVertex = 0, firstInstance = 0)`, `PushVertexUniformData(GpuCommandBuffer*, u32 slot, const void*, u32 size)`, `ReleaseShader/ReleaseGraphicsPipeline/ReleaseBuffer(GpuDevice*, ...)`, `GpuGraphicsPipeline* CreateGraphicsPipeline(GpuDevice*, const GraphicsPipelineDesc&)`, `GpuShader* LoadShader(GpuDevice*, const ShaderDesc&)` (`ShaderDesc { Name, Samplers, StorageTextures, StorageBuffers, UniformBuffers }`; loads the `.spv/.dxil/.msl` that `emerald_add_shaders` compiled from your `.hlsl`).

### 3.7 Scenes (`Scene/SceneStack.h`)
One screen of the game. Derive from `Scene`; only the top scene gets input (others see `Input` blocked). Hooks mirror `Application`'s and run after the app's own, bottom to top. Stack changes are **requests** applied at the end of `Update` (safe to `Pop()` yourself from your own `OnUpdate`); with a transition they wait until it finishes.
```cpp
class Scene {
  explicit Scene(std::string name);  virtual ~Scene();
  bool DrawBelow = false;  bool UpdateBelow = false;     // set in ctor: overlay scenes (pause menu) draw / update the scene below
  virtual void OnEnter(); virtual void OnExit(); virtual void OnPause(); virtual void OnResume();
  virtual void OnEvent(const Event&);  virtual void OnFixedUpdate(f32 dt);  virtual void OnUpdate(f32 dt);
  virtual void OnRender2D(Renderer2D&);  virtual void OnRender(GpuRenderPass*);  virtual void OnImGui();
  const std::string& GetName() const;  SceneStack* GetStack() const;  bool HasFocus() const;  f32 GetRenderAlpha() const;
  template <typename T> const T& Keep(AssetHandle<T> handle);   // keeps the asset loaded until the scene dies; use for Sprite::Source pointers
};
struct Transition { f32 Duration = 0.0f; Vec3 Color{0,0,0}; Easing Curve = Easing::QuadInOut; std::function<void(Renderer2D& r, Vec2 viewSize, f32 amount)> Draw;
  static Transition Fade(f32 seconds, Vec3 color = {0.0f, 0.0f, 0.0f}); };   // Duration is each half (cover, uncover)
class SceneStack {   // Application::GetScenes()
  void Push(std::unique_ptr<Scene> scene, Transition transition = {});  void Pop(Transition transition = {});
  void Replace(std::unique_ptr<Scene> scene, Transition transition = {});   // pop + push
  void Clear(Transition transition = {});  void ReplaceAll(std::unique_ptr<Scene> scene, Transition transition = {});  void ExitAll();
  bool IsEmpty() const;  usize GetCount() const;  Scene* GetTop() const;  Scene& GetScene(usize index) const;   // 0 = bottom
  bool IsDrawn(usize index) const;  bool IsUpdated(usize index) const;  bool IsTransitioning() const;  f32 GetCover() const;  usize GetPendingCount() const;
  f32 GetRenderAlpha() const;  // (OnEvent/FixedUpdate/Update/Render/Render2D/ImGui/SetRenderAlpha are called by Application)
};
```
Scenes get the engine through a reference you pass in the constructor (e.g. `Application&`); there is no global.

### 3.8 Physics (`Physics/`)
```cpp
struct Circle { Vec2 Center{}; f32 Radius = 0; };   struct Aabb { Vec2 Min{}; Vec2 Max{}; static Aabb FromCenter(const Vec2& center, const Vec2& halfSize); Vec2 GetCenter() const; Vec2 GetHalfSize() const; };
struct Contact { Vec2 Normal{}; f32 Depth = 0; };   // Normal points from first arg to second; move second by Normal*Depth to separate
struct Ray { Vec2 Origin{}; Vec2 Direction{1,0}; f32 MaxDistance = infinity; };   struct RayHit { f32 Distance; Vec2 Point; Vec2 Normal; };
bool Overlaps(const Circle&, const Circle&);  bool Overlaps(const Aabb&, const Aabb&);  bool Overlaps(const Circle&, const Aabb&);
std::optional<Contact> Collide(const Circle&, const Circle&);   // also (Circle,Aabb), (Aabb,Circle), (Aabb,Aabb), (std::span<const Vec2> a, std::span<const Vec2> b) convex polygons
std::optional<RayHit> Raycast(const Ray&, const Circle&);       // also Aabb and std::span<const Vec2> polygon
class SpatialHash {   // uniform-grid broadphase over u32 ids
  using Id = u32;  explicit SpatialHash(f32 cellSize = 64.0f, std::optional<Vec2> wrapSize = std::nullopt);   // cellSize ~ typical object size
  void Insert(Id id, const Aabb& box); void Update(Id id, const Aabb& box); void Remove(Id id); void Clear();
  bool Contains(Id id) const; usize GetCount() const; usize GetCellCount() const;
  void Query(const Aabb& area, std::vector<Id>& out) const;  void GetPairs(std::vector<std::pair<Id, Id>>& out) const;
  template <typename Fn> void ForEachPair(Fn&& fn) const;   // fn(Id i, Id j), each pair once, i < j, sorted
};
```
**Platformer** (`Physics/Platformer.h`): tile-based character controller (slopes, one-way platforms, coyote time, jump buffer, variable jump, drop-through, moving platforms). Call from `OnFixedUpdate`.
```cpp
struct PlatformerTunables { f32 Gravity = 1400; MaxFallSpeed = 420; RunSpeed = 140; GroundAccel = 1600; GroundDecel = 2000; TurnAccel = 2400; AirAccel = 1000; JumpVelocity = 400; JumpCut = 0.45f; CoyoteTime = 0.10f; JumpBuffer = 0.12f; SnapDown = 4.0f; DropThroughTime = 0.2f; };
struct PlatformerInput { f32 Move = 0.0f; bool JumpPressed = false; bool JumpHeld = false; bool Down = false; };
struct PlatformerBody { Vec2 Position{}; Vec2 HalfSize{5,7}; Vec2 Velocity{}; bool Grounded, OnSlope, OnOneWay, OnPlatform, Rising; f32 CoyoteTimer, BufferTimer, DropTimer; bool Jumped, Landed, DroppedThrough, HitWall, HitCeiling;   // outputs, reset each step
  Aabb GetBox() const;  Vec2 GetFeet() const; };       // Position = box CENTER
struct PlatformerPlatform { Aabb Box; Vec2 Delta{}; };
void StepPlatformer(PlatformerBody& body, const PlatformerInput& input, const PlatformerTunables& tunables, const Tilemap& map, f32 dt);
void StepPlatformer(..., f32 dt, std::span<const PlatformerPlatform> platforms);
```

### 3.9 Tilemap (`Tilemap/Tilemap.h`, Tiled `.tmj` + `.tsj`)
```cpp
class Tilemap {   // move-only; usually via Assets: GetAssets().Load<Tilemap>("tilemaps/level1.tmj")
  static std::optional<Tilemap> Load(GpuDevice* device, const std::filesystem::path& file, const TextureOptions& options = {});
  Vec2i GetSize() const; Vec2i GetTileSize() const; Rect2D GetBounds() const; const Properties& GetProperties() const;
  const std::vector<MapLayer>& GetLayers() const; const std::vector<Tileset>& GetTilesets() const;
  const MapLayer* FindLayer(std::string_view name) const;  const MapObject* FindObject(std::string_view name) const;
  u32 GetCell(usize layer, Vec2i tile) const; const Tileset* FindTileset(u32 cell) const; const TileInfo* FindTile(u32 cell) const;
  TileCollision GetCollision(Vec2i tile) const; Vec2i WorldToTile(Vec2 position) const; Aabb GetTileBounds(Vec2i tile) const;
  struct TileRange { Vec2i Min{}; Vec2i Max{}; };  TileRange GetTileRange(const Aabb& area) const;
  template <typename Fn> void ForEachCollidingTile(const Aabb& area, Fn&& fn) const;   bool OverlapsSolid(const Aabb& area) const;
  TileSlope GetSlope(Vec2i tile) const; f32 GetSlopeFloorY(Vec2i tile, f32 x) const;
  TileMove MoveAndCollide(const Aabb& box, Vec2 delta, const TileMoveOptions& options = {}) const;   // x then y, swept
  u32 DrawLayer(Renderer2D& r, usize layer, const Rect2D& view, const Vec4& tint = {1,1,1,1}) const;
  u32 Draw(Renderer2D& r, const Rect2D& view) const;  u32 DrawCollision(Renderer2D& r, const Rect2D& view) const;   // return tiles drawn; view culls (use camera.GetVisibleBounds())
  const std::vector<std::filesystem::path>& GetFiles() const; };
enum class TileCollision : u8 { None, Solid, OneWay, Slope };  struct TileSlope { f32 Left = 0, Right = 0; };
struct TileMove { Vec2 Delta{}; bool HitLeft, HitRight, HitTop, HitBottom, OnSlope, OnOneWay; };   struct TileMoveOptions { bool IgnoreOneWay = false; f32 SnapDown = 0.0f; };
struct MapObject { u32 Id; std::string Name, Type; ObjectShape Shape; Vec2 Position, Size; f32 Rotation; u32 Gid; std::vector<Vec2> Points; bool Visible; Properties Props; Aabb GetBounds() const; };
enum class ObjectShape : u8 { Rectangle, Point, Ellipse, Polygon, Polyline, Tile, Text };   enum class LayerKind : u8 { Tiles, Objects };
struct MapLayer { LayerKind Kind; std::string Name; u32 Id; bool Visible; f32 Opacity; Vec2 Offset; Properties Props; bool Collides = true; std::vector<u32> Cells; std::vector<MapObject> Objects; };
struct Tileset { Name, FirstGid, TileCount, Columns, Vec2i TileSize, Margin, Spacing, Vec2 DrawOffset, Source, Image, std::unique_ptr<Texture> Sheet, std::vector<TileInfo> Tiles, Properties Props, NormalImage, NormalSheet; Sprite GetSprite(u32 index) const; };
struct TileInfo { std::string Type; Properties Props; TileCollision Collision; TileSlope Slope; };
class Properties { using Value = std::variant<bool, i64, f64, std::string>; void Set(std::string name, Value value); const Value* Find(std::string_view) const; bool Has(std::string_view) const;
  bool GetBool(std::string_view name, bool fallback = false) const; i64 GetInt(name, i64 fallback = 0) const; f64 GetFloat(name, f64 fallback = 0.0) const; std::string_view GetString(name, std::string_view fallback = {}) const; const std::vector<std::pair<std::string, Value>>& GetAll() const; };
// cells: u32 with flip bits: kTileFlipX, kTileFlipY, kTileFlipDiag, kTileGidMask; u32 GetTileGid(u32 cell); TileTransform GetTileTransform(u32 cell) { FlipX, FlipY, Rotation }
```
A hot-reloaded tilemap is replaced as a whole: look up layers/objects through the handle each time instead of caching pointers into it.

### 3.10 Tween (`Tween/`)
```cpp
enum class Easing : u8 { Linear, QuadIn, QuadOut, QuadInOut, CubicIn, CubicOut, CubicInOut, BackIn, BackOut, BackInOut, ElasticIn, ElasticOut, ElasticInOut, BounceIn, BounceOut, BounceInOut };
f32 Ease(Easing easing, f32 t);  const char* GetEasingName(Easing easing);  constexpr usize kEasingCount = 16;  kAllEasings;
struct TweenId { u32 Value = 0; explicit operator bool() const; };   struct TimerId { u32 Value = 0; explicit operator bool() const; };
struct TweenOptions { Easing Curve = Easing::QuadOut; f32 Delay = 0; i32 Repeat = 0; bool Yoyo = false; TweenId After{}; std::function<void()> OnComplete{}; };
class Tweens { static constexpr i32 kForever = -1;
  TweenId To(f32* target, f32 to, f32 duration, TweenOptions options = {});   // also Vec2* / Vec4* overloads
  TweenId FromTo(f32* target, f32 from, f32 to, f32 duration, TweenOptions options = {});   // also Vec2* / Vec4*
  TweenId Run(f32 duration, std::function<void(f32 eased)> apply, TweenOptions options = {});
  bool Cancel(TweenId id); void CancelTarget(const void* target); void Clear(); bool IsActive(TweenId id) const; usize GetCount() const; void Update(f32 dt); };
class Timers { static constexpr f32 kMinInterval = 0.001f;
  TimerId After(f32 seconds, std::function<void()> callback);  TimerId Every(f32 interval, std::function<void()> callback);
  bool Cancel(TimerId id); void Clear(); bool IsActive(TimerId id) const; f32 GetTimeLeft(TimerId id) const; usize GetCount() const; void Update(f32 dt); };
```
Tweens target a pointer: cancel with `CancelTarget(this-member)` before the target dies. Call `Update(dt)` on both every frame yourself. `Repeat = 5, Yoyo = true` = three there-and-backs.

### 3.11 Particles (`Particles/`)
```cpp
struct FloatRange { f32 Min = 0; f32 Max = 0; };   enum class EmitterShape : u8 { Point, Circle, Line };
struct ParticleEmitterConfig { Vec4 StartColor{1,1,1,1}; Vec4 EndColor{1,1,1,0}; EmitterShape Shape = Point; f32 Radius = 0; Vec2 LineHalfExtent{}; FloatRange Speed{0,0}; FloatRange Angle{0, TwoPi}; FloatRange Lifetime{1,1}; f32 Drag = 0; Vec2 Gravity{}; f32 StartSize = 2.0f; f32 EndSize = 0; f32 Rate = 0; };
class ContinuousEmitter { u32 Advance(f32 rate, f32 dt); void Reset(); };
struct ParticleDrawOptions { const Sprite* Sprite = nullptr; BlendMode Blend = BlendMode::Additive; f32 SizeScale = 1.0f; };
class ParticleSystem { explicit ParticleSystem(u32 capacity);   // allocates once
  void Emit(const ParticleEmitterConfig& config, const Vec2& position, u32 count, f32 direction = 0.0f, const Vec2& baseVelocity = {});
  void EmitContinuous(const ParticleEmitterConfig& config, ContinuousEmitter& emitter, const Vec2& position, f32 dt, f32 direction = 0.0f, const Vec2& baseVelocity = {});   // config.Rate per second
  void Update(f32 dt);  void Draw(Renderer2D& r, const ParticleDrawOptions& options = {}) const;  void Clear(); void SetSeed(u32 seed);
  u32 GetCount() const; u32 GetCapacity() const; u64 GetDroppedCount() const; Vec2 GetPosition(u32 i) const; Vec2 GetVelocity(u32 i) const; f32 GetLife(u32 i) const; };
class ParticleEffect { ParticleEffect(); explicit ParticleEffect(const ParticleEmitterConfig& config, u32 burst = 0, BlendMode blend = BlendMode::Additive);
  ParticleEmitterConfig& GetConfig(); const ParticleEmitterConfig& GetConfig() const;  u32 Burst = 0; BlendMode Blend = BlendMode::Additive; u32 Revision = 0; };   // an effect file
std::optional<ParticleEffect> ParseParticleEffect(std::string_view json, std::string_view source = "(text)");  std::optional<ParticleEffect> LoadParticleEffect(const std::filesystem::path& file);
std::string ParticleEffectToJson(const ParticleEffect& effect);  bool SaveParticleEffect(const std::filesystem::path& file, const ParticleEffect& effect);
```
Effect JSON keys: `startColor endColor shape radius lineHalfExtent speed angle lifetime drag gravity startSize endSize rate burst blend` (in the **file** angles are degrees, e.g. `"angle": [0, 360]`; in the C++ config they are radians). Load via `GetAssets().Load<ParticleEffect>("particles/fx.json")`. `UpdateScalar/UpdateSse` exist for benchmarks; call `Update`.

### 3.12 Audio (`Audio/`)
`Application::GetAudio()`; main thread only; without an audio device everything works silently (`Play` returns an invalid handle). Mix format: stereo f32, 48 kHz (`kMixChannels`, `kMixSampleRate`); 32 voices (`Mixer::kVoiceCount`).
```cpp
struct VoiceHandle { u32 Index = 0; u32 Generation = 0; bool IsValid() const; };   enum class AudioGroup : u8 { Sfx = 0, Music = 1, Ui = 2, Count = 3 };
struct PlayOptions { f32 Volume = 1.0f; f32 Pan = 0.0f; f32 Pitch = 1.0f; bool Loop = false; f32 FadeInMs = 2.0f; AudioGroup Group = AudioGroup::Sfx;
  std::optional<Vec2> Position{}; f32 MinDistance = 64.0f; f32 MaxDistance = 512.0f; };   // Position set = spatial (listener-relative pan/attenuation)
class Audio {
  bool IsAvailable() const;
  VoiceHandle Play(const Sound& sound, const PlayOptions& options = {});
  void Stop(VoiceHandle voice, f32 fadeMs = Mixer::kDefaultFadeMs);  void StopAll(f32 fadeMs = Mixer::kDefaultFadeMs);   // fadeMs in milliseconds (default 10)
  void SetVolume(VoiceHandle voice, f32 volume);  bool IsPlaying(VoiceHandle voice) const;  usize GetPlayingCount() const;
  void SetMasterVolume(f32 volume); f32 GetMasterVolume() const; void SetMuted(bool muted); bool IsMuted() const;
  void SetGroupVolume(AudioGroup group, f32 volume); f32 GetGroupVolume(AudioGroup group) const; void SetGroupMuted(AudioGroup group, bool muted); bool IsGroupMuted(AudioGroup group) const;
  void SetListener(const Vec2& position);  void SetVoicePosition(VoiceHandle voice, const Vec2& position);
  bool PlayMusic(const std::filesystem::path& path, f32 fadeMs = MusicPlayer::kDefaultFadeMs);   // streamed (ogg/mp3...), default fade 1000 ms
  bool CrossfadeMusic(const std::filesystem::path& path, f32 fadeMs = MusicPlayer::kDefaultFadeMs);
  void StopMusic(f32 fadeMs = MusicPlayer::kDefaultFadeMs);  void SetMusicVolume(f32 volume); f32 GetMusicVolume() const; bool IsMusicPlaying() const;
  void Update(); };   // (Init/Shutdown are called by Application)
class Sound { Sound(); explicit Sound(std::vector<f32> stereoSamples); std::span<const f32> GetSamples() const; bool IsEmpty() const; usize GetFrameCount() const; f32 GetDurationSeconds() const; };   // cheap to copy (shared data)
std::optional<Sound> LoadSound(const std::filesystem::path& path);   // by extension: .wav or .mp3; also LoadWav, LoadMp3, LoadMp3FromMemory(const void*, usize)
std::optional<Sound> MakeSound(std::span<const f32> samples, i32 channels, i32 sampleRate);
```
`Mixer`, `MusicPlayer`, `MusicStream`, `SpatialParams`/`SpatialAttenuation`/`SpatialPan`/`SpatialGains` are the engine-side pieces behind `Audio`. **Synth** (`namespace Emerald::Synth`, procedural sfx, no files): `enum class Wave : u8 { Sine, Square, Triangle, Saw, Noise }`, `struct Tone { Wave Shape = Wave::Square; f32 Seconds = 0.2f; f32 StartHz = 440; f32 EndHz = 0; f32 Duty = 0.5f; f32 Volume = 0.5f; f32 VibratoHz = 0; f32 VibratoDepth = 0; }`, `struct Adsr { f32 Attack = 0.005f; f32 Decay = 0.1f; f32 Sustain = 0.6f; f32 Release = 0.1f; }`, `std::vector<f32> Generate(const Tone&, u32 seed = 1)`, `void ApplyDecay(std::span<f32>, f32 halfLife)`, `ApplyAdsr(std::span<f32>, const Adsr&)`, `LowPass(std::span<f32>, f32 cutoffHz)`, `MixInto(std::span<f32> target, std::span<const f32> source, f32 gain = 1.0f)`, `std::vector<f32> Silence(f32 seconds)`, `Sound ToSound(std::span<const f32> mono)`.

### 3.13 Assets (`Assets/`)
Reference-counted, path-keyed asset manager with hot reload (debug builds) and placeholders. Main thread only. Relative paths resolve against the root (default `Paths::GetBasePath()`; `SetRoot` to change). The same path+options returns the same handle. A missing/broken file logs an error and yields a placeholder (the game keeps running; the problem is visible on screen). Unused assets are unloaded at the next frame's `Update`.
```cpp
template <typename T> AssetHandle<T> Assets::Load(const std::filesystem::path& path, const typename AssetTraits<T>::Options& options = {});
// T and its Options: Texture/TextureAtlas/Tilemap -> TextureOptions; Font -> FontOptions; Sound, DialogueDeck, ParticleEffect -> empty options
// atlas: Load<TextureAtlas>("sprites/hero.json") loads hero.json + hero.png next to it
template <typename T> class AssetHandle { const T& Get() const; const T& operator*() const; const T* operator->() const; explicit operator bool() const; AssetId GetId() const; void Reset(); /* copyable, movable */ };
class Assets { void Update(f32 dt);  void UnloadUnused();  u32 CheckForChanges();  std::filesystem::path Resolve(const std::filesystem::path&) const;
  const std::filesystem::path& GetRoot() const;  void SetRoot(std::filesystem::path root);  usize GetCount() const;
  std::vector<AssetInfo> List() const;  std::optional<AssetInfo> GetInfo(AssetId id) const;  static constexpr bool kHotReload; static constexpr f32 kPollInterval = 0.25f; };
struct AssetInfo { AssetId Id; AssetType Type; std::string Path; u32 RefCount; u32 Reloads; bool Placeholder; };   enum class AssetType : u8 { Texture, Atlas, Font, Sound, Tilemap, Dialogue, Particles };   using AssetId = u32;
class AssetLoader { /* virtual loader interface */ };   class GpuAssetLoader final : public AssetLoader { explicit GpuAssetLoader(GpuDevice* device); };   // Application installs the GPU one; tests use fakes
```
Pattern: `m_Atlas = GetAssets().Load<TextureAtlas>("sprites/hero.json");  Sprite s = m_Atlas->Get("hero_idle_0");` and keep `m_Atlas` alive as long as sprites/animators drawn from it exist.

### 3.14 Save (`Save/Save.h`)
Key/value `SaveData` + versioned slot files with backup and migrations.
```cpp
class SaveData { void SetInt(std::string_view key, i32 value); void SetFloat(key, f32); void SetBool(key, bool); void SetString(key, std::string_view);
  i32 GetInt(std::string_view key, i32 fallback = 0) const; f32 GetFloat(key, f32 fallback = 0.0f) const; bool GetBool(key, bool fallback = false) const; std::string GetString(key, std::string_view fallback = {}) const;
  bool Has(std::string_view key) const; void Remove(std::string_view key); void Rename(std::string_view from, std::string_view to); void Clear(); bool IsEmpty() const;
  const std::map<std::string, std::string, std::less<>>& GetValues() const; static bool IsValidKey(std::string_view key); };   // keys: letters, digits, . _ -
enum class SaveError : u8 { None, NotFound, BadName, Unreadable, Corrupt, TooNew, NoMigration, WriteFailed };   std::string_view ToString(SaveError error);
struct LoadResult { SaveData Data; u32 FileVersion; SaveError Error; std::string Message; bool FromBackup; explicit operator bool() const; };
struct SaveSlotInfo { std::string Name; bool Exists, Valid; u32 Version; i64 SavedAt; std::string Summary; bool FromBackup; };
class SaveSystem { SaveSystem(std::filesystem::path folder, u32 version);  static std::filesystem::path DefaultFolder(std::string_view org, std::string_view app);
  void AddMigration(u32 fromVersion, std::function<void(SaveData&)> migrate);   // fromVersion -> fromVersion+1
  bool Save(std::string_view slot, const SaveData& data, std::string_view summary = {});  LoadResult Load(std::string_view slot) const;  bool Delete(std::string_view slot);
  bool Exists(std::string_view slot) const;  SaveSlotInfo GetInfo(std::string_view slot) const;  std::vector<SaveSlotInfo> ListSlots() const;
  std::filesystem::path GetPath(std::string_view slot) const;  const std::filesystem::path& GetFolder() const;  u32 GetVersion() const;  static bool IsValidSlotName(std::string_view slot); };
```

### 3.15 UI (`UI/UI.h`): immediate-mode widgets with keyboard/gamepad/mouse navigation
Flow: once `BindDefaultUiActions(input)`; each frame `ui.Begin(ReadUiInput(input, mousePos), dt)`, declare widgets, `ui.End()`; in `OnRender2D` (pixel-space batch) `ui.Draw(r, font)`. Widgets return true when activated/changed.
```cpp
void BindDefaultUiActions(Input& input);   UiInput ReadUiInput(const Input& input, const Vec2& mouse);   // actions kUiUp kUiDown kUiLeft kUiRight kUiAccept kUiBack (+ axes kUiMoveX kUiMoveY), std::string_view constants
struct UiInput { UiButton Up, Down, Left, Right, Accept, Back; UiButton Click; Vec2 Mouse{}; bool MouseMoved; std::string AcceptPrompt, BackPrompt; };   struct UiButton { bool Held, Pressed, Released; };
class Ui { explicit Ui(const UiStyle& style = {});
  void Begin(const UiInput& input, f32 dt);  void End();
  void BeginPanel(std::string_view title, const UiPanelOptions& options);  void EndPanel();    // UiPanelOptions { Vec2 Position{}; f32 Width = 300; Vec2 Pivot{}; }
  void Columns(u32 columns);  void Space(f32 height);  void Label(std::string_view text, TextAlign align = TextAlign::Left);
  bool Button(std::string_view label);  bool Toggle(std::string_view label, bool* value);
  bool Slider(std::string_view label, f32* value, f32 min, f32 max, f32 step = 0.1f);
  bool Choice(std::string_view label, i32* index, std::span<const std::string_view> options);   // or std::initializer_list<std::string_view>
  void PromptBar();
  void OpenPopup(std::string_view id);  bool BeginPopup(std::string_view id, const UiPopupOptions& options = {});  void EndPopup();  void ClosePopup();   // UiPopupOptions { Width = 280; UiPopupAnchor Anchor (Center|Opener); Vec2 Screen; bool Dim = true; bool Prompt = true; i32 MaxRows = 0; }
  bool IsPopupOpen(std::string_view id) const;  u32 GetPopupCount() const;  f32 GetPopupScroll() const;  bool WasPopupClosed(std::string_view id) const;
  void PushId(std::string_view id);  void PopId();  u32 GetId(std::string_view label) const;  u32 GetFocusedId() const;  void SetFocus(u32 id);  bool WasBackPressed() const;
  void Draw(Renderer2D& r, const Font& font) const;  const std::vector<UiItem>& GetItems() const;  UiStyle& GetStyle();
  void DrawNineSlice(Renderer2D& r, const Sprite& sprite, const UiRect& rect, f32 border, f32 scale = 1.0f, const Vec4& tint = Vec4(1.0f)); };
bool LoadUiStyle(UiStyle& style, std::string_view json);  bool LoadUiStyleFile(UiStyle& style, const std::filesystem::path& path);
```
`UiStyle` (all public fields, defaults shown in header): `RowHeight 28, Spacing 6, Padding 12, TextScale 1, Vec4 Text/TextFocused/Title/PanelFill/PanelBorder/Widget/Highlight, const Sprite* PanelSprite, PanelSliceBorder, PanelSliceScale, FocusSpeed, RepeatDelay 0.4, RepeatRate 0.08, PopupMaxRows 8, PopupOpenSeconds, PopupCloseSeconds, PopupGap, PopupScrollbar, PopupBackdrop, PopupScroll, PopupScrollTrack, std::string PromptConfirm = "Confirm", PromptCancel = "Back"`. `UiRect { Vec2 Position, Size; Vec2 GetCenter() const; bool Contains(const Vec2&) const; }`. `UiItem`/`UiKind` describe the laid-out widgets (for tests/custom drawing).

### 3.16 Dialogue (`Dialogue/`): branching conversations from JSON decks
```cpp
class DialogueFlags { bool Has(std::string_view flag) const; void Set(flag); void Clear(flag); void Toggle(flag); i32 GetValue(std::string_view name) const; void SetValue(name, i32); void AddValue(name, i32 amount); void Reset();
  const std::set<std::string, std::less<>>& GetFlags() const; const std::map<std::string, i32, std::less<>>& GetValues() const; void Save(SaveData&, std::string_view prefix) const; void Load(const SaveData&, std::string_view prefix); static bool IsValidName(std::string_view); };
struct DialogueDeck { std::string Id, Start, Data; std::vector<DialogueCard> Cards; u32 Revision; const DialogueCard* Find(std::string_view id) const; };
struct DialogueCard { std::string Id, Speaker, Portrait; std::vector<DialogueLine> Lines; DialogueConditions If; DialogueEffects Do; std::vector<DialogueAnswer> Answers; std::string Data; };
struct DialogueLine { std::string Text; DialogueConditions If; DialogueEffects Do; };   struct DialogueAnswer { std::string Text, Goto; DialogueConditions If; DialogueEffects Do; bool Once = false; std::string Data; };
std::optional<DialogueDeck> ParseDialogue(std::string_view json, std::string_view source = "dialogue");  std::optional<DialogueDeck> LoadDialogue(const std::filesystem::path& file);
bool ParseDialogueConditions(std::string_view text, DialogueConditions& out, std::string* error = nullptr);  bool ParseDialogueEffects(std::string_view text, DialogueEffects& out, std::string* error = nullptr);
bool CheckConditions(const DialogueConditions&, const DialogueFlags&);  void ApplyEffects(const DialogueEffects&, DialogueFlags&);
class Dialogue { Dialogue(); Dialogue(const DialogueDeck& deck, DialogueFlags& flags);   // references: both must outlive it
  bool Start(std::string_view card = {});  void Stop();  bool IsActive() const;  const DialogueCard* GetCard() const;  const std::string& GetCardId() const;  const std::string& GetText() const;
  usize GetAnswerCount() const;  const DialogueAnswer& GetAnswer(usize visible) const;  bool HasChoices() const;  bool Choose(usize visible);  bool Advance();  u32 GetStep() const;  const DialogueDeck* GetDeck() const;  void Refresh();
  void Save(SaveData& data, std::string_view prefix) const;  bool Restore(const SaveData& data, std::string_view prefix); };
struct DialogueBoxOptions { Vec2 Position{}; f32 Width = 480; Vec2 Pivot{0.5f,1.0f}; f32 CharsPerSecond = 45; std::string_view ContinueLabel = "Continue"; std::string_view CloseLabel = "Close"; };
class DialogueBox { explicit DialogueBox(const UiStyle& style = {});
  void Update(Dialogue& dialogue, const UiInput& input, const Font& font, f32 dt, const DialogueBoxOptions& options = {});
  void Draw(Renderer2D& r, const Font& font, const Sprite* portrait = nullptr, f32 portraitScale = 1.0f) const;
  bool IsTyping() const;  bool IsOpen() const;  std::string GetShownText() const;  Ui& GetUi();  UiStyle& GetStyle(); };
```
Deck JSON: `{"id","speaker","portrait","start","cards":[{"id","text": "..." | ["...", {"text","if"}], "next":"cardId","if":"cond","do":"effect","answers":[{"text","goto","if","do","once"}]}]}`; conditions are space-separated terms like `"met_guard"`, `"!met_guard"`, `"gold>=5"` (all must hold); effects like `"met_guard"` (or `"set:met_guard"`), `"clear:x"`, `"toggle:x"`, `"gold=5"`, `"gold+=5"`, `"gold-=5"`. Flag/value names: letters, digits, `_`, `.` (e.g. `quest.wolves.started`).

### 3.17 Editor tools (`Editor/`; real ImGui only when `EMERALD_WITH_IMGUI`, otherwise every call compiles to nothing, so you can leave them in game code)
```cpp
namespace Edit {   // return true when the value changed this frame; min=max=0 means "no limits" (drag field)
  bool Float(const char* label, f32& value, f32 min = 0.0f, f32 max = 0.0f);   bool Int(const char* label, i32& value, i32 min = 0, i32 max = 0);
  bool Bool(const char* label, bool& value);   bool Vector(const char* label, Vec2& value, f32 speed = 1.0f);   bool Color(const char* label, Vec4& value);
  bool Angle(const char* label, f32& radians);   // stored in RADIANS, shown in degrees
  bool Choice(const char* label, i32& index, std::span<const char* const> items);   void Text(std::string_view text);
}
class EntityInspector {   // with ImGui; engine components (Transform, Velocity, SpriteRenderer, Animator, Collider) pre-registered
  EntityInspector();
  template <typename T, typename Fn> void Add(std::string name, Fn draw);   // draw(T&) edits the component using Edit::*; shown for entities that have T
  template <typename T> void AddTag(std::string name);                       // empty struct: listed/removable, nothing to edit
  void Show(World& world, const char* title = "Entities");   // call in OnImGui
  void DrawSelection(Renderer2D& r) const;                    // outline in the current batch (OnRender2D)
  void Select(Entity entity);  Entity GetSelected() const;  Entity SelectAt(World& world, Vec2 point, f32 radius = 16.0f);   // nearest entity by Transform
  std::vector<std::string_view> GetComponentNames(Entity entity) const;  bool Inspect(Entity entity, std::string_view component) const; };
// Without ImGui: Add<T,Fn>(std::string_view, Fn&&), AddTag<T>(std::string_view), Show(World&, const char* = nullptr), ... exist as no-ops.
struct TweakRange { f32 Min = 0; f32 Max = 0; };   // both 0 = no limit
template <typename T> class Tweak {   // T: f32, i32, bool, Vec4 (color). Value tunable live in the Tweaks panel (ImGui), saved to JSON; without ImGui it is just the default value
  Tweak(std::string_view category, std::string_view name, T value, TweakRange range = {});  T Get() const;  operator T() const;  void Set(const T& value); };
TweakRegistry& GetTweaks();   // SetFile(std::filesystem::path), Load(file), Save(), Save(file), ResetAll(), ShowPanel(bool* open = nullptr) (+ with ImGui: Register/Unregister/ToJson/FromJson/Clear/GetEntries/GetFile)
class ParticleEditor { ParticleEditorResult Show(ParticleEffect& effect, const std::filesystem::path& file, const char* title = "Particle editor"); bool HasUnsavedChanges(const ParticleEffect& effect) const; };   // struct ParticleEditorResult { bool Changed, Burst, Clear; }
```
`Tweak<T>` objects can be namespace-scope or members (the panel lists them while they exist); they are non-copyable.

## 4. Usage examples (each compiles against the real headers: `g++ -std=c++20 -fsyntax-only -Wall -Wextra`, ImGui off)

### Example 1: Minimal app: spec, input bindings, entry point (ex. also shows the CMake-defined shader formats)

```cpp
#include <Emerald/Emerald.h>

class GameScene;  // defined in example 2

class MyGame final : public Emerald::Application {
public:
    explicit MyGame(const Emerald::ApplicationSpec& spec) : Application(spec) {}

protected:
    void OnStart() override
    {
        Emerald::Input& input = GetInput();
        input.BindAction("Quit", {Emerald::Key::Escape});
        input.BindAction("Jump", {Emerald::Key::Space, Emerald::Key::Z});
        input.BindAction("Jump", {Emerald::GamepadButton::South});
        input.BindAxis("MoveX", Emerald::Key::A, Emerald::Key::D);
        input.BindAxis("MoveX", Emerald::Key::Left, Emerald::Key::Right);
        input.BindAxis("MoveX", Emerald::GamepadAxis::LeftX);
        EM_INFO("Started, fixed dt = {}", GetFixedDeltaSeconds());
        // GetScenes().Push(std::make_unique<GameScene>(*this), Emerald::Transition::Fade(0.4f));
    }
    void OnUpdate(f32) override
    {
        if (GetInput().WasActionPressed("Quit"))
            Quit();
    }
};

int main(int argc, char** argv)
{
    Emerald::ApplicationSpec spec;
    spec.Window.Title = "My Game";
    spec.Window.Width = 1280;
    spec.Window.Height = 720;
#ifdef EMERALD_SHADER_FORMATS  // defined by emerald_add_shaders(MyGame)
    spec.ShaderFormats = Emerald::ShaderFormatFromMask(EMERALD_SHADER_FORMATS);
#endif
    spec.Args = {argv, static_cast<usize>(argc)};
    MyGame game(spec);
    return game.Run();
}
```

### Example 2: Scene with World + components + `Each` + collisions + camera + interpolated sprite drawing

```cpp
#include <Emerald/Emerald.h>
#include <memory>
#include <random>

using namespace Emerald;

class GameScene final : public Scene {
public:
    explicit GameScene(Application& app) : Scene("Game"), m_App(app)
    {
        m_Atlas = m_App.GetAssets().Load<TextureAtlas>("sprites/hero.json");  // hero.png next to it
        m_Coin = m_Atlas->Get("coin_0");
        m_Camera.SetViewSize({320.0f, 180.0f});
    }

    void OnEnter() override
    {
        std::mt19937 rng(static_cast<u32>(m_App.GetSeed()));
        std::uniform_real_distribution<f32> x(0.0f, 320.0f), y(0.0f, 180.0f);
        for (i32 i = 0; i < 100; ++i) {
            Entity e = m_World.Spawn();
            e.Add<Transform>(Transform{.Position = {x(rng), y(rng)}});
            e.Add<Velocity>(Velocity{.Linear = {20.0f, 0.0f}, .Angular = 1.0f});  // rad/s
            e.Add<SpriteRenderer>(SpriteRenderer{.Image = m_Coin, .Layer = 1});
            e.Add<Collider>(Collider::MakeCircle(5.0f));
            e.Add<PreviousTransform>();  // opt in to render interpolation
        }
    }

    void OnFixedUpdate(f32 dt) override
    {
        StorePreviousTransforms(m_World);  // first, before anything moves
        UpdateMovement(m_World, dt);
        for (const CollisionEvent& hit : m_Collisions.Update(m_World))
            hit.B.Destroy();  // deferred: safe while looping
        m_World.Each<Transform, Velocity>([&](Entity e, Transform& t, Velocity& v) {
            if (t.Position.x > 320.0f) {
                t.Position.x = 0.0f;
                m_World.SnapTransform(e);  // wrapped: don't interpolate across the screen
            }
            if (Length(v.Linear) > 100.0f)
                e.Destroy();
        });
        m_World.Flush();  // once per step/frame, where nothing is iterating
    }

    void OnUpdate(f32 dt) override
    {
        UpdateAnimation(m_World, dt);
        if (m_App.GetInput().WasActionPressed("Quit"))
            GetStack()->Pop(Transition::Fade(0.2f));
    }

    void OnRender2D(Renderer2D& r) override
    {
        const f32 alpha = GetRenderAlpha();
        m_Camera.SetTargetSize({static_cast<f32>(m_App.GetRenderer().GetFrameWidth()),
                                static_cast<f32>(m_App.GetRenderer().GetFrameHeight())});
        m_Camera.SetRenderAlpha(alpha);
        r.Begin(m_Camera);  // world
        DrawSprites(m_World, r,
                    {.Visible = m_Camera.GetVisibleBounds(),
                     .Scratch = m_App.GetFrameAllocator(),
                     .Alpha = alpha});
        r.End();
        const Vec2 size(m_App.GetWindowSize());
        r.Begin(Mat4::OrthoPixelSpace(size.x, size.y));  // HUD in window pixels
        DrawDebugText(r, {8.0f, 8.0f}, "ENTITIES", {1, 1, 1, 1}, 2);
        r.End();
    }

private:
    Application& m_App;
    World m_World;
    CollisionSystem m_Collisions{32.0f};
    Camera2D m_Camera;
    AssetHandle<TextureAtlas> m_Atlas;  // keep alive while m_Coin points into it
    Sprite m_Coin;
};
```

### Example 3: Custom component, `EntityInspector::Add<T>`/`AddTag<T>`, `Edit::` widgets, `Tweak<T>`

```cpp
#include <Emerald/Emerald.h>

using namespace Emerald;

struct Health { i32 Points = 10; f32 Regen = 0.5f; f32 Facing = 0.0f; };  // component: plain struct
struct Frozen {};                                                         // empty "tag" component

class InspectorScene final : public Scene {
public:
    InspectorScene() : Scene("Inspector")
    {
        m_Inspector.Add<Health>("Health", [](Health& h) {
            Edit::Int("Points", h.Points, 0, 100);
            Edit::Float("Regen", h.Regen, 0.0f, 5.0f);
            Edit::Angle("Facing", h.Facing);  // radians in memory, degrees in the UI
        });
        m_Inspector.AddTag<Frozen>("Frozen");
    }
    void OnEnter() override
    {
        Entity e = m_World.Spawn();
        e.Add<Transform>(Transform{.Position = {50.0f, 50.0f}});
        e.Add<Health>(Health{.Points = 5});
        e.Add<Frozen>();                         // tag: Add returns nothing
        Health& h = e.Get<Health>();             // Get must exist; TryGet may be null
        h.Regen = 1.0f;
        if (Health* maybe = e.TryGet<Health>()) maybe->Points += 1;
    }
    void OnUpdate(f32 dt) override
    {
        m_World.Each<Health>([&](Entity e, Health& h) {
            if (!e.Has<Frozen>()) h.Points += static_cast<i32>(h.Regen * dt);
        });
        if (m_Jump.Get() > 100.0f) m_Jump.Set(100.0f);
    }
    void OnRender2D(Renderer2D& r) override
    {
        r.Begin(Mat4::OrthoPixelSpace(640.0f, 360.0f));
        DrawSprites(m_World, r);
        m_Inspector.DrawSelection(r);
        r.End();
    }
    void OnImGui() override
    {
        m_Inspector.Show(m_World);   // the "Entities" window
        GetTweaks().ShowPanel();
    }
private:
    World m_World;
    EntityInspector m_Inspector;
    Tweak<f32> m_Jump{"Player", "Jump velocity", 310.0f, {50.0f, 900.0f}};
    Tweak<Vec4> m_Sky{"Player", "Sky", {0.36f, 0.62f, 0.86f, 1.0f}};
};
```

### Example 4: Input axes/actions, atlas animation with `Animator`, text, shapes

```cpp
#include <Emerald/Emerald.h>

using namespace Emerald;

class HeroScene final : public Scene {
public:
    explicit HeroScene(Application& app) : Scene("Hero"), m_App(app)
    {
        Assets& assets = app.GetAssets();
        m_Hero = assets.Load<TextureAtlas>("sprites/hero.json");
        m_Font = assets.Load<Font>("fonts/PressStart2P-Regular.ttf",
                                   {.Size = 16.0f, .Oversample = 1, .Filter = TextureFilter::Nearest});
        m_Animator.OnFinished = [this](const Animation&) { m_Jumping = false; };
        m_Animator.Play(m_Hero->GetAnimation("idle"));
    }
    void OnFixedUpdate(f32 dt) override
    {
        const Input& input = m_App.GetInput();
        const f32 move = input.GetAxis("MoveX");        // -1..+1
        m_Pos.x += move * 60.0f * dt;
        if (move != 0.0f) m_FacingLeft = move < 0.0f;
        if (input.WasActionPressed("Jump")) {
            m_Jumping = true;
            m_Animator.Play(m_Hero->GetAnimation("jump"), true);  // true = restart
        } else if (!m_Jumping) {
            m_Animator.Play(m_Hero->GetAnimation(move != 0.0f ? "walk" : "idle"));  // no restart if same
        }
        if (input.IsActionDown("Jump")) m_App.GetInput().Rumble(0.2f, 0.1f, 50);
        m_Animator.Update(dt);
    }
    void OnRender2D(Renderer2D& r) override
    {
        const Vec2 size(m_App.GetWindowSize());
        r.Begin(Mat4::OrthoPixelSpace(size.x, size.y));
        r.FillRect({0, 0}, size, {0.1f, 0.1f, 0.15f, 1.0f});
        r.DrawSprite(m_Animator, m_Pos, {.Scale = Vec2(4.0f), .Origin = {0.5f, 1.0f}, .FlipX = m_FacingLeft, .PixelSnap = true});
        r.DrawString(*m_Font, "SCORE 100", {size.x * 0.5f, 8.0f}, {1, 1, 1, 1}, 2.0f, TextAlign::Center);
        const Vec2 textSize = m_Font->MeasureText("SCORE 100");
        r.DrawRect({8, 8}, textSize, {1, 0, 0, 1});
        r.DrawCircle(m_Pos, 20.0f, {0, 1, 0, 1}, 24);
        r.End();
    }
private:
    Application& m_App;
    AssetHandle<TextureAtlas> m_Hero;
    AssetHandle<Font> m_Font;
    Animator m_Animator;
    Vec2 m_Pos{100.0f, 200.0f};
    bool m_FacingLeft = false;
    bool m_Jumping = false;
};
```

### Example 5: Tilemap + `StepPlatformer` + `Camera2D` follow with render interpolation

```cpp
#include <Emerald/Emerald.h>

using namespace Emerald;

class PlatformerScene final : public Scene {
public:
    explicit PlatformerScene(Application& app) : Scene("Platformer"), m_App(app)
    {
        m_Map = app.GetAssets().Load<Tilemap>("tilemaps/platformer.tmj");
        m_Camera.SetZoom(3.0f);
        m_Camera.SetBounds(m_Map->GetBounds());                 // never show outside the map
        m_Camera.GetFollowParams() = {.DeadZone = {20.0f, 12.0f}, .Damping = 6.0f};
        if (const MapObject* spawn = m_Map->FindObject("spawn"))
            m_Spawn = spawn->Position;
        Respawn();
    }
    void OnFixedUpdate(f32 dt) override                        // physics at the fixed rate
    {
        m_Feet.BeginStep();                                    // render interpolation: first
        const Input& input = m_App.GetInput();
        const PlatformerInput in{.Move = input.GetAxis("MoveX"),
                                 .JumpPressed = input.WasActionPressed("Jump"),
                                 .JumpHeld = input.IsActionDown("Jump"),
                                 .Down = input.GetAxis("MoveY") > 0.5f};
        StepPlatformer(m_Body, in, m_Tunables, *m_Map, dt);
        if (m_Body.Jumped) EM_INFO("jump");
        if (m_Body.Position.y > m_Map->GetBounds().Max.y + 32.0f) Respawn();   // fell out
        m_Feet.Set(m_Body.GetFeet());
        m_Camera.Follow(m_Body.GetFeet(), dt);
        m_Camera.Update(dt);
    }
    void OnRender2D(Renderer2D& r) override
    {
        const f32 alpha = GetRenderAlpha();
        m_Camera.SetViewSize(Vec2(m_App.GetWindowSize()));
        m_Camera.SetTargetSize({static_cast<f32>(m_App.GetRenderer().GetFrameWidth()),
                                static_cast<f32>(m_App.GetRenderer().GetFrameHeight())});
        m_Camera.SetRenderAlpha(alpha);
        r.Begin(m_Camera);
        m_Map->Draw(r, m_Camera.GetVisibleBounds());
        const Aabb box = m_Body.GetBox();
        r.DrawRect(box.Min, box.Max - box.Min, {1, 1, 0, 1});
        r.End();
    }
private:
    void Respawn()
    {
        m_Body = PlatformerBody{.Position = m_Spawn, .HalfSize = {5.0f, 7.0f}};
        m_Feet.Snap(m_Body.GetFeet());       // no slide across the level
        m_Camera.SetPosition(m_Spawn);
        m_Camera.Snap();
    }
    Application& m_App;
    AssetHandle<Tilemap> m_Map;
    Camera2D m_Camera;
    PlatformerBody m_Body;
    PlatformerTunables m_Tunables;           // defaults: Gravity 1400, JumpVelocity 400, RunSpeed 140
    Interpolated<Vec2> m_Feet;
    Vec2 m_Spawn{};
};
```

### Example 6: `Ui` options panel (overlay scene) + `SaveSystem` settings

```cpp
#include <Emerald/Emerald.h>

using namespace Emerald;

struct Settings { f32 Music = 0.8f; bool Fullscreen = false; i32 Scale = 1; };

class OptionsScene final : public Scene {
public:
    explicit OptionsScene(Application& app)
        : Scene("Options"), m_App(app), m_Saves(SaveSystem::DefaultFolder("MyOrg", "MyGame"), 1)
    {
        DrawBelow = true;                                   // overlay: the scene below stays visible
        BindDefaultUiActions(app.GetInput());               // once is enough; harmless to repeat
        m_Font = app.GetAssets().Load<Font>("fonts/PressStart2P-Regular.ttf", {.Size = 16.0f});
        if (LoadResult loaded = m_Saves.Load("settings")) {
            m_Settings.Music = loaded.Data.GetFloat("audio.music", m_Settings.Music);
            m_Settings.Fullscreen = loaded.Data.GetBool("video.fullscreen", false);
        } else if (loaded.Error != SaveError::NotFound) {
            EM_WARN("Settings: {}", loaded.Message);
        }
    }
    void OnUpdate(f32 dt) override
    {
        const Input& input = m_App.GetInput();
        const Vec2 size(m_App.GetWindowSize());
        m_Ui.Begin(ReadUiInput(input, input.GetMouse().GetPosition()), dt);
        m_Ui.BeginPanel("OPTIONS", {.Position = size * 0.5f, .Width = 400.0f, .Pivot = {0.5f, 0.5f}});
        if (m_Ui.Slider("Music", &m_Settings.Music, 0.0f, 1.0f))
            m_App.GetAudio().SetGroupVolume(AudioGroup::Music, m_Settings.Music);
        if (m_Ui.Toggle("Fullscreen", &m_Settings.Fullscreen))
            m_App.GetWindow().SetFullscreen(m_Settings.Fullscreen);
        m_Ui.Choice("Scale", &m_Settings.Scale, {"x1", "x2", "x3"});
        m_Ui.Columns(2);
        if (m_Ui.Button("Defaults")) m_Settings = {};
        if (m_Ui.Button("Back") || m_Ui.WasBackPressed()) {
            SaveData data;
            data.SetFloat("audio.music", m_Settings.Music);
            data.SetBool("video.fullscreen", m_Settings.Fullscreen);
            m_Saves.Save("settings", data);
            GetStack()->Pop();
        }
        m_Ui.EndPanel();
        m_Ui.End();
    }
    void OnRender2D(Renderer2D& r) override
    {
        const Vec2 size(m_App.GetWindowSize());
        r.Begin(Mat4::OrthoPixelSpace(size.x, size.y));
        m_Ui.Draw(r, *m_Font);
        r.End();
    }
private:
    Application& m_App;
    SaveSystem m_Saves;
    Ui m_Ui;
    AssetHandle<Font> m_Font;
    Settings m_Settings;
};
```

### Example 7: Particles from an effect file, audio (file + `Synth`), tweens and timers

```cpp
#include <Emerald/Emerald.h>

using namespace Emerald;

class JuiceScene final : public Scene {
public:
    explicit JuiceScene(Application& app) : Scene("Juice"), m_App(app)
    {
        m_Sparks = app.GetAssets().Load<ParticleEffect>("particles/sparks.json");
        m_Boom = app.GetAssets().Load<Sound>("audio/boom.wav");
        // Procedural sfx, no files:
        Synth::Tone tone{.Shape = Synth::Wave::Square, .Seconds = 0.15f, .StartHz = 880.0f, .EndHz = 220.0f};
        m_Blip = Synth::ToSound(Synth::Generate(tone));
        // Tweens target pointers; they move the value over time.
        const TweenId drop = m_Tweens.To(&m_TitleY, 70.0f, 0.9f, {.Curve = Easing::BounceOut});
        m_Tweens.FromTo(&m_HintAlpha, 0.0f, 1.0f, 0.3f, {.After = drop});
        m_Timers.After(2.0f, [this] { EM_INFO("hint shown"); });
        m_Blink = m_Timers.Every(0.5f, [this] { m_On = !m_On; });
    }
    void OnUpdate(f32 dt) override
    {
        m_Tweens.Update(dt);
        m_Timers.Update(dt);
        m_Particles.Update(dt);
        Audio& audio = m_App.GetAudio();
        if (m_App.GetInput().WasActionPressed("Jump")) {
            m_Particles.Emit(m_Sparks->GetConfig(), {160.0f, 120.0f}, m_Sparks->Burst);
            audio.Play(*m_Boom, {.Volume = 0.8f, .Pan = -0.3f});
            audio.Play(m_Blip, {.Position = Vec2(100.0f, 100.0f)});   // spatial
        }
        audio.SetListener({160.0f, 120.0f});
    }
    void OnRender2D(Renderer2D& r) override
    {
        r.Begin(Mat4::OrthoPixelSpace(320.0f, 240.0f));
        m_Particles.Draw(r, {.Blend = m_Sparks->Blend});
        DrawDebugText(r, {10.0f, m_TitleY}, "TITLE", {1, 1, 1, m_HintAlpha}, 3);
        r.End();
    }
private:
    Application& m_App;
    AssetHandle<ParticleEffect> m_Sparks;
    AssetHandle<Sound> m_Boom;
    Sound m_Blip;
    ParticleSystem m_Particles{4096};
    Tweens m_Tweens;
    Timers m_Timers;
    TimerId m_Blink;
    f32 m_TitleY = -80.0f;
    f32 m_HintAlpha = 0.0f;
    bool m_On = false;
};
```


## 5. Pitfalls and rules of thumb (things that are easy to get wrong)

1. **Angles are radians.** `Transform::Rotation`, `SpriteOptions::Rotation`, `Camera2D::SetRotation`, `Light` cone angles, `ParticleEmitterConfig::Angle`, `Velocity::Angular` (rad/s). Use `ToRadians(deg)`. `Edit::Angle(label, f32& radians)` takes radians and only *displays* degrees. Particle JSON files use degrees; C++ config uses radians.
2. **Pixel space is +Y down.** `Mat4::OrthoPixelSpace(w, h)` puts (0,0) top-left; mouse coords and `GetWindowSize()` use it. Positive rotation is clockwise on screen. Stick `LeftY` +1 = down.
3. **Colors are `Vec4{r,g,b,a}` floats 0..1** (not packed ints, not bytes). Lights/ambient/transition colors are `Vec3`. `ClearColor` is the `Color{R,G,B,A}` struct. `Edit::Color` takes `Vec4&`.
4. **Fixed vs. variable update.** Gameplay/physics in `OnFixedUpdate(dt)` (constant dt, 120 Hz default, can run 0..8 times a frame); per-frame things in `OnUpdate`. `WasActionPressed` means "since the last fixed step" in `OnFixedUpdate` and "since the last frame" in `OnUpdate`. Update `Camera2D`/`Tweens`/`Timers`/`ParticleSystem`/`Animator` with the dt of the hook you call them from, consistently. `Tweens`, `Timers`, `ParticleSystem`, `Animator`, `Ui` do not update themselves: call `Update(dt)`.
5. **Draw only inside `OnRender2D`, between `r.Begin(...)` and `r.End()`.** Every batch needs a projection: `r.Begin(camera)` for world space, `r.Begin(Mat4::OrthoPixelSpace(w, h))` for HUD/UI. Draw order = call order; group sprites by texture/atlas for fewer draw calls. Lighting only affects sprites drawn while `SetLightingEnabled(true)`.
6. **Entity lifetime.** `Destroy()` is deferred: the entity is invalid (`IsValid()` false, skipped by `Each`) but its components still exist until `World::Flush()` (call once per frame outside `Each`). Check kept handles with `IsValid()`, not `TryGet()`. `World::Clear()` is not for use inside `Each`. `Entity::Add<T>` replaces an existing T and returns nothing for empty tag structs. `Each<Ts...>` takes data components only; test tags with `Has<Tag>()`. `World` is non-copyable/non-movable and entities point at it: give each scene its own `World m_World;` member (never move/copy a scene's world).
7. **Component structs use designated initializers in declaration order**: `Transform{.Position = p, .Rotation = a}`; `SpriteRenderer{.Image = s, .Options = {...}, .Layer = 1}`; `SpriteOptions{.Size, .Scale, .Rotation, .Origin, .Tint, .FlipX, .FlipY, .PixelSnap, .NormalMap}` (that order); `Velocity{.Linear, .Angular}`.
8. **`Sprite::Source` is a raw pointer.** Keep the `AssetHandle<Texture>`/`AssetHandle<TextureAtlas>` alive as long as sprites/animators use it (member handles, or `Keep(handle)` in a `Scene`). Dropping the last handle unloads the texture at the next frame.
9. **Assets never return null/optional**: `Assets::Load<T>` gives a placeholder on failure (logged) instead; relative paths are relative to the assets root (`Paths::GetBasePath()` unless `SetRoot`). Direct `Texture::Load/Font::Load/Tilemap::Load/TextureAtlas::Load` take a `GpuDevice*` (`GetRenderer().GetDevice()`) and return `std::optional`. Prefer `Assets`.
10. **Input names**: actions/axes are strings (letters, digits, `. _ -`); a typo is silently "never pressed". Bind once (e.g. `OnStart`), query by name. Don't read raw keyboard state for gameplay unless you need the key itself (`Keyboard`/`Mouse` are for rebinding UIs, cursor position).
11. **Scene stack changes are queued**; the scene being pushed is entered this frame but first updated next frame. Overlay scenes set `DrawBelow = true` in their constructor. Only the top scene gets input. `Scene` hooks are `OnEnter/OnExit/OnPause/OnResume`, not `OnStart/OnShutdown` (those are `Application`'s).
12. **`Application` hooks and getters are on `Application`; scenes reach them through a reference you pass in** (`Application&`); there is no global engine pointer. `GetWorld()` is the app-level world; scenes normally own their own.
13. **Memory**: `GetFrameAllocator()` memory is invalid after the frame ends and is main-thread only; use `GetSharedPoolAllocator()` or plain allocation on worker threads. Never store `PmrVector`s built on the frame arena in members.
14. **Threads**: all engine objects (`Renderer2D`, `Input`, `Audio`, `Assets`, `World`, `Ui`) are main-thread only. Use `GetThreadPool().Submit/ParallelFor` for pure computation; don't call `WaitIdle`/`ParallelFor` from inside a task.
15. **ImGui is optional.** Guard raw `ImGui::` calls with `#if EMERALD_WITH_IMGUI` and include `<imgui.h>` only there; the `Edit::*` widgets, `EntityInspector`, `Tweak<T>` and `GetTweaks()` are safe to call in any build (no-ops without ImGui; `Tweak<T>` then equals its default). Values tuned in the panel are not applied in non-ImGui builds: copy them back to code.
16. **Rendering is SDL GPU + HLSL only.** New shaders: add `.hlsl` files to the target with `emerald_add_shaders`, load with `LoadShader(device, ShaderDesc{...})`, then `CreateGraphicsPipeline`; raw draws belong in `OnRender(GpuRenderPass*)`. Do not use OpenGL/SDL_Renderer/`SDL_GPU*` types in game code: use the `Gpu*` opaque types from `Renderer/Gpu.h`.
17. **Math**: `Vec2i` → `Vec2` needs an explicit conversion (`Vec2(GetWindowSize())`); `Min`/`Max`/`Clamp`/`Lerp` live in `Emerald` (not `std::`) and `Min/Max(Vec2,Vec2)` are component-wise; `Cross(Vec2,Vec2)` returns a scalar; `Mat4` is column-major and composes right-to-left (`Projection * Translate * RotateZ * Scale`). Use `f32` and `f` suffixes (`0.5f`), not `double`, in engine-facing code.
18. **Collision**: `Contact::Normal` points from the first argument to the second; separate by moving the second by `Normal * Depth` (or half each way). `CollisionSystem::Update` result is valid until the next `Update`; `CollisionEvent::A` has the smaller id. Colliders touch only when each one's `Layer` bit is in the other's `Mask`.
19. **Platformer**: `PlatformerBody::Position` is the box *center* (`GetFeet()` for the bottom center); call `StepPlatformer` once per fixed step; the `Jumped/Landed/Hit*` flags are per-step outputs. The jump height is `JumpVelocity^2 / (2 * Gravity)`.
20. **Audio fade args are milliseconds** (`Stop(voice, 80.0f)`, `PlayMusic(path, 400.0f)`); volumes are 0..1 linear; `Pan` -1..+1; `Audio::Play` returns an invalid `VoiceHandle` when there is no audio device (still safe to pass around).
21. **Style to match when adding code**: `PascalCase` functions/types, `m_` members, `kConstant`, `f32`/`u32`/`usize` aliases, plain `bool`, `[[nodiscard]]` on getters, 4-space indent, braces on a new line for function bodies, `EM_INFO/WARN/ERROR` for game logging, no third-party types in new public headers, `override` on hooks, `Emerald::` prefix in headers, and `std::optional`/`bool` + logged error (not exceptions) for failures.

## 6. Where to look next
`docs/*.md` (core, rendering, animation-and-effects, physics, gameplay, assets-audio-saves, tools, building), `sandbox/src/*.h` (one scene per feature: `SwarmScene.h` ECS, `PlatformerScene.h`, `OptionsScene.h` UI, `DialogueScene.h`, `ParticlesScene.h`, `LightingScene.h`, `TilemapScene.h`), and `tests/*.cpp` (every public API has a test showing exact usage). When the docs and the headers disagree, the headers win.
