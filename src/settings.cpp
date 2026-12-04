#include "settings.hpp"
#include "platform/app_paths.hpp"

#include "constants/canvas_constants.hpp"
#include "constants/colour_constants.hpp"
#include "constants/connector_constants.hpp"
#include "constants/file_constants.hpp"
#include "constants/node_constants.hpp"
#include "constants/text_constants.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace
{
    bool Same(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

    json ColourToJson(Color c) { return json::array({ c.r, c.g, c.b, c.a }); }

    Color ColourFromJson(const json& j, Color fallback)
    {
        if (!j.is_array() || j.size() != 4)
            return fallback;
        for (const json& v : j)
            if (!v.is_number_integer())
                return fallback;
        const auto ch = [&](size_t i) { return static_cast<unsigned char>(std::clamp(j[i].get<int>(), 0, 255)); };
        return { ch(0), ch(1), ch(2), ch(3) };
    }

    int IntIn(const json& obj, const char* key, int fallback, int lo, int hi)
    {
        const auto it = obj.find(key);
        if (it == obj.end() || !it->is_number_integer())
            return fallback;
        return std::clamp(it->get<int>(), lo, hi);
    }

    bool BoolIn(const json& obj, const char* key, bool fallback)
    {
        const auto it = obj.find(key);
        return it != obj.end() && it->is_boolean() ? it->get<bool>() : fallback;
    }

    // Writes `json` atomically enough for settings: a temp file, then a rename.
    bool WriteJson(const fs::path& file, const json& j)
    {
        std::error_code ec;
        fs::create_directories(file.parent_path(), ec);
        const fs::path tmp = file.string() + ".tmp";
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            if (!out)
                return false;
            out << j.dump(FileConstants::kJsonIndent);
            if (!out)
                return false;
        }
        fs::rename(tmp, file, ec);
        if (ec)
        {
            fs::remove(tmp, ec);
            return false;
        }
        return true;
    }

    json ReadJson(const fs::path& file)
    {
        std::ifstream in(file, std::ios::binary);
        if (!in)
            return json::object();
        json j = json::parse(in, nullptr, false);
        return j.is_object() ? j : json::object();
    }
}

ProjectSettings ProjectSettings::Defaults()
{
    using namespace NodeConstants;
    ProjectSettings s;
    s.gridSize = CanvasConstants::kGridCellSize;
    s.snap = CanvasConstants::kSnapEnabledByDefault;
    s.groupGrid = true;
    s.nodeWidth = kDefaultWidth;
    s.nodeHeight = kDefaultHeight;
    s.roundSize = kDefaultRoundSize;
    s.noteWidth = kDefaultNoteWidth;
    s.noteHeight = kDefaultNoteHeight;
    s.groupWidth = kDefaultGroupWidth;
    s.groupHeight = kDefaultGroupHeight;
    s.nodeFill = ColourConstants::kNodeFill;
    s.nodeOutline = ColourConstants::kNodeOutline;
    s.outlineWidth = kOutlineWidth;
    s.font = "";
    s.textSize = TextConstants::kDefaultFontSize;
    s.textColour = ColourConstants::kNodeText;
    s.lineColour = ColourConstants::kConnectorDefault;
    s.lineThickness = ConnectorConstants::kDefaultThickness;
    s.labelSize = ConnectorConstants::kLabelFontSize;
    s.stubCells = ConnectorConstants::kRouteStubCells;
    return s;
}

bool ProjectSettings::operator==(const ProjectSettings& o) const
{
    return gridSize == o.gridSize && snap == o.snap && groupGrid == o.groupGrid && nodeWidth == o.nodeWidth &&
           nodeHeight == o.nodeHeight && roundSize == o.roundSize && noteWidth == o.noteWidth &&
           noteHeight == o.noteHeight && groupWidth == o.groupWidth && groupHeight == o.groupHeight &&
           Same(nodeFill, o.nodeFill) && Same(nodeOutline, o.nodeOutline) && outlineWidth == o.outlineWidth &&
           font == o.font && textSize == o.textSize && Same(textColour, o.textColour) &&
           Same(lineColour, o.lineColour) && lineThickness == o.lineThickness && labelSize == o.labelSize &&
           stubCells == o.stubCells;
}

namespace Settings
{
    ProjectSettings FromJson(const json& j); // project settings <-> JSON (only what differs from the defaults)
    json ToJson(const ProjectSettings& s);

    ProjectSettings& Current()
    {
        static ProjectSettings current = ProjectSettings::Defaults();
        return current;
    }

    AppSettings& App()
    {
        static AppSettings app;
        return app;
    }

