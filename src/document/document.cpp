#include "document/document.hpp"

#include "constants/file_constants.hpp"
#include "constants/text_constants.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <random>

using nlohmann::json;

Document::Document(std::string name, std::filesystem::path filePath)
    : m_name(std::move(name)), m_uid(GenerateUid()), m_filePath(std::move(filePath))
{
}

std::string Document::GenerateUid()
{
    // 64 random bits mixed with the clock, as 16 hex characters.
    static std::mt19937_64 rng(std::random_device{}() ^
                               static_cast<unsigned long long>(
                                   std::chrono::high_resolution_clock::now().time_since_epoch().count()));
    char buffer[17];
    std::snprintf(buffer, sizeof(buffer), "%016llx", static_cast<unsigned long long>(rng()));
    return buffer;
}

namespace
{
    const char* SideToString(Side side)
    {
        switch (side)
        {
        case Side::Top:    return "top";
        case Side::Right:  return "right";
        case Side::Bottom: return "bottom";
        case Side::Left:   return "left";
        }
        return "right";
    }

    Side SideFromString(const std::string& s)
    {
        if (s == "top") return Side::Top;
        if (s == "bottom") return Side::Bottom;
        if (s == "left") return Side::Left;
        return Side::Right;
    }

    const char* HeadToString(ArrowHead head)
    {
        switch (head)
        {
        case ArrowHead::None:   return "none";
        case ArrowHead::Arrow:  return "arrow";
        case ArrowHead::Circle: return "circle";
        }
        return "none";
    }

    ArrowHead HeadFromString(const std::string& s, ArrowHead fallback)
    {
        if (s == "none") return ArrowHead::None;
        if (s == "arrow") return ArrowHead::Arrow;
        if (s == "circle") return ArrowHead::Circle;
        return fallback;
    }

    json ColourToJson(const Color& c)
    {
        return json::array({ c.r, c.g, c.b, c.a });
    }

    std::optional<Color> ColourFromJson(const json& obj, const char* key)
    {
        const auto it = obj.find(key);
        if (it == obj.end() || !it->is_array() || it->size() != 4)
            return std::nullopt;
        for (const json& v : *it)
            if (!v.is_number_integer())
                return std::nullopt;
        auto ch = [&](size_t i) { return static_cast<unsigned char>(std::clamp((*it)[i].get<int>(), 0, 255)); };
        return Color{ ch(0), ch(1), ch(2), ch(3) };
    }

    // Alignment (11c-2): "align": left|centre|right|justify, "valign": top|middle|bottom (only when not default).
    const char* HAlignName(HAlign a)
    {
        switch (a)
        {
        case HAlign::Left: return "left";
        case HAlign::Right: return "right";
        case HAlign::Justify: return "justify";
        case HAlign::Centre: break;
        }
        return "centre";
    }

    const char* VAlignName(VAlign a)
    {
        return a == VAlign::Top ? "top" : a == VAlign::Bottom ? "bottom" : "middle";
    }

    std::optional<HAlign> HAlignFromJson(const json& obj)
    {
        const std::string v = obj.value("align", std::string{});
        if (v == "left") return HAlign::Left;
        if (v == "centre" || v == "center") return HAlign::Centre;
        if (v == "right") return HAlign::Right;
        if (v == "justify") return HAlign::Justify;
        return std::nullopt;
    }

    std::optional<VAlign> VAlignFromJson(const json& obj)
    {
        const std::string v = obj.value("valign", std::string{});
        if (v == "top") return VAlign::Top;
        if (v == "middle") return VAlign::Middle;
        if (v == "bottom") return VAlign::Bottom;
        return std::nullopt;
    }

