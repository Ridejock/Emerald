#include "DeadweightApp.h"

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
using Emerald::Aabb;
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

void DrawEntity(Emerald::Renderer2D& renderer, const Entity& entity, Vec4 body)
{
    if (!entity.m_Alive) {
        renderer.DrawCircle(entity.m_Body.Position, entity.m_Body.Radius, {0.35f, 0.35f, 0.38f, 1.0f},
                            16);
        return;
    }
    Vec4 color_ = body;
    if (entity.m_Combat.HitFlash > 0.0f)
        color_ = {1.0f, 1.0f, 1.0f, 1.0f};
    if (entity.m_Combat.Phase == ActionPhase::Stagger)
        color_ = {0.95f, 0.45f, 0.85f, 1.0f};
    if (entity.m_Combat.IFrames > 0.0f)
        color_ = {0.70f, 0.90f, 1.0f, 1.0f};

    renderer.FillRect(entity.m_Body.Position - Vec2(entity.m_Body.Radius, entity.m_Body.Radius),
                      {entity.m_Body.Radius * 2.0f, entity.m_Body.Radius * 2.0f}, color_);
    renderer.DrawCircle(entity.m_Body.Position, entity.m_Body.Radius + 1.0f, {0.05f, 0.05f, 0.06f, 1.0f},
                        18);
    const Vec2 tip_ = entity.m_Body.Position + entity.m_Body.Facing * (entity.m_Body.Radius + 10.0f);
    renderer.DrawLine(entity.m_Body.Position, tip_, {1.0f, 1.0f, 1.0f, 1.0f});

    if (entity.m_Combat.Phase == ActionPhase::Startup)
        renderer.DrawCircle(entity.m_Body.Position, entity.m_Body.Radius + 8.0f,
                            {1.0f, 0.85f, 0.25f, 1.0f}, 20);
    if (entity.m_Combat.Phase == ActionPhase::Active) {
        const f32 reach_ = entity.m_Combat.CurrentAttack.Reach;
        renderer.DrawCircle(entity.m_Body.Position + entity.m_Body.Facing * (reach_ * 0.55f), 10.0f,
                            {1.0f, 0.95f, 0.55f, 1.0f}, 14);
    }
    if (entity.m_Combat.Blocking || entity.m_Combat.Phase == ActionPhase::Brace) {
        renderer.DrawCircle(entity.m_Body.Position, entity.m_Body.Radius + 6.0f,
                            {0.45f, 0.75f, 1.0f, 1.0f}, 20);
    }
}

} // namespace

void DeadweightApp::OnStart()
{
    BindControls();
    MakeSounds();
    m_Camera.SetViewSize({kViewWidth, kViewHeight});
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
    input_.BindAction("Inventory", {GamepadButton::DPadDown, GamepadButton::RightShoulder});
    input_.BindAction("Pause", {Key::Escape});
    input_.BindAction("Pause", {GamepadButton::Start});

    // Prototype helpers kept off the locked keymap.
    input_.BindAction("Drop", {Key::G});
    input_.BindAction("Sword", {Key::Z});
    input_.BindAction("Shield", {Key::X});
    input_.BindAction("Armor", {Key::C});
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
            break;
        case Deadweight::SimEventKind::Block:
            GetAudio().Play(m_Block, {.Volume = 0.50f});
            break;
        case Deadweight::SimEventKind::Dodge:
        case Deadweight::SimEventKind::Brace:
            GetAudio().Play(m_Dodge, {.Volume = 0.40f});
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
            break;
        }
    }
    m_Arena.ClearEvents();
}

