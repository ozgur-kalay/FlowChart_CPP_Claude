#include "settings_window.hpp"
#include "platform/app_paths.hpp"

#include "constants/colour_constants.hpp"
#include "constants/file_constants.hpp"
#include "document/project_list.hpp"
#include "constants/style_constants.hpp"
#include "constants/text_constants.hpp"
#include "constants/ui_constants.hpp"
#include "document/name_rules.hpp"
#include "document/project.hpp"
#include "platform/shell.hpp"
#include "raylib_convert.hpp"
#include "text/font_cache.hpp"

#include <raylib.h>

#include <algorithm>
#include <utility>

using namespace UiConstants;
namespace fs = std::filesystem;

namespace
{
    const char* const kSectionNames[] = { "Canvas", "Objects", "Text", "Connectors", "General", "New projects" };
    const char* const kButtonNames[] = { "Import from project...", "Reset to defaults", "Save", "Close" };

    std::vector<int> Range(int from, int to, int step)
    {
        std::vector<int> v;
        for (int i = from; i <= to; i += step)
            v.push_back(i);
        return v;
    }

    std::vector<int> FromArray(const auto& a) { return { a.begin(), a.end() }; }

    void Text(const std::string& s, int x, int y, Color c, int size = kSettingsFontSize, FontFace face = FontFace::Regular)
    {
        FontCache::GetInstance().DrawLine(s, { x, y }, size, c, face);
    }

    int TextW(const std::string& s, int size = kSettingsFontSize)
    {
        return FontCache::GetInstance().MeasureWidth(s, size);
    }

    void DrawButton(const Recti& r, const char* label, bool enabled, bool primary)
    {
        using namespace ColourConstants;
        const bool hot = enabled && r.Contains(MouseScreenPosition());
        DrawRectangle(r.x, r.y, r.width, r.height, primary && enabled ? kMenuAccentText : hot ? kMenuSeparator : kMenuBackground);
        DrawRectangleLinesEx(ToRectangle(r), 1.0f, primary && enabled ? kMenuAccentText : kMenuBorder);
        const Color c = !enabled ? kMenuDisabledText : primary ? kMenuBackground : kMenuText;
        Text(label, r.x + (r.width - TextW(label)) / 2, r.y + (r.height - kSettingsFontSize) / 2 - 1, c);
    }

    // Cut from the start so the end (the folder's own name) stays visible.
    std::string FitEnd(const std::string& full, int size, int width)
    {
        if (TextW(full, size) <= width)
            return full;
        std::string shown = full;
        while (shown.size() > 1 && TextW("..." + shown, size) > width)
        {
            shown.erase(0, 1);
            while (!shown.empty() && (static_cast<unsigned char>(shown[0]) & 0xC0) == 0x80) // UTF-8 continuation
                shown.erase(0, 1);
        }
        return "..." + shown;
    }

    // Draws `text` wrapped at spaces to `width`; returns the y below it.
    int TextWrapped(const std::string& text, int x, int y, int width, Color c, int size)
    {
        std::string line, word;
        const auto flush = [&] {
            Text(line, x, y, c, size);
            y += size + 6;
            line.clear();
        };
        for (size_t i = 0; i <= text.size(); ++i)
        {
            if (i < text.size() && text[i] != ' ')
            {
                word += text[i];
                continue;
            }
            const std::string next = line.empty() ? word : line + " " + word;
            if (!line.empty() && TextW(next, size) > width)
            {
                flush();
                line = word;
            }
            else
                line = next;
            word.clear();
        }
        if (!line.empty())
            flush();
        return y;
    }

    std::string PathText(const fs::path& p) { return ProjectList::ToUtf8(fs::path(p).make_preferred()); }

    // Nearest allowed value at or above `v` (a value not in the list is kept, the buttons step from it).
    int StepValue(const std::vector<int>& choices, int value, int dir)
    {
        if (choices.empty())
            return value;
        if (dir > 0)
        {
            for (int c : choices)
                if (c > value)
                    return c;
            return choices.back();
        }
        for (auto it = choices.rbegin(); it != choices.rend(); ++it)
            if (*it < value)
                return *it;
        return choices.front();
    }
}

// ---------------------------------------------------------------------------------------------
// Fields
// ---------------------------------------------------------------------------------------------

