#pragma once
#include "Game.h"
#include <array>
#include <string>

namespace firstdawn {
// Fog controls whether a tile is drawn, not the terrain connections inside it.
// Order matches the JSON masks: N, E, S, W, NE, SE, SW, NW.
inline std::array<std::string,8> terrainNeighbors(const Game& game,int x,int y) {
    constexpr int dx[]={0,1,0,-1,1,1,-1,-1},dy[]={-1,0,1,0,-1,1,1,-1};
    std::array<std::string,8> result;
    for (size_t i=0;i<result.size();++i)
        if (const auto* tile=game.tile(game.wrap(int64_t(x)+dx[i]),y+dy[i]))
            result[i]=game.rules().terrains[size_t(tile->terrain)].id;
    return result;
}
}
