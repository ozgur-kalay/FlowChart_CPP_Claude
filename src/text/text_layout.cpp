#include "text/text_layout.hpp"

#include "canvas/canvas_camera.hpp"
#include "constants/colour_constants.hpp"
#include "constants/node_constants.hpp"
#include "constants/text_constants.hpp"
#include "text/font_cache.hpp"

#include <algorithm>
#include <cstdlib>

using namespace TextConstants;

namespace TextLayout
{
    namespace
    {
        MeasureFn& MeasureFunction()
        {
            static MeasureFn fn = [](std::string_view text, int size, FontFace face, const std::string& family) {
                return FontCache::GetInstance().MeasureWidth(text, size, face, family);
            };
            return fn;
        }

        int TextAreaWidth(int nodeWidth)
        {
            return std::max(1, nodeWidth - 2 * kSectionPadding);
        }
    }

    void SetMeasureFunction(MeasureFn fn)
    {
        MeasureFunction() = std::move(fn);
    }

    int Measure(std::string_view text, int fontSize, FontFace face, const std::string& family)
    {
        return MeasureFunction()(text, fontSize, face, family);
    }

    int LineHeight(int fontSize)
    {
        return fontSize + fontSize * kLineSpacingPercent / 100;
    }

    namespace
    {
        // Greedy word wrap; `width(a, b)` = world width of text[a, b).
        std::vector<Line> WrapWith(std::string_view text, int maxWidth, const std::function<int(int, int)>& width)
        {
        std::vector<Line> lines;
        const int n = static_cast<int>(text.size());
        int paragraphStart = 0;

        while (true)
        {
            int paragraphEnd = paragraphStart;
            while (paragraphEnd < n && text[static_cast<size_t>(paragraphEnd)] != '\n')
                ++paragraphEnd;

            // Greedy word wrap inside [paragraphStart, paragraphEnd).
            int lineStart = paragraphStart;
            if (lineStart == paragraphEnd)
                lines.push_back({ lineStart, lineStart }); // empty line
            while (lineStart < paragraphEnd)
            {
                int lastSpace = -1;
                int end = lineStart;
                while (end < paragraphEnd)
                {
                    const int w = width(lineStart, end + 1);
                    if (w > maxWidth && end > lineStart)
                        break;
                    if (text[static_cast<size_t>(end)] == ' ')
                        lastSpace = end;
                    ++end;
                }

                if (end >= paragraphEnd)
                {
                    lines.push_back({ lineStart, paragraphEnd });
                    break;
                }
                if (text[static_cast<size_t>(end)] == ' ')
                {
                    lines.push_back({ lineStart, end }); // the overflowing char is a space: break there
                    lineStart = end + 1;
                }
                else if (lastSpace > lineStart)
                {
                    lines.push_back({ lineStart, lastSpace }); // break at the last space (space dropped)
                    lineStart = lastSpace + 1;
                }
                else
                {
                    lines.push_back({ lineStart, end }); // one long word: break inside it
                    lineStart = end;
                }
            }

            if (paragraphEnd >= n)
                break;
            paragraphStart = paragraphEnd + 1; // skip '\n'
            if (paragraphStart == n)
            {
                lines.push_back({ n, n }); // text ends with a newline: caret line after it
                break;
            }
        }
        return lines;
    }
    }

    std::vector<Line> Wrap(std::string_view text, int fontSize, int maxWidth)
    {
        std::vector<Line> lines = WrapWith(text, maxWidth, [&](int a, int b) {
            return Measure(text.substr(static_cast<size_t>(a), static_cast<size_t>(b - a)), fontSize);
        });
        for (Line& l : lines)
        {
            l.height = LineHeight(fontSize);
            l.maxSize = fontSize;
        }
        return lines;
    }

    namespace
    {
        int SizeOf(const TextSection& section, const CharStyle& style)
        {
            return style.size ? *style.size : section.fontSize;
        }

        // World width of [a, b) given per-character styles (equal-style stretches measured together).
        int MeasureStyled(const TextSection& section, const std::vector<CharStyle>& styles, int a, int b)
        {
            int total = 0;
            int i = a;
            while (i < b)
            {
                int j = i + 1;
                while (j < b && styles[static_cast<size_t>(j)] == styles[static_cast<size_t>(i)])
                    ++j;
                const CharStyle& st = styles[static_cast<size_t>(i)];
                total += Measure(std::string_view(section.text).substr(static_cast<size_t>(i), static_cast<size_t>(j - i)),
                                 SizeOf(section, st), st.Face(), section.fontFamily);
                i = j;
            }
            return total;
        }
    }