    fs::path ProjectFile(const fs::path& projectFolder)
    {
        return projectFolder / FileConstants::kProjectSettingsFileName;
    }

    ProjectSettings LoadProject(const fs::path& projectFolder) { return FromJson(ReadJson(ProjectFile(projectFolder))); }

    ProjectSettings FromJson(const json& j)
    {
        const ProjectSettings d = ProjectSettings::Defaults();
        ProjectSettings s = d;
        const json canvas = j.value("canvas", json::object());
        s.gridSize = IntIn(canvas, "gridSize", d.gridSize, 4, 200);
        s.snap = BoolIn(canvas, "snap", d.snap);
        s.groupGrid = BoolIn(canvas, "groupGrid", d.groupGrid);
        const json obj = j.value("objects", json::object());
        s.nodeWidth = IntIn(obj, "nodeWidth", d.nodeWidth, NodeConstants::kMinWidth, 4000);
        s.nodeHeight = IntIn(obj, "nodeHeight", d.nodeHeight, NodeConstants::kMinHeight, 4000);
        s.roundSize = IntIn(obj, "roundSize", d.roundSize, NodeConstants::kMinRoundSize, 4000);
        s.noteWidth = IntIn(obj, "noteWidth", d.noteWidth, NodeConstants::kMinWidth, 4000);
        s.noteHeight = IntIn(obj, "noteHeight", d.noteHeight, NodeConstants::kMinHeight, 4000);
        s.groupWidth = IntIn(obj, "groupWidth", d.groupWidth, NodeConstants::kMinGroupWidth, 8000);
        s.groupHeight = IntIn(obj, "groupHeight", d.groupHeight, NodeConstants::kMinGroupHeight, 8000);
        s.nodeFill = ColourFromJson(obj.value("fill", json()), d.nodeFill);
        s.nodeOutline = ColourFromJson(obj.value("outline", json()), d.nodeOutline);
        s.outlineWidth = IntIn(obj, "outlineWidth", d.outlineWidth, 1, 20);
        const json text = j.value("text", json::object());
        s.font = text.value("font", d.font);
        s.textSize = IntIn(text, "size", d.textSize, TextConstants::kMinFontSize, 400);
        s.textColour = ColourFromJson(text.value("color", json()), d.textColour);
        const json conn = j.value("connectors", json::object());
        s.lineColour = ColourFromJson(conn.value("color", json()), d.lineColour);
        s.lineThickness = IntIn(conn, "thickness", d.lineThickness, 1, 20);
        s.labelSize = IntIn(conn, "labelSize", d.labelSize, TextConstants::kMinFontSize, 400);
        s.stubCells = IntIn(conn, "stubCells", d.stubCells, 1, 20);
        return s;
    }

    bool SaveProject(const fs::path& projectFolder, const ProjectSettings& s)
    {
        std::error_code ec;
        if (!fs::is_directory(projectFolder, ec))
            return false; // never brings a deleted project folder back half-empty
        return WriteJson(ProjectFile(projectFolder), ToJson(s));
    }

    json ToJson(const ProjectSettings& s)
    {
        // Only what differs from the defaults (the defaults can change in code later).
        const ProjectSettings d = ProjectSettings::Defaults();
        json canvas = json::object(), obj = json::object(), text = json::object(), conn = json::object();
        if (s.gridSize != d.gridSize) canvas["gridSize"] = s.gridSize;
        if (s.snap != d.snap) canvas["snap"] = s.snap;
        if (s.groupGrid != d.groupGrid) canvas["groupGrid"] = s.groupGrid;
        if (s.nodeWidth != d.nodeWidth) obj["nodeWidth"] = s.nodeWidth;
        if (s.nodeHeight != d.nodeHeight) obj["nodeHeight"] = s.nodeHeight;
        if (s.roundSize != d.roundSize) obj["roundSize"] = s.roundSize;
        if (s.noteWidth != d.noteWidth) obj["noteWidth"] = s.noteWidth;
        if (s.noteHeight != d.noteHeight) obj["noteHeight"] = s.noteHeight;
        if (s.groupWidth != d.groupWidth) obj["groupWidth"] = s.groupWidth;
        if (s.groupHeight != d.groupHeight) obj["groupHeight"] = s.groupHeight;
        if (!Same(s.nodeFill, d.nodeFill)) obj["fill"] = ColourToJson(s.nodeFill);
        if (!Same(s.nodeOutline, d.nodeOutline)) obj["outline"] = ColourToJson(s.nodeOutline);
        if (s.outlineWidth != d.outlineWidth) obj["outlineWidth"] = s.outlineWidth;
        if (s.font != d.font) text["font"] = s.font;
        if (s.textSize != d.textSize) text["size"] = s.textSize;
        if (!Same(s.textColour, d.textColour)) text["color"] = ColourToJson(s.textColour);
        if (!Same(s.lineColour, d.lineColour)) conn["color"] = ColourToJson(s.lineColour);
        if (s.lineThickness != d.lineThickness) conn["thickness"] = s.lineThickness;
        if (s.labelSize != d.labelSize) conn["labelSize"] = s.labelSize;
        if (s.stubCells != d.stubCells) conn["stubCells"] = s.stubCells;
        json j = { { "formatVersion", FileConstants::kFormatVersion } };
        if (!canvas.empty()) j["canvas"] = canvas;
        if (!obj.empty()) j["objects"] = obj;
        if (!text.empty()) j["text"] = text;
        if (!conn.empty()) j["connectors"] = conn;
        return j;
    }

