#include "NationUnbornApp.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>

#include "NationUnborn/Hash.h"
#include "NationUnborn/Movement.h"

using namespace Emerald;
using namespace NationUnborn;

namespace {

constexpr f32 kMinZoom = 0.35f;
constexpr f32 kMaxZoom = 2.8f;

Vec4 HudText()
{
    return {0.92f, 0.93f, 0.88f, 1.0f};
}

std::string UnitLabel(const OwnUnitView& unit)
{
    std::ostringstream out_;
    out_ << "U" << unit.m_Id << " " << UnitTypeName(unit.m_Type) << " "
         << FormationName(unit.m_Formation);
    return out_.str();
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
    m_Camera.SetViewSize({1280.0f, 720.0f});
    if (m_Options.AutoStart || m_Options.AutoComplete) {
        std::string error_;
        if (!m_Session.Load(m_Options.Session, error_)) {
            m_Status = error_;
            return;
        }
        m_Screen = Screen::Battle;
        m_BattleStarted = true;
        FitCameraToMap();
        if (m_Options.AutoComplete) {
            if (!m_Session.RunDelegatedToEnd(error_))
                m_Status = error_;
            else
                m_Status = "auto-complete hash " + FormatContentHash(m_Session.Hash());
            if (!m_Options.ReplayOut.empty()) {
                std::string saveError_;
                if (!m_Session.SaveReplay(m_Options.ReplayOut, saveError_))
                    m_Status = saveError_;
            }
        }
    }
}

void NationUnbornApp::OnUpdate(f32 deltaSeconds)
{
    RecordFrame(deltaSeconds);
    const Vec2 mouse_ = MousePixels();
    UiInput input_ = ReadUiInput(GetInput(), mouse_);
    input_.Mouse = mouse_;
    m_Ui.Begin(input_, deltaSeconds);

    if (m_Screen == Screen::Setup)
        HandleSetupUi();
    else
        HandleBattleUi();

    m_Ui.End();

    if (m_Screen == Screen::Battle && m_Session.IsLoaded()) {
        HandleCamera(deltaSeconds);
        if (!m_Ui.IsPointerOver(mouse_))
            HandleBattleInput();
        AdvanceResolution(deltaSeconds);
        RefreshView();
        m_View.m_SelectedUnit = m_SelectedUnit;
        const Hex hover_ = PickHexAtMouse();
        m_View.m_HoverHex = hover_;
        m_View.m_HasHover = m_Session.ScenarioDef().Contains(hover_);
        m_View.m_PathPreview.clear();
        m_View.m_HasPathDest = false;
        if (m_SelectedUnit != 0 && m_View.m_HasHover &&
            m_Session.GetBattle().GetPhase() == BattlePhase::Planning) {
            const PathResult path_ = m_Session.PreviewMove(m_SelectedUnit, hover_);
            if (path_.m_Found) {
                m_View.m_PathPreview = path_.m_Hexes;
                m_View.m_PathDest = hover_;
                m_View.m_HasPathDest = true;
            }
        }
    }
    m_LastMouse = mouse_;
}

void NationUnbornApp::OnRender2D(Renderer2D& renderer)
{
    const Vec2i pixels_ = GetWindowSizeInPixels();
    m_Camera.SetTargetSize({static_cast<f32>(pixels_.x), static_cast<f32>(pixels_.y)});
    if (m_Screen == Screen::Battle && m_Session.IsLoaded()) {
        renderer.Begin(m_Camera);
        DrawBattlefield(renderer, m_HexSprite, m_Session.GetBattle(), m_CachedView, m_View);
        renderer.End();
    }
    renderer.Begin(Mat4::OrthoPixelSpace(static_cast<f32>(pixels_.x), static_cast<f32>(pixels_.y)));
    if (m_Screen == Screen::Setup)
        DrawSetup(renderer);
    else {
        DrawHud(renderer);
        if (m_Session.IsLoaded() && m_Session.GetBattle().GetPhase() == BattlePhase::Finished)
            DrawReport(renderer);
    }
    m_Ui.Draw(renderer, m_Font);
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
}

void NationUnbornApp::LoadFont()
{
    const std::filesystem::path candidates_[] = {
        std::filesystem::path(NATION_UNBORN_FONT_PATH),
        Paths::GetBasePath() / "PressStart2P-Regular.ttf",
        std::filesystem::path("sandbox/assets/fonts/PressStart2P-Regular.ttf"),
    };
    for (const std::filesystem::path& path_ : candidates_) {
        if (path_.empty() || !std::filesystem::exists(path_))
            continue;
        std::optional<Font> loaded_ =
            Font::Load(GetRenderer().GetDevice(), path_, {.Size = 14.0f, .Oversample = 1});
        if (loaded_.has_value()) {
            m_Font = std::move(*loaded_);
            return;
        }
    }
    m_Font = Font::CreatePlaceholder(GetRenderer().GetDevice(), {.Size = 14.0f});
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

void NationUnbornApp::FitCameraToMap()
{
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
    const f32 pad_ = kHexWorldSpacing;
    const f32 mapW_ = (maxX_ - minX_) + pad_ * 2.0f;
    const f32 mapH_ = (maxY_ - minY_) + pad_ * 2.0f;
    const Vec2i pixels_ = GetWindowSizeInPixels();
    m_Camera.SetViewSize({static_cast<f32>(pixels_.x), static_cast<f32>(pixels_.y)});
    m_Camera.SetPosition({(minX_ + maxX_) * 0.5f, (minY_ + maxY_) * 0.5f});
    const f32 zoomX_ = static_cast<f32>(pixels_.x) / std::max(1.0f, mapW_);
    const f32 zoomY_ = static_cast<f32>(pixels_.y) / std::max(1.0f, mapH_);
    m_Camera.SetZoom(std::clamp(std::min(zoomX_, zoomY_) * 0.82f, kMinZoom, kMaxZoom));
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
        const Vec2 worldNow_ = m_Camera.ScreenToWorld(now_);
        const Vec2 worldPrev_ = m_Camera.ScreenToWorld(m_LastMouse);
        pos_ += worldPrev_ - worldNow_;
    }
    m_Camera.SetPosition(pos_);
    const f32 wheel_ = mouse_.GetWheel().y;
    if (wheel_ != 0.0f) {
        const f32 next_ =
            std::clamp(m_Camera.GetZoom() * (wheel_ > 0.0f ? 1.1f : 0.9f), kMinZoom, kMaxZoom);
        m_Camera.ZoomAtScreenPoint(next_, MousePixels());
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
    if (input_.WasActionPressed("Cancel")) {
        if (m_SelectedUnit != 0)
            m_Session.CancelUnitOrders(m_SelectedUnit);
        m_ConfirmUnset = false;
        m_Status = "Orders cancelled";
    }
    if (input_.WasActionPressed("Commit"))
        TryCommit();

    if (m_Session.GetBattle().GetPhase() != BattlePhase::Planning)
        return;

    const Hex hex_ = PickHexAtMouse();
    if (mouse_.WasButtonPressed(MouseButton::Left) && m_Session.ScenarioDef().Contains(hex_)) {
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
                                        .Width = 420.0f,
                                        .Pivot = {0.5f, 0.0f}});
    m_Ui.Label("M5 playable tactical prototype");
    m_Ui.Label("Playtest fixture uses a provisional 4-turn objective hold.");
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
            m_Status = m_Options.Session.m_PlayerSide == 1 ? "Patriot planning" : "Crown planning";
        }
    }
    m_Ui.EndPanel();
}