std::vector<SettingsWindow::Field> SettingsWindow::Fields()
{
    using S = Section;
    using K = Kind;
    ProjectSettings& w = m_working;
    const std::vector<int> sizes = Range(40, 800, 10), bigSizes = Range(80, 2000, 20);
    std::vector<Field> f;
    const auto make = [](S s, const char* label, K k) {
        Field x;
        x.section = s;
        x.label = label;
        x.kind = k;
        return x;
    };
    const ProjectSettings d = ProjectSettings::Defaults(); // per-item reset
    const auto num = [&](S s, const char* label, int* v, int dv, std::vector<int> choices, const char* unit) {
        Field x = make(s, label, K::Number);
        x.number = v;
        x.defNumber = dv;
        x.choices = std::move(choices);
        x.unit = unit;
        f.push_back(std::move(x));
    };
    const auto toggle = [&](S s, const char* label, bool* v, bool dv, bool isApp = false) {
        Field x = make(s, label, K::Toggle);
        x.flag = v;
        x.app = isApp;
        x.defFlag = dv;
        f.push_back(std::move(x));
    };
    const auto colour = [&](S s, const char* label, Color* v, Color dv) {
        Field x = make(s, label, K::Colour);
        x.colour = v;
        x.defColour = dv;
        f.push_back(std::move(x));
    };

    num(S::Canvas, "Grid size", &w.gridSize, d.gridSize, FromArray(StyleConstants::kGridSizeChoices), "px");
    toggle(S::Canvas, "Snap to grid", &w.snap, d.snap);
    toggle(S::Canvas, "Show group grid", &w.groupGrid, d.groupGrid);

    num(S::Objects, "Node width", &w.nodeWidth, d.nodeWidth, sizes, "px");
    num(S::Objects, "Node height", &w.nodeHeight, d.nodeHeight, sizes, "px");
    num(S::Objects, "Junction / Question size", &w.roundSize, d.roundSize, sizes, "px");
    num(S::Objects, "Note width", &w.noteWidth, d.noteWidth, sizes, "px");
    num(S::Objects, "Note height", &w.noteHeight, d.noteHeight, sizes, "px");
    num(S::Objects, "Group width", &w.groupWidth, d.groupWidth, bigSizes, "px");
    num(S::Objects, "Group height", &w.groupHeight, d.groupHeight, bigSizes, "px");
    colour(S::Objects, "Node fill", &w.nodeFill, d.nodeFill);
    colour(S::Objects, "Node outline", &w.nodeOutline, d.nodeOutline);
    num(S::Objects, "Outline width", &w.outlineWidth, d.outlineWidth, FromArray(StyleConstants::kWidthChoices), "px");

    Field font = make(S::Text, "Font", K::Font);
    font.font = &w.font;
    font.defFont = d.font;
    f.push_back(std::move(font));
    num(S::Text, "Text size", &w.textSize, d.textSize, FromArray(StyleConstants::kTextSizeChoices), "");
    colour(S::Text, "Text colour", &w.textColour, d.textColour);

    colour(S::Connectors, "Line colour", &w.lineColour, d.lineColour);
    num(S::Connectors, "Line thickness", &w.lineThickness, d.lineThickness, FromArray(StyleConstants::kWidthChoices), "px");
    num(S::Connectors, "Label text size", &w.labelSize, d.labelSize, FromArray(StyleConstants::kTextSizeChoices), "");
    num(S::Connectors, "Straight run before a bend", &w.stubCells, d.stubCells, Range(1, 6, 1), "grid cells");
    return f;
}

// ---------------------------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------------------------

Recti SettingsWindow::Box() const
{
    // Centred until moved; a moved window keeps its place (app settings), always fully on screen.
    const AppSettings& app = Settings::App();
    int x = (GetScreenWidth() - kSettingsWidth) / 2, y = (GetScreenHeight() - kSettingsHeight) / 2;
    if (app.hasSettingsPos)
    {
        x = app.settingsX;
        y = app.settingsY;
    }
    x = std::clamp(x, 0, std::max(0, GetScreenWidth() - kSettingsWidth));
    y = std::clamp(y, 0, std::max(0, GetScreenHeight() - kSettingsHeight));
    return { x, y, kSettingsWidth, kSettingsHeight };
}

Recti SettingsWindow::HeaderRect() const
{
    const Recti b = Box();
    return { b.x, b.y, b.width, kSettingsHeaderH };
}

Recti SettingsWindow::ResetRect(const Field& f, const Recti& row) const
{
    const Recti c = ControlRect(f, row);
    return { c.x - kSettingsPad - kSettingsResetSize, row.y + (row.height - kSettingsResetSize) / 2, kSettingsResetSize,
             kSettingsResetSize };
}

bool SettingsWindow::IsDefault(const Field& f)
{
    const auto same = [](Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; };
    switch (f.kind)
    {
    case Kind::Toggle: return *f.flag == f.defFlag;
    case Kind::Number: return *f.number == f.defNumber;
    case Kind::Colour: return same(*f.colour, f.defColour);
    case Kind::Font: return *f.font == f.defFont;
    }
    return true;
}

void SettingsWindow::ResetField(Field& f)
{
    switch (f.kind)
    {
    case Kind::Toggle: *f.flag = f.defFlag; break;
    case Kind::Number: *f.number = f.defNumber; break;
    case Kind::Colour: *f.colour = f.defColour; break;
    case Kind::Font: *f.font = f.defFont; break;
    }
}

