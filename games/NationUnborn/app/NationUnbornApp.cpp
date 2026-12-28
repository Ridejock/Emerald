#include "NationUnbornApp.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>

#include "NationUnborn/Hash.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Movement.h"

using namespace Emerald;
using namespace NationUnborn;

namespace {

constexpr f32 kMinZoom = 0.28f;
constexpr f32 kMaxZoom = 2.8f;

const char* FacingName(i32 facing)
{
    switch (WrapFacing(facing)) {
    case 0:
        return "east";
    case 1:
        return "northeast";
    case 2:
        return "northwest";
    case 3:
        return "west";
    case 4:
        return "southwest";
    case 5:
        return "southeast";
    default:
        return "unknown";
    }
}

Vec4 HudText()
{
    return {0.90f, 0.93f, 0.88f, 1.0f};
}

} // namespace

NationUnbornApp::NationUnbornApp(const ApplicationSpec& spec, LaunchOptions options)
    : Application(spec), m_Options(std::move(options))
{
}

void NationUnbornApp::OnStart()
{
    BindControls();
    LoadFont();
    LoadHexSprite();
    ApplyUiStyle();
    m_Camera.SetViewSize({1280.0f, 720.0f});
    if (m_Options.AutoStart || m_Options.AutoComplete || !m_Options.Demo.empty()) {
        std::string error_;
        if (!m_Session.Load(m_Options.Session, error_)) {
            m_Status = error_;
            return;
        }
        m_Screen = Screen::Battle;
        m_BattleStarted = true;
        FitCameraToMap();
        RefreshView();
        if (m_Options.AutoComplete) {
            if (!m_Session.RunDelegatedToEnd(error_))
                m_Status = error_;
            else {
                m_Status = "Battle finished";
                m_Screen = Screen::Results;
            }
            if (!m_Options.ReplayOut.empty()) {
                std::string saveError_;
                if (!m_Session.SaveReplay(m_Options.ReplayOut, saveError_))
                    m_Status = saveError_;
            }
        } else if (!m_Options.Demo.empty()) {
            ApplyDemo();
        }
    }
}

void NationUnbornApp::OnUpdate(f32 deltaSeconds)
{
    RecordFrame(deltaSeconds);
    const Vec2i pixels_ = GetWindowSizeInPixels();
    if (pixels_.x != m_LastWindow.x || pixels_.y != m_LastWindow.y) {
        m_LastWindow = pixels_;
        if (m_BattleStarted)
            FitCameraToMap();
    }

    const Vec2 mouse_ = MousePixels();
    UiInput input_ = ReadUiInput(GetInput(), mouse_);
    input_.Mouse = mouse_;
    m_Ui.Begin(input_, deltaSeconds);

    if (m_Screen == Screen::Setup)
        HandleSetupUi();
    else if (m_Screen == Screen::Battle)
        HandleBattleUi();
    else if (m_Screen == Screen::Results)
        HandleResultsUi();

    m_Ui.End();

    if ((m_Screen == Screen::Battle || m_Screen == Screen::Results) && m_Session.IsLoaded()) {
        HandleCamera(deltaSeconds);
        if (m_Screen == Screen::Battle && !m_Ui.IsPointerOver(mouse_))
            HandleBattleInput();
        AdvanceResolution(deltaSeconds);
        RefreshView();
        m_View.m_SelectedUnit = m_SelectedUnit;
        const Hex hover_ = PickHexAtMouse();
        m_View.m_HoverHex = hover_;
        m_View.m_HasHover = m_Session.ScenarioDef().Contains(hover_);
        m_View.m_PathPreview.clear();
        m_View.m_HasPathDest = false;
        m_View.m_PixelsPerUnit = m_Camera.GetPixelsPerUnit();
        if (m_SelectedUnit != 0 && m_Session.CanEditOrders()) {
            if (m_View.m_HasHover &&
                (m_TargetMode == TargetMode::Move || m_TargetMode == TargetMode::None)) {
                const PathResult path_ = m_Session.PreviewMove(m_SelectedUnit, hover_);
                if (path_.m_Found) {
                    m_View.m_PathPreview = path_.m_Hexes;
                    m_View.m_PathDest = hover_;
                    m_View.m_HasPathDest = true;
                }
            }
            if (!m_View.m_HasPathDest) {
                for (const UnitOrder& order_ : m_Session.UnitQueue(m_SelectedUnit)) {
                    if (order_.m_Kind == OrderKind::Move && !order_.m_Path.empty()) {
                        m_View.m_PathPreview = order_.m_Path;
                        m_View.m_PathDest = order_.m_Destination;
                        m_View.m_HasPathDest = true;
                    }
                }
            }
        }
        const Layout layout_ = MakeLayout();
        if (mouse_.x >= static_cast<f32>(layout_.Log.X) &&
            mouse_.x < static_cast<f32>(layout_.Log.X + layout_.Log.W) &&
            mouse_.y >= static_cast<f32>(layout_.Log.Y) &&
            mouse_.y < static_cast<f32>(layout_.Log.Y + layout_.Log.H)) {
            const f32 wheel_ = GetInput().GetMouse().GetWheel().y;
            if (wheel_ != 0.0f)
                m_LogScroll = std::max(0, m_LogScroll - static_cast<i32>(wheel_));
        }
    }
    if (m_Screen == Screen::Results) {
        const f32 wheel_ = GetInput().GetMouse().GetWheel().y;
        if (wheel_ != 0.0f)
            m_ReportScroll = std::max(0, m_ReportScroll - static_cast<i32>(wheel_));
    }
    m_LastMouse = mouse_;
}

void NationUnbornApp::OnRender2D(Renderer2D& renderer)
{
    const Vec2i pixels_ = GetWindowSizeInPixels();
    m_Camera.SetTargetSize({static_cast<f32>(pixels_.x), static_cast<f32>(pixels_.y)});
    const Layout layout_ = MakeLayout();
    if ((m_Screen == Screen::Battle || m_Screen == Screen::Results) && m_Session.IsLoaded()) {
        renderer.Begin(m_Camera.GetViewProjection(), layout_.Battle);
        DrawBattlefield(renderer, m_HexSprite, m_Font, m_Session.GetBattle(), m_CachedView, m_View);
        renderer.End();
    }
    renderer.Begin(Mat4::OrthoPixelSpace(static_cast<f32>(pixels_.x), static_cast<f32>(pixels_.y)));
    if (m_Screen == Screen::Setup)
        DrawSetup(renderer);
    else {
        DrawChrome(renderer);
        DrawTopBar(renderer);
        DrawBattleLog(renderer);
    }
    if (m_Screen == Screen::Results)
        DrawResults(renderer);
    m_Ui.Draw(renderer, m_Font);
    if (m_Screen == Screen::Battle)
        DrawSelectedMeters(renderer);
    if (m_Screen == Screen::Battle && m_Session.CanEditOrders()) {
        const Layout commit_ = MakeLayout();
        renderer.FillPanel(
            {static_cast<f32>(commit_.Commit.X + 12), static_cast<f32>(commit_.Commit.Y + 40)},
            {static_cast<f32>(commit_.Commit.W - 24), 44.0f}, {0.32f, 0.43f, 0.29f, 1.0f},
            {0.55f, 0.70f, 0.48f, 1.0f});
        renderer.DrawString(
            m_Font, "COMMIT TURN",
            {static_cast<f32>(commit_.Commit.X) + static_cast<f32>(commit_.Commit.W) * 0.5f,
             static_cast<f32>(commit_.Commit.Y + 52)},
            {1.0f, 1.0f, 1.0f, 1.0f}, 1.0f, TextAlign::Center);
    }
    renderer.End();
}

