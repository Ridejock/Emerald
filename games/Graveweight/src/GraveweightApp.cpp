#include "GraveweightApp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <Emerald/Math/Math.h>

#include "Anim/KnightAnim.h"
#include "Anim/LocalAnim.h"
#include "InputMap.h"
#include "ServiceUi.h"

namespace {

using Graveweight::ActionPhase;
using Graveweight::Arena;
using Graveweight::Entity;
using Graveweight::EntityKind;
using Graveweight::EquipSlot;
using Graveweight::ItemId;
using Graveweight::TierName;
using Graveweight::WeightTier;
using Emerald::DrawDebugText;
using Emerald::GamepadAxis;
using Emerald::GamepadButton;
using Emerald::Key;
using Emerald::Mat4;
using Emerald::MouseButton;
using Emerald::Vec2;
using Emerald::Vec4;
using Emerald::Synth::ApplyDecay;
using Emerald::Synth::Generate;
using Emerald::Synth::ToSound;
using Emerald::Synth::Wave;

Vec4 TierColor(WeightTier tier)
{
    switch (tier) {
    case WeightTier::Light:
        return {0.45f, 0.90f, 0.70f, 1.0f};
    case WeightTier::Medium:
        return {0.85f, 0.85f, 0.55f, 1.0f};
    case WeightTier::Heavy:
        return {0.95f, 0.62f, 0.28f, 1.0f};
    case WeightTier::Overloaded:
        return {0.95f, 0.32f, 0.32f, 1.0f};
    }
    return {1.0f, 1.0f, 1.0f, 1.0f};
}

struct FacingSprite {
    const char* Suffix = "e";
    bool FlipX = false;
};

FacingSprite PickFacing(Vec2 facing)
{
    const f32 angle_ = std::atan2(facing.y, facing.x);
    const f32 step_ = 0.785398163f;
    int sector_ = static_cast<int>(std::floor((angle_ + step_ * 0.5f) / step_));
    if (sector_ < 0)
        sector_ += 8;
    sector_ %= 8;
    switch (sector_) {
    case 0:
        return {"e", false};
    case 1:
        return {"se", false};
    case 2:
        return {"s", false};
    case 3:
        return {"se", true};
    case 4:
        return {"e", true};
    case 5:
        return {"ne", true};
    case 6:
        return {"n", false};
    default:
        return {"ne", false};
    }
}

f32 CleanDisplayValue(f32 value)
{
    return std::fabs(value) < 0.0005f ? 0.0f : value;
}

std::string FormatOneDecimal(f32 value)
{
    char text_[32] = {};
    std::snprintf(text_, sizeof(text_), "%.1f", CleanDisplayValue(value));
    if (std::strcmp(text_, "-0.0") == 0)
        return "0.0";
    return text_;
}

std::string FormatWhole(f32 value)
{
    const int whole_ = static_cast<int>(std::lround(CleanDisplayValue(value)));
    return std::to_string(whole_ == 0 ? 0 : whole_);
}

std::string FormatMitigationPercent(f32 mitigation)
{
    return FormatOneDecimal(CleanDisplayValue(mitigation) * 100.0f) + "%";
}

Vec4 HexRgb(int r, int g, int b, f32 alpha = 1.0f)
{
    return {static_cast<f32>(r) / 255.0f, static_cast<f32>(g) / 255.0f, static_cast<f32>(b) / 255.0f,
            alpha};
}

void DrawDashedRect(Emerald::Renderer2D& renderer, Vec2 min, Vec2 size, Vec4 color)
{
    const f32 dash_ = 3.0f;
    const f32 gap_ = 2.0f;
    auto dashLine_ = [&](Vec2 from, Vec2 to) {
        const Vec2 delta_ = to - from;
        const f32 length_ = std::sqrt(delta_.x * delta_.x + delta_.y * delta_.y);
        if (length_ <= 0.001f)
            return;
        const Vec2 dir_{delta_.x / length_, delta_.y / length_};
        for (f32 at_ = 0.0f; at_ < length_; at_ += dash_ + gap_) {
            const f32 end_ = std::min(length_, at_ + dash_);
            renderer.DrawLine(from + dir_ * at_, from + dir_ * end_, color);
        }
    };
    const Vec2 max_ = min + size;
    dashLine_(min, {max_.x, min.y});
    dashLine_({max_.x, min.y}, max_);
    dashLine_(max_, {min.x, max_.y});
    dashLine_({min.x, max_.y}, min);
}

void DrawCheckMark(Emerald::Renderer2D& renderer, Vec2 center, Vec4 color)
{
    renderer.DrawLine(center + Vec2(-3.0f, 0.0f), center + Vec2(-1.0f, 2.5f), color);
    renderer.DrawLine(center + Vec2(-1.0f, 2.5f), center + Vec2(3.5f, -3.0f), color);
}

std::string FormatSignedPercent(f32 multiplier)
{
    const int percent_ = static_cast<int>(std::lround(CleanDisplayValue((multiplier - 1.0f) * 100.0f)));
    if (percent_ > 0)
        return "+" + std::to_string(percent_) + "%";
    if (percent_ < 0)
        return std::to_string(percent_) + "%";
    return "+0%";
}

bool EnvFlagEnabled(const char* name)
{
#if defined(_WIN32)
    char value_[32] = {};
    const DWORD length_ =
        GetEnvironmentVariableA(name, value_, static_cast<DWORD>(sizeof(value_)));
    if (length_ == 0 || length_ >= sizeof(value_))
        return false;
    return value_[0] != '\0' && std::strcmp(value_, "0") != 0;
#else
    const char* value_ = std::getenv(name);
    return value_ != nullptr && value_[0] != '\0' && value_[0] != '0';
#endif
}

std::filesystem::path FindPhase0Root()
{
    namespace fs = std::filesystem;
    std::vector<fs::path> candidates_;
    candidates_.push_back(Emerald::Paths::GetBasePath() / "assets" / "phase0");
    candidates_.push_back(fs::current_path() / "assets" / "phase0");
    candidates_.push_back(fs::current_path() / "bin" / "assets" / "phase0");
    candidates_.push_back(fs::current_path() / "build" / "debug" / "bin" / "assets" / "phase0");
#if defined(__linux__)
    std::error_code error_;
    const fs::path exe_ = fs::read_symlink("/proc/self/exe", error_);
    if (!error_)
        candidates_.insert(candidates_.begin(), exe_.parent_path() / "assets" / "phase0");
#endif
#ifdef GRAVEWEIGHT_SOURCE_ASSETS
    candidates_.push_back(fs::path(GRAVEWEIGHT_SOURCE_ASSETS) / "phase0");
#endif
    for (const fs::path& candidate_ : candidates_) {
        if (fs::exists(candidate_ / "manifest.json"))
            return candidate_;
    }
    return candidates_[0];
}

const char* ItemSprite(ItemId item)
{
    switch (item) {
    case ItemId::Sword:
        return "items/item_sword.png";
    case ItemId::Dagger:
        return "items/item_dagger.png";
    case ItemId::Axe:
        return "items/item_axe.png";
    case ItemId::Warhammer:
        return "items/item_warhammer.png";
    case ItemId::Shield:
        return "items/item_shield_kite.png";
    case ItemId::Draught:
        return "items/item_health_potion.png";
    case ItemId::GoldIdol:
    case ItemId::CoinSack:
    case ItemId::JeweledCrown:
    case ItemId::RelicCoffer:
    case ItemId::SmallGem:
    case ItemId::TombRing:
    case ItemId::GildedSignet:
    case ItemId::GoldenGoblet:
    case ItemId::WardenReliquary:
        return "items/item_gold_pile.png";
    case ItemId::CursedIdol:
    case ItemId::BloodCharm:
    case ItemId::GreedAmulet:
        return "items/item_cursed_amulet.png";
    case ItemId::LightArmor:
    case ItemId::MediumArmor:
    case ItemId::HeavyArmor:
    case ItemId::None:
        return "";
    }
    return "";
}

std::string FormatLootLine(Graveweight::ItemInstance item)
{
    const Graveweight::ItemDef& def_ = Graveweight::GetItem(item);
    std::string line_ = def_.Name;
    if (Graveweight::UsesCraftsmanship(item.Id)) {
        line_ += "  ";
        line_ += Graveweight::CraftsmanshipName(item.Quality);
    }
    line_ += "  ";
    line_ += FormatOneDecimal(Graveweight::InstanceWeight(item));
    line_ += "W  ";
    line_ += FormatWhole(Graveweight::InstanceSaleValue(item));
    line_ += "G  ";
    line_ += FormatOneDecimal(Graveweight::WeightToValueRatio(item));
    line_ += "G/W";
    return line_;
}

const char* PackSprite(Graveweight::BackpackKind kind)
{
    switch (kind) {
    case Graveweight::BackpackKind::Pouch:
        return "backpacks/backpack_pouch.png";
    case Graveweight::BackpackKind::Leather:
        return "backpacks/backpack_leather.png";
    case Graveweight::BackpackKind::Ironbound:
        return "backpacks/backpack_ironbound.png";
    case Graveweight::BackpackKind::Expedition:
        return "backpacks/backpack_expedition.png";
    case Graveweight::BackpackKind::Enchanted:
        return "backpacks/backpack_leather.png";
    }
    return "backpacks/backpack_pouch.png";
}

} // namespace

void GraveweightApp::OnStart()
{
    BindControls();
    MakeSounds();
    LoadArt();
    m_Camera.SetViewSize({kViewWidth, kViewHeight});
    m_Camera.SetZoom(1.0f);
    m_Camera.SetPixelSnap(true);
    m_Arena.BeginRun();
    m_HadBackpack = m_Arena.GetPlayer().m_Inventory.HasBackpack();
    m_KnightWasAlive = m_Arena.GetPlayer().m_Alive;
    m_KnightPose = Graveweight::EvaluateKnightPose(MakeKnightAnimInput());
    m_RunEpochSeen = m_Arena.GetRunEpoch();
    SyncCameraToWorld();
    m_Camera.SetPosition(m_Arena.GetPlayer().m_Body.Position);
    m_Camera.Snap();
    if (EnvFlagEnabled("GRAVEWEIGHT_SHOW_INVENTORY")) {
        m_Arena.LoadScenario(Graveweight::Scenario::Skirmisher);
        m_Arena.DebugGivePlayerItem(Graveweight::ItemInstance{Graveweight::ItemId::RelicCoffer});
        m_Arena.DebugGivePlayerItem(
            Graveweight::ItemInstance{Graveweight::ItemId::Sword, Graveweight::Craftsmanship::Fine});
        m_Arena.DebugGivePlayerItem(Graveweight::ItemId::GreedAmulet);
        m_Arena.DebugGivePlayerItem(Graveweight::ItemId::SmallGem);
        m_ShowInventory = true;
        m_Arena.SetInventoryOpen(true);
        m_InventoryIndex = 8;
        RebuildInventoryRows();
    }
}

void GraveweightApp::BindControls()
{
    Emerald::Input& input_ = GetInput();
    // Mouse + keyboard: Ervin's locked Phase 0 keymap.
    input_.BindAxis("MoveX", Key::A, Key::D);
    input_.BindAxis("MoveY", Key::W, Key::S);
    input_.BindAxis("MoveX", GamepadAxis::LeftX);
    input_.BindAxis("MoveY", GamepadAxis::LeftY);
    input_.BindAxis("AimX", GamepadAxis::RightX);
    input_.BindAxis("AimY", GamepadAxis::RightY);

    input_.BindAction("LightAttack", {MouseButton::Left});
    input_.BindAction("LightAttack", {GamepadButton::RightTrigger});
    input_.BindAction("HeavyAttack", {MouseButton::Right});
    input_.BindAction("HeavyAttack", {GamepadButton::LeftTrigger});
    input_.BindAction("Dodge", {Key::Space});
    input_.BindAction("Dodge", {GamepadButton::South});
    input_.BindAction("Block", {Key::LeftShift, Key::RightShift});
    input_.BindAction("Block", {GamepadButton::North});
    input_.BindAction("Interact", {Key::E});
    input_.BindAction("Interact", {GamepadButton::East});
    input_.BindAction("Consumable", {Key::Q});
    input_.BindAction("Consumable", {GamepadButton::West});
    input_.BindAction("DropBackpack", {Key::F});
    input_.BindAction("DropBackpack", {GamepadButton::Back, GamepadButton::LeftShoulder});
    input_.BindAction("Inventory", {Key::Tab});
    input_.BindAction("Inventory", {GamepadButton::DPadDown});
    input_.BindAction("Pause", {Key::Escape});
    input_.BindAction("Pause", {GamepadButton::Start});
    input_.BindAction("SwapWeapon", {Graveweight::kQuickSwapKey});
    input_.BindAction("SwapWeapon", {Graveweight::kQuickSwapButton});

    // Prototype helpers kept off the locked keymap. R and 1-3 stay arena debug controls.
    input_.BindAction("Drop", {Key::G});
    input_.BindAction("Sword", {Key::Z});
    input_.BindAction("Shield", {Key::X});
    input_.BindAction("Armor", {Key::V});
    input_.BindAction("LightScenario", {Key::Num1, Key::F1});
    input_.BindAction("HeavyScenario", {Key::Num2, Key::F2});
    input_.BindAction("OverloadedScenario", {Key::Num3, Key::F3});
    input_.BindAction("Reset", {Key::R});
    input_.BindAction("NewSeed", {Key::N});
    input_.BindAction("ToggleSandbox", {Key::F6});
    input_.BindAction("ToggleMinimapReveal", {Key::F7});
    input_.BindAction("ToggleAiInspector", {Key::F8});
    input_.BindAction("AiInspectorPrev", {Key::F9});
    input_.BindAction("AiInspectorNext", {Key::F10});
    input_.BindAction("TogglePerceptionDebug", {Key::F11});
    input_.BindAction("Quit", {Key::Enter});
}

void GraveweightApp::SyncCameraToWorld()
{
    const Vec2 size_ = m_Arena.GetWorldSize();
    m_Camera.SetBounds({{0.0f, 0.0f}, {size_.x, size_.y}});
}

Graveweight::PlayerCommand GraveweightApp::ReadCommand()
{
    const Emerald::Vec2i window_ = GetWindowSize();
    m_Camera.SetTargetSize(Vec2(window_));
    return Graveweight::ReadPlayerCommand(GetInput(), m_Camera, m_Arena.GetPlayer().m_Body.Position,
                                         m_Arena.GetPlayer().m_Body.Facing, Vec2(window_), m_AimDevice);
}

void GraveweightApp::CaptureAttackEdges()
{
    Emerald::Input& input_ = GetInput();
    const Emerald::Mouse& mouse_ = input_.GetMouse();
    const bool lightDown_ =
        input_.IsActionDown("LightAttack") || mouse_.IsButtonDown(MouseButton::Left);
    const bool heavyDown_ =
        input_.IsActionDown("HeavyAttack") || mouse_.IsButtonDown(MouseButton::Right);

    // Latch press edges, and also a rising button-down if a short/synthetic click's edge was
    // already consumed before this poll. Holding the button must not retrigger every step.
    if (input_.WasActionPressed("LightAttack") || mouse_.WasButtonPressed(MouseButton::Left) ||
        (lightDown_ && !m_LightAttackHeld))
        m_LightAttackLatch = true;
    if (input_.WasActionPressed("HeavyAttack") || mouse_.WasButtonPressed(MouseButton::Right) ||
        (heavyDown_ && !m_HeavyAttackHeld))
        m_HeavyAttackLatch = true;

    m_LightAttackHeld = lightDown_;
    m_HeavyAttackHeld = heavyDown_;
}

void GraveweightApp::OnFixedUpdate(f32 dt)
{
    if (m_Paused)
        return;
    if (m_Arena.IsServiceOpen()) {
        m_RanFixedStep = true;
        m_LightAttackLatch = false;
        m_HeavyAttackLatch = false;
        return;
    }
    CaptureAttackEdges();
    Graveweight::PlayerCommand command_ = ReadCommand();
    command_.LightAttack = command_.LightAttack || m_LightAttackLatch;
    command_.HeavyAttack = command_.HeavyAttack || m_HeavyAttackLatch;
    m_LightAttackLatch = false;
    m_HeavyAttackLatch = false;
    if (m_ShowInventory) {
        command_.InventoryOpen = true;
        command_.Move = {};
        command_.LightAttack = false;
        command_.HeavyAttack = false;
        command_.Dodge = false;
        command_.Block = false;
        command_.SwapWeapon = false;
    }
    if (m_SuppressGameplayFrames > 0) {
        command_.Move = {};
        command_.LightAttack = false;
        command_.HeavyAttack = false;
        command_.Dodge = false;
        command_.Block = false;
        command_.Interact = false;
        command_.Drop = false;
        command_.DesperateEscape = false;
        command_.UseConsumable = false;
        command_.SwapWeapon = false;
        --m_SuppressGameplayFrames;
    }
    m_RanFixedStep = true;
    const bool serviceWasOpen_ = m_Arena.IsServiceOpen();
    m_Arena.Step(dt, command_);
    if (!serviceWasOpen_ && m_Arena.IsServiceOpen())
        Graveweight::ResetServiceUi(m_ServiceUi);
    SyncCameraToWorld();
    if (m_ShowInventory && !m_Arena.IsInventoryOpen())
        m_ShowInventory = false;
    PlayEvents();
    UpdateKnightAnim(dt);
    UpdateFx(dt);
    m_DustCooldown = std::max(0.0f, m_DustCooldown - dt);
    for (const Entity& enemy_ : m_Arena.GetEnemies()) {
        const bool carrying_ = enemy_.m_Inventory.HasBackpack() || !enemy_.m_Inventory.GetOtherCarried().empty();
        if (enemy_.m_Alive && carrying_ && Emerald::Length(enemy_.m_Body.Velocity) > 20.0f &&
            m_DustCooldown <= 0.0f) {
            SpawnFx(Graveweight::SimEventKind::Dodge, enemy_.m_Body.Position, 0.0f);
            m_DustCooldown = 0.18f;
        }
    }
    m_Camera.Follow(m_Arena.GetPlayer().m_Body.Position, dt);
    if (m_Arena.GetShake() > 0.0f)
        m_Camera.AddTrauma(m_Arena.GetShake() * dt * 8.0f);
    m_Camera.Update(dt);
}