Recti SettingsWindow::GroupHeaderRect(bool app) const
{
    const Recti b = Box();
    int y = b.y + kSettingsHeaderH + kSettingsPad;
    if (app)
        y += kSettingsGroupH + 4 * kSettingsRowH + kSettingsGroupGap;
    return { b.x + 1, y, kSettingsSectionW - 1, kSettingsGroupH };
}

Recti SettingsWindow::SectionRect(int index) const
{
    const bool app = IsAppSection(static_cast<Section>(index));
    const Recti h = GroupHeaderRect(app);
    const int first = app ? static_cast<int>(Section::General) : 0;
    return { h.x, h.Bottom() + (index - first) * kSettingsRowH, kSettingsSectionW - 1, kSettingsRowH };
}

Recti SettingsWindow::FieldRow(int index) const
{
    const Recti b = Box();
    const int x = b.x + kSettingsSectionW + kSettingsPad * 2;
    return { x, b.y + kSettingsHeaderH + kSettingsPad + index * kSettingsRowH, b.Right() - kSettingsPad * 2 - x,
             kSettingsRowH };
}

Recti SettingsWindow::ControlRect(const Field& f, const Recti& row) const
{
    int w = 0;
    switch (f.kind)
    {
    case Kind::Toggle: w = kSettingsCheck; break;
    case Kind::Number: w = kSettingsStepper; break;
    case Kind::Colour: w = kSettingsSwatchW; break;
    case Kind::Font: w = kSettingsFontBoxW; break;
    }
    const int h = f.kind == Kind::Toggle ? kSettingsCheck : kSettingsControlH;
    return { row.Right() - w, row.y + (row.height - h) / 2, w, h };
}

Recti SettingsWindow::ButtonRect(Button b) const
{
    const Recti box = Box();
    const int y = box.Bottom() - kSettingsPad - kSettingsButtonH;
    const int w = TextW(kButtonNames[b]) + 2 * kSettingsPad + 8;
    switch (b)
    {
    case kImport: return { box.x + kSettingsPad, y, w, kSettingsButtonH };
    case kReset: return { ButtonRect(kImport).Right() + kSettingsPad, y, w, kSettingsButtonH };
    case kClose: return { box.Right() - kSettingsPad - std::max(w, kSettingsButtonMinW), y, std::max(w, kSettingsButtonMinW), kSettingsButtonH };
    case kSave:
    {
        const Recti close = ButtonRect(kClose);
        const int sw = std::max(w, kSettingsButtonMinW);
        return { close.x - kSettingsPad - sw, y, sw, kSettingsButtonH };
    }
    case kButtonCount: break;
    }
    return {};
}

// ---------------------------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------------------------

void SettingsWindow::Open(const fs::path& projectFolder, const std::string& projectName)
{
    m_open = true;
    m_hasProject = true;
    m_appNote.clear();

    m_projectFolder = m_sourceFolder = projectFolder;
    m_projectName = m_sourceName = projectName;
    m_saved = Settings::LoadProject(projectFolder);
    m_working = m_sourceSaved = m_saved;
    Settings::Current() = m_working;
    m_promptKind = Prompt::None;
    m_closeAfterSave = false;
    m_message.clear();
}

void SettingsWindow::OpenApp()
{
    m_open = true;
    m_hasProject = false;
    m_projectFolder.clear();
    m_sourceFolder.clear();
    m_projectName.clear();
    m_sourceName.clear();
    m_working = m_sourceSaved = m_saved = Settings::Current(); // not shown; keeps Dirty() false
    m_section = Section::General;
    m_promptKind = Prompt::None;
    m_closeAfterSave = false;
    m_message.clear();
    m_appNote.clear();

}

std::string SettingsWindow::TakeMessage()
{
    return std::exchange(m_message, {});
}

void SettingsWindow::Changed()
{
    Settings::Current() = m_working; // live preview
}

void SettingsWindow::CloseWindow()
{
    m_open = false;
    if (m_hasProject)
        Settings::Current() = m_saved; // a preview that was not saved to this project goes
}

void SettingsWindow::Save()
{
    if (Imported())
    {
        m_promptKind = Prompt::SaveWhere;
        m_prompt.Open("Save settings",
                      "These settings were imported from the project \"" + m_sourceName + "\".\n"
                      "Overwrite that project's settings with them, or save them as the\n"
                      "settings of this project (\"" + m_projectName + "\")?",
                      { "Overwrite \"" + m_sourceName + "\"", "Save to this project", "Cancel" }, 2);
        return;
    }
    if (Settings::SaveProject(m_projectFolder, m_working))
    {
        m_saved = m_sourceSaved = m_working;
        m_message = "Settings saved";
    }
    else
        m_message = "Saving the settings failed";
    if (m_closeAfterSave)
        CloseWindow();
}

