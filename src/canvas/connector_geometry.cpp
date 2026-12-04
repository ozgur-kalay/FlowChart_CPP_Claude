#include "canvas/connector_geometry.hpp"

#include "settings.hpp"
#include "canvas/connector_routing.hpp"

#include "constants/canvas_constants.hpp"
#include "constants/connector_constants.hpp"
#include "document/document.hpp"
#include "document/hierarchy.hpp"
#include "text/text_layout.hpp"

#include <algorithm>
#include <climits>
#include <map>
#include <cstdlib>

using namespace ConnectorConstants;

namespace ConnectorGeometry
{
    namespace
    {
        int SideLength(const Recti& r, Side s)
        {
            return (s == Side::Top || s == Side::Bottom) ? r.width : r.height;
        }

        // Point on a side at `offset` px from the side's start (top-left end).
        Vec2i SidePoint(const Recti& r, Side s, int offset)
        {
            switch (s)
            {
            case Side::Top:    return { r.x + offset, r.y };
            case Side::Bottom: return { r.x + offset, r.Bottom() };
            case Side::Left:   return { r.x, r.y + offset };
            case Side::Right:  return { r.Right(), r.y + offset };
            }
            return r.Position();
        }

        // Pivot offsets along a side of length L: 0, L/2, L (main) + every kPivotSpacing.
        std::vector<std::pair<int, bool>> SideOffsets(int length)
        {
            std::vector<std::pair<int, bool>> offsets{ { 0, true }, { length / 2, true }, { length, true } };
            for (int o = kPivotSpacing; o < length; o += kPivotSpacing)
                if (o != length / 2)
                    offsets.push_back({ o, false });
            return offsets;
        }

        Vec2i Direction(Side s)
        {
            switch (s)
            {
            case Side::Top:    return { 0, -1 };
            case Side::Right:  return { 1, 0 };
            case Side::Bottom: return { 0, 1 };
            case Side::Left:   return { -1, 0 };
            }
            return { 0, 0 };
        }

        bool Horizontal(Side s) { return s == Side::Left || s == Side::Right; }

        // Side of an attached end, if any.
        std::optional<Side> EndSide(const Document& doc, const ConnectorEnd& e)
        {
            if (e.Attached() && doc.FindNode(e.nodeId))
                return e.side;
            return std::nullopt;
        }

        // An end on a CORNER leaves by whichever of the two corner sides faces the other end more.
        Side CornerSide(const Document& doc, const ConnectorEnd& e, Side side, const Vec2i& p, const Vec2i& q)
        {
            const Node* node = doc.FindNode(e.nodeId);
            if (!node || IsRound(node->shape))
                return side;
            const Recti& r = node->rect;
            if (!((p.x == r.x || p.x == r.Right()) && (p.y == r.y || p.y == r.Bottom())))
                return side;
            const Side h = p.x == r.x ? Side::Left : Side::Right;
            const Side v = p.y == r.y ? Side::Top : Side::Bottom;
            const Vec2i d{ q.x - p.x, q.y - p.y };
            const int hs = Direction(h).x * d.x;
            const int vs = Direction(v).y * d.y;
            if (hs > vs)
                return h;
            if (vs > hs)
                return v;
            return side == h || side == v ? side : v;
        }
    }

    std::vector<Pivot> Pivots(const Node& node)
    {
        std::vector<Pivot> pivots;
        if (IsAnnotation(node.shape))
            return pivots; // Text / Note: no connectors
        const Recti& r = node.rect;
        for (const Side s : { Side::Top, Side::Right, Side::Bottom, Side::Left })
        {
            const int length = SideLength(r, s);
            if (IsRound(node.shape))
            {
                pivots.push_back({ SidePoint(r, s, length / 2), s, 500, true, false });
                continue;
            }
            for (const auto& [offset, main] : SideOffsets(length))
                if (offset != 0 && offset != length) // corners are added once each, below
                    pivots.push_back({ SidePoint(r, s, offset), s, length > 0 ? offset * 1000 / length : 0, main, false });
        }
        if (!IsRound(node.shape))
        {
            pivots.push_back({ { r.x, r.y }, Side::Top, 0, true, true });
            pivots.push_back({ { r.Right(), r.y }, Side::Top, 1000, true, true });
            pivots.push_back({ { r.Right(), r.Bottom() }, Side::Bottom, 1000, true, true });
            pivots.push_back({ { r.x, r.Bottom() }, Side::Bottom, 0, true, true });
        }
        return pivots;
    }