void GraveweightApp::OnUpdate(f32 /*deltaSeconds*/)
{
    // Frames with no fixed step still see the click here. Keep it until the next sim tick.
    if (!m_Paused && !m_RanFixedStep)
        CaptureAttackEdges();
    m_RanFixedStep = false;

    if (m_Arena.GetRunEpoch() != m_RunEpochSeen) {
        m_RunEpochSeen = m_Arena.GetRunEpoch();
        m_LightAttackLatch = false;
        m_HeavyAttackLatch = false;
        m_ShowInventory = false;
        m_PackDropping = false;
        m_PackPickingUp = false;
        m_PackAnimTime = 0.0f;
        m_KnightClipTime = 0.0f;
        m_HadBackpack = m_Arena.GetPlayer().m_Inventory.HasBackpack();
    }

    const bool runMenu_ = m_Arena.IsDescentOpen() || m_Arena.IsRunDeceased();
    if (!m_Arena.IsServiceOpen() && !runMenu_ && GetInput().WasActionPressed("Pause"))
        m_Paused = !m_Paused;
    if (m_Paused && GetInput().WasActionPressed("Quit"))
        Quit();
    if (!m_Paused && GetInput().WasActionPressed("NewSeed") && m_Arena.IsDungeonMode() &&
        !m_Arena.IsDescentOpen() && !m_Arena.IsRunDeceased()) {
        m_Arena.BeginRun();
        SnapCameraToPlayer();
    }
    if (!m_Paused && GetInput().WasActionPressed("ToggleSandbox")) {
        if (m_Arena.IsDungeonMode())
            m_Arena.EnterSandbox();
        else
            m_Arena.BeginRun();
        SyncCameraToWorld();
        m_Camera.SetPosition(m_Arena.GetPlayer().m_Body.Position);
        m_Camera.Snap();
        m_ShowInventory = false;
        m_Arena.SetInventoryOpen(false);
        m_PackDropping = false;
        m_PackPickingUp = false;
        m_PackAnimTime = 0.0f;
        m_KnightClipTime = 0.0f;
        m_HadBackpack = m_Arena.GetPlayer().m_Inventory.HasBackpack();
        m_KnightPose = Graveweight::EvaluateKnightPose(MakeKnightAnimInput());
    }
    if (!m_Paused && GetInput().WasActionPressed("ToggleMinimapReveal"))
        m_RevealMinimapRoles = !m_RevealMinimapRoles;
    if (!m_Paused && GetInput().WasActionPressed("ToggleAiInspector"))
        m_ShowAiInspector = !m_ShowAiInspector;
    if (!m_Paused && m_ShowAiInspector && GetInput().WasActionPressed("AiInspectorPrev"))
        CycleAiInspector(-1);
    if (!m_Paused && m_ShowAiInspector && GetInput().WasActionPressed("AiInspectorNext"))
        CycleAiInspector(1);
    if (!m_Paused && GetInput().WasActionPressed("TogglePerceptionDebug"))
        m_ShowPerceptionDebug = !m_ShowPerceptionDebug;
    if (!m_Paused && !m_Arena.IsServiceOpen() && !runMenu_ && GetInput().WasActionPressed("Inventory")) {
        const bool padToggle_ =
            GetInput().GetGamepads().WasButtonPressed(GamepadButton::DPadDown);
        if (!m_ShowInventory) {
            m_ShowInventory = true;
            m_Arena.SetInventoryOpen(true);
            m_InventoryIndex = 0;
            RebuildInventoryRows();
        } else if (!padToggle_) {
            m_ShowInventory = false;
            m_Arena.SetInventoryOpen(false);
        }
    }
    if (m_Arena.IsRunDeceased()) {
        m_ShowInventory = false;
        m_Paused = false;
        if (!m_HandlingSummary) {
            Graveweight::ResetRunUi(m_SummaryUi);
            m_HandlingSummary = true;
        }
        m_HandlingDescent = false;
        HandleRunSummaryUi();
    } else if (m_Arena.IsDescentOpen()) {
        m_ShowInventory = false;
        if (!m_HandlingDescent) {
            Graveweight::ResetRunUi(m_DescentUi);
            m_HandlingDescent = true;
        }
        m_HandlingSummary = false;
        HandleDescentUi();
    } else {
        m_HandlingDescent = false;
        m_HandlingSummary = false;
        if (!m_Paused && m_ShowInventory)
            HandleInventoryUi();
        if (!m_Paused && m_Arena.IsServiceOpen())
            HandleServiceUi();
    }
}

void GraveweightApp::OnRender2D(Emerald::Renderer2D& renderer)
{
    const Emerald::Vec2i window_ = GetWindowSize();
    m_Camera.SetTargetSize(Vec2(window_));
    m_Camera.SetRenderAlpha(GetRenderAlpha());

    renderer.Begin(m_Camera);
    DrawWorld(renderer);
    DrawPerceptionDebug(renderer);
    renderer.End();

    renderer.Begin(Mat4::OrthoPixelSpace(static_cast<f32>(window_.x), static_cast<f32>(window_.y)));
    DrawHud(renderer);
    DrawAiInspector(renderer);
    renderer.End();
}

void GraveweightApp::PlayEvents()
{
    for (const Graveweight::SimEvent& event_ : m_Arena.GetEvents()) {
        switch (event_.Kind) {
        case Graveweight::SimEventKind::Swing:
            GetAudio().Play(m_Swing, {.Volume = 0.35f});
            break;
        case Graveweight::SimEventKind::Hit:
            GetAudio().Play(m_Hit, {.Volume = 0.55f});
            SpawnFx(event_.Kind, event_.Position, event_.Amount);
            break;
        case Graveweight::SimEventKind::Block:
            GetAudio().Play(m_Block, {.Volume = 0.50f});
            SpawnFx(Graveweight::SimEventKind::Stagger, event_.Position, event_.Amount);
            break;
        case Graveweight::SimEventKind::Dodge:
        case Graveweight::SimEventKind::Brace:
            GetAudio().Play(m_Dodge, {.Volume = 0.40f});
            SpawnFx(event_.Kind, event_.Position, event_.Amount);
            break;
        case Graveweight::SimEventKind::Loot:
        case Graveweight::SimEventKind::Drop:
        case Graveweight::SimEventKind::Pickup:
            GetAudio().Play(m_Loot, {.Volume = 0.45f});
            break;
        case Graveweight::SimEventKind::Hurt:
        case Graveweight::SimEventKind::Death:
        case Graveweight::SimEventKind::Stagger:
            GetAudio().Play(m_Hurt, {.Volume = 0.50f});
            SpawnFx(event_.Kind, event_.Position, event_.Amount);
            break;
        }
    }
    m_Arena.ClearEvents();
}

void GraveweightApp::LoadLocalAnims()
{
    m_LocalAnimDir = Graveweight::FindLocalAnimDir();
    m_LocalSprites.clear();
    std::error_code error_;
    if (!std::filesystem::exists(m_LocalAnimDir, error_))
        return;

    const auto loadIfPresent_ = [&](const std::string& fileName_) {
        if (!Graveweight::LocalAnimFramePresent(m_LocalAnimDir, fileName_))
            return;
        const std::filesystem::path path_ = m_LocalAnimDir / fileName_;
        m_LocalSprites[fileName_] = GetAssets().Load<Emerald::Texture>(
            path_.string(), {.Filter = Emerald::TextureFilter::Nearest});
    };

    for (const std::string& fileName_ : Graveweight::ExpectedKnightAnimFiles())
        loadIfPresent_(fileName_);
}

void GraveweightApp::LoadArt()
{
    LoadLocalAnims();
    const std::filesystem::path root_ = FindPhase0Root();
    std::ifstream manifest_(root_ / "manifest.json");
    if (!manifest_)
        return;

    std::string text_((std::istreambuf_iterator<char>(manifest_)), std::istreambuf_iterator<char>());
    usize cursor_ = 0;
    while (true) {
        const usize pathKey_ = text_.find("\"path\"", cursor_);
        if (pathKey_ == std::string::npos)
            break;
        const usize quote_ = text_.find('"', text_.find(':', pathKey_) + 1);
        const usize end_ = text_.find('"', quote_ + 1);
        if (quote_ == std::string::npos || end_ == std::string::npos)
            break;
        const std::string relative_ = text_.substr(quote_ + 1, end_ - quote_ - 1);
        m_Sprites[relative_] =
            GetAssets().Load<Emerald::Texture>((root_ / relative_).string(),
                                               {.Filter = Emerald::TextureFilter::Nearest});
        cursor_ = end_ + 1;
    }
}

const Emerald::Texture* GraveweightApp::FindSprite(const std::string& path)
{
    const auto found_ = m_Sprites.find(path);
    if (found_ == m_Sprites.end() || !found_->second)
        return nullptr;
    const Emerald::Texture& texture_ = *found_->second;
    const auto info_ = GetAssets().GetInfo(found_->second.GetId());
    if (info_ && info_->Placeholder)
        return nullptr;
    if (texture_.GetWidth() == 0 || texture_.GetHeight() == 0)
        return nullptr;
    return &texture_;
}

const Emerald::Texture* GraveweightApp::FindLocalSprite(const std::string& fileName)
{
    const auto found_ = m_LocalSprites.find(fileName);
    if (found_ == m_LocalSprites.end() || !found_->second)
        return nullptr;
    const Emerald::Texture& texture_ = *found_->second;
    const auto info_ = GetAssets().GetInfo(found_->second.GetId());
    if (info_ && info_->Placeholder)
        return nullptr;
    if (texture_.GetWidth() == 0 || texture_.GetHeight() == 0)
        return nullptr;
    return &texture_;
}

Graveweight::KnightAnimInput GraveweightApp::MakeKnightAnimInput() const
{
    const Entity& player_ = m_Arena.GetPlayer();
    Graveweight::KnightAnimInput input_{};
    input_.Phase = player_.m_Combat.Phase;
    input_.PhaseTime = player_.m_Combat.PhaseTime;
    input_.PhaseDuration = Graveweight::KnightPhaseDuration(player_.m_Combat, player_.Stats());
    input_.ClipTime = (m_PackDropping || m_PackPickingUp) ? m_PackAnimTime : m_KnightClipTime;
    input_.Tier = player_.Stats().Tier;
    input_.Facing = player_.m_Body.Facing;
    input_.HeavyAttack = player_.m_Combat.HeavyAttack;
    input_.Blocking = player_.m_Combat.Blocking;
    input_.Alive = player_.m_Alive;
    input_.PackDropping = m_PackDropping;
    input_.PackPickingUp = m_PackPickingUp;
    input_.HasShield = player_.m_Inventory.GetEquipped(EquipSlot::Offhand) == ItemId::Shield;
    input_.HasBackpack = player_.m_Inventory.HasBackpack();
    input_.HasWeapon = player_.m_Inventory.GetEquipped(EquipSlot::Weapon) != ItemId::None;
    return input_;
}

void GraveweightApp::UpdateKnightAnim(f32 dt)
{
    const Entity& player_ = m_Arena.GetPlayer();
    const bool hasPack_ = player_.m_Inventory.HasBackpack();
    if (m_HadBackpack && !hasPack_) {
        m_PackDropping = true;
        m_PackPickingUp = false;
        m_PackAnimTime = 0.0f;
    } else if (!m_HadBackpack && hasPack_) {
        m_PackPickingUp = true;
        m_PackDropping = false;
        m_PackAnimTime = 0.0f;
    }
    m_HadBackpack = hasPack_;

    if (m_PackDropping || m_PackPickingUp) {
        m_PackAnimTime += dt;
        const Graveweight::KnightClip clip_ =
            m_PackDropping ? Graveweight::KnightClip::DropPack : Graveweight::KnightClip::PickupPack;
        const f32 duration_ = static_cast<f32>(Graveweight::KnightClipFrameCount(clip_)) /
                              Graveweight::KnightClipFps(clip_);
        if (m_PackAnimTime >= duration_) {
            m_PackDropping = false;
            m_PackPickingUp = false;
            m_PackAnimTime = 0.0f;
        }
    }

    if (player_.m_Combat.Phase != m_KnightPhaseSeen || player_.m_Alive != m_KnightWasAlive) {
        m_KnightClipTime = 0.0f;
        m_KnightPhaseSeen = player_.m_Combat.Phase;
        m_KnightWasAlive = player_.m_Alive;
    } else {
        m_KnightClipTime += dt;
    }

    m_KnightPose = Graveweight::EvaluateKnightPose(MakeKnightAnimInput());
}

void GraveweightApp::DrawAttachedSprite(Emerald::Renderer2D& renderer, const Emerald::Texture* texture,
                                       Vec2 feet, Vec2 offset, bool flipX, Vec4 tint, Vec4 fallback)
{
    const Vec2 at_ = feet + offset;
    if (texture != nullptr) {
        renderer.DrawSprite(*texture, at_,
                            {.Origin = {0.5f, 0.5f}, .Tint = tint, .FlipX = flipX, .PixelSnap = true});
        return;
    }
    renderer.FillRect(at_ - Vec2(6.0f, 6.0f), {12.0f, 12.0f}, fallback);
}

void GraveweightApp::DrawKnight(Emerald::Renderer2D& renderer, const Entity& entity, Vec4 tint)
{
    const bool armored_ = entity.m_Inventory.GetEquipped(EquipSlot::Armor) != ItemId::None;
    const Graveweight::KnightFacing idleFacing_ =
        Graveweight::ResolveKnightFacing(entity.m_Body.Facing, Graveweight::KnightClip::Idle);
    Graveweight::KnightPose pose_ = m_KnightPose;
    if (entity.m_Kind != EntityKind::Player) {
        Graveweight::KnightAnimInput input_{};
        input_.Phase = entity.m_Combat.Phase;
        input_.Facing = entity.m_Body.Facing;
        input_.Alive = entity.m_Alive;
        input_.Tier = entity.Stats().Tier;
        pose_ = Graveweight::EvaluateKnightPose(input_);
    }

    const std::string localName_ = Graveweight::KnightFrameFileName(pose_);
    const Emerald::Texture* local_ = localName_.empty() ? nullptr : FindLocalSprite(localName_);
    const bool useLocal_ = pose_.Clip != Graveweight::KnightClip::Idle && local_ != nullptr;
    const std::string bodyPath_ =
        Graveweight::ResolveKnightBodySprite(pose_, useLocal_, armored_, idleFacing_);
    const bool flipX_ = useLocal_ ? pose_.Facing.FlipX : idleFacing_.FlipX;
    const Vec2 feet_ = entity.m_Body.Position;

    const auto drawBody_ = [&]() {
        if (useLocal_) {
            renderer.DrawSprite(*local_, feet_,
                                {.Origin = pose_.Origin,
                                 .Tint = tint,
                                 .FlipX = flipX_,
                                 .PixelSnap = pose_.PixelSnap});
            return;
        }
        DrawSpriteOrFallback(renderer, bodyPath_, feet_, Graveweight::kKnightFeetOrigin,
                             {0.35f, 0.62f, 0.95f, 1.0f}, flipX_, 0.0f, tint);
    };

    const Emerald::Texture* backpack_ =
        FindSprite(PackSprite(entity.m_Inventory.GetBackpackSpec().Kind));
    const char* weaponPath_ = ItemSprite(entity.m_Inventory.GetEquipped(EquipSlot::Weapon));
    const Emerald::Texture* weapon_ = weaponPath_[0] != '\0' ? FindSprite(weaponPath_) : nullptr;
    const Emerald::Texture* shieldLocal_ = FindLocalSprite("item_shield_kite.png");
    if (shieldLocal_ == nullptr)
        shieldLocal_ = FindLocalSprite("knight_heavy_shield.png");
    const Emerald::Texture* shield_ =
        shieldLocal_ != nullptr ? shieldLocal_ : FindSprite("items/item_shield_kite.png");

    if (pose_.DrawBackpack && !pose_.Layers.BackpackInFront)
        DrawAttachedSprite(renderer, backpack_, feet_, pose_.BackpackOffset, flipX_, tint,
                           {0.55f, 0.38f, 0.18f, 1.0f});
    if (pose_.DrawWeapon && !pose_.Layers.WeaponInFront)
        DrawAttachedSprite(renderer, weapon_, feet_, pose_.WeaponOffset, flipX_, tint,
                           {0.70f, 0.72f, 0.78f, 1.0f});
    if (pose_.DrawShield && !pose_.Layers.ShieldInFront)
        DrawAttachedSprite(renderer, shield_, feet_, pose_.ShieldOffset, flipX_, tint,
                           {0.62f, 0.66f, 0.78f, 1.0f});

    drawBody_();

    if (pose_.DrawShield && pose_.Layers.ShieldInFront)
        DrawAttachedSprite(renderer, shield_, feet_, pose_.ShieldOffset, flipX_, tint,
                           {0.62f, 0.66f, 0.78f, 1.0f});
    if (pose_.DrawWeapon && pose_.Layers.WeaponInFront)
        DrawAttachedSprite(renderer, weapon_, feet_, pose_.WeaponOffset, flipX_, tint,
                           {0.70f, 0.72f, 0.78f, 1.0f});
    if (pose_.DrawBackpack && pose_.Layers.BackpackInFront)
        DrawAttachedSprite(renderer, backpack_, feet_, pose_.BackpackOffset, flipX_, tint,
                           {0.55f, 0.38f, 0.18f, 1.0f});
}

void GraveweightApp::DrawSpriteOrFallback(Emerald::Renderer2D& renderer, const std::string& path,
                                         Vec2 position, Vec2 origin, Vec4 fallback, bool flipX,
                                         f32 rotation, Vec4 tint, Vec2 scale)
{
    if (const Emerald::Texture* texture_ = FindSprite(path)) {
        renderer.DrawSprite(*texture_, position,
                            {.Scale = scale,
                             .Rotation = rotation,
                             .Origin = origin,
                             .Tint = tint,
                             .FlipX = flipX,
                             .PixelSnap = true});
        return;
    }
    const f32 size_ = 16.0f;
    renderer.FillRect(position - Vec2(size_ * origin.x, size_ * origin.y), {size_, size_}, fallback);
}