void SettingsWindow::Update()
{
    if (!m_open)
        return;

    // ---- Prompts first ----
    if (m_prompt.IsOpen())
    {
        const int button = m_prompt.Update();
        if (button < 0)
            return;
        const Prompt kind = std::exchange(m_promptKind, Prompt::None);
        if (kind == Prompt::SaveWhere)
        {
            if (button == 0) // overwrite the imported project's file; this project keeps its own settings
            {
                if (Settings::SaveProject(m_sourceFolder, m_working))
                {
                    m_sourceSaved = m_working;
                    m_message = "Settings saved to \"" + m_sourceName + "\"";
                }
                else
                    m_message = "Saving the settings failed";
            }
            else if (button == 1) // they become this project's settings
            {
                if (Settings::SaveProject(m_projectFolder, m_working))
                {
                    m_saved = m_sourceSaved = m_working;
                    m_sourceFolder = m_projectFolder;
                    m_sourceName = m_projectName;
                    m_message = "Settings saved";
                }
                else
                    m_message = "Saving the settings failed";
            }
            else
                m_closeAfterSave = false;
            if (m_closeAfterSave && button != 2)
                CloseWindow();
        }
        else if (kind == Prompt::CloseUnsaved)
        {
            if (button == 0) // Save (then close)
            {
                m_closeAfterSave = true;
                Save();
            }
            else if (button == 1) // Discard
                CloseWindow();
        }
        return;
    }

    // ---- Popups ----
    if (m_colourPicker.IsOpen())
    {
        if (const auto c = m_colourPicker.Update(); c && m_editingColour)
        {
            *m_editingColour = *c;
            Changed();
        }
        return;
    }
    if (m_fontPicker.IsOpen())
    {
        if (const auto family = m_fontPicker.Update(); family && m_editingFont)
        {
            *m_editingFont = *family == TextConstants::kDefaultFontFamily ? std::string{} : *family;
            Changed();
        }
        return;
    }
    if (m_importMenu.IsOpen())
    {
        bool outside = false;
        if (const int action = m_importMenu.Update(outside); action > 0)
        {
            m_sourceFolder = m_importFolders[static_cast<size_t>(action - 1)];
            m_sourceName = ProjectList::ToUtf8(m_sourceFolder.filename());
            m_working = m_sourceSaved = Settings::LoadProject(m_sourceFolder);
            Changed();
        }
        return;
    }

    // ---- Moving the window by its title bar ----
    if (m_dragging)
    {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
        {
            const Vec2i mouse = MouseScreenPosition();
            AppSettings& app = Settings::App();
            app.hasSettingsPos = true;
            app.settingsX = mouse.x - m_dragOffset.x;
            app.settingsY = mouse.y - m_dragOffset.y;
            const Recti b = Box(); // keep the stored place on screen
            app.settingsX = b.x;
            app.settingsY = b.y;
        }
        else
        {
            m_dragging = false;
            Settings::SaveApp();
        }
        return;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && HeaderRect().Contains(MouseScreenPosition()))
    {
        const Recti b = Box();
        m_dragging = true;
        m_dragOffset = { MouseScreenPosition().x - b.x, MouseScreenPosition().y - b.y };
        return;
    }

    // ---- Keys ----
    const auto requestClose = [&] {
        if (Dirty())
        {
            m_promptKind = Prompt::CloseUnsaved;
            m_prompt.Open("Unsaved settings", "Save the changes to the settings?", { "Save", "Discard", "Cancel" }, 2);
        }
        else
            CloseWindow();
    };
    if (IsKeyPressed(KEY_ESCAPE))
    {
        requestClose();
        return;
    }
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        return;
    const Vec2i mouse = MouseScreenPosition();

    // ---- Sections ----
    for (int i = 0; i < kSectionCount; ++i)
        if (SectionRect(i).Contains(mouse))
        {
            if (m_hasProject || IsAppSection(static_cast<Section>(i)))
                m_section = static_cast<Section>(i);
            return;
        }
    if (IsAppSection(m_section))
    {
        UpdateApp(mouse);
        if (ButtonRect(kClose).Contains(mouse))
            requestClose();
        return;
    }

    // ---- Fields of the current section ----
    std::vector<Field> fields = Fields();
    int row = FirstRow();
    for (Field& f : fields)
    {
        if (f.section != m_section)
            continue;
        const Recti r = ControlRect(f, FieldRow(row++));
        if (!IsDefault(f) && ResetRect(f, FieldRow(row - 1)).Contains(mouse)) // this item back to its default
        {
            ResetField(f);
            if (f.app)
                Settings::SaveApp();
            else
                Changed();
            return;
        }
        switch (f.kind)
        {
        case Kind::Toggle:
            if (FieldRow(row - 1).Contains(mouse)) // the whole row toggles
            {
                *f.flag = !*f.flag;
                if (f.app)
                    Settings::SaveApp();
                else
                    Changed();
                return;
            }
            break;
        case Kind::Number:
        {
            const Recti minus{ r.x, r.y, kSettingsControlH, r.height };
            const Recti plus{ r.Right() - kSettingsControlH, r.y, kSettingsControlH, r.height };
            const int dir = minus.Contains(mouse) ? -1 : plus.Contains(mouse) ? 1 : 0;
            if (dir != 0)
            {
                *f.number = StepValue(f.choices, *f.number, dir);
                Changed();
                return;
            }
            break;
        }
        case Kind::Colour:
            if (r.Contains(mouse))
            {
                m_editingColour = f.colour;
                m_colourPicker.Open({ r.Right() - 260, r.Bottom() + 4 }, *f.colour);
                return;
            }
            break;
        case Kind::Font:
            if (r.Contains(mouse))
            {
                m_editingFont = f.font;
                m_fontPicker.Open({ r.x, r.Bottom() + 4 }, *f.font);
                return;
            }
            break;
        }
    }

    // ---- Buttons ----
    if (ButtonRect(kImport).Contains(mouse))
    {
        m_importFolders.clear();
        std::vector<MenuItem> items;
        for (const fs::path& folder : ProjectList::Projects()) // the other projects in the list
        {
            std::error_code ec;
            if (ProjectList::Same(folder, m_projectFolder) || !fs::is_directory(folder, ec))
                continue;
            m_importFolders.push_back(folder);
            MenuItem item;
            item.label = FitEnd(ProjectList::ToUtf8(folder.filename()), kMenuFontSize, kSettingsMenuTextW);
            item.action = static_cast<int>(m_importFolders.size());
            item.checked = Imported() && ProjectList::Same(folder, m_sourceFolder);
            items.push_back(item);
        }
        if (items.empty())
        {
            MenuItem none;
            none.label = "No other projects";
            none.enabled = false;
            items.push_back(none);
        }
        const Recti b = ButtonRect(kImport);
        m_importMenu.Open({ b.x, b.Bottom() + 2 }, std::move(items));
    }
    else if (ButtonRect(kReset).Contains(mouse))
    {
        m_working = ProjectSettings::Defaults();
        Changed();
    }
    else if (ButtonRect(kSave).Contains(mouse) && Dirty())
    {
        m_closeAfterSave = false;
        Save();
    }
    else if (ButtonRect(kClose).Contains(mouse))
        requestClose();
}

