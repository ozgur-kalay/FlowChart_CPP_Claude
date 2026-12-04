#pragma once

#include "document/node.hpp"
#include "math_types.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class CanvasCamera;

// Wrapping and sizing of node text. All layout is in WORLD px so it does not change with zoom.
namespace TextLayout
{
    // Width of text at a font size (world px). Defaults to the real font; tests can replace it.
    using MeasureFn = std::function<int(std::string_view text, int fontSize, FontFace face, const std::string& family)>;
    void SetMeasureFunction(MeasureFn fn);
    int  Measure(std::string_view text, int fontSize, FontFace face = FontFace::Regular, const std::string& family = {});

    struct Line
    {
        int start;       // index into the text
        int end;         // exclusive (a wrapped space / newline after it is not part of the line)
        int height = 0;  // world px (the largest character on the line decides)
        int maxSize = 0; // largest font size on the line (world px)
    };

    int LineHeight(int fontSize);
    // Word-wrap into lines no wider than maxWidth (long words are broken). Always at least one line.
    std::vector<Line> Wrap(std::string_view text, int fontSize, int maxWidth);       // plain text
    std::vector<Line> WrapSection(const TextSection& section, int maxWidth);        // rich text (styles + sizes)
    int   MeasureRange(const TextSection& section, int start, int end);             // world width of [start, end)
    Vec2i NaturalSize(const TextSection& section); // unwrapped (Ctrl+Enter lines only): widest line, total height

    // Height the section's text needs incl. padding (empty: one line at the minimum font size).
    int SectionMinHeight(const TextSection& section, int nodeWidth);

    // Effective title height (never smaller than the title text needs).
    int TitleHeight(const Node& node);
    // Smallest node height that fits the title (effective) + body text at this width.
    int RequiredHeight(const Node& node, int width);
    // Smallest circle diameter (>= `diameter`) whose text area fits the body text.
    int RequiredDiameter(const Node& node, int diameter);
    // Text objects: the size that fits their text exactly (no wrapping; placeholder size when empty).
    Vec2i TextObjectSize(const Node& node);
    // Grows the node if the text needs more room (circles stay round). Returns true if it changed.
    bool FitHeight(Node& node);

    Recti SectionRect(const Node& node, TextSectionId id); // world
    int   DividerY(const Node& node);                        // world

    // A stretch of one style on a placed line (screen px).
    struct ScreenSegment
    {
        int start, end;   // into the section text
        int x, y;         // top-left of the text
        int pixelSize;    // font size on screen
        int width;
        CharStyle style;
    };
    // One wrapped line placed on screen (text centred in its section).
    struct ScreenLine
    {
        int start = 0, end = 0; // into the section text
        int x = 0, y = 0;       // top-left on screen
        int width = 0;          // on screen
        int height = 0;         // on screen
        std::vector<ScreenSegment> segments;
    };
    struct ScreenText
    {
        std::vector<ScreenLine> lines;
        int pixelSize = 0;   // font size on screen
        int lineHeight = 0;  // on screen
        bool readable = true; // false: too small, draw placeholders
    };
    // Alignment of a section (11c-2): its own, or the object's default (Notes top-left, the rest centred).
    HAlign HAlignOf(const Node& node, TextSectionId id);
    VAlign VAlignOf(const Node& node, TextSectionId id);
    // The value to store for a chosen alignment: unset when it equals the default (so charts stay as before).
    std::optional<HAlign> HAlignForStore(const Node& node, TextSectionId id, HAlign a);
    std::optional<VAlign> VAlignForStore(const Node& node, TextSectionId id, VAlign a);

    ScreenText PlaceOnScreen(const Node& node, TextSectionId id, const CanvasCamera& camera);

    // Caret index nearest to a screen point inside the section.
    int HitTest(const Node& node, TextSectionId id, const CanvasCamera& camera, const Vec2i& screenPoint);
    // Screen x of the caret before `index` on a placed line.
    int CaretX(const TextSection& section, const ScreenLine& line, int index);
    // Draw placed text: each style stretch with its face / colour (default colour where unset) + underline / strike.
    void DrawPlaced(const ScreenText& placed, const TextSection& section, Color defaultColour);
}