void GraveweightApp::SpawnFx(Graveweight::SimEventKind kind, Vec2 position, f32 amount)
{
    FxBurst burst_{};
    burst_.Position = position;
    burst_.Life = 0.28f;
    switch (kind) {
    case Graveweight::SimEventKind::Hit:
    case Graveweight::SimEventKind::Hurt:
        burst_.Sprite = "fx/fx_hit_spark.png";
        m_Fx.push_back(burst_);
        burst_.Sprite = amount >= 12.0f ? "fx/fx_blood_burst_heavy.png" : "fx/fx_blood_burst_small.png";
        m_Fx.push_back(burst_);
        burst_.Sprite = "fx/fx_hit_spark.png";
        burst_.Life = 0.16f;
        burst_.Position = position + Vec2(6.0f, -10.0f);
        m_Fx.push_back(burst_);
        burst_.Position = position;
        break;
    case Graveweight::SimEventKind::Death:
        burst_.Sprite = "fx/fx_blood_burst_heavy.png";
        m_Fx.push_back(burst_);
        burst_.Sprite = "fx/fx_shockwave_ring.png";
        burst_.Life = 0.36f;
        m_Fx.push_back(burst_);
        break;
    case Graveweight::SimEventKind::Stagger:
        burst_.Sprite = "fx/fx_hit_spark.png";
        m_Fx.push_back(burst_);
        if (amount >= 2.0f) {
            burst_.Sprite = "fx/fx_shockwave_ring.png";
            burst_.Life = 0.32f;
            m_Fx.push_back(burst_);
        }
        break;
    case Graveweight::SimEventKind::Brace:
        burst_.Sprite = "fx/fx_shockwave_ring.png";
        burst_.Life = 0.32f;
        m_Fx.push_back(burst_);
        burst_.Sprite = "fx/fx_hit_spark.png";
        burst_.Life = 0.18f;
        m_Fx.push_back(burst_);
        break;
    case Graveweight::SimEventKind::Dodge:
        burst_.Sprite = "fx/fx_dust_puff.png";
        m_Fx.push_back(burst_);
        burst_.Sprite = "fx/fx_slash_light.png";
        burst_.Life = 0.18f;
        burst_.Rotation = std::atan2(m_Arena.GetPlayer().m_Body.Facing.y,
                                     m_Arena.GetPlayer().m_Body.Facing.x);
        m_Fx.push_back(burst_);
        break;
    default:
        break;
    }
}

void GraveweightApp::UpdateFx(f32 dt)
{
    for (FxBurst& burst_ : m_Fx)
        burst_.Life -= dt;
    m_Fx.erase(std::remove_if(m_Fx.begin(), m_Fx.end(),
                              [](const FxBurst& burst) { return burst.Life <= 0.0f; }),
               m_Fx.end());
}

void GraveweightApp::DrawDungeon(Emerald::Renderer2D& renderer)
{
    const Graveweight::DungeonFloor& floor_ = m_Arena.GetDungeon();
    const Vec2 size_ = floor_.WorldSize();
    renderer.FillRect({0.0f, 0.0f}, size_, {0.05f, 0.045f, 0.04f, 1.0f});

    const Emerald::Rect2D visible_ = m_Camera.GetVisibleBounds();
    const f32 tile_ = floor_.GetTileSize();
    const i32 minX_ = std::max(0, static_cast<i32>(std::floor(visible_.Min.x / tile_)) - 1);
    const i32 minY_ = std::max(0, static_cast<i32>(std::floor(visible_.Min.y / tile_)) - 1);
    const i32 maxX_ = std::min(floor_.GetWidth() - 1, static_cast<i32>(std::floor(visible_.Max.x / tile_)) + 1);
    const i32 maxY_ =
        std::min(floor_.GetHeight() - 1, static_cast<i32>(std::floor(visible_.Max.y / tile_)) + 1);

    const char* floors_[] = {"tiles/floor_stone_clean.png", "tiles/floor_stone_cracked.png",
                             "tiles/floor_stone_moss.png", "tiles/floor_stone_blood.png"};
    for (i32 y_ = minY_; y_ <= maxY_; ++y_) {
        for (i32 x_ = minX_; x_ <= maxX_; ++x_) {
            const Graveweight::TileKind kind_ = floor_.TileAt(x_, y_);
            const Vec2 at_{static_cast<f32>(x_) * tile_, static_cast<f32>(y_) * tile_};
            if (kind_ == Graveweight::TileKind::Void)
                continue;
            if (kind_ == Graveweight::TileKind::Wall) {
                const char* wall_ =
                    ((x_ + y_) % 5) == 0 ? "tiles/wall_stone_moss.png" : "tiles/wall_stone_clean.png";
                if (FindSprite(wall_))
                    renderer.DrawSprite(*FindSprite(wall_), at_, {.Origin = {0.0f, 0.0f}, .PixelSnap = true});
                else
                    renderer.FillRect(at_, {tile_, tile_}, {0.22f, 0.20f, 0.18f, 1.0f});
                continue;
            }

            const u32 hash_ = static_cast<u32>(x_ * 17 + y_ * 31);
            const char* floorTile_ = floors_[0];
            if ((hash_ % 11) == 0)
                floorTile_ = floors_[1];
            else if ((hash_ % 13) == 0)
                floorTile_ = floors_[2];
            else if (kind_ == Graveweight::TileKind::Corridor)
                floorTile_ = floors_[1];
            if (FindSprite(floorTile_))
                renderer.DrawSprite(*FindSprite(floorTile_), at_,
                                    {.Origin = {0.0f, 0.0f}, .PixelSnap = true});
            else
                renderer.FillRect(at_, {tile_, tile_}, {0.28f, 0.26f, 0.24f, 1.0f});

            const i32 roomId_ = floor_.FindRoomAt(floor_.TileCenter(x_, y_));
            Vec4 tint_{0.0f, 0.0f, 0.0f, 0.0f};
            if (roomId_ >= 0) {
                const Graveweight::RoomType type_ =
                    floor_.GetRooms()[static_cast<usize>(roomId_)].Type;
                if (type_ == Graveweight::RoomType::Start)
                    tint_ = {0.20f, 0.55f, 0.28f, 0.16f};
                else if (type_ == Graveweight::RoomType::Loot)
                    tint_ = {0.72f, 0.58f, 0.16f, 0.16f};
                else if (type_ == Graveweight::RoomType::Boss)
                    tint_ = {0.62f, 0.12f, 0.14f, 0.18f};
            }
            if (kind_ == Graveweight::TileKind::Doorway)
                tint_ = {0.85f, 0.72f, 0.38f, 0.28f};
            if (m_Arena.IsBossEntranceTile(x_, y_) && !m_Arena.IsBossSealed())
                tint_ = {0.72f, 0.18f, 0.16f, 0.55f};
            if (tint_.w > 0.0f)
                renderer.FillRect(at_, {tile_, tile_}, tint_);
        }
    }

    const Vec2 marker_ = m_Arena.GetDungeon().GetStartSpawn();
    renderer.DrawCircle(marker_, 14.0f, {0.45f, 0.70f, 0.50f, 0.45f}, 16);
    DrawDebugText(renderer, marker_ + Vec2(-12.0f, -28.0f), "SAFE", {0.70f, 0.95f, 0.75f, 1.0f}, 1);

    if (m_Arena.IsBossSealed()) {
        for (const Emerald::Aabb& gate_ : m_Arena.GetBossGates()) {
            renderer.FillRect(gate_.Min, gate_.Max - gate_.Min, {0.35f, 0.38f, 0.46f, 0.92f});
            renderer.DrawLine(gate_.Min, {gate_.Max.x, gate_.Min.y}, {0.75f, 0.78f, 0.86f, 1.0f});
            renderer.DrawLine({gate_.Min.x, gate_.Max.y}, gate_.Max, {0.75f, 0.78f, 0.86f, 1.0f});
        }
    }
    for (const Graveweight::ShedPlate& plate_ : m_Arena.GetShedPlates())
        renderer.FillRect(plate_.Position - Vec2(7.0f, 5.0f), {14.0f, 10.0f},
                          {0.55f, 0.58f, 0.64f, 1.0f});
    if (m_Arena.HasStaircase()) {
        const Vec2 stairs_ = m_Arena.GetStaircasePosition();
        const bool open_ = m_Arena.IsStaircaseUnlocked();
        renderer.DrawCircle(stairs_, 11.0f,
                            open_ ? Vec4{0.92f, 0.78f, 0.28f, 0.95f} : Vec4{0.28f, 0.26f, 0.24f, 0.9f},
                            4);
        DrawDebugText(renderer, stairs_ + Vec2(-18.0f, -26.0f), open_ ? "STAIRS" : "SEALED",
                      open_ ? Vec4{0.98f, 0.88f, 0.45f, 1.0f} : Vec4{0.65f, 0.62f, 0.55f, 1.0f}, 1);
    }
    DrawSanctuaryServices(renderer);
}

void GraveweightApp::DrawWorld(Emerald::Renderer2D& renderer)
{
    if (m_Arena.IsDungeonMode()) {
        DrawDungeon(renderer);
    } else {
    renderer.FillRect({0.0f, 0.0f}, {Graveweight::kArenaWidth, Graveweight::kArenaHeight},
                      {0.07f, 0.06f, 0.06f, 1.0f});

    const char* floors_[] = {"tiles/floor_stone_clean.png", "tiles/floor_stone_cracked.png",
                             "tiles/floor_stone_moss.png", "tiles/floor_stone_blood.png"};
    for (i32 y_ = 0; y_ < 15; ++y_) {
        for (i32 x_ = 0; x_ < 25; ++x_) {
            const u32 hash_ = static_cast<u32>(x_ * 17 + y_ * 31);
            const char* tile_ = floors_[0];
            if ((hash_ % 11) == 0)
                tile_ = floors_[1];
            else if ((hash_ % 13) == 0)
                tile_ = floors_[2];
            else if ((hash_ % 17) == 0)
                tile_ = floors_[3];
            const Vec2 at_{static_cast<f32>(x_) * 32.0f, static_cast<f32>(y_) * 32.0f};
            if (FindSprite(tile_))
                renderer.DrawSprite(*FindSprite(tile_), at_, {.Origin = {0.0f, 0.0f}, .PixelSnap = true});
            else
                renderer.FillRect(at_, {32.0f, 32.0f}, {0.28f, 0.26f, 0.24f, 1.0f});
        }
    }

    auto drawTile_ = [&](const char* path, Vec2 at) {
        if (const Emerald::Texture* texture_ = FindSprite(path))
            renderer.DrawSprite(*texture_, at, {.Origin = {0.0f, 0.0f}, .PixelSnap = true});
        else
            renderer.FillRect(at, {32.0f, 32.0f}, {0.32f, 0.28f, 0.24f, 1.0f});
    };
    drawTile_("tiles/wall_corner_tl.png", {0.0f, 0.0f});
    drawTile_("tiles/wall_corner_tr.png", {Graveweight::kArenaWidth - 32.0f, 0.0f});
    for (i32 x_ = 1; x_ < 24; ++x_) {
        const char* wall_ = (x_ % 4) == 0 ? "tiles/wall_stone_moss.png" : "tiles/wall_stone_clean.png";
        drawTile_(wall_, {static_cast<f32>(x_) * 32.0f, 0.0f});
    }
    for (i32 y_ = 1; y_ < 14; ++y_) {
        drawTile_("tiles/wall_side_left.png", {0.0f, static_cast<f32>(y_) * 32.0f});
        drawTile_("tiles/wall_side_right.png",
                  {Graveweight::kArenaWidth - 32.0f, static_cast<f32>(y_) * 32.0f});
    }
    drawTile_("tiles/wall_corner_bl.png", {0.0f, Graveweight::kArenaHeight - 32.0f});
    drawTile_("tiles/wall_corner_br.png",
              {Graveweight::kArenaWidth - 32.0f, Graveweight::kArenaHeight - 32.0f});
    for (i32 x_ = 1; x_ < 24; ++x_)
        drawTile_("tiles/wall_bottom.png",
                  {static_cast<f32>(x_) * 32.0f, Graveweight::kArenaHeight - 32.0f});

    const Vec2 decals_[] = {{210.0f, 300.0f}, {360.0f, 250.0f}, {500.0f, 280.0f}, {640.0f, 340.0f}};
    const char* decalSprites_[] = {"props/decal_blood_small.png", "props/decal_blood_medium.png",
                                   "props/decal_blood_large.png", "props/decal_blood_small.png"};
    for (int i_ = 0; i_ < 4; ++i_)
        DrawSpriteOrFallback(renderer, decalSprites_[i_], decals_[i_], {0.5f, 0.5f},
                             {0.45f, 0.12f, 0.12f, 1.0f});
    }

    struct SortedDraw {
        f32 Y = 0.0f;
        int Kind = 0; // 0 prop, 1 item, 2 pack, 3 enemy, 4 player, 5 dungeon chest
        usize Index = 0;
        Vec2 Position{};
    };
    std::vector<SortedDraw> draws_;
    if (!m_Arena.IsDungeonMode()) {
        draws_.push_back({168.0f, 0, 0, {168.0f, 168.0f}});
        draws_.push_back({168.0f, 0, 1, {632.0f, 168.0f}});
        draws_.push_back({78.0f, 0, 2, {280.0f, 78.0f}});
        draws_.push_back({78.0f, 0, 3, {520.0f, 78.0f}});
        draws_.push_back({m_Arena.GetChestPosition().y + 12.0f, 0, 4, m_Arena.GetChestPosition()});
    } else {
        const auto& chests_ = m_Arena.GetChests();
        for (usize i_ = 0; i_ < chests_.size(); ++i_)
            draws_.push_back({chests_[i_].Position.y + 12.0f, 5, i_, chests_[i_].Position});
    }

    const auto& items_ = m_Arena.GetGroundItems();
    for (usize i_ = 0; i_ < items_.size(); ++i_) {
        if (items_[i_].Alive)
            draws_.push_back({items_[i_].Position.y, 1, i_, items_[i_].Position});
    }
    const auto& packs_ = m_Arena.GetGroundPacks();
    for (usize i_ = 0; i_ < packs_.size(); ++i_) {
        if (packs_[i_].Alive)
            draws_.push_back({packs_[i_].Position.y, 2, i_, packs_[i_].Position});
    }
    const auto& enemies_ = m_Arena.GetEnemies();
    for (usize i_ = 0; i_ < enemies_.size(); ++i_)
        draws_.push_back({enemies_[i_].m_Body.Position.y, 3, i_, enemies_[i_].m_Body.Position});
    draws_.push_back({m_Arena.GetPlayer().m_Body.Position.y, 4, 0, m_Arena.GetPlayer().m_Body.Position});

    std::sort(draws_.begin(), draws_.end(),
              [](const SortedDraw& a, const SortedDraw& b) { return a.Y < b.Y; });

    for (const SortedDraw& draw_ : draws_) {
        if (draw_.Kind == 0) {
            if (draw_.Index <= 1)
                DrawSpriteOrFallback(renderer, "props/prop_pillar_stone.png", draw_.Position,
                                     {0.5f, 63.0f / 64.0f}, {0.45f, 0.42f, 0.38f, 1.0f});
            else if (draw_.Index <= 3)
                DrawSpriteOrFallback(renderer, "props/prop_brazier.png", draw_.Position, {0.5f, 31.0f / 32.0f},
                                     {0.85f, 0.45f, 0.15f, 1.0f});
            else
                DrawSpriteOrFallback(renderer, "props/prop_chest.png", draw_.Position, {0.5f, 31.0f / 32.0f},
                                     m_Arena.IsChestClosed() ? Vec4{0.82f, 0.64f, 0.18f, 1.0f}
                                                             : Vec4{0.40f, 0.32f, 0.16f, 1.0f});
        } else if (draw_.Kind == 5) {
            const Graveweight::ChestSpawn& chest_ = m_Arena.GetChests()[draw_.Index];
            DrawSpriteOrFallback(renderer, "props/prop_chest.png", draw_.Position, {0.5f, 31.0f / 32.0f},
                                 chest_.Closed ? Vec4{0.82f, 0.64f, 0.18f, 1.0f}
                                               : Vec4{0.40f, 0.32f, 0.16f, 1.0f});
        } else if (draw_.Kind == 1) {
            const Graveweight::GroundItem& item_ = items_[draw_.Index];
            const char* sprite_ = ItemSprite(item_.Id);
            const Vec4 itemFallback_ = item_.Id == ItemId::HeavyArmor
                                           ? Vec4{0.42f, 0.40f, 0.38f, 1.0f}
                                           : (Graveweight::IsTreasure(item_.Id)
                                                  ? Vec4{0.95f, 0.80f, 0.22f, 1.0f}
                                                  : Vec4{0.70f, 0.72f, 0.78f, 1.0f});
            DrawSpriteOrFallback(renderer, sprite_, item_.Position, {0.5f, 0.5f}, itemFallback_);
        } else if (draw_.Kind == 2) {
            const Graveweight::GroundPack& pack_ = packs_[draw_.Index];
            const bool enchanted_ = pack_.Pack.Spec.m_Enchanted ||
                                    pack_.Pack.Spec.Kind == Graveweight::BackpackKind::Enchanted;
            if (enchanted_)
                renderer.DrawCircle(pack_.Position, 16.0f, {0.45f, 0.75f, 1.0f, 0.35f}, 16);
            DrawSpriteOrFallback(renderer, PackSprite(pack_.Pack.Spec.Kind), pack_.Position,
                                 {0.5f, 31.0f / 32.0f}, {0.55f, 0.38f, 0.18f, 1.0f}, false, 0.0f,
                                 enchanted_ ? Vec4{0.70f, 0.85f, 1.0f, 1.0f}
                                            : Vec4{1.0f, 1.0f, 1.0f, 1.0f});
        } else {
            const Entity& entity_ =
                draw_.Kind == 4 ? m_Arena.GetPlayer() : enemies_[draw_.Index];
            const FacingSprite face_ = PickFacing(entity_.m_Body.Facing);
            std::string sprite_;
            Vec4 fallback_{0.35f, 0.62f, 0.95f, 1.0f};
            if (entity_.m_Kind == EntityKind::Player) {
                const bool armored_ =
                    entity_.m_Inventory.GetEquipped(EquipSlot::Armor) != ItemId::None;
                sprite_ = std::string("characters/") + (armored_ ? "knight_heavy_idle_" : "knight_bare_idle_") +
                          face_.Suffix + ".png";
            } else if (entity_.m_Kind == EntityKind::Skeleton) {
                sprite_ = std::string("enemies/skeleton_idle_") + face_.Suffix + ".png";
                fallback_ = {0.82f, 0.82f, 0.78f, 1.0f};
            } else if (entity_.m_Kind == EntityKind::Warden) {
                const bool plated_ = entity_.m_Inventory.GetArmorTier() != Graveweight::ArmorTier::Light;
                sprite_ = std::string("characters/") +
                          (plated_ ? "knight_heavy_idle_" : "knight_bare_idle_") + face_.Suffix + ".png";
                fallback_ = {0.62f, 0.66f, 0.72f, 1.0f};
            } else if (entity_.m_Kind == EntityKind::Goblin) {
                const bool loot_ = entity_.m_Inventory.HasBackpack() ||
                                   !entity_.m_Inventory.GetOtherCarried().empty();
                sprite_ = std::string("enemies/") + (loot_ ? "goblin_loot_idle_" : "goblin_idle_") +
                          face_.Suffix + ".png";
                fallback_ = {0.38f, 0.72f, 0.32f, 1.0f};
            } else {
                sprite_ = std::string("enemies/rat_standard_idle_") + face_.Suffix + ".png";
                fallback_ = {0.62f, 0.48f, 0.32f, 1.0f};
            }
            Vec4 tint_{1.0f, 1.0f, 1.0f, entity_.m_Alive ? 1.0f : 0.45f};
            if (entity_.m_Dormant && entity_.m_Alive)
                tint_ = {0.62f, 0.62f, 0.70f, 0.82f};
            if (entity_.m_Combat.Phase == ActionPhase::Stagger)
                tint_ = {1.0f, 0.92f, 0.35f, tint_.w};
            else if (entity_.m_Combat.HitFlash > 0.0f)
                tint_ = {1.0f, 0.85f, 0.85f, tint_.w};
            const Graveweight::ArmorTier tier_ = entity_.m_Inventory.GetArmorTier();
            if (tier_ == Graveweight::ArmorTier::Light)
                tint_ = {0.82f, 0.92f, 1.0f, tint_.w};
            else if (tier_ == Graveweight::ArmorTier::Medium)
                tint_ = {0.90f, 0.88f, 0.78f, tint_.w};
            else if (tier_ == Graveweight::ArmorTier::Heavy)
                tint_ = {0.78f, 0.80f, 0.86f, tint_.w};
            if (entity_.m_Kind == EntityKind::Player)
                DrawKnight(renderer, entity_, tint_);
            else
                DrawSpriteOrFallback(renderer, sprite_, entity_.m_Body.Position, {0.5f, 47.0f / 48.0f},
                                     fallback_, face_.FlipX, 0.0f, tint_);
            if (entity_.m_Alive && entity_.m_Combat.Phase == ActionPhase::Active) {
                const bool heavy_ = entity_.m_Combat.CurrentAttack.Heavy;
                const bool thrust_ =
                    entity_.m_Combat.CurrentAttack.Shape == Graveweight::AttackShape::ThrustCapsule;
                const f32 aim_ = std::atan2(entity_.m_Body.Facing.y, entity_.m_Body.Facing.x);
                const Vec2 fxAt_ = thrust_ ? entity_.m_Body.Position + entity_.m_Body.Facing * 14.0f
                                           : entity_.m_Body.Position;
                const Vec2 fxScale_ = thrust_ ? Vec2{0.72f, 0.28f} : Vec2{1.0f, 1.0f};
                DrawSpriteOrFallback(renderer, heavy_ ? "fx/fx_slash_heavy.png" : "fx/fx_slash_light.png",
                                     fxAt_, {0.5f, 0.5f}, {1.0f, 0.95f, 0.55f, 1.0f}, false, aim_,
                                     {1.0f, 1.0f, 1.0f, 1.0f}, fxScale_);
            }
            if (entity_.m_Alive && draw_.Kind == 3) {
                renderer.DrawMeter(entity_.m_Body.Position + Vec2(-12.0f, -36.0f), {24.0f, 4.0f},
                                   entity_.m_Health / entity_.m_MaxHealth, {0.85f, 0.25f, 0.22f, 1.0f});
            }
            if (m_ShowAiInspector && draw_.Kind == 3 &&
                static_cast<int>(draw_.Index) == m_AiInspectorIndex) {
                renderer.DrawCircle(entity_.m_Body.Position, entity_.m_Body.Radius + 6.0f,
                                    {0.95f, 0.82f, 0.28f, 0.95f}, 20);
            }
        }
    }

    const Graveweight::WardenTelegraph telegraph_ = m_Arena.GetWardenTelegraph();
    if (telegraph_.Visible) {
        const Vec4 color_ = telegraph_.Phase == ActionPhase::Active ? Vec4{1.0f, 0.32f, 0.18f, 0.55f}
                                                                    : Vec4{1.0f, 0.72f, 0.22f, 0.35f};
        if (telegraph_.Shape == Graveweight::AttackShape::ImpactCircle) {
            const Vec2 center_ = telegraph_.Origin + telegraph_.Facing * telegraph_.ImpactOffset;
            renderer.DrawCircle(center_, telegraph_.ImpactRadius, color_, 24);
        } else if (telegraph_.Shape == Graveweight::AttackShape::ArcSector) {
            const f32 aim_ = std::atan2(telegraph_.Facing.y, telegraph_.Facing.x);
            const f32 half_ = telegraph_.ArcDeg * 0.5f * 0.01745329252f;
            constexpr i32 kSteps = 10;
            Vec2 prev_ = telegraph_.Origin +
                         Vec2{std::cos(aim_ - half_), std::sin(aim_ - half_)} * telegraph_.Reach;
            renderer.DrawLine(telegraph_.Origin, prev_, color_);
            for (i32 i_ = 1; i_ <= kSteps; ++i_) {
                const f32 angle_ = aim_ - half_ + (half_ * 2.0f) * (static_cast<f32>(i_) / kSteps);
                const Vec2 next_ =
                    telegraph_.Origin + Vec2{std::cos(angle_), std::sin(angle_)} * telegraph_.Reach;
                renderer.DrawLine(prev_, next_, color_);
                prev_ = next_;
            }
            renderer.DrawLine(telegraph_.Origin, prev_, color_);
        } else {
            const Vec2 tip_ = telegraph_.Origin + telegraph_.Facing * telegraph_.Reach;
            renderer.DrawLine(telegraph_.Origin, tip_, color_);
            renderer.DrawCircle(tip_, telegraph_.CapsuleWidth * 0.5f, color_, 12);
        }
    }

    for (const FxBurst& burst_ : m_Fx) {
        const f32 fade_ = std::clamp(burst_.Life / 0.28f, 0.0f, 1.0f);
        DrawSpriteOrFallback(renderer, burst_.Sprite, burst_.Position, {0.5f, 0.5f},
                             {1.0f, 0.8f, 0.4f, fade_}, false, burst_.Rotation,
                             {1.0f, 1.0f, 1.0f, fade_});
    }

    for (const Graveweight::FloatingText& text_ : m_Arena.GetFloatingTexts())
        DrawDebugText(renderer, text_.Position, text_.Text, text_.Color, 1);
}