    // Rich text runs (11c-1): [{from, to, bold?, italic?, underline?, strike?, color?, size?}], only set fields.
    json RunsToJson(const std::vector<StyleRun>& runs)
    {
        json out = json::array();
        for (const StyleRun& r : runs)
        {
            json j = { { "from", r.start }, { "to", r.end } };
            if (r.style.bold) j["bold"] = true;
            if (r.style.italic) j["italic"] = true;
            if (r.style.underline) j["underline"] = true;
            if (r.style.strike) j["strike"] = true;
            if (r.style.colour) j["color"] = ColourToJson(*r.style.colour);
            if (r.style.size) j["size"] = *r.style.size;
            out.push_back(std::move(j));
        }
        return out;
    }

    std::vector<StyleRun> RunsFromJson(const json& obj, int textLength)
    {
        std::vector<StyleRun> runs;
        const auto it = obj.find("runs");
        if (it == obj.end() || !it->is_array())
            return runs;
        std::vector<CharStyle> styles(static_cast<size_t>(textLength));
        for (const json& j : *it)
        {
            if (!j.is_object())
                continue;
            CharStyle st;
            st.bold = j.value("bold", false);
            st.italic = j.value("italic", false);
            st.underline = j.value("underline", false);
            st.strike = j.value("strike", false);
            st.colour = ColourFromJson(j, "color");
            if (const auto sz = j.find("size"); sz != j.end() && sz->is_number_integer())
                st.size = std::max(TextConstants::kMinFontSize, sz->get<int>());
            const int from = std::clamp(j.value("from", 0), 0, textLength);
            const int to = std::clamp(j.value("to", 0), from, textLength);
            for (int i = from; i < to; ++i)
                styles[static_cast<size_t>(i)] = st;
        }
        return RichText::Compress(styles); // repairs overlaps / out-of-range runs from hand-edited files
    }

    json EndToJson(const ConnectorEnd& e)
    {
        if (e.Attached())
            return { { "node", e.nodeId }, { "side", SideToString(e.side) }, { "pos", e.permille } };
        if (e.arm) // free end moving with the other end: offset from it
            return { { "dx", e.point.x }, { "dy", e.point.y } };
        return { { "x", e.point.x }, { "y", e.point.y } };
    }

    ConnectorEnd EndFromJson(const json& j)
    {
        ConnectorEnd e;
        if (!j.is_object())
            return e;
        e.nodeId = j.value("node", 0);
        e.side = SideFromString(j.value("side", std::string("right")));
        e.permille = std::clamp(j.value("pos", 500), 0, 1000);
        e.arm = j.contains("dx");
        e.point = e.arm ? Vec2i{ j.value("dx", 0), j.value("dy", 0) } : Vec2i{ j.value("x", 0), j.value("y", 0) };
        return e;
    }

    const char* ShapeToString(ObjectKind shape)
    {
        switch (shape)
        {
        case ObjectKind::Node:     return "node";
        case ObjectKind::Junction: return "junction";
        case ObjectKind::Text:     return "text";
        case ObjectKind::Note:     return "note";
        case ObjectKind::Question: return "question";
        case ObjectKind::Group:    return "group";
        }
        return "node";
    }

    ObjectKind ShapeFromString(const std::string& s)
    {
        if (s == "junction" || s == "circle") // "circle" = older saves
            return ObjectKind::Junction;
        if (s == "text")
            return ObjectKind::Text;
        if (s == "note")
            return ObjectKind::Note;
        if (s == "question")
            return ObjectKind::Question;
        if (s == "group")
            return ObjectKind::Group;
        return ObjectKind::Node; // "node"; "rect" = older saves
    }
}

std::string Document::ReadUid(const std::filesystem::path& filePath)
{
    std::ifstream file(filePath);
    if (!file)
        return {};
    const json root = json::parse(file, nullptr, false);
    if (root.is_discarded() || !root.is_object())
        return {};
    return root.value("uid", std::string{});
}

bool Document::AssignNewUid(const std::filesystem::path& filePath)
{
    json root;
    {
        std::ifstream in(filePath);
        if (!in)
            return false;
        root = json::parse(in, nullptr, false);
    }
    if (root.is_discarded() || !root.is_object())
        return false;

    root["uid"] = GenerateUid();
    std::ofstream out(filePath, std::ios::trunc);
    if (out)
        out << root.dump(FileConstants::kJsonIndent) << '\n';
    return out.good();
}