// ---------------------------------------------------------------------------------------------
// Draw
// ---------------------------------------------------------------------------------------------

void SettingsWindow::Draw() const
{
    if (!m_open)
        return;
    using namespace ColourConstants;
    const Recti b = Box();
    DrawModalBox(b); // no dim behind it: the canvas shows the live preview
    if (m_dragging || (HeaderRect().Contains(MouseScreenPosition()) && !m_prompt.IsOpen()))
        DrawRectangle(b.x + 1, b.y + 1, b.width - 2, kSettingsHeaderH - 1, kMenuBarBackground);
    const Vec2i mouse = MouseScreenPosition();
    const bool popup = m_prompt.IsOpen() || m_colourPicker.IsOpen() || m_fontPicker.IsOpen() || m_importMenu.IsOpen();

    // Header: title, where the shown settings come from, unsaved mark.
    Text("Settings", b.x + kSettingsPad, b.y + (kSettingsHeaderH - kSettingsTitleSize) / 2 - 1, kMenuText,
         kSettingsTitleSize, FontFace::Bold);
    const bool appPage = IsAppSection(m_section);
    std::string where = appPage ? std::string("App (all projects)") : "Project: " + m_projectName;
    if (!appPage && Imported())
        where += "   (showing settings imported from \"" + m_sourceName + "\")";
    if (Dirty())
        where += appPage ? "   - project has unsaved changes" : "   - unsaved changes";
    Text(where, b.x + kSettingsPad + TextW("Settings", kSettingsTitleSize) + kSettingsPad * 2,
         b.y + (kSettingsHeaderH - kSettingsFontSize) / 2, !appPage && Imported() ? kMenuAccentText : kMenuShortcutText);
    DrawRectangle(b.x, b.y + kSettingsHeaderH, b.width, 1, kMenuSeparator);

    // Sections.
    const int bodyBottom = b.Bottom() - kSettingsPad * 2 - kSettingsButtonH;
    DrawRectangle(b.x + kSettingsSectionW, b.y + kSettingsHeaderH, 1, bodyBottom - b.y - kSettingsHeaderH, kMenuSeparator);
    for (const bool app : { false, true })
    {
        const Recti h = GroupHeaderRect(app);
        Text(app ? "App" : "This project", h.x + kSettingsPad, h.Bottom() - kSettingsGroupSize - 6, kMenuShortcutText,
             kSettingsGroupSize, FontFace::Bold);
    }
    for (int i = 0; i < kSectionCount; ++i)
    {
        const Recti r = SectionRect(i);
        const bool active = static_cast<int>(m_section) == i;
        const bool enabled = m_hasProject || IsAppSection(static_cast<Section>(i));
        if (active)
            DrawRectangle(r.x, r.y, r.width, r.height, kMenuAccentFill);
        else if (enabled && !popup && r.Contains(mouse))
            DrawRectangle(r.x, r.y, r.width, r.height, kMenuBarBackground);
        Text(kSectionNames[i], r.x + kSettingsPad + 4, r.y + (r.height - kSettingsFontSize) / 2 - 1,
             active ? kMenuAccentText : enabled ? kMenuText : kMenuDisabledText);
    }
    if (appPage)
        DrawApp(popup);

    std::vector<Field> fields = const_cast<SettingsWindow*>(this)->Fields();
    int row = FirstRow();
    for (const Field& f : fields)
    {
        if (f.section != m_section)
            continue;
        const Recti r = FieldRow(row++);
        const Recti c = ControlRect(f, r);
        const int ty = r.y + (r.height - kSettingsFontSize) / 2 - 1;
        Text(f.label, r.x, ty, kMenuText);
        if (!IsDefault(f)) // reset arrow: only on items that differ from the default
        {
            const Recti rr = ResetRect(f, r);
            const bool hot = !popup && rr.Contains(mouse);
            if (hot)
                DrawRectangle(rr.x - 2, rr.y - 2, rr.width + 4, rr.height + 4, kMenuSeparator);
            const Color ic = hot ? kMenuAccentText : kMenuShortcutText;
            const Vector2 centre = ToVector2({ rr.x + rr.width / 2, rr.y + rr.height / 2 });
            const float radius = static_cast<float>(rr.width) / 2.0f - 2.0f;
            DrawRing(centre, radius - 1.5f, radius, 60.0f, 360.0f, 24, ic); // open circle with a gap at the top right
            const float hx = centre.x + radius * 0.5f, hy = centre.y - radius * 0.866f; // arrow head at the gap
            DrawTriangle({ hx - 4.0f, hy - 3.0f }, { hx - 2.0f, hy + 3.5f }, { hx + 3.0f, hy - 1.0f }, ic);
        }
        switch (f.kind)
        {
        case Kind::Toggle:
            DrawRectangle(c.x, c.y, c.width, c.height, *f.flag ? kMenuAccentText : kMenuBackground);
            DrawRectangleLinesEx(ToRectangle(c), 1.0f, *f.flag ? kMenuAccentText : kMenuBorder);
            if (*f.flag)
            {
                const int cx = c.x + c.width / 2, cy = c.y + c.height / 2;
                DrawLineEx(ToVector2({ cx - 4, cy }), ToVector2({ cx - 1, cy + 3 }), 2.0f, kMenuBackground);
                DrawLineEx(ToVector2({ cx - 1, cy + 3 }), ToVector2({ cx + 5, cy - 4 }), 2.0f, kMenuBackground);
            }
            break;
        case Kind::Number:
        {
            DrawRectangleLinesEx(ToRectangle(c), 1.0f, kMenuBorder);
            const Recti minus{ c.x, c.y, kSettingsControlH, c.height }, plus{ c.Right() - kSettingsControlH, c.y, kSettingsControlH, c.height };
            for (const Recti& btn : { minus, plus })
            {
                if (!popup && btn.Contains(mouse))
                    DrawRectangle(btn.x + 1, btn.y + 1, btn.width - 2, btn.height - 2, kMenuSeparator);
                DrawRectangle(btn.x + btn.width / 2 - 4, btn.y + btn.height / 2, 9, 1, kMenuText);
            }
            DrawRectangle(plus.x + plus.width / 2, plus.y + plus.height / 2 - 4, 1, 9, kMenuText);
            DrawRectangle(minus.Right(), c.y, 1, c.height, kMenuSeparator);
            DrawRectangle(plus.x, c.y, 1, c.height, kMenuSeparator);
            const std::string v = std::to_string(*f.number);
            Text(v, c.x + (c.width - TextW(v)) / 2, ty, kMenuText);
            if (*f.unit) // left of the reset arrow's place
                Text(f.unit, ResetRect(f, r).x - kSettingsPad - TextW(f.unit), ty, kMenuShortcutText);
            break;
        }
        case Kind::Colour:
            DrawRectangle(c.x, c.y, c.width, c.height, *f.colour);
            DrawRectangleLinesEx(ToRectangle(c), 1.0f, kMenuShortcutText);
            break;
        case Kind::Font:
        {
            DrawRectangleLinesEx(ToRectangle(c), 1.0f, kMenuBorder);
            const std::string name = f.font->empty() ? std::string(TextConstants::kDefaultFontFamily) : *f.font;
            Text(name, c.x + kSettingsPad, ty, FontCache::GetInstance().IsAvailable(*f.font) ? kMenuText : kMenuDisabledText);
            const int ax = c.Right() - 10, ay = c.y + c.height / 2;
            DrawTriangle(ToVector2({ ax - 3, ay - 2 }), ToVector2({ ax, ay + 2 }), ToVector2({ ax + 3, ay - 2 }), kMenuText);
            break;
        }
        }
    }

    // Buttons.
    DrawRectangle(b.x, bodyBottom, b.width, 1, kMenuSeparator);
    if (appPage)
    {
        const Recti close = ButtonRect(kClose);
        const std::string note = m_appNote.empty() ? std::string("App settings apply straight away") : m_appNote;
        Text(FitEnd(note, kSettingsHintSize, close.x - b.x - 3 * kSettingsPad), b.x + kSettingsPad,
             close.y + (close.height - kSettingsHintSize) / 2 - 1, kMenuShortcutText, kSettingsHintSize);
    }
    else
    {
        DrawButton(ButtonRect(kImport), kButtonNames[kImport], true, false);
        DrawButton(ButtonRect(kReset), kButtonNames[kReset], true, false);
        DrawButton(ButtonRect(kSave), kButtonNames[kSave], Dirty(), true);
    }
    DrawButton(ButtonRect(kClose), kButtonNames[kClose], true, false);

    m_importMenu.Draw();
    m_colourPicker.Draw();
    m_fontPicker.Draw();
    m_prompt.Draw();
}