    Vec2i EndPoint(const Document& doc, const ConnectorEnd& end)
    {
        const Node* node = end.Attached() ? doc.FindNode(end.nodeId) : nullptr;
        if (!node)
            return end.point;

        const Recti& r = node->rect;
        const int length = SideLength(r, end.side);
        if (IsRound(node->shape))
            return SidePoint(r, end.side, length / 2);

        // Relative position kept across resizes, then snapped to the nearest pivot.
        const int wanted = length * end.permille / 1000;
        int best = 0;
        for (const auto& [offset, main] : SideOffsets(length))
            if (std::abs(offset - wanted) < std::abs(best - wanted))
                best = offset;
        return SidePoint(r, end.side, best);
    }

    Vec2i EndPoint(const Document& doc, const Connector& c, bool start)
    {
        const ConnectorEnd& e = start ? c.start : c.end;
        const ConnectorEnd& other = start ? c.end : c.start;
        if (!e.Attached() && e.arm && other.Attached() && doc.FindNode(other.nodeId))
            return EndPoint(doc, other) + e.point;
        return EndPoint(doc, e);
    }

    void SetFreeEnd(const Document& doc, Connector& c, bool start, const Vec2i& world, bool align)
    {
        ConnectorEnd& e = start ? c.start : c.end;
        ConnectorEnd& other = start ? c.end : c.start;
        const Vec2i otherWorld = EndPoint(doc, c, !start); // before anything changes
        const bool otherAttached = other.Attached() && doc.FindNode(other.nodeId);

        e.nodeId = 0;
        if (!otherAttached)
        {
            e.arm = false;
            e.point = world;
            other.arm = false; // both free: plain points, staying where they are
            other.point = otherWorld;
            return;
        }

        Vec2i rel{ world.x - otherWorld.x, world.y - otherWorld.y };
        if (align)
        {
            // In front of the pivot and close to its straight line: line up exactly (no small bend).
            const Vec2i d = Direction(other.side);
            const int along = rel.x * d.x + rel.y * d.y;
            int& across = d.x != 0 ? rel.y : rel.x;
            if (along > 0 && std::abs(across) <= kFreeEndAlign)
                across = 0;
        }
        e.arm = true;
        e.point = rel;
    }

    void AttachEnd(const Document& doc, Connector& c, bool start, const ConnectorEnd& attached)
    {
        const ConnectorEnd& other = start ? c.end : c.start;
        const bool otherFree = !other.Attached() || !doc.FindNode(other.nodeId);
        const Vec2i otherWorld = EndPoint(doc, c, !start);
        (start ? c.start : c.end) = attached;
        (start ? c.start : c.end).arm = false;
        if (otherFree)
            SetFreeEnd(doc, c, !start, otherWorld, false);
    }

    ConnectorEnd EndFromPivot(int nodeId, const Pivot& pivot)
    {
        ConnectorEnd e;
        e.nodeId = nodeId;
        e.side = pivot.side;
        e.permille = pivot.permille;
        e.point = pivot.pos;
        return e;
    }

    ConnectorEnd FreeEnd(const Vec2i& point)
    {
        ConnectorEnd e;
        e.point = point;
        return e;
    }

    namespace
    {
        int Grid() { return Settings::GridSize(); } // project setting (11d-3): read each time