bool Document::Load(std::string& error)
{
    std::ifstream file(m_filePath);
    if (!file)
    {
        error = "Cannot open chart file: " + m_filePath.filename().string();
        return false;
    }

    const json root = json::parse(file, nullptr, /*allow_exceptions*/ false);
    file.close();
    if (root.is_discarded() || !root.is_object())
    {
        error = "Chart file is not valid JSON: " + m_filePath.filename().string();
        return false;
    }

    // formatVersion is read for future upgrades; version 1 is the only format so far.
    const json camera = root.value("camera", json::object());
    m_camera.SetState({ camera.value("x", 0), camera.value("y", 0) }, camera.value("zoom", 100));

    m_nodes.clear();
    int maxId = 0;
    if (const auto it = root.find("objects"); it != root.end() && it->is_array())
    {
        m_connectors.clear();
        for (const json& obj : *it)
        {
            if (obj.is_object() && obj.value("type", std::string{}) == "connector")
            {
                Connector c;
                c.id = obj.value("id", 0);
                c.start = EndFromJson(obj.value("start", json::object()));
                c.end = EndFromJson(obj.value("end", json::object()));
                c.startHead = HeadFromString(obj.value("startHead", std::string{}), ArrowHead::Circle);
                c.endHead = HeadFromString(obj.value("endHead", std::string{}), ArrowHead::Arrow);
                c.thickness = std::max(0, obj.value("thickness", 0));
                c.above = obj.value("above", 0);
                if (const auto col = obj.find("color"); col != obj.end() && col->is_array() && col->size() == 4)
                    c.colour = { static_cast<unsigned char>((*col)[0].get<int>()), static_cast<unsigned char>((*col)[1].get<int>()),
                                 static_cast<unsigned char>((*col)[2].get<int>()), static_cast<unsigned char>((*col)[3].get<int>()) };
                if (const auto path = obj.find("path"); path != obj.end() && path->is_array())
                    for (const json& p : *path)
                        if (p.is_array() && p.size() == 2 && p[0].is_number_integer() && p[1].is_number_integer())
                            c.manualPath.push_back({ p[0].get<int>(), p[1].get<int>() });
                if (const auto labels = obj.find("labels"); labels != obj.end() && labels->is_array())
                    for (const json& l : *labels)
                    {
                        if (!l.is_object())
                            continue;
                        ConnectorLabel label;
                        label.text = l.value("text", std::string{});
                        label.fontSize = std::max(TextConstants::kMinFontSize,
                                                  l.value("size", TextConstants::kDefaultFontSize));
                        label.permille = std::clamp(l.value("pos", 500), 0, 1000);
                        label.textColour = ColourFromJson(l, "color");
                        label.runs = RunsFromJson(l, static_cast<int>(label.text.size()));
                        label.hAlign = HAlignFromJson(l);
                        if (label.hAlign == HAlign::Centre)
                            label.hAlign.reset(); // the default
                        label.fontFamily = l.value("font", std::string{});
                        c.labels.push_back(label);
                    }
                maxId = std::max(maxId, c.id);
                m_connectors.push_back(c);
                continue;
            }
            if (!obj.is_object() || obj.value("type", std::string{}) != "node")
                continue; // unknown object types are skipped (future types)
            Node node;
            node.id = obj.value("id", 0);
            node.shape = ShapeFromString(obj.value("shape", std::string("node")));
            node.rect = { obj.value("x", 0), obj.value("y", 0), obj.value("w", 0), obj.value("h", 0) };
            node.locked = obj.value("locked", false);
            node.parent = obj.value("parent", 0);
            auto readSection = [&](const char* key, TextSection& section) {
                const json s = obj.value(key, json::object());
                section.text = s.value("text", std::string{});
                section.fontSize = std::max(TextConstants::kMinFontSize, s.value("size", TextConstants::kDefaultFontSize));
                section.runs = RunsFromJson(s, static_cast<int>(section.text.size()));
                section.hAlign = HAlignFromJson(s);
                section.vAlign = VAlignFromJson(s);
                section.fontFamily = s.value("font", std::string{});
            };
            readSection("title", node.title);
            readSection("body", node.body);
            node.titleHeight = obj.value("titleHeight", TextConstants::kDefaultTitleHeight);
            if (const auto st = obj.find("style"); st != obj.end() && st->is_object())
            {
                node.style.fill = ColourFromJson(*st, "fill");
                node.style.outline = ColourFromJson(*st, "outline");
                node.style.text = ColourFromJson(*st, "text");
                node.style.header = ColourFromJson(*st, "header");
                if (const auto w = st->find("outlineWidth"); w != st->end() && w->is_number_integer())
                    node.style.outlineWidth = std::max(1, w->get<int>());
                if (const auto w = st->find("separatorWidth"); w != st->end() && w->is_number_integer())
                    node.style.separatorWidth = std::max(1, w->get<int>());
            }
            if (node.shape == ObjectKind::Question)
            {
                node.yesConnector = std::max(0, obj.value("yes", 0));
                node.noConnector = std::max(0, obj.value("no", 0));
            }
            if (!IsGroup(node.shape) && !node.title.text.empty())
            {
                // Older charts: nodes had titles. Keep the text: title on top of the body.
                node.body.text = node.title.text + (node.body.text.empty() ? "" : "\n" + node.body.text);
                node.title.text.clear();
            }
            if (node.id <= 0 || FindNodeIndex(node.id) >= 0)
                node.id = 0; // fixed below
            maxId = std::max(maxId, node.id);
            m_nodes.push_back(node);
        }
    }
    m_nextId = std::max(root.value("nextId", 1), maxId + 1);
    for (Node& node : m_nodes) // repair missing/duplicate ids (e.g. hand-edited files)
        if (node.id == 0)
            node.id = m_nextId++;
    for (Connector& c : m_connectors)
    {
        if (c.id <= 0 || FindNodeIndex(c.id) >= 0)
            c.id = m_nextId++;
        // Ends attached to objects that don't exist become free.
        for (ConnectorEnd* e : { &c.start, &c.end })
            if (e->Attached() && FindNodeIndex(e->nodeId) < 0)
                e->nodeId = 0;
    }

    // Repair parents (hand-edited files): parent must exist, be a group, and not create a loop.
    for (Node& node : m_nodes)
    {
        const Node* p = FindNode(node.parent);
        if (!p || !IsGroup(p->shape) || p->id == node.id)
        {
            node.parent = 0;
            continue;
        }
        int steps = 0;
        for (const Node* a = p; a && steps <= static_cast<int>(m_nodes.size()); a = FindNode(a->parent), ++steps)
            if (a->id == node.id)
            {
                node.parent = 0; // loop
                break;
            }
    }

    m_uid = root.value("uid", std::string{});
    if (m_uid.empty())
    {
        m_uid = GenerateUid();
        Save();
    }
    m_selection.clear();
    return true;
}

