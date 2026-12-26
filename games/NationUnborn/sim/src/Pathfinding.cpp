#include "NationUnborn/Pathfinding.h"

#include <algorithm>
#include <limits>
#include <map>
#include <set>

namespace NationUnborn {

namespace {

struct NodeKey {
    i32 m_Cost = 0;
    i32 m_Q = 0;
    i32 m_R = 0;

    bool operator<(const NodeKey& other) const
    {
        if (m_Cost != other.m_Cost)
            return m_Cost < other.m_Cost;
        if (m_Q != other.m_Q)
            return m_Q < other.m_Q;
        return m_R < other.m_R;
    }
};

bool IsBlocked(Hex hex, const std::vector<Hex>& blocked)
{
    for (const Hex cell_ : blocked) {
        if (cell_ == hex)
            return true;
    }
    return false;
}

} // namespace

PathResult FindPath(const Scenario& scenario, const RulesProfile& rules, const PathQuery& query)
{
    PathResult result_;
    if (!scenario.Contains(query.m_Start) || !scenario.Contains(query.m_Goal))
        return result_;
    if (!rules.IsPassable(scenario.TerrainAt(query.m_Start)) ||
        !rules.IsPassable(scenario.TerrainAt(query.m_Goal)))
        return result_;
    if (IsBlocked(query.m_Goal, query.m_Blocked) && query.m_Goal != query.m_Start)
        return result_;

    if (query.m_Start == query.m_Goal) {
        result_.m_Found = true;
        result_.m_Hexes.push_back(query.m_Start);
        result_.m_Cost = 0;
        return result_;
    }

    const i32 inf_ = std::numeric_limits<i32>::max() / 4;
    std::map<std::pair<i32, i32>, i32> best_;
    std::map<std::pair<i32, i32>, Hex> parent_;
    std::set<NodeKey> open_;

    const auto keyOf_ = [](Hex hex) { return std::pair<i32, i32>{hex.m_Q, hex.m_R}; };

    best_[keyOf_(query.m_Start)] = 0;
    open_.insert(NodeKey{0, query.m_Start.m_Q, query.m_Start.m_R});

    while (!open_.empty()) {
        const NodeKey currentKey_ = *open_.begin();
        open_.erase(open_.begin());
        const Hex current_{currentKey_.m_Q, currentKey_.m_R};
        const i32 currentCost_ = currentKey_.m_Cost;
        const auto bestIt_ = best_.find(keyOf_(current_));
        if (bestIt_ == best_.end() || bestIt_->second != currentCost_)
            continue;
        if (current_ == query.m_Goal)
            break;

        for (i32 dir_ = 0; dir_ < kFacingCount; ++dir_) {
            const Hex next_ = Neighbor(current_, dir_);
            if (!scenario.Contains(next_))
                continue;
            const Terrain terrain_ = scenario.TerrainAt(next_);
            if (!rules.IsPassable(terrain_))
                continue;
            if (IsBlocked(next_, query.m_Blocked) && next_ != query.m_Goal)
                continue;
            const i32 step_ = rules.MoveCost(terrain_);
            if (step_ <= 0)
                continue;
            if (currentCost_ > inf_ - step_)
                continue;
            const i32 nextCost_ = currentCost_ + step_;
            const auto nextBest_ = best_.find(keyOf_(next_));
            if (nextBest_ != best_.end() && nextCost_ >= nextBest_->second)
                continue;
            if (nextBest_ != best_.end())
                open_.erase(NodeKey{nextBest_->second, next_.m_Q, next_.m_R});
            best_[keyOf_(next_)] = nextCost_;
            parent_[keyOf_(next_)] = current_;
            open_.insert(NodeKey{nextCost_, next_.m_Q, next_.m_R});
        }
    }

    const auto goalBest_ = best_.find(keyOf_(query.m_Goal));
    if (goalBest_ == best_.end())
        return result_;

    std::vector<Hex> rev_;
    Hex walk_ = query.m_Goal;
    rev_.push_back(walk_);
    while (walk_ != query.m_Start) {
        const auto parentIt_ = parent_.find(keyOf_(walk_));
        if (parentIt_ == parent_.end())
            return PathResult{};
        walk_ = parentIt_->second;
        rev_.push_back(walk_);
    }
    std::reverse(rev_.begin(), rev_.end());
    result_.m_Found = true;
    result_.m_Hexes = std::move(rev_);
    result_.m_Cost = goalBest_->second;
    return result_;
}

} // namespace NationUnborn