        // End of the straight piece out of a pivot: at least kRouteStubCells grid cells, ending on a grid line.
        Vec2i StubEnd(const Vec2i& p, Side s)
        {
            const int len = Settings::Current().stubCells * Grid();
            switch (s)
            {
            case Side::Right:  return { ConnectorRouting::CeilToGrid(p.x + len, Grid()), p.y };
            case Side::Left:   return { ConnectorRouting::FloorToGrid(p.x - len, Grid()), p.y };
            case Side::Bottom: return { p.x, ConnectorRouting::CeilToGrid(p.y + len, Grid()) };
            case Side::Top:    return { p.x, ConnectorRouting::FloorToGrid(p.y - len, Grid()) };
            }
            return p;
        }

        // A stub that would run into another object is shortened to stop before it: clearance away and on the grid
        // if that fits, otherwise halfway to it. Groups are only hit by their border (their inside is open).
        void ClampStub(const Document& doc, int ownId, const Vec2i& a, Side s, Vec2i& a1)
        {
            const Vec2i d = Direction(s);
            const bool h = Horizontal(s);
            int reach = h ? (a1.x - a.x) * d.x : (a1.y - a.y) * d.y; // stub length
            const int across = h ? a.y : a.x;
            for (const Node& n : doc.Nodes())
            {
                if (n.id == ownId || IsGroup(n.shape) || IsAnnotation(n.shape))
                    continue;
                const Recti& r = n.rect;
                const int lo = h ? r.Top() : r.Left(), hi = h ? r.Bottom() : r.Right();
                if (across <= lo || across >= hi)
                    continue;
                // distance from the pivot to the object's near edge, along the stub
                const int nearEdge = h ? (d.x > 0 ? r.Left() - a.x : a.x - r.Right())
                                       : (d.y > 0 ? r.Top() - a.y : a.y - r.Bottom());
                if (nearEdge <= 0 || nearEdge >= reach + kRouteClearance)
                    continue;
                const int pos = h ? a.x : a.y;
                const int dir = h ? d.x : d.y;
                int end = pos + dir * (nearEdge - kRouteClearance); // clearance away
                end = dir > 0 ? ConnectorRouting::FloorToGrid(end, Grid()) : ConnectorRouting::CeilToGrid(end, Grid());
                int len = (end - pos) * dir;
                if (len <= 0)
                    len = nearEdge / 2; // too close: halfway
                reach = std::min(reach, len);
            }
            if (h)
                a1.x = a.x + d.x * reach;
            else
                a1.y = a.y + d.y * reach;
        }

        // Two ends facing each other closer than both stubs need: both stubs end halfway (on the grid if one fits).
        void FitFacingStubs(const Vec2i& a, Side sa, Vec2i& a1, const Vec2i& b, Side sb, Vec2i& b1)
        {
            const Vec2i da = Direction(sa), db = Direction(sb);
            if (da.x + db.x != 0 || da.y + db.y != 0)
                return; // not opposite sides
            const bool h = Horizontal(sa);
            const int pa = h ? a.x : a.y, pb = h ? b.x : b.y;
            const int dir = h ? da.x : da.y;
            int& ea = h ? a1.x : a1.y;
            int& eb = h ? b1.x : b1.y;
            if ((pb - pa) * dir <= 0 || (eb - ea) * dir >= 0)
                return; // not facing, or the stubs don't overlap
            const int mid = (pa + pb) / 2;
            const int snapped = ConnectorRouting::RoundToGrid(mid, Grid());
            const int lo = std::min(pa, pb), hi = std::max(pa, pb);
            ea = eb = (snapped > lo && snapped < hi) ? snapped : mid;
        }

        // 9a simple path (L / Z between the stubs). Used when no route exists.
        std::vector<Vec2i> SimpleMiddle(const Vec2i& a1, std::optional<Side> sa, const Vec2i& b1, std::optional<Side> sb)
        {
            const bool leaveH = sa ? Horizontal(*sa) : std::abs(b1.x - a1.x) >= std::abs(b1.y - a1.y);
            const bool enterH = sb ? Horizontal(*sb) : leaveH;
            std::vector<Vec2i> pts{ a1 };
            if (leaveH && enterH)
            {
                const int midX = ConnectorRouting::RoundToGrid((a1.x + b1.x) / 2, Grid());
                pts.push_back({ midX, a1.y });
                pts.push_back({ midX, b1.y });
            }
            else if (!leaveH && !enterH)
            {
                const int midY = ConnectorRouting::RoundToGrid((a1.y + b1.y) / 2, Grid());
                pts.push_back({ a1.x, midY });
                pts.push_back({ b1.x, midY });
            }
            else if (leaveH && !enterH)
                pts.push_back({ b1.x, a1.y });
            else
                pts.push_back({ a1.x, b1.y });
            pts.push_back(b1);
            return pts;
        }