bool Document::Save()
{
    json objects = json::array();
    for (const Node& node : m_nodes)
    {
        objects.push_back({
            { "type", "node" },
            { "id", node.id },
            { "shape", ShapeToString(node.shape) },
            { "x", node.rect.x },
            { "y", node.rect.y },
            { "w", node.rect.width },
            { "h", node.rect.height },
            { "locked", node.locked },
            { "parent", node.parent },
            { "titleHeight", node.titleHeight },
            { "title", { { "text", node.title.text }, { "size", node.title.fontSize } } },
            { "body", { { "text", node.body.text }, { "size", node.body.fontSize } } },
        });
        for (const auto& [key, section] : { std::pair<const char*, const TextSection*>{ "title", &node.title },
                                            std::pair<const char*, const TextSection*>{ "body", &node.body } })
        {
            if (!section->runs.empty())
                objects.back()[key]["runs"] = RunsToJson(section->runs);
            if (section->hAlign)
                objects.back()[key]["align"] = HAlignName(*section->hAlign);
            if (section->vAlign)
                objects.back()[key]["valign"] = VAlignName(*section->vAlign);
            if (!section->fontFamily.empty())
                objects.back()[key]["font"] = section->fontFamily;
        }
        if (!node.style.Empty()) // only what the user changed
        {
            json style = json::object();
            if (node.style.fill) style["fill"] = ColourToJson(*node.style.fill);
            if (node.style.outline) style["outline"] = ColourToJson(*node.style.outline);
            if (node.style.text) style["text"] = ColourToJson(*node.style.text);
            if (node.style.header) style["header"] = ColourToJson(*node.style.header);
            if (node.style.outlineWidth) style["outlineWidth"] = *node.style.outlineWidth;
            if (node.style.separatorWidth) style["separatorWidth"] = *node.style.separatorWidth;
            objects.back()["style"] = std::move(style);
        }
        if (node.shape == ObjectKind::Question) // YES / NO slots (connector ids)
        {
            objects.back()["yes"] = node.yesConnector;
            objects.back()["no"] = node.noConnector;
        }
    }

    for (const Connector& c : m_connectors)
    {
        objects.push_back({
            { "type", "connector" },
            { "id", c.id },
            { "start", EndToJson(c.start) },
            { "end", EndToJson(c.end) },
            { "startHead", HeadToString(c.startHead) },
            { "endHead", HeadToString(c.endHead) },
            { "thickness", c.thickness },
            { "color", { c.colour.r, c.colour.g, c.colour.b, c.colour.a } },
        });
        if (c.above != 0)
            objects.back()["above"] = c.above;
        if (!c.manualPath.empty()) // hand-edited path (segment movers)
        {
            json path = json::array();
            for (const Vec2i& p : c.manualPath)
                path.push_back({ p.x, p.y });
            objects.back()["path"] = std::move(path);
        }
        if (!c.labels.empty())
        {
            json labels = json::array();
            for (const ConnectorLabel& l : c.labels)
            {
                labels.push_back({ { "text", l.text }, { "size", l.fontSize }, { "pos", l.permille } });
                if (l.textColour)
                    labels.back()["color"] = ColourToJson(*l.textColour);
                if (!l.runs.empty())
                    labels.back()["runs"] = RunsToJson(l.runs);
                if (l.hAlign)
                    labels.back()["align"] = HAlignName(*l.hAlign);
                if (!l.fontFamily.empty())
                    labels.back()["font"] = l.fontFamily;
            }
            objects.back()["labels"] = std::move(labels);
        }
    }

    json root;
    root["formatVersion"] = FileConstants::kFormatVersion;
    root["uid"] = m_uid;
    root["name"] = m_name;
    root["camera"] = {
        { "x", m_camera.Target().x },
        { "y", m_camera.Target().y },
        { "zoom", m_camera.ZoomPercent() },
    };
    root["nextId"] = m_nextId;
    root["objects"] = std::move(objects);

    std::ofstream file(m_filePath, std::ios::trunc);
    if (file)
        file << root.dump(FileConstants::kJsonIndent) << '\n';

    m_lastSaveFailed = !file.good();
    return !m_lastSaveFailed;
}