void NationUnbornApp::HandleBattleUi()
{
    if (!m_Session.IsLoaded())
        return;
    const Battle& battle_ = m_Session.GetBattle();
    const Vec2i size_ = GetWindowSizeInPixels();
    m_Ui.BeginPanel("COMMAND", {.Position = {12.0f, 12.0f}, .Width = 250.0f});
    std::ostringstream phase_;
    phase_ << BattlePhaseName(battle_.GetPhase()) << "  turn " << battle_.GetTurn() << "  tick "
           << battle_.GetTick();
    m_Ui.Label(phase_.str());
    m_Ui.Label(m_Session.PlayerSide() == 1 ? "Faction: Patriot" : "Faction: Crown");
    m_Ui.Label(m_Session.PlayerDelegated() ? "Orders: Delegated" : "Orders: Manual");
    if (m_Ui.Button(m_Session.PlayerDelegated() ? "Switch to Manual" : "Delegate remainder"))
        m_Session.SetPlayerDelegated(!m_Session.PlayerDelegated());
    m_Ui.Label("Brigade");
    RefreshView();
    for (const OwnUnitView& unit_ : m_CachedView.m_OwnUnits) {
        if (unit_.m_Brigade == m_SelectedBrigade || m_SelectedBrigade == 0) {
            m_SelectedBrigade = unit_.m_Brigade;
            break;
        }
    }
    std::ostringstream brigade_;
    brigade_ << "Selected brigade " << m_SelectedBrigade;
    m_Ui.Label(brigade_.str());
    if (m_Ui.Button("Brigade Advance") && m_SelectedBrigade != 0) {
        BrigadeOrder order_;
        order_.m_BrigadeId = m_SelectedBrigade;
        order_.m_Kind = BrigadeOrderKind::Advance;
        order_.m_Objective = battle_.State().GetObjective().m_Hex;
        const OrderValidation check_ = m_Session.QueueBrigadeOrder(order_);
        m_Status = check_.m_Ok ? "Brigade advance ordered"
                               : (check_.m_Issues.empty() ? "Brigade order rejected"
                                                          : check_.m_Issues.front().m_Message);
    }
    if (m_Ui.Button("Brigade Defend") && m_SelectedBrigade != 0) {
        BrigadeOrder order_;
        order_.m_BrigadeId = m_SelectedBrigade;
        order_.m_Kind = BrigadeOrderKind::Defend;
        order_.m_Objective = battle_.State().GetObjective().m_Hex;
        const OrderValidation check_ = m_Session.QueueBrigadeOrder(order_);
        m_Status = check_.m_Ok ? "Brigade defend ordered"
                               : (check_.m_Issues.empty() ? "Brigade order rejected"
                                                          : check_.m_Issues.front().m_Message);
    }
    if (m_Ui.Button("Brigade Reserve") && m_SelectedBrigade != 0) {
        BrigadeOrder order_;
        order_.m_BrigadeId = m_SelectedBrigade;
        order_.m_Kind = BrigadeOrderKind::HoldReserve;
        const OrderValidation check_ = m_Session.QueueBrigadeOrder(order_);
        m_Status = check_.m_Ok ? "Brigade reserve ordered"
                               : (check_.m_Issues.empty() ? "Brigade order rejected"
                                                          : check_.m_Issues.front().m_Message);
    }
    if (m_Ui.Button("Brigade Withdraw") && m_SelectedBrigade != 0) {
        BrigadeOrder order_;
        order_.m_BrigadeId = m_SelectedBrigade;
        order_.m_Kind = BrigadeOrderKind::Withdraw;
        const OrderValidation check_ = m_Session.QueueBrigadeOrder(order_);
        m_Status = check_.m_Ok ? "Brigade withdraw ordered"
                               : (check_.m_Issues.empty() ? "Brigade order rejected"
                                                          : check_.m_Issues.front().m_Message);
    }
    m_Ui.EndPanel();

    m_Ui.BeginPanel("UNIT", {.Position = {static_cast<f32>(size_.x) - 16.0f, 12.0f},
                             .Width = 248.0f,
                             .Pivot = {1.0f, 0.0f}});
    const OwnUnitView* selected_ = SelectedOwn();
    if (selected_ == nullptr)
        m_Ui.Label("Select a unit");
    else {
        m_Ui.Label(UnitLabel(*selected_));
        std::ostringstream stats_;
        stats_ << "Str " << selected_->m_Strength << "  Ammo " << selected_->m_Ammo << "  Rel "
               << selected_->m_ReloadCooldown;
        m_Ui.Label(stats_.str());
        std::ostringstream morale_;
        morale_ << MoraleBandName(selected_->m_MoraleBand) << "  Mor " << selected_->m_Morale
                << "  Coh " << selected_->m_Cohesion << "  Fat " << selected_->m_Fatigue;
        m_Ui.Label(morale_.str());
        std::ostringstream action_;
        action_ << ActionKindName(selected_->m_Action) << "  face " << selected_->m_Facing;
        if (selected_->m_Stalled)
            action_ << "  STALLED";
        if (selected_->m_Routed)
            action_ << "  ROUTED";
        m_Ui.Label(action_.str());
        if (m_View.m_HasPathDest) {
            const PathResult path_ = m_Session.PreviewMove(selected_->m_Id, m_View.m_PathDest);
            std::ostringstream eta_;
            eta_ << "Path ticks " << m_Session.EstimateMoveTicks(selected_->m_Id, path_);
            m_Ui.Label(eta_.str());
        }
    }
    m_Ui.Columns(2);
    if (m_Ui.Button("Hold"))
        QueueSimpleOrder(OrderKind::Hold);
    if (m_Ui.Button("Rally"))
        QueueSimpleOrder(OrderKind::Rally);
    if (m_Ui.Button("Line/Limber")) {
        if (selected_ != nullptr) {
            UnitOrder order_;
            order_.m_UnitId = selected_->m_Id;
            order_.m_Kind = OrderKind::Form;
            order_.m_Formation =
                selected_->m_Type == UnitType::Artillery ? Formation::Limbered : Formation::Line;
            const OrderValidation check_ = m_Session.QueueUnitOrder(order_);
            m_Status = check_.m_Ok ? "Formation ordered" : check_.m_Issues.front().m_Message;
        }
    }
    if (m_Ui.Button("Column/Deploy")) {
        if (selected_ != nullptr) {
            UnitOrder order_;
            order_.m_UnitId = selected_->m_Id;
            order_.m_Kind = OrderKind::Form;
            order_.m_Formation =
                selected_->m_Type == UnitType::Artillery ? Formation::Deployed : Formation::Column;
            const OrderValidation check_ = m_Session.QueueUnitOrder(order_);
            m_Status = check_.m_Ok ? "Formation ordered" : check_.m_Issues.front().m_Message;
        }
    }
    if (m_Ui.Button("Withdraw"))
        QueueSimpleOrder(OrderKind::Withdraw);
    if (m_Ui.Button("Hold Fire")) {
        if (selected_ != nullptr) {
            UnitOrder order_;
            order_.m_UnitId = selected_->m_Id;
            order_.m_Kind = OrderKind::Fire;
            order_.m_HoldFire = true;
            const OrderValidation check_ = m_Session.QueueUnitOrder(order_);
            m_Status = check_.m_Ok ? "Hold fire ordered"
                                   : (check_.m_Issues.empty() ? "Order rejected"
                                                              : check_.m_Issues.front().m_Message);
        }
    }
    m_Ui.Columns(1);
    if (m_Ui.Button("Commit turn"))
        TryCommit();
    if (m_ConfirmUnset)
        m_Ui.Label("No orders set. Press Commit again to confirm.");
    if (!m_Status.empty())
        m_Ui.Label(m_Status);
    m_Ui.EndPanel();
}