        std::vector<Vec2i> Clean(const std::vector<Vec2i>& pts)
        {
            std::vector<Vec2i> out;
            for (const Vec2i& p : pts)
            {
                if (!out.empty() && out.back() == p)
                    continue;
                if (out.size() >= 2)
                {
                    const Vec2i& p0 = out[out.size() - 2];
                    const Vec2i& p1 = out.back();
                    if ((p0.x == p1.x && p1.x == p.x) || (p0.y == p1.y && p1.y == p.y))
                    {
                        const bool between = (p0.x == p.x) ? ((p1.y - p0.y) * (p.y - p1.y) >= 0)
                                                           : ((p1.x - p0.x) * (p.x - p1.x) >= 0);
                        if (between)
                            out.back() = p;
                        else
                            out.push_back(p);
                        continue;
                    }
                }
                out.push_back(p);
            }
            return out;
        }

        ConnectorRouting::Dir ToDir(const Vec2i& d)
        {
            if (d.x > 0) return ConnectorRouting::kRight;
            if (d.x < 0) return ConnectorRouting::kLeft;
            if (d.y > 0) return ConnectorRouting::kDown;
            return ConnectorRouting::kUp;
        }

        // Obstacles for one connector (agreed rules):
        //  - normal nodes: always (incl. the two connected ones - the stubs get the ends out of them)
        //  - groups: only when the connector STARTS on a group, and never that group's own parents
        //  - clearance is rounded outwards to the grid (so routes run on grid lines)
        //  - a stub end inside that band: the plain clearance is used, then no clearance at all (squeeze past)
        //  - a stub end truly inside an object (e.g. a free end dropped on a node): that object is ignored
        std::vector<Recti> Obstacles(const Document& doc, const Connector& c, const Vec2i& a1, const Vec2i& b1)
        {
            const Node* startNode = c.start.Attached() ? doc.FindNode(c.start.nodeId) : nullptr;
            const bool groupStart = startNode && IsGroup(startNode->shape);

            const int m = kRouteSearchMargin;
            const Recti area{ std::min(a1.x, b1.x) - m, std::min(a1.y, b1.y) - m, std::abs(a1.x - b1.x) + 2 * m,
                              std::abs(a1.y - b1.y) + 2 * m };

            std::vector<Recti> obstacles;
            for (const Node& n : doc.Nodes())
            {
                if (IsAnnotation(n.shape))
                    continue; // Text / Note: connectors go over them (decided 2026-11-26)
                if (IsGroup(n.shape))
                {
                    if (!groupStart || Hierarchy::IsDescendant(doc, startNode->id, n.id))
                        continue;
                }
                const Recti r = n.rect.Expanded(kRouteClearance);
                if (!r.Touches(area))
                    continue;
                const auto inside = [](const Recti& box, const Vec2i& p) {
                    return p.x > box.Left() && p.x < box.Right() && p.y > box.Top() && p.y < box.Bottom();
                };
                if (inside(n.rect, a1) || inside(n.rect, b1))
                    continue;
                const int gl = ConnectorRouting::FloorToGrid(r.Left(), Grid());
                const int gt = ConnectorRouting::FloorToGrid(r.Top(), Grid());
                const Recti g{ gl, gt, ConnectorRouting::CeilToGrid(r.Right(), Grid()) - gl,
                               ConnectorRouting::CeilToGrid(r.Bottom(), Grid()) - gt };
                const auto free = [&](const Recti& box) { return !inside(box, a1) && !inside(box, b1); };
                obstacles.push_back(free(g) ? g : free(r) ? r : n.rect);
            }
            return obstacles;
        }

