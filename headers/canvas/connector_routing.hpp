#pragma once

#include "math_types.hpp"

#include <optional>
#include <vector>

// Orthogonal routing (up/down/left/right only) around rectangular obstacles.
namespace ConnectorRouting
{
    enum Dir : int
    {
        kRight = 0,
        kDown = 1,
        kLeft = 2,
        kUp = 3,
    };

    // Shortest route from `from` to `to` that never enters an obstacle (obstacles are already expanded by
    // the clearance; touching their edges is fine). Each bend adds `bendPenalty`.
    //  - startDir: direction the route must leave `from` in (a stub's outward direction), or none (free end)
    //  - endDir:   direction the route must arrive at `to` in, or none
    //  - gridSize: middle bends are put on grid lines where they fit (off-grid only in gaps too narrow)
    // Returns the corner points incl. from/to, or nullopt if there is no route.
    std::optional<std::vector<Vec2i>> Route(const Vec2i& from, std::optional<Dir> startDir, const Vec2i& to,
                                            std::optional<Dir> endDir, const std::vector<Recti>& obstacles,
                                            int bendPenalty, int gridSize);

    // Grid rounding (works for negative values too).
    int FloorToGrid(int v, int grid);
    int CeilToGrid(int v, int grid);
    int RoundToGrid(int v, int grid);
}