void GraveweightApp::CycleAiInspector(int delta)
{
    const auto& enemies_ = m_Arena.GetEnemies();
    if (enemies_.empty()) {
        m_AiInspectorIndex = 0;
        return;
    }
    const int count_ = static_cast<int>(enemies_.size());
    m_AiInspectorIndex = (m_AiInspectorIndex + delta) % count_;
    if (m_AiInspectorIndex < 0)
        m_AiInspectorIndex += count_;
}

void GraveweightApp::DrawAiInspector(Emerald::Renderer2D& renderer)
{
    if (!m_ShowAiInspector)
        return;

    const Emerald::Vec2i window_ = GetWindowSize();
    const f32 hudBottom_ = 8.0f + (m_Arena.IsDungeonMode() ? 176.0f : 200.0f);
    const f32 margin_ = 8.0f;
    const f32 padX_ = 12.0f;
    const f32 padY_ = 8.0f;
    const f32 lineStep_ = 16.0f;
    const f32 textH_ = Emerald::DebugTextLineHeight(1);
    const f32 meterW_ = 200.0f;
    const f32 meterH_ = 8.0f;
    f32 panelY_ = hudBottom_ + margin_;

    const auto& enemies_ = m_Arena.GetEnemies();
    if (enemies_.empty()) {
        const char* empty_ = "AI INSPECTOR  NO ENEMIES";
        const Vec2 textSize_ = Emerald::MeasureDebugText(empty_, 1);
        const Vec2 panelSize_{textSize_.x + padX_ * 2.0f, textSize_.y + padY_ * 2.0f};
        if (panelY_ + panelSize_.y > static_cast<f32>(window_.y) - margin_)
            panelY_ = std::max(margin_, static_cast<f32>(window_.y) - margin_ - panelSize_.y);
        renderer.FillPanel({16.0f, panelY_}, panelSize_, {0.04f, 0.05f, 0.07f, 0.90f},
                           {0.45f, 0.70f, 0.80f, 1.0f});
        DrawDebugText(renderer, {16.0f + padX_, panelY_ + padY_}, empty_, {0.75f, 0.85f, 0.90f, 1.0f},
                      1);
        return;
    }
    if (m_AiInspectorIndex < 0 || m_AiInspectorIndex >= static_cast<int>(enemies_.size()))
        m_AiInspectorIndex = 0;

    const Graveweight::AiInspectorSnapshot snap_ =
        m_Arena.CaptureAiInspector(static_cast<usize>(m_AiInspectorIndex));

    struct InspectorLine {
        char Text[192]{};
        f32 X = 0.0f;
        f32 Y = 0.0f;
        f32 R = 1.0f;
        f32 G = 1.0f;
        f32 B = 1.0f;
        f32 A = 1.0f;
    };
    std::vector<InspectorLine> leftLines_;
    std::vector<InspectorLine> rightLines_;
    auto pushLine_ = [](std::vector<InspectorLine>& lines, f32 x, f32 y, Vec4 color,
                        const char* text) {
        InspectorLine entry_{};
        entry_.X = x;
        entry_.Y = y;
        entry_.R = color.x;
        entry_.G = color.y;
        entry_.B = color.z;
        entry_.A = color.w;
        std::snprintf(entry_.Text, sizeof(entry_.Text), "%s", text);
        lines.push_back(entry_);
    };

    char line_[192];
    f32 leftY_ = padY_;
    std::snprintf(line_, sizeof(line_), "AI INSPECTOR  [%d/%d]  ID %u  %s", m_AiInspectorIndex + 1,
                  static_cast<int>(enemies_.size()), snap_.EntityId,
                  Graveweight::AiBehaviorName(snap_.Behavior));
    pushLine_(leftLines_, padX_, leftY_, {0.70f, 0.90f, 0.95f, 1.0f}, line_);
    leftY_ += lineStep_;

    std::snprintf(line_, sizeof(line_), "HP %.0f/%.0f  STA %.0f/%.0f  ENC %.1f/%.1f", snap_.Health,
                  snap_.MaxHealth, snap_.Stamina, snap_.MaxStamina, snap_.Encumbrance,
                  snap_.CarryCapacity);
    pushLine_(leftLines_, padX_, leftY_, {0.85f, 0.85f, 0.80f, 1.0f}, line_);
    leftY_ += lineStep_;

    std::snprintf(line_, sizeof(line_), "TARGET %s %u  SEES %s  AGE %.2fs  COMMIT %.2fs",
                  snap_.HasTarget ? "YES" : "NO", snap_.TargetId, snap_.SeesTarget ? "YES" : "NO",
                  snap_.LastObservationAge, snap_.CommitmentRemaining);
    pushLine_(leftLines_, padX_, leftY_, {0.85f, 0.85f, 0.80f, 1.0f}, line_);
    leftY_ += lineStep_;

    std::snprintf(line_, sizeof(line_), "WEAPON %s  PHASE %d  DECISIONS %u  TICK %u",
                  Graveweight::GetItem(snap_.EquippedWeapon).Name, snap_.DecisionPhase,
                  snap_.DecisionCount, snap_.LastDecisionTick);
    pushLine_(leftLines_, padX_, leftY_, {0.80f, 0.80f, 0.76f, 1.0f}, line_);
    leftY_ += lineStep_ + 4.0f;

    for (i32 i_ = 0; i_ < Graveweight::kAiBehaviorCount; ++i_) {
        const Graveweight::AiCandidateEval& eval_ = snap_.Candidates[i_];
        if (eval_.Eligible)
            std::snprintf(line_, sizeof(line_), "%-13s  %.2f  x%.2f  %.2f",
                          Graveweight::AiBehaviorName(eval_.Behavior), eval_.BaseScore,
                          eval_.Modifier, eval_.Score);
        else
            std::snprintf(line_, sizeof(line_), "%-13s  --  %s",
                          Graveweight::AiBehaviorName(eval_.Behavior),
                          Graveweight::AiRejectReasonName(eval_.Reject));
        const Vec4 color_ = eval_.Behavior == snap_.Behavior ? Vec4{0.95f, 0.86f, 0.40f, 1.0f}
                                                            : Vec4{0.72f, 0.74f, 0.70f, 1.0f};
        pushLine_(leftLines_, padX_, leftY_, color_, line_);
        leftY_ += lineStep_;
    }
    std::snprintf(line_, sizeof(line_), "AWARE %s  METER %.2f  CONTACT %s",
                  Graveweight::AwarenessStateName(snap_.Awareness), snap_.AwarenessMeter,
                  snap_.VisualContact ? "YES" : "NO");
    pushLine_(leftLines_, padX_, leftY_, {0.90f, 0.82f, 0.45f, 1.0f}, line_);
    leftY_ += lineStep_;
    const f32 meterY_ = leftY_;
    leftY_ += lineStep_;
    std::snprintf(line_, sizeof(line_), "STIMULUS %s  LAST (%.0f, %.0f)",
                  Graveweight::StimulusKindName(snap_.LastStimulus), snap_.LastKnownTarget.x,
                  snap_.LastKnownTarget.y);
    pushLine_(leftLines_, padX_, leftY_, {0.82f, 0.82f, 0.76f, 1.0f}, line_);
    leftY_ += lineStep_;
    std::snprintf(line_, sizeof(line_), "OBS AGE %.2fs  MEMORY %.2fs  SEARCH %.2fs",
                  snap_.LastObservationAge, snap_.MemoryRemaining, snap_.SearchRemaining);
    pushLine_(leftLines_, padX_, leftY_, {0.82f, 0.82f, 0.76f, 1.0f}, line_);
    leftY_ += textH_;

    f32 rightY_ = padY_;
    pushLine_(rightLines_, 0.0f, rightY_, {0.70f, 0.90f, 0.95f, 1.0f}, "AI INSPECTOR — COMBAT");
    rightY_ += lineStep_;
    std::snprintf(line_, sizeof(line_), "ARMOR %s  DIST %.1f  PREF %.1f-%.1f",
                  snap_.ArmorStage != nullptr ? snap_.ArmorStage : "None", snap_.TargetDistance,
                  snap_.PreferredMin, snap_.PreferredMax);
    pushLine_(rightLines_, 0.0f, rightY_, {0.85f, 0.85f, 0.80f, 1.0f}, line_);
    rightY_ += lineStep_;
    std::snprintf(line_, sizeof(line_), "OBSERVED %s  REACT %.2fs  STA %.0f%%",
                  Graveweight::ObservedTargetStateName(snap_.ObservedTarget),
                  snap_.ReactionDelayRemaining, snap_.StaminaPercent * 100.0f);
    pushLine_(rightLines_, 0.0f, rightY_, {0.85f, 0.85f, 0.80f, 1.0f}, line_);
    rightY_ += lineStep_;
    pushLine_(rightLines_, 0.0f, rightY_, {0.78f, 0.82f, 0.70f, 1.0f}, "Attack candidates");
    rightY_ += lineStep_;
    for (i32 i_ = 0; i_ < snap_.AttackCount; ++i_) {
        const Graveweight::AttackCandidateEval& attack_ = snap_.AttackCandidates[i_];
        if (attack_.Eligible)
            std::snprintf(line_, sizeof(line_), "%-16s  %.2f", attack_.Name, attack_.Score);
        else
            std::snprintf(line_, sizeof(line_), "%-16s  --  %s", attack_.Name,
                          Graveweight::AttackRejectReasonName(attack_.Reject));
        const Vec4 color_ = attack_.Attack == snap_.SelectedAttack
                                ? Vec4{0.95f, 0.86f, 0.40f, 1.0f}
                                : Vec4{0.72f, 0.74f, 0.70f, 1.0f};
        pushLine_(rightLines_, 0.0f, rightY_, color_, line_);
        rightY_ += lineStep_;
    }
    std::snprintf(line_, sizeof(line_), "SELECTED %s",
                  snap_.SelectedAttackName != nullptr ? snap_.SelectedAttackName : "None");
    pushLine_(rightLines_, 0.0f, rightY_, {0.95f, 0.86f, 0.40f, 1.0f}, line_);
    rightY_ += lineStep_ + 4.0f;
    pushLine_(rightLines_, 0.0f, rightY_, {0.70f, 0.90f, 0.95f, 1.0f}, "AI INSPECTOR — PERSONALITY");
    rightY_ += lineStep_;
    std::snprintf(line_, sizeof(line_), "PERSONALITY %s  %s",
                  snap_.PersonalityName != nullptr ? snap_.PersonalityName : "",
                  snap_.PersonalityIdentity != nullptr ? snap_.PersonalityIdentity : "");
    pushLine_(rightLines_, 0.0f, rightY_, {0.85f, 0.85f, 0.80f, 1.0f}, line_);
    rightY_ += lineStep_;
    std::snprintf(line_, sizeof(line_), "AGG %.2f  COU %.2f  GRD %.2f  PAT %.2f", snap_.Aggression,
                  snap_.Courage, snap_.Greed, snap_.Patience);
    pushLine_(rightLines_, 0.0f, rightY_, {0.85f, 0.85f, 0.80f, 1.0f}, line_);
    rightY_ += lineStep_;
    std::snprintf(line_, sizeof(line_), "MOB %.2f  SLF %.2f  OPN %.2f", snap_.Mobility,
                  snap_.SelfPreservation, snap_.OpeningExploitation);
    pushLine_(rightLines_, 0.0f, rightY_, {0.85f, 0.85f, 0.80f, 1.0f}, line_);
    rightY_ += lineStep_;
    if (snap_.FearDrivenRetreat)
        std::snprintf(line_, sizeof(line_), "DANGER %.2f  ENTER %.2f  EXIT %.2f  LATCH %s",
                      snap_.Danger, snap_.RetreatEnterThreshold, snap_.RetreatExitThreshold,
                      snap_.RetreatLatched ? "YES" : "NO");
    else
        std::snprintf(line_, sizeof(line_), "DANGER %.2f  RETREAT DISABLED  LATCH NO", snap_.Danger);
    pushLine_(rightLines_, 0.0f, rightY_, {0.90f, 0.82f, 0.45f, 1.0f}, line_);
    rightY_ += lineStep_;
    std::snprintf(line_, sizeof(line_), "RECENT DMG %.1f  RETREAT %.2fs  REENGAGE %.2fs  CORNER %s",
                  snap_.RecentDamage, snap_.RetreatElapsed, snap_.ReengageCooldownRemaining,
                  snap_.RetreatCornered ? "YES" : "NO");
    pushLine_(rightLines_, 0.0f, rightY_, {0.82f, 0.82f, 0.76f, 1.0f}, line_);
    rightY_ += lineStep_;
    std::snprintf(line_, sizeof(line_), "STA THREAT %.2f  STA DANGER %.2f  EXHAUSTED %s",
                  snap_.StaminaThreat, snap_.StaminaDanger, snap_.Exhausted ? "YES" : "NO");
    pushLine_(rightLines_, 0.0f, rightY_, {0.82f, 0.82f, 0.76f, 1.0f}, line_);
    rightY_ += lineStep_ + 4.0f;
    pushLine_(rightLines_, 0.0f, rightY_, {0.60f, 0.70f, 0.75f, 1.0f},
              "F9/F10 CYCLE   F8 CLOSE   F11 WORLD DEBUG");
    rightY_ += textH_;

    f32 leftW_ = meterW_;
    for (const InspectorLine& entry_ : leftLines_)
        leftW_ = std::max(leftW_, Emerald::MeasureDebugText(entry_.Text, 1).x);
    f32 rightW_ = 0.0f;
    for (const InspectorLine& entry_ : rightLines_)
        rightW_ = std::max(rightW_, Emerald::MeasureDebugText(entry_.Text, 1).x);

    const f32 columnGap_ = 20.0f;
    const f32 rightX_ = padX_ + leftW_ + columnGap_;
    for (InspectorLine& entry_ : rightLines_)
        entry_.X = rightX_;

    f32 panelW_ = rightX_ + rightW_ + padX_;
    f32 panelH_ = std::max(leftY_, rightY_) + padY_;
    const f32 maxPanelW_ = std::max(0.0f, static_cast<f32>(window_.x) - 32.0f);
    if (panelW_ > maxPanelW_)
        panelW_ = maxPanelW_;
    if (panelY_ + panelH_ > static_cast<f32>(window_.y) - margin_)
        panelY_ = std::max(margin_, static_cast<f32>(window_.y) - margin_ - panelH_);

    const Vec2 panel_{16.0f, panelY_};
    renderer.FillPanel(panel_, {panelW_, panelH_}, {0.04f, 0.05f, 0.07f, 0.92f},
                       {0.45f, 0.70f, 0.80f, 1.0f});
    for (const InspectorLine& entry_ : leftLines_)
        DrawDebugText(renderer, panel_ + Vec2(entry_.X, entry_.Y), entry_.Text,
                      {entry_.R, entry_.G, entry_.B, entry_.A}, 1);
    renderer.DrawMeter(panel_ + Vec2(padX_, meterY_), {meterW_, meterH_}, snap_.AwarenessMeter,
                       {0.90f, 0.72f, 0.28f, 1.0f});
    for (const InspectorLine& entry_ : rightLines_)
        DrawDebugText(renderer, panel_ + Vec2(entry_.X, entry_.Y), entry_.Text,
                      {entry_.R, entry_.G, entry_.B, entry_.A}, 1);
}