    void LoadApp()
    {
        const json j = ReadJson(AppPaths::SettingsFile());
        AppSettings& a = App();
        a = AppSettings{};
        if (const auto w = j.find("window"); w != j.end() && w->is_object())
        {
            a.hasWindow = w->contains("w") && w->contains("h");
            a.windowX = IntIn(*w, "x", 0, -10000, 10000);
            a.windowY = IntIn(*w, "y", 0, -10000, 10000);
            a.windowW = IntIn(*w, "w", 0, 0, 20000);
            a.windowH = IntIn(*w, "h", 0, 0, 20000);
            a.maximized = BoolIn(*w, "maximized", true);
        }
        const json tree = j.value("chartTree", json::object());
        a.treeOpen = BoolIn(tree, "open", true);
        a.treeWidth = IntIn(tree, "width", 0, 0, 20000);
        if (const auto r = j.find("recentColours"); r != j.end() && r->is_array())
            for (const json& c : *r)
                a.recentColours.push_back(ColourFromJson(c, Color{ 0, 0, 0, 255 }));
        a.lastProject = j.value("lastProject", std::string{});
        if (const auto pl = j.find("projects"); pl != j.end() && pl->is_array())
        {
            a.hasProjectList = true;
            for (const json& v : *pl)
                if (v.is_string() && !v.get<std::string>().empty())
                    a.projects.push_back(v.get<std::string>());
        }
        a.defaultProjectLocation = j.value("defaultProjectLocation", std::string{});
        if (const auto pf = j.find("projectsFolder"); !a.hasProjectList && pf != j.end() && pf->is_object())
        {   // the old single projects folder (2026-12-02..03): only for the first start of the list model
            if (const std::string current = pf->value("current", std::string{}); !current.empty())
                a.legacyProjectFolders.push_back(current);
            if (const auto r = pf->find("recent"); r != pf->end() && r->is_array())
                for (const json& v : *r)
                    if (v.is_string() && !v.get<std::string>().empty())
                        a.legacyProjectFolders.push_back(v.get<std::string>());
        }
        a.openLastProject = j.value("openLastProject", false);
        if (const auto nd = j.find("newProjectDefaults"); nd != j.end() && nd->is_object())
        {
            a.hasMyDefaults = true;
            a.myDefaults = FromJson(*nd);
        }
        if (const auto sw = j.find("settingsWindow"); sw != j.end() && sw->is_object())
        {
            a.hasSettingsPos = true;
            a.settingsX = IntIn(*sw, "x", 0, -10000, 10000);
            a.settingsY = IntIn(*sw, "y", 0, -10000, 10000);
        }
    }

    bool SaveApp()
    {
        const AppSettings& a = App();
        json recent = json::array();
        for (Color c : a.recentColours)
            recent.push_back(ColourToJson(c));
        json j = {
            { "formatVersion", FileConstants::kFormatVersion },
            { "chartTree", { { "open", a.treeOpen }, { "width", a.treeWidth } } },
            { "recentColours", recent },
            { "lastProject", a.lastProject },
            { "openLastProject", a.openLastProject },
        };
        if (a.hasMyDefaults)
            j["newProjectDefaults"] = ToJson(a.myDefaults);
        if (a.hasProjectList)
            j["projects"] = a.projects;
        if (!a.defaultProjectLocation.empty())
            j["defaultProjectLocation"] = a.defaultProjectLocation;
        if (a.hasSettingsPos)
            j["settingsWindow"] = { { "x", a.settingsX }, { "y", a.settingsY } };
        if (a.hasWindow)
            j["window"] = { { "x", a.windowX }, { "y", a.windowY }, { "w", a.windowW }, { "h", a.windowH },
                            { "maximized", a.maximized } };
        return WriteJson(AppPaths::SettingsFile(), j);
    }
}
