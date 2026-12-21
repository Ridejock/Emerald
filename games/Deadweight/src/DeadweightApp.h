#pragma once

#include <Emerald/Emerald.h>

#include "InputMap.h"
#include "Sim/Arena.h"

class DeadweightApp final : public Emerald::Application {
public:
    using Application::Application;

protected:
    void OnStart() override;
    void OnFixedUpdate(f32 dt) override;
    void OnUpdate(f32 deltaSeconds) override;
    void OnRender2D(Emerald::Renderer2D& renderer) override;

private:
    void BindControls();
    [[nodiscard]] Deadweight::PlayerCommand ReadCommand();
    void CaptureAttackEdges();
    void PlayEvents();
    void DrawWorld(Emerald::Renderer2D& renderer);
    void DrawHud(Emerald::Renderer2D& renderer);
    void MakeSounds();

    Deadweight::Arena m_Arena;
    Emerald::Camera2D m_Camera{{kViewWidth, kViewHeight}};
    bool m_ShowInventory = false;
    bool m_Paused = false;
    bool m_RanFixedStep = false;
    bool m_LightAttackLatch = false;
    bool m_HeavyAttackLatch = false;
    bool m_LightAttackHeld = false;
    bool m_HeavyAttackHeld = false;
    Deadweight::AimDevice m_AimDevice = Deadweight::AimDevice::Move;
    Emerald::Sound m_Swing;
    Emerald::Sound m_Hit;
    Emerald::Sound m_Block;
    Emerald::Sound m_Dodge;
    Emerald::Sound m_Loot;
    Emerald::Sound m_Hurt;

    static constexpr f32 kViewWidth = 800.0f;
    static constexpr f32 kViewHeight = 480.0f;
};