void GraveweightApp::DrawPerceptionDebug(Emerald::Renderer2D& renderer)
{
    if (!m_ShowPerceptionDebug)
        return;

    const auto& enemies_ = m_Arena.GetEnemies();
    if (enemies_.empty())
        return;
    if (m_AiInspectorIndex < 0 || m_AiInspectorIndex >= static_cast<int>(enemies_.size()))
        m_AiInspectorIndex = 0;

    const Graveweight::AiInspectorSnapshot snap_ =
        m_Arena.CaptureAiInspector(static_cast<usize>(m_AiInspectorIndex));
    if (!snap_.Valid)
        return;

    const Vec4 cone_{0.90f, 0.72f, 0.22f, 0.85f};
    const Vec4 proximity_{0.85f, 0.35f, 0.28f, 0.70f};
    const f32 aim_ = std::atan2(snap_.Facing.y, snap_.Facing.x);
    const f32 half_ = snap_.FieldOfViewDeg * 0.5f * 0.01745329252f;
    constexpr i32 kSteps = 12;
    Vec2 prev_ = snap_.Position + Vec2{std::cos(aim_ - half_), std::sin(aim_ - half_)} * snap_.VisionRange;
    renderer.DrawLine(snap_.Position, prev_, cone_);
    for (i32 i_ = 1; i_ <= kSteps; ++i_) {
        const f32 angle_ = aim_ - half_ + (half_ * 2.0f) * (static_cast<f32>(i_) / kSteps);
        const Vec2 next_ =
            snap_.Position + Vec2{std::cos(angle_), std::sin(angle_)} * snap_.VisionRange;
        renderer.DrawLine(prev_, next_, cone_);
        prev_ = next_;
    }
    renderer.DrawLine(snap_.Position, prev_, cone_);
    renderer.DrawCircle(snap_.Position, snap_.ProximityRange, proximity_, 20);
    renderer.DrawCircle(snap_.Position, snap_.VisionRange, {0.55f, 0.50f, 0.30f, 0.35f}, 28);

    if (snap_.HasLastKnownTarget) {
        renderer.DrawCircle(snap_.LastKnownTarget, 8.0f, {0.95f, 0.82f, 0.28f, 0.95f}, 12);
        renderer.DrawLine(snap_.LastKnownTarget + Vec2(-6.0f, -6.0f),
                          snap_.LastKnownTarget + Vec2(6.0f, 6.0f), {0.95f, 0.82f, 0.28f, 0.95f});
        renderer.DrawLine(snap_.LastKnownTarget + Vec2(-6.0f, 6.0f),
                          snap_.LastKnownTarget + Vec2(6.0f, -6.0f), {0.95f, 0.82f, 0.28f, 0.95f});
        renderer.DrawLine(snap_.Position, snap_.LastKnownTarget, {0.95f, 0.82f, 0.28f, 0.55f});
    }
    if (snap_.HasSearchDestination)
        renderer.DrawCircle(snap_.SearchDestination, 7.0f, {0.45f, 0.85f, 0.95f, 0.90f}, 12);

    for (const Graveweight::NoiseEvent& noise_ : m_Arena.GetNoiseEvents())
        renderer.DrawCircle(noise_.Origin, noise_.Radius, {0.70f, 0.55f, 0.95f, 0.55f}, 24);

    if (snap_.HasLastKnownTarget && snap_.PreferredIdeal > 0.0f) {
        renderer.DrawCircle(snap_.LastKnownTarget, snap_.PreferredMin, {0.85f, 0.35f, 0.28f, 0.55f},
                            24);
        renderer.DrawCircle(snap_.LastKnownTarget, snap_.PreferredIdeal, {0.45f, 0.80f, 0.42f, 0.70f},
                            28);
        renderer.DrawCircle(snap_.LastKnownTarget, snap_.PreferredMax, {0.45f, 0.80f, 0.42f, 0.40f},
                            28);
        renderer.DrawCircle(snap_.LastKnownTarget, snap_.ApproachThreshold,
                            {0.40f, 0.62f, 0.90f, 0.40f}, 28);
        for (i32 i_ = 0; i_ < Graveweight::kAiRepositionCandidateCount; ++i_) {
            const Vec4 color_ = snap_.RepositionValid[i_] ? Vec4{0.55f, 0.78f, 0.90f, 0.85f}
                                                         : Vec4{0.85f, 0.30f, 0.28f, 0.80f};
            renderer.DrawCircle(snap_.RepositionCandidates[i_], 5.0f, color_, 10);
        }
        if (snap_.HasCombatDestination) {
            renderer.DrawCircle(snap_.CombatDestination, 7.0f, {0.40f, 0.90f, 0.45f, 0.95f}, 12);
            renderer.DrawLine(snap_.Position, snap_.CombatDestination, {0.40f, 0.90f, 0.45f, 0.70f});
        }
    }
}

void GraveweightApp::DrawHud(Emerald::Renderer2D& renderer)
{
    const Entity& player_ = m_Arena.GetPlayer();
    const Graveweight::Inventory& inventory_ = m_Arena.GetInventory();
    const Graveweight::WeightStats stats_ = m_Arena.GetPlayerStats();
    const Emerald::Vec2i window_ = GetWindowSize();

    renderer.FillPanel({8.0f, 8.0f}, {620.0f, m_Arena.IsDungeonMode() ? 176.0f : 200.0f},
                       {0.05f, 0.05f, 0.06f, 0.82f}, {0.45f, 0.40f, 0.32f, 1.0f});
    DrawDebugText(renderer, {16.0f, 14.0f}, "HEALTH", {0.90f, 0.45f, 0.40f, 1.0f}, 1);
    renderer.DrawMeter({80.0f, 14.0f}, {200.0f, 10.0f}, player_.m_Health / player_.m_MaxHealth,
                       {0.85f, 0.22f, 0.20f, 1.0f});
    const bool exhausted_ = player_.IsExhausted();
    DrawDebugText(renderer, {16.0f, 30.0f}, exhausted_ ? "EXHAUSTED" : "STAMINA",
                  exhausted_ ? Vec4{0.90f, 0.62f, 0.28f, 1.0f} : Vec4{0.45f, 0.80f, 0.40f, 1.0f}, 1);
    renderer.DrawMeter({80.0f, 30.0f}, {200.0f, 10.0f}, player_.m_Stamina / player_.m_MaxStamina,
                       exhausted_ ? Vec4{0.78f, 0.48f, 0.22f, 1.0f} : Vec4{0.35f, 0.80f, 0.38f, 1.0f});

    const std::string weightLine_ =
        "WEIGHT " + FormatOneDecimal(m_Arena.GetPlayerWeight()) + " / " +
        FormatOneDecimal(player_.m_Weight.Capacity) + "  " + FormatOneDecimal(stats_.LoadPercent) +
        "%  " + TierName(stats_.Tier);
    DrawDebugText(renderer, {16.0f, 48.0f}, weightLine_, TierColor(stats_.Tier), 1);
    const std::string partsLine_ =
        "We " + std::to_string(static_cast<int>(player_.m_Weight.EquippedWeight + 0.5f)) + "  Wb " +
        std::to_string(static_cast<int>(player_.m_Weight.BackpackWeight + 0.5f)) + "  Wc " +
        std::to_string(static_cast<int>(player_.m_Weight.OtherCarriedWeight + 0.5f));
    DrawDebugText(renderer, {300.0f, 48.0f}, partsLine_, {0.75f, 0.75f, 0.70f, 1.0f}, 1);

    const std::string gearLine_ =
        std::string("GEAR  ") + Graveweight::GetItem(inventory_.GetEquipped(EquipSlot::Weapon)).Name +
        "  " + Graveweight::GetItem(inventory_.GetEquipped(EquipSlot::Offhand)).Name + "  " +
        Graveweight::GetItem(inventory_.GetEquipped(EquipSlot::Armor)).Name + "  " +
        Graveweight::GetItem(inventory_.GetEquipped(EquipSlot::Artifact)).Name;
    DrawDebugText(renderer, {16.0f, 64.0f}, gearLine_, {0.85f, 0.85f, 0.80f, 1.0f}, 1);

    const std::string armorLine_ =
        std::string("ARMOR ") + Graveweight::ArmorTierName(inventory_.GetArmorTier());
    DrawDebugText(renderer, {300.0f, 64.0f}, armorLine_, {0.80f, 0.82f, 0.90f, 1.0f}, 1);

    const bool swapping_ = player_.m_Combat.Phase == ActionPhase::Swap;
    const std::string slotLine_ =
        std::string("P ") + Graveweight::GetItem(inventory_.GetPrimaryWeapon()).Name + "   S " +
        Graveweight::GetItem(inventory_.GetSecondaryWeapon()).Name +
        (swapping_ ? "   SWAPPING" : "   C SWAP");
    DrawDebugText(renderer, {16.0f, 80.0f}, slotLine_,
                  swapping_ ? Vec4{0.55f, 0.85f, 1.0f, 1.0f} : Vec4{0.85f, 0.85f, 0.80f, 1.0f}, 1);

    const std::string draughtLine_ =
        "DRAUGHT x" + std::to_string(inventory_.Count(ItemId::Draught)) +
        (inventory_.HasCursedArtifact() ? "   CURSED" : "") + "   ESC PAUSE   TAB PACK";
    DrawDebugText(renderer, {16.0f, 96.0f}, draughtLine_,
                  inventory_.HasCursedArtifact() ? Vec4{0.85f, 0.40f, 0.85f, 1.0f}
                                                 : Vec4{0.55f, 0.90f, 0.55f, 1.0f},
                  1);
    std::string goldLine_ = "GOLD  " + FormatWhole(m_Arena.GetGold()) + " G";
    if (m_Arena.IsRunActive() || m_Arena.IsRunDeceased())
        goldLine_ += "   FLOOR " + std::to_string(m_Arena.GetFloorIndex());
    DrawDebugText(renderer, {300.0f, 96.0f}, goldLine_, {0.95f, 0.84f, 0.28f, 1.0f}, 1);
    DrawDebugText(renderer, {16.0f, 112.0f}, "WASD MOVE  MOUSE AIM  LMB LIGHT  RMB HEAVY  SPACE DODGE",
                  {0.70f, 0.70f, 0.68f, 1.0f}, 1);
    DrawDebugText(renderer, {16.0f, 128.0f}, "SHIFT BLOCK  E USE  Q DRAUGHT  F DROP PACK  C SWAP",
                  {0.70f, 0.70f, 0.68f, 1.0f}, 1);
    DrawDebugText(renderer, {16.0f, 144.0f}, "PAD LS/RS  RT LIGHT  LT HEAVY  A DODGE  Y BLOCK  RB SWAP",
                  {0.70f, 0.70f, 0.68f, 1.0f}, 1);
    if (!m_Arena.IsDungeonMode()) {
        const char* dodgeName_ = Graveweight::KnightClipName(
            Graveweight::DodgeClipForTier(stats_.Tier));
        const std::string localName_ = Graveweight::KnightFrameFileName(m_KnightPose);
        const bool localReady_ = !localName_.empty() && FindLocalSprite(localName_) != nullptr;
        const std::string animLine_ =
            std::string("ANIM ") + Graveweight::KnightClipName(m_KnightPose.Clip) + "  " +
            m_KnightPose.Facing.Suffix + (m_KnightPose.Facing.FlipX ? " FLIP" : "") + "  F" +
            std::to_string(m_KnightPose.SourceFrame) + (localReady_ ? "  LOCAL" : "  IDLE FALLBACK");
        DrawDebugText(renderer, {16.0f, 160.0f}, animLine_, {0.95f, 0.86f, 0.45f, 1.0f}, 1);
        const std::string sandboxLine_ =
            std::string("F6 SANDBOX  DODGE ") + dodgeName_ + "  X SHIELD  F DROP PACK  E PICKUP  RMB HEAVY";
        DrawDebugText(renderer, {16.0f, 176.0f}, sandboxLine_, {0.70f, 0.78f, 0.90f, 1.0f}, 1);
    }
        if (m_Arena.IsDungeonMode()) {
        const i32 room_ = m_Arena.FindRoomAt(m_Arena.GetPlayer().m_Body.Position);
        if (room_ >= 0) {
            const Graveweight::DungeonRoom& here_ =
                m_Arena.GetDungeon().GetRooms()[static_cast<usize>(room_)];
            std::string roomLine_ = std::string(Graveweight::RoomTypeName(here_.Type)) + "  " +
                                    Graveweight::RoomStateName(m_Arena.GetRoomState(room_));
            if (here_.Type == Graveweight::RoomType::Start)
                roomLine_ = "START  SANCTUARY  " +
                            std::string(Graveweight::RoomStateName(m_Arena.GetRoomState(room_)));
            if (here_.Type == Graveweight::RoomType::Boss) {
                roomLine_ = "BOSS CHAMBER";
                if (m_Arena.IsBossSealed())
                    roomLine_ += "  SEALED";
                else if (m_Arena.ShouldWarnBossSeal())
                    roomLine_ += "  THE GATE WILL SEAL";
                else if (m_Arena.HasStaircase() && m_Arena.IsStaircaseUnlocked())
                    roomLine_ += "  STAIRS OPEN";
                else if (m_Arena.HasStaircase())
                    roomLine_ += "  STAIRS SEALED";
            }
            DrawDebugText(renderer, {16.0f, 160.0f}, roomLine_, {0.85f, 0.82f, 0.70f, 1.0f}, 1);
        }
        if (m_RevealMinimapRoles)
            DrawDebugText(renderer, {430.0f, 160.0f}, "F7 MAP REVEAL", {0.95f, 0.82f, 0.40f, 1.0f}, 1);
    }
    if (m_ShowAiInspector)
        DrawDebugText(renderer, {636.0f, 14.0f}, "F8 AI INSPECTOR", {0.55f, 0.85f, 0.95f, 1.0f}, 1);
    if (m_ShowPerceptionDebug)
        DrawDebugText(renderer, {636.0f, 30.0f}, "F11 PERCEPTION DEBUG", {0.90f, 0.72f, 0.28f, 1.0f},
                      1);

    if (m_Arena.IsDungeonMode())
        DrawMinimap(renderer);

    const Graveweight::BossHudState bossHud_ = m_Arena.GetBossHud();
    if (bossHud_.WarnSeal) {
        DrawDebugText(renderer, {16.0f, static_cast<f32>(window_.y) - 28.0f},
                      "THE CHAMBER SEALS BEHIND YOU", {0.95f, 0.55f, 0.32f, 1.0f}, 1);
    }
    if (bossHud_.Visible && bossHud_.MaxHealth > 0.0f && bossHud_.MaxStamina > 0.0f) {
        const Vec2 panel_{static_cast<f32>(window_.x) - 292.0f, 8.0f};
        renderer.FillPanel(panel_, {280.0f, 78.0f}, {0.05f, 0.05f, 0.07f, 0.86f},
                           {0.55f, 0.50f, 0.46f, 1.0f});
        DrawDebugText(renderer, panel_ + Vec2(12.0f, 8.0f), "IRON WARDEN", {0.90f, 0.84f, 0.70f, 1.0f},
                      1);
        renderer.DrawMeter(panel_ + Vec2(108.0f, 10.0f), {156.0f, 8.0f},
                           bossHud_.Health / bossHud_.MaxHealth, {0.80f, 0.22f, 0.18f, 1.0f});
        renderer.DrawMeter(panel_ + Vec2(108.0f, 26.0f), {156.0f, 8.0f},
                           bossHud_.Stamina / bossHud_.MaxStamina, {0.35f, 0.75f, 0.38f, 1.0f});
        std::string stage_ = std::string("ARMOR ") + Graveweight::ArmorTierName(bossHud_.Armor);
        if (bossHud_.Shedding)
            stage_ += "  SHEDDING";
        else if (bossHud_.Recovering)
            stage_ += "  RECOVERING";
        DrawDebugText(renderer, panel_ + Vec2(12.0f, 48.0f), stage_, {0.78f, 0.82f, 0.90f, 1.0f}, 1);
    }

    if (m_Arena.IsRunDeceased())
        DrawRunSummary(renderer);
    else if (m_Arena.IsDescentOpen())
        DrawDescentPanel(renderer);
    else if (m_Arena.IsServiceOpen())
        DrawServicePanel(renderer);
    else if (m_ShowInventory)
        DrawInventoryPanel(renderer);
    else
        DrawGroundInspect(renderer);

    if (!m_Arena.IsRunDeceased() && m_Arena.IsPlayerDead()) {
        DrawDebugText(renderer, {static_cast<f32>(window_.x) * 0.5f - 70.0f, 200.0f},
                      "YOU DIED  -  R TO RESET", {1.0f, 0.35f, 0.30f, 1.0f}, 2);
    } else if (m_Arena.IsArenaClear()) {
        DrawDebugText(renderer, {static_cast<f32>(window_.x) * 0.5f - 90.0f, 200.0f},
                      "ARENA CLEAR  -  R TO RESET", {0.55f, 0.90f, 0.50f, 1.0f}, 2);
    }

    if (m_Paused) {
        const f32 panelW_ = 520.0f;
        const f32 panelH_ = 280.0f;
        const Vec2 panel_ = {(static_cast<f32>(window_.x) - panelW_) * 0.5f,
                             (static_cast<f32>(window_.y) - panelH_) * 0.5f};
        renderer.FillPanel(panel_, {panelW_, panelH_}, {0.04f, 0.04f, 0.05f, 0.92f},
                           {0.70f, 0.62f, 0.40f, 1.0f});
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 14.0f), "PAUSED", {0.95f, 0.86f, 0.45f, 1.0f},
                      2);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 42.0f), "MOUSE + KEYBOARD",
                      {0.85f, 0.85f, 0.80f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 56.0f), "WASD MOVE    MOUSE AIM",
                      {0.75f, 0.75f, 0.72f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 70.0f), "LEFT CLICK LIGHT    RIGHT CLICK HEAVY",
                      {0.75f, 0.75f, 0.72f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 84.0f), "SPACE DODGE    SHIFT BLOCK (HOLD)",
                      {0.75f, 0.75f, 0.72f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 98.0f), "E INTERACT    Q CONSUMABLE    F DROP PACK",
                      {0.75f, 0.75f, 0.72f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 112.0f), "C SWAP    TAB INVENTORY    ESC RESUME",
                      {0.75f, 0.75f, 0.72f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 136.0f), "TWIN-STICK CONTROLLER",
                      {0.85f, 0.85f, 0.80f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 150.0f), "LEFT STICK MOVE    RIGHT STICK AIM",
                      {0.75f, 0.75f, 0.72f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 164.0f), "RT LIGHT    LT HEAVY    A / CROSS DODGE",
                      {0.75f, 0.75f, 0.72f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 178.0f),
                      "B / CIRCLE INTERACT    X / SQUARE DRAUGHT    Y / TRIANGLE BLOCK",
                      {0.75f, 0.75f, 0.72f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 192.0f),
                      "BACK / LB DROP PACK    DPAD DOWN INVENTORY    RB SWAP    START PAUSE",
                      {0.75f, 0.75f, 0.72f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 216.0f),
                      "C / RB SWAP    1/2/3 LOADOUTS    R RESET    N NEW SEED    F6 SANDBOX    F7 MAP    F8-F11 AI",
                      {0.60f, 0.60f, 0.58f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 240.0f), "ESC RESUME     ENTER QUIT",
                      {0.95f, 0.86f, 0.45f, 1.0f}, 1);
    }
}