        // Routes only change when an end or an obstacle changes: remember the last result per connector.
        struct CacheEntry
        {
            std::vector<int> key;
            std::vector<Vec2i> path;
        };
        std::map<std::pair<const Document*, int>, CacheEntry>& Cache()
        {
            static std::map<std::pair<const Document*, int>, CacheEntry> cache;
            return cache;
        }
    }

    std::vector<Vec2i> Path(const Document& doc, const Connector& c)
    {
        const Vec2i a = EndPoint(doc, c, true);
        const Vec2i b = EndPoint(doc, c, false);
        if (c.manualPath.size() >= 2 && c.manualPath.front() == a && c.manualPath.back() == b)
            return c.manualPath; // hand-edited and the ends haven't moved

        std::optional<Side> sa = EndSide(doc, c.start);
        std::optional<Side> sb = EndSide(doc, c.end);
        if (sa)
            sa = CornerSide(doc, c.start, *sa, a, b);
        if (sb)
            sb = CornerSide(doc, c.end, *sb, b, a);

        // One attached end + a free end straight in front of it: a straight line (no stub, no bends).
        for (int i = 0; i < 2; ++i)
        {
            const std::optional<Side> s = i == 0 ? sa : sb;
            const std::optional<Side> other = i == 0 ? sb : sa;
            if (!s || other)
                continue;
            const Vec2i p = i == 0 ? a : b, q = i == 0 ? b : a;
            const Vec2i d = Direction(*s);
            const int along = (q.x - p.x) * d.x + (q.y - p.y) * d.y;
            const bool inLine = d.x != 0 ? q.y == p.y : q.x == p.x;
            if (inLine && along > 0)
                return { a, b };
        }

        Vec2i a1 = sa ? StubEnd(a, *sa) : a;
        Vec2i b1 = sb ? StubEnd(b, *sb) : b;
        if (sa)
            ClampStub(doc, c.start.nodeId, a, *sa, a1);
        if (sb)
            ClampStub(doc, c.end.nodeId, b, *sb, b1);
        if (sa && sb)
            FitFacingStubs(a, *sa, a1, b, *sb, b1);

        const std::vector<Recti> obstacles = Obstacles(doc, c, a1, b1);
        const std::optional<ConnectorRouting::Dir> startDir =
            sa ? std::optional<ConnectorRouting::Dir>(ToDir(Direction(*sa))) : std::nullopt;
        // Arriving at b1 heading INTO the pivot = opposite of the end side's outward direction.
        const std::optional<ConnectorRouting::Dir> endDir =
            sb ? std::optional<ConnectorRouting::Dir>(ToDir({ -Direction(*sb).x, -Direction(*sb).y })) : std::nullopt;

        std::vector<int> key{ a.x, a.y, a1.x, a1.y, b.x, b.y, b1.x, b1.y, startDir ? *startDir : -1, endDir ? *endDir : -1 };
        for (const Recti& o : obstacles)
            key.insert(key.end(), { o.x, o.y, o.width, o.height });

        CacheEntry& entry = Cache()[{ &doc, c.id }];
        if (entry.key == key && !entry.path.empty())
            return entry.path;

        std::vector<Vec2i> pts{ a };
        if (const auto route = ConnectorRouting::Route(a1, startDir, b1, endDir, obstacles, kRouteBendPenalty, Grid()))
            pts.insert(pts.end(), route->begin(), route->end());
        else
        {
            const std::vector<Vec2i> simple = SimpleMiddle(a1, sa, b1, sb); // no route: fall back (may cross)
            pts.insert(pts.end(), simple.begin(), simple.end());
        }
        pts.push_back(b);

        entry.key = std::move(key);
        entry.path = Clean(pts);
        return entry.path;
    }

    std::vector<Vec2i> Simplify(const std::vector<Vec2i>& pts)
    {
        return Clean(pts);
    }

