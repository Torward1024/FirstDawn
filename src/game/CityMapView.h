#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace firstdawn {
// A scrollable city-radius preview, in SDL logical pixels and relative map cells.
class CityMapView {
public:
    CityMapView(int left,int top,int width,int height,int tileSize,const std::vector<std::pair<int,int>>& radius)
        : left_(left),top_(top),columns_(width/tileSize),rows_(height/tileSize),tileSize_(tileSize) {
        minX_=-columns_/2;minY_=-rows_/2;maxX_=columns_-columns_/2-1;maxY_=rows_-rows_/2-1;
        for (const auto& p:radius) {
            minX_=std::min(minX_,int64_t(p.first));maxX_=std::max(maxX_,int64_t(p.first));
            minY_=std::min(minY_,int64_t(p.second));maxY_=std::max(maxY_,int64_t(p.second));
        }
        reset();
    }
    void reset() { x_=std::clamp(int64_t(-columns_/2),minX_,maxX_-columns_+1);y_=std::clamp(int64_t(-rows_/2),minY_,maxY_-rows_+1); }
    void scroll(int dx,int dy) { x_=std::clamp(x_+dx,minX_,maxX_-columns_+1);y_=std::clamp(y_+dy,minY_,maxY_-rows_+1); }
    int columns() const { return columns_; }
    int rows() const { return rows_; }
    std::pair<int,int> offset(int column,int row) const { return {int(x_+column),int(y_+row)}; }
    std::optional<std::pair<int,int>> point(int px,int py) const {
        if (px<left_ || py<top_ || px>=left_+columns_*tileSize_ || py>=top_+rows_*tileSize_) return {};
        return offset((px-left_)/tileSize_,(py-top_)/tileSize_);
    }
private:
    int left_,top_,columns_,rows_,tileSize_;
    int64_t x_=0,y_=0,minX_=0,maxX_=0,minY_=0,maxY_=0;
};
} // namespace firstdawn