void NationUnbornApp::OnShutdown()
{
    WriteMetrics();
}

void NationUnbornApp::BindControls()
{
    Input& input_ = GetInput();
    BindDefaultUiActions(input_);
    input_.BindAction("PanLeft", {Key::A, Key::Left});
    input_.BindAction("PanRight", {Key::D, Key::Right});
    input_.BindAction("PanUp", {Key::W, Key::Up});
    input_.BindAction("PanDown", {Key::S, Key::Down});
    input_.BindAction("Commit", {Key::Space});
    input_.BindAction("Cancel", {Key::Escape});
    input_.BindAction("ToggleFacing", {Key::F});
    input_.BindAction("ToggleGrid", {Key::G});
    input_.BindAction("ToggleCounters", {Key::C});
    input_.BindAction("ToggleMorale", {Key::M});
}

void NationUnbornApp::LoadFont()
{
    const std::filesystem::path candidates_[] = {
        std::filesystem::path(NATION_UNBORN_FONT_PATH),
        Paths::GetBasePath() / "LiberationSans-Regular.ttf",
        std::filesystem::path("games/NationUnborn/assets/fonts/LiberationSans-Regular.ttf"),
    };
    for (const std::filesystem::path& path_ : candidates_) {
        if (path_.empty() || !std::filesystem::exists(path_))
            continue;
        std::optional<Font> loaded_ =
            Font::Load(GetRenderer().GetDevice(), path_, {.Size = 16.0f, .Oversample = 2});
        if (loaded_.has_value()) {
            m_Font = std::move(*loaded_);
            return;
        }
    }
    m_Font = Font::CreatePlaceholder(GetRenderer().GetDevice(), {.Size = 16.0f});
}

void NationUnbornApp::LoadHexSprite()
{
    const Image image_ = MakeHexFillImage(64);
    std::optional<Texture> texture_ =
        Texture::Create(GetRenderer().GetDevice(), image_, {.Filter = TextureFilter::Nearest});
    if (texture_.has_value())
        m_HexTexture = std::move(*texture_);
    else
        m_HexTexture = Texture::CreateWithoutGpu(64, 64);
    m_HexSprite = Sprite::FromTexture(m_HexTexture);
}

void NationUnbornApp::ApplyUiStyle()
{
    UiStyle& style_ = m_Ui.GetStyle();
    style_.PanelFill = {0.15f, 0.21f, 0.23f, 0.96f};
    style_.PanelBorder = {0.28f, 0.38f, 0.40f, 1.0f};
    style_.Widget = {0.23f, 0.30f, 0.32f, 1.0f};
    style_.Highlight = {0.45f, 0.62f, 0.42f, 1.0f};
    style_.Title = {0.89f, 0.91f, 0.86f, 1.0f};
    style_.Text = {0.88f, 0.91f, 0.86f, 1.0f};
    style_.RowHeight = 26.0f;
}

NationUnbornApp::Layout NationUnbornApp::MakeLayout() const
{
    const Vec2i size_ = GetWindowSizeInPixels();
    const i32 margin_ = 8;
    const i32 topH_ = 42;
    const i32 bottomH_ = size_.y >= 900 ? 150 : 128;
    const i32 leftW_ = size_.x >= 1600 ? 260 : 220;
    const i32 rightW_ = size_.x >= 1600 ? 280 : 240;
    const i32 commitW_ = rightW_;
    Layout layout_;
    layout_.Top = {margin_, margin_, size_.x - margin_ * 2, topH_};
    layout_.Left = {margin_, margin_ + topH_ + 8, leftW_,
                    size_.y - topH_ - bottomH_ - margin_ * 2 - 16};
    layout_.Right = {size_.x - margin_ - rightW_, margin_ + topH_ + 8, rightW_,
                     size_.y - topH_ - bottomH_ - margin_ * 2 - 16};
    layout_.Battle = {margin_ + leftW_ + 8, margin_ + topH_ + 8,
                      size_.x - leftW_ - rightW_ - margin_ * 2 - 16,
                      size_.y - topH_ - bottomH_ - margin_ * 2 - 16};
    layout_.Log = {margin_, size_.y - margin_ - bottomH_, size_.x - commitW_ - margin_ * 2 - 8,
                   bottomH_};
    layout_.Commit = {size_.x - margin_ - commitW_, size_.y - margin_ - bottomH_, commitW_,
                      bottomH_};
    return layout_;
}

void NationUnbornApp::FitCameraToMap()
{
    if (!m_Session.IsLoaded())
        return;
    const Scenario& scenario_ = m_Session.ScenarioDef();
    f32 minX_ = 0.0f;
    f32 minY_ = 0.0f;
    f32 maxX_ = 0.0f;
    f32 maxY_ = 0.0f;
    bool first_ = true;
    for (i32 r_ = 0; r_ < scenario_.m_Height; ++r_) {
        for (i32 q_ = 0; q_ < scenario_.m_Width; ++q_) {
            const WorldPos center_ = HexToWorld(Hex{q_, r_}, kHexWorldSpacing);
            if (first_) {
                minX_ = maxX_ = center_.m_X;
                minY_ = maxY_ = center_.m_Y;
                first_ = false;
            } else {
                minX_ = std::min(minX_, center_.m_X);
                minY_ = std::min(minY_, center_.m_Y);
                maxX_ = std::max(maxX_, center_.m_X);
                maxY_ = std::max(maxY_, center_.m_Y);
            }
        }
    }
    const Layout layout_ = MakeLayout();
    const Vec2i pixels_ = GetWindowSizeInPixels();
    m_Camera.SetViewSize({static_cast<f32>(pixels_.x), static_cast<f32>(pixels_.y)});
    m_Camera.SetTargetSize({static_cast<f32>(pixels_.x), static_cast<f32>(pixels_.y)});
    Vec2 focus_{(minX_ + maxX_) * 0.5f, (minY_ + maxY_) * 0.5f};
    RefreshView();
    if (!m_CachedView.m_OwnUnits.empty()) {
        f32 sumX_ = 0.0f;
        f32 sumY_ = 0.0f;
        for (const OwnUnitView& unit_ : m_CachedView.m_OwnUnits) {
            const WorldPos center_ = HexToWorld(unit_.m_Hex, kHexWorldSpacing);
            sumX_ += center_.m_X;
            sumY_ += center_.m_Y;
        }
        const f32 count_ = static_cast<f32>(m_CachedView.m_OwnUnits.size());
        focus_ = {sumX_ / count_, sumY_ / count_};
        const WorldPos objective_ =
            HexToWorld(m_Session.GetBattle().State().GetObjective().m_Hex, kHexWorldSpacing);
        focus_ = {(focus_.x + objective_.m_X) * 0.5f, (focus_.y + objective_.m_Y) * 0.5f};
    }
    const f32 hexPx_ = pixels_.y >= 900 ? 46.0f : 40.0f;
    m_Camera.SetZoom(std::clamp(hexPx_ / kHexWorldSpacing, kMinZoom, kMaxZoom));
    const f32 ppu_ = m_Camera.GetPixelsPerUnit();
    const Vec2 battleCenter_{
        static_cast<f32>(layout_.Battle.X) + static_cast<f32>(layout_.Battle.W) * 0.5f,
        static_cast<f32>(layout_.Battle.Y) + static_cast<f32>(layout_.Battle.H) * 0.5f};
    const Vec2 windowCenter_{static_cast<f32>(pixels_.x) * 0.5f,
                             static_cast<f32>(pixels_.y) * 0.5f};
    m_Camera.SetPosition(focus_ - (battleCenter_ - windowCenter_) / std::max(0.01f, ppu_));
    m_Camera.Snap();
}