// ---------------------------------------------------------------------------------------------
// App pages (General, New projects)
// ---------------------------------------------------------------------------------------------

namespace
{
    const char* const kBrowse = "Browse...";
    const char* const kResetLocation = "Use Documents";
    const char* const kShowInExplorer = "Show in Explorer";
    const char* const kUseThis = "Use this project's settings";
    const char* const kUseBuiltIn = "Use built-in defaults";

    int ButtonW(const char* label) { return TextW(label) + 2 * kSettingsPad + 8; }
}

SettingsWindow::AppLayout SettingsWindow::ComputeAppLayout() const
{
    AppLayout l;
    const Recti first = FieldRow(0);
    l.x0 = first.x;
    l.right = first.Right();
    l.y0 = first.y;
    const int rowH = kSettingsRowH, ch = kSettingsControlH, inset = (rowH - ch) / 2;
    const int px = l.x0 + kSettingsLabelW;
    // General: Projects + Fonts (rows 1-2), Startup (rows 4-5).
    const int browseW = ButtonW(kBrowse), resetW = ButtonW(kResetLocation);
    l.browse = { l.right - browseW, l.y0 + rowH + inset, browseW, ch };
    l.resetLocation = ProjectList::IsBuiltInDefault() ? Recti{} : Recti{ l.browse.x - kSettingsPad / 2 - resetW, l.browse.y, resetW, ch };
    const int pathRight = (l.resetLocation.width > 0 ? l.resetLocation.x : l.browse.x) - kSettingsPad / 2;
    l.locationPath = { px, l.browse.y, pathRight - px, ch };
    l.fontsExplorer = { l.right - ButtonW(kShowInExplorer), l.y0 + 2 * rowH + inset, ButtonW(kShowInExplorer), ch };
    l.fontsPath = { px, l.fontsExplorer.y, l.fontsExplorer.x - kSettingsPad / 2 - px, ch };
    l.reopenRow = { l.x0, l.y0 + 5 * rowH, l.right - l.x0, rowH };
    l.reopenBox = { l.right - kSettingsCheck, l.reopenRow.y + (rowH - kSettingsCheck) / 2, kSettingsCheck, kSettingsCheck };
    // New projects: heading, status, buttons (row 2), hint.
    l.useThis = { l.x0, l.y0 + 2 * rowH + inset, ButtonW(kUseThis), ch };
    l.useBuiltIn = { l.useThis.Right() + kSettingsPad / 2, l.useThis.y, ButtonW(kUseBuiltIn), ch };
    return l;
}