void GraveweightApp::RebuildInventoryRows()
{
    m_InventoryRows.clear();
    m_InventoryRowSlots.clear();
    const Graveweight::Inventory& inventory_ = m_Arena.GetInventory();
    const Graveweight::EquipSlot slots_[] = {Graveweight::EquipSlot::Weapon, Graveweight::EquipSlot::Secondary,
                                            Graveweight::EquipSlot::Offhand, Graveweight::EquipSlot::Armor,
                                            Graveweight::EquipSlot::Artifact};
    for (Graveweight::EquipSlot slot_ : slots_) {
        m_InventoryRows.push_back(inventory_.GetEquipped(slot_));
        m_InventoryRowSlots.push_back(static_cast<int>(slot_));
    }
    if (inventory_.CanAccessBackpackContents()) {
        for (Graveweight::ItemInstance item_ : inventory_.GetBackpack()) {
            m_InventoryRows.push_back(item_);
            m_InventoryRowSlots.push_back(-1);
        }
    }
    for (Graveweight::ItemInstance item_ : inventory_.GetOtherCarried()) {
        m_InventoryRows.push_back(item_);
        m_InventoryRowSlots.push_back(-2);
    }
    if (m_InventoryRows.empty())
        m_InventoryIndex = 0;
    else if (m_InventoryIndex >= static_cast<int>(m_InventoryRows.size()))
        m_InventoryIndex = static_cast<int>(m_InventoryRows.size()) - 1;
    if (m_InventoryIndex < 0)
        m_InventoryIndex = 0;
}

Graveweight::ItemInstance GraveweightApp::SelectedInventoryItem() const
{
    if (m_InventoryIndex < 0 || m_InventoryIndex >= static_cast<int>(m_InventoryRows.size()))
        return {};
    return m_InventoryRows[static_cast<usize>(m_InventoryIndex)];
}

void GraveweightApp::ConfirmInventorySelection()
{
    const Graveweight::ItemInstance item_ = SelectedInventoryItem();
    const int slot_ = (m_InventoryIndex >= 0 && m_InventoryIndex < static_cast<int>(m_InventoryRowSlots.size()))
                          ? m_InventoryRowSlots[static_cast<usize>(m_InventoryIndex)]
                          : -1;
    if (m_InventoryAction == 4) {
        m_ShowInventory = false;
        m_Arena.SetInventoryOpen(false);
        return;
    }
    if (m_InventoryAction == 0) {
        if (!item_.Empty())
            m_Arena.TryInventoryEquip(item_);
    } else if (m_InventoryAction == 1) {
        if (slot_ >= 0)
            m_Arena.TryInventoryUnequip(static_cast<Graveweight::EquipSlot>(slot_));
        else if (!item_.Empty()) {
            if (m_Arena.GetInventory().GetPrimaryWeapon() == item_)
                m_Arena.TryInventoryUnequip(Graveweight::EquipSlot::Weapon);
        }
    } else if (m_InventoryAction == 2) {
        if (!item_.Empty())
            m_Arena.TryInventoryTransfer(item_);
    } else if (m_InventoryAction == 3) {
        if (!item_.Empty())
            m_Arena.TryInventoryDrop(item_);
    }
    RebuildInventoryRows();
}

void GraveweightApp::HandleInventoryUi()
{
    RebuildInventoryRows();
    Emerald::Input& input_ = GetInput();
    const Emerald::Keyboard& keys_ = input_.GetKeyboard();
    const Emerald::Gamepads& pads_ = input_.GetGamepads();
    const Emerald::Mouse& mouse_ = input_.GetMouse();

    const bool up_ = keys_.WasKeyPressed(Key::Up) || keys_.WasKeyPressed(Key::W) ||
                     pads_.WasButtonPressed(GamepadButton::DPadUp);
    const bool down_ = keys_.WasKeyPressed(Key::Down) || keys_.WasKeyPressed(Key::S) ||
                       pads_.WasButtonPressed(GamepadButton::DPadDown);
    const bool left_ = keys_.WasKeyPressed(Key::Left) || keys_.WasKeyPressed(Key::A) ||
                       pads_.WasButtonPressed(GamepadButton::DPadLeft);
    const bool right_ = keys_.WasKeyPressed(Key::Right) || keys_.WasKeyPressed(Key::D) ||
                        pads_.WasButtonPressed(GamepadButton::DPadRight);
    if (up_ && m_InventoryIndex > 0)
        --m_InventoryIndex;
    if (down_ && m_InventoryIndex + 1 < static_cast<int>(m_InventoryRows.size()))
        ++m_InventoryIndex;
    if (left_ && m_InventoryAction > 0)
        --m_InventoryAction;
    if (right_ && m_InventoryAction < 4)
        ++m_InventoryAction;

    const Emerald::Vec2i window_ = GetWindowSize();
    const f32 scaleX_ = window_.x > 0 ? static_cast<f32>(window_.x) / 1280.0f : 1.0f;
    const f32 scaleY_ = window_.y > 0 ? static_cast<f32>(window_.y) / 720.0f : 1.0f;
    if (mouse_.WasButtonPressed(MouseButton::Left)) {
        const Vec2 mouse_pos_ = mouse_.GetPosition();
        const f32 panelX_ = 40.0f * scaleX_;
        const f32 panelY_ = 184.0f * scaleY_;
        const f32 rowH_ = 18.0f * scaleY_;
        for (usize i_ = 0; i_ < m_InventoryRows.size(); ++i_) {
            const f32 y_ = panelY_ + (46.0f + static_cast<f32>(i_) * 18.0f) * scaleY_;
            if (mouse_pos_.x >= panelX_ + 16.0f * scaleX_ && mouse_pos_.x <= panelX_ + 420.0f * scaleX_ &&
                mouse_pos_.y >= y_ && mouse_pos_.y <= y_ + rowH_) {
                m_InventoryIndex = static_cast<int>(i_);
                ConfirmInventorySelection();
                return;
            }
        }
        const f32 actionY_ = panelY_ + 470.0f * scaleY_;
        for (int action_ = 0; action_ < 5; ++action_) {
            const f32 x_ = panelX_ + (16.0f + static_cast<f32>(action_) * 150.0f) * scaleX_;
            if (mouse_pos_.x >= x_ && mouse_pos_.x <= x_ + 140.0f * scaleX_ && mouse_pos_.y >= actionY_ &&
                mouse_pos_.y <= actionY_ + 28.0f * scaleY_) {
                m_InventoryAction = action_;
                ConfirmInventorySelection();
                return;
            }
        }
    }

    if (keys_.WasKeyPressed(Key::Enter) || keys_.WasKeyPressed(Key::E) ||
        pads_.WasButtonPressed(GamepadButton::South))
        ConfirmInventorySelection();
    if (pads_.WasButtonPressed(GamepadButton::East) || pads_.WasButtonPressed(GamepadButton::Back)) {
        m_ShowInventory = false;
        m_Arena.SetInventoryOpen(false);
    }
}

void GraveweightApp::DrawMinimap(Emerald::Renderer2D& renderer)
{
    const Graveweight::DungeonFloor& floor_ = m_Arena.GetDungeon();
    const Emerald::Vec2i window_ = GetWindowSize();
    const f32 mapW_ = 196.0f;
    const f32 mapH_ = 132.0f;
    const Vec2 origin_{static_cast<f32>(window_.x) - mapW_ - 12.0f, 12.0f};
    renderer.FillPanel(origin_, {mapW_, mapH_ + 28.0f}, {0.04f, 0.04f, 0.05f, 0.86f},
                       {0.45f, 0.40f, 0.32f, 1.0f});

    const Vec2 world_ = floor_.WorldSize();
    const f32 scale_ = std::min((mapW_ - 16.0f) / std::max(1.0f, world_.x),
                                (mapH_ - 16.0f) / std::max(1.0f, world_.y));
    const Vec2 mapOrigin_ = origin_ + Vec2(8.0f, 8.0f);

    auto toMap_ = [&](Vec2 worldPos) {
        return mapOrigin_ + Vec2(worldPos.x * scale_, worldPos.y * scale_);
    };

    for (const Graveweight::DungeonCorridor& corridor_ : floor_.GetCorridors()) {
        if (corridor_.Path.size() < 2)
            continue;
        for (usize i_ = 1; i_ < corridor_.Path.size(); ++i_)
            renderer.DrawLine(toMap_(corridor_.Path[i_ - 1]), toMap_(corridor_.Path[i_]),
                              HexRgb(0x88, 0x88, 0x88, 0.50f));
    }

    for (const Graveweight::DungeonRoom& room_ : floor_.GetRooms()) {
        const Vec2 min_ = toMap_({static_cast<f32>(room_.MinX) * floor_.GetTileSize(),
                                  static_cast<f32>(room_.MinY) * floor_.GetTileSize()});
        const Vec2 max_ = toMap_({static_cast<f32>(room_.MaxX + 1) * floor_.GetTileSize(),
                                  static_cast<f32>(room_.MaxY + 1) * floor_.GetTileSize()});
        const Vec2 size_ = max_ - min_;
        const Graveweight::RoomState visit_ = m_Arena.GetRoomState(room_.Id);
        Vec4 color_ = HexRgb(0x88, 0x88, 0x88, 0.12f);
        if (m_RevealMinimapRoles) {
            color_ = HexRgb(0x6B, 0x66, 0x61, 0.95f);
            if (room_.Type == Graveweight::RoomType::Start)
                color_ = HexRgb(0x42, 0x76, 0x5A);
            else if (room_.Type == Graveweight::RoomType::Loot)
                color_ = HexRgb(0xB5, 0x8A, 0x3C);
            else if (room_.Type == Graveweight::RoomType::Boss)
                color_ = HexRgb(0xA3, 0x48, 0x48);
        } else if (visit_ == Graveweight::RoomState::Undiscovered) {
            color_ = HexRgb(0x88, 0x88, 0x88, 0.12f);
        } else if (visit_ == Graveweight::RoomState::Cleared) {
            color_ = HexRgb(0x64, 0x74, 0x8B);
        } else if (visit_ == Graveweight::RoomState::Contested) {
            color_ = HexRgb(0xA3, 0x48, 0x48);
        } else if (room_.Type == Graveweight::RoomType::Start) {
            color_ = HexRgb(0x42, 0x76, 0x5A);
        } else if (room_.Type == Graveweight::RoomType::Loot) {
            color_ = HexRgb(0xB5, 0x8A, 0x3C);
        } else if (room_.Type == Graveweight::RoomType::Boss) {
            color_ = HexRgb(0xA3, 0x48, 0x48);
        } else {
            color_ = HexRgb(0x64, 0x74, 0x8B, 0.85f);
        }
        renderer.FillRect(min_, size_, color_);
        if (!m_RevealMinimapRoles && visit_ == Graveweight::RoomState::Undiscovered)
            DrawDashedRect(renderer, min_, size_, HexRgb(0x88, 0x88, 0x88, 0.85f));
        else
            renderer.DrawRect(min_, size_, HexRgb(0x22, 0x20, 0x1C, 0.90f));
        if (visit_ == Graveweight::RoomState::Cleared)
            DrawCheckMark(renderer, min_ + size_ * 0.5f, {1.0f, 1.0f, 1.0f, 1.0f});
        if (m_RevealMinimapRoles && room_.Type == Graveweight::RoomType::Boss)
            DrawDebugText(renderer, min_ + Vec2(2.0f, 2.0f), "B", {0.98f, 0.86f, 0.40f, 1.0f}, 1);
    }

    for (const Graveweight::GroundPack& pack_ : m_Arena.GetGroundPacks()) {
        if (pack_.Alive)
            renderer.FillRect(toMap_(pack_.Position) - Vec2(2.0f, 2.0f), {4.0f, 4.0f},
                              {0.95f, 0.62f, 0.22f, 1.0f});
    }
    const Vec2 playerMap_ = toMap_(m_Arena.GetPlayer().m_Body.Position);
    renderer.DrawCircle(playerMap_, 3.4f, {0.08f, 0.08f, 0.08f, 1.0f}, 12);
    renderer.FillRect(playerMap_ - Vec2(2.0f, 2.0f), {4.0f, 4.0f}, {1.0f, 1.0f, 1.0f, 1.0f});

    const std::string seedLine_ = "SEED " + std::to_string(floor_.GetSeed()) + "   N REROLL";
    DrawDebugText(renderer, origin_ + Vec2(8.0f, mapH_ + 8.0f), seedLine_,
                  {0.85f, 0.82f, 0.70f, 1.0f}, 1);
}

