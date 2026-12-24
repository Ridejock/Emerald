#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

#include <Emerald/Emerald.h>

#include "Anim/KnightAnim.h"
#include "InputMap.h"
#include "RunUi.h"
#include "ServiceUi.h"
#include "Sim/Arena.h"

class GraveweightApp final : public Emerald::Application {
public:
    using Application::Application;

protected:
    void OnStart() override;
    void OnFixedUpdate(f32 dt) override;
    void OnUpdate(f32 deltaSeconds) override;
    void OnRender2D(Emerald::Renderer2D& renderer) override;

private:
    void BindControls();
    [[nodiscard]] Graveweight::PlayerCommand ReadCommand();
    void CaptureAttackEdges();
    void PlayEvents();
    void DrawWorld(Emerald::Renderer2D& renderer);
    void DrawDungeon(Emerald::Renderer2D& renderer);
    void DrawHud(Emerald::Renderer2D& renderer);
    void DrawMinimap(Emerald::Renderer2D& renderer);
    void DrawAiInspector(Emerald::Renderer2D& renderer);
    void DrawPerceptionDebug(Emerald::Renderer2D& renderer);
    void CycleAiInspector(int delta);
    void SyncCameraToWorld();
    void HandleInventoryUi();
    void DrawInventoryPanel(Emerald::Renderer2D& renderer);
    void HandleServiceUi();
    [[nodiscard]] int CountServiceRows() const;
    void CloseServiceMenu();
    void DrawServicePanel(Emerald::Renderer2D& renderer);
    [[nodiscard]] Graveweight::RunUiInput ReadRunMenuInput();
    void HandleDescentUi();
    void HandleRunSummaryUi();
    void DrawDescentPanel(Emerald::Renderer2D& renderer);
    void DrawRunSummary(Emerald::Renderer2D& renderer);
    void SnapCameraToPlayer();
    void DrawSanctuaryServices(Emerald::Renderer2D& renderer);
    void RebuildInventoryRows();
    [[nodiscard]] Graveweight::ItemInstance SelectedInventoryItem() const;
    void DrawGroundInspect(Emerald::Renderer2D& renderer);
    void DrawSacrificePreview(Emerald::Renderer2D& renderer, Graveweight::ItemInstance item,
                              bool pickup);
    void ConfirmInventorySelection();
    void MakeSounds();
    void LoadArt();
    void SpawnFx(Graveweight::SimEventKind kind, Emerald::Vec2 position, f32 amount);
    void UpdateFx(f32 dt);
    [[nodiscard]] const Emerald::Texture* FindSprite(const std::string& path);
    [[nodiscard]] const Emerald::Texture* FindLocalSprite(const std::string& fileName);
    void LoadLocalAnims();
    void UpdateKnightAnim(f32 dt);
    [[nodiscard]] Graveweight::KnightAnimInput MakeKnightAnimInput() const;
    void DrawKnight(Emerald::Renderer2D& renderer, const Graveweight::Entity& entity, Emerald::Vec4 tint);
    void DrawAttachedSprite(Emerald::Renderer2D& renderer, const Emerald::Texture* texture,
                            Emerald::Vec2 feet, Emerald::Vec2 offset, bool flipX, Emerald::Vec4 tint,
                            Emerald::Vec4 fallback);
    void DrawSpriteOrFallback(Emerald::Renderer2D& renderer, const std::string& path,
                              Emerald::Vec2 position, Emerald::Vec2 origin, Emerald::Vec4 fallback,
                              bool flipX = false, f32 rotation = 0.0f,
                              Emerald::Vec4 tint = {1.0f, 1.0f, 1.0f, 1.0f},
                              Emerald::Vec2 scale = {1.0f, 1.0f});

    Graveweight::Arena m_Arena;
    Emerald::Camera2D m_Camera{{kViewWidth, kViewHeight}};
    bool m_ShowInventory = false;
    bool m_Paused = false;
    Graveweight::ServiceUiState m_ServiceUi{};
    Graveweight::RunUiState m_DescentUi{};
    Graveweight::RunUiState m_SummaryUi{};
    bool m_HandlingDescent = false;
    bool m_HandlingSummary = false;
    bool m_RunStickUp = false;
    bool m_RunStickDown = false;
    bool m_RunStickLeft = false;
    bool m_RunStickRight = false;
    u32 m_RunEpochSeen = 0;
    bool m_ServiceStickUp = false;
    bool m_ServiceStickDown = false;
    bool m_ServiceStickLeft = false;
    bool m_ServiceStickRight = false;
    int m_SuppressGameplayFrames = 0;
    bool m_RevealMinimapRoles = false;
    bool m_ShowAiInspector = false;
    bool m_ShowPerceptionDebug = false;
    int m_AiInspectorIndex = 0;
    int m_InventoryIndex = 0;
    int m_InventoryAction = 0;
    std::vector<Graveweight::ItemInstance> m_InventoryRows;
    std::vector<int> m_InventoryRowSlots;
    bool m_RanFixedStep = false;
    bool m_LightAttackLatch = false;
    bool m_HeavyAttackLatch = false;
    bool m_LightAttackHeld = false;
    bool m_HeavyAttackHeld = false;
    Graveweight::AimDevice m_AimDevice = Graveweight::AimDevice::Move;
    Emerald::Sound m_Swing;
    Emerald::Sound m_Hit;
    Emerald::Sound m_Block;
    Emerald::Sound m_Dodge;
    Emerald::Sound m_Loot;
    Emerald::Sound m_Hurt;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_Sprites;
    std::unordered_map<std::string, Emerald::AssetHandle<Emerald::Texture>> m_LocalSprites;
    std::filesystem::path m_LocalAnimDir;
    Graveweight::KnightPose m_KnightPose{};
    f32 m_KnightClipTime = 0.0f;
    f32 m_PackAnimTime = 0.0f;
    bool m_PackDropping = false;
    bool m_PackPickingUp = false;
    bool m_HadBackpack = true;
    bool m_KnightWasAlive = true;
    Graveweight::ActionPhase m_KnightPhaseSeen = Graveweight::ActionPhase::Idle;
    struct FxBurst {
        std::string Sprite;
        Emerald::Vec2 Position{};
        f32 Life = 0.0f;
        f32 Rotation = 0.0f;
    };
    std::vector<FxBurst> m_Fx;
    f32 m_DustCooldown = 0.0f;

    static constexpr f32 kViewWidth = 640.0f;
    static constexpr f32 kViewHeight = 360.0f;
};
