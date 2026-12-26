#include "NationUnborn/Types.h"

#include <cstring>

namespace NationUnborn {

const char* TerrainName(Terrain terrain)
{
    switch (terrain) {
    case Terrain::Road:
        return "road";
    case Terrain::Open:
        return "open";
    case Terrain::Woods:
        return "woods";
    case Terrain::Hill:
        return "hill";
    case Terrain::Water:
        return "water";
    }
    return "";
}

const char* UnitTypeName(UnitType type)
{
    switch (type) {
    case UnitType::Infantry:
        return "infantry";
    case UnitType::Artillery:
        return "artillery";
    }
    return "";
}

const char* FormationName(Formation formation)
{
    switch (formation) {
    case Formation::Line:
        return "line";
    case Formation::Column:
        return "column";
    case Formation::Limbered:
        return "limbered";
    case Formation::Deployed:
        return "deployed";
    }
    return "";
}

const char* MapEdgeName(MapEdge edge)
{
    switch (edge) {
    case MapEdge::West:
        return "west";
    case MapEdge::East:
        return "east";
    case MapEdge::North:
        return "north";
    case MapEdge::South:
        return "south";
    }
    return "";
}

bool ParseTerrain(const char* name, Terrain& terrain)
{
    if (name == nullptr)
        return false;
    if (std::strcmp(name, "road") == 0) {
        terrain = Terrain::Road;
        return true;
    }
    if (std::strcmp(name, "open") == 0) {
        terrain = Terrain::Open;
        return true;
    }
    if (std::strcmp(name, "woods") == 0) {
        terrain = Terrain::Woods;
        return true;
    }
    if (std::strcmp(name, "hill") == 0) {
        terrain = Terrain::Hill;
        return true;
    }
    if (std::strcmp(name, "water") == 0) {
        terrain = Terrain::Water;
        return true;
    }
    return false;
}

bool ParseUnitType(const char* name, UnitType& type)
{
    if (name == nullptr)
        return false;
    if (std::strcmp(name, "infantry") == 0) {
        type = UnitType::Infantry;
        return true;
    }
    if (std::strcmp(name, "artillery") == 0) {
        type = UnitType::Artillery;
        return true;
    }
    return false;
}

bool ParseFormation(const char* name, Formation& formation)
{
    if (name == nullptr)
        return false;
    if (std::strcmp(name, "line") == 0) {
        formation = Formation::Line;
        return true;
    }
    if (std::strcmp(name, "column") == 0) {
        formation = Formation::Column;
        return true;
    }
    if (std::strcmp(name, "limbered") == 0) {
        formation = Formation::Limbered;
        return true;
    }
    if (std::strcmp(name, "deployed") == 0) {
        formation = Formation::Deployed;
        return true;
    }
    return false;
}

bool ParseMapEdge(const char* name, MapEdge& edge)
{
    if (name == nullptr)
        return false;
    if (std::strcmp(name, "west") == 0) {
        edge = MapEdge::West;
        return true;
    }
    if (std::strcmp(name, "east") == 0) {
        edge = MapEdge::East;
        return true;
    }
    if (std::strcmp(name, "north") == 0) {
        edge = MapEdge::North;
        return true;
    }
    if (std::strcmp(name, "south") == 0) {
        edge = MapEdge::South;
        return true;
    }
    return false;
}

} // namespace NationUnborn