void SettingsWindow::UpdateApp(const Vec2i& mouse)
{
    const AppLayout l = ComputeAppLayout();
    AppSettings& app = Settings::App();
    if (m_section == Section::General)
    {
        if (l.browse.Contains(mouse) || l.locationPath.Contains(mouse))
            BrowseLocation();
        else if (l.resetLocation.width > 0 && l.resetLocation.Contains(mouse))
        {
            ProjectList::SetDefaultLocation({});
            m_appNote = "New projects go in Documents again.";
        }        else if (l.fontsExplorer.Contains(mouse))
            SystemShell::ShowInExplorer(AppPaths::ImportedFontsDir());
        else if (l.reopenRow.Contains(mouse))
        {
            app.openLastProject = !app.openLastProject;
            Settings::SaveApp();
        }
        return;
    }
    if (l.useThis.Contains(mouse) && m_hasProject)
    {
        app.myDefaults = m_working;
        app.hasMyDefaults = true;
        Settings::SaveApp();
        m_appNote = "New projects will start with this project's settings.";
    }
    else if (l.useBuiltIn.Contains(mouse) && app.hasMyDefaults)
    {
        app.hasMyDefaults = false;
        Settings::SaveApp();
        m_appNote = "New projects will start with the built-in defaults.";
    }
}

