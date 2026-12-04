#include "canvas/style.hpp"

#include "constants/colour_constants.hpp"
#include "constants/node_constants.hpp"

#include <algorithm>

namespace Style
{
    bool HasShape(const Node& node)
    {
        return node.shape != ObjectKind::Text;
    }

    Color Fill(const Node& node)
    {
        if (node.style.fill)
            return *node.style.fill;
        if (IsGroup(node.shape))
            return ColourConstants::kGroupFill;
        if (node.shape == ObjectKind::Note)
            return ColourConstants::kNoteFill;
        return ColourConstants::kNodeFill;
    }

    Color Outline(const Node& node)
    {
        if (node.style.outline)
            return *node.style.outline;
        if (IsGroup(node.shape))
            return ColourConstants::kGroupOutline;
        if (node.shape == ObjectKind::Note)
            return ColourConstants::kNoteOutline;
        return ColourConstants::kNodeOutline;
    }

    Color Text(const Node& node)
    {
        return node.style.text ? *node.style.text : ColourConstants::kNodeText;
    }

    Color Header(const Node& node)
    {
        if (node.style.header)
            return *node.style.header;
        if (!node.style.fill)
            return ColourConstants::kGroupTitleFill; // default look
        return Shade(*node.style.fill, ColourConstants::kHeaderShadePercent);
    }

    int OutlineWidth(const Node& node)
    {
        if (node.style.outlineWidth)
            return *node.style.outlineWidth;
        return IsGroup(node.shape) ? NodeConstants::kGroupOutlineWidth : NodeConstants::kOutlineWidth;
    }

    int SeparatorWidth(const Node& node)
    {
        return node.style.separatorWidth ? *node.style.separatorWidth : NodeConstants::kGroupSeparatorWidth;
    }

    Color LabelText(const ConnectorLabel& label)
    {
        return label.textColour ? *label.textColour : ColourConstants::kNodeText;
    }

    Color Shade(Color c, int percent)
    {
        const auto ch = [&](unsigned char v) { return static_cast<unsigned char>(std::clamp(v * percent / 100, 0, 255)); };
        return { ch(c.r), ch(c.g), ch(c.b), c.a };
    }

    bool Same(Color a, Color b)
    {
        return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
    }
}