void NationUnbornApp::HandleCamera(f32 dt)
{
    const f32 speed_ = 420.0f / std::max(0.2f, m_Camera.GetZoom());
    Vec2 pos_ = m_Camera.GetPosition();
    if (GetInput().IsActionDown("PanLeft"))
        pos_.x -= speed_ * dt;
    if (GetInput().IsActionDown("PanRight"))
        pos_.x += speed_ * dt;
    if (GetInput().IsActionDown("PanUp"))
        pos_.y -= speed_ * dt;
    if (GetInput().IsActionDown("PanDown"))
        pos_.y += speed_ * dt;
    const Mouse& mouse_ = GetInput().GetMouse();
    if (mouse_.WasButtonPressed(MouseButton::Middle))
        m_Dragging = true;
    if (mouse_.WasButtonReleased(MouseButton::Middle))
        m_Dragging = false;
    if (m_Dragging) {
        const Vec2 now_ = MousePixels();
        pos_ += m_Camera.ScreenToWorld(m_LastMouse) - m_Camera.ScreenToWorld(now_);
    }
    m_Camera.SetPosition(pos_);
    const Layout layout_ = MakeLayout();
    const Vec2 mousePos_ = MousePixels();
    const bool overBattle_ = mousePos_.x >= static_cast<f32>(layout_.Battle.X) &&
                             mousePos_.x < static_cast<f32>(layout_.Battle.X + layout_.Battle.W) &&
                             mousePos_.y >= static_cast<f32>(layout_.Battle.Y) &&
                             mousePos_.y < static_cast<f32>(layout_.Battle.Y + layout_.Battle.H);
    const f32 wheel_ = mouse_.GetWheel().y;
    if (wheel_ != 0.0f && overBattle_) {
        const f32 next_ =
            std::clamp(m_Camera.GetZoom() * (wheel_ > 0.0f ? 1.1f : 0.9f), kMinZoom, kMaxZoom);
        m_Camera.ZoomAtScreenPoint(next_, mousePos_);
    }
}

void NationUnbornApp::HandleBattleInput()
{
    if (!m_Session.IsLoaded())
        return;
    Input& input_ = GetInput();
    const Mouse& mouse_ = input_.GetMouse();
    if (input_.WasActionPressed("ToggleGrid"))
        m_View.m_ShowGrid = !m_View.m_ShowGrid;
    if (input_.WasActionPressed("ToggleCounters"))
        m_View.m_ShowCounters = !m_View.m_ShowCounters;
    if (input_.WasActionPressed("ToggleFacing"))
        m_View.m_ShowFacing = !m_View.m_ShowFacing;
    if (input_.WasActionPressed("ToggleMorale")) {
        m_View.m_ShowMorale = !m_View.m_ShowMorale;
        m_Status = m_View.m_ShowMorale ? "Morale indicators on" : "Morale indicators off";
    }
    if (input_.WasActionPressed("Cancel")) {
        m_TargetMode = TargetMode::None;
        if (m_SelectedUnit != 0)
            m_Session.CancelLastUnitOrder(m_SelectedUnit);
        m_ConfirmUnset = false;
        m_Status = "Last queued action cancelled";
    }
    if (input_.WasActionPressed("Commit"))
        TryCommit();

    if (!m_Session.CanEditOrders())
        return;

    const Layout layout_ = MakeLayout();
    const Vec2 mousePos_ = MousePixels();
    const bool overBattle_ = mousePos_.x >= static_cast<f32>(layout_.Battle.X) &&
                             mousePos_.x < static_cast<f32>(layout_.Battle.X + layout_.Battle.W) &&
                             mousePos_.y >= static_cast<f32>(layout_.Battle.Y) &&
                             mousePos_.y < static_cast<f32>(layout_.Battle.Y + layout_.Battle.H);
    if (!overBattle_)
        return;

    const Hex hex_ = PickHexAtMouse();
    if (mouse_.WasButtonPressed(MouseButton::Left) && m_Session.ScenarioDef().Contains(hex_)) {
        if (m_TargetMode != TargetMode::None) {
            IssueTargetedOrder(hex_);
            return;
        }
        RefreshView();
        m_SelectedUnit = 0;
        for (const OwnUnitView& unit_ : m_CachedView.m_OwnUnits) {
            if (unit_.m_Hex == hex_) {
                m_SelectedUnit = unit_.m_Id;
                m_SelectedBrigade = unit_.m_Brigade;
                break;
            }
        }
    }
    if (mouse_.WasButtonPressed(MouseButton::Right) && m_SelectedUnit != 0 &&
        m_Session.ScenarioDef().Contains(hex_))
        IssueContextualOrder(hex_);
}