void NationUnbornApp::DrawHud(Renderer2D& renderer)
{
    const Vec2i size_ = GetWindowSizeInPixels();
    renderer.FillRect({0.0f, static_cast<f32>(size_.y) - 92.0f}, {static_cast<f32>(size_.x), 92.0f},
                      {0.05f, 0.07f, 0.08f, 0.88f});
    renderer.DrawString(m_Font, "Event timeline", {12.0f, static_cast<f32>(size_.y) - 86.0f},
                        HudText(), 1.0f);
    const std::vector<std::string>& timeline_ = m_Session.Timeline();
    const std::size_t start_ = timeline_.size() > 4 ? timeline_.size() - 4 : 0;
    f32 y_ = static_cast<f32>(size_.y) - 68.0f;
    for (std::size_t i_ = start_; i_ < timeline_.size(); ++i_) {
        renderer.DrawString(m_Font, timeline_[i_], {12.0f, y_}, HudText(), 0.9f);
        y_ += 14.0f;
    }
    renderer.DrawString(m_Font, "LMB select  RMB order  Wheel zoom  MMB/WASD pan  Space commit",
                        {12.0f, static_cast<f32>(size_.y) - 16.0f}, {0.7f, 0.75f, 0.7f, 1.0f},
                        0.85f);
}