    int MeasureRange(const TextSection& section, int a, int b)
    {
        const std::vector<CharStyle> styles = RichText::Expand(static_cast<int>(section.text.size()), section.runs);
        return MeasureStyled(section, styles, a, b);
    }

    std::vector<Line> WrapSection(const TextSection& section, int maxWidth)
    {
        const std::vector<CharStyle> styles = RichText::Expand(static_cast<int>(section.text.size()), section.runs);
        std::vector<Line> lines = WrapWith(section.text, maxWidth,
                                           [&](int a, int b) { return MeasureStyled(section, styles, a, b); });
        for (Line& l : lines)
        {
            l.maxSize = 0;
            for (int i = l.start; i < l.end; ++i)
                l.maxSize = std::max(l.maxSize, SizeOf(section, styles[static_cast<size_t>(i)]));
            if (l.maxSize == 0) // empty line: the size of what would be typed there
                l.maxSize = l.start > 0 ? SizeOf(section, styles[static_cast<size_t>(l.start - 1)]) : section.fontSize;
            l.height = LineHeight(l.maxSize);
        }
        return lines;
    }

    Vec2i NaturalSize(const TextSection& section)
    {
        const std::vector<Line> lines = WrapSection(section, 1 << 28); // lines only break at Ctrl+Enter
        int width = 0, height = 0;
        for (const Line& l : lines)
        {
            width = std::max(width, MeasureRange(section, l.start, l.end));
            height += l.height;
        }
        return { width, height };
    }

    int SectionMinHeight(const TextSection& section, int nodeWidth)
    {
        if (section.text.empty())
            return 2 * kSectionPadding + LineHeight(kMinFontSize);
        int height = 0;
        for (const Line& l : WrapSection(section, TextAreaWidth(nodeWidth)))
            height += l.height;
        return 2 * kSectionPadding + height;
    }

    int TitleHeight(const Node& node)
    {
        if (!IsGroup(node.shape))
            return 0; // Node / Junction / Question have ONE text area: the body. Only groups have a title bar.
        return std::max(node.titleHeight, SectionMinHeight(node.title, node.rect.width));
    }

    int RequiredHeight(const Node& node, int width)
    {
        if (IsGroup(node.shape)) // title bar + an empty board (children are checked by the editor)
        {
            Node probe = node;
            probe.rect.width = width;
            return std::max(NodeConstants::kMinGroupHeight, TitleHeight(probe) + 2 * NodeConstants::kGroupMargin);
        }
        if (IsRound(node.shape))
            return std::max(NodeConstants::kMinRoundSize, SectionMinHeight(node.body, width));
        Node probe = node;
        probe.rect.width = width;
        const int needed = TitleHeight(probe) + SectionMinHeight(node.body, width);
        return std::max(NodeConstants::kMinHeight, needed);
    }

    int RequiredDiameter(const Node& node, int diameter)
    {
        // Wider circle = wider text area = fewer lines: grow until the text fits (converges quickly).
        int d = std::max(diameter, NodeConstants::kMinRoundSize);
        for (int i = 0; i < 16; ++i)
        {
            const int needed = SectionMinHeight(node.body, d);
            if (needed <= d)
                break;
            d = needed;
        }
        return d;
    }

    Vec2i TextObjectSize(const Node& node)
    {
        // Lines only break at Ctrl+Enter; empty = the size of the placeholder.
        TextSection measured = node.body;
        if (measured.text.empty())
        {
            measured.text = kTextPlaceholder;
            measured.runs.clear();
        }
        const Vec2i natural = NaturalSize(measured);
        return { natural.x + 2 * kSectionPadding + 2, // +2: never wrap on rounding
                 natural.y + 2 * kSectionPadding };
    }

    bool FitHeight(Node& node)
    {
        if (node.shape == ObjectKind::Text) // always exactly the size of its text (grows and shrinks)
        {
            const Vec2i size = TextObjectSize(node);
            if (node.rect.width == size.x && node.rect.height == size.y)
                return false;
            node.rect.width = size.x;
            node.rect.height = size.y;
            return true;
        }
        if (IsRound(node.shape))
        {
            const int d = RequiredDiameter(node, std::max(node.rect.width, node.rect.height));
            if (node.rect.width == d && node.rect.height == d)
                return false;
            node.rect.width = node.rect.height = d; // always round; grows from the top-left
            return true;
        }
        const int required = RequiredHeight(node, node.rect.width);
        if (node.rect.height >= required)
            return false;
        node.rect.height = required;
        return true;
    }

    int DividerY(const Node& node)
    {
        return node.rect.y + TitleHeight(node);
    }