void DeadweightApp::DrawWorld(Emerald::Renderer2D& renderer)
{
    renderer.FillRect({0.0f, 0.0f}, {Deadweight::kArenaWidth, Deadweight::kArenaHeight},
                      {0.16f, 0.14f, 0.13f, 1.0f});

    for (i32 y_ = 0; y_ < 15; ++y_) {
        for (i32 x_ = 0; x_ < 25; ++x_) {
            const bool dark_ = ((x_ + y_) & 1) == 0;
            renderer.FillRect({static_cast<f32>(x_) * 32.0f, static_cast<f32>(y_) * 32.0f},
                              {32.0f, 32.0f},
                              dark_ ? Vec4{0.18f, 0.16f, 0.14f, 1.0f}
                                    : Vec4{0.20f, 0.18f, 0.16f, 1.0f});
        }
    }

    for (const Aabb& wall_ : Deadweight::ArenaWalls()) {
        renderer.FillRect(wall_.Min, wall_.Max - wall_.Min, {0.32f, 0.28f, 0.24f, 1.0f});
        renderer.DrawRect(wall_.Min, wall_.Max - wall_.Min, {0.55f, 0.48f, 0.38f, 1.0f});
    }

    const Vec2 chest_ = m_Arena.GetChestPosition();
    const Vec4 chestColor_ =
        m_Arena.IsChestClosed() ? Vec4{0.82f, 0.64f, 0.18f, 1.0f} : Vec4{0.40f, 0.32f, 0.16f, 1.0f};
    renderer.FillRect(chest_ - Vec2(14.0f, 10.0f), {28.0f, 20.0f}, chestColor_);
    renderer.DrawRect(chest_ - Vec2(14.0f, 10.0f), {28.0f, 20.0f}, {0.20f, 0.14f, 0.06f, 1.0f});
    DrawDebugText(renderer, chest_ + Vec2(-18.0f, -24.0f),
                  m_Arena.IsChestClosed() ? "CHEST" : "EMPTY", {0.95f, 0.86f, 0.45f, 1.0f}, 1);

    for (const Deadweight::GroundItem& item_ : m_Arena.GetGroundItems()) {
        if (!item_.Alive)
            continue;
        const bool treasure_ = Deadweight::IsTreasure(item_.Id);
        renderer.FillRect(item_.Position - Vec2(6.0f, 6.0f), {12.0f, 12.0f},
                          treasure_ ? Vec4{0.95f, 0.80f, 0.22f, 1.0f}
                                    : Vec4{0.70f, 0.72f, 0.78f, 1.0f});
        DrawDebugText(renderer, item_.Position + Vec2(-16.0f, 10.0f),
                      Deadweight::GetItem(item_.Id).Name, {0.90f, 0.90f, 0.85f, 1.0f}, 1);
    }

    for (const Deadweight::GroundPack& pack_ : m_Arena.GetGroundPacks()) {
        if (!pack_.Alive)
            continue;
        renderer.FillRect(pack_.Position - Vec2(8.0f, 7.0f), {16.0f, 14.0f},
                          {0.55f, 0.38f, 0.18f, 1.0f});
        renderer.DrawRect(pack_.Position - Vec2(8.0f, 7.0f), {16.0f, 14.0f},
                          {0.28f, 0.18f, 0.08f, 1.0f});
        DrawDebugText(renderer, pack_.Position + Vec2(-18.0f, 10.0f), pack_.Pack.Spec.Name,
                      {0.95f, 0.82f, 0.45f, 1.0f}, 1);
    }

    for (const Entity& enemy_ : m_Arena.GetEnemies()) {
        Vec4 color_ = {0.38f, 0.72f, 0.32f, 1.0f};
        if (enemy_.m_Kind == EntityKind::Skeleton)
            color_ = {0.82f, 0.82f, 0.78f, 1.0f};
        else if (enemy_.m_Kind == EntityKind::Rat)
            color_ = {0.62f, 0.48f, 0.32f, 1.0f};
        DrawEntity(renderer, enemy_, color_);
        if (enemy_.m_Alive) {
            renderer.DrawMeter(enemy_.m_Body.Position + Vec2(-12.0f, -enemy_.m_Body.Radius - 10.0f),
                               {24.0f, 4.0f}, enemy_.m_Health / enemy_.m_MaxHealth,
                               {0.85f, 0.25f, 0.22f, 1.0f});
            if (enemy_.m_Inventory.HasBackpack() || !enemy_.m_Inventory.GetOtherCarried().empty()) {
                DrawDebugText(renderer, enemy_.m_Body.Position + Vec2(-10.0f, enemy_.m_Body.Radius + 4.0f),
                              "BAG", {0.95f, 0.82f, 0.30f, 1.0f}, 1);
            }
        }
    }

    DrawEntity(renderer, m_Arena.GetPlayer(), {0.35f, 0.62f, 0.95f, 1.0f});

    for (const Deadweight::FloatingText& text_ : m_Arena.GetFloatingTexts())
        DrawDebugText(renderer, text_.Position, text_.Text, text_.Color, 1);
}

void DeadweightApp::DrawHud(Emerald::Renderer2D& renderer)
{
    const Entity& player_ = m_Arena.GetPlayer();
    const Deadweight::Inventory& inventory_ = m_Arena.GetInventory();
    const Deadweight::WeightStats stats_ = m_Arena.GetPlayerStats();
    const Emerald::Vec2i window_ = GetWindowSize();

    renderer.FillPanel({8.0f, 8.0f}, {520.0f, 140.0f}, {0.05f, 0.05f, 0.06f, 0.82f},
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

    const std::string draughtLine_ =
        "DRAUGHT x" + std::to_string(inventory_.Count(ItemId::Draught)) + "   ESC PAUSE   TAB PACK";
    DrawDebugText(renderer, {16.0f, 80.0f}, draughtLine_, {0.55f, 0.90f, 0.55f, 1.0f}, 1);
    DrawDebugText(renderer, {16.0f, 96.0f}, "WASD MOVE  MOUSE AIM  LMB LIGHT  RMB HEAVY  SPACE DODGE",
                  {0.70f, 0.70f, 0.68f, 1.0f}, 1);
    DrawDebugText(renderer, {16.0f, 110.0f}, "SHIFT BLOCK  E USE  Q DRAUGHT  F DROP PACK  TAB  ESC",
                  {0.70f, 0.70f, 0.68f, 1.0f}, 1);
    DrawDebugText(renderer, {16.0f, 124.0f}, "PAD LS/RS  RT LIGHT  LT HEAVY  A DODGE  Y BLOCK  X DRAUGHT",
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
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 112.0f), "TAB INVENTORY    ESC RESUME",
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
                      "BACK / LB DROP PACK    DPAD DOWN / RB INVENTORY    START PAUSE",
                      {0.75f, 0.75f, 0.72f, 1.0f}, 1);
        DrawDebugText(renderer, panel_ + Vec2(16.0f, 216.0f), "1/2/3 SCENARIOS    R RESET    Z/X/C GEAR",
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
