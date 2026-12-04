#include "canvas/alignment.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace
{
    std::array<int, 3> XLines(const Recti& r) { return { r.Left(), r.x + r.width / 2, r.Right() }; }
    std::array<int, 3> YLines(const Recti& r) { return { r.Top(), r.y + r.height / 2, r.Bottom() }; }

    // Best offset (target - mine) over all pairs, if within pull. Returns false if none.
    bool BestOffset(const std::vector<int>& mine, const std::vector<int>& targets, int pull, int& outOffset)
    {
        int best = pull + 1;
        for (int m : mine)
            for (int t : targets)
                if (std::abs(t - m) < std::abs(best))
                    best = t - m;
        if (std::abs(best) > pull)
            return false;
        outOffset = best;
        return true;
    }
}

namespace Alignment
{
    Recti Align(Recti box, const Moving& moving, const std::vector<Recti>& others, int pull)
    {
        std::vector<int> targetsX, targetsY;
        for (const Recti& o : others)
        {
            for (int x : XLines(o)) targetsX.push_back(x);
            for (int y : YLines(o)) targetsY.push_back(y);
        }

        int offset = 0;
        if (moving.whole)
        {
            const auto xs = XLines(box);
            const auto ys = YLines(box);
            if (BestOffset({ xs.begin(), xs.end() }, targetsX, pull, offset))
                box.x += offset;
            if (BestOffset({ ys.begin(), ys.end() }, targetsY, pull, offset))
                box.y += offset;
            return box;
        }

        // Resize: line up the moving edge directly, or the centre (by moving that edge twice as far).
        auto alignEdge = [&](int edge, int fixed, const std::vector<int>& targets) {
            int bestEdge = edge;
            int bestDist = pull + 1;
            for (int t : targets)
            {
                if (std::abs(t - edge) < bestDist) // edge on target
                {
                    bestDist = std::abs(t - edge);
                    bestEdge = t;
                }
                const int centre = (edge + fixed) / 2; // centre on target
                if (std::abs(t - centre) < bestDist)
                {
                    bestDist = std::abs(t - centre);
                    bestEdge = 2 * t - fixed;
                }
            }
            return bestEdge;
        };

        if (moving.left)
        {
            const int right = box.Right();
            const int left = alignEdge(box.Left(), right, targetsX);
            box.x = left;
            box.width = right - left;
        }
        else if (moving.right)
        {
            box.width = alignEdge(box.Right(), box.Left(), targetsX) - box.x;
        }
        if (moving.top)
        {
            const int bottom = box.Bottom();
            const int top = alignEdge(box.Top(), bottom, targetsY);
            box.y = top;
            box.height = bottom - top;
        }
        else if (moving.bottom)
        {
            box.height = alignEdge(box.Bottom(), box.Top(), targetsY) - box.y;
        }
        return box;
    }

    std::vector<GuideLine> FindGuides(const Recti& box, const std::vector<Recti>& others)
    {
        std::vector<GuideLine> guides;
        for (const Recti& o : others)
        {
            for (int mx : XLines(box))
                for (int ox : XLines(o))
                    if (mx == ox)
                        guides.push_back({ true, mx, std::min(box.Top(), o.Top()), std::max(box.Bottom(), o.Bottom()) });
            for (int my : YLines(box))
                for (int oy : YLines(o))
                    if (my == oy)
                        guides.push_back({ false, my, std::min(box.Left(), o.Left()), std::max(box.Right(), o.Right()) });
        }
        return guides;
    }
}