void SettingsWindow::BrowseLocation()
{
    fs::path chosen;
    if (!SystemShell::PickFolder(GetWindowHandle(), ProjectList::DefaultLocation(), chosen))
        return;
    ProjectList::SetDefaultLocation(chosen);
    m_appNote = "New projects go in " + FitEnd(PathText(chosen), kSettingsHintSize, 360) + ".";
}

void SettingsWindow::DrawApp(bool popup) const
{
    using namespace ColourConstants;
    const AppLayout l = ComputeAppLayout();
    const AppSettings& app = Settings::App();
    const int rowH = kSettingsRowH;
    const auto heading = [&](const char* t, int row) {
        Text(t, l.x0, l.y0 + row * rowH + (rowH - kSettingsFontSize) / 2 - 1, kMenuText, kSettingsFontSize, FontFace::Bold);
    };
    const auto label = [&](const char* t, const Recti& control) {
        Text(t, l.x0, control.y + (control.height - kSettingsFontSize) / 2 - 1, kMenuText);
    };
    const auto pathBox = [&](const Recti& r, const fs::path& p) {
        DrawRectangleLinesEx(ToRectangle(r), 1.0f, kMenuBorder);
        Text(FitEnd(PathText(p), kSettingsHintSize, r.width - 2 * 8 - 16), r.x + 8, r.y + (r.height - kSettingsHintSize) / 2 - 1,
             kMenuText, kSettingsHintSize);
    };
    const auto button = [&](const Recti& r, const char* t, bool enabled) {
        DrawButton(r, t, enabled && !popup, false);
    };

    if (m_section == Section::General)
    {
        heading("Folders", 0);
        label("New projects go in", l.locationPath);
        pathBox(l.locationPath, ProjectList::DefaultLocation());
        button(l.browse, kBrowse, true);
        if (l.resetLocation.width > 0)
            button(l.resetLocation, kResetLocation, true);
        label("Imported fonts", l.fontsPath);
        pathBox(l.fontsPath, AppPaths::ImportedFontsDir());
        button(l.fontsExplorer, kShowInExplorer, true);
        DrawRectangle(l.x0, l.y0 + 3 * rowH + rowH / 2, l.right - l.x0, 1, kMenuSeparator);
        heading("Startup", 4);
        label("Open the last project when the app starts", l.reopenRow);
        const Recti c = l.reopenBox;
        DrawRectangle(c.x, c.y, c.width, c.height, app.openLastProject ? kMenuAccentText : kMenuBackground);
        DrawRectangleLinesEx(ToRectangle(c), 1.0f, app.openLastProject ? kMenuAccentText : kMenuBorder);
        if (app.openLastProject)
        {
            const int cx = c.x + c.width / 2, cy = c.y + c.height / 2;
            DrawLineEx(ToVector2({ cx - 4, cy }), ToVector2({ cx - 1, cy + 3 }), 2.0f, kMenuBackground);
            DrawLineEx(ToVector2({ cx - 1, cy + 3 }), ToVector2({ cx + 5, cy - 4 }), 2.0f, kMenuBackground);
        }
        return;
    }

    heading("Settings for new projects", 0);
    std::string status = std::string("New projects start with ") + (app.hasMyDefaults ? "your defaults" : "the built-in defaults");
    if (app.hasMyDefaults && m_hasProject && app.myDefaults == m_working)
        status += " (the same as this project's)";
    TextWrapped(status + ".", l.x0, l.y0 + rowH + (rowH - kSettingsFontSize) / 2 - 1, l.right - l.x0, kMenuText,
                kSettingsFontSize);
    button(l.useThis, kUseThis, m_hasProject);
    button(l.useBuiltIn, kUseBuiltIn, app.hasMyDefaults);
    TextWrapped(std::string("Applies to projects created from now on; existing projects keep their own settings. ") +
                    (m_hasProject ? "\"Use this project's settings\" copies its Canvas, Objects, Text and Connectors settings."
                                  : "Open a project to use its settings as your defaults."),
                l.x0, l.y0 + 3 * rowH + 4, l.right - l.x0, kMenuShortcutText, kSettingsHintSize);
}
