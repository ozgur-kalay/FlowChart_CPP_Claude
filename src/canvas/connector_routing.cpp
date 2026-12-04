#include "canvas/connector_routing.hpp"

#include <algorithm>
#include <climits>
#include <queue>

namespace ConnectorRouting
{
    namespace
    {
        std::vector<int> Unique(std::vector<int> v)
        {
            std::sort(v.begin(), v.end());
            v.erase(std::unique(v.begin(), v.end()), v.end());
            return v;
        }

        // Add a line in each gap between neighbouring coordinates: routes through gaps run down their middle.
        // The middle is rounded to the grid; only a gap with no grid line inside gets an off-grid middle.
        std::vector<int> WithMidpoints(const std::vector<int>& v, int grid)
        {
            std::vector<int> out = v;
            for (size_t i = 1; i < v.size(); ++i)
            {
                const int mid = (v[i - 1] + v[i]) / 2;
                const int snapped = RoundToGrid(mid, grid);
                if (snapped > v[i - 1] && snapped < v[i])
                    out.push_back(snapped);
                else if (CeilToGrid(v[i - 1] + 1, grid) < v[i])
                    out.push_back(CeilToGrid(v[i - 1] + 1, grid)); // a grid line exists, just not at the rounded middle
                else
                    out.push_back(mid);
            }
            return Unique(out);
        }

        // Length + bends decide the route; ties are broken by how far bends sit from the centre between
        // the two ends (so equal routes bend halfway). The scale keeps the tie-break below one pixel.
        constexpr long long kCostScale = 1LL << 24;

        constexpr int kDx[4] = { 1, 0, -1, 0 };
        constexpr int kDy[4] = { 0, 1, 0, -1 };
    }

    int FloorToGrid(int v, int grid)
    {
        if (grid <= 1)
            return v;
        const int r = v % grid;
        return r < 0 ? v - r - grid : v - r;
    }

    int CeilToGrid(int v, int grid)
    {
        const int f = FloorToGrid(v, grid);
        return f == v ? v : f + std::max(grid, 1);
    }

    int RoundToGrid(int v, int grid)
    {
        const int f = FloorToGrid(v, grid);
        return (v - f) * 2 >= grid ? f + grid : f;
    }