void NationUnbornApp::DrawSetup(Renderer2D& renderer)
{
    (void)renderer;
}

void NationUnbornApp::DrawReport(Renderer2D& renderer)
{
    const BattleReport report_ = m_Session.Report();
    const Vec2 origin_{280.0f, 140.0f};
    renderer.FillPanel(origin_, {520.0f, 200.0f}, {0.06f, 0.08f, 0.09f, 0.94f},
                       {0.35f, 0.85f, 0.55f, 1.0f});
    f32 y_ = origin_.y + 12.0f;
    renderer.DrawString(m_Font, "After-action report", {origin_.x + 16.0f, y_}, HudText());
    y_ += 22.0f;
    std::ostringstream line_;
    line_ << BattleResultName(report_.m_Outcome.m_Result) << " winner "
          << report_.m_Outcome.m_WinnerSide << " " << report_.m_Outcome.m_Reason;
    renderer.DrawString(m_Font, line_.str(), {origin_.x + 16.0f, y_}, HudText(), 0.9f);
    y_ += 20.0f;
    for (const SideLedger& side_ : report_.m_Sides) {
        std::ostringstream row_;
        row_ << "Side " << side_.m_Side << " fit " << side_.m_FitActive << " routed "
             << side_.m_FitRouted << " withdrawn " << side_.m_WithdrawnAlive << " lost "
             << side_.m_OutOfFight;
        renderer.DrawString(m_Font, row_.str(), {origin_.x + 16.0f, y_}, HudText(), 0.85f);
        y_ += 18.0f;
    }
    renderer.DrawString(m_Font, "Hash " + FormatContentHash(m_Session.Hash()),
                        {origin_.x + 16.0f, y_}, HudText(), 0.85f);
}

