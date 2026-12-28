#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <Emerald/Emerald.h>

#include "BattleSession.h"
#include "BattlefieldDraw.h"

class NationUnbornApp final : public Emerald::Application {
public:
    struct LaunchOptions {
        NationUnborn::SessionLoadOptions Session;
        bool AutoStart = false;
        bool AutoComplete = false;
        bool RecordMetrics = false;
        std::filesystem::path MetricsPath;
        std::string ReplayOut;
        std::string Demo;
    };

    NationUnbornApp(const Emerald::ApplicationSpec& spec, LaunchOptions options);

protected:
    void OnStart() override;
    void OnUpdate(f32 deltaSeconds) override;
    void OnRender2D(Emerald::Renderer2D& renderer) override;
    void OnShutdown() override;

private:
    enum class Screen : unsigned char { Setup, Battle, Results };
    enum class TargetMode : unsigned char { None, Move, Fire, Charge };

    struct Layout {
        Emerald::PixelRect Top{};
        Emerald::PixelRect Left{};
        Emerald::PixelRect Right{};
        Emerald::PixelRect Battle{};
        Emerald::PixelRect Log{};
        Emerald::PixelRect Commit{};
    };

    void BindControls();
    void LoadFont();
    void LoadHexSprite();
    void ApplyUiStyle();
    [[nodiscard]] Layout MakeLayout() const;
    void FitCameraToMap();
    void HandleCamera(f32 dt);
    void HandleBattleInput();
    void HandleSetupUi();
    void HandleBattleUi();
    void HandleResultsUi();
    void DrawChrome(Emerald::Renderer2D& renderer);
    void DrawTopBar(Emerald::Renderer2D& renderer);
    void DrawBattleLog(Emerald::Renderer2D& renderer);
    void DrawSelectedMeters(Emerald::Renderer2D& renderer);
    void DrawSetup(Emerald::Renderer2D& renderer);
    void DrawResults(Emerald::Renderer2D& renderer);
    void IssueContextualOrder(NationUnborn::Hex hex);
    void IssueTargetedOrder(NationUnborn::Hex hex);
    void QueueSimpleOrder(NationUnborn::OrderKind kind);
    void QueueFormation();
    void TryCommit();
    void AdvanceResolution(f32 dt);
    void ApplyDemo();
    void RecordFrame(f32 dt);
    void WriteMetrics() const;
    [[nodiscard]] Emerald::Vec2 MousePixels();
    [[nodiscard]] NationUnborn::Hex PickHexAtMouse();
    void RefreshView();
    [[nodiscard]] const NationUnborn::OwnUnitView* SelectedOwn() const;
    [[nodiscard]] std::string ContentRoot() const;
    [[nodiscard]] std::string BrigadeName(NationUnborn::i32 brigadeId) const;
    [[nodiscard]] std::string UnitDisplayName(const NationUnborn::OwnUnitView& unit) const;

    LaunchOptions m_Options;
    NationUnborn::BattleSession m_Session;
    Screen m_Screen = Screen::Setup;
    TargetMode m_TargetMode = TargetMode::None;
    Emerald::Camera2D m_Camera{{1280.0f, 720.0f}};
    Emerald::Ui m_Ui;
    Emerald::Font m_Font;
    Emerald::Texture m_HexTexture;
    Emerald::Sprite m_HexSprite{};
    NationUnborn::BattlefieldViewOptions m_View{};
    i32 m_SelectedUnit = 0;
    i32 m_SelectedBrigade = 0;
    bool m_ConfirmUnset = false;
    bool m_Dragging = false;
    Emerald::Vec2 m_LastMouse{};
    f32 m_ResolveAccum = 0.0f;
    f32 m_TickSeconds = 0.08f;
    std::string m_Status;
    std::vector<f32> m_FrameMs;
    bool m_BattleStarted = false;
    NationUnborn::FactionView m_CachedView{};
    i32 m_LogScroll = 0;
    i32 m_ReportScroll = 0;
    Emerald::Vec2i m_LastWindow{};
};
