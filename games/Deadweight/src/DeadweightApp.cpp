#include "DeadweightApp.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "InputMap.h"

namespace {

using Deadweight::ActionPhase;
using Deadweight::Arena;
using Deadweight::Entity;
using Deadweight::EntityKind;
using Deadweight::EquipSlot;
using Deadweight::ItemId;
using Deadweight::TierName;
using Deadweight::WeightTier;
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
#ifdef DEADWEIGHT_SOURCE_ASSETS
    candidates_.push_back(fs::path(DEADWEIGHT_SOURCE_ASSETS) / "phase0");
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

const char* PackSprite(Deadweight::BackpackKind kind)
{
    switch (kind) {
    case Deadweight::BackpackKind::Pouch:
        return "backpacks/backpack_pouch.png";
    case Deadweight::BackpackKind::Leather:
        return "backpacks/backpack_leather.png";
    case Deadweight::BackpackKind::Ironbound:
        return "backpacks/backpack_ironbound.png";
    case Deadweight::BackpackKind::Expedition:
        return "backpacks/backpack_expedition.png";
    case Deadweight::BackpackKind::Enchanted:
        return "backpacks/backpack_leather.png";
    }
    return "backpacks/backpack_pouch.png";
}

} // namespace

void DeadweightApp::OnStart()
{
    BindControls();
    MakeSounds();
    LoadArt();
    m_Camera.SetViewSize({kViewWidth, kViewHeight});
    m_Camera.SetZoom(1.0f);
    m_Camera.SetPixelSnap(true);
    m_Camera.SetBounds({{0.0f, 0.0f}, {Deadweight::kArenaWidth, Deadweight::kArenaHeight}});
    m_Camera.SetPosition({Deadweight::kArenaWidth * 0.5f, Deadweight::kArenaHeight * 0.5f});
    m_Camera.Snap();
}

void DeadweightApp::BindControls()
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
    input_.BindAction("SwapWeapon", {Deadweight::kQuickSwapKey});
    input_.BindAction("SwapWeapon", {Deadweight::kQuickSwapButton});

    // Prototype helpers kept off the locked keymap. R and 1-3 stay arena debug controls.
    input_.BindAction("Drop", {Key::G});
    input_.BindAction("Sword", {Key::Z});
    input_.BindAction("Shield", {Key::X});
    input_.BindAction("Armor", {Key::V});
    input_.BindAction("LightScenario", {Key::Num1, Key::F1});
    input_.BindAction("HeavyScenario", {Key::Num2, Key::F2});
    input_.BindAction("OverloadedScenario", {Key::Num3, Key::F3});
    input_.BindAction("Reset", {Key::R});
    input_.BindAction("Quit", {Key::Enter});
}

Deadweight::PlayerCommand DeadweightApp::ReadCommand()
{
    const Emerald::Vec2i window_ = GetWindowSize();
    m_Camera.SetTargetSize(Vec2(window_));
    return Deadweight::ReadPlayerCommand(GetInput(), m_Camera, m_Arena.GetPlayer().m_Body.Position,
                                         m_Arena.GetPlayer().m_Body.Facing, Vec2(window_), m_AimDevice);
}

void DeadweightApp::CaptureAttackEdges()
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

void DeadweightApp::OnFixedUpdate(f32 dt)
{
    if (m_Paused)
        return;
    CaptureAttackEdges();
    Deadweight::PlayerCommand command_ = ReadCommand();
    command_.LightAttack = command_.LightAttack || m_LightAttackLatch;
    command_.HeavyAttack = command_.HeavyAttack || m_HeavyAttackLatch;
    m_LightAttackLatch = false;
    m_HeavyAttackLatch = false;
    m_RanFixedStep = true;
    m_Arena.Step(dt, command_);
    PlayEvents();
    UpdateFx(dt);
    m_DustCooldown = std::max(0.0f, m_DustCooldown - dt);
    for (const Entity& enemy_ : m_Arena.GetEnemies()) {
        const bool carrying_ = enemy_.m_Inventory.HasBackpack() || !enemy_.m_Inventory.GetOtherCarried().empty();
        if (enemy_.m_Alive && carrying_ && Emerald::Length(enemy_.m_Body.Velocity) > 20.0f &&
            m_DustCooldown <= 0.0f) {
            SpawnFx(Deadweight::SimEventKind::Dodge, enemy_.m_Body.Position, 0.0f);
            m_DustCooldown = 0.18f;
        }
    }
    m_Camera.Follow(m_Arena.GetPlayer().m_Body.Position, dt);
    if (m_Arena.GetShake() > 0.0f)
        m_Camera.AddTrauma(m_Arena.GetShake() * dt * 8.0f);
    m_Camera.Update(dt);
}