void NationUnbornApp::HandleSetupUi()
{
    const Vec2i size_ = GetWindowSizeInPixels();
    m_Ui.BeginPanel("A NATION UNBORN", {.Position = {static_cast<f32>(size_.x) * 0.5f, 80.0f},
                                        .Width = 460.0f,
                                        .Pivot = {0.5f, 0.0f}});
    m_Ui.Label("M5 playable tactical prototype");
    m_Ui.Label("Playtest fixture uses a provisional 4-turn hold.");
    if (m_Ui.Button("Play as Patriot"))
        m_Options.Session.m_PlayerSide = 1;
    if (m_Ui.Button("Play as Crown"))
        m_Options.Session.m_PlayerSide = 2;
    if (m_Ui.Button(m_Options.Session.m_PlayerDelegated ? "Control: Delegated" : "Control: Manual"))
        m_Options.Session.m_PlayerDelegated = !m_Options.Session.m_PlayerDelegated;
    if (m_Ui.Button("Start battle")) {
        std::string error_;
        m_Options.Session.m_ContentRoot = ContentRoot();
        if (!m_Session.Load(m_Options.Session, error_))
            m_Status = error_;
        else {
            m_Screen = Screen::Battle;
            m_BattleStarted = true;
            FitCameraToMap();
            RefreshView();
            m_Status = "Planning";
        }
    }
    m_Ui.EndPanel();
}

void NationUnbornApp::HandleBattleUi()
{
    if (!m_Session.IsLoaded())
        return;
    const Layout layout_ = MakeLayout();
    const bool planning_ = m_Session.CanEditOrders();
    RefreshView();

    m_Ui.BeginPanel("BRIGADE COMMAND", {.Position = {static_cast<f32>(layout_.Left.X),
                                                     static_cast<f32>(layout_.Left.Y)},
                                        .Width = static_cast<f32>(layout_.Left.W)});
    m_Ui.Label(BrigadeName(m_SelectedBrigade));
    m_Ui.Label(m_Session.PlayerDelegated() ? "Delegated control" : "Manual control");
    if (m_Ui.Button(m_Session.PlayerDelegated() ? "Switch to Manual" : "Delegate remainder"))
        m_Session.SetPlayerDelegated(!m_Session.PlayerDelegated());
    if (planning_ && m_Ui.Button("Advance") && m_SelectedBrigade != 0) {
        BrigadeOrder order_;
        order_.m_BrigadeId = m_SelectedBrigade;
        order_.m_Kind = BrigadeOrderKind::Advance;
        order_.m_Objective = m_Session.GetBattle().State().GetObjective().m_Hex;
        const OrderValidation check_ = m_Session.QueueBrigadeOrder(order_);
        m_Status = check_.m_Ok ? "Brigade advance ordered" : "Brigade order rejected";
    }
    if (planning_ && m_Ui.Button("Defend") && m_SelectedBrigade != 0) {
        BrigadeOrder order_;
        order_.m_BrigadeId = m_SelectedBrigade;
        order_.m_Kind = BrigadeOrderKind::Defend;
        order_.m_Objective = m_Session.GetBattle().State().GetObjective().m_Hex;
        const OrderValidation check_ = m_Session.QueueBrigadeOrder(order_);
        m_Status = check_.m_Ok ? "Brigade defend ordered" : "Brigade order rejected";
    }
    if (planning_ && m_Ui.Button("Hold reserve") && m_SelectedBrigade != 0) {
        BrigadeOrder order_;
        order_.m_BrigadeId = m_SelectedBrigade;
        order_.m_Kind = BrigadeOrderKind::HoldReserve;
        const OrderValidation check_ = m_Session.QueueBrigadeOrder(order_);
        m_Status = check_.m_Ok ? "Brigade reserve ordered" : "Brigade order rejected";
    }
    if (planning_ && m_Ui.Button("Withdraw") && m_SelectedBrigade != 0) {
        BrigadeOrder order_;
        order_.m_BrigadeId = m_SelectedBrigade;
        order_.m_Kind = BrigadeOrderKind::Withdraw;
        const OrderValidation check_ = m_Session.QueueBrigadeOrder(order_);
        m_Status = check_.m_Ok ? "Brigade withdraw ordered" : "Brigade order rejected";
    }
    m_Ui.EndPanel();

    m_Ui.BeginPanel("SELECTED REGIMENT", {.Position = {static_cast<f32>(layout_.Right.X),
                                                       static_cast<f32>(layout_.Right.Y)},
                                          .Width = static_cast<f32>(layout_.Right.W)});
    const OwnUnitView* selected_ = SelectedOwn();
    if (selected_ == nullptr)
        m_Ui.Label("Select a regiment");
    else {
        const i32 unitId_ = selected_->m_Id;
        m_Ui.Label(UnitDisplayName(*selected_));
        std::ostringstream strength_;
        strength_ << "Strength: " << selected_->m_Strength;
        m_Ui.Label(strength_.str());
        std::ostringstream form_;
        form_ << "Formation: " << FormationName(selected_->m_Formation)
              << "   Facing: " << FacingName(selected_->m_Facing);
        m_Ui.Label(form_.str());
        std::ostringstream ammo_;
        ammo_ << "Ammo " << selected_->m_Ammo << "  Reload " << selected_->m_ReloadCooldown
              << "  Fatigue " << selected_->m_Fatigue;
        m_Ui.Label(ammo_.str());
        std::ostringstream morale_;
        morale_ << "Morale " << selected_->m_Morale << "  "
                << MoraleBandName(selected_->m_MoraleBand);
        m_Ui.Label(morale_.str());
        m_Ui.Space(10.0f);
        std::ostringstream cohesion_;
        cohesion_ << "Cohesion " << selected_->m_Cohesion;
        m_Ui.Label(cohesion_.str());
        m_Ui.Space(10.0f);
        const std::vector<UnitOrder> queue_ = m_Session.UnitQueue(unitId_);
        if (queue_.empty())
            m_Ui.Label("Queued: none");
        else {
            m_Ui.Label("Queued actions:");
            for (const UnitOrder& order_ : queue_)
                m_Ui.Label(m_Session.FormatOrder(order_));
        }
        if (planning_) {
            m_Ui.Columns(2);
            if (m_Ui.Button("Move")) {
                m_TargetMode = TargetMode::Move;
                m_Status = "Click a destination hex";
            }
            if (m_Ui.Button("Fire")) {
                m_TargetMode = TargetMode::Fire;
                m_Status = "Click a visible enemy";
            }
            m_Ui.Columns(2);
            if (m_Ui.Button("Charge")) {
                m_TargetMode = TargetMode::Charge;
                m_Status = "Click an adjacent enemy";
            }
            if (m_Ui.Button("Formation"))
                QueueFormation();
            m_Ui.Columns(2);
            if (m_Ui.Button("Rally"))
                QueueSimpleOrder(OrderKind::Rally);
            if (m_Ui.Button("Withdraw"))
                QueueSimpleOrder(OrderKind::Withdraw);
            m_Ui.Columns(2);
            if (m_Ui.Button("Hold"))
                QueueSimpleOrder(OrderKind::Hold);
            if (m_Ui.Button("Hold Fire")) {
                UnitOrder order_;
                order_.m_UnitId = unitId_;
                order_.m_Kind = OrderKind::Fire;
                order_.m_HoldFire = true;
                const OrderValidation check_ = m_Session.QueueUnitOrder(order_);
                m_Status = check_.m_Ok ? "Hold fire ordered" : "Order rejected";
            }
            m_Ui.Columns(2);
            if (m_Ui.Button("Cancel last"))
                m_Session.CancelLastUnitOrder(unitId_);
            if (m_Ui.Button("Clear orders"))
                m_Session.CancelUnitOrders(unitId_);
        } else {
            m_Ui.Label("Orders locked until planning");
        }
    }
    if (m_ConfirmUnset)
        m_Ui.Label("Press Commit again to confirm.");
    m_Ui.EndPanel();

    m_Ui.BeginPanel("COMMIT", {.Position = {static_cast<f32>(layout_.Commit.X),
                                            static_cast<f32>(layout_.Commit.Y)},
                               .Width = static_cast<f32>(layout_.Commit.W)});
    const f32 previousRow_ = m_Ui.GetStyle().RowHeight;
    m_Ui.GetStyle().RowHeight = 44.0f;
    if (planning_ && m_Ui.Button("COMMIT TURN"))
        TryCommit();
    m_Ui.GetStyle().RowHeight = previousRow_;
    if (!planning_)
        m_Ui.Label(BattlePhaseName(m_Session.GetBattle().GetPhase()));
    m_Ui.EndPanel();
}