    Recti SectionRect(const Node& node, TextSectionId id)
    {
        const int divider = DividerY(node);
        if (id == TextSectionId::Title)
            return { node.rect.x, node.rect.y, node.rect.width, divider - node.rect.y };
        return { node.rect.x, divider, node.rect.width, node.rect.Bottom() - divider };
    }

    HAlign HAlignOf(const Node& node, TextSectionId id)
    {
        if (const auto a = node.Section(id).hAlign)
            return *a;
        return node.shape == ObjectKind::Note ? HAlign::Left : HAlign::Centre; // Notes read like a sticky note
    }

    VAlign VAlignOf(const Node& node, TextSectionId id)
    {
        if (const auto a = node.Section(id).vAlign)
            return *a;
        return node.shape == ObjectKind::Note ? VAlign::Top : VAlign::Middle;
    }

    std::optional<HAlign> HAlignForStore(const Node& node, TextSectionId id, HAlign a)
    {
        Node probe = node;
        probe.Section(id).hAlign.reset();
        return HAlignOf(probe, id) == a ? std::nullopt : std::optional<HAlign>(a);
    }

    std::optional<VAlign> VAlignForStore(const Node& node, TextSectionId id, VAlign a)
    {
        Node probe = node;
        probe.Section(id).vAlign.reset();
        return VAlignOf(probe, id) == a ? std::nullopt : std::optional<VAlign>(a);
    }

    ScreenText PlaceOnScreen(const Node& node, TextSectionId id, const CanvasCamera& camera)
    {
        const TextSection& section = node.Section(id);
        const Recti world = SectionRect(node, id);

        ScreenText out;
        out.pixelSize = camera.WorldLengthToScreen(section.fontSize);
        out.lineHeight = camera.WorldLengthToScreen(LineHeight(section.fontSize));
        out.readable = out.pixelSize >= kMinRenderPx;

        const std::vector<CharStyle> styles = RichText::Expand(static_cast<int>(section.text.size()), section.runs);
        const std::vector<Line> lines = WrapSection(section, TextAreaWidth(node.rect.width));
        int blockHeightWorld = 0;
        for (const Line& l : lines)
            blockHeightWorld += l.height;
        const HAlign hAlign = HAlignOf(node, id);
        const VAlign vAlign = VAlignOf(node, id);
        int yWorld = vAlign == VAlign::Top      ? world.y + kSectionPadding
                     : vAlign == VAlign::Bottom ? world.Bottom() - kSectionPadding - blockHeightWorld
                                                : world.y + (world.height - blockHeightWorld) / 2;
        const int centreXScreen = camera.WorldToScreen({ world.x + world.width / 2, 0 }).x;
        const int leftXScreen = camera.WorldToScreen({ world.x + kSectionPadding, 0 }).x;
        const int rightXScreen = camera.WorldToScreen({ world.Right() - kSectionPadding, 0 }).x;
        const int textLength = static_cast<int>(section.text.size());

        for (const Line& line : lines)
        {
            ScreenLine sl;
            sl.start = line.start;
            sl.end = line.end;
            sl.y = camera.WorldToScreen({ 0, yWorld }).y;
            sl.height = std::max(1, camera.WorldLengthToScreen(line.height));
            const int linePixel = camera.WorldLengthToScreen(line.maxSize);

            // Segments of equal style; screen widths measured with the on-screen font when readable (sharp).
            // Justify: every line but a paragraph's last (and single-word lines) spreads to both edges; the
            // segments are cut after each space so the extra room can go into the spaces.
            const bool paragraphEnd = line.end >= textLength || section.text[static_cast<size_t>(line.end)] == '\n';
            int spaces = 0;
            for (int k = line.start; k < line.end; ++k)
                spaces += section.text[static_cast<size_t>(k)] == ' ' ? 1 : 0;
            const bool justify = hAlign == HAlign::Justify && !paragraphEnd && spaces > 0;

            int x = 0;
            int i = line.start;
            while (i < line.end)
            {
                int j = i + 1;
                while (j < line.end && styles[static_cast<size_t>(j)] == styles[static_cast<size_t>(i)] &&
                       !(justify && section.text[static_cast<size_t>(j - 1)] == ' '))
                    ++j;
                const CharStyle& st = styles[static_cast<size_t>(i)];
                const int worldSize = SizeOf(section, st);
                const int pixel = camera.WorldLengthToScreen(worldSize);
                const std::string_view piece(section.text.data() + i, static_cast<size_t>(j - i));
                const int w = pixel >= kMinRenderPx
                                  ? FontCache::GetInstance().MeasureWidth(piece, pixel, st.Face(), section.fontFamily)
                                  : camera.WorldLengthToScreen(Measure(piece, worldSize, st.Face(), section.fontFamily));
                sl.segments.push_back({ i, j, x, sl.y + (linePixel - pixel) * kBaselinePercent / 100, pixel, w, st });
                x += w;
                i = j;
            }
            if (justify)
            {
                // Spread the extra room over the spaces: a segment ending in a space gets its share (its width
                // grows, so underlines stay continuous) and everything after it shifts right.
                const int extra = std::max(0, (rightXScreen - leftXScreen) - x);
                int seen = 0, shift = 0;
                for (ScreenSegment& seg : sl.segments)
                {
                    seg.x += shift;
                    if (section.text[static_cast<size_t>(seg.end - 1)] == ' ')
                    {
                        const int share = extra * (seen + 1) / spaces - extra * seen / spaces;
                        ++seen;
                        seg.width += share;
                        shift += share;
                    }
                }
                x += shift;
            }
            sl.width = x;
            switch (hAlign)
            {
            case HAlign::Left:
            case HAlign::Justify: sl.x = leftXScreen; break;
            case HAlign::Right: sl.x = rightXScreen - x; break;
            case HAlign::Centre: sl.x = centreXScreen - x / 2; break;
            }
            for (ScreenSegment& seg : sl.segments)
                seg.x += sl.x;
            out.lines.push_back(std::move(sl));
            yWorld += line.height;
        }
        return out;
    }

