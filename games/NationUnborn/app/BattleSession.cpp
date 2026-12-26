#include "BattleSession.h"

#include "NationUnborn/BattleRunner.h"
#include "NationUnborn/Events.h"
#include "NationUnborn/Hash.h"
#include "NationUnborn/Hex.h"
#include "NationUnborn/Movement.h"

#include <algorithm>
#include <optional>
#include <sstream>

namespace NationUnborn {

namespace {

std::string EventLine(const BattleEvent& event)
{
    std::ostringstream out_;
    out_ << "T" << event.m_Turn << "." << event.m_Tick << " " << EventKindName(event.m_Kind);
    if (event.m_UnitId != 0)
        out_ << " u" << event.m_UnitId;
    if (event.m_OtherId != 0)
        out_ << " ->" << event.m_OtherId;
    if (!event.m_Code.empty())
        out_ << " " << event.m_Code;
    if (event.m_Amount != 0)
        out_ << " " << event.m_Amount;
    return out_.str();
}

i32 OtherSide(const Scenario& scenario, i32 side)
{
    for (const FactionDef& faction_ : scenario.m_Factions) {
        if (faction_.m_Id != side)
            return faction_.m_Id;
    }
    return 0;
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
    return true;
}

FactionView BattleSession::PlayerView() const
{
    return m_Battle->GetView(m_PlayerSide);
}

bool BattleSession::HasPlayerOrders() const
{
    return !m_Draft.m_Orders.empty() || !m_Draft.m_BrigadeOrders.empty();
}

void BattleSession::ClearDraft()
{
    m_Draft = OrderSet{};
    RebuildDraftHeader();
}

void BattleSession::CancelUnitOrders(i32 unitId)
{
    std::vector<UnitOrder> kept_;
    for (const UnitOrder& order_ : m_Draft.m_Orders) {
        if (order_.m_UnitId != unitId)
            kept_.push_back(order_);
    }
    m_Draft.m_Orders = kept_;
}

OrderValidation BattleSession::QueueUnitOrder(const UnitOrder& order)
{
    CancelUnitOrders(order.m_UnitId);
    m_Draft.m_Orders.push_back(order);
    RebuildDraftHeader();
    const OrderValidation check_ = m_Battle->ValidateOrders(m_PlayerSide, m_Draft);
    if (!check_.m_Ok)
        CancelUnitOrders(order.m_UnitId);
    return check_;
}

OrderValidation BattleSession::QueueBrigadeOrder(const BrigadeOrder& order)
{
    std::vector<BrigadeOrder> kept_;
    for (const BrigadeOrder& existing_ : m_Draft.m_BrigadeOrders) {
        if (existing_.m_BrigadeId != order.m_BrigadeId)
            kept_.push_back(existing_);
    }
    kept_.push_back(order);
    m_Draft.m_BrigadeOrders = kept_;
    RebuildDraftHeader();
    const OrderValidation check_ = m_Battle->ValidateOrders(m_PlayerSide, m_Draft);
    if (!check_.m_Ok) {
        std::vector<BrigadeOrder> reverted_;
        for (const BrigadeOrder& existing_ : m_Draft.m_BrigadeOrders) {
            if (existing_.m_BrigadeId != order.m_BrigadeId)
                reverted_.push_back(existing_);
        }
        m_Draft.m_BrigadeOrders = reverted_;
    }
    return check_;
}

PathResult BattleSession::PreviewMove(i32 unitId, Hex dest) const
{
    return m_Battle->PreviewPath(m_PlayerSide, unitId, dest);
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
    const std::vector<BattleEvent> events_ = m_Battle->GetViewEvents(m_PlayerSide);
    for (std::size_t i_ = m_SeenEvents; i_ < events_.size(); ++i_)
        PushTimeline(events_[i_]);
    m_SeenEvents = events_.size();
    return true;
}

void BattleSession::ResolveImmediately()
{
    if (m_Battle->GetPhase() == BattlePhase::Resolving)
        m_Battle->RunUntilPlanningOrEnd();
}

bool BattleSession::ApplyCommittedTrace(const std::vector<CommittedTurn>& turns, std::string& error)
{
    for (const CommittedTurn& turn_ : turns) {
        if (!ApplyCommittedTurn(*m_Battle, turn_, error))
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
    m_Battle = std::make_unique<Battle>(ran_.m_State);
    return true;
}

void BattleSession::RebuildDraftHeader()
{
    m_Draft.m_Side = m_PlayerSide;
    m_Draft.m_Turn = m_Battle == nullptr ? 0 : m_Battle->GetTurn();
    m_Draft.m_Revision += 1;
}

void BattleSession::PushTimeline(const BattleEvent& event)
{
    m_Timeline.push_back(EventLine(event));
    if (m_Timeline.size() > 80)
        m_Timeline.erase(m_Timeline.begin());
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

} // namespace NationUnborn