    std::vector<Vec2i> MoveSegment(const std::vector<Vec2i>& path, int segment, int coordinate, int stub)
    {
        const int count = static_cast<int>(path.size()) - 1; // number of segments
        if (segment < 0 || segment >= count)
            return path;
        const Vec2i p = path[static_cast<size_t>(segment)];
        const Vec2i q = path[static_cast<size_t>(segment) + 1];
        const bool horizontal = p.y == q.y;
        const auto moved = [&](Vec2i v) {
            (horizontal ? v.y : v.x) = coordinate;
            return v;
        };
        const int length = std::abs(q.x - p.x) + std::abs(q.y - p.y);
        const bool first = segment == 0, last = segment == count - 1;

        // A segment next to the first/last one can't squeeze that end piece below `stub` (or turn it back
        // into the object): clamp how far it moves.
        {
            const auto axis = [&](const Vec2i& v) { return horizontal ? v.y : v.x; };
            int lo = INT_MIN, hi = INT_MAX;
            if (segment == 1)
            {
                const Vec2i s0 = path[0], s1 = path[1];
                const int d = (axis(s1) > axis(s0)) - (axis(s1) < axis(s0));
                if (d > 0) lo = std::max(lo, axis(s0) + stub);
                if (d < 0) hi = std::min(hi, axis(s0) - stub);
            }
            if (segment == count - 2)
            {
                const Vec2i e0 = path[path.size() - 2], e1 = path.back();
                const int d = (axis(e1) > axis(e0)) - (axis(e1) < axis(e0));
                if (d > 0) hi = std::min(hi, axis(e1) - stub);
                if (d < 0) lo = std::max(lo, axis(e1) + stub);
            }
            if (lo > hi)
                return path; // no room to move
            coordinate = std::clamp(coordinate, lo, hi);
        }
        int s = std::min(stub, (first && last) ? length / 2 : length);
        s = std::max(s, 0);
        const Vec2i dir{ (q.x > p.x) - (q.x < p.x), (q.y > p.y) - (q.y < p.y) };

        std::vector<Vec2i> out;
        for (int i = 0; i < static_cast<int>(path.size()); ++i)
        {
            const Vec2i v = path[static_cast<size_t>(i)];
            if (i == segment)
            {
                if (first) // keep the start: straight piece out of it, then across
                {
                    out.push_back(v);
                    const Vec2i stubEnd{ v.x + dir.x * s, v.y + dir.y * s };
                    out.push_back(stubEnd);
                    out.push_back(moved(stubEnd));
                }
                else
                    out.push_back(moved(v));
            }
            else if (i == segment + 1)
            {
                if (last) // keep the end the same way
                {
                    const Vec2i stubStart{ v.x - dir.x * s, v.y - dir.y * s };
                    out.push_back(moved(stubStart));
                    out.push_back(stubStart);
                    out.push_back(v);
                }
                else
                    out.push_back(moved(v));
            }
            else
                out.push_back(v);
        }
        return Clean(out);
    }

    Vec2i PointAt(const std::vector<Vec2i>& path, int permille)
    {
        if (path.empty())
            return {};
        long long total = 0;
        for (size_t i = 0; i + 1 < path.size(); ++i)
            total += std::abs(path[i + 1].x - path[i].x) + std::abs(path[i + 1].y - path[i].y);
        long long want = total * std::clamp(permille, 0, 1000) / 1000;
        for (size_t i = 0; i + 1 < path.size(); ++i)
        {
            const Vec2i a = path[i], b = path[i + 1];
            const int len = std::abs(b.x - a.x) + std::abs(b.y - a.y);
            if (want <= len)
            {
                const int t = static_cast<int>(want);
                return { a.x + ((b.x > a.x) - (b.x < a.x)) * t, a.y + ((b.y > a.y) - (b.y < a.y)) * t };
            }
            want -= len;
        }
        return path.back();
    }

