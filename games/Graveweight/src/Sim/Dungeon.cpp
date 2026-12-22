#include "Sim/Dungeon.h"

#include <algorithm>
#include <cmath>
#include <queue>

#include <Emerald/Math/Math.h>
#include <Emerald/Physics/Collision.h>

#include "Sim/Rng.h"

namespace Graveweight {

namespace {

using Emerald::Aabb;
using Emerald::Circle;
using Emerald::Collide;
using Emerald::Distance;
using Emerald::Dot;
using Emerald::Vec2;

constexpr i32 kSlotCols = 4;
constexpr i32 kSlotRows = 3;
constexpr i32 kSlotCount = kSlotCols * kSlotRows;
constexpr i32 kSlotW = 22;
constexpr i32 kSlotH = 18;
constexpr i32 kMapPad = 2;
constexpr i32 kMaxAttempts = 24;
constexpr i32 kDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
constexpr i32 kDirs8[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};

struct Slot {
    i32 X = 0;
    i32 Y = 0;
};

i32 SlotIndex(i32 x, i32 y)
{
    return y * kSlotCols + x;
}

bool SlotInBounds(i32 x, i32 y)
{
    return x >= 0 && y >= 0 && x < kSlotCols && y < kSlotRows;
}

i32 AbsI(i32 value)
{
    return value < 0 ? -value : value;
}

bool WalkableKind(TileKind kind)
{
    return kind == TileKind::Floor || kind == TileKind::Corridor || kind == TileKind::Doorway;
}

void ShuffleSlots(std::vector<Slot>& slots, Rng& rng)
{
    for (usize i_ = slots.size(); i_ > 1; --i_) {
        const usize j_ = static_cast<usize>(rng.NextI32(0, static_cast<i32>(i_) - 1));
        std::swap(slots[i_ - 1], slots[j_]);
    }
}

RoomShape PickShape(Rng& rng, i32 roomIndex, i32 roomCount)
{
    if (roomIndex == 0)
        return RoomShape::LShape;
    if (roomIndex == 1)
        return RoomShape::Alcove;
    if (roomIndex == 2)
        return RoomShape::Wide;
    if (roomIndex == 3)
        return RoomShape::Tall;
    if (roomIndex == roomCount - 1)
        return RoomShape::Square;
    const i32 roll_ = rng.NextI32(0, 4);
    switch (roll_) {
    case 0:
        return RoomShape::Square;
    case 1:
        return RoomShape::Wide;
    case 2:
        return RoomShape::Tall;
    case 3:
        return RoomShape::LShape;
    default:
        return RoomShape::Alcove;
    }
}

} // namespace

const char* RoomTypeName(RoomType type)
{
    switch (type) {
    case RoomType::Start:
        return "START";
    case RoomType::Combat:
        return "COMBAT";
    case RoomType::Loot:
        return "LOOT";
    case RoomType::Boss:
        return "BOSS";
    }
    return "COMBAT";
}

const char* RoomShapeName(RoomShape shape)
{
    switch (shape) {
    case RoomShape::Square:
        return "SQUARE";
    case RoomShape::Wide:
        return "WIDE";
    case RoomShape::Tall:
        return "TALL";
    case RoomShape::LShape:
        return "L";
    case RoomShape::Alcove:
        return "ALCOVE";
    }
    return "SQUARE";
}

DungeonFloor DungeonFloor::Generate(u64 seed, DungeonConfig config)
{
    if (config.MinRooms < 1)
        config.MinRooms = 1;
    if (config.MaxRooms < config.MinRooms)
        config.MaxRooms = config.MinRooms;
    if (config.MaxRooms > kSlotCount)
        config.MaxRooms = kSlotCount;
    if (config.TileSize < 8.0f)
        config.TileSize = kDungeonTileSize;

    DungeonFloor best_{};
    for (i32 attempt_ = 0; attempt_ < kMaxAttempts; ++attempt_) {
        DungeonFloor floor_{};
        floor_.m_Seed = seed;
        floor_.m_TileSize = config.TileSize;
        floor_.m_Width = kMapPad * 2 + kSlotCols * kSlotW;
        floor_.m_Height = kMapPad * 2 + kSlotRows * kSlotH;
        floor_.m_Tiles.assign(static_cast<usize>(floor_.m_Width * floor_.m_Height), TileKind::Void);
        floor_.m_RoomIds.assign(static_cast<usize>(floor_.m_Width * floor_.m_Height), static_cast<i16>(-1));

        Rng rng_(MixSeed(seed, static_cast<u64>(attempt_) + 1u));
        const i32 roomCount_ = rng_.NextI32(config.MinRooms, config.MaxRooms);

        std::vector<u8> occupied_(static_cast<usize>(kSlotCount), 0);
        std::vector<Slot> chosen_;
        const i32 startSlotX_ = rng_.NextI32(0, kSlotCols - 1);
        const i32 startSlotY_ = rng_.NextI32(0, kSlotRows - 1);
        occupied_[static_cast<usize>(SlotIndex(startSlotX_, startSlotY_))] = 1;
        chosen_.push_back({startSlotX_, startSlotY_});

        while (static_cast<i32>(chosen_.size()) < roomCount_) {
            std::vector<Slot> frontier_;
            i32 bestTouch_ = 0;
            for (const Slot& slot_ : chosen_) {
                for (const auto& dir_ : kDirs) {
                    const i32 nx_ = slot_.X + dir_[0];
                    const i32 ny_ = slot_.Y + dir_[1];
                    if (!SlotInBounds(nx_, ny_))
                        continue;
                    if (occupied_[static_cast<usize>(SlotIndex(nx_, ny_))] != 0)
                        continue;
                    i32 touch_ = 0;
                    for (const auto& look_ : kDirs) {
                        const i32 tx_ = nx_ + look_[0];
                        const i32 ty_ = ny_ + look_[1];
                        if (SlotInBounds(tx_, ty_) &&
                            occupied_[static_cast<usize>(SlotIndex(tx_, ty_))] != 0)
                            ++touch_;
                    }
                    if (touch_ > bestTouch_) {
                        bestTouch_ = touch_;
                        frontier_.clear();
                    }
                    if (touch_ == bestTouch_) {
                        bool seen_ = false;
                        for (const Slot& existing_ : frontier_) {
                            if (existing_.X == nx_ && existing_.Y == ny_)
                                seen_ = true;
                        }
                        if (!seen_)
                            frontier_.push_back({nx_, ny_});
                    }
                }
            }
            if (frontier_.empty())
                break;
            ShuffleSlots(frontier_, rng_);
            const Slot pick_ = frontier_.front();
            occupied_[static_cast<usize>(SlotIndex(pick_.X, pick_.Y))] = 1;
            chosen_.push_back(pick_);
        }

        if (static_cast<i32>(chosen_.size()) < config.MinRooms)
            continue;

        auto carveRect_ = [&](i32 x0, i32 y0, i32 w, i32 h, i32 roomId, TileKind kind) {
            for (i32 y_ = y0; y_ < y0 + h; ++y_) {
                for (i32 x_ = x0; x_ < x0 + w; ++x_) {
                    if (!floor_.InBounds(x_, y_))
                        continue;
                    if (x_ <= 0 || y_ <= 0 || x_ >= floor_.m_Width - 1 || y_ >= floor_.m_Height - 1)
                        continue;
                    const usize index_ = static_cast<usize>(floor_.Index(x_, y_));
                    if (kind == TileKind::Floor || floor_.m_Tiles[index_] == TileKind::Void ||
                        floor_.m_Tiles[index_] == TileKind::Wall) {
                        floor_.m_Tiles[index_] = kind;
                        if (roomId >= 0)
                            floor_.m_RoomIds[index_] = static_cast<i16>(roomId);
                    } else if (kind == TileKind::Corridor && floor_.m_Tiles[index_] == TileKind::Void) {
                        floor_.m_Tiles[index_] = TileKind::Corridor;
                    }
                }
            }
        };

        floor_.m_Rooms.resize(chosen_.size());
        for (usize i_ = 0; i_ < chosen_.size(); ++i_) {
            DungeonRoom& room_ = floor_.m_Rooms[i_];
            room_.Id = static_cast<i32>(i_);
            room_.SlotX = chosen_[i_].X;
            room_.SlotY = chosen_[i_].Y;
            room_.Shape = PickShape(rng_, static_cast<i32>(i_), static_cast<i32>(chosen_.size()));

            i32 roomW_ = 9;
            i32 roomH_ = 9;
            switch (room_.Shape) {
            case RoomShape::Square:
                roomW_ = rng_.NextI32(8, 10);
                roomH_ = roomW_;
                break;
            case RoomShape::Wide:
                roomW_ = rng_.NextI32(12, 14);
                roomH_ = rng_.NextI32(7, 8);
                break;
            case RoomShape::Tall:
                roomW_ = rng_.NextI32(7, 8);
                roomH_ = rng_.NextI32(12, 14);
                break;
            case RoomShape::LShape:
                roomW_ = 12;
                roomH_ = 12;
                break;
            case RoomShape::Alcove:
                roomW_ = 11;
                roomH_ = 11;
                break;
            }

            const i32 slotOx_ = kMapPad + room_.SlotX * kSlotW;
            const i32 slotOy_ = kMapPad + room_.SlotY * kSlotH;
            const i32 maxOx_ = slotOx_ + kSlotW - roomW_ - 2;
            const i32 maxOy_ = slotOy_ + kSlotH - roomH_ - 2;
            const i32 originX_ = rng_.NextI32(slotOx_ + 2, std::max(slotOx_ + 2, maxOx_));
            const i32 originY_ = rng_.NextI32(slotOy_ + 2, std::max(slotOy_ + 2, maxOy_));

            if (room_.Shape == RoomShape::LShape) {
                const bool mirrorX_ = rng_.NextBool();
                const bool mirrorY_ = rng_.NextBool();
                const i32 wingW_ = 6;
                const i32 wingH_ = 6;
                carveRect_(originX_, originY_, roomW_, wingH_, room_.Id, TileKind::Floor);
                const i32 wingX_ = mirrorX_ ? originX_ + roomW_ - wingW_ : originX_;
                const i32 wingY_ = mirrorY_ ? originY_ : originY_ + wingH_;
                carveRect_(wingX_, wingY_, wingW_, roomH_ - wingH_ + 1, room_.Id, TileKind::Floor);
            } else if (room_.Shape == RoomShape::Alcove) {
                carveRect_(originX_ + 1, originY_ + 1, roomW_ - 2, roomH_ - 2, room_.Id, TileKind::Floor);
                const i32 side_ = rng_.NextI32(0, 3);
                if (side_ == 0)
                    carveRect_(originX_ + 3, originY_, 4, 3, room_.Id, TileKind::Floor);
                else if (side_ == 1)
                    carveRect_(originX_ + 3, originY_ + roomH_ - 3, 4, 3, room_.Id, TileKind::Floor);
                else if (side_ == 2)
                    carveRect_(originX_, originY_ + 3, 3, 4, room_.Id, TileKind::Floor);
                else
                    carveRect_(originX_ + roomW_ - 3, originY_ + 3, 3, 4, room_.Id, TileKind::Floor);
            } else {
                carveRect_(originX_, originY_, roomW_, roomH_, room_.Id, TileKind::Floor);
            }

            room_.MinX = floor_.m_Width;
            room_.MinY = floor_.m_Height;
            room_.MaxX = 0;
            room_.MaxY = 0;
            i32 sumX_ = 0;
            i32 sumY_ = 0;
            i32 tiles_ = 0;
            for (i32 y_ = 0; y_ < floor_.m_Height; ++y_) {
                for (i32 x_ = 0; x_ < floor_.m_Width; ++x_) {
                    if (floor_.RoomIdAt(x_, y_) != room_.Id)
                        continue;
                    room_.MinX = std::min(room_.MinX, x_);
                    room_.MinY = std::min(room_.MinY, y_);
                    room_.MaxX = std::max(room_.MaxX, x_);
                    room_.MaxY = std::max(room_.MaxY, y_);
                    sumX_ += x_;
                    sumY_ += y_;
                    ++tiles_;
                }
            }
            if (tiles_ <= 0)
                continue;
            const i32 cx_ = sumX_ / tiles_;
            const i32 cy_ = sumY_ / tiles_;
            room_.Center = floor_.TileCenter(cx_, cy_);
            i32 spawnX_ = cx_;
            i32 spawnY_ = cy_;
            if (!floor_.IsWalkableTile(spawnX_, spawnY_) || floor_.RoomIdAt(spawnX_, spawnY_) != room_.Id) {
                spawnX_ = (room_.MinX + room_.MaxX) / 2;
                spawnY_ = (room_.MinY + room_.MaxY) / 2;
            }
            if (floor_.RoomIdAt(spawnX_, spawnY_) != room_.Id) {
                spawnX_ = room_.MinX;
                spawnY_ = room_.MinY;
                for (i32 y_ = room_.MinY; y_ <= room_.MaxY; ++y_) {
                    for (i32 x_ = room_.MinX; x_ <= room_.MaxX; ++x_) {
                        if (floor_.RoomIdAt(x_, y_) == room_.Id) {
                            spawnX_ = x_;
                            spawnY_ = y_;
                        }
                    }
                }
            }
            room_.Spawn = floor_.TileCenter(spawnX_, spawnY_);
            room_.Center = room_.Spawn;
        }

        auto roomAtSlot_ = [&](i32 sx, i32 sy) -> i32 {
            for (const DungeonRoom& room_ : floor_.m_Rooms) {
                if (room_.SlotX == sx && room_.SlotY == sy)
                    return room_.Id;
            }
            return -1;
        };

        std::vector<std::pair<i32, i32>> latticeEdges_;
        for (const DungeonRoom& room_ : floor_.m_Rooms) {
            const i32 east_ = roomAtSlot_(room_.SlotX + 1, room_.SlotY);
            const i32 south_ = roomAtSlot_(room_.SlotX, room_.SlotY + 1);
            if (east_ >= 0)
                latticeEdges_.push_back({std::min(room_.Id, east_), std::max(room_.Id, east_)});
            if (south_ >= 0)
                latticeEdges_.push_back({std::min(room_.Id, south_), std::max(room_.Id, south_)});
        }

        std::vector<u8> inTree_(floor_.m_Rooms.size(), 0);
        std::vector<std::pair<i32, i32>> tree_;
        inTree_[0] = 1;
        usize treeCount_ = 1;
        while (treeCount_ < floor_.m_Rooms.size()) {
            std::vector<std::pair<i32, i32>> candidates_;
            for (const auto& edge_ : latticeEdges_) {
                const bool aIn_ = inTree_[static_cast<usize>(edge_.first)] != 0;
                const bool bIn_ = inTree_[static_cast<usize>(edge_.second)] != 0;
                if (aIn_ != bIn_)
                    candidates_.push_back(edge_);
            }
            if (candidates_.empty())
                break;
            const i32 pick_ = rng_.NextI32(0, static_cast<i32>(candidates_.size()) - 1);
            const auto edge_ = candidates_[static_cast<usize>(pick_)];
            tree_.push_back(edge_);
            inTree_[static_cast<usize>(edge_.first)] = 1;
            inTree_[static_cast<usize>(edge_.second)] = 1;
            ++treeCount_;
        }
        if (treeCount_ < floor_.m_Rooms.size())
            continue;

        auto hasEdge_ = [](const std::vector<std::pair<i32, i32>>& edges, i32 a, i32 b) {
            const i32 lo_ = std::min(a, b);
            const i32 hi_ = std::max(a, b);
            for (const auto& edge_ : edges) {
                if (edge_.first == lo_ && edge_.second == hi_)
                    return true;
            }
            return false;
        };

        std::vector<std::pair<i32, i32>> extras_;
        for (const auto& edge_ : latticeEdges_) {
            if (!hasEdge_(tree_, edge_.first, edge_.second))
                extras_.push_back(edge_);
        }
        for (usize i_ = extras_.size(); i_ > 1; --i_) {
            const usize j_ = static_cast<usize>(rng_.NextI32(0, static_cast<i32>(i_) - 1));
            std::swap(extras_[i_ - 1], extras_[j_]);
        }

        floor_.m_Edges = tree_;
        auto degreeOf_ = [&](i32 roomId) {
            i32 degree_ = 0;
            for (const auto& edge_ : floor_.m_Edges) {
                if (edge_.first == roomId || edge_.second == roomId)
                    ++degree_;
            }
            return degree_;
        };
        auto maxDegree_ = [&]() {
            i32 best_ = 0;
            for (const DungeonRoom& room_ : floor_.m_Rooms)
                best_ = std::max(best_, degreeOf_(room_.Id));
            return best_;
        };

        usize extraUsed_ = 0;
        while (maxDegree_() < 3 && extraUsed_ < extras_.size()) {
            floor_.m_Edges.push_back(extras_[extraUsed_]);
            ++extraUsed_;
        }
        const i32 loopBudget_ = rng_.NextI32(1, 2);
        i32 loopsAdded_ = 0;
        while (loopsAdded_ < loopBudget_ && extraUsed_ < extras_.size()) {
            floor_.m_Edges.push_back(extras_[extraUsed_]);
            ++extraUsed_;
            ++loopsAdded_;
        }
        if (loopsAdded_ == 0 && extraUsed_ < extras_.size()) {
            floor_.m_Edges.push_back(extras_[extraUsed_]);
            ++extraUsed_;
            ++loopsAdded_;
        }
        if (maxDegree_() < 3 || loopsAdded_ == 0) {
            // Nearby rooms that are not lattice neighbors can still form a loop or hub.
            for (usize i_ = 0; i_ < floor_.m_Rooms.size(); ++i_) {
                for (usize j_ = i_ + 1; j_ < floor_.m_Rooms.size(); ++j_) {
                    const DungeonRoom& a_ = floor_.m_Rooms[i_];
                    const DungeonRoom& b_ = floor_.m_Rooms[j_];
                    const i32 manhattan_ = AbsI(a_.SlotX - b_.SlotX) + AbsI(a_.SlotY - b_.SlotY);
                    if (manhattan_ < 2 || manhattan_ > 2)
                        continue;
                    if (hasEdge_(floor_.m_Edges, a_.Id, b_.Id))
                        continue;
                    floor_.m_Edges.push_back({a_.Id, b_.Id});
                    if (maxDegree_() >= 3 && floor_.HasLoop())
                        break;
                }
                if (maxDegree_() >= 3 && floor_.HasLoop())
                    break;
            }
        }

        auto carveCorridor_ = [&](i32 roomA, i32 roomB) {
            const DungeonRoom& a_ = floor_.m_Rooms[static_cast<usize>(roomA)];
            const DungeonRoom& b_ = floor_.m_Rooms[static_cast<usize>(roomB)];
            i32 ax_ = 0;
            i32 ay_ = 0;
            i32 bx_ = 0;
            i32 by_ = 0;
            (void)floor_.WorldToTile(a_.Spawn, ax_, ay_);
            (void)floor_.WorldToTile(b_.Spawn, bx_, by_);
            const bool horizFirst_ = rng_.NextBool();
            const i32 half_ = kDungeonCorridorTiles / 2;

            auto stamp_ = [&](i32 x, i32 y) {
                for (i32 oy_ = -half_; oy_ <= half_; ++oy_) {
                    for (i32 ox_ = -half_; ox_ <= half_; ++ox_) {
                        if (AbsI(ox_) + AbsI(oy_) > half_ + 1)
                            continue;
                        const i32 tx_ = x + ox_;
                        const i32 ty_ = y + oy_;
                        if (!floor_.InBounds(tx_, ty_))
                            continue;
                        if (tx_ <= 0 || ty_ <= 0 || tx_ >= floor_.m_Width - 1 ||
                            ty_ >= floor_.m_Height - 1)
                            continue;
                        const usize index_ = static_cast<usize>(floor_.Index(tx_, ty_));
                        if (floor_.m_Tiles[index_] == TileKind::Floor)
                            continue;
                        floor_.m_Tiles[index_] = TileKind::Corridor;
                    }
                }
            };

            auto walkH_ = [&](i32 x0, i32 x1, i32 y) {
                const i32 step_ = x1 >= x0 ? 1 : -1;
                for (i32 x_ = x0; x_ != x1 + step_; x_ += step_)
                    stamp_(x_, y);
            };
            auto walkV_ = [&](i32 y0, i32 y1, i32 x) {
                const i32 step_ = y1 >= y0 ? 1 : -1;
                for (i32 y_ = y0; y_ != y1 + step_; y_ += step_)
                    stamp_(x, y_);
            };

            if (horizFirst_) {
                walkH_(ax_, bx_, ay_);
                walkV_(ay_, by_, bx_);
            } else {
                walkV_(ay_, by_, ax_);
                walkH_(ax_, bx_, by_);
            }

            DungeonCorridor corridor_{};
            corridor_.RoomA = roomA;
            corridor_.RoomB = roomB;
            corridor_.Path.push_back(a_.Spawn);
            if (horizFirst_) {
                corridor_.Path.push_back(floor_.TileCenter(bx_, ay_));
            } else {
                corridor_.Path.push_back(floor_.TileCenter(ax_, by_));
            }
            corridor_.Path.push_back(b_.Spawn);
            floor_.m_Corridors.push_back(std::move(corridor_));
        };

        for (DungeonRoom& room_ : floor_.m_Rooms)
            room_.Neighbors.clear();
        floor_.m_Corridors.clear();
        for (const auto& edge_ : floor_.m_Edges) {
            carveCorridor_(edge_.first, edge_.second);
            floor_.m_Rooms[static_cast<usize>(edge_.first)].Neighbors.push_back(edge_.second);
            floor_.m_Rooms[static_cast<usize>(edge_.second)].Neighbors.push_back(edge_.first);
        }

        floor_.m_Doorways.clear();
        for (i32 y_ = 1; y_ < floor_.m_Height - 1; ++y_) {
            for (i32 x_ = 1; x_ < floor_.m_Width - 1; ++x_) {
                const TileKind kind_ = floor_.TileAt(x_, y_);
                if (kind_ != TileKind::Corridor && kind_ != TileKind::Floor)
                    continue;
                bool touchesFloor_ = false;
                bool touchesCorridor_ = false;
                i32 nearbyRoom_ = floor_.RoomIdAt(x_, y_);
                for (const auto& dir_ : kDirs) {
                    const TileKind near_ = floor_.TileAt(x_ + dir_[0], y_ + dir_[1]);
                    if (near_ == TileKind::Floor)
                        touchesFloor_ = true;
                    if (near_ == TileKind::Corridor)
                        touchesCorridor_ = true;
                    const i32 nearRoom_ = floor_.RoomIdAt(x_ + dir_[0], y_ + dir_[1]);
                    if (nearbyRoom_ < 0 && nearRoom_ >= 0)
                        nearbyRoom_ = nearRoom_;
                }
                if ((kind_ == TileKind::Corridor && touchesFloor_) ||
                    (kind_ == TileKind::Floor && touchesCorridor_)) {
                    floor_.m_Tiles[static_cast<usize>(floor_.Index(x_, y_))] = TileKind::Doorway;
                    if (nearbyRoom_ >= 0)
                        floor_.m_RoomIds[static_cast<usize>(floor_.Index(x_, y_))] =
                            static_cast<i16>(nearbyRoom_);
                }
            }
        }

        for (const auto& edge_ : floor_.m_Edges) {
            DungeonDoorway doorway_{};
            doorway_.RoomA = edge_.first;
            doorway_.RoomB = edge_.second;
            const Vec2 mid_ = (floor_.m_Rooms[static_cast<usize>(edge_.first)].Spawn +
                               floor_.m_Rooms[static_cast<usize>(edge_.second)].Spawn) *
                              0.5f;
            doorway_.Position = mid_;
            f32 bestDist_ = 1.0e9f;
            for (i32 y_ = 1; y_ < floor_.m_Height - 1; ++y_) {
                for (i32 x_ = 1; x_ < floor_.m_Width - 1; ++x_) {
                    if (floor_.TileAt(x_, y_) != TileKind::Doorway)
                        continue;
                    const f32 dist_ = Distance(floor_.TileCenter(x_, y_), mid_);
                    if (dist_ < bestDist_) {
                        bestDist_ = dist_;
                        doorway_.Position = floor_.TileCenter(x_, y_);
                        doorway_.TileX = x_;
                        doorway_.TileY = y_;
                    }
                }
            }
            floor_.m_Doorways.push_back(doorway_);
        }

        floor_.BuildWalls();

        floor_.m_StartRoom = 0;
        i32 startLeaf_ = -1;
        for (const DungeonRoom& room_ : floor_.m_Rooms) {
            if (static_cast<i32>(room_.Neighbors.size()) == 1) {
                startLeaf_ = room_.Id;
                break;
            }
        }
        if (startLeaf_ >= 0)
            floor_.m_StartRoom = startLeaf_;

        floor_.m_BossRoom = floor_.m_StartRoom;
        i32 bestDist_ = -1;
        f32 bestWorld_ = -1.0f;
        for (const DungeonRoom& room_ : floor_.m_Rooms) {
            const i32 dist_ = floor_.GraphDistance(floor_.m_StartRoom, room_.Id);
            const f32 world_ = Distance(floor_.m_Rooms[static_cast<usize>(floor_.m_StartRoom)].Spawn,
                                        room_.Spawn);
            if (dist_ > bestDist_ || (dist_ == bestDist_ && world_ > bestWorld_)) {
                bestDist_ = dist_;
                bestWorld_ = world_;
                floor_.m_BossRoom = room_.Id;
            }
        }

        i32 lootRoom_ = -1;
        for (const DungeonRoom& room_ : floor_.m_Rooms) {
            if (room_.Id == floor_.m_StartRoom || room_.Id == floor_.m_BossRoom)
                continue;
            if (static_cast<i32>(room_.Neighbors.size()) == 1) {
                lootRoom_ = room_.Id;
                break;
            }
            if (lootRoom_ < 0)
                lootRoom_ = room_.Id;
        }
        if (lootRoom_ < 0) {
            for (const DungeonRoom& room_ : floor_.m_Rooms) {
                if (room_.Id != floor_.m_StartRoom && room_.Id != floor_.m_BossRoom) {
                    lootRoom_ = room_.Id;
                    break;
                }
            }
        }

        for (DungeonRoom& room_ : floor_.m_Rooms) {
            if (room_.Id == floor_.m_StartRoom)
                room_.Type = RoomType::Start;
            else if (room_.Id == floor_.m_BossRoom)
                room_.Type = RoomType::Boss;
            else if (room_.Id == lootRoom_)
                room_.Type = RoomType::Loot;
            else
                room_.Type = RoomType::Combat;
        }

        floor_.RebuildCollision();

        const bool valid_ = static_cast<i32>(floor_.m_Rooms.size()) >= config.MinRooms &&
                            static_cast<i32>(floor_.m_Rooms.size()) <= config.MaxRooms &&
                            floor_.CountRoomsOfType(RoomType::Start) == 1 &&
                            floor_.CountRoomsOfType(RoomType::Boss) == 1 &&
                            floor_.CountRoomsOfType(RoomType::Loot) >= 1 && !floor_.RoomsOverlap() &&
                            floor_.AllRoomsReachable() &&
                            floor_.HasWalkablePath(floor_.GetStartSpawn(), floor_.GetBossSpawn()) &&
                            floor_.HasBranch() && floor_.HasLoop() && floor_.HasVariedShapes();
        if (valid_)
            return floor_;
        best_ = std::move(floor_);
    }

    return best_;
}

void DungeonFloor::BuildWalls()
{
    for (i32 y_ = 0; y_ < m_Height; ++y_) {
        for (i32 x_ = 0; x_ < m_Width; ++x_) {
            const usize index_ = static_cast<usize>(Index(x_, y_));
            if (WalkableKind(m_Tiles[index_]))
                continue;
            bool nearWalkable_ = false;
            for (const auto& dir_ : kDirs8) {
                if (IsWalkableTile(x_ + dir_[0], y_ + dir_[1]))
                    nearWalkable_ = true;
            }
            m_Tiles[index_] = nearWalkable_ ? TileKind::Wall : TileKind::Void;
        }
    }
}

void DungeonFloor::RebuildCollision()
{
    m_Walls.clear();
    std::vector<u8> used_(m_Tiles.size(), 0);
    auto solid_ = [&](i32 x, i32 y) {
        if (!InBounds(x, y))
            return true;
        return !IsWalkableTile(x, y);
    };

    for (i32 y_ = 0; y_ < m_Height; ++y_) {
        for (i32 x_ = 0; x_ < m_Width; ++x_) {
            if (!solid_(x_, y_) || used_[static_cast<usize>(Index(x_, y_))] != 0)
                continue;
            i32 x1_ = x_;
            while (x1_ + 1 < m_Width && solid_(x1_ + 1, y_) &&
                   used_[static_cast<usize>(Index(x1_ + 1, y_))] == 0)
                ++x1_;
            i32 y1_ = y_;
            bool grow_ = true;
            while (grow_ && y1_ + 1 < m_Height) {
                for (i32 xx_ = x_; xx_ <= x1_; ++xx_) {
                    if (!solid_(xx_, y1_ + 1) || used_[static_cast<usize>(Index(xx_, y1_ + 1))] != 0) {
                        grow_ = false;
                        break;
                    }
                }
                if (grow_)
                    ++y1_;
            }
            for (i32 yy_ = y_; yy_ <= y1_; ++yy_) {
                for (i32 xx_ = x_; xx_ <= x1_; ++xx_)
                    used_[static_cast<usize>(Index(xx_, yy_))] = 1;
            }
            Aabb wall_{};
            wall_.Min = {static_cast<f32>(x_) * m_TileSize, static_cast<f32>(y_) * m_TileSize};
            wall_.Max = {static_cast<f32>(x1_ + 1) * m_TileSize, static_cast<f32>(y1_ + 1) * m_TileSize};
            m_Walls.push_back(wall_);
        }
    }

    const Vec2 size_ = WorldSize();
    const f32 border_ = m_TileSize;
    m_Walls.push_back(Aabb{{-border_, -border_}, {size_.x + border_, 0.0f}});
    m_Walls.push_back(Aabb{{-border_, size_.y}, {size_.x + border_, size_.y + border_}});
    m_Walls.push_back(Aabb{{-border_, 0.0f}, {0.0f, size_.y}});
    m_Walls.push_back(Aabb{{size_.x, 0.0f}, {size_.x + border_, size_.y}});
}

Vec2 DungeonFloor::WorldSize() const
{
    return {static_cast<f32>(m_Width) * m_TileSize, static_cast<f32>(m_Height) * m_TileSize};
}

Vec2 DungeonFloor::GetStartSpawn() const
{
    if (m_StartRoom < 0 || static_cast<usize>(m_StartRoom) >= m_Rooms.size())
        return {};
    return m_Rooms[static_cast<usize>(m_StartRoom)].Spawn;
}

Vec2 DungeonFloor::GetBossSpawn() const
{
    if (m_BossRoom < 0 || static_cast<usize>(m_BossRoom) >= m_Rooms.size())
        return {};
    return m_Rooms[static_cast<usize>(m_BossRoom)].Spawn;
}

bool DungeonFloor::InBounds(i32 x, i32 y) const
{
    return x >= 0 && y >= 0 && x < m_Width && y < m_Height;
}

TileKind DungeonFloor::TileAt(i32 x, i32 y) const
{
    if (!InBounds(x, y))
        return TileKind::Wall;
    return m_Tiles[static_cast<usize>(Index(x, y))];
}

i32 DungeonFloor::RoomIdAt(i32 x, i32 y) const
{
    if (!InBounds(x, y) || m_RoomIds.empty())
        return -1;
    return static_cast<i32>(m_RoomIds[static_cast<usize>(Index(x, y))]);
}

bool DungeonFloor::IsWalkableTile(i32 x, i32 y) const
{
    return WalkableKind(TileAt(x, y));
}

bool DungeonFloor::WorldToTile(Vec2 position, i32& x, i32& y) const
{
    x = static_cast<i32>(std::floor(position.x / m_TileSize));
    y = static_cast<i32>(std::floor(position.y / m_TileSize));
    return InBounds(x, y);
}

Vec2 DungeonFloor::TileCenter(i32 x, i32 y) const
{
    return {(static_cast<f32>(x) + 0.5f) * m_TileSize, (static_cast<f32>(y) + 0.5f) * m_TileSize};
}

bool DungeonFloor::IsWalkable(Vec2 position) const
{
    i32 x_ = 0;
    i32 y_ = 0;
    if (!WorldToTile(position, x_, y_))
        return false;
    return IsWalkableTile(x_, y_);
}

i32 DungeonFloor::FindRoomAt(Vec2 position) const
{
    i32 x_ = 0;
    i32 y_ = 0;
    if (!WorldToTile(position, x_, y_))
        return -1;
    const TileKind kind_ = TileAt(x_, y_);
    if (kind_ == TileKind::Corridor)
        return -1;
    return RoomIdAt(x_, y_);
}

bool DungeonFloor::AreRoomsAdjacent(i32 roomA, i32 roomB) const
{
    if (roomA < 0 || roomB < 0 || static_cast<usize>(roomA) >= m_Rooms.size())
        return false;
    for (i32 neighbor_ : m_Rooms[static_cast<usize>(roomA)].Neighbors) {
        if (neighbor_ == roomB)
            return true;
    }
    return false;
}

const DungeonDoorway* DungeonFloor::FindDoorway(i32 roomA, i32 roomB) const
{
    const i32 lo_ = std::min(roomA, roomB);
    const i32 hi_ = std::max(roomA, roomB);
    for (const DungeonDoorway& doorway_ : m_Doorways) {
        const i32 a_ = std::min(doorway_.RoomA, doorway_.RoomB);
        const i32 b_ = std::max(doorway_.RoomA, doorway_.RoomB);
        if (a_ == lo_ && b_ == hi_)
            return &doorway_;
    }
    return nullptr;
}

i32 DungeonFloor::GraphDistance(i32 roomA, i32 roomB) const
{
    if (roomA < 0 || roomB < 0 || static_cast<usize>(roomA) >= m_Rooms.size() ||
        static_cast<usize>(roomB) >= m_Rooms.size())
        return -1;
    if (roomA == roomB)
        return 0;
    std::vector<i32> dist_(m_Rooms.size(), -1);
    std::queue<i32> queue_;
    dist_[static_cast<usize>(roomA)] = 0;
    queue_.push(roomA);
    while (!queue_.empty()) {
        const i32 current_ = queue_.front();
        queue_.pop();
        for (i32 neighbor_ : m_Rooms[static_cast<usize>(current_)].Neighbors) {
            if (dist_[static_cast<usize>(neighbor_)] >= 0)
                continue;
            dist_[static_cast<usize>(neighbor_)] = dist_[static_cast<usize>(current_)] + 1;
            if (neighbor_ == roomB)
                return dist_[static_cast<usize>(neighbor_)];
            queue_.push(neighbor_);
        }
    }
    return -1;
}

bool DungeonFloor::HasBranch() const
{
    for (const DungeonRoom& room_ : m_Rooms) {
        if (room_.Neighbors.size() >= 3)
            return true;
    }
    return false;
}

bool DungeonFloor::HasLoop() const
{
    if (m_Rooms.empty())
        return false;
    return m_Edges.size() >= m_Rooms.size();
}

bool DungeonFloor::HasDeadEnd() const
{
    for (const DungeonRoom& room_ : m_Rooms) {
        if (room_.Neighbors.size() <= 1)
            return true;
    }
    return false;
}

bool DungeonFloor::RoomsOverlap() const
{
    std::vector<i32> tileOwner_(m_Tiles.size(), -1);
    for (const DungeonRoom& room_ : m_Rooms) {
        for (i32 y_ = room_.MinY; y_ <= room_.MaxY; ++y_) {
            for (i32 x_ = room_.MinX; x_ <= room_.MaxX; ++x_) {
                if (RoomIdAt(x_, y_) != room_.Id)
                    continue;
                if (TileAt(x_, y_) != TileKind::Floor && TileAt(x_, y_) != TileKind::Doorway)
                    continue;
                const usize index_ = static_cast<usize>(Index(x_, y_));
                if (tileOwner_[index_] >= 0 && tileOwner_[index_] != room_.Id)
                    return true;
                tileOwner_[index_] = room_.Id;
            }
        }
    }
    return false;
}

bool DungeonFloor::AllRoomsReachable() const
{
    if (m_Rooms.empty())
        return false;
    i32 sx_ = 0;
    i32 sy_ = 0;
    if (!WorldToTile(GetStartSpawn(), sx_, sy_) || !IsWalkableTile(sx_, sy_))
        return false;

    std::vector<u8> seen_(m_Tiles.size(), 0);
    std::queue<i32> queue_;
    queue_.push(Index(sx_, sy_));
    seen_[static_cast<usize>(Index(sx_, sy_))] = 1;
    while (!queue_.empty()) {
        const i32 current_ = queue_.front();
        queue_.pop();
        const i32 cx_ = current_ % m_Width;
        const i32 cy_ = current_ / m_Width;
        for (const auto& dir_ : kDirs) {
            const i32 nx_ = cx_ + dir_[0];
            const i32 ny_ = cy_ + dir_[1];
            if (!IsWalkableTile(nx_, ny_))
                continue;
            const usize index_ = static_cast<usize>(Index(nx_, ny_));
            if (seen_[index_] != 0)
                continue;
            seen_[index_] = 1;
            queue_.push(Index(nx_, ny_));
        }
    }

    for (const DungeonRoom& room_ : m_Rooms) {
        i32 rx_ = 0;
        i32 ry_ = 0;
        if (!WorldToTile(room_.Spawn, rx_, ry_) || !IsWalkableTile(rx_, ry_))
            return false;
        if (seen_[static_cast<usize>(Index(rx_, ry_))] == 0)
            return false;
        bool doorwayOpen_ = true;
        for (i32 neighbor_ : room_.Neighbors) {
            const DungeonDoorway* doorway_ = FindDoorway(room_.Id, neighbor_);
            if (doorway_ == nullptr || !IsWalkableTile(doorway_->TileX, doorway_->TileY) ||
                seen_[static_cast<usize>(Index(doorway_->TileX, doorway_->TileY))] == 0)
                doorwayOpen_ = false;
        }
        if (!doorwayOpen_)
            return false;
    }
    return true;
}

std::vector<Vec2> DungeonFloor::FindPath(Vec2 from, Vec2 to) const
{
    std::vector<Vec2> path_;
    i32 sx_ = 0;
    i32 sy_ = 0;
    i32 tx_ = 0;
    i32 ty_ = 0;
    if (!WorldToTile(from, sx_, sy_) || !WorldToTile(to, tx_, ty_))
        return path_;
    if (!IsWalkableTile(sx_, sy_) || !IsWalkableTile(tx_, ty_))
        return path_;

    const i32 start_ = Index(sx_, sy_);
    const i32 goal_ = Index(tx_, ty_);
    std::vector<i32> prev_(m_Tiles.size(), -1);
    std::queue<i32> queue_;
    prev_[static_cast<usize>(start_)] = start_;
    queue_.push(start_);
    bool found_ = start_ == goal_;
    while (!queue_.empty() && !found_) {
        const i32 current_ = queue_.front();
        queue_.pop();
        const i32 cx_ = current_ % m_Width;
        const i32 cy_ = current_ / m_Width;
        for (const auto& dir_ : kDirs) {
            const i32 nx_ = cx_ + dir_[0];
            const i32 ny_ = cy_ + dir_[1];
            if (!IsWalkableTile(nx_, ny_))
                continue;
            const i32 next_ = Index(nx_, ny_);
            if (prev_[static_cast<usize>(next_)] >= 0)
                continue;
            prev_[static_cast<usize>(next_)] = current_;
            if (next_ == goal_) {
                found_ = true;
                break;
            }
            queue_.push(next_);
        }
    }
    if (!found_)
        return path_;

    std::vector<i32> rev_;
    for (i32 at_ = goal_;;) {
        rev_.push_back(at_);
        if (at_ == start_)
            break;
        at_ = prev_[static_cast<usize>(at_)];
    }
    for (usize i_ = rev_.size(); i_ > 0; --i_) {
        const i32 tile_ = rev_[i_ - 1];
        path_.push_back(TileCenter(tile_ % m_Width, tile_ / m_Width));
    }
    return path_;
}

bool DungeonFloor::HasWalkablePath(Vec2 from, Vec2 to) const
{
    return !FindPath(from, to).empty();
}

bool DungeonFloor::IsCornerSafeStep(i32 x, i32 y, i32 nx, i32 ny) const
{
    if (!IsWalkableTile(x, y) || !IsWalkableTile(nx, ny))
        return false;
    const i32 dx_ = nx - x;
    const i32 dy_ = ny - y;
    if (dx_ == 0 && dy_ == 0)
        return true;
    if (AbsI(dx_) + AbsI(dy_) == 1)
        return true;
    if (AbsI(dx_) == 1 && AbsI(dy_) == 1)
        return IsWalkableTile(x + dx_, y) && IsWalkableTile(x, y + dy_);
    return false;
}

bool DungeonFloor::PathIsCornerSafe(const std::vector<Vec2>& path) const
{
    if (path.empty())
        return false;
    for (usize i_ = 1; i_ < path.size(); ++i_) {
        i32 x0_ = 0;
        i32 y0_ = 0;
        i32 x1_ = 0;
        i32 y1_ = 0;
        if (!WorldToTile(path[i_ - 1], x0_, y0_) || !WorldToTile(path[i_], x1_, y1_))
            return false;
        if (!IsWalkableTile(x0_, y0_) || !IsWalkableTile(x1_, y1_))
            return false;
        if (!IsCornerSafeStep(x0_, y0_, x1_, y1_))
            return false;
        if (AbsI(x1_ - x0_) + AbsI(y1_ - y0_) > 1)
            return false;
    }
    return true;
}

bool DungeonFloor::HasLineOfSight(Vec2 from, Vec2 to) const
{
    i32 x0_ = 0;
    i32 y0_ = 0;
    i32 x1_ = 0;
    i32 y1_ = 0;
    if (!WorldToTile(from, x0_, y0_) || !WorldToTile(to, x1_, y1_))
        return false;

    i32 dx_ = AbsI(x1_ - x0_);
    i32 dy_ = AbsI(y1_ - y0_);
    const i32 sx_ = x0_ < x1_ ? 1 : -1;
    const i32 sy_ = y0_ < y1_ ? 1 : -1;
    i32 err_ = dx_ - dy_;
    i32 x_ = x0_;
    i32 y_ = y0_;
    while (true) {
        if (x_ != x0_ || y_ != y0_) {
            const TileKind kind_ = TileAt(x_, y_);
            if (kind_ == TileKind::Wall || kind_ == TileKind::Void)
                return false;
        }
        if (x_ == x1_ && y_ == y1_)
            return true;
        const i32 e2_ = err_ * 2;
        i32 nextX_ = x_;
        i32 nextY_ = y_;
        if (e2_ > -dy_) {
            err_ -= dy_;
            nextX_ += sx_;
        }
        if (e2_ < dx_) {
            err_ += dx_;
            nextY_ += sy_;
        }
        if (nextX_ != x_ && nextY_ != y_) {
            if (!IsCornerSafeStep(x_, y_, nextX_, nextY_))
                return false;
        }
        x_ = nextX_;
        y_ = nextY_;
    }
}

i32 DungeonFloor::WalkableTileDistance(Vec2 from, Vec2 to) const
{
    i32 sx_ = 0;
    i32 sy_ = 0;
    i32 tx_ = 0;
    i32 ty_ = 0;
    if (!WorldToTile(from, sx_, sy_) || !WorldToTile(to, tx_, ty_))
        return -1;
    if (!IsWalkableTile(sx_, sy_) || !IsWalkableTile(tx_, ty_))
        return -1;
    if (sx_ == tx_ && sy_ == ty_)
        return 0;

    std::vector<i32> dist_(m_Tiles.size(), -1);
    std::queue<i32> queue_;
    const i32 start_ = Index(sx_, sy_);
    dist_[static_cast<usize>(start_)] = 0;
    queue_.push(start_);
    while (!queue_.empty()) {
        const i32 current_ = queue_.front();
        queue_.pop();
        const i32 cx_ = current_ % m_Width;
        const i32 cy_ = current_ / m_Width;
        const i32 base_ = dist_[static_cast<usize>(current_)];
        for (const auto& dir_ : kDirs) {
            const i32 nx_ = cx_ + dir_[0];
            const i32 ny_ = cy_ + dir_[1];
            if (!IsWalkableTile(nx_, ny_))
                continue;
            const i32 next_ = Index(nx_, ny_);
            if (dist_[static_cast<usize>(next_)] >= 0)
                continue;
            dist_[static_cast<usize>(next_)] = base_ + 1;
            if (nx_ == tx_ && ny_ == ty_)
                return base_ + 1;
            queue_.push(next_);
        }
    }
    return -1;
}

u64 DungeonFloor::LayoutHash() const
{
    u64 hash_ = m_Seed ^ 0xD3AD1003C0FFEEULL;
    auto mix_ = [&](u64 value) {
        hash_ ^= value + 0x9E3779B97F4A7C15ULL + (hash_ << 6) + (hash_ >> 2);
    };
    mix_(static_cast<u64>(m_Width));
    mix_(static_cast<u64>(m_Height));
    mix_(static_cast<u64>(m_Rooms.size()));
    for (TileKind tile_ : m_Tiles)
        mix_(static_cast<u64>(tile_));
    for (const DungeonRoom& room_ : m_Rooms) {
        mix_(static_cast<u64>(room_.Type));
        mix_(static_cast<u64>(room_.Shape));
        mix_(static_cast<u64>(room_.MinX));
        mix_(static_cast<u64>(room_.MinY));
        mix_(static_cast<u64>(room_.MaxX));
        mix_(static_cast<u64>(room_.MaxY));
        mix_(static_cast<u64>(static_cast<i32>(room_.Spawn.x)));
        mix_(static_cast<u64>(static_cast<i32>(room_.Spawn.y)));
    }
    for (const auto& edge_ : m_Edges) {
        mix_(static_cast<u64>(edge_.first));
        mix_(static_cast<u64>(edge_.second));
    }
    return hash_;
}

i32 DungeonFloor::CountRoomsOfType(RoomType type) const
{
    i32 count_ = 0;
    for (const DungeonRoom& room_ : m_Rooms) {
        if (room_.Type == type)
            ++count_;
    }
    return count_;
}

bool DungeonFloor::HasVariedShapes() const
{
    bool square_ = false;
    bool wide_ = false;
    bool tall_ = false;
    bool irregular_ = false;
    i32 minArea_ = 1 << 30;
    i32 maxArea_ = 0;
    for (const DungeonRoom& room_ : m_Rooms) {
        const i32 area_ = (room_.MaxX - room_.MinX + 1) * (room_.MaxY - room_.MinY + 1);
        minArea_ = std::min(minArea_, area_);
        maxArea_ = std::max(maxArea_, area_);
        if (room_.Shape == RoomShape::Square)
            square_ = true;
        if (room_.Shape == RoomShape::Wide)
            wide_ = true;
        if (room_.Shape == RoomShape::Tall)
            tall_ = true;
        if (room_.Shape == RoomShape::LShape || room_.Shape == RoomShape::Alcove)
            irregular_ = true;
    }
    const bool variedSize_ = maxArea_ >= minArea_ + 8;
    return irregular_ && (square_ || wide_ || tall_) && variedSize_;
}

bool DungeonFloor::CircleFits(Vec2 position, f32 radius) const
{
    const Circle circle_{position, radius};
    for (const Aabb& wall_ : m_Walls) {
        if (Collide(circle_, wall_))
            return false;
    }
    return IsWalkable(position);
}

void DungeonFloor::ResolveCircle(Vec2& position, Vec2* velocity, f32 radius) const
{
    if (!IsWalkable(position)) {
        i32 cx_ = 0;
        i32 cy_ = 0;
        (void)WorldToTile(position, cx_, cy_);
        f32 best_ = 1.0e9f;
        Vec2 bestPos_ = position;
        for (i32 y_ = cy_ - 4; y_ <= cy_ + 4; ++y_) {
            for (i32 x_ = cx_ - 4; x_ <= cx_ + 4; ++x_) {
                if (!IsWalkableTile(x_, y_))
                    continue;
                const Vec2 candidate_ = TileCenter(x_, y_);
                const f32 dist_ = Distance(position, candidate_);
                if (dist_ < best_) {
                    best_ = dist_;
                    bestPos_ = candidate_;
                }
            }
        }
        position = bestPos_;
    }

    for (i32 iter_ = 0; iter_ < 8; ++iter_) {
        bool hitAny_ = false;
        const Circle circle_{position, radius};
        for (const Aabb& wall_ : m_Walls) {
            const auto hit_ = Collide(circle_, wall_);
            if (!hit_)
                continue;
            position -= hit_->Normal * hit_->Depth;
            if (velocity != nullptr) {
                const f32 into_ = Dot(*velocity, hit_->Normal);
                if (into_ > 0.0f)
                    *velocity -= hit_->Normal * into_;
            }
            hitAny_ = true;
        }
        if (!hitAny_)
            break;
    }
}

void DungeonFloor::ResolveBody(Body& body) const
{
    ResolveCircle(body.Position, &body.Velocity, body.Radius);
}

Vec2 DungeonFloor::ClampPoint(Vec2 position, f32 radius) const
{
    ResolveCircle(position, nullptr, radius);
    return position;
}

} // namespace Graveweight