void GraveweightApp::DrawInventoryPanel(Emerald::Renderer2D& renderer)
{
    RebuildInventoryRows();
    const Emerald::Vec2i window_ = GetWindowSize();
    const Graveweight::Inventory& inventory_ = m_Arena.GetInventory();
    const Graveweight::ItemInstance selected_ = SelectedInventoryItem();
    Graveweight::StatPreview preview_ = m_Arena.PreviewCurrentStats();
    const int slot_ = (m_InventoryIndex >= 0 && m_InventoryIndex < static_cast<int>(m_InventoryRowSlots.size()))
                          ? m_InventoryRowSlots[static_cast<usize>(m_InventoryIndex)]
                          : -1;
    if (slot_ >= 0 && !selected_.Empty())
        preview_ = m_Arena.PreviewUnequip(static_cast<Graveweight::EquipSlot>(slot_));
    else if (!selected_.Empty() &&
             (Graveweight::IsGear(selected_.Id) || Graveweight::IsArtifact(selected_.Id)))
        preview_ = m_Arena.PreviewEquip(selected_);
    else if (!selected_.Empty())
        preview_ = m_Arena.PreviewPickup(selected_);

    renderer.FillPanel({40.0f, 184.0f}, {1200.0f, 520.0f}, {0.04f, 0.04f, 0.05f, 0.96f},
                       {0.70f, 0.62f, 0.40f, 1.0f});
    DrawDebugText(renderer, {56.0f, 196.0f}, "INVENTORY  (50% SPEED)",
                  {0.95f, 0.86f, 0.45f, 1.0f}, 2);

    f32 y_ = 230.0f;
    for (usize i_ = 0; i_ < m_InventoryRows.size(); ++i_) {
        const bool selectedRow_ = static_cast<int>(i_) == m_InventoryIndex;
        const int rowSlot_ = m_InventoryRowSlots[i_];
        std::string label_;
        if (rowSlot_ == static_cast<int>(Graveweight::EquipSlot::Weapon))
            label_ = "PRIMARY  ";
        else if (rowSlot_ == static_cast<int>(Graveweight::EquipSlot::Secondary))
            label_ = "SECONDARY  ";
        else if (rowSlot_ == static_cast<int>(Graveweight::EquipSlot::Offhand))
            label_ = "OFFHAND  ";
        else if (rowSlot_ == static_cast<int>(Graveweight::EquipSlot::Armor))
            label_ = "ARMOR  ";
        else if (rowSlot_ == static_cast<int>(Graveweight::EquipSlot::Artifact))
            label_ = "ARTIFACT  ";
        else if (rowSlot_ == -1)
            label_ = "PACK  ";
        else
            label_ = "LOOSE  ";
        label_ += m_InventoryRows[i_].Empty() ? "(EMPTY)" : FormatLootLine(m_InventoryRows[i_]);
        DrawDebugText(renderer, {56.0f, y_}, label_,
                      selectedRow_ ? Vec4{0.95f, 0.86f, 0.45f, 1.0f} : Vec4{0.85f, 0.85f, 0.80f, 1.0f},
                      1);
        y_ += 18.0f;
    }

    const std::string packLine_ =
        inventory_.HasBackpack()
            ? std::string(inventory_.GetBackpackSpec().Name) + "  CAP " +
                  FormatOneDecimal(inventory_.GetBackpackSpec().Capacity) + "  USED " +
                  FormatOneDecimal(inventory_.BackpackContentsWeight())
            : "NO PACK  CONTENTS LOCKED";
    DrawDebugText(renderer, {500.0f, 230.0f}, packLine_, {0.95f, 0.86f, 0.45f, 1.0f}, 1);

    DrawDebugText(renderer, {500.0f, 258.0f}, "SELECTED", {0.80f, 0.82f, 0.90f, 1.0f}, 1);
    if (selected_.Empty()) {
        DrawDebugText(renderer, {500.0f, 276.0f}, "(NONE)", {0.60f, 0.60f, 0.58f, 1.0f}, 1);
    } else {
        DrawDebugText(renderer, {500.0f, 276.0f}, FormatLootLine(selected_), {0.90f, 0.90f, 0.84f, 1.0f},
                      1);
        const Graveweight::ItemDef& def_ = Graveweight::GetItem(selected_);
        const std::string detail_ =
            std::string("DEF ") + FormatOneDecimal(Graveweight::InstanceArmor(selected_)) + "  BLOCK " +
            FormatOneDecimal(Graveweight::InstanceBlockBonus(selected_)) + "  DMG+" +
            FormatOneDecimal(Graveweight::InstanceDamageBonus(selected_)) + "  POISE " +
            FormatWhole(def_.PoiseBonus);
        DrawDebugText(renderer, {500.0f, 294.0f}, detail_, {0.78f, 0.78f, 0.74f, 1.0f}, 1);
        if (Graveweight::IsTwoHanded(selected_.Id))
            DrawDebugText(renderer, {500.0f, 312.0f}, "TWO-HANDED", {0.95f, 0.70f, 0.40f, 1.0f}, 1);
        if (Graveweight::IsArtifact(selected_.Id)) {
            std::string curse_ = std::string(Graveweight::ArtifactBenefitText(selected_.Id)) + "  " +
                                 Graveweight::ArtifactDrawbackText(selected_.Id);
            if (Graveweight::HasItemFlag(selected_.Id, Graveweight::ItemFlag::Bound))
                curse_ += "  BOUND";
            DrawDebugText(renderer, {500.0f, 330.0f}, curse_, {0.90f, 0.40f, 0.85f, 1.0f}, 1);
        } else if (Graveweight::HasItemFlag(selected_.Id, Graveweight::ItemFlag::Bound)) {
            DrawDebugText(renderer, {500.0f, 330.0f}, "BOUND", {0.90f, 0.40f, 0.85f, 1.0f}, 1);
        }
    }

    DrawDebugText(renderer, {500.0f, 356.0f}, "LIVE PREVIEW", {0.55f, 0.90f, 0.70f, 1.0f}, 1);
    const Graveweight::StatPreview before_ = m_Arena.PreviewCurrentStats();
    const std::string beforeAfter_ =
        "BEFORE " + FormatOneDecimal(before_.TotalWeight) + "/" +
        FormatOneDecimal(before_.CarryCapacity) + " " + Graveweight::TierName(before_.Tier) +
        "  ->  AFTER " + FormatOneDecimal(preview_.TotalWeight) + "/" +
        FormatOneDecimal(preview_.CarryCapacity) + " " + Graveweight::TierName(preview_.Tier);
    DrawDebugText(renderer, {500.0f, 372.0f}, beforeAfter_, TierColor(preview_.Tier), 1);
    const f32 goldDelta_ = selected_.Empty() ? 0.0f : Graveweight::InstanceSaleValue(selected_);
    const std::string goldLine_ = "GOLD  +" + FormatWhole(goldDelta_) + " G";
    DrawDebugText(renderer, {500.0f, 388.0f}, goldLine_, {0.95f, 0.84f, 0.28f, 1.0f}, 1);
    const f32 discard_ =
        m_Arena.DiscardWeightToAvoidOverloaded(preview_.TotalWeight, preview_.CarryCapacity);
    if (discard_ > 0.05f) {
        const std::string discardLine_ =
            "DISCARD AT LEAST " + FormatOneDecimal(discard_) + " WT TO AVOID OVERLOADED";
        DrawDebugText(renderer, {500.0f, 404.0f}, discardLine_, {0.95f, 0.42f, 0.32f, 1.0f}, 1);
    }
    const std::string weightPreview_ =
        "WEIGHT " + FormatOneDecimal(preview_.TotalWeight) + " / " +
        FormatOneDecimal(preview_.CarryCapacity) + "  " + Graveweight::TierName(preview_.Tier);
    DrawDebugText(renderer, {500.0f, 420.0f}, weightPreview_, TierColor(preview_.Tier), 1);
    const std::string combatPreview_ =
        "DEF " + FormatOneDecimal(preview_.Defense) + "  MIT " +
        FormatMitigationPercent(preview_.Mitigation) + "  POISE " + FormatWhole(preview_.Poise);
    DrawDebugText(renderer, {500.0f, 438.0f}, combatPreview_, {0.85f, 0.85f, 0.80f, 1.0f}, 1);
    const std::string movePreview_ =
        "DMG " + FormatOneDecimal(preview_.Damage) + "  TIMING " +
        FormatSignedPercent(preview_.AttackTiming) + "  SPD " + FormatOneDecimal(preview_.MoveSpeed);
    DrawDebugText(renderer, {500.0f, 456.0f}, movePreview_, {0.85f, 0.85f, 0.80f, 1.0f}, 1);
    const std::string stamPreview_ =
        "STAM REGEN x" + FormatOneDecimal(preview_.StaminaRegen) + "  COST x" +
        FormatOneDecimal(preview_.StaminaCostMul) + "  PACK CAP " +
        FormatOneDecimal(preview_.PackCapacity);
    DrawDebugText(renderer, {500.0f, 474.0f}, stamPreview_, {0.85f, 0.85f, 0.80f, 1.0f}, 1);

    const char* actions_[] = {"EQUIP", "UNEQUIP", "TRANSFER", "DROP", "CLOSE"};
    for (int action_ = 0; action_ < 5; ++action_) {
        const Vec2 at_{56.0f + static_cast<f32>(action_) * 150.0f, 654.0f};
        renderer.FillPanel(at_, {140.0f, 28.0f},
                           action_ == m_InventoryAction ? Vec4{0.22f, 0.20f, 0.12f, 0.95f}
                                                        : Vec4{0.10f, 0.10f, 0.12f, 0.95f},
                           {0.70f, 0.62f, 0.40f, 1.0f});
        DrawDebugText(renderer, at_ + Vec2(12.0f, 8.0f), actions_[action_],
                      {0.95f, 0.90f, 0.70f, 1.0f}, 1);
    }
    DrawDebugText(renderer, {56.0f, 688.0f},
                  "ARROWS/WASD SELECT   ENTER/A CONFIRM   TAB/B CLOSE   MOUSE CLICK",
                  {0.65f, 0.65f, 0.62f, 1.0f}, 1);
    (void)window_;
}

void GraveweightApp::DrawSacrificePreview(Emerald::Renderer2D& renderer, Graveweight::ItemInstance item,
                                         bool pickup)
{
    if (item.Empty())
        return;
    const Graveweight::StatPreview before_ = m_Arena.PreviewCurrentStats();
    const Graveweight::StatPreview after_ =
        pickup ? m_Arena.PreviewPickup(item)
               : ((Graveweight::IsGear(item.Id) || Graveweight::IsArtifact(item.Id))
                      ? m_Arena.PreviewEquip(item)
                      : m_Arena.PreviewPickup(item));
    DrawDebugText(renderer, {16.0f, 196.0f}, FormatLootLine(item), {0.95f, 0.90f, 0.70f, 1.0f}, 1);
    if (Graveweight::IsArtifact(item.Id)) {
        std::string curse_ = std::string(Graveweight::ArtifactBenefitText(item.Id)) + "  " +
                             Graveweight::ArtifactDrawbackText(item.Id);
        if (Graveweight::HasItemFlag(item.Id, Graveweight::ItemFlag::Bound))
            curse_ += "  BOUND";
        DrawDebugText(renderer, {16.0f, 212.0f}, curse_, {0.90f, 0.40f, 0.85f, 1.0f}, 1);
    }
    const std::string carry_ =
        "BEFORE " + FormatOneDecimal(before_.TotalWeight) + "/" +
        FormatOneDecimal(before_.CarryCapacity) + " " + Graveweight::TierName(before_.Tier) +
        "  ->  AFTER " + FormatOneDecimal(after_.TotalWeight) + "/" +
        FormatOneDecimal(after_.CarryCapacity) + " " + Graveweight::TierName(after_.Tier);
    DrawDebugText(renderer, {16.0f, 228.0f}, carry_, TierColor(after_.Tier), 1);
    DrawDebugText(renderer, {16.0f, 244.0f},
                  "GOLD  +" + FormatWhole(Graveweight::InstanceSaleValue(item)) + " G",
                  {0.95f, 0.84f, 0.28f, 1.0f}, 1);
    const f32 discard_ =
        m_Arena.DiscardWeightToAvoidOverloaded(after_.TotalWeight, after_.CarryCapacity);
    if (discard_ > 0.05f) {
        DrawDebugText(renderer, {16.0f, 260.0f},
                      "DISCARD AT LEAST " + FormatOneDecimal(discard_) + " WT TO AVOID OVERLOADED",
                      {0.95f, 0.42f, 0.32f, 1.0f}, 1);
    }
}

void GraveweightApp::DrawGroundInspect(Emerald::Renderer2D& renderer)
{
    const Graveweight::GroundItem* nearest_ = nullptr;
    f32 best_ = Graveweight::kPlayerLootRange;
    const Emerald::Vec2 player_ = m_Arena.GetPlayer().m_Body.Position;
    for (const Graveweight::GroundItem& item_ : m_Arena.GetGroundItems()) {
        if (!item_.Alive)
            continue;
        const f32 dist_ = Emerald::Distance(player_, item_.Position);
        if (dist_ <= best_) {
            best_ = dist_;
            nearest_ = &item_;
        }
    }
    if (nearest_ == nullptr)
        return;
    renderer.FillPanel({8.0f, 188.0f}, {620.0f, 92.0f}, {0.04f, 0.04f, 0.05f, 0.88f},
                       {0.70f, 0.62f, 0.40f, 1.0f});
    DrawSacrificePreview(renderer, nearest_->Item, true);
}

void GraveweightApp::DrawSanctuaryServices(Emerald::Renderer2D& renderer)
{
    if (!m_Arena.HasSanctuaryServices())
        return;
    const Vec2 merchant_ = m_Arena.GetMerchantPosition();
    const Vec2 smelter_ = m_Arena.GetSmelterPosition();
    renderer.FillRect(merchant_ - Vec2(10.0f, 10.0f), {20.0f, 20.0f}, {0.82f, 0.68f, 0.22f, 0.95f});
    renderer.FillRect(smelter_ - Vec2(10.0f, 10.0f), {20.0f, 20.0f}, {0.72f, 0.38f, 0.22f, 0.95f});
    DrawDebugText(renderer, merchant_ + Vec2(-28.0f, -24.0f), "MERCHANT", {0.98f, 0.86f, 0.40f, 1.0f},
                  1);
    DrawDebugText(renderer, smelter_ + Vec2(-24.0f, -24.0f), "SMELTER", {0.95f, 0.55f, 0.32f, 1.0f}, 1);
    const Graveweight::ServiceKind nearby_ = m_Arena.NearbyService();
    if (nearby_ == Graveweight::ServiceKind::Merchant)
        DrawDebugText(renderer, merchant_ + Vec2(-18.0f, 14.0f), "E OPEN", {0.90f, 0.90f, 0.80f, 1.0f},
                      1);
    else if (nearby_ == Graveweight::ServiceKind::Smelter)
        DrawDebugText(renderer, smelter_ + Vec2(-18.0f, 14.0f), "E OPEN", {0.90f, 0.90f, 0.80f, 1.0f},
                      1);
}

int GraveweightApp::CountServiceRows() const
{
    if (m_Arena.GetOpenService() == Graveweight::ServiceKind::Merchant) {
        if (m_ServiceUi.Tab == 0)
            return static_cast<int>(m_Arena.GetMerchantStock().GetGenerated().size());
        if (m_ServiceUi.Tab == 2)
            return static_cast<int>(m_Arena.GetMerchantStock().GetBuyback().size());
        int count_ = 0;
        const Graveweight::Inventory& inventory_ = m_Arena.GetInventory();
        auto consider_ = [&](Graveweight::ItemInstance item) {
            if (!item.Empty() && !Graveweight::InstanceIsBound(item) &&
                (Graveweight::IsTreasure(item.Id) || Graveweight::UsesCraftsmanship(item.Id) ||
                 Graveweight::IsArtifact(item.Id)))
                ++count_;
        };
        consider_(inventory_.GetPrimaryWeapon());
        consider_(inventory_.GetSecondaryWeapon());
        consider_(inventory_.GetEquipped(Graveweight::EquipSlot::Offhand));
        consider_(inventory_.GetEquipped(Graveweight::EquipSlot::Armor));
        consider_(inventory_.GetEquipped(Graveweight::EquipSlot::Artifact));
        for (Graveweight::ItemInstance item_ : inventory_.GetBackpack())
            consider_(item_);
        for (Graveweight::ItemInstance item_ : inventory_.GetOtherCarried())
            consider_(item_);
        return count_;
    }
    if (m_ServiceUi.Tab == 1)
        return 1;
    int count_ = 0;
    const Graveweight::Inventory& inventory_ = m_Arena.GetInventory();
    auto considerSmelt_ = [&](Graveweight::ItemInstance item) {
        if (Graveweight::CanSmelt(item))
            ++count_;
    };
    considerSmelt_(inventory_.GetPrimaryWeapon());
    considerSmelt_(inventory_.GetSecondaryWeapon());
    considerSmelt_(inventory_.GetEquipped(Graveweight::EquipSlot::Offhand));
    considerSmelt_(inventory_.GetEquipped(Graveweight::EquipSlot::Armor));
    considerSmelt_(inventory_.GetEquipped(Graveweight::EquipSlot::Artifact));
    for (Graveweight::ItemInstance item_ : inventory_.GetBackpack())
        considerSmelt_(item_);
    return count_;
}

void GraveweightApp::CloseServiceMenu()
{
    m_Arena.CloseService();
    m_ServiceUi = {};
    m_SuppressGameplayFrames = 2;
}