void NationUnbornApp::DrawChrome(Renderer2D& renderer)
{
    const Layout layout_ = MakeLayout();
    const Vec4 fill_{0.15f, 0.21f, 0.23f, 0.96f};
    const Vec4 edge_{0.28f, 0.38f, 0.40f, 1.0f};
    renderer.FillPanel({static_cast<f32>(layout_.Left.X), static_cast<f32>(layout_.Left.Y)},
                       {static_cast<f32>(layout_.Left.W), static_cast<f32>(layout_.Left.H)}, fill_,
                       edge_);
    renderer.FillPanel({static_cast<f32>(layout_.Right.X), static_cast<f32>(layout_.Right.Y)},
                       {static_cast<f32>(layout_.Right.W), static_cast<f32>(layout_.Right.H)},
                       fill_, edge_);
    renderer.FillPanel({static_cast<f32>(layout_.Commit.X), static_cast<f32>(layout_.Commit.Y)},
                       {static_cast<f32>(layout_.Commit.W), static_cast<f32>(layout_.Commit.H)},
                       fill_, edge_);
}

void NationUnbornApp::DrawSelectedMeters(Renderer2D& renderer)
{
    const OwnUnitView* selected_ = SelectedOwn();
    if (selected_ == nullptr)
        return;
    const Layout layout_ = MakeLayout();
    const f32 x_ = static_cast<f32>(layout_.Right.X + 12);
    const f32 width_ = static_cast<f32>(layout_.Right.W - 24);
    const f32 row_ = m_Ui.GetStyle().RowHeight + m_Ui.GetStyle().Spacing;
    const f32 moraleY_ = static_cast<f32>(layout_.Right.Y) + 12.0f + row_ * 6.0f - 1.0f;
    const f32 cohesionY_ = moraleY_ + row_ + 10.0f;
    renderer.DrawMeter({x_, moraleY_}, {width_, 8.0f},
                       static_cast<f32>(selected_->m_Morale) / 100.0f, {0.51f, 0.68f, 0.46f, 1.0f});
    renderer.DrawMeter({x_, cohesionY_}, {width_, 8.0f},
                       static_cast<f32>(selected_->m_Cohesion) / 100.0f,
                       {0.56f, 0.66f, 0.78f, 1.0f});
}

void NationUnbornApp::DrawTopBar(Renderer2D& renderer)
{
    const Layout layout_ = MakeLayout();
    renderer.FillPanel({static_cast<f32>(layout_.Top.X), static_cast<f32>(layout_.Top.Y)},
                       {static_cast<f32>(layout_.Top.W), static_cast<f32>(layout_.Top.H)},
                       {0.16f, 0.22f, 0.24f, 1.0f}, {0.28f, 0.38f, 0.40f, 1.0f});
    renderer.DrawString(
        m_Font, "A NATION UNBORN",
        {static_cast<f32>(layout_.Top.X + 12), static_cast<f32>(layout_.Top.Y + 10)}, HudText());
    std::ostringstream center_;
    center_ << "Turn " << m_Session.GetBattle().GetTurn() << "  "
            << BattlePhaseName(m_Session.GetBattle().GetPhase());
    renderer.DrawString(m_Font, center_.str(),
                        {static_cast<f32>(layout_.Top.X) + static_cast<f32>(layout_.Top.W) * 0.5f,
                         static_cast<f32>(layout_.Top.Y + 10)},
                        HudText(), 1.0f, TextAlign::Center);
    const std::string faction_ = m_Session.FactionName(m_Session.PlayerSide()) + " Command";
    renderer.DrawString(m_Font, faction_,
                        {static_cast<f32>(layout_.Top.X + layout_.Top.W - 12),
                         static_cast<f32>(layout_.Top.Y + 10)},
                        HudText(), 1.0f, TextAlign::Right);
}

void NationUnbornApp::DrawBattleLog(Renderer2D& renderer)
{
    const Layout layout_ = MakeLayout();
    renderer.FillPanel({static_cast<f32>(layout_.Log.X), static_cast<f32>(layout_.Log.Y)},
                       {static_cast<f32>(layout_.Log.W), static_cast<f32>(layout_.Log.H)},
                       {0.15f, 0.21f, 0.23f, 0.96f}, {0.28f, 0.38f, 0.40f, 1.0f});
    renderer.DrawString(m_Font, "BATTLE LOG",
                        {static_cast<f32>(layout_.Log.X + 12), static_cast<f32>(layout_.Log.Y + 8)},
                        HudText());
    if (!m_Status.empty())
        renderer.DrawString(
            m_Font, m_Status,
            {static_cast<f32>(layout_.Log.X + 140), static_cast<f32>(layout_.Log.Y + 8)}, HudText(),
            0.9f);
    std::vector<std::string> lines_ = m_Session.Timeline();
    if (lines_.empty()) {
        std::ostringstream waiting_;
        waiting_ << "Turn " << m_Session.GetBattle().GetTurn() << " - Awaiting orders.";
        lines_.push_back(waiting_.str());
    }
    const i32 visible_ = std::max(1, (layout_.Log.H - 36) / 18);
    const i32 maxScroll_ = std::max(0, static_cast<i32>(lines_.size()) - visible_);
    m_LogScroll = std::clamp(m_LogScroll, 0, maxScroll_);
    const i32 start_ = std::max(0, static_cast<i32>(lines_.size()) - visible_ - m_LogScroll);
    f32 y_ = static_cast<f32>(layout_.Log.Y + 30);
    for (i32 i_ = start_; i_ < static_cast<i32>(lines_.size()) && i_ < start_ + visible_; ++i_) {
        const std::string& line_ = lines_[static_cast<std::size_t>(i_)];
        const bool moraleShift_ = line_.find("morale dropped to") != std::string::npos ||
                                  line_.find("morale recovered to") != std::string::npos;
        const Vec4 color_ = moraleShift_ ? Vec4{1.0f, 0.86f, 0.32f, 1.0f} : HudText();
        renderer.DrawString(m_Font, line_, {static_cast<f32>(layout_.Log.X + 12), y_}, color_,
                            0.9f);
        y_ += 18.0f;
    }
}