void DeadweightApp::OnUpdate(f32 /*deltaSeconds*/)
{
    // Frames with no fixed step still see the click here. Keep it until the next sim tick.
    if (!m_Paused && !m_RanFixedStep)
        CaptureAttackEdges();
    m_RanFixedStep = false;

    if (GetInput().WasActionPressed("Pause"))
        m_Paused = !m_Paused;
    if (m_Paused && GetInput().WasActionPressed("Quit"))
        Quit();
    if (!m_Paused && GetInput().WasActionPressed("Inventory"))
        m_ShowInventory = !m_ShowInventory;
}

void DeadweightApp::OnRender2D(Emerald::Renderer2D& renderer)
{
    const Emerald::Vec2i window_ = GetWindowSize();
    m_Camera.SetTargetSize(Vec2(window_));
    m_Camera.SetRenderAlpha(GetRenderAlpha());

    renderer.Begin(m_Camera);
    DrawWorld(renderer);
    renderer.End();

    renderer.Begin(Mat4::OrthoPixelSpace(static_cast<f32>(window_.x), static_cast<f32>(window_.y)));
    DrawHud(renderer);
    renderer.End();
}

void DeadweightApp::PlayEvents()
{
    for (const Deadweight::SimEvent& event_ : m_Arena.GetEvents()) {
        switch (event_.Kind) {
        case Deadweight::SimEventKind::Swing:
            GetAudio().Play(m_Swing, {.Volume = 0.35f});
            break;
        case Deadweight::SimEventKind::Hit:
            GetAudio().Play(m_Hit, {.Volume = 0.55f});
            SpawnFx(event_.Kind, event_.Position, event_.Amount);
            break;
        case Deadweight::SimEventKind::Block:
            GetAudio().Play(m_Block, {.Volume = 0.50f});
            SpawnFx(Deadweight::SimEventKind::Stagger, event_.Position, event_.Amount);
            break;
        case Deadweight::SimEventKind::Dodge:
        case Deadweight::SimEventKind::Brace:
            GetAudio().Play(m_Dodge, {.Volume = 0.40f});
            SpawnFx(event_.Kind, event_.Position, event_.Amount);
            break;
        case Deadweight::SimEventKind::Loot:
        case Deadweight::SimEventKind::Drop:
        case Deadweight::SimEventKind::Pickup:
            GetAudio().Play(m_Loot, {.Volume = 0.45f});
            break;
        case Deadweight::SimEventKind::Hurt:
        case Deadweight::SimEventKind::Death:
        case Deadweight::SimEventKind::Stagger:
            GetAudio().Play(m_Hurt, {.Volume = 0.50f});
            SpawnFx(event_.Kind, event_.Position, event_.Amount);
            break;
        }
    }
    m_Arena.ClearEvents();
}