void NationUnbornApp::IssueContextualOrder(Hex hex)
{
    const OwnUnitView* selected_ = SelectedOwn();
    if (selected_ == nullptr)
        return;
    RefreshView();
    const VisibleEnemyView* enemy_ = nullptr;
    for (const VisibleEnemyView& candidate_ : m_CachedView.m_VisibleEnemies) {
        if (candidate_.m_Hex == hex)
            enemy_ = &candidate_;
    }
    UnitOrder order_;
    order_.m_UnitId = selected_->m_Id;
    if (enemy_ != nullptr) {
        const i32 dist_ = Distance(selected_->m_Hex, enemy_->m_Hex);
        if (dist_ <= 1) {
            order_.m_Kind = OrderKind::Charge;
            order_.m_TargetId = enemy_->m_Id;
        } else {
            order_.m_Kind = OrderKind::Fire;
            order_.m_TargetId = enemy_->m_Id;
        }
    } else {
        const PathResult path_ = m_Session.PreviewMove(selected_->m_Id, hex);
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
                           : check_.m_Issues.front().m_Message;
}

void NationUnbornApp::QueueSimpleOrder(OrderKind kind)
{
    const OwnUnitView* selected_ = SelectedOwn();
    if (selected_ == nullptr)
        return;
    UnitOrder order_;
    order_.m_UnitId = selected_->m_Id;
    order_.m_Kind = kind;
    if (kind == OrderKind::Withdraw) {
        const Scenario& scenario_ = m_Session.ScenarioDef();
        Hex dest_ = selected_->m_Hex;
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

void NationUnbornApp::TryCommit()
{
    if (m_Session.GetBattle().GetPhase() != BattlePhase::Planning)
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
    if (m_Session.GetBattle().GetPhase() == BattlePhase::Finished)
        m_Status = "Battle finished";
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
    if (m_Session.IsLoaded())
        *out_ << "hash " << FormatContentHash(m_Session.Hash()) << " phase "
              << BattlePhaseName(m_Session.GetBattle().GetPhase()) << "\n";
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