void GraveweightApp::HandleServiceUi()
{
    Emerald::Input& input_ = GetInput();
    const Emerald::Keyboard& keys_ = input_.GetKeyboard();
    const Emerald::Gamepads& pads_ = input_.GetGamepads();
    const f32 stickX_ = pads_.GetAxis(GamepadAxis::LeftX);
    const f32 stickY_ = pads_.GetAxis(GamepadAxis::LeftY);
    const bool stickUp_ = stickY_ <= -0.55f;
    const bool stickDown_ = stickY_ >= 0.55f;
    const bool stickLeft_ = stickX_ <= -0.55f;
    const bool stickRight_ = stickX_ >= 0.55f;

    Graveweight::ServiceUiInput nav_{};
    nav_.Up = keys_.WasKeyPressed(Key::Up) || keys_.WasKeyPressed(Key::W) ||
              pads_.WasButtonPressed(GamepadButton::DPadUp) || (stickUp_ && !m_ServiceStickUp);
    nav_.Down = keys_.WasKeyPressed(Key::Down) || keys_.WasKeyPressed(Key::S) ||
                pads_.WasButtonPressed(GamepadButton::DPadDown) || (stickDown_ && !m_ServiceStickDown);
    nav_.Left = keys_.WasKeyPressed(Key::Left) || keys_.WasKeyPressed(Key::A) ||
                pads_.WasButtonPressed(GamepadButton::DPadLeft) || (stickLeft_ && !m_ServiceStickLeft);
    nav_.Right = keys_.WasKeyPressed(Key::Right) || keys_.WasKeyPressed(Key::D) ||
                 pads_.WasButtonPressed(GamepadButton::DPadRight) ||
                 (stickRight_ && !m_ServiceStickRight);
    nav_.Confirm = keys_.WasKeyPressed(Key::Enter) || pads_.WasButtonPressed(GamepadButton::South);
    nav_.Cancel = keys_.WasKeyPressed(Key::Escape) || input_.WasActionPressed("Pause") ||
                  pads_.WasButtonPressed(GamepadButton::East) ||
                  pads_.WasButtonPressed(GamepadButton::Back);
    m_ServiceStickUp = stickUp_;
    m_ServiceStickDown = stickDown_;
    m_ServiceStickLeft = stickLeft_;
    m_ServiceStickRight = stickRight_;

    const Graveweight::ServiceUiAction action_ = Graveweight::ApplyServiceUiInput(
        m_ServiceUi, nav_, m_Arena.GetOpenService(), CountServiceRows());
    if (action_ == Graveweight::ServiceUiAction::Close) {
        CloseServiceMenu();
        return;
    }
    if (action_ != Graveweight::ServiceUiAction::Confirm)
        return;

    if (m_Arena.GetOpenService() == Graveweight::ServiceKind::Merchant) {
        if (m_ServiceUi.Tab == 0) {
            const auto& stock_ = m_Arena.GetMerchantStock().GetGenerated();
            if (m_ServiceUi.Index >= 0 && m_ServiceUi.Index < static_cast<int>(stock_.size())) {
                const Graveweight::TradeResult result_ = m_Arena.TryMerchantBuy(
                    static_cast<usize>(m_ServiceUi.Index), m_ServiceUi.ConfirmSpill);
                m_ServiceUi.ConfirmSpill = result_ == Graveweight::TradeResult::NeedsConfirm;
            }
        } else if (m_ServiceUi.Tab == 1) {
            std::vector<Graveweight::ItemInstance> sellable_;
            const Graveweight::Inventory& inventory_ = m_Arena.GetInventory();
            auto push_ = [&](Graveweight::ItemInstance item) {
                if (!item.Empty() && !Graveweight::InstanceIsBound(item) &&
                    (Graveweight::IsTreasure(item.Id) || Graveweight::UsesCraftsmanship(item.Id) ||
                     Graveweight::IsArtifact(item.Id)))
                    sellable_.push_back(item);
            };
            push_(inventory_.GetPrimaryWeapon());
            push_(inventory_.GetSecondaryWeapon());
            push_(inventory_.GetEquipped(Graveweight::EquipSlot::Offhand));
            push_(inventory_.GetEquipped(Graveweight::EquipSlot::Armor));
            push_(inventory_.GetEquipped(Graveweight::EquipSlot::Artifact));
            for (Graveweight::ItemInstance item_ : inventory_.GetBackpack())
                push_(item_);
            for (Graveweight::ItemInstance item_ : inventory_.GetOtherCarried())
                push_(item_);
            if (m_ServiceUi.Index >= 0 && m_ServiceUi.Index < static_cast<int>(sellable_.size()))
                m_Arena.TryMerchantSell(sellable_[static_cast<usize>(m_ServiceUi.Index)]);
        } else {
            const auto& buyback_ = m_Arena.GetMerchantStock().GetBuyback();
            if (m_ServiceUi.Index >= 0 && m_ServiceUi.Index < static_cast<int>(buyback_.size())) {
                const Graveweight::TradeResult result_ = m_Arena.TryMerchantBuyback(
                    static_cast<usize>(m_ServiceUi.Index), m_ServiceUi.ConfirmSpill);
                m_ServiceUi.ConfirmSpill = result_ == Graveweight::TradeResult::NeedsConfirm;
            }
        }
        return;
    }

    if (m_ServiceUi.Tab == 1) {
        m_Arena.TryCleanseArtifact();
        return;
    }
    std::vector<Graveweight::ItemInstance> smeltable_;
    const Graveweight::Inventory& inventory_ = m_Arena.GetInventory();
    auto pushSmelt_ = [&](Graveweight::ItemInstance item) {
        if (Graveweight::CanSmelt(item))
            smeltable_.push_back(item);
    };
    pushSmelt_(inventory_.GetPrimaryWeapon());
    pushSmelt_(inventory_.GetSecondaryWeapon());
    pushSmelt_(inventory_.GetEquipped(Graveweight::EquipSlot::Offhand));
    pushSmelt_(inventory_.GetEquipped(Graveweight::EquipSlot::Armor));
    pushSmelt_(inventory_.GetEquipped(Graveweight::EquipSlot::Artifact));
    for (Graveweight::ItemInstance item_ : inventory_.GetBackpack())
        pushSmelt_(item_);
    if (m_ServiceUi.Index >= 0 && m_ServiceUi.Index < static_cast<int>(smeltable_.size()))
        m_Arena.TrySmeltItem(smeltable_[static_cast<usize>(m_ServiceUi.Index)]);
}

void GraveweightApp::DrawServicePanel(Emerald::Renderer2D& renderer)
{
    renderer.FillPanel({40.0f, 120.0f}, {1200.0f, 560.0f}, {0.04f, 0.04f, 0.05f, 0.96f},
                       {0.70f, 0.62f, 0.40f, 1.0f});
    const bool merchant_ = m_Arena.GetOpenService() == Graveweight::ServiceKind::Merchant;
    DrawDebugText(renderer, {56.0f, 136.0f}, merchant_ ? "MERCHANT  (TIME FROZEN)" : "SMELTER  (TIME FROZEN)",
                  {0.95f, 0.86f, 0.45f, 1.0f}, 2);
    DrawDebugText(renderer, {56.0f, 168.0f}, "GOLD  " + FormatWhole(m_Arena.GetGold()) + " G",
                  {0.95f, 0.84f, 0.28f, 1.0f}, 1);
    if (merchant_) {
        const char* tabs_[] = {"BUY", "SELL", "BUYBACK"};
        DrawDebugText(renderer, {240.0f, 168.0f},
                      std::string(tabs_[0]) + "   " + tabs_[1] + "   " + tabs_[2] + "    TAB " +
                          tabs_[std::max(0, std::min(2, m_ServiceUi.Tab))],
                      {0.80f, 0.82f, 0.90f, 1.0f}, 1);
    } else {
        DrawDebugText(renderer, {240.0f, 168.0f}, m_ServiceUi.Tab == 1 ? "CLEANSE" : "SMELT",
                      {0.80f, 0.82f, 0.90f, 1.0f}, 1);
    }

    f32 y_ = 200.0f;
    int row_ = 0;
    auto drawRow_ = [&](const std::string& label, bool selected) {
        DrawDebugText(renderer, {56.0f, y_}, label,
                      selected ? Vec4{0.95f, 0.86f, 0.45f, 1.0f} : Vec4{0.85f, 0.85f, 0.80f, 1.0f}, 1);
        y_ += 18.0f;
        ++row_;
    };

    if (merchant_ && m_ServiceUi.Tab == 0) {
        for (const Graveweight::MerchantOffer& offer_ : m_Arena.GetMerchantStock().GetGenerated()) {
            std::string label_ = offer_.Available ? "" : "SOLD  ";
            if (offer_.Kind == Graveweight::MerchantOfferKind::Backpack)
                label_ += std::string(offer_.Pack.Name) + "  " + FormatWhole(offer_.Price) + " G";
            else
                label_ += FormatLootLine(offer_.Item) + "  " + FormatWhole(offer_.Price) + " G";
            drawRow_(label_, row_ == m_ServiceUi.Index);
        }
    } else if (merchant_ && m_ServiceUi.Tab == 2) {
        for (const Graveweight::MerchantOffer& offer_ : m_Arena.GetMerchantStock().GetBuyback()) {
            std::string label_ = offer_.Available ? "" : "SOLD  ";
            label_ += FormatLootLine(offer_.Item) + "  " + FormatWhole(offer_.Price) + " G";
            drawRow_(label_, row_ == m_ServiceUi.Index);
        }
    } else if (merchant_) {
        const Graveweight::Inventory& inventory_ = m_Arena.GetInventory();
        auto sellLabel_ = [&](Graveweight::ItemInstance item) {
            if (item.Empty() || Graveweight::InstanceIsBound(item))
                return;
            if (!(Graveweight::IsTreasure(item.Id) || Graveweight::UsesCraftsmanship(item.Id) ||
                  Graveweight::IsArtifact(item.Id)))
                return;
            const f32 payout_ = Graveweight::IsTreasure(item.Id)
                                    ? Graveweight::TreasureMerchantPayout(item, inventory_)
                                    : Graveweight::MerchantResalePayout(item);
            drawRow_(FormatLootLine(item) + "  SELL " + FormatWhole(payout_) + " G",
                     row_ == m_ServiceUi.Index);
        };
        sellLabel_(inventory_.GetPrimaryWeapon());
        sellLabel_(inventory_.GetSecondaryWeapon());
        sellLabel_(inventory_.GetEquipped(Graveweight::EquipSlot::Offhand));
        sellLabel_(inventory_.GetEquipped(Graveweight::EquipSlot::Armor));
        sellLabel_(inventory_.GetEquipped(Graveweight::EquipSlot::Artifact));
        for (Graveweight::ItemInstance item_ : inventory_.GetBackpack())
            sellLabel_(item_);
        for (Graveweight::ItemInstance item_ : inventory_.GetOtherCarried())
            sellLabel_(item_);
    } else if (m_ServiceUi.Tab == 1) {
        drawRow_(std::string("CLEANSE BOUND ARTIFACT  ") + FormatWhole(Graveweight::kCurseCleanseCost) +
                     " G",
                 true);
        if (m_Arena.GetInventory().HasBoundArtifactEquipped())
            DrawDebugText(renderer, {56.0f, y_ + 8.0f}, "EQUIPPED ARTIFACT STAYS ON AFTER CLEANSING",
                          {0.90f, 0.40f, 0.85f, 1.0f}, 1);
    } else {
        const Graveweight::Inventory& inventory_ = m_Arena.GetInventory();
        auto smeltLabel_ = [&](Graveweight::ItemInstance item) {
            if (!Graveweight::CanSmelt(item))
                return;
            drawRow_(FormatLootLine(item) + "  " + Graveweight::MaterialName(Graveweight::GetItem(item).Metal) +
                         "  SMELT " + FormatWhole(Graveweight::SmeltPayout(item)) + " G",
                     row_ == m_ServiceUi.Index);
        };
        smeltLabel_(inventory_.GetPrimaryWeapon());
        smeltLabel_(inventory_.GetSecondaryWeapon());
        smeltLabel_(inventory_.GetEquipped(Graveweight::EquipSlot::Offhand));
        smeltLabel_(inventory_.GetEquipped(Graveweight::EquipSlot::Armor));
        smeltLabel_(inventory_.GetEquipped(Graveweight::EquipSlot::Artifact));
        for (Graveweight::ItemInstance item_ : inventory_.GetBackpack())
            smeltLabel_(item_);
    }

    if (m_ServiceUi.ConfirmSpill)
        DrawDebugText(renderer, {56.0f, 640.0f}, "PACK OVERFLOW  PRESS ENTER AGAIN TO SPILL CONTENTS",
                      {0.95f, 0.42f, 0.32f, 1.0f}, 1);
    DrawDebugText(renderer, {56.0f, 656.0f},
                  "ARROWS SELECT   ENTER/A CONFIRM   ESC/B CLOSE   LEFT/RIGHT TAB",
                  {0.65f, 0.65f, 0.62f, 1.0f}, 1);
}

void GraveweightApp::SnapCameraToPlayer()
{
    SyncCameraToWorld();
    m_Camera.SetPosition(m_Arena.GetPlayer().m_Body.Position);
    m_Camera.Snap();
    m_LightAttackLatch = false;
    m_HeavyAttackLatch = false;
    m_ShowInventory = false;
    m_RunEpochSeen = m_Arena.GetRunEpoch();
}

Graveweight::RunUiInput GraveweightApp::ReadRunMenuInput()
{
    Emerald::Input& input_ = GetInput();
    const Emerald::Keyboard& keys_ = input_.GetKeyboard();
    const Emerald::Gamepads& pads_ = input_.GetGamepads();
    const f32 stickX_ = pads_.GetAxis(GamepadAxis::LeftX);
    const f32 stickY_ = pads_.GetAxis(GamepadAxis::LeftY);
    const bool stickUp_ = stickY_ <= -0.55f;
    const bool stickDown_ = stickY_ >= 0.55f;
    const bool stickLeft_ = stickX_ <= -0.55f;
    const bool stickRight_ = stickX_ >= 0.55f;

    Graveweight::RunUiDeviceEdges edges_{};
    edges_.KeyUp = keys_.WasKeyPressed(Key::Up) || keys_.WasKeyPressed(Key::W);
    edges_.KeyDown = keys_.WasKeyPressed(Key::Down) || keys_.WasKeyPressed(Key::S);
    edges_.KeyLeft = keys_.WasKeyPressed(Key::Left) || keys_.WasKeyPressed(Key::A);
    edges_.KeyRight = keys_.WasKeyPressed(Key::Right) || keys_.WasKeyPressed(Key::D);
    edges_.KeyConfirm = keys_.WasKeyPressed(Key::Enter);
    edges_.KeyCancel = keys_.WasKeyPressed(Key::Escape);
    edges_.PadUp = pads_.WasButtonPressed(GamepadButton::DPadUp);
    edges_.PadDown = pads_.WasButtonPressed(GamepadButton::DPadDown);
    edges_.PadLeft = pads_.WasButtonPressed(GamepadButton::DPadLeft);
    edges_.PadRight = pads_.WasButtonPressed(GamepadButton::DPadRight);
    edges_.PadConfirm = pads_.WasButtonPressed(GamepadButton::South);
    edges_.PadCancel = pads_.WasButtonPressed(GamepadButton::East) ||
                       pads_.WasButtonPressed(GamepadButton::Back);
    edges_.StickUp = stickUp_ && !m_RunStickUp;
    edges_.StickDown = stickDown_ && !m_RunStickDown;
    edges_.StickLeft = stickLeft_ && !m_RunStickLeft;
    edges_.StickRight = stickRight_ && !m_RunStickRight;
    m_RunStickUp = stickUp_;
    m_RunStickDown = stickDown_;
    m_RunStickLeft = stickLeft_;
    m_RunStickRight = stickRight_;
    return Graveweight::ReadRunUiInput(edges_);
}

void GraveweightApp::HandleDescentUi()
{
    const Graveweight::RunUiAction action_ =
        Graveweight::ApplyRunUiInput(m_DescentUi, ReadRunMenuInput(), Graveweight::RunUiMode::Descent);
    if (action_ == Graveweight::RunUiAction::Stay)
        m_Arena.CancelDescent();
    else if (action_ == Graveweight::RunUiAction::Descend && m_Arena.ConfirmDescend())
        SnapCameraToPlayer();
}

void GraveweightApp::HandleRunSummaryUi()
{
    const Graveweight::RunUiAction action_ =
        Graveweight::ApplyRunUiInput(m_SummaryUi, ReadRunMenuInput(), Graveweight::RunUiMode::Summary);
    if (action_ == Graveweight::RunUiAction::BeginNewRun) {
        m_Arena.BeginRun();
        m_HandlingSummary = false;
        SnapCameraToPlayer();
    }
}

void GraveweightApp::DrawDescentPanel(Emerald::Renderer2D& renderer)
{
    const std::vector<std::string> lines_ =
        Graveweight::FormatDescentLines(m_Arena.MakeDescentBrief());
    renderer.FillPanel({80.0f, 70.0f}, {1120.0f, 520.0f}, {0.04f, 0.04f, 0.05f, 0.96f},
                       {0.70f, 0.62f, 0.40f, 1.0f});
    f32 y_ = 88.0f;
    for (usize i_ = 0; i_ < lines_.size(); ++i_) {
        const bool action_ = i_ + 2 >= lines_.size();
        const bool selected_ = action_ && static_cast<int>(i_ + 2 - lines_.size()) == m_DescentUi.Index;
        const int scale_ = i_ == 0 ? 2 : 1;
        Vec4 color_{0.85f, 0.85f, 0.80f, 1.0f};
        if (i_ == 0)
            color_ = {0.95f, 0.86f, 0.45f, 1.0f};
        else if (selected_)
            color_ = {0.95f, 0.86f, 0.45f, 1.0f};
        else if (lines_[i_] == Graveweight::kDescentWarning)
            color_ = {0.90f, 0.45f, 0.32f, 1.0f};
        const std::string label_ = selected_ ? "> " + lines_[i_] : lines_[i_];
        DrawDebugText(renderer, {100.0f, y_}, label_, color_, scale_);
        y_ += scale_ == 2 ? 36.0f : 22.0f;
    }
    DrawDebugText(renderer, {100.0f, 560.0f},
                  "ARROWS / DPAD / STICK SELECT    ENTER / A CONFIRM    ESC / B STAY",
                  {0.65f, 0.65f, 0.62f, 1.0f}, 1);
}

void GraveweightApp::DrawRunSummary(Emerald::Renderer2D& renderer)
{
    const std::vector<std::string> lines_ =
        Graveweight::FormatRunSummaryLines(m_Arena.GetRunStatistics());
    const Emerald::Vec2i window_ = GetWindowSize();
    const f32 width_ = std::min(720.0f, static_cast<f32>(window_.x) - 48.0f);
    const Vec2 origin_{(static_cast<f32>(window_.x) - width_) * 0.5f, 48.0f};
    renderer.FillPanel(origin_, {width_, 560.0f}, {0.04f, 0.04f, 0.05f, 0.96f},
                       {0.70f, 0.62f, 0.40f, 1.0f});
    f32 y_ = origin_.y + 16.0f;
    for (usize i_ = 0; i_ < lines_.size(); ++i_) {
        const bool action_ = i_ + 1 == lines_.size();
        const bool selected_ = action_ && m_SummaryUi.Index == 0;
        const int scale_ = i_ == 0 ? 2 : 1;
        Vec4 color_{0.85f, 0.85f, 0.80f, 1.0f};
        if (i_ == 0 || i_ == 1 || selected_)
            color_ = {0.95f, 0.86f, 0.45f, 1.0f};
        const std::string label_ = selected_ ? "> " + lines_[i_] : lines_[i_];
        DrawDebugText(renderer, origin_ + Vec2(20.0f, y_ - origin_.y), label_, color_, scale_);
        y_ += scale_ == 2 ? 34.0f : 20.0f;
    }
}

void GraveweightApp::MakeSounds()
{
    auto tone_ = [](Wave shape, f32 seconds, f32 startHz, f32 endHz, f32 volume) {
        std::vector<f32> samples_ = Generate({.Shape = shape,
                                              .Seconds = seconds,
                                              .StartHz = startHz,
                                              .EndHz = endHz,
                                              .Volume = volume});
        ApplyDecay(samples_, seconds * 0.35f);
        return ToSound(samples_);
    };
    m_Swing = tone_(Wave::Saw, 0.08f, 420.0f, 180.0f, 0.35f);
    m_Hit = tone_(Wave::Square, 0.09f, 180.0f, 70.0f, 0.40f);
    m_Block = tone_(Wave::Triangle, 0.10f, 640.0f, 420.0f, 0.35f);
    m_Dodge = tone_(Wave::Sine, 0.10f, 520.0f, 260.0f, 0.30f);
    m_Loot = tone_(Wave::Square, 0.12f, 520.0f, 780.0f, 0.28f);
    m_Hurt = tone_(Wave::Noise, 0.12f, 240.0f, 80.0f, 0.30f);
}
