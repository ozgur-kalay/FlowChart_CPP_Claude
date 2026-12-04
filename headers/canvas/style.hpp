#pragma once

#include "document/connector.hpp"
#include "document/node.hpp"

#include <raylib.h>

// Effective style of objects (11b): the stored override, else the default from the constants.
namespace Style
{
    Color Fill(const Node& node);
    Color Outline(const Node& node);
    Color Text(const Node& node);
    Color Header(const Node& node);    // groups: custom header, else follows the body
    int   OutlineWidth(const Node& node);
    int   SeparatorWidth(const Node& node); // groups: header/body line
    Color LabelText(const ConnectorLabel& label);

    // Can this object have a fill / outline? (Text objects have neither.)
    bool HasShape(const Node& node);

    Color Shade(Color c, int percent); // darker (percent < 100), alpha kept
    bool  Same(Color a, Color b);
}