void NationUnbornApp::DrawSetup(Renderer2D& renderer)
{
    (void)renderer;
}

void NationUnbornApp::HandleResultsUi()
{
    const Vec2i size_ = GetWindowSizeInPixels();
    m_Ui.BeginPanel("BATTLE COMPLETE", {.Position = {static_cast<f32>(size_.x) * 0.5f,
                                                     static_cast<f32>(size_.y) - 96.0f},
                                        .Width = 280.0f,
                                        .Pivot = {0.5f, 0.0f}});
    if (m_Ui.Button("Return to setup")) {
        m_Screen = Screen::Setup;
        m_BattleStarted = false;
        m_SelectedUnit = 0;
        m_ReportScroll = 0;
        m_Status.clear();
    }
    m_Ui.EndPanel();
}

void NationUnbornApp::DrawResults(Renderer2D& renderer)
{
    const Vec2i size_ = GetWindowSizeInPixels();
    renderer.FillRect({0.0f, 0.0f}, {static_cast<f32>(size_.x), static_cast<f32>(size_.y)},
                      {0.05f, 0.07f, 0.08f, 1.0f});
    const f32 margin_ = size_.x >= 1600 ? 48.0f : 24.0f;
    const f32 panelW_ = static_cast<f32>(size_.x) - margin_ * 2.0f;
    const f32 panelH_ = static_cast<f32>(size_.y) - margin_ * 2.0f - 80.0f;
    const Vec2 origin_{margin_, margin_};
    renderer.FillPanel(origin_, {panelW_, panelH_}, {0.12f, 0.16f, 0.18f, 1.0f},
                       {0.45f, 0.62f, 0.42f, 1.0f});
    const BattleReport report_ = m_Session.Report();
    const f32 scale_ = size_.x >= 1600 ? 1.0f : 0.9f;
    f32 y_ = origin_.y + 16.0f;
    renderer.DrawString(m_Font, "After-action report", {origin_.x + 20.0f, y_}, HudText(), scale_);
    y_ += 26.0f;
    std::ostringstream outcome_;
    outcome_ << BattleResultName(report_.m_Outcome.m_Result);
    if (report_.m_Outcome.m_Result == BattleResult::Win)
        outcome_ << " - " << m_Session.FactionName(report_.m_Outcome.m_WinnerSide);
    outcome_ << " - " << m_Session.OutcomeReasonText();
    renderer.DrawString(m_Font, outcome_.str(), {origin_.x + 20.0f, y_}, HudText(), scale_);
    y_ += 22.0f;
    std::ostringstream duration_;
    duration_ << "Duration " << m_Session.GetBattle().GetTurn() << " turns    Objective hold "
              << m_Session.GetBattle().State().GetObjectiveHoldTurns() << "/"
              << m_Session.Rules().m_Objective.m_HoldTurns;
    renderer.DrawString(m_Font, duration_.str(), {origin_.x + 20.0f, y_}, HudText(), scale_);
    y_ += 26.0f;

    const f32 colW_ = (panelW_ - 48.0f) * 0.5f;
    i32 col_ = 0;
    for (const SideLedger& side_ : report_.m_Sides) {
        i32 moraleSum_ = 0;
        i32 cohesionSum_ = 0;
        i32 counted_ = 0;
        for (const UnitBattleSummary& unit_ : report_.m_Units) {
            if (unit_.m_Side != side_.m_Side)
                continue;
            moraleSum_ += unit_.m_Morale;
            cohesionSum_ += unit_.m_Cohesion;
            counted_ += 1;
        }
        const f32 x_ = origin_.x + 20.0f + static_cast<f32>(col_) * colW_;
        renderer.DrawString(m_Font, m_Session.FactionName(side_.m_Side), {x_, y_}, HudText(),
                            scale_);
        std::ostringstream line1_;
        line1_ << "Initial " << side_.m_InitialStrength << "   Fit " << side_.m_FitActive
               << "   Routed " << side_.m_FitRouted;
        renderer.DrawString(m_Font, line1_.str(), {x_, y_ + 20.0f}, HudText(), scale_ * 0.9f);
        std::ostringstream line2_;
        line2_ << "Withdrawn " << side_.m_WithdrawnAlive << "   Lost " << side_.m_OutOfFight
               << "   Ammo spent " << side_.m_AmmoSpent;
        renderer.DrawString(m_Font, line2_.str(), {x_, y_ + 38.0f}, HudText(), scale_ * 0.9f);
        std::ostringstream line3_;
        line3_ << "Morale " << (counted_ == 0 ? 0 : moraleSum_ / counted_) << "   Cohesion "
               << (counted_ == 0 ? 0 : cohesionSum_ / counted_);
        renderer.DrawString(m_Font, line3_.str(), {x_, y_ + 56.0f}, HudText(), scale_ * 0.9f);
        col_ += 1;
    }
    y_ += 82.0f;

    std::vector<std::string> detail_;
    detail_.emplace_back("Regiment details");
    for (const UnitBattleSummary& unit_ : report_.m_Units) {
        std::ostringstream row_;
        row_ << m_Session.FactionName(unit_.m_Side) << " " << unit_.m_Id << "  strength "
             << unit_.m_RemainingStrength << "/" << unit_.m_InitialStrength << "  casualties "
             << unit_.m_Casualties << "  fatigue " << unit_.m_Fatigue << "  ammo "
             << unit_.m_AmmoRemaining << "  morale " << unit_.m_Morale << "  cohesion "
             << unit_.m_Cohesion;
        if (unit_.m_Destroyed)
            row_ << "  destroyed";
        else if (unit_.m_Withdrawn)
            row_ << "  withdrawn";
        else if (unit_.m_Routed)
            row_ << "  routed";
        else
            row_ << "  fighting";
        detail_.push_back(row_.str());
    }
    detail_.emplace_back("Battle events");
    for (const std::string& event_ : m_Session.Timeline())
        detail_.push_back(event_);
    detail_.emplace_back("Diagnostics");
    detail_.push_back("Scenario " + m_Session.ScenarioDef().m_ScenarioId);
    std::ostringstream rules_;
    rules_ << "Rules " << m_Session.Rules().m_RulesId << " " << m_Session.Rules().m_RulesVersion
           << "  seed " << m_Session.ScenarioDef().m_Seed;
    detail_.push_back(rules_.str());
    detail_.emplace_back("Hash " + FormatContentHash(m_Session.Hash()));

    const f32 lineH_ = 18.0f;
    const i32 visible_ = std::max(1, static_cast<i32>((origin_.y + panelH_ - 12.0f - y_) / lineH_));
    const i32 maxScroll_ = std::max(0, static_cast<i32>(detail_.size()) - visible_);
    m_ReportScroll = std::clamp(m_ReportScroll, 0, maxScroll_);
    for (i32 i_ = 0; i_ < visible_; ++i_) {
        const i32 index_ = m_ReportScroll + i_;
        if (index_ >= static_cast<i32>(detail_.size()))
            break;
        renderer.DrawString(m_Font, detail_[static_cast<std::size_t>(index_)],
                            {origin_.x + 20.0f, y_}, HudText(), scale_ * 0.85f);
        y_ += lineH_;
    }
}