void DeadweightApp::LoadArt()
{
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

const Emerald::Texture* DeadweightApp::FindSprite(const std::string& path)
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

void DeadweightApp::DrawSpriteOrFallback(Emerald::Renderer2D& renderer, const std::string& path,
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

void DeadweightApp::SpawnFx(Deadweight::SimEventKind kind, Vec2 position, f32 amount)
{
    FxBurst burst_{};
    burst_.Position = position;
    burst_.Life = 0.28f;
    switch (kind) {
    case Deadweight::SimEventKind::Hit:
    case Deadweight::SimEventKind::Hurt:
        burst_.Sprite = "fx/fx_hit_spark.png";
        m_Fx.push_back(burst_);
        burst_.Sprite = amount >= 12.0f ? "fx/fx_blood_burst_heavy.png" : "fx/fx_blood_burst_small.png";
        m_Fx.push_back(burst_);
        break;
    case Deadweight::SimEventKind::Death:
        burst_.Sprite = "fx/fx_blood_burst_heavy.png";
        m_Fx.push_back(burst_);
        burst_.Sprite = "fx/fx_shockwave_ring.png";
        burst_.Life = 0.36f;
        m_Fx.push_back(burst_);
        break;
    case Deadweight::SimEventKind::Stagger:
        burst_.Sprite = "fx/fx_hit_spark.png";
        m_Fx.push_back(burst_);
        if (amount >= 2.0f) {
            burst_.Sprite = "fx/fx_shockwave_ring.png";
            burst_.Life = 0.32f;
            m_Fx.push_back(burst_);
        }
        break;
    case Deadweight::SimEventKind::Brace:
        burst_.Sprite = "fx/fx_shockwave_ring.png";
        burst_.Life = 0.32f;
        m_Fx.push_back(burst_);
        break;
    case Deadweight::SimEventKind::Dodge:
        burst_.Sprite = "fx/fx_dust_puff.png";
        m_Fx.push_back(burst_);
        break;
    default:
        break;
    }
}

void DeadweightApp::UpdateFx(f32 dt)
{
    for (FxBurst& burst_ : m_Fx)
        burst_.Life -= dt;
    m_Fx.erase(std::remove_if(m_Fx.begin(), m_Fx.end(),
                              [](const FxBurst& burst) { return burst.Life <= 0.0f; }),
               m_Fx.end());
}

void DeadweightApp::DrawWorld(Emerald::Renderer2D& renderer)
{
    renderer.FillRect({0.0f, 0.0f}, {Deadweight::kArenaWidth, Deadweight::kArenaHeight},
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
    drawTile_("tiles/wall_corner_tr.png", {Deadweight::kArenaWidth - 32.0f, 0.0f});
    for (i32 x_ = 1; x_ < 24; ++x_) {
        const char* wall_ = (x_ % 4) == 0 ? "tiles/wall_stone_moss.png" : "tiles/wall_stone_clean.png";
        drawTile_(wall_, {static_cast<f32>(x_) * 32.0f, 0.0f});
    }
    for (i32 y_ = 1; y_ < 14; ++y_) {
        drawTile_("tiles/wall_side_left.png", {0.0f, static_cast<f32>(y_) * 32.0f});
        drawTile_("tiles/wall_side_right.png",
                  {Deadweight::kArenaWidth - 32.0f, static_cast<f32>(y_) * 32.0f});
    }
    drawTile_("tiles/wall_corner_bl.png", {0.0f, Deadweight::kArenaHeight - 32.0f});
    drawTile_("tiles/wall_corner_br.png",
              {Deadweight::kArenaWidth - 32.0f, Deadweight::kArenaHeight - 32.0f});
    for (i32 x_ = 1; x_ < 24; ++x_)
        drawTile_("tiles/wall_bottom.png",
                  {static_cast<f32>(x_) * 32.0f, Deadweight::kArenaHeight - 32.0f});

    const Vec2 decals_[] = {{210.0f, 300.0f}, {360.0f, 250.0f}, {500.0f, 280.0f}, {640.0f, 340.0f}};
    const char* decalSprites_[] = {"props/decal_blood_small.png", "props/decal_blood_medium.png",
                                   "props/decal_blood_large.png", "props/decal_blood_small.png"};
    for (int i_ = 0; i_ < 4; ++i_)
        DrawSpriteOrFallback(renderer, decalSprites_[i_], decals_[i_], {0.5f, 0.5f},
                             {0.45f, 0.12f, 0.12f, 1.0f});

    struct SortedDraw {
        f32 Y = 0.0f;
        int Kind = 0; // 0 prop, 1 item, 2 pack, 3 enemy, 4 player
        usize Index = 0;
        Vec2 Position{};
    };
    std::vector<SortedDraw> draws_;
    draws_.push_back({168.0f, 0, 0, {168.0f, 168.0f}});
    draws_.push_back({168.0f, 0, 1, {632.0f, 168.0f}});
    draws_.push_back({78.0f, 0, 2, {280.0f, 78.0f}});
    draws_.push_back({78.0f, 0, 3, {520.0f, 78.0f}});
    draws_.push_back({m_Arena.GetChestPosition().y + 12.0f, 0, 4, m_Arena.GetChestPosition()});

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
        } else if (draw_.Kind == 1) {
            const Deadweight::GroundItem& item_ = items_[draw_.Index];
            const char* sprite_ = ItemSprite(item_.Id);
            const Vec4 itemFallback_ = item_.Id == ItemId::HeavyArmor
                                           ? Vec4{0.42f, 0.40f, 0.38f, 1.0f}
                                           : (Deadweight::IsTreasure(item_.Id)
                                                  ? Vec4{0.95f, 0.80f, 0.22f, 1.0f}
                                                  : Vec4{0.70f, 0.72f, 0.78f, 1.0f});
            DrawSpriteOrFallback(renderer, sprite_, item_.Position, {0.5f, 0.5f}, itemFallback_);
        } else if (draw_.Kind == 2) {
            const Deadweight::GroundPack& pack_ = packs_[draw_.Index];
            const bool enchanted_ = pack_.Pack.Spec.m_Enchanted ||
                                    pack_.Pack.Spec.Kind == Deadweight::BackpackKind::Enchanted;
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
            if (entity_.m_Combat.Phase == ActionPhase::Stagger)
                tint_ = {1.0f, 0.92f, 0.35f, tint_.w};
            else if (entity_.m_Combat.HitFlash > 0.0f)
                tint_ = {1.0f, 0.85f, 0.85f, tint_.w};
            if (entity_.m_Kind == EntityKind::Player) {
                const Deadweight::ArmorTier tier_ = entity_.m_Inventory.GetArmorTier();
                if (tier_ == Deadweight::ArmorTier::Light)
                    tint_ = {0.82f, 0.92f, 1.0f, tint_.w};
                else if (tier_ == Deadweight::ArmorTier::Medium)
                    tint_ = {0.90f, 0.88f, 0.78f, tint_.w};
                else if (tier_ == Deadweight::ArmorTier::Heavy)
                    tint_ = {0.78f, 0.80f, 0.86f, tint_.w};
            }
            DrawSpriteOrFallback(renderer, sprite_, entity_.m_Body.Position, {0.5f, 47.0f / 48.0f},
                                 fallback_, face_.FlipX, 0.0f, tint_);
            if (entity_.m_Alive && entity_.m_Combat.Phase == ActionPhase::Active) {
                const bool heavy_ = entity_.m_Combat.CurrentAttack.Heavy;
                const bool thrust_ =
                    entity_.m_Combat.CurrentAttack.Shape == Deadweight::AttackShape::ThrustCapsule;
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
        }
    }

    for (const FxBurst& burst_ : m_Fx) {
        const f32 fade_ = std::clamp(burst_.Life / 0.28f, 0.0f, 1.0f);
        DrawSpriteOrFallback(renderer, burst_.Sprite, burst_.Position, {0.5f, 0.5f},
                             {1.0f, 0.8f, 0.4f, fade_}, false, burst_.Rotation,
                             {1.0f, 1.0f, 1.0f, fade_});
    }

    for (const Deadweight::FloatingText& text_ : m_Arena.GetFloatingTexts())
        DrawDebugText(renderer, text_.Position, text_.Text, text_.Color, 1);
}

void DeadweightApp::DrawHud(Emerald::Renderer2D& renderer)
{
    const Entity& player_ = m_Arena.GetPlayer();
    const Deadweight::Inventory& inventory_ = m_Arena.GetInventory();
    const Deadweight::WeightStats stats_ = m_Arena.GetPlayerStats();
    const Emerald::Vec2i window_ = GetWindowSize();

    renderer.FillPanel({8.0f, 8.0f}, {620.0f, 168.0f}, {0.05f, 0.05f, 0.06f, 0.82f},
                       {0.45f, 0.40f, 0.32f, 1.0f});
    DrawDebugText(renderer, {16.0f, 14.0f}, "HEALTH", {0.90f, 0.45f, 0.40f, 1.0f}, 1);
    renderer.DrawMeter({80.0f, 14.0f}, {200.0f, 10.0f}, player_.m_Health / player_.m_MaxHealth,
                       {0.85f, 0.22f, 0.20f, 1.0f});
    const bool exhausted_ = player_.IsExhausted();
    DrawDebugText(renderer, {16.0f, 30.0f}, exhausted_ ? "EXHAUSTED" : "STAMINA",
                  exhausted_ ? Vec4{0.90f, 0.62f, 0.28f, 1.0f} : Vec4{0.45f, 0.80f, 0.40f, 1.0f}, 1);
    renderer.DrawMeter({80.0f, 30.0f}, {200.0f, 10.0f}, player_.m_Stamina / player_.m_MaxStamina,
                       exhausted_ ? Vec4{0.78f, 0.48f, 0.22f, 1.0f} : Vec4{0.35f, 0.80f, 0.38f, 1.0f});

    const std::string weightLine_ =
        "WEIGHT " + std::to_string(static_cast<int>(m_Arena.GetPlayerWeight() + 0.5f)) + " / " +
        std::to_string(static_cast<int>(player_.m_Weight.Capacity + 0.5f)) + "  " +
        std::to_string(static_cast<int>(stats_.LoadPercent + 0.5f)) + "%  " + TierName(stats_.Tier);
    DrawDebugText(renderer, {16.0f, 48.0f}, weightLine_, TierColor(stats_.Tier), 1);
    const std::string partsLine_ =
        "We " + std::to_string(static_cast<int>(player_.m_Weight.EquippedWeight + 0.5f)) + "  Wb " +
        std::to_string(static_cast<int>(player_.m_Weight.BackpackWeight + 0.5f)) + "  Wc " +
        std::to_string(static_cast<int>(player_.m_Weight.OtherCarriedWeight + 0.5f));
    DrawDebugText(renderer, {300.0f, 48.0f}, partsLine_, {0.75f, 0.75f, 0.70f, 1.0f}, 1);

    const std::string gearLine_ =
        std::string("GEAR  ") + Deadweight::GetItem(inventory_.GetEquipped(EquipSlot::Weapon)).Name +
        "  " + Deadweight::GetItem(inventory_.GetEquipped(EquipSlot::Offhand)).Name + "  " +
        Deadweight::GetItem(inventory_.GetEquipped(EquipSlot::Armor)).Name;
    DrawDebugText(renderer, {16.0f, 64.0f}, gearLine_, {0.85f, 0.85f, 0.80f, 1.0f}, 1);

    const std::string armorLine_ =
        std::string("ARMOR ") + Deadweight::ArmorTierName(inventory_.GetArmorTier());
    DrawDebugText(renderer, {300.0f, 64.0f}, armorLine_, {0.80f, 0.82f, 0.90f, 1.0f}, 1);

    const bool swapping_ = player_.m_Combat.Phase == ActionPhase::Swap;
    const std::string slotLine_ =
        std::string("P ") + Deadweight::GetItem(inventory_.GetPrimaryWeapon()).Name + "   S " +
        Deadweight::GetItem(inventory_.GetSecondaryWeapon()).Name +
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
    DrawDebugText(renderer, {16.0f, 112.0f}, "WASD MOVE  MOUSE AIM  LMB LIGHT  RMB HEAVY  SPACE DODGE",
                  {0.70f, 0.70f, 0.68f, 1.0f}, 1);
    DrawDebugText(renderer, {16.0f, 128.0f}, "SHIFT BLOCK  E USE  Q DRAUGHT  F DROP PACK  C SWAP",
                  {0.70f, 0.70f, 0.68f, 1.0f}, 1);
    DrawDebugText(renderer, {16.0f, 144.0f}, "PAD LS/RS  RT LIGHT  LT HEAVY  A DODGE  Y BLOCK  RB SWAP",
                  {0.70f, 0.70f, 0.68f, 1.0f}, 1);

    if (m_ShowInventory) {
        renderer.FillPanel({8.0f, 148.0f}, {280.0f, 150.0f}, {0.05f, 0.05f, 0.06f, 0.88f},
                           {0.45f, 0.40f, 0.32f, 1.0f});
        DrawDebugText(renderer, {16.0f, 156.0f},
                      inventory_.HasBackpack() ? inventory_.GetBackpackSpec().Name : "NO PACK",
                      {0.95f, 0.86f, 0.45f, 1.0f}, 1);
        f32 y_ = 172.0f;
        if (!inventory_.HasBackpack()) {
            DrawDebugText(renderer, {16.0f, y_}, "PACK DROPPED  E TO RECOVER",
                          {0.60f, 0.60f, 0.58f, 1.0f}, 1);
            y_ += 14.0f;
        } else if (inventory_.GetBackpack().empty()) {
            DrawDebugText(renderer, {16.0f, y_}, "(EMPTY)", {0.60f, 0.60f, 0.58f, 1.0f}, 1);
            y_ += 14.0f;
        } else {
            for (ItemId item_ : inventory_.GetBackpack()) {
                const std::string line_ =
                    std::string(Deadweight::GetItem(item_).Name) + "  " +
                    std::to_string(static_cast<int>(Deadweight::GetItem(item_).Weight)) + "W";
                DrawDebugText(renderer, {16.0f, y_}, line_, {0.88f, 0.88f, 0.82f, 1.0f}, 1);
                y_ += 14.0f;
            }
        }
        for (ItemId item_ : inventory_.GetOtherCarried()) {
            const std::string line_ =
                std::string("LOOSE ") + Deadweight::GetItem(item_).Name + "  " +
                std::to_string(static_cast<int>(Deadweight::GetItem(item_).Weight)) + "W";
            DrawDebugText(renderer, {16.0f, y_}, line_, {0.80f, 0.78f, 0.55f, 1.0f}, 1);
            y_ += 14.0f;
        }
    }

    if (m_Arena.IsPlayerDead()) {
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
                      "C / RB SWAP    1/2/3 SCENARIOS    R RESET    Z/X/V GEAR",
                      {0.60f, 0.60f, 0.58f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 240.0f), "ESC RESUME     ENTER QUIT",
                      {0.95f, 0.86f, 0.45f, 1.0f}, 1);
    }
}

void DeadweightApp::MakeSounds()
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