// --- Nodes ---

int Document::FindNodeIndex(int id) const
{
    for (size_t i = 0; i < m_nodes.size(); ++i)
        if (m_nodes[i].id == id)
            return static_cast<int>(i);
    return -1;
}

Node* Document::FindNode(int id)
{
    const int index = FindNodeIndex(id);
    return index >= 0 ? &m_nodes[static_cast<size_t>(index)] : nullptr;
}

const Node* Document::FindNode(int id) const
{
    const int index = FindNodeIndex(id);
    return index >= 0 ? &m_nodes[static_cast<size_t>(index)] : nullptr;
}

void Document::InsertNode(int index, const Node& node)
{
    index = std::clamp(index, 0, static_cast<int>(m_nodes.size()));
    m_nodes.insert(m_nodes.begin() + index, node);
    m_nextId = std::max(m_nextId, node.id + 1);
}

std::optional<Node> Document::RemoveNode(int id)
{
    const int index = FindNodeIndex(id);
    if (index < 0)
        return std::nullopt;
    Node node = m_nodes[static_cast<size_t>(index)];
    m_nodes.erase(m_nodes.begin() + index);
    Deselect(id);
    return node;
}

bool Document::SetNodeRect(int id, const Recti& rect)
{
    Node* node = FindNode(id);
    if (!node)
        return false;
    node->rect = rect;
    return true;
}