    int CaretX(const TextSection& section, const ScreenLine& line, int index)
    {
        for (const ScreenSegment& seg : line.segments)
            if (index >= seg.start && index < seg.end)
            {
                const std::string_view prefix(section.text.data() + seg.start, static_cast<size_t>(index - seg.start));
                return seg.x + (seg.pixelSize >= kMinRenderPx
                                    ? FontCache::GetInstance().MeasureWidth(prefix, seg.pixelSize, seg.style.Face(),
                                                                            section.fontFamily)
                                    : seg.width * (index - seg.start) / std::max(1, seg.end - seg.start));
            }
        return line.x + line.width; // end of the line
    }

    int HitTest(const Node& node, TextSectionId id, const CanvasCamera& camera, const Vec2i& p)
    {
        const TextSection& section = node.Section(id);
        const ScreenText placed = PlaceOnScreen(node, id, camera);
        if (placed.lines.empty())
            return 0;

        // Line under the point (clamped to first/last).
        size_t li = 0;
        while (li + 1 < placed.lines.size() && p.y >= placed.lines[li + 1].y)
            ++li;
        const ScreenLine& line = placed.lines[li];

        // Closest character boundary.
        int best = line.start;
        int bestDist = std::abs(p.x - line.x);
        for (int i = line.start + 1; i <= line.end; ++i)
        {
            const int x = CaretX(section, line, i);
            if (std::abs(p.x - x) < bestDist)
            {
                bestDist = std::abs(p.x - x);
                best = i;
            }
        }
        return best;
    }

    void DrawPlaced(const ScreenText& placed, const TextSection& section, Color defaultColour)
    {
        for (const ScreenLine& line : placed.lines)
        {
            // Underline: one height + thickness for the whole line, from its largest underlined character
            // (all pieces share the baseline), so mixed sizes give one straight line.
            int underPx = 0, baseline = 0;
            for (const ScreenSegment& seg : line.segments)
                if (seg.style.underline && seg.pixelSize > underPx)
                {
                    underPx = seg.pixelSize;
                    baseline = seg.y + seg.pixelSize * kBaselinePercent / 100;
                }
            const int underY = baseline + underPx * (kUnderlinePercent - kBaselinePercent) / 100;
            const int underThick = std::max(1, underPx / kDecorationDivisor);

            for (const ScreenSegment& seg : line.segments)
            {
                const Color colour = seg.style.colour ? *seg.style.colour : defaultColour;
                if (seg.pixelSize < kMinRenderPx) // too small to read: a thin grey line instead
                {
                    if (seg.width > 0)
                        DrawRectangle(seg.x, line.y + line.height / 2, seg.width, 1, ColourConstants::kTextPlaceholder);
                    continue;
                }
                const std::string_view piece(section.text.data() + seg.start, static_cast<size_t>(seg.end - seg.start));
                FontCache::GetInstance().DrawLine(piece, { seg.x, seg.y }, seg.pixelSize, colour, seg.style.Face(),
                                                  section.fontFamily);
                if (seg.style.underline)
                    DrawRectangle(seg.x, underY, seg.width, underThick, colour);
                if (seg.style.strike) // strike stays per piece: through the middle of its own letters
                    DrawRectangle(seg.x, seg.y + seg.pixelSize * kStrikePercent / 100, seg.width,
                                  std::max(1, seg.pixelSize / kDecorationDivisor), colour);
            }
        }
    }
}