void NationUnbornApp::IssueContextualOrder(Hex hex)
{
    RefreshView();
    const OwnUnitView* selected_ = SelectedOwn();
    if (selected_ == nullptr)
        return;
    const i32 unitId_ = selected_->m_Id;
    const Hex unitHex_ = selected_->m_Hex;
    const VisibleEnemyView* enemy_ = nullptr;
    for (const VisibleEnemyView& candidate_ : m_CachedView.m_VisibleEnemies) {
        if (candidate_.m_Hex == hex)
            enemy_ = &candidate_;
    }
    UnitOrder order_;
    order_.m_UnitId = unitId_;
    if (enemy_ != nullptr) {
        const i32 dist_ = Distance(unitHex_, enemy_->m_Hex);
        order_.m_Kind = dist_ <= 1 ? OrderKind::Charge : OrderKind::Fire;
        order_.m_TargetId = enemy_->m_Id;
    } else {
        const PathResult path_ = m_Session.PreviewMove(unitId_, hex);
        if (!path_.m_Found) {
            m_Status = "No legal path";
            return;
        }
        order_.m_Kind = OrderKind::Move;
        order_.m_Destination = hex;
        order_.m_Path = path_.m_Hexes;
    }
    const OrderValidation check_ = m_Session.QueueUnitOrder(order_);
    m_Status = check_.m_Ok ? std::string(OrderKindName(order_.m_Kind)) + " ordered"
                           : (check_.m_Issues.empty() ? "Order rejected"
                                                      : check_.m_Issues.front().m_Message);
}

void NationUnbornApp::IssueTargetedOrder(Hex hex)
{
    RefreshView();
    const OwnUnitView* selected_ = SelectedOwn();
    if (selected_ == nullptr) {
        m_TargetMode = TargetMode::None;
        return;
    }
    const i32 unitId_ = selected_->m_Id;
    UnitOrder order_;
    order_.m_UnitId = unitId_;
    if (m_TargetMode == TargetMode::Move) {
        const PathResult path_ = m_Session.PreviewMove(unitId_, hex);
        if (!path_.m_Found) {
            m_Status = "No legal path";
            return;
        }
        order_.m_Kind = OrderKind::Move;
        order_.m_Destination = hex;
        order_.m_Path = path_.m_Hexes;
    } else {
        const VisibleEnemyView* enemy_ = nullptr;
        for (const VisibleEnemyView& candidate_ : m_CachedView.m_VisibleEnemies) {
            if (candidate_.m_Hex == hex)
                enemy_ = &candidate_;
        }
        if (enemy_ == nullptr) {
            m_Status = "Select a visible enemy";
            return;
        }
        order_.m_Kind = m_TargetMode == TargetMode::Charge ? OrderKind::Charge : OrderKind::Fire;
        order_.m_TargetId = enemy_->m_Id;
    }
    const OrderValidation check_ = m_Session.QueueUnitOrder(order_);
    m_Status = check_.m_Ok ? std::string(OrderKindName(order_.m_Kind)) + " ordered"
                           : (check_.m_Issues.empty() ? "Order rejected"
                                                      : check_.m_Issues.front().m_Message);
    if (check_.m_Ok)
        m_TargetMode = TargetMode::None;
}

void NationUnbornApp::QueueSimpleOrder(OrderKind kind)
{
    RefreshView();
    const OwnUnitView* selected_ = SelectedOwn();
    if (selected_ == nullptr)
        return;
    UnitOrder order_;
    order_.m_UnitId = selected_->m_Id;
    order_.m_Kind = kind;
    if (kind == OrderKind::Withdraw) {
        Hex dest_ = selected_->m_Hex;
        const Scenario& scenario_ = m_Session.ScenarioDef();
        for (const FactionDef& faction_ : scenario_.m_Factions) {
            if (faction_.m_Id != m_Session.PlayerSide())
                continue;
            if (faction_.m_RetreatEdge == MapEdge::West)
                dest_ = Hex{0, selected_->m_Hex.m_R};
            else if (faction_.m_RetreatEdge == MapEdge::East)
                dest_ = Hex{scenario_.m_Width - 1, selected_->m_Hex.m_R};
        }
        const PathResult path_ = m_Session.PreviewMove(selected_->m_Id, dest_);
        order_.m_Destination = dest_;
        if (path_.m_Found)
            order_.m_Path = path_.m_Hexes;
    }
    const OrderValidation check_ = m_Session.QueueUnitOrder(order_);
    m_Status = check_.m_Ok ? std::string(OrderKindName(kind)) + " ordered"
                           : (check_.m_Issues.empty() ? "Order rejected"
                                                      : check_.m_Issues.front().m_Message);
}

void NationUnbornApp::QueueFormation()
{
    RefreshView();
    const OwnUnitView* selected_ = SelectedOwn();
    if (selected_ == nullptr)
        return;
    UnitOrder order_;
    order_.m_UnitId = selected_->m_Id;
    order_.m_Kind = OrderKind::Form;
    const Formation current_ = m_Session.PredictedFormation(selected_->m_Id);
    if (selected_->m_Type == UnitType::Artillery)
        order_.m_Formation =
            current_ == Formation::Limbered ? Formation::Deployed : Formation::Limbered;
    else
        order_.m_Formation = current_ == Formation::Line ? Formation::Column : Formation::Line;
    const OrderValidation check_ = m_Session.QueueUnitOrder(order_);
    m_Status = check_.m_Ok ? "Formation ordered"
                           : (check_.m_Issues.empty() ? "Order rejected"
                                                      : check_.m_Issues.front().m_Message);
}

void NationUnbornApp::TryCommit()
{
    if (!m_Session.CanEditOrders())
        return;
    if (!m_Session.HasPlayerOrders() && !m_Session.PlayerDelegated() && !m_ConfirmUnset) {
        m_ConfirmUnset = true;
        m_Status = "Confirm commit with no explicit orders";
        return;
    }
    std::string error_;
    if (!m_Session.CommitPlanning(true, error_)) {
        m_Status = error_;
        return;
    }
    m_ConfirmUnset = false;
    m_TargetMode = TargetMode::None;
    m_ResolveAccum = 0.0f;
    m_Status = "Resolving";
}