bool Document::ReplaceNode(const Node& node)
{
    Node* existing = FindNode(node.id);
    if (!existing)
        return false;
    *existing = node;
    return true;
}

bool Document::SetNodeLocked(int id, bool locked)
{
    Node* node = FindNode(id);
    if (!node)
        return false;
    node->locked = locked;
    return true;
}

// --- Selection ---

bool Document::IsSelected(int id) const
{
    return std::find(m_selection.begin(), m_selection.end(), id) != m_selection.end();
}

void Document::Select(int id)
{
    if (!IsSelected(id) && FindNodeIndex(id) >= 0)
        m_selection.push_back(id);
}

void Document::Deselect(int id)
{
    m_selection.erase(std::remove(m_selection.begin(), m_selection.end(), id), m_selection.end());
}

void Document::SetSelection(std::vector<int> ids)
{
    m_selection.clear();
    m_connectorSelection.clear();
    for (int id : ids)
        Select(id);
}

void Document::PruneSelection()
{
    m_selection.erase(std::remove_if(m_selection.begin(), m_selection.end(),
                                     [&](int id) { return FindNodeIndex(id) < 0; }),
                      m_selection.end());
    m_connectorSelection.erase(std::remove_if(m_connectorSelection.begin(), m_connectorSelection.end(),
                                              [&](int id) { return FindConnector(id) == nullptr; }),
                               m_connectorSelection.end());
}

// --- Connectors ---

const Connector* Document::FindConnector(int id) const
{
    for (const Connector& c : m_connectors)
        if (c.id == id)
            return &c;
    return nullptr;
}

void Document::AddConnector(const Connector& c)
{
    m_connectors.push_back(c);
    m_nextId = std::max(m_nextId, c.id + 1);
}

bool Document::ReplaceConnector(const Connector& c)
{
    for (Connector& existing : m_connectors)
        if (existing.id == c.id)
        {
            existing = c;
            return true;
        }
    return false;
}

bool Document::RemoveConnector(int id)
{
    const auto it = std::find_if(m_connectors.begin(), m_connectors.end(), [&](const Connector& c) { return c.id == id; });
    if (it == m_connectors.end())
        return false;
    m_connectors.erase(it);
    DeselectConnector(id);
    return true;
}

void Document::Restore(const ChartObjects& objects)
{
    m_nodes = objects.nodes;
    m_connectors = objects.connectors;
    for (const Node& n : m_nodes)
        m_nextId = std::max(m_nextId, n.id + 1);
    for (const Connector& c : m_connectors)
        m_nextId = std::max(m_nextId, c.id + 1);
    PruneSelection();
}

bool Document::IsConnectorSelected(int id) const
{
    return std::find(m_connectorSelection.begin(), m_connectorSelection.end(), id) != m_connectorSelection.end();
}

void Document::SelectConnector(int id)
{
    if (!IsConnectorSelected(id) && FindConnector(id))
        m_connectorSelection.push_back(id);
}

void Document::DeselectConnector(int id)
{
    m_connectorSelection.erase(std::remove(m_connectorSelection.begin(), m_connectorSelection.end(), id),
                               m_connectorSelection.end());
}

void Document::SetConnectorSelection(std::vector<int> ids)
{
    m_connectorSelection.clear();
    for (int id : ids)
        SelectConnector(id);
}