    std::optional<std::vector<Vec2i>> Route(const Vec2i& from, std::optional<Dir> startDir, const Vec2i& to,
                                            std::optional<Dir> endDir, const std::vector<Recti>& obstacles,
                                            int bendPenalty, int gridSize)
    {
        // Grid lines: both ends + their centre + every obstacle edge (+ midpoints between them).
        const int cx = RoundToGrid((from.x + to.x) / 2, gridSize), cy = RoundToGrid((from.y + to.y) / 2, gridSize);
        std::vector<int> xs{ from.x, to.x, cx }, ys{ from.y, to.y, cy };
        for (const Recti& o : obstacles)
        {
            xs.push_back(o.Left());
            xs.push_back(o.Right());
            ys.push_back(o.Top());
            ys.push_back(o.Bottom());
        }
        xs = WithMidpoints(Unique(xs), gridSize);
        ys = WithMidpoints(Unique(ys), gridSize);

        const int nx = static_cast<int>(xs.size());
        const int ny = static_cast<int>(ys.size());
        auto indexOf = [&](const std::vector<int>& v, int value) {
            return static_cast<int>(std::lower_bound(v.begin(), v.end(), value) - v.begin());
        };
        const int sx = indexOf(xs, from.x), sy = indexOf(ys, from.y);
        const int tx = indexOf(xs, to.x), ty = indexOf(ys, to.y);

        // Precompute what is blocked (grid lines include every obstacle edge, so each obstacle covers a
        // contiguous block of grid indices). Point: strictly inside. Step: its middle strictly inside.
        std::vector<char> pointBlocked(static_cast<size_t>(nx * ny), 0);
        std::vector<char> stepRight(static_cast<size_t>(nx * ny), 0); // (ix,iy) -> (ix+1,iy)
        std::vector<char> stepDown(static_cast<size_t>(nx * ny), 0);  // (ix,iy) -> (ix,iy+1)
        auto at = [&](int ix, int iy) { return static_cast<size_t>(ix * ny + iy); };
        for (const Recti& o : obstacles)
        {
            const int x0 = indexOf(xs, o.Left()), x1 = indexOf(xs, o.Right());
            const int y0 = indexOf(ys, o.Top()), y1 = indexOf(ys, o.Bottom());
            for (int ix = x0; ix <= x1 && ix < nx; ++ix)
                for (int iy = y0; iy <= y1 && iy < ny; ++iy)
                {
                    const bool insideX = ix > x0 && ix < x1;
                    const bool insideY = iy > y0 && iy < y1;
                    if (insideX && insideY)
                        pointBlocked[at(ix, iy)] = 1;
                    if (ix < x1 && insideY)
                        stepRight[at(ix, iy)] = 1; // horizontal step inside the box
                    if (iy < y1 && insideX)
                        stepDown[at(ix, iy)] = 1;  // vertical step inside the box
                }
        }
        auto blockedPoint = [&](int ix, int iy) { return pointBlocked[at(ix, iy)] != 0; };
        auto blockedStep = [&](int ix, int iy, int jx, int jy) {
            if (jx != ix)
                return stepRight[at(std::min(ix, jx), iy)] != 0;
            return stepDown[at(ix, std::min(iy, jy))] != 0;
        };

        // Dijkstra over (grid point, direction of travel).
        const int states = nx * ny * 4;
        std::vector<long long> cost(static_cast<size_t>(states), LLONG_MAX);
        std::vector<int> parent(static_cast<size_t>(states), -1);
        using Entry = std::pair<long long, int>;
        std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;

        auto state = [&](int ix, int iy, int d) { return ((ix * ny) + iy) * 4 + d; };
        for (int d = 0; d < 4; ++d)
        {
            if (startDir && d != *startDir)
                continue;
            const int s = state(sx, sy, d);
            cost[static_cast<size_t>(s)] = 0;
            open.push({ 0, s });
        }

        int bestGoal = -1;
        long long bestGoalCost = LLONG_MAX;
        while (!open.empty())
        {
            const auto [c, s] = open.top();
            open.pop();
            if (c != cost[static_cast<size_t>(s)] || c >= bestGoalCost)
                continue;

            const int d = s % 4;
            const int iy = (s / 4) % ny;
            const int ix = (s / 4) / ny;

            if (ix == tx && iy == ty)
            {
                // Arriving in the wrong direction costs a bend (the stub then turns into the pivot).
                const long long total = c + ((endDir && d != *endDir) ? bendPenalty * kCostScale : 0);
                if (total < bestGoalCost)
                {
                    bestGoalCost = total;
                    bestGoal = s;
                }
                continue;
            }

            for (int nd = 0; nd < 4; ++nd)
            {
                if (nd == (d + 2) % 4)
                    continue; // never turn straight back
                const int jx = ix + kDx[nd], jy = iy + kDy[nd];
                if (jx < 0 || jy < 0 || jx >= nx || jy >= ny)
                    continue;
                if (blockedStep(ix, iy, jx, jy) || blockedPoint(jx, jy))
                    continue;
                const long long len = std::abs(xs[static_cast<size_t>(jx)] - xs[static_cast<size_t>(ix)]) +
                                      std::abs(ys[static_cast<size_t>(jy)] - ys[static_cast<size_t>(iy)]);
                long long step = len * kCostScale;
                if (nd != d)
                {
                    // A bend starts a new segment: vertical segments prefer x near the centre, horizontal y.
                    const int off = (kDx[nd] == 0) ? std::abs(xs[static_cast<size_t>(ix)] - cx)
                                                   : std::abs(ys[static_cast<size_t>(iy)] - cy);
                    step += bendPenalty * kCostScale + off;
                }
                const long long nc = c + step;
                const int ns = state(jx, jy, nd);
                if (nc < cost[static_cast<size_t>(ns)])
                {
                    cost[static_cast<size_t>(ns)] = nc;
                    parent[static_cast<size_t>(ns)] = s;
                    open.push({ nc, ns });
                }
            }
        }

        if (bestGoal < 0)
            return std::nullopt;

        // Walk back, keeping only corners.
        std::vector<Vec2i> pts;
        for (int s = bestGoal; s >= 0; s = parent[static_cast<size_t>(s)])
        {
            const int iy = (s / 4) % ny;
            const int ix = (s / 4) / ny;
            const Vec2i p{ xs[static_cast<size_t>(ix)], ys[static_cast<size_t>(iy)] };
            if (pts.empty() || !(pts.back() == p))
                pts.push_back(p);
        }
        std::reverse(pts.begin(), pts.end());

        std::vector<Vec2i> corners;
        for (const Vec2i& p : pts)
        {
            if (corners.size() >= 2)
            {
                const Vec2i& p0 = corners[corners.size() - 2];
                const Vec2i& p1 = corners.back();
                if ((p0.x == p1.x && p1.x == p.x) || (p0.y == p1.y && p1.y == p.y))
                {
                    corners.back() = p;
                    continue;
                }
            }
            corners.push_back(p);
        }
        return corners;
    }
}