void NationUnbornApp::AdvanceResolution(f32 dt)
{
    if (!m_Session.IsLoaded() || m_Session.GetBattle().GetPhase() != BattlePhase::Resolving)
        return;
    m_ResolveAccum += dt;
    while (m_ResolveAccum >= m_TickSeconds &&
           m_Session.GetBattle().GetPhase() == BattlePhase::Resolving) {
        m_ResolveAccum -= m_TickSeconds;
        std::string error_;
        if (!m_Session.StepResolutionTick(error_))
            m_Status = error_;
    }
    if (m_Session.GetBattle().GetPhase() == BattlePhase::Planning)
        m_Status = "Planning";
    if (m_Session.GetBattle().GetPhase() == BattlePhase::Finished) {
        m_Status = "Battle finished";
        m_Screen = Screen::Results;
    }
}

void NationUnbornApp::ApplyDemo()
{
    RefreshView();
    if (m_CachedView.m_OwnUnits.empty())
        return;
    m_SelectedUnit = m_CachedView.m_OwnUnits.front().m_Id;
    m_SelectedBrigade = m_CachedView.m_OwnUnits.front().m_Brigade;
    const OwnUnitView& unit_ = m_CachedView.m_OwnUnits.front();
    UnitOrder move_;
    move_.m_UnitId = unit_.m_Id;
    move_.m_Kind = OrderKind::Move;
    move_.m_Destination = Hex{unit_.m_Hex.m_Q + 2, unit_.m_Hex.m_R};
    const PathResult path_ = m_Session.PreviewMove(unit_.m_Id, move_.m_Destination);
    if (path_.m_Found) {
        move_.m_Path = path_.m_Hexes;
        const OrderValidation moved_ = m_Session.QueueUnitOrder(move_);
        (void)moved_;
    }
    UnitOrder form_;
    form_.m_UnitId = unit_.m_Id;
    form_.m_Kind = OrderKind::Form;
    form_.m_Formation = unit_.m_Formation == Formation::Line ? Formation::Column : Formation::Line;
    const OrderValidation formed_ = m_Session.QueueUnitOrder(form_);
    (void)formed_;
    m_View.m_PathPreview = path_.m_Hexes;
    m_View.m_HasPathDest = path_.m_Found;
    m_View.m_PathDest = move_.m_Destination;
    m_Status = "Demo orders queued";
    if (m_Options.Demo == "morale") {
        m_Session.SetPlayerDelegated(true);
        std::string error_;
        i32 guard_ = 0;
        while (m_Session.GetBattle().GetPhase() == BattlePhase::Planning && guard_ < 6) {
            if (!m_Session.CommitPlanning(true, error_))
                break;
            m_Session.ResolveImmediately();
            guard_ += 1;
        }
        RefreshView();
        m_Status = "Morale bands after delegated turns";
        return;
    }
    if (m_Options.Demo == "resolution" || m_Options.Demo == "report") {
        std::string error_;
        if (m_Session.CommitPlanning(true, error_)) {
            if (m_Options.Demo == "resolution") {
                for (i32 i_ = 0; i_ < 8; ++i_) {
                    if (!m_Session.StepResolutionTick(error_))
                        break;
                }
                m_Status = "Resolving";
            } else {
                m_Session.ResolveImmediately();
                while (m_Session.GetBattle().GetPhase() == BattlePhase::Planning) {
                    if (!m_Session.CommitPlanning(true, error_))
                        break;
                    m_Session.ResolveImmediately();
                }
                m_Screen = Screen::Results;
            }
        }
    }
}

void NationUnbornApp::RecordFrame(f32 dt)
{
    if (!m_Options.RecordMetrics)
        return;
    m_FrameMs.push_back(dt * 1000.0f);
}

void NationUnbornApp::WriteMetrics() const
{
    if (!m_Options.RecordMetrics || m_FrameMs.empty())
        return;
    std::vector<f32> sorted_ = m_FrameMs;
    std::sort(sorted_.begin(), sorted_.end());
    const auto pct_ = [&](f32 p) {
        const std::size_t i_ = static_cast<std::size_t>(p * static_cast<f32>(sorted_.size() - 1));
        return sorted_[i_];
    };
    std::ostream* out_ = &std::cout;
    std::ofstream file_;
    if (!m_Options.MetricsPath.empty()) {
        file_.open(m_Options.MetricsPath);
        out_ = &file_;
    }
    *out_ << "T27 frames=" << sorted_.size() << " p50_ms=" << pct_(0.50f)
          << " p95_ms=" << pct_(0.95f) << "\n";
}

Vec2 NationUnbornApp::MousePixels()
{
    const Vec2 window_ = GetInput().GetMouse().GetPosition();
    const Vec2i size_ = GetWindowSize();
    const Vec2i pixels_ = GetWindowSizeInPixels();
    if (size_.x <= 0 || size_.y <= 0)
        return window_;
    return {window_.x * static_cast<f32>(pixels_.x) / static_cast<f32>(size_.x),
            window_.y * static_cast<f32>(pixels_.y) / static_cast<f32>(size_.y)};
}

Hex NationUnbornApp::PickHexAtMouse()
{
    const Vec2 world_ = m_Camera.ScreenToWorld(MousePixels());
    return WorldToHex(WorldPos{world_.x, world_.y}, kHexWorldSpacing);
}

void NationUnbornApp::RefreshView()
{
    if (m_Session.IsLoaded())
        m_CachedView = m_Session.PlayerView();
}

const OwnUnitView* NationUnbornApp::SelectedOwn() const
{
    if (!m_Session.IsLoaded() || m_SelectedUnit == 0)
        return nullptr;
    return m_CachedView.FindOwn(m_SelectedUnit);
}

std::string NationUnbornApp::ContentRoot() const
{
    if (!m_Options.Session.m_ContentRoot.empty())
        return m_Options.Session.m_ContentRoot;
    const std::filesystem::path beside_ = Paths::GetBasePath() / "content";
    if (std::filesystem::exists(beside_ / "rules/phase1_default_v1.json"))
        return beside_.string();
    return DefaultContentRoot();
}

std::string NationUnbornApp::BrigadeName(i32 brigadeId) const
{
    for (const BrigadeDef& brigade_ : m_Session.ScenarioDef().m_Brigades) {
        if (brigade_.m_Id == brigadeId)
            return brigade_.m_Name;
    }
    return "No brigade selected";
}

std::string NationUnbornApp::UnitDisplayName(const OwnUnitView& unit) const
{
    std::ostringstream out_;
    out_ << (unit.m_Type == UnitType::Artillery ? "Artillery " : "Infantry ") << unit.m_Id;
    return out_.str();
}
