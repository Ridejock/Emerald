#include "BattleSession.h"

#include "NationUnborn/BattleRunner.h"
#include "NationUnborn/Events.h"
#include "NationUnborn/Hash.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Movement.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <sstream>

namespace NationUnborn {

namespace {

i32 OtherSide(const Scenario& scenario, i32 side)
{
    for (const FactionDef& faction_ : scenario.m_Factions) {
        if (faction_.m_Id != side)
            return faction_.m_Id;
    }
    return 0;
}

bool IsNoisyEvent(EventKind kind)
{
    return kind == EventKind::TickStarted || kind == EventKind::TickEnded ||
           kind == EventKind::VisibilityUpdated || kind == EventKind::FatigueChanged;
}

std::string ActionCodeText(const std::string& code)
{
    if (code == "hold")
        return "holding";
    if (code == "face")
        return "changing facing";
    if (code == "form")
        return "changing formation";
    if (code == "move")
        return "moving";
    if (code == "withdraw")
        return "withdrawing";
    if (code == "fire")
        return "firing";
    if (code == "charge")
        return "charging";
    if (code == "rally")
        return "rallying";
    if (code == "rout")
        return "routing";
    if (code.empty())
        return "an action";
    return code;
}

const char* MoraleBandLogLabel(MoraleBand band)
{
    switch (band) {
    case MoraleBand::Steady:
        return "Steady (-)";
    case MoraleBand::Shaken:
        return "Shaken (!)";
    case MoraleBand::Disordered:
        return "Disordered (!!)";
    case MoraleBand::Breaking:
        return "Breaking (!!!)";
    case MoraleBand::Routed:
        return "Routed (retreat)";
    }
    return "unknown";
}

std::string ReasonText(const std::string& reason)
{
    if (reason == "objective_held")
        return "Objective held";
    if (reason == "time_cap_strength")
        return "Time cap decided by remaining strength";
    if (reason == "time_cap_objective")
        return "Time cap decided by objective control";
    if (reason == "army_destroyed")
        return "Opposing army destroyed";
    if (reason == "army_routed")
        return "Opposing army routed";
    if (reason == "mutual_destruction")
        return "Both armies destroyed";
    if (reason == "mutual_rout")
        return "Both armies routed";
    if (reason == "simultaneous_terminal")
        return "Both sides met a victory condition at the same time, so the battle is a draw";
    if (reason.empty())
        return "Battle ended";
    return reason;
}

} // namespace

bool BattleSession::Load(const SessionLoadOptions& options, std::string& error)
{
    m_Options = options;
    m_Timeline.clear();
    m_LastError.clear();
    const std::string root_ =
        options.m_ContentRoot.empty() ? DefaultContentRoot() : options.m_ContentRoot;
    const RulesLoadResult rules_ = LoadRulesFromFile(root_ + "/rules/phase1_default_v1.json");
    if (!rules_.m_Ok) {
        error = "failed to load rules";
        return false;
    }
    m_Rules = rules_.m_Rules;
    const std::string scenarioPath_ =
        options.m_Fixture == SessionFixture::Playtest
            ? root_ + "/scenarios/synthetic_bilateral_playtest_v1.json"
            : root_ + "/scenarios/synthetic_bilateral_v1.json";
    ScenarioLoadResult scenario_ = LoadScenarioFromFile(scenarioPath_, m_Rules);
    if (!scenario_.m_Ok) {
        error = "failed to load scenario";
        return false;
    }
    m_Scenario = scenario_.m_Scenario;
    if (options.m_HasSeed) {
        m_Scenario.m_Seed = options.m_Seed;
        m_Scenario.m_ContentHash = ComputeScenarioHash(m_Scenario);
    }
    ApplyScenarioObjectiveHold(m_Rules, m_Scenario);

    const AiLoadResult ai_ = LoadAiFromFile(root_ + "/ai/phase1_ai_v1.json");
    if (!ai_.m_Ok) {
        error = "failed to load AI profile";
        return false;
    }
    m_Ai = ai_.m_Profile;
    if (FindPreset(options.m_PlayerPreset) == nullptr ||
        FindPreset(options.m_OpponentPreset) == nullptr) {
        error = "unknown AI preset";
        return false;
    }

    const BattleLoadResult loaded_ = StartBattle(m_Rules, m_Scenario);
    if (!loaded_.m_Ok) {
        error = "failed to start battle";
        return false;
    }
    m_Battle = std::make_unique<Battle>(loaded_.m_State);
    m_PlayerSide = options.m_PlayerSide;
    m_OpponentSide = OtherSide(m_Scenario, m_PlayerSide);
    if (m_OpponentSide == 0) {
        error = "scenario needs two factions";
        return false;
    }
    m_PlayerDelegated = options.m_PlayerDelegated;
    ClearDraft();
    m_SeenEvents = 0;
    m_LastMoraleBands.clear();
    m_MoraleBandsReady = false;
    SyncTimeline();
    return true;
}

bool BattleSession::CanEditOrders() const
{
    return m_Battle != nullptr && m_Battle->GetPhase() == BattlePhase::Planning;
}

FactionView BattleSession::PlayerView() const
{
    return m_Battle->GetView(m_PlayerSide);
}

bool BattleSession::HasPlayerOrders() const
{
    return !m_Draft.m_Orders.empty() || !m_Draft.m_BrigadeOrders.empty();
}

std::vector<UnitOrder> BattleSession::UnitQueue(i32 unitId) const
{
    std::vector<UnitOrder> queue_;
    for (const UnitOrder& order_ : m_Draft.m_Orders) {
        if (order_.m_UnitId == unitId)
            queue_.push_back(order_);
    }
    return queue_;
}

void BattleSession::ClearDraft()
{
    m_Draft = OrderSet{};
    RebuildDraftHeader();
}

void BattleSession::CancelUnitOrders(i32 unitId)
{
    if (!CanEditOrders())
        return;
    std::vector<UnitOrder> kept_;
    for (const UnitOrder& order_ : m_Draft.m_Orders) {
        if (order_.m_UnitId != unitId)
            kept_.push_back(order_);
    }
    m_Draft.m_Orders = kept_;
}

void BattleSession::CancelLastUnitOrder(i32 unitId)
{
    if (!CanEditOrders())
        return;
    for (std::size_t i_ = m_Draft.m_Orders.size(); i_ > 0; --i_) {
        if (m_Draft.m_Orders[i_ - 1].m_UnitId == unitId) {
            m_Draft.m_Orders.erase(m_Draft.m_Orders.begin() + static_cast<std::ptrdiff_t>(i_ - 1));
            return;
        }
    }
}

OrderValidation BattleSession::QueueUnitOrder(const UnitOrder& order)
{
    OrderValidation result_;
    if (!CanEditOrders()) {
        result_.m_Ok = false;
        result_.m_Issues.push_back(OrderIssue{
            "not_planning", "orders can be drafted only during planning", order.m_UnitId, 0});
        return result_;
    }
    const OrderSet previous_ = m_Draft;
    if (QueuedActionCount(order.m_UnitId) >= m_Rules.m_MaxActionsPerUnit) {
        result_.m_Ok = false;
        result_.m_Issues.push_back(
            OrderIssue{"too_many_actions", "unit exceeds max_actions_per_unit", order.m_UnitId, 0});
        return result_;
    }
    UnitOrder queued_ = order;
    const bool moveNeedsPath_ = queued_.m_Kind == OrderKind::Move && queued_.m_Path.empty();
    const bool withdrawNeedsPath_ = queued_.m_Kind == OrderKind::Withdraw &&
                                    queued_.m_Path.empty() && queued_.m_Destination != Hex{};
    if (moveNeedsPath_ || withdrawNeedsPath_) {
        const PathResult path_ = PreviewMove(queued_.m_UnitId, queued_.m_Destination);
        if (path_.m_Found)
            queued_.m_Path = path_.m_Hexes;
    }
    m_Draft.m_Orders.push_back(queued_);
    RebuildDraftHeader();
    result_ = m_Battle->ValidateOrders(m_PlayerSide, m_Draft);
    if (!result_.m_Ok)
        m_Draft = previous_;
    return result_;
}

OrderValidation BattleSession::QueueBrigadeOrder(const BrigadeOrder& order)
{
    OrderValidation result_;
    if (!CanEditOrders()) {
        result_.m_Ok = false;
        result_.m_Issues.push_back(OrderIssue{
            "not_planning", "orders can be drafted only during planning", 0, order.m_BrigadeId});
        return result_;
    }
    const OrderSet previous_ = m_Draft;
    std::vector<BrigadeOrder> kept_;
    for (const BrigadeOrder& existing_ : m_Draft.m_BrigadeOrders) {
        if (existing_.m_BrigadeId != order.m_BrigadeId)
            kept_.push_back(existing_);
    }
    kept_.push_back(order);
    m_Draft.m_BrigadeOrders = kept_;
    RebuildDraftHeader();
    result_ = m_Battle->ValidateOrders(m_PlayerSide, m_Draft);
    if (!result_.m_Ok)
        m_Draft = previous_;
    return result_;
}

Hex BattleSession::PredictedHex(i32 unitId) const
{
    const UnitState* unit_ = m_Battle->State().FindUnit(unitId);
    Hex hex_ = unit_ == nullptr ? Hex{} : unit_->m_Hex;
    for (const UnitOrder& order_ : m_Draft.m_Orders) {
        if (order_.m_UnitId != unitId)
            continue;
        if (order_.m_Kind == OrderKind::Move) {
            // Hex{0,0} is a legal destination. Move orders always carry an
            // explicit hex, so the origin must not be treated as unset.
            hex_ = order_.m_Destination;
        } else if (order_.m_Kind == OrderKind::Withdraw) {
            if (!order_.m_Path.empty())
                hex_ = order_.m_Path.back();
            else if (order_.m_Destination != Hex{})
                hex_ = order_.m_Destination;
        }
    }
    return hex_;
}

Formation BattleSession::PredictedFormation(i32 unitId) const
{
    const UnitState* unit_ = m_Battle->State().FindUnit(unitId);
    Formation formation_ = unit_ == nullptr ? Formation::Line : unit_->m_Formation;
    for (const UnitOrder& order_ : m_Draft.m_Orders) {
        if (order_.m_UnitId == unitId && order_.m_Kind == OrderKind::Form)
            formation_ = order_.m_Formation;
    }
    return formation_;
}

PathResult BattleSession::PreviewMove(i32 unitId, Hex dest) const
{
    return m_Battle->PreviewPathFrom(m_PlayerSide, unitId, PredictedHex(unitId), dest);
}

i32 BattleSession::EstimateMoveTicks(i32 unitId, const PathResult& path) const
{
    const UnitState* unit_ = m_Battle->State().FindUnit(unitId);
    if (unit_ == nullptr || !path.m_Found)
        return 0;
    i32 ticks_ = 0;
    Hex cursor_ = unit_->m_Hex;
    i32 facing_ = unit_->m_Facing;
    for (const Hex hex_ : path.m_Hexes) {
        if (hex_ == cursor_)
            continue;
        const std::optional<i32> dir_ = DirectionToNeighbor(cursor_, hex_);
        if (dir_.has_value())
            ticks_ += RotateDurationTicks(m_Rules, unit_->m_Formation, facing_, *dir_);
        ticks_ += MoveDurationTicks(m_Rules, unit_->m_Formation, m_Scenario.TerrainAt(hex_),
                                    unit_->m_Fatigue);
        if (dir_.has_value())
            facing_ = *dir_;
        cursor_ = hex_;
    }
    return ticks_;
}

bool BattleSession::CommitPlanning(bool confirmUnset, std::string& error)
{
    if (m_Battle->GetPhase() != BattlePhase::Planning) {
        error = "not in planning";
        return false;
    }
    if (!HasPlayerOrders() && !confirmUnset && !m_PlayerDelegated) {
        error = "confirm unset orders";
        return false;
    }

    const OrderSet player_ = BuildPlayerOrders();
    ImmediateController opponent_(m_OpponentSide,
                                  TacticalAi(*FindPreset(m_Options.m_OpponentPreset)));
    const OrderSet opposing_ = opponent_.Plan(*m_Battle);
    if (!m_Battle->SetDraftOrders(player_).m_Ok) {
        error = "player orders failed validation";
        return false;
    }
    if (!m_Battle->SetDraftOrders(opposing_).m_Ok) {
        error = "opponent orders failed validation";
        return false;
    }
    if (!m_Battle->CommitSide(player_.m_Side) || !m_Battle->CommitSide(opposing_.m_Side)) {
        error = "commit failed";
        return false;
    }
    ClearDraft();
    SyncTimeline();
    return true;
}

bool BattleSession::StepResolutionTick(std::string& error)
{
    if (m_Battle->GetPhase() != BattlePhase::Resolving) {
        error = "not resolving";
        return false;
    }
    const std::vector<BattleEvent> tickEvents_ = m_Battle->StepTick();
    (void)tickEvents_;
    SyncTimeline();
    return true;
}

void BattleSession::ResolveTicksWithTimeline()
{
    if (m_Battle == nullptr)
        return;
    while (m_Battle->GetPhase() == BattlePhase::Resolving) {
        const std::vector<BattleEvent> tickEvents_ = m_Battle->StepTick();
        (void)tickEvents_;
        SyncTimeline();
    }
}

void BattleSession::ResolveImmediately()
{
    ResolveTicksWithTimeline();
}

void BattleSession::ResetTimelineTracking()
{
    m_Timeline.clear();
    m_SeenEvents = 0;
    m_LastMoraleBands.clear();
    m_MoraleBandsReady = false;
}

void BattleSession::SyncTimeline()
{
    if (m_Battle == nullptr)
        return;
    const std::vector<BattleEvent> events_ = m_Battle->GetViewEvents(m_PlayerSide);
    if (m_SeenEvents > events_.size()) {
        m_Timeline.clear();
        m_SeenEvents = 0;
    }
    for (std::size_t i_ = m_SeenEvents; i_ < events_.size(); ++i_) {
        if (IsNoisyEvent(events_[i_].m_Kind))
            continue;
        m_Timeline.push_back(FormatEvent(events_[i_]));
    }
    m_SeenEvents = events_.size();

    const FactionView view_ = PlayerView();
    for (const OwnUnitView& unit_ : view_.m_OwnUnits) {
        const auto previous_ = m_LastMoraleBands.find(unit_.m_Id);
        if (m_MoraleBandsReady && previous_ != m_LastMoraleBands.end() &&
            previous_->second != unit_.m_MoraleBand) {
            std::ostringstream line_;
            line_ << "Turn " << m_Battle->GetTurn() << " - Unit " << unit_.m_Id;
            if (static_cast<u8>(unit_.m_MoraleBand) > static_cast<u8>(previous_->second))
                line_ << " morale dropped to ";
            else
                line_ << " morale recovered to ";
            line_ << MoraleBandLogLabel(unit_.m_MoraleBand) << ".";
            m_Timeline.push_back(line_.str());
        }
        m_LastMoraleBands[unit_.m_Id] = unit_.m_MoraleBand;
    }
    m_MoraleBandsReady = true;
}

bool BattleSession::ApplyCommittedTurnStepped(const CommittedTurn& turn, std::string& error)
{
    if (m_Battle->GetPhase() != BattlePhase::Planning) {
        error = "committed turn applied outside planning";
        return false;
    }
    if (m_Battle->GetTurn() != turn.m_Turn) {
        error = "committed turn does not match battle turn";
        return false;
    }
    for (const OrderSet& orders_ : turn.m_Sides) {
        if (!orders_.m_Orders.empty() || !orders_.m_BrigadeOrders.empty() ||
            orders_.m_Revision != 0) {
            const OrderValidation draft_ = m_Battle->SetDraftOrders(orders_);
            if (!draft_.m_Ok) {
                error = "committed orders failed validation";
                return false;
            }
        }
        if (!m_Battle->CommitSide(orders_.m_Side)) {
            error = "failed to commit faction";
            return false;
        }
    }
    ResolveTicksWithTimeline();
    return m_Battle->GetPhase() != BattlePhase::Resolving;
}

bool BattleSession::ApplyCommittedTrace(const std::vector<CommittedTurn>& turns, std::string& error)
{
    for (const CommittedTurn& turn_ : turns) {
        if (!ApplyCommittedTurnStepped(turn_, error))
            return false;
    }
    return true;
}

bool BattleSession::RunDelegatedToEnd(std::string& error)
{
    m_PlayerDelegated = true;
    i32 guard_ = 0;
    while (m_Battle->GetPhase() == BattlePhase::Planning) {
        if (!CommitPlanning(true, error))
            return false;
        ResolveImmediately();
        guard_ += 1;
        if (guard_ > m_Rules.m_Objective.m_TimeCapTurns + 2) {
            error = "delegated battle exceeded time cap";
            return false;
        }
    }
    SyncTimeline();
    return m_Battle->GetPhase() == BattlePhase::Finished;
}

ContentHash BattleSession::Hash() const
{
    return m_Battle->CanonicalHash();
}

BattleReport BattleSession::Report() const
{
    return m_Battle->GetReport();
}

ReplayFile BattleSession::MakeReplayFile() const
{
    return MakeReplay(m_Rules, m_Scenario, m_Battle->State());
}

bool BattleSession::SaveReplay(const std::string& path, std::string& error) const
{
    return SaveReplayToFile(MakeReplayFile(), path, error);
}

bool BattleSession::LoadReplay(const std::string& path, std::string& error)
{
    const ReplayLoadResult replay_ = LoadReplayFromFile(path);
    if (!replay_.m_Ok) {
        error = "failed to load replay";
        return false;
    }
    const ReplayRunResult ran_ = ReplayBattle(m_Rules, m_Scenario, replay_.m_Replay);
    if (!ran_.m_Ok) {
        error = "replay rejected or hash mismatch";
        return false;
    }

    Scenario seeded_ = m_Scenario;
    seeded_.m_Seed = replay_.m_Replay.m_Seed;
    seeded_.m_ContentHash = ComputeScenarioHash(seeded_);
    const BattleLoadResult loaded_ = StartBattle(m_Rules, seeded_);
    if (!loaded_.m_Ok) {
        error = "failed to restart battle for replay";
        return false;
    }
    m_Scenario = seeded_;
    m_Battle = std::make_unique<Battle>(loaded_.m_State);
    ClearDraft();
    ResetTimelineTracking();
    SyncTimeline();
    for (const CommittedTurn& turn_ : replay_.m_Replay.m_CommittedTurns) {
        if (!ApplyCommittedTurnStepped(turn_, error))
            return false;
    }
    if (m_Battle->CanonicalHash() != ran_.m_FinalHash) {
        error = "replay rejected or hash mismatch";
        return false;
    }
    return true;
}

void BattleSession::RebuildDraftHeader()
{
    m_Draft.m_Side = m_PlayerSide;
    m_Draft.m_Turn = m_Battle == nullptr ? 0 : m_Battle->GetTurn();
    m_Draft.m_Revision += 1;
}

OrderSet BattleSession::BuildPlayerOrders()
{
    RebuildDraftHeader();
    if (m_PlayerDelegated) {
        DelegatedController controller_(m_PlayerSide,
                                        TacticalAi(*FindPreset(m_Options.m_PlayerPreset)));
        if (HasPlayerOrders())
            controller_.SetOverrideOrders(m_Draft);
        return controller_.Plan(*m_Battle);
    }
    ManualController controller_(m_PlayerSide, TacticalAi(*FindPreset(m_Options.m_PlayerPreset)));
    if (HasPlayerOrders())
        controller_.SetManualOrders(m_Draft);
    return controller_.Plan(*m_Battle);
}

const AiPreset* BattleSession::FindPreset(const std::string& name) const
{
    return m_Ai.FindPreset(name);
}

i32 BattleSession::QueuedActionCount(i32 unitId) const
{
    i32 count_ = 0;
    for (const UnitOrder& order_ : m_Draft.m_Orders) {
        if (order_.m_UnitId == unitId)
            count_ += 1;
    }
    return count_;
}

std::string BattleSession::FactionName(i32 side) const
{
    for (const FactionDef& faction_ : m_Scenario.m_Factions) {
        if (faction_.m_Id == side)
            return faction_.m_Name;
    }
    return "Unknown";
}

std::string BattleSession::FormatEvent(const BattleEvent& event) const
{
    std::ostringstream out_;
    out_ << "Turn " << event.m_Turn << " - ";
    switch (event.m_Kind) {
    case EventKind::OrdersCommitted:
        out_ << "Both sides committed orders.";
        break;
    case EventKind::PlanningStarted:
        out_ << "Planning started.";
        break;
    case EventKind::MoveAccepted:
        out_ << "Unit " << event.m_UnitId << " moved to (" << event.m_Hex.m_Q << ","
             << event.m_Hex.m_R << ").";
        break;
    case EventKind::MoveBlocked:
        out_ << "Unit " << event.m_UnitId << " was blocked at (" << event.m_Hex.m_Q << ","
             << event.m_Hex.m_R << ").";
        break;
    case EventKind::Conflict:
        out_ << "Movement conflict at (" << event.m_Hex.m_Q << "," << event.m_Hex.m_R << ").";
        break;
    case EventKind::Stalled:
        out_ << "Unit " << event.m_UnitId << " is stalled.";
        break;
    case EventKind::FacingChanged:
        out_ << "Unit " << event.m_UnitId << " changed facing.";
        break;
    case EventKind::FormationChanged:
        out_ << "Unit " << event.m_UnitId << " changed formation.";
        break;
    case EventKind::VolleyFired:
        out_ << "Unit " << event.m_UnitId << " fired at unit " << event.m_OtherId << ".";
        break;
    case EventKind::Casualties:
        out_ << "Unit " << event.m_UnitId << " lost " << event.m_Amount << " soldiers.";
        break;
    case EventKind::ChargeResolved:
        out_ << "Charge resolved between unit " << event.m_UnitId << " and unit " << event.m_OtherId
             << ".";
        break;
    case EventKind::MoraleChanged:
        out_ << "Unit " << event.m_UnitId << " morale is now " << event.m_Amount << ".";
        break;
    case EventKind::Routed:
        out_ << "Unit " << event.m_UnitId << " routed.";
        break;
    case EventKind::Rallied:
        out_ << "Unit " << event.m_UnitId << " rallied.";
        break;
    case EventKind::Withdrawn:
        out_ << "Unit " << event.m_UnitId << " withdrew from the field.";
        break;
    case EventKind::Destroyed:
        out_ << "Unit " << event.m_UnitId << " was destroyed.";
        break;
    case EventKind::ObjectiveHeld:
        out_ << FactionName(event.m_OtherId) << " holds the objective (" << event.m_Amount
             << " turn" << (event.m_Amount == 1 ? "" : "s") << ").";
        break;
    case EventKind::BattleEnded:
        out_ << "Battle ended: " << ReasonText(event.m_Code) << ".";
        break;
    case EventKind::ActionStarted:
        out_ << "Unit " << event.m_UnitId << " began " << ActionCodeText(event.m_Code) << ".";
        break;
    case EventKind::ActionCompleted:
        out_ << "Unit " << event.m_UnitId << " completed " << ActionCodeText(event.m_Code) << ".";
        break;
    case EventKind::OrderRejected:
        out_ << "An order was rejected.";
        break;
    case EventKind::RallyProgress:
        out_ << "Unit " << event.m_UnitId << " continues rallying.";
        break;
    default:
        out_ << EventKindName(event.m_Kind);
        if (event.m_UnitId != 0)
            out_ << " (unit " << event.m_UnitId << ")";
        out_ << ".";
        break;
    }
    return out_.str();
}

std::string BattleSession::FormatOrder(const UnitOrder& order) const
{
    std::ostringstream out_;
    switch (order.m_Kind) {
    case OrderKind::Move:
        out_ << "Move to (" << order.m_Destination.m_Q << ", " << order.m_Destination.m_R << ")";
        break;
    case OrderKind::Fire:
        if (order.m_HoldFire)
            out_ << "Hold fire";
        else
            out_ << "Fire at unit " << order.m_TargetId;
        break;
    case OrderKind::Charge:
        out_ << "Charge unit " << order.m_TargetId;
        break;
    case OrderKind::Form:
        out_ << "Change formation to " << FormationName(order.m_Formation);
        break;
    case OrderKind::Face:
        out_ << "Face direction " << order.m_Facing;
        break;
    case OrderKind::Withdraw:
        out_ << "Withdraw";
        if (order.m_Destination != Hex{})
            out_ << " to (" << order.m_Destination.m_Q << ", " << order.m_Destination.m_R << ")";
        break;
    case OrderKind::Rally:
        out_ << "Rally";
        break;
    case OrderKind::Hold:
        out_ << "Hold";
        break;
    }
    return out_.str();
}

std::string BattleSession::OutcomeReasonText() const
{
    if (m_Battle == nullptr)
        return {};
    return ReasonText(m_Battle->GetOutcome().m_Reason);
}

} // namespace NationUnborn