    int PermilleAt(const std::vector<Vec2i>& path, const Vec2i& p)
    {
        long long total = 0, bestAlong = 0, walked = 0;
        long long bestDist = -1;
        for (size_t i = 0; i + 1 < path.size(); ++i)
        {
            const Vec2i a = path[i], b = path[i + 1];
            const int len = std::abs(b.x - a.x) + std::abs(b.y - a.y);
            // Nearest point on this axis-aligned segment.
            const Vec2i q{ std::clamp(p.x, std::min(a.x, b.x), std::max(a.x, b.x)),
                           std::clamp(p.y, std::min(a.y, b.y), std::max(a.y, b.y)) };
            const long long dist = 1LL * (p.x - q.x) * (p.x - q.x) + 1LL * (p.y - q.y) * (p.y - q.y);
            if (bestDist < 0 || dist < bestDist)
            {
                bestDist = dist;
                bestAlong = walked + std::abs(q.x - a.x) + std::abs(q.y - a.y);
            }
            walked += len;
        }
        total = walked;
        return total > 0 ? static_cast<int>(bestAlong * 1000 / total) : 500;
    }

    Node LabelBox(const Document& doc, const Connector& c, int labelIndex)
    {
        Node box;
        box.id = -1;
        box.shape = ObjectKind::Node;
        if (labelIndex < 0 || labelIndex >= static_cast<int>(c.labels.size()))
            return box;
        const ConnectorLabel& label = c.labels[static_cast<size_t>(labelIndex)];
        box.body.text = label.text;
        box.body.fontSize = label.fontSize;
        box.body.runs = label.runs;
        box.body.hAlign = label.hAlign;
        box.body.fontFamily = label.fontFamily;

        // Lines only break at Ctrl+Enter: size the box to the (styled) text.
        const int pad = kLabelPadding;
        const Vec2i natural = TextLayout::NaturalSize(box.body);
        const int width = std::max(natural.x, TextLayout::Measure(std::string(static_cast<size_t>(kLabelMinChars), '0'),
                                                                  label.fontSize, FontFace::Regular, label.fontFamily)) +
                          2 * pad + 2; // +2: never wrap on rounding
        const int height = natural.y + 2 * pad;

        const Vec2i centre = PointAt(Path(doc, c), label.permille);
        // Node text layout keeps kSectionPadding from the edges: grow the virtual node by the difference.
        const int extra = std::max(0, TextConstants::kSectionPadding - kLabelPadding);
        box.rect = Recti{ centre.x - width / 2, centre.y - height / 2, width, height }.Expanded(extra);
        return box;
    }

    Recti LabelRect(const Document& doc, const Connector& c, int labelIndex)
    {
        const int extra = std::max(0, TextConstants::kSectionPadding - kLabelPadding);
        return LabelBox(doc, c, labelIndex).rect.Expanded(-extra);
    }

    int Thickness(const Connector& c)
    {
        return c.thickness > 0 ? std::max(c.thickness, kMinThickness) : kDefaultThickness;
    }

    namespace
    {
        Recti SegmentRect(const Vec2i& p, const Vec2i& q, int pad)
        {
            const int x0 = std::min(p.x, q.x), y0 = std::min(p.y, q.y);
            return { x0 - pad, y0 - pad, std::abs(p.x - q.x) + 2 * pad + 1, std::abs(p.y - q.y) + 2 * pad + 1 };
        }
    }

    bool PathHit(const std::vector<Vec2i>& path, const Vec2i& p, int thickness, int tolerance)
    {
        for (size_t i = 1; i < path.size(); ++i)
            if (SegmentRect(path[i - 1], path[i], thickness / 2 + tolerance).Contains(p))
                return true;
        return false;
    }

    bool PathTouches(const std::vector<Vec2i>& path, const Recti& box, int thickness)
    {
        for (size_t i = 1; i < path.size(); ++i)
            if (SegmentRect(path[i - 1], path[i], thickness / 2).Touches(box))
                return true;
        return false;
    }

    bool CanConnect(const Document& doc, int a, int b)
    {
        if (a == 0 || b == 0 || a == b)
            return true; // free ends, or two pivots of the same object
        return !Hierarchy::IsDescendant(doc, a, b) && !Hierarchy::IsDescendant(doc, b, a);
    }
}
