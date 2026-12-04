#pragma once

#include "math_types.hpp"

#include <vector>

// Alignment guides: snap a moving/resizing box's edges + centre to other boxes' edges + centres.
struct GuideLine
{
    bool vertical = true; // vertical line at x = pos, from..to on y (or horizontal at y = pos)
    int pos = 0;
    int from = 0;
    int to = 0;
};

namespace Alignment
{
    // Which edges of a box may move (resize uses one or two, drag uses all).
    struct Moving
    {
        bool left = false, right = false, top = false, bottom = false;
        bool whole = false; // drag: the whole box moves (edges + centre keep their size)
    };

    // Adjusts `box` so its moving edges/centre line up with any of `others` within `pull` world px.
    // Resizing keeps the fixed edges; minimum sizes are applied by the caller afterwards.
    Recti Align(Recti box, const Moving& moving, const std::vector<Recti>& others, int pull);

    // All guide lines where `box` exactly lines up with `others` (for drawing).
    std::vector<GuideLine> FindGuides(const Recti& box, const std::vector<Recti>& others);
}
