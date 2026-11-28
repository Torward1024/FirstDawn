#pragma once
#include <algorithm>
#include <cstdint>
#include <utility>

namespace firstdawn {
enum class MapArea { Interface, Minimap, World };

// Coordinates here are logical pixels: SDL already scales mouse events.
struct MapView {
    int width, height, sidebar, top, bottom, tileSize, miniHeight;
    int worldWidth, worldHeight;
    bool wrapX;
    int x = 0, y = 0;
    bool trackingMinimap=false,latitudeKnown=false;
    int miniOriginX() const {return trackingMinimap && wrapX ? wrap(int64_t(x)+(std::min(columns(),worldWidth)-worldWidth)/2) : 0;}
    int miniOriginY() const {return trackingMinimap && !latitudeKnown ? y+(std::min(rows(),worldHeight)-worldHeight)/2 : 0;}
    std::pair<int,int> miniWorld(int px,int py) const {
        return {wrap(int64_t(miniOriginX())+int64_t(px)*worldWidth/sidebar),
            miniOriginY()+int(int64_t(py-top)*worldHeight/miniHeight)};
    }
    std::pair<int,int> miniPixel(int wx,int wy) const {
        return {int(int64_t(wrap(int64_t(wx)-miniOriginX()))*sidebar/worldWidth),
            top+int(int64_t(wy-miniOriginY())*miniHeight/worldHeight)};
    }
    int columns() const { return (width - sidebar) / tileSize; }
    int rows() const { return (height - top - bottom) / tileSize; }
    int wrap(int64_t value) const {
        return wrapX ? int((value % worldWidth + worldWidth) % worldWidth) : int(value);
    }
    MapArea area(int px, int py) const {
        if (px >= 0 && px < sidebar && py >= top && py < top + miniHeight) return MapArea::Minimap;
        if (px >= sidebar && px < sidebar + columns() * tileSize && py >= top && py < top + rows() * tileSize) return MapArea::World;
        return MapArea::Interface;
    }
    std::pair<int, int> worldPoint(int px, int py) const {
        return {wrap(int64_t(x) + (px - sidebar) / tileSize), y + (py - top) / tileSize};
    }
    std::pair<int, int> minimapPoint(int px, int py) const {
        auto point=miniWorld(px,py);point.second=std::clamp(point.second,0,worldHeight-1);return point;
    }
    void center(int wx, int wy) {
        x = wrapX ? wrap(int64_t(wx) - columns() / 2) : std::clamp(wx - columns() / 2, 0, std::max(0, worldWidth - columns()));
        y = std::clamp(wy - rows() / 2, 0, std::max(0, worldHeight - rows()));
    }
    bool contains(int wx, int wy) const {
        const int col = wrap(int64_t(wx) - x);
        return col >= 0 && col < columns() && wy >= y && wy < y + rows();
    }
};
inline bool selectionVisible(uint64_t elapsed, unsigned halfPeriod, bool animated) {
    return !animated || halfPeriod == 0 || (elapsed / halfPeriod) % 2 == 0;
}
} // namespace firstdawn
