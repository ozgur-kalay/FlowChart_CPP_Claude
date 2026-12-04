#pragma once

#include "document/connector.hpp"
#include "document/node.hpp"
#include "math_types.hpp"

#include <optional>
#include <vector>

class Document;

// Where connectors attach and how their paths run. All in WORLD px.
namespace ConnectorGeometry
{
    struct Pivot
    {
        Vec2i pos;
        Side side;
        int permille; // along the side
        bool main;    // corner or edge centre (drawn bigger)
        bool corner;  // one per corner (stored on the Top/Bottom side; the routing picks the side it leaves by)
    };

    // All pivots of an object. Node/group: corners + centres + every kPivotSpacing px. Circles: 4 main ones.
    std::vector<Pivot> Pivots(const Node& node);

    // World point for an attached end, snapped to the nearest pivot of the object's CURRENT size
    // (so resizing keeps the relative position). Free end: its point.
    Vec2i EndPoint(const Document& doc, const ConnectorEnd& end);

    // World point of a connector's start/end (resolves arm ends against the other end).
    Vec2i EndPoint(const Document& doc, const Connector& c, bool start);

    // Makes one end free at a world point. If the other end is attached, the free end becomes an arm of it
    // (and, with `align`, lines up with the pivot's straight line when within kFreeEndAlign px). If the other
    // end is free too, both become plain points (they stay where they are).
    void SetFreeEnd(const Document& doc, Connector& c, bool start, const Vec2i& world, bool align);
    // Attaches one end; a free other end keeps its place and becomes an arm of it.
    void AttachEnd(const Document& doc, Connector& c, bool start, const ConnectorEnd& attached);

    // Builds an attached end from a pivot.
    ConnectorEnd EndFromPivot(int nodeId, const Pivot& pivot);
    ConnectorEnd FreeEnd(const Vec2i& point);

    // Orthogonal path: the hand-edited path while its ends still match, otherwise routed around objects
    // (falls back to a simple L/Z when no route exists). First point = start.
    std::vector<Vec2i> Path(const Document& doc, const Connector& c);

    // Segment mover: moves segment `segment` (path[segment] -> path[segment+1]) across to `coordinate`
    // (y for a horizontal segment, x for a vertical one). Neighbours stretch; the ends never move: moving the
    // first/last segment inserts an extra L (a `stub` px piece straight out of the end, then a joining piece).
    // Moving the segment next to the first/last one is clamped so that end piece stays >= `stub` px.
    std::vector<Vec2i> MoveSegment(const std::vector<Vec2i>& path, int segment, int coordinate, int stub);
    std::vector<Vec2i> Simplify(const std::vector<Vec2i>& pts); // drop repeats, merge straight runs

    // Positions along a path: permille (0..1000 of its length) <-> point.
    Vec2i PointAt(const std::vector<Vec2i>& path, int permille);
    int   PermilleAt(const std::vector<Vec2i>& path, const Vec2i& p); // nearest point on the path

    // A label laid out as a (virtual) Node: rect = its box (world), body = its text. Lets the text
    // layout/editing code treat labels like node text. The box is centred on the label's point on the path,
    // grows with the text (no wrapping; Ctrl+Enter lines) and is at least kLabelMinChars wide.
    // (The virtual node is slightly larger than the drawn box: node text layout uses kSectionPadding.)
    Node LabelBox(const Document& doc, const Connector& c, int labelIndex);
    // The label's visible box (world): drawn, clicked.
    Recti LabelRect(const Document& doc, const Connector& c, int labelIndex);

    int Thickness(const Connector& c); // world px (global default if the connector has none)

    // Is a world point on the path (within `tolerance` world px of a segment)?
    bool PathHit(const std::vector<Vec2i>& path, const Vec2i& p, int thickness, int tolerance);
    // Does the path touch a world rect (box select)?
    bool PathTouches(const std::vector<Vec2i>& path, const Recti& box, int thickness);

    // May an end on object `a` connect to object `b`? Never between a parent and any of its children/grandchildren.
    bool CanConnect(const Document& doc, int a, int b);
}
