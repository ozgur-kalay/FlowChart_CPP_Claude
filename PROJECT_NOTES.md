# FlowChart — Project Notes (Claude's reference)

Read this first every session. Update **Status**, **Next steps** and **Session log** at the end of every session.

## Rules
- Discuss first. Only build when Ozgur says "Build" (or explicitly okays building).
- Keep replies short.
- If a prompt ends with "confirm" or "understood": reply briefly only if 100% clear, otherwise ask.
- Always link statically to every library.
- NAMING CLASHES (Ozgur 2026-12-02): if any of our class / namespace / function names clashes with Windows, raylib or any other library, rename OURS. Don't restructure files to work around it.
- SYNC (2026-11-26): Ozgur alternates between laptop and phone. Claude's workspace copy is the working master. When the laptop isn't reachable, builds are kept here and the changed files are listed under "Pending sync" below. Whenever the laptop is back: first compare EVERY project file on the PC with the workspace copy (not only the changed ones), copy over what differs, read back and confirm they match. If a PC file changed that Claude didn't change (Ozgur edited it), ask before overwriting.
- UI STYLE (2026-11-26): visual styling is not Ozgur's strength (functionality is). Claude proposes the look; goal = "looks professional". Show mockups for approval before building UI steps. Ozgur will say when he's on phone vs laptop.
- Pending sync: (none) — last full compare + sync 2026-12-04 18:25 (Rect -> Node rename). Text keeps sizing itself (Ozgur: leave as is).
- GITHUB (Ozgur 2026-12-04): Claude runs GitHub (commits, pushes, releases); Ozgur creates each repo and passes the URL. Repo: https://github.com/ozgur-kalay/FlowChart_CPP_Claude (PRIVATE, branch main). First commit 20a034a "FlowChart 1.0.0" (author Ozgur Kalay, noreply email). LIMIT: this Claude session can push commits to branches but NOT create tags or releases (HTTP 403), so Ozgur makes releases on github.com (Releases > Draft a new release, new tag vX.Y.Z on main, attach build/installer/FlowChart-Setup-X.Y.Z.exe). Claude's clone: /home/claude/flowchart_cpp_claude (workspace master is still /mnt/user-data/outputs/FlowChart_Cpp: copy in, commit, push). Needs the Claude GitHub App installed with access to the repo (github.com/apps/claude). Prepared: .gitignore (build, .vscode, app_settings.json, test projects, *.zip, user fonts except readme), README.md, LICENSE (was proprietary; CHANGED 2026-12-06 by Ozgur to MIT: anyone may use, modify, share and sell, keeping the copyright notice), THIRD_PARTY_NOTICES.md (nlohmann/json MIT text, raylib zlib, Inno Setup). Installer shows the LICENSE (LicenseFile).

## Toolchain
| Item | Value |
|---|---|
| OS | Windows 11 |
| Language | C++20 |
| Compiler | MSYS2 UCRT64 Clang 22 — `C:/msys2/ucrt64/bin/clang++.exe`, target `x86_64-w64-windows-gnu` |
| Build | CMake + Ninja (`CMakePresets.json`: `debug`, `release`, `installer`) |
| Installer | Inno Setup 7 or 6 (free, https://jrsoftware.org/isdl.php), script `installer/flowchart.iss`. CMake looks in the usual Inno Setup 7 / 6 folders; else `-DFLOWCHART_ISCC=<path>/ISCC.exe` |
| Editor | VS Code |
| Graphics/input | raylib, local static build at `C:/Development/GameEngines/raylib/build/raylib` |
| raylib libs | `Debug/`, `Release/`, `RelWithDebInfo/` each with `libraylib.a`; headers in `include/` |
| raylib deps | `winmm gdi32 opengl32` |
| Save format | JSON via nlohmann/json (single header `third_party/nlohmann/json.hpp`, added by Ozgur) |

raylib is linked as `add_library(raylib STATIC IMPORTED)` + `set_target_properties` (per-config locations). Its `raylib-config.cmake` is a build-tree stub — not used.

## Notes for Ozgur's setup
- After CMakeLists.txt changes, VS Code may need a restart / re-configure to pick up new files.
- Committing right after writing a file can copy the OLD version. Wait a few seconds after writing, then commit, then re-stage and verify on the PC.

## Build commands
```
cmake --preset debug
cmake --build --preset debug
```
Output: `build/debug/FlowChart.exe`. Release hides the console (`WIN32_EXECUTABLE`).

Installer (needs Inno Setup 7 or 6 installed once):
```
cmake --preset installer
cmake --build --preset installer --target installer
```
Output: `build/installer/FlowChart-Setup-<version>.exe` (Release, installed paths). Version = `project(FlowChart VERSION ...)` in CMakeLists.txt; publisher = `FLOWCHART_PUBLISHER`.

## Numeric types rule
- Use INTEGERS for positions, sizes, grid, pivots, etc. Avoid floating point.
- Cast to float only at third-party boundaries (raylib calls).

## Conventions
- Folders: `headers/` (.hpp), `src/` (.cpp). File names lowercase snake_case.
- Classes/methods PascalCase. Members `m_name`. Constants `kName`.
- Singletons use `GetInstance()` (not `Get`).

## File map
| File | Purpose |
|---|---|
| `CMakeLists.txt` | Build, raylib imported target, static linking, source list |
| `CMakePresets.json` | Ninja + Clang presets |
| `headers/constants/window_constants.hpp` | Title, default/min window size, FPS (60) |
| `headers/constants/colour_constants.hpp` | All colours (canvas, text, buttons) |
| `headers/constants/ui_constants.hpp` | UI sizes (start screen, buttons, editor placeholder) |
| `headers/constants/canvas_constants.hpp` | Grid size (20), main line every 5, line hide thresholds, snap default, zoom % default/min/max/step |
| `headers/platform/app_paths.hpp`, `src/platform/app_paths.cpp` | Where the app keeps its own files: dev build = repo folder (CMake defines), installed build = %APPDATA%/FlowChart |
| `resources/`, `installer/` | Icon + Windows resource template (version info); Inno Setup script for the installer |
| `headers/math_types.hpp` | `Vec2i`, `Recti` integer geometry; `FloorDiv`/`FloorMod` (correct for negatives) |
| `headers/canvas/canvas_camera.hpp`, `src/canvas/canvas_camera.cpp` | `CanvasCamera`: integer target + zoom %, right-drag pan, wheel zoom to cursor, Screen↔World, `ToRaylibCamera()` |
| `headers/canvas/grid.hpp`, `src/canvas/grid.cpp` | `GridSettings` (cell size, snap on/off), `SnapValue/SnapPoint/ApplySnap`, `DrawGrid` (screen-space 1 px lines), `DrawBoardGrid` (group boards: clipped, local main lines) |
| `headers/status_bar.hpp`, `src/status_bar.cpp` | `StatusBar`: text items with separators (scalable); items with an id are clickable (`HitTest`, `ItemBounds`); optional fixed width per item (position + zoom use `kStatusBarPositionWidth` / `kStatusBarZoomWidth`) |
| `headers/menu.hpp`, `src/menu.cpp` | 11a: `MenuItem` (label, shortcut text, action, enabled, checked, separator, submenu), `MenuPanels` (dropdown + one submenu, choose on release, press outside / Esc closes, keeps on screen), `MenuBar` (fixed top bar; hover switches menus while open). Items rebuilt by the owner every frame. Drawn with the UI font (Segoe UI) |
| `headers/style_toolbar.hpp`, `src/style_toolbar.cpp` | 11b style bar under the menu bar: Fill · Outline · width · [Header, groups] | Text colour · size | Line colour · thickness | Lock. Greyed when not applicable, striped swatch / "-" when mixed. Opens ColourPicker / dropdown (MenuPanels) |
| `headers/colour_picker.hpp`, `src/colour_picker.cpp` | Colour popup: palette (`StyleConstants::kPalette`), session recent colours, Custom (S/V square + hue bar + hex, Apply/Enter). Integer HSV↔RGB, hex helpers. Alpha always 255 (open for opacity later) |
| `headers/canvas/style.hpp`, `src/canvas/style.cpp` | Effective style: stored override else constants (Fill/Outline/Text/Header/OutlineWidth/LabelText), `Shade`, `Same` |
| `headers/constants/style_constants.hpp` | Width + text size choices, palette, recent count, style bar + picker layout |
| `headers/popup_menu.hpp`, `src/popup_menu.cpp` | `PopupMenu`: list popup, opens Above or Below an anchor; "" option = separator; closes on choice / outside click / Esc |
| `headers/confirm_dialog.hpp`, `src/confirm_dialog.cpp` | `ConfirmDialog` modal (title, multi-line message, buttons; Esc = cancel) + shared `DrawModalOverlay/DrawModalBox` |
| `headers/bin_window.hpp`, `src/bin_window.cpp` | `BinWindow` modal: Select all row + tick-box list of binned charts; Restore selected / Delete selected / Continue |
| `headers/raylib_convert.hpp` | Only int↔float conversions (`ToVector2`, `ToRectangle`, `ToVec2i`, `MouseScreenPosition`) |
| `headers/ui_button.hpp`, `src/ui_button.cpp` | TEMP immediate-mode `DrawButton` (replaced in Phase 11) |
| `headers/app_window.hpp`, `src/app_window.cpp` | `AppWindow` singleton: resizable, opens maximised, min size, Esc not exit |
| `headers/scenes/scene.hpp` | `Scene` base (Update/Draw) |
| `headers/scenes/scene_manager.hpp`, `src/scenes/scene_manager.cpp` | `SceneManager` singleton, `SceneId {Start, Editor}`, deferred scene change |
| `headers/scenes/start_scene.hpp`, `src/scenes/start_scene.cpp` | Start screen modes: main buttons, new project name, project list, chart list (wheel scroll, Esc/Back) |
| `headers/scenes/editor_scene.hpp`, `src/scenes/editor_scene.cpp` | Editor: tab bar, TEMP left toolbar (Select/Node), canvas (grid + NodeEditor), status bar (+ Selected N), one `PopupMenu` (Zoom / + / Tab), ConfirmDialog, BinWindow. Ctrl+Z/Ctrl+Y. Input priority: confirm > bin > menu > rest |
| `src/main.cpp` | Entry point, main loop (Update → Draw → ApplyPendingScene); saves everything on exit |
| `headers/constants/file_constants.hpp` | `kProjectsDir` (from CMake `FLOWCHART_PROJECTS_DIR`), file names, `kFormatVersion`, chart base name, max name length |
| `headers/document/name_rules.hpp`, `src/document/name_rules.cpp` | Name trim/validation (forbidden chars, reserved names, length), case-insensitive compare |
| `headers/document/document.hpp`, `src/document/document.cpp` | `Document` = one chart: name, stable `uid`, file path, own `CanvasCamera`, nodes + connectors (shared nextId), runtime selection (nodes + connectors), Snapshot/Restore (`ChartObjects`); JSON Load/Save (adds uid to old files) |
| `headers/document/node.hpp` | `Node` {id, shape (`ObjectKind`: Node/Junction/Question/Group/Text/Note, `IsRound`, `IsGroup`), rect, locked, parent, title/body `TextSection` {text, fontSize}, titleHeight}; `TextSectionId` |
| `headers/constants/text_constants.hpp` | Font path (Segoe UI), default/min font size, padding, default title height, line spacing, render limits, caret blink, double-click frames, divider grab, session undo limit |
| `headers/text/font_cache.hpp`, `src/text/font_cache.cpp` | `FontCache` singleton: font loaded per (on-screen pixel size, FontFace) (sharp); faces from `kDefaultFontFaces` (Segoe UI regular/bold/italic/bold-italic); missing face → regular → raylib default; measure, draw line, UnloadAll |
| `headers/text/font_registry.hpp`, `src/text/font_registry.cpp` | 11c-3: `FontRegistry` singleton: background scan (StartScan at startup, Shutdown joins) of %WINDIR%/Fonts + %LOCALAPPDATA%/Microsoft/Windows/Fonts (system) and `ImportedFonts/` (imported). Reads only .ttf/.otf headers (name ID 1 family, OS/2 fsSelection / head macStyle for bold/italic, symbol encoding). `.ttc` skipped. Families() sorted system A-Z then imported A-Z; Files(family) |
| `headers/settings.hpp`, `src/settings.cpp` | 11d-3: `ProjectSettings` (grid size, snap, group grid, new-object sizes, node fill/outline/outline width, font, text size/colour, connector colour/thickness, label size, stub cells; Defaults() = the code constants) + `AppSettings` (window, Chart tree open/width, recent colours, last project, reopen option). `Settings::Current()` (live, incl. preview), `App()`, Load/SaveProject (settings.json in the project folder, only differences), Load/SaveApp (`kAppSettingsFile`), `GridSize()` |
| `headers/settings_window.hpp`, `src/settings_window.cpp` | 11d-3: File > Settings... window: sections App / Canvas / Objects / Text / Connectors; toggles, steppers (value lists), colour swatches (ColourPicker), font (FontPicker); live preview; Save / Close (unsaved: Save-Discard-Cancel); Import from project... (menu of other projects) -> Save asks Overwrite "X" / Save to this project / Cancel; Reset to defaults (unsaved). App options apply + save at once |
| `headers/panel_dock.hpp`, `src/panel_dock.cpp` | 11d-1: `Panel` interface (Title, Update/Draw content, keyboard focus) + `PanelDock` (right edge under the tab bar): header with title (tabs when >1 panel), close x, resize grip on the inner edge, WantsInput / Update / Draw / WantedCursor |
| `headers/chart_tree_panel.hpp`, `src/chart_tree_panel.cpp` | 11d-1: Chart tree: objects in creation order (ids), nested by group (fold arrows), "(empty X)" names, lock marks; "Connectors" heading with "A -> B (label)" rows; filter box (flat list); click / Ctrl / Shift range / double-click = select + centre view (zoom kept); follows canvas selection (opens folded groups, scrolls) |
| `headers/font_picker.hpp`, `src/font_picker.cpp` | 11c-3: font popup: search box (type to filter), scrolling list (wheel / scrollbar drag / Up-Down-Enter), names in their own font (`kFontPickerLoadsPerFrame` new fonts per frame), separator + "Imported fonts" heading |
| `headers/text/rich_text.hpp`, `src/text/rich_text.cpp` | 11c-1: `CharStyle` (bold, italic, underline, strike, optional colour/size), `StyleRun` {start,end,style}, `FontFace`. `RichText::` Expand/Compress (per-char ↔ runs, default style dropped), StyleAt, Insert, Erase, Modify, All |
| `headers/text/text_layout.hpp`, `src/text/text_layout.cpp` | Word wrap, line height, section min heights, effective title height (0 for circles), RequiredHeight/RequiredDiameter/FitHeight (circles stay round), section rects, place text on screen (centred; Notes top-left), hit test. Measure function replaceable (tests). 11c-1: WrapSection (mixed sizes: line height = largest char), MeasureRange, NaturalSize, ScreenLine.segments/height, CaretX, DrawPlaced (faces, colours, underline/strike) |
| `headers/canvas/text_editor.hpp`, `src/canvas/text_editor.cpp` | `TextEditor`: editing one node section (caret, selection, keys, clipboard, session undo); Finish → one ReplaceNodes undo step |
| `ImportedFonts/readme.txt` | 11c-3: user fonts folder (replaces assets/fonts; no POST_BUILD copy any more) |
| `headers/document/command.hpp`, `src/document/command.cpp` | Undo commands: CreateNode, DeleteNodes (unused since 9a), SetRects, ReplaceNodes (text/divider/move/re-parent), Snapshot (whole chart before/after: connectors + delete), SetLocked, BinMove (new/delete/restore chart), TabOpen (close/reopen), Composite. Charts referenced by uid |
| `headers/constants/node_constants.hpp` | Node default/min size, round (Junction/Question) default/min diameter (`kDefaultRoundSize`/`kMinRoundSize`) + segments + ? badge, group default/min size, title bar, margin, breakout, drop highlight, outline, handle size/offset, lock mark, drag threshold, guide pull |
| `headers/document/hierarchy.hpp`, `src/document/hierarchy.cpp` | Group helpers: Children/Descendants/IsDescendant/Depth, InnerRect (margin + title), EncapsulateRect, Bounds, DeepestGroupAt/Containing, CommonParent, DrawOrder (one stack in list order; each group followed by its contents) |
| `headers/document/connector.hpp` | `Connector` {id, start/end `ConnectorEnd` (node + side + permille, or free point), heads, thickness (0 = global), colour}; `Side`, `ArrowHead` |
| `headers/constants/connector_constants.hpp` | Pivot spacing/radii/hover/press/snap, default thickness, stub, hit tolerance, end handle, arrowhead factors, routing (stub cells 2, clearance 10, bend penalty 40, search margin 400); kStub removed |
| `headers/canvas/connector_routing.hpp`, `src/canvas/connector_routing.cpp` | 9b-1 router: Dijkstra on an orthogonal grid (stub ends + obstacle edges + midpoints), bend penalty, never reverses; precomputed blocked points/steps |
| `headers/canvas/connector_geometry.hpp`, `src/canvas/connector_geometry.cpp` | Pivots, EndPoint (relative position kept on resize, snapped to pivot), routed Path (obstacles + per-connector cache, falls back to simple L/Z), Thickness, PathHit/PathTouches, CanConnect (parent/child rule) |
| `headers/canvas/alignment.hpp`, `src/canvas/alignment.cpp` | Alignment guides: `Align` (edges + centres, drag or resize edges) and `FindGuides` |
| `headers/canvas/node_editor.hpp`, `src/canvas/node_editor.cpp` | `NodeEditor` + `CanvasTool` (Select/Node/Junction/Question/Group): groups (draw/hit in DrawOrder, drag moves descendants, drop re-parent + highlight, strong snap breakout, resize keeps children, Ctrl+G, TEMP E/U, delete descendants, locked board = box select), real-shape hit test (circles), round resize, TEMP T change type, select/Shift/Ctrl, drag (snap + guides), 8 resize handles (respect text height), divider drag, double-click → edit request, box select, create, Del, Ctrl+A, TEMP L lock; draws nodes + divider + text/handles/guides/box in screen space |
| `headers/document/project.hpp`, `src/document/project.cpp` | `Project`: Create, Load, FixDuplicateUids, (folder scan + merge project.json + rewrite), ListProjects/ListCharts, NextChartName, Bin: MoveChartToBin (" (2)" suffix on clash), RestoreFromBin (" (Restored)" on clash), DeleteFromBin (permanent; removes empty Bin/) |
| `headers/document/workspace.hpp`, `src/document/workspace.cpp` | `Workspace` singleton: active project, open tabs, project-wide undo/redo (PushDone/Execute/Undo/Redo; failed steps dropped), recorded user actions (CloseTab, AddNewChart, OpenClosedChart, DeleteChart, RestoreFromBin), Raw* ops by chart uid for commands, DeleteFromBin (not recorded), autosave |
| `headers/text_input.hpp`, `src/text_input.cpp` | TEMP single-line text box (ASCII, backspace) until Phase 6 |
| `headers/tab_bar.hpp`, `src/tab_bar.cpp` | Tab bar (immediate mode): tabs, x close, right-click tab, + (opens menu), TEMP Back to Start |
| `third_party/nlohmann/` | `json.hpp` single header, v3.12.0 (verified) |
| `Projects/` | Dev save location for projects/charts |

Subfolders: `headers/constants/`, `headers/scenes/` + `src/scenes/`, `headers/canvas/` + `src/canvas/`, `headers/document/` + `src/document/`. Include paths are relative to `headers/` (e.g. `#include "scenes/scene.hpp"`).

## Save format (confirmed 2026-11-23)
- JSON, so Claude can read/edit/create charts for visual communication. Binary dropped.
- Chart files live in `Projects/<ProjectName>/` in the repo directory (dev phase). See Window management → Project.
- Structure: lists of nodes, groups, arrows with stable IDs; references by ID; plain values for positions/sizes/labels.
- `#include <nlohmann/json.hpp>` (CMake adds `third_party/` as SYSTEM include).

## Product (confirmed 2026-11-23)
- Personal, free flow chart app for planning software/games. Limited features, only what Ozgur uses.
- **Node**: main element, holds written notes. **Arrows** connect nodes to show flow.
- **Group**: special node acting as a board behind nodes. Always drawn behind all normal nodes.
  - Children: nodes and/or groups (nesting allowed). Each object has at most ONE parent group.
  - Created over objects → tries to adopt them as children.
  - Drag object(s) onto a group → group highlights → drop joins. No prompt (deliberate action).
  - CHANGED 2026-11-25: dragged out = out. On drop, an object's group = the group under the mouse (deepest), or none on empty canvas. Strong snap at the edge still resists (~30 px breakout); while it holds the object inside, it stays a member. Objects already sitting outside from before stay children until moved.
  - Detach without moving: right-click → "Remove from group" (TEMP key U).
  - Moving a group moves its children. Resize min = rectangle covering its children.
  - Child dragged onto another group → re-parents to the new group. Its arrows stay connected.
  - Resize min only counts children currently inside the boundary.
  - "Encapsulate" option: group grows/shrinks to fit all children with a reasonable margin.
  - Creation: touching (overlap) is enough to be adopted; group then resizes so all children are inside.
  - Draw order: child group ALWAYS in front of its parent. Arrange options: child can't go behind its parent; forward unlimited.
  - Groups have titles and can be connected by arrows (groups = systems; connect to build bigger systems).
  - Groups NEVER go in front of normal nodes; arranging only reorders among groups.
- **Pivots (nodes AND groups)**: arrows attach only at fixed pivot points (on create and on drag).
  - 4 edge-centre pivots = the default easy handles.
  - Each edge: 3 main pivots (both corners + centre) plus sub-pivots every N px between them (N ≈ 8–10, constant).
  - Resizing adds/removes sub-pivots; corners + centre always stay.
  - Sub-pivot spacing is ALWAYS the same constant, regardless of grid/snap. (Tip: grid size a multiple of pivot spacing keeps them aligned.)
  - Pivots hidden normally. Shown (all of them) when a dragged arrow end enters the object's collision bounds (larger than its visual bounds). Main pivots drawn larger than sub-pivots.
- RENAMED (2026-11-26): the plain circle node is now **Junction** (`NodeShape::Junction`, JSON `"junction"`; old `"circle"` still loads). Question keeps its name. "Round" helpers (`IsRound`, round sizes) cover both. Older text below may still say "circle" for Junction.
- **Node shapes**: rectangle = single-directional node; circle = multi-directional node (usage convention; both can connect in any direction).
  - Circle pivots: ONLY the 4 main pivots (top/right/bottom/left). No sub-pivots for now — test and revisit.
  - Two circle variants, same node underneath:
    - **Multi-directional Node**: plain circle.
    - **Question Node**: first 2 arrows created from it get default labels YES then NO. Labels are editable; arrows are normal connectors.
    - If YES arrow is deleted (NO remains), next new arrow gets YES; and vice versa. Once both exist, further arrows are unlabelled.

## Connectors (arrows)
- Hover a node/group → its pivots show. Press on a pivot and drag → creates a connector.
- Release on empty canvas → end stays where the mouse was (free end).
- Release inside another node/group's bounds → snaps to that object's nearest pivot.
- Lines follow grid snap and route orthogonally (up/down/left/right), bending around other nodes.
- Moving a node: its connectors follow, keep their pivot positions and stay connected.
- Routing avoids normal nodes only. Exception: connectors starting from a group also avoid other groups, but ignore (pass through) the group's own parents.
- A group can NEVER connect to its own parent. It connects to sibling groups, or groups outside its parent (at any nesting level).
- Orthogonal routing is the ONLY style for now. Keep the code open for new styles later (style interface/enum, not hard-wired).
- Release on empty canvas → popup with node types; picking one creates the node there and connects the connector to it.
- Both connector ends can be moved, attached, re-attached, or detached.
- Popup dismissed → connector stays, free end where the mouse was released.
- Connector labels: multiple per connector, placed anywhere along it; dragging a label slides it along the connector's path.
  - Position along path stored as INTEGER permille (0–1000 of path length). Decided; review as we go.
  - Creation: double-click on path (see Review decisions).
- RULE: any node/group can connect to any other, anywhere, EXCEPT across a parent↔child relationship (parents only group children, never connect to them; applies to ALL descendants — confirmed).
- Snapping is by which pivot the mouse reaches, NOT by relationship priority:
  - Collision bounds (larger than visual) only reveal pivots / activate collisions.
  - Snap happens only when the mouse is within a pivot's own snap area. Pivots sit on the outer edge of nodes/groups.
  - Snap releases as soon as the mouse leaves a pivot's area (so it can move on into a group and find children's pivots).
- Groups have an internal margin, ENFORCED, so a child's outer edge never touches the group's edge — keeps group pivots and child pivots apart.
  - Minimum margin is a dev constant. May become runtime-editable later, but the minimum always applies.
- Nodes and groups both have minimum sizes (constants).

## Hover / focus behaviour
- Node/group hovered (larger collision bounds) → shows connector-creation pivots.
- Connector hovered → shows its **segment movers** and **end movers**.
  - A path is made of straight segments (e.g. Z = horizontal, vertical, horizontal).
  - Horizontal segment moves only vertically; vertical segment moves only horizontally (neighbouring segments stretch to stay joined). Grid snap applies.
  - Moving a segment ignores other objects — it simply draws over them (no re-route).
  - Only end points change the path (auto-route around nodes).
  - End movers: ends move freely; snap to a pivot when inside its bounds.
  - End point moves (or its node moves) → full re-route, discarding manual segment edits. Segment moves are micro adjustments only.
  - Connectors ALWAYS draw over nodes and groups.
  - Line thickness changeable at runtime, with a minimum (constant). Global default for all connectors + each connector can override its own.
  - Ends can be re-attached to another pivot on the same object, or to another node/group (parent↔child rule still applies).
  - Collision: do NOT use raylib line collision (inaccurate — tested by Ozgur). Plan: each orthogonal segment = integer axis-aligned rect (thickness + hover tolerance).
  - First/last segments CAN be moved. Ends always stay attached (only moving the end point detaches). If moving the segment would pull it off the pivot, an extra L is inserted: a short stub from the pivot + a connecting perpendicular segment. Same on all sides.

## Node focus behaviour
- Click + hold → drag the node.
- Click + release → node focused: shows resize handles slightly outside the visual box (4 edges + 4 corners).
- Circle nodes resize uniformly (stays a circle).
- Resize snaps to grid and respects min size.
- **Alignment guides**: while dragging, if the node's edges line up with another node's edges, show a guide line (on top of grid snap). Edges AND centres. While dragging AND resizing. Guides also PULL the node into alignment (pull distance = constant).
- Groups behave the same (almost identical to nodes apart from their group purpose).
- Double-click → text editing.
- Click empty canvas → unfocus.
- Drag a box from empty canvas → multi-select (for moving or deleting several at once).
  - Box selects by touch (any overlap).
  - Dragging a selection moves everything selected. Connectors ALWAYS stay connected — ends only detach when the user deliberately drags an end off.
  - Finishing a box selection REPLACES the current selection (previously focused objects lose focus unless inside the box). No Shift+box add for now — box always makes a new selection.
- **Lock** option on nodes and groups: locked = no dragging, no resizing, not picked by box selection.
  - Pressing on a locked group's background acts like canvas → starts box selection (how to box-select inside a group).
  - Locked: text NOT editable; connector behaviour stays active (pivots, attach, create).
  - Locked objects CANNOT be deleted — unlock first.

## Text
- SUPERSEDED 2026-11-25: nodes have ONE text area (body); only groups have a title (see "Design change" above). Double-click edits it.
- Group titles are multi-line; the line under a group's title bar can be dragged to resize it.
- Min size of title and body = size of their text. Empty section min = one line at font size 6 (constant).
- Keys: Enter = finish, Ctrl+Enter = new line, Esc = finish.
- Text wraps; alignment options left/right/centre/top/bottom.
- Text grows → node grows automatically (rects and circles).
- Circles: text sits in an invisible rectangle (not wrapped to the curve) and may extend past the visible circle; as text rect grows, circle grows.
- Font size: global default in main toolbar; each title/body can override its own size.
  - Toolbar size applied with objects selected → all their texts take that size; bold/italic etc. are kept.
- Text styling (bold, italic) exists. Needs font files per style (regular/bold/italic/bold-italic) — raylib default font has none.
- Styling applies to whatever is selected: whole section if the section is selected, or selected characters only (rich text — style runs per character range).
- One font family for now with regular/bold/italic. Structure as a font registry (family → styles) so more fonts can be added later.
- Fonts: use Windows system fonts by default (`C:\Windows\Fonts\`). Default candidate: Segoe UI (segoeui/segoeuib/segoeuii/segoeuiz.ttf). Paths in a constants header.
- `fonts/` directory next to the exe: empty except `readme.txt` (CMake copies it). Readme says: system fonts used by default; any fonts added here are loaded at every startup and offered alongside system fonts.
- Default font: Segoe UI (ships with Windows). Confirmed.
- User-added fonts: naming rule ENFORCED — `Family-Regular.ttf`, `Family-Bold.ttf`, `Family-Italic.ttf` (+ `Family-BoldItalic.ttf`?). Rule written in readme.txt.
- Font picker: short curated list of common Windows fonts (e.g. Segoe UI, Arial, Calibri, Consolas — list in constants) + fonts from `fonts/`. Style (bold/italic) is the main use, not font variety.
- BoldItalic used when the font provides it (Segoe UI does); optional for user fonts.

## Colours & extra objects
- Defaults: nodes, circles, groups = white background + black outline. Text black. Canvas white. (All colours = constants.)
- Per object: background, outline and text colour editable.
- **Text object**: created from toolbar + click on canvas. No connectors, no outline, no background (assumed). Can be drawn freely over any object. For notes. Has style/colour/size.
- **Note object**: yellow background + black outline by default, colours editable.
- Multi-select (box select or modifier+click) → edits (text size, text colour, background, outline) apply to all selected equally.
- Note: sticky note — body text only (rich text per character), NO connectors, can belong to a group.
- Text object: NO connectors, can belong to a group.
- Objects created inside a group become its children.
- Text colour: whole section or selected characters (same as bold/italic).
- Selection: Shift+click = add, Ctrl+click = toggle.
- Draw order: Text objects follow normal ordering like nodes (bring forward/back). Note objects are ALWAYS on top, above connectors too. Groups always behind all non-group objects. Connectors always draw over nodes/groups.

## Toolbar contents (2026-11-24)
- **Canvas toolbar**: [mouse controls: Select, Pan, Zoom — fallback buttons; these are normally done with the mouse directly] | separator line (horizontal/vertical by placement) | [creation: Node, Multi-dir Node, Question Node, Group, Text, Note]. Each button has a 1–2 word caption underneath.
- **Style toolbar**: font, size, bold, italic, text colour, background colour, outline colour, alignment, connector thickness, grid snap on/off + size, lock.
- **Top menu**: File (New Project, New Chart, Open Project, Open Chart, Save As = copy of chart under new name in same project, Settings…, Exit) — Settings opens as a popup window. Edit (Undo, Redo, Cut, Copy, Paste, Delete, Select All, arrange forward/back).

## Canvas navigation (mouse)
- Left drag on empty canvas → selection box.
- Left click+release on empty canvas → unfocus/deselect only (no camera movement).
- Right drag (on empty canvas OR on an object) → pan camera.
- Right click+release on an object → options menu.
- Right click+release on empty canvas → canvas menu (start: Paste, create node here; grow as we go).
- Mouse wheel → zoom toward the mouse cursor. Zoom step/min/max are constants (ballpark values, Ozgur tunes).

## UI layout
- Top menu bar: File, Edit (Settings lives under File).
- Style toolbar: separate, horizontal, directly below the top bar (font, size, bold/italic, line thickness, snap...).
- Canvas editing toolbar (node types etc.) — default left edge.
- Both canvas toolbar and style toolbar are dockable to any edge (top/bottom/left/right) by dragging their grip ("margin bar"): grip on the LEFT end when horizontal, on the TOP end when vertical. If on the same edge they sit next to each other.
- Top menu bar is ALWAYS fixed at the top.
- Toolbar layout remembered between runs (plan: `settings.json` next to the exe). Option to reset layout to default.

## Constants rule
- ALL tunable values (sizes, spacing, margins, colours, window size, FPS, etc.) go in `headers/constants/`. FPS = 60.
- Few headers, named by intent, grouped by usage (e.g. `pivot_constants.hpp`, `grid_constants.hpp`). Ozgur edits these to tweak features.
- **Canvas**: light grid drawn as the base of the viewport, showing snap bounds. Snapping on by default, can be turned off; snap size (px) set in toolbar.

## Review decisions (2026-11-24) — these supersede older notes
- **Status bar** (bottom): zoom %, mouse grid position, snap on/off, selection count, file name + saved state. Build it scalable (easy to add/remove items).
- **Start screen**: New Project / Open Project / Open Chart. New creates files first, so autosave always has a file.
- **Autosave** on every action. No unsaved-changes prompts needed.
- **Undo/redo (decided 2026-11-25):**
  - ONE project-wide history in time order (chart edits tagged with their chart + tab/chart actions). Ctrl+Z undoes the most recent action anywhere; if it belongs to another chart, that chart's tab is activated (reopened if needed) first.
  - History lives until the project changes or the app closes (survives closing/reopening tabs). Unlimited.
  - Keys: Ctrl+Z undo, Ctrl+Y redo.
  - NOT in history: camera pan/zoom, switching tabs.
  - A whole drag / resize = ONE step.
  - Tab/chart actions in history: Close tab (undo = reopen), Delete chart → Bin (undo = restore from Bin), New Chart (undo = move it to the Bin — even if empty; corrected by Ozgur 2026-11-25), Reopen closed chart (undo = close), Restore from Bin (undo = back to Bin).
  - Rule: anything that goes to the Bin can be undone back. Permanent delete from the Bin is the ONLY non-undoable action. If a chart's Bin file was permanently deleted, earlier steps that need it can no longer be undone (they are skipped/dropped then).
- **Save location (dev phase)**: `Projects/` in the repo directory (survives deleting build/, Claude can always read it). Path passed to the app via a CMake compile definition. Later: moves to the installed app location.
  - File extension: `.json` (easy to read and edit by hand).
- **Deleting**:
  - Only what is selected is deleted. Deleting a node does not delete its connectors (they must be deleted separately).
  - **Connector ownership = its START end.** A connector belongs to the object/group its start is attached to.
  - Deleting a group deletes ALL its descendants (nodes, circles, text, notes, child groups), its INTERNAL connectors, AND connectors whose START is inside it (outgoing). Incoming connectors (start outside, end inside) are kept with a free end.
  - A connector touched by the selection box and deleted is deleted as a whole.
  - Deleted node/group → its connectors' ends become FREE ends at the same spot; can be re-attached later (each end separately).
  - Internal connector of group G = BOTH ends attached somewhere inside G's descendants (any depth), even if the drawn line goes outside G. Deleting G deletes it.
  - Sibling example: connector A-child → B-child; deleting A keeps it (other end still in B).
  - Example: start in A, end in B (outside A) → deleting A DELETES the connector.
- **Copying a group**: copies all children as-is + internal connectors + connectors going from inside to outside. NOT connectors coming in from outside.
  - Copied outgoing connectors: their outside end is FREE (not attached); re-attach manually.
- **Paste**: pasted objects stay selected so they can be moved straight away.
  - Keyboard shortcut (Ctrl+V) → pasted centred on the screen centre.
  - Canvas right-click menu → Paste → centred on the right-clicked point.
- **Arrowheads**: changeable at both ends. Default start = small circle, end = arrow. TODO: discuss later how the arrow is drawn/displayed and other head types. Connector colour is ONE colour for path + both ends.
- **Connector labels**: double-click on the path creates a label at that spot. Min size fits ~6 characters; grows like normal text. Same style/alignment controls as normal text.
- **Click+release on a pivot** → creates a new node of the SAME TYPE in that direction, at DEFAULT size and default style (not copied from source). Gap = default node size in that direction (e.g. default 100×50: right → 100 px gap, down → 50 px gap). A connector from source → new node is created (owned by source). Gap distances are their own constants, initially equal to the default node size (Ozgur tunes).
- **Question → other type**: YES/NO become normal editable labels. All connector labels are normal labels; Question only creates the YES/NO defaults.
- **Note objects** = top-most layer, above connectors too.
- **Text editing** only via double-click (title or body). Placing a node does NOT start editing.
- **Change type** via right-click: rect ↔ circle (↔ Question). Existing connectors move to visually appropriate sides.
- **Right-click menu (object)**: Delete, Lock, Remove from group, Encapsulate (groups), Bring forward / Send back, Change type. Scalable.
- **Shortcuts**: Del, Ctrl+Z/Y, Ctrl+C/X/V, Ctrl+A, Ctrl+S; Ctrl+B / Ctrl+I while editing text.
- **Canvas** is unlimited in size.

## Window management (2026-11-24)
- Normal Windows windowed app: resizable + maximise, NO fullscreen. Opens MAXIMISED by default. (Current AppWindow "monitor minus margin" must change.)
- Popups (Settings, menus, dialogs) are in-app panels drawn inside the main window. Projects/charts are picked from IN-APP lists (decided Phase 3), so no Win32 file dialogs are used for now.
- Multiple charts: TABS in one window, several charts open in one app run.
  - Groups/systems exist only within one chart. Charts are NOT linked to each other (only conceptually, same dev project). Copy/paste between charts allowed, no links.
  - "Project" concept (confirmed 2026-11-24):
    - Project = folder; main dir `Projects/` (renamed by Ozgur). Contains `project.json` (name, chart list, open tabs, active tab) + one `.json` per chart.
    - Charts may be deleted manually from the folder: on load the app checks what exists, skips missing (next available tab), updates `project.json`. None left → empty project.
    - EVERY chart belongs to a project — no standalone charts. A chart can be opened on its own (just that chart), edited and saved; new charts created then are added to that chart's project.
    - Each chart remembers camera position + zoom.
    - ONE active project per app run. A chart from ANOTHER project can be opened as a foreign tab: tab name shows `Project/Chart` (e.g. `Game1/Gameplay`) and the tab title bar has a different colour. It saves to its own project. New charts always go to the active project.
    - **Tabs = a view of the project (decided 2026-11-24):** × only removes the tab (chart stays in the project). + opens a menu: **New Chart**, then the project's CLOSED charts to reopen, then **Bin (N)…** at the bottom (only if the Bin has charts). + and × are opposites.
      - Single-chart mode (Open Chart): the + menu still lists the project's closed charts; remembered tabs are not changed.
    - **Deleting a chart** is a separate, deliberate action: right-click a TAB → "Delete chart…" → confirm → file moves to `<project>/Bin/` (ignored by the chart scan). Name clash inside Bin → numeric suffix. Deleting the active tab activates a neighbour tab.
      - Right-click on the tab bar opens the tab menu; it does NOT pan (panning is canvas-only).
      - Chart deletion IS undoable (changed 2026-11-25) — see "Undo/redo" below.
      - Foreign tab (other project, Phase 11): its chart goes to ITS OWN project's Bin.
    - **Recycle bin window** (same window from both entry points):
      - On project load, if Bin has charts: shown automatically. Bin empty → no popup, project opens straight away.
      - While working: + menu → "Bin (N)…".
      - Lists binned charts with tick boxes + a "Select all" row. Buttons: Restore selected / Delete selected (PERMANENT) / Continue (close). Both actions work on the ticked charts (changed 2026-11-24: per-item permanent delete replaces "Empty Bin"; empty bin = Select all + Delete selected).
      - Restore name clash → `Name (Restored)`.
      - Delete selected asks for confirmation, says it is a PERMANENT delete, and deletes the files directly (NOT to the Windows Recycle Bin). Bin/ folder removed when empty.
    - FOLDER CONTENTS DECIDE which charts exist (not project.json). On load: missing files dropped, manually ADDED `.json` charts picked up; project.json updated. project.json only stores order + tab state (+ name).

## Phase 9 plan — Connectors (decided 2026-11-25)
- SPLIT: **9a basics** (below) then **9b**: routing AROUND nodes, segment movers (+ extra-L rule), labels, YES/NO, release-on-empty popup, pivot-click creates node.
- 9a:
  - Pivots: rect/group edges = corners + centres (main, drawn bigger) + sub-pivots every 10 px (constant). Circles: 4 main only. Shown when hovering an object (slightly larger collision bounds) or while dragging a connector end near it.
  - Create: press on a pivot + drag; release on a pivot of an object → attached (snaps); elsewhere → free end. Parent↔child (any depth) never connect. Same object allowed (other pivot).
  - Select by clicking the line (segment hit rects, NOT raylib line collision); selected/hovered connector shows end handles; drag an end to move / re-attach / detach. Del deletes selected connectors. Box select (touch) includes connectors.
  - Ends follow when nodes/groups move. On RESIZE an attached end keeps its relative position along that edge, snapped to the nearest pivot.
  - Path (9a): simple orthogonal — short stub out of the pivot's side, then L / Z shape to the other end. No obstacle avoidance yet.
  - Look: default 2 px, black (constants). Arrowheads: start = small FILLED CIRCLE, end = FILLED TRIANGLE, sized in proportion to thickness. Drawn over nodes/groups.
  - Delete rules: node deleted → its connectors stay, ends become free. Group deleted → connectors starting inside it (or on it) are deleted, incoming ones keep a free end. Ownership = start end.
  - Undo for all of it; saved in the chart JSON.

## Design change 2026-11-25 — nodes have NO title
- Rect / circle / question nodes: ONE text area (the body). No title, no divider. Double-click anywhere edits it.
- Only GROUPS have a title (title bar) — its divider can still be dragged. Group title bar has a light grey fill (`kGroupTitleFill`); board white.
- Telling types apart: rect = plain box, circle = round, question = round + "?", group = board with grey header.
- Old charts: a node's title is merged into the top of its body on load (title + newline + body).
- Group boards draw their own LIGHTER grid (solid colours `kGroupGridMinorLine/MajorLine`, not alpha): lines on the same world positions as the canvas grid, but main lines counted LOCALLY from the first line inside the board. Not under the grey header.
- OPEN for Phase 11: should the colour picker offer alpha/opacity? (asked 2026-11-25, not answered yet)

## Phase 8 plan — Groups (decided 2026-11-25)
- A group = an object with shape `group`: TITLE BAR ONLY (title text, no body), the rest is the board. White fill + black outline (as agreed for all objects).
- Every object gets `parent` (group id, 0 = none). Children are found by parent id.
- Draw order: all groups first (parents before children = child groups in front), then nodes. Hit test: nodes first, then deepest group.
- Create: (a) **Group** tool → drag a rectangle (or click = default 300×200). Parent of the new group = deepest group fully containing it. Objects it touches (with that same parent) are adopted; then it encapsulates them. (b) **Ctrl+G** wraps the selection (parent = lowest common group).
- Objects created by clicking inside a group become its children.
- Drag onto a group: deepest group under the mouse highlights; drop = re-parent (incl. groups into groups; never into itself/descendants). Dropping on empty canvas = leaves its group (changed 2026-11-25). Out of a nested group but inside the outer one = child of the outer group.
- Moving a group moves all descendants. Strong snap: a child stops at its parent's inner edge (margin + title bar); dragging ~30 px further (constant) breaks out — dropped outside, it leaves the group.
- Resize min = children inside + margin (+ title bar). TEMP keys: **E** = Encapsulate, **U** = Remove from group (goes to grandparent / top level). **L** lock, **Del** deletes group + all descendants. **T** does not apply to groups.
- Defaults (constants): group 300×200, inner margin 20, title bar 28.
- Undo: create (+adopt) as one step; re-parent/encapsulate/remove as one step each; delete restores everything.

## Phase 7 plan — Circle nodes (decided 2026-11-25)
- Shapes: `rect`, `circle` (Multi-directional), `question` (Question Node = circle + small "?" mark to tell it apart). YES/NO labels arrive with connectors (Phase 9).
- Circles have ONE text area (the body). No title, no divider.
- Text area = the full square the circle covers (diameter × diameter, minus padding) — text may extend past the curved edge. Circle grows when text needs more height. (Try this first, revisit.)
- Size: default 100 px diameter, min 40 (constants). Always round: every handle resizes uniformly.
- Hit test uses the real circle; box select / snap / alignment use its bounding square.
- TEMP key **T**: cycles Rect → Circle → Question → Rect for the selected node(s). Rect → circle DROPS the title (body kept); circle → rect: body kept, title empty. Undoable.
- Temp toolbar gets **Circle** and **Question** tools.

## Phase 6 decisions (2026-11-25)
- Split into 6a (basics) and 6b (rich text) — see build order.
- Characters: English / printable ASCII only (fonts load ASCII glyphs).
- Text stays SHARP at every zoom: fonts rendered at the on-screen pixel size (cached per size); tiny text (very zoomed out) drawn as a simple placeholder line.

## Phase 4+5 plan (Claude's choices, Ozgur: "do what you think is best", 2026-11-25)
- **Chart JSON objects**: `objects: [{ "id": int, "type": "node", "shape": "rect", "x","y","w","h": int, "locked": bool }]` + chart-level `"nextId"`. IDs unique per chart, never reused. Draw order = array order (creation order).
- **Look**: white fill, black outline (2 px, constant). Hover: light highlight. Selected: blue outline + 8 square resize handles (4 corners + 4 edges) slightly outside the box. Locked: grey outline + small lock mark; no handles.
- **Defaults (constants)**: node 160×80, min 40×40, handle size 8, handle offset 4.
- **Temp canvas toolbar** (fixed, left, vertical; replaced in Phase 11): Select, Node — each with a 1–2 word caption. Pick Node, click canvas → node centred on the click (snapped), tool returns to Select. Esc returns to Select.
- **Mouse**: click+hold on node = drag (all selected move together); click+release = select; Shift+click add; Ctrl+click toggle; left drag on empty canvas = box select (touch, replaces selection); click empty = deselect. Locked: can be clicked/selected (so it can be unlocked) but not dragged/resized, and NOT picked by box select.
- **Snap**: drag moves by grid steps (node top-left snaps); resize edges snap; min size enforced.
- **Alignment guides**: included — edges + centres vs other nodes, while dragging AND resizing, pull within a constant distance, guide line drawn.
- **Keys**: Del = delete selected (skips locked), Ctrl+Z / Ctrl+Y, Ctrl+A = select all, TEMP **L** = lock/unlock selected (right-click menu comes in Phase 11).
- **Undo commands**: CreateNode, DeleteNodes, MoveNodes (one per drag), ResizeNode (one per resize), SetLocked; tab/chart: NewChart, CloseTab, ReopenChart, DeleteChart (→Bin), RestoreFromBin.
- **Status bar**: + selection count.
- Nodes have NO text yet (Phase 6).

## Build order (approved 2026-11-24)
Each phase ends with something runnable that Ozgur tests.
1. **Foundation** — `headers/constants/`, move window values there; window opens maximised, resizable, no fullscreen; integer types (`Vec2i`, `Recti`); scene switching (Start / Editor).
2. **Canvas** — camera pan (right drag) + zoom to cursor, infinite grid, snap helper, basic status bar (zoom, mouse pos, snap).
   - Added: zoom menu from status bar zoom item — presets 10/50/100/200/400 % (constant), default shown as "100% (Default)", zooms around screen centre. Touchpad pan: NOT needed (right-drag works).
   - Agreed: thin lines; grid 20 px; MAIN line every 5 cells; minor lines hidden when zoomed out too far (Claude's choice, constant); TEMP key **G** toggles snap (shown in status bar).
3. **Projects + saving** — data model with stable IDs, Document (chart + camera + undo + path), Project (folder scan + project.json), JSON save/load, Start screen (New Project / Open Project / Open Chart, in-app lists), `Projects/`, autosave, basic tabs.
3b. **Tabs + Bin** — + menu (New Chart / reopen closed charts / Bin…), tab right-click → Delete chart… → `Bin/`, Bin window (tick to restore or permanently delete, Select all), Bin popup on project load.
4+5. **Undo/redo + Rect node basics (MERGED 2026-11-25)** — project-wide command history (incl. tab/chart actions) + rect nodes: create, select, drag, resize handles, min size, snap, delete, box select, Shift/Ctrl click, lock. Simple fixed left toolbar to create.
6a. **Text basics** — Segoe UI (system font), `fonts/` folder + readme next to exe, title + body per node, double-click editing (caret, mouse/Shift+arrow selection, Home/End, Backspace/Delete, Ctrl+C/X/V/A inside text), Enter/Esc finish, Ctrl+Enter newline, wrap, auto-grow, draggable title/body divider, min sizes from text, undo (one edit session = one step).
6b. **Rich text** — per-character bold/italic/colour/size, Ctrl+B/I, alignment options, font picker + scanning `fonts/`. MOVED: built together with Phase 11 (style toolbar).
7. **Circle nodes** — Multi-directional + Question, change type.
8. **Groups** — parenting, draw order, margin, adopt on create/drop, re-parent, encapsulate, remove from group.
9a. **Connectors basics** — pivots, create/attach/free ends, end movers, simple orthogonal path, arrowheads, select/delete, ownership/delete rules, undo, save.
9b. **Connectors advanced** — routing around nodes, segment movers, labels, YES/NO, end popup, pivot-click node.
10. **Text & Note objects**.
11. **Full UI** (design + build, decided 2026-11-26), in steps, each discussed then built:
    - 11a top menu (File/Edit/Arrange) + right-click menus (object / canvas) — replace TEMP keys (T, L, E, U).
    - 11b style toolbar + colour picker (fill/outline/text colour, outline width, connector colour/thickness; multi-select; alpha question).
    - 11c rich text (old 6b): per-character bold/italic/colour/size, alignment, font picker + `fonts/` scan.
      DECIDED 2026-11-26: split 11c-1 (per-character bold/italic/underline/strikethrough/colour/size, Ctrl+B/I/U, B I U S buttons) → 11c-2 (alignment H+V per text area; Notes default top-left) → 11c-3 (font picker + fonts/ scan). Underline + strikethrough ADDED. Font = per whole text area (not per character). Copy/paste inside text = plain text.
    - 11d panel system (dockable) + NODE TREE panel first, then dockable toolbars, Settings window + `settings.json`, full status bar.
    - 11a DESIGN (agreed 2026-11-26, mockup shown):
      - Menu bar (always top, above tabs): File (New project… · Open project… | New chart · Reopen chart ▸ · Save as copy… | Save Ctrl+S · Bin… | Close project · Settings… [greyed till 11d] · Exit), Edit (Undo Ctrl+Z · Redo Ctrl+Y | Cut/Copy/Paste [greyed till 12] | Delete Del · Select all Ctrl+A), Arrange (Group Ctrl+G · Ungroup (keep contents) · Remove from group | Change type ▸ · Lock/Unlock Ctrl+L | Bring forward Ctrl+] / Send backward Ctrl+[ [greyed till 12]), View (Zoom in/out/100% · Zoom to fit all F · Snap to grid G ✓).
      - Right-click: object (Edit text · Change type ▸ · Lock/Unlock · Group selection/Ungroup/Remove from group · Delete), connector (Add label · Delete), label (Edit · Delete), canvas (Add here ▸ Rect/Junction/Question/Text/Note · Select all · Zoom to fit · Paste [greyed]).
      - TEMP keys T, L, E, U removed (menus replace them). New shortcuts Ctrl+S, Ctrl+L, F.
      - Not-yet-working items shown GREYED (menus keep their shape).
      - Picking a build tool from the toolbar CLEARS the selection (settles the open point).
      - Look: white panel, 1 px border, Segoe UI 13 px, shortcuts right-aligned grey, separators, one blue accent for hover/open menu, submenus open to the side (▸). All in constants.
12. **Clipboard & arrange** — copy/cut/paste rules, bring forward/back, remaining shortcuts.

## Status
- [x] Ground build: CMake, presets, raylib link, AppWindow, empty main loop.
- [x] Verified building/running on Windows (window opens).
- [x] Phase 1 Foundation: built and verified on Windows by Ozgur (2026-11-24).
- [x] Phase 2 Canvas: grid/pan/zoom/status bar/zoom menu (+ "(Default)" label) verified on Windows by Ozgur.
- [x] Phase 3 Projects + saving: verified on Windows by Ozgur (all 5 checks OK).
- [x] Phase 3b Tabs + Bin: verified on Windows by Ozgur.
- [x] Phase 3b tweak: Bin per-item permanent delete (Delete selected + Select all) — verified on Windows.
- [x] Phase 4+5 Undo/redo + rect nodes: verified on Windows by Ozgur (create, delete, move, resize, box select, undo, close/open chart). uid-fix for copied charts built (not tested by Ozgur; Linux tests pass).
- [x] Phase 6a Text basics: verified on Windows by Ozgur (2026-11-25).
- [x] Phase 7 Circle nodes: verified on Windows by Ozgur (2026-11-25).
- [x] Phase 8 Groups: verified on Windows by Ozgur (2026-11-25), incl. dragged out = out.
- [x] Design change: nodes without titles + grey group header — verified by Ozgur.
- [~] Group board grid — REDONE 2026-12-04 as faint DOTS where the grid lines cross (kGroupDotSize 2, kGroupMajorDotSize 3 where two main lines cross; kGroupGridDot / kGroupGridMajorDot). Same spacing rules as before. Awaiting Windows test.
- [~] Phase 9a Connectors basics: built; compile + 11-step simulated test pass (create + snap, follow moves, select line, free end, re-attach, delete node → free end, undo, incoming into group, group→own child blocked, delete group rules, reload). Awaiting Windows test.
- [~] Phase 10 Text & Note objects: built 2026-11-26; tests pass. Awaiting Windows test.
  - New shapes `NodeShape::Text` / `Note` (JSON "text"/"note"), `IsAnnotation()`. Toolbar: Text, Note (Ctrl keeps the tool as usual).
  - Both start in EDIT MODE when placed. Empty = grey placeholder "Text" / "Note" (`kTextPlaceholder`/`kNotePlaceholder`, colour `kEmptyTextHint`), drawn only, never stored; empty objects are NOT deleted.
  - Text: no fill/outline; dashed outline when hovered/selected/locked; always exactly the size of its text (grows/shrinks, no wrapping, Ctrl+Enter lines; `TextLayout::TextObjectSize`); no resize handles.
  - Note: `kNoteFill` yellow + `kNoteOutline`, default `kDefaultNoteWidth/Height` 160×160, wraps, resizable, grows taller with text. Text starts TOP-LEFT (padding `kSectionPadding`); everything else stays centred. Phase 11: alignment becomes a style option, top-left = Note default. ALWAYS drawn on top (after connectors) and wins clicks over connectors / labels / pivots.
  - Neither has pivots/connectors; connector ends pass over them (snap to the object underneath); routing ignores them (decided "for now"). Release-popup also opens over them. T (type cycle) skips them. Both can belong to a group.
  - Group default title: "Group" (`kDefaultGroupTitle`), real editable text. Existing groups unchanged.
- [x] Phase 11b Style toolbar + colour picker: verified on Windows by Ozgur (2026-11-26), incl. Show group grid + separator width. Built 2026-11-26; tests pass (styles apply/mixed/undo, Text has no shape style, group header follow/custom/reset, connector colour+thickness, JSON round trip, toolbar → picker → colour). Awaiting Windows test.
  - `Node::style` (NodeStyle: optional fill / outline / text / header colours + outlineWidth) — only changed values stored; JSON "style": {fill,outline,text,header:[r,g,b,a], outlineWidth}. Label: optional `textColour` (JSON "color"). Text size = section fontSize (groups: title, others: body; labels: their fontSize).
  - NO "no fill": a fill is always set. Colours RGBA, alpha 255 for now, drawing respects alpha (open for opacity experiments).
  - Group header: follows the body (fill × `kHeaderShadePercent` 88%; default grey when no custom fill). Header control appears when groups are selected. New fill on groups with a custom header → dialog with previews (New body · Header now · Header if Yes), Yes / No / Cancel; Yes = header follows again.
  - Outline width now scales with zoom (like connectors). Style changes skip locked objects. One undo step per change. New objects use the constants (copies in Phase 12 will keep style).
  - Snap + grid size stay in the status bar / View menu (not on the style bar).
- [x] Phase 11a Menus: verified on Windows by Ozgur (2026-11-26), incl. Chart menu, Start-screen fix and status bar messages.
  - Menu bar (File/Edit/Arrange/View) above the tabs; right-click menus for object / connector / label / canvas (right press+release within `kRightClickMaxMovePx` = click, else pan). Target under the mouse gets selected first.
  - New/Open project and Close project → Start screen (which has New/Open). Save as copy → "<name> copy" (numbered), new uid, opens in a new tab, undo → Bin. Save Ctrl+S. Exit → `AppWindow::RequestClose`. Zoom in/out (`kZoomMenuStepPercent`), 100%, Zoom to fit all F (`kZoomFitMarginPx`), Snap G ✓.
  - Arrange also has "Fit group to contents" (the old TEMP E). TEMP keys T/L/E/U REMOVED; Ctrl+L = lock. Actions live in NodeEditor (`Action*`), shared by menus + shortcuts.
  - Picking a build tool clears the selection. Greyed: Settings (11d), Cut/Copy/Paste + Bring forward/Send backward (12).
  - Ozgur's test 2026-11-26: all items work except New/Open/Close project (FIXED: menu request was overwritten by the tab bar's per-frame action; now `m_requestBackToStart`).
  - CHANGE 2026-11-26: menu order File · Edit · Chart · Arrange · View. File = New project… · Open project… · Close project | Save Ctrl+S | Settings… (greyed) · Exit. NEW Chart menu = New chart · Reopen chart ▸ · Duplicate chart (was "Save as copy") | Delete chart… (confirm → Bin, active tab) · Bin….
  - Ozgur tuned (2026-11-26): kMenuBarHeight 30, kMenuFontSize 16 (his edit on the PC, copied here; kept his comments).
  - System messages: status bar, BOTTOM RIGHT, for `kStatusMessageSeconds` (2) — first use: "Saved" / "Save failed" after Save. Colour `kStatusBarMessage`.
- [~] FIX (2026-11-26): drop membership now follows the CENTRE of the dragged object(s), not the mouse (a big Note grabbed near its edge could be fully outside a group yet stay a member). Centre outside all groups → free; inside another group → joins it; the drop highlight uses the same rule. Strong snap (30 px) unchanged. Supersedes "joins the group under the mouse".
- [~] Delete group, keep contents (2026-11-26): built, tests pass. Del on selected groups WITH children → ONE dialog for all: "Delete all" / "Keep contents" / "Cancel" (Esc = Cancel). Keep contents: only the selected groups go; every kept object whose group is deleted joins whichever group is behind it (deepest surviving group under its centre), else free; positions, child groups' contents and all connectors on kept objects stay. Connectors STARTING on a deleted group are deleted, ending on it → free end (existing rules). One undo step. Groups without children: deleted straight away (no dialog).
- MAJOR FEATURE (for discussion, 2026-11-26): node tree / tracking panel — list every object (groups, nodes, Text, Notes) as a tree; click = select + move the view to it. Came up because a small/empty Text can be lost on the canvas.
- [~] Label size + YES/NO preview (2026-11-26): built, tests pass. New labels use `kLabelFontSize` (12; YES/NO: `kQuestionLabelFontSize`), box padding `kLabelPadding` (3), min width `kLabelMinChars` (3). Existing labels keep their saved font size. While dragging a NEW connector out of a Question node, its YES/NO label is previewed at the 20% point once its box clears the Question node; the label is kept on release / popup pick / popup dismiss. (Ozgur to tune the values.)
- [~] Phase 9b-5 YES/NO on Question nodes: built 2026-11-26; tests pass. Awaiting Windows test. (Completes Phase 9b.)
  - Only OUTGOING connectors (start on the Question) count. Every new one, however made (drag, pivot click, popup), takes the free YES slot, else the free NO slot, and gets that default label (`kYesLabel`/`kNoLabel`) at `kQuestionLabelPermille` (200 = near the Question). Both taken → unlabelled. Re-attaching an existing connector's start to a Question adds nothing. Changing a node TO Question adds nothing.
  - Slots live ON the Question node: `Node::yesConnector` / `noConnector` (connector ids; JSON "yes"/"no" on question nodes). A slot is free when that connector is gone or no longer starts at the node. Deleting only the label keeps the slot (the connector still exists). Label text is irrelevant (renaming is fine).
  - Question → other type: slots dropped; YES/NO stay as normal labels.
- [~] Phase 9b-4 Connector labels: built 2026-11-26; tests pass. Awaiting Windows test.
  - `Connector::labels` = vector of `ConnectorLabel {text, fontSize, permille}`; JSON "labels": [{text, size, pos}]. Deleted with the connector.
  - Double-click on a line → new label at that spot, straight into edit mode. Create + typing = ONE undo step; a label left empty when editing finishes is removed (no undo step for a new empty one).
  - Box: centred on the line at its permille point, solid fill (`kNodeFill`) + outline in the CONNECTOR's colour (`kLabelOutlineWidth`), padding = text padding, min width `kLabelMinChars` chars (now 3), grows wider with the text; new lines only with Ctrl+Enter (no wrapping).
  - Click label = select (outline highlighted); drag = slide along the path (one undo step); double-click = edit; Del = delete label (connector stays). Labels win over the line/segment drag under them.
  - Implementation: a label is laid out as a virtual rect node (`ConnectorGeometry::LabelBox`) so TextLayout/TextEditor work unchanged; TextEditor has a label mode (`BeginLabel`).
  - Path position helpers: `ConnectorGeometry::PointAt` / `PermilleAt`.
- [~] Ctrl keeps the build tool (2026-11-26): built, tests pass. With Ctrl held, placing a Node/Junction/Question/Group keeps the tool; releasing Ctrl goes back to Select ONLY if something was built with Ctrl held. Without Ctrl: one build, then Select (as before). Ctrl chosen over Shift (Shift kept free for constrain-while-drawing later).
- OPEN (bug, discuss later): selecting another tool from the toolbar keeps the current canvas selection. Don't change yet.
- [~] Phase 9b-3 Segment movers: built 2026-11-26; tests pass. Awaiting Windows test.
  - 9b-3b (2026-11-26): NO separate mover handles. Press anywhere on a segment and drag = move that whole segment (also on an unselected connector: the press selects it). Plain click = select. Shift/Ctrl click = selection only (no drag). Cursor over a hovered segment: NS (horizontal) / EW (vertical). Double-click on the line = label (9b-4).
  - Horizontal segments move up/down, vertical left/right; neighbours stretch; grid snap applies; no re-route (draws over objects). One undo step per drag.
  - First/last segment moved → extra L: stub of `kRouteStubCells` (2) cells straight out of the end, then the joining piece. The segment NEXT to the first/last one is clamped so that end piece stays >= 2 cells (never turns back into the node).
  - Stored as `Connector::manualPath` (JSON "path": [[x,y],...]); used only while its first/last points equal the current ends. End moved / attached node moved → automatic route again (end drag also clears it). Unrelated nodes moving → edit stays. Note: a node moved away and back to the exact same spot shows the edit again (harmless).
- [~] Phase 9b-2 Pivot-click node + release popup: built 2026-11-26; tests pass. Awaiting Windows test.
  - Click (no drag) on one of the 4 SIDE-CENTRE pivots → new node of the SAME type (rect/Junction/Question), default size, gap `kNewNodeGapX/Y` (rect) / `kNewRoundNodeGap` (round), centred on the pivot's line (straight connector), grid snap ignored. Placed even if it overlaps. Joins the source's group only if it lands fully inside it, else no group. Corner/sub pivots: click does nothing. GROUPS: pivot click does nothing (groups are deliberate, not for brainstorming).
  - New connector released on empty canvas (or a group's empty board) → popup Rect / Junction / Question (NO Group — confirmed by Ozgur 2026-11-26). New node's facing side = the side pointing back along the connector's last piece; its centre pivot sits on the release point. Released on a group board → joins that group. Dismissed (Esc / click outside) → connector kept with a free end (arm). Only for NEW connectors, not when moving an existing end.
  - Node + connector = ONE undo step; the new node is selected. Question from the popup has no YES/NO yet (9b-5).
- [x] Rename Circle → Junction: built 2026-11-26 (tests pass, old "circle" charts load). Awaiting Windows check.
- [~] Phase 9b-1 Routing around nodes: built; compile + route tests pass (bottom→top no crossing, wrap-around, wall between, node→node inside a group, group→group). Perf: ~0.5 ms per new route, cached = free. Awaiting Windows test.
  - Obstacles: all non-group nodes (incl. the connected ones), expanded by 10 px clearance. Groups count only when the START is a group, and never its ancestors.
  - A stub end inside an obstacle's clearance band → that obstacle is used without clearance (squeeze past). A stub end truly inside an object (free end dropped on a node) → that object is ignored.
  - No route possible → falls back to the 9a simple L/Z path.
  - GRID (Ozgur 2026-11-26): bends sit on grid lines (20 px), ALWAYS (also when snap is off). Clearance rounds outwards to the grid; gaps too narrow for a grid line use an off-grid middle. The end pieces at the pivots follow the node (off-grid if the node is).
  - STUBS: at least `kRouteStubCells` (2) grid cells straight out of a pivot before any bend, ending on a grid line. A stub that would hit another object stops clearance-away from it (halfway if too close). Two facing ends closer than both stubs: both stop halfway.
  - DECIDED (2026-11-26): keep connector grid snap as is (end pieces may be off-grid when pivots are, middle bends on the grid). Revisit if a better long-term solution shows up (e.g. 2-cell resize steps).
  - FREE ENDS (Ozgur 2026-11-26): a free end whose other end is attached is an ARM: stored as an offset from the other end's pivot (`ConnectorEnd::arm`, JSON `{dx,dy}`), so it moves with the node. Both ends free → plain points `{x,y}` (stay put). When the attached end becomes free (detached / node deleted) the arm stays where it is. Old charts' free ends are plain points until the end is dragged once.
  - ALIGN: dropping a free end within `kFreeEndAlign` (20 px) of the pivot's straight line (in front of it) lines it up exactly → a straight line, no stub/bends.
  - Ties (same length + bends) → bends placed nearest the centre between the two ends (Ozgur's request 2026-11-25: bend halfway, not next to a node).
  - Order: 9b-2 ✓, 9b-3 ✓, 9b-3b ✓, 9b-4 labels ✓ (outline = connector colour), 9b-5 YES/NO ✓.
  - Interaction note: the outer ~5 px band of every object is pivot area (press there = new connector, not drag). On a SELECTED node the resize handles win over pivots. Watch how it feels.
  - Clicking a connector selects it; connectors aren't dragged as a whole (ends are). Ctrl+A / box select / Del include connectors.
  - 9a path can fold back on itself (e.g. stub out then back) — proper routing is 9b. Original build: compile + 13-step simulated test pass (draw+adopt+fit, drag with children, clamp at margin, breakout, drop to join, Ctrl+G nested, E, U, create inside, resize stops at children, delete all + undo, reload). Awaiting Windows test.
  - Creating by click inside overlapping groups picks the DEEPEST group under the click.
  - Drag/resize/re-parent recorded as one ReplaceNodes step (rects + parents). Group create (+adopt) = one Composite step.
  - Loading repairs bad parents (missing / not a group / loops).
  - Edge handles on circles keep the circle centred on the other axis; corner handles anchor the opposite corner.
  - Question → Rect keeps the same (square) box; title starts empty.
  - While editing: global Ctrl+Z/Y, G, L, Del (node delete) are disabled; Ctrl+Z works inside the text. Tab actions / menus / dialogs finish the edit first.
  - Nodes grow to fit text but never shrink by themselves.
  - Perf note: text is wrapped + measured every frame (no cache yet). Add a layout cache if big charts get slow.
  - Charts have a stable `uid` (in the chart JSON) so undo finds a chart even after rename-on-restore.
  - Copied chart files (duplicate uid) are FIXED automatically (`Project::FixDuplicateUids`): on project load (winner = chart already in project.json's chartOrder) and before every undo/redo (winner = open tab or chart the project already knows). Fallback: oldest file. Copies (project folder + Bin) get a new uid. (Fixed 2026-11-25: "oldest wins" alone failed when the original was saved after the copy.)
  - Esc: Node tool → back to Select; in Select → clears selection.
  - JSON shapes: project.json {formatVersion, name, chartOrder[], openTabs[], activeTab}; chart {formatVersion, uid, name, camera{x,y,zoom}, nextId, objects[{type:"node", id, shape:"rect"|"junction"|"question"|"group" (old "circle" = junction), x, y, w, h, locked, parent, titleHeight, title{text,size}, body{text,size}} | {type:"connector", id, start{node,side,pos}|{x,y}|{dx,dy} (arm), end{...}, startHead, endHead, thickness, color[r,g,b,a]}]}.
  - Camera saved when a pan ends or zoom changes; everything saved on tab switch/close, Back to Start and app exit.
  - Broken chart JSON: skipped when opening (file untouched); still listed in chartOrder.
  - Closed tabs: reopen via the + menu.
  - Names: printable ASCII only for now (TEMP text input).

- [x] Phase 11c-1 rich text — verified by Ozgur 2026-11-27:
  - Per-character bold/italic/underline/strike/colour/size stored as `runs` on TextSection and ConnectorLabel.
  - Editing: style bar text colour/size + B I U S apply to the selected characters, or (nothing selected) to the next typed text (pending style, cleared when the caret moves). Typing continues the style of the char before the caret. Ctrl+B/I/U. Session undo includes runs.
  - Not editing: B I U S / colour / size apply to ALL text of selected objects/labels (colour/size also clear per-char overrides). Ctrl+B/I/U too.
  - Style bar: B I U S toggle buttons after text size; lit when every selected char has it; click = on, or off if all have it. While editing, the bar shows the selection's character style.
  - JSON: section/label `"runs":[{"from","to","bold"?,"italic"?,"underline"?,"strike"?,"color"?,"size"?}]` — only written when non-empty; loading repairs bad ranges.
  - Constants: `kDefaultFontFaces`, `kBaselinePercent`, `kUnderlinePercent`, `kStrikePercent`, `kDecorationDivisor` (text_constants).
  - Test suite t20 RICH.
  - 2026-11-27 extras: double-click selects a word (or run of spaces); Ctrl+Left/Right moves by word, +Shift selects; Ctrl+Backspace/Delete delete a word. Words = letters, digits, '_'. Underline is drawn at ONE height/thickness per line (from the line's largest underlined char) so mixed sizes give a straight line; strike stays per piece. Ozgur verified 11c-1 items 1–9.

- [x] Phase 11c-2 alignment — verified by Ozgur 2026-11-27:
  - `HAlign {Left, Centre, Right, Justify}`, `VAlign {Top, Middle, Bottom}` (rich_text.hpp). Optional on TextSection (`hAlign`, `vAlign`) and ConnectorLabel (`hAlign` only); unset = default (TextLayout::HAlignOf/VAlignOf: Notes left/top, everything else incl. group titles centre/middle). Choosing the default stores nothing (HAlignForStore/VAlignForStore).
  - Whole text area: style bar dropdowns (icons drawn in raylib, `kStyleAlignIconSize`) after B I U S; vertical greyed when only labels. Shortcuts Ctrl+Shift+W/E/R/T = left/centre/right/justify (changed 2026-11-27: keys in a row; no vertical shortcuts for now) (editing: TextEditor; objects: EditorScene). Dropdown items show the icons too (MenuItem::icon). Ctrl+L lock ignores Shift.
  - Justify: all lines but a paragraph's last (and single-word lines) spread to both edges; extra space goes into the spaces (segments cut after spaces, the space segment widens so underlines stay continuous).
  - JSON: section `"align"`/`"valign"`, label `"align"` — only when set. Test suite t21 ALIGN.

- [x] Phase 11c-3 font picker — verified by Ozgur 2026-11-27 (system fonts + an imported font):
  - Font per whole text area: `TextSection::fontFamily` / `ConnectorLabel::fontFamily` ("" = default Segoe UI; choosing Segoe UI stores ""). JSON `"font"` only when set. A family not installed falls back to the default; the style bar shows its name greyed.
  - FontCache keyed by (file, pixel size) + resolved (family, face). Missing bold/italic files are FAKED (Ozgur: "yes for now, keep an eye on it"): bold = drawn twice `size / kFakeBoldDivisor` apart (+that width), italic = glyph quads sheared `kFakeItalicSkewPercent` around the baseline via rlgl (needs rlgl.h from the raylib install).
  - Style bar: font dropdown (`kStyleFontBoxWidth`) between text colour and size. While editing: applies to the edited text area (TextEditor::ApplyFont); otherwise NodeEditor::ApplyFont (objects + labels, one undo step).
  - Folder: `ImportedFonts/` in the repo root (CMake `FLOWCHART_IMPORTED_FONTS_DIR`, like Projects). Replaces assets/fonts + the post-build fonts copy. Later: both folders next to the exe.
  - Test suite t22 FONTS (real TTF/OTF files).
  - DECIDED 2026-11-27: .ttc collections are left out completely (raylib loads one font per file; not needed).

- [x] Phase 11d-1 panel dock + chart tree — verified by Ozgur 2026-11-27 ("excellent"):
  - Decisions: dock on the RIGHT; connectors listed (under a heading); creation order; double-click = select + move the camera (keep zoom); width / open state reset each run until settings.json (11d-3).
  - View > Chart tree toggles it. The dock takes input when the mouse is over it, while resizing, or while its filter box has focus (a press outside drops focus). Not while a canvas drag is running. A click in the dock ends text editing. Ctrl+Z is ignored while typing in the filter.
  - Connector names use "->" (the font is ASCII only).
  - Test suite t23 TREE.

- [~] Phase 11d-3 settings BUILT 2026-11-27 — Ozgur tests:
  - DECISIONS: three layers — app settings (one hidden `app_settings.json`, CMake `FLOWCHART_APP_SETTINGS_FILE`, dev: repo root), project settings (`settings.json` in each project folder), defaults = code constants (never overwritten; new projects use them). Live preview + Save. Import from another project; Save then asks: overwrite that project's file or save as this project's. View toggles (snap, group grid, G key) save straight into the project's settings. "Every changeable thing" is in the window.
  - New objects take the settings (ApplyNewObjectDefaults / ApplyNewConnectorDefaults in node_editor.cpp); values equal to the defaults stay unset, so existing objects never change. Grid size + straight run (stub cells) are read live by routing (`Grid()` in connector_geometry.cpp), so they DO affect existing connectors' routes.
  - App: window placement (restored if not maximised), Chart tree open/width, recent colours (ColourPicker::RecentColours), last project (set when the editor opens), "Reopen the last project at start" (StartScene, once per run).
  - 2026-11-27 changes (Ozgur): per-item reset arrow left of each control, shown only when the item differs from its default (unsaved, like the rest); "Reset to defaults" stays for everything. The window moves by dragging its title bar (kept on screen, position saved in app_settings "settingsWindow"); no grey dim behind it so the live preview is visible.
  - Test suite t24 SETTINGS.

- [~] Phase 11d-4 status bar BUILT 2026-11-27 — Ozgur tests:
  - "Back to Start" button removed from the tab bar (File > Close project does it; TabBarAction::backToStart is still used by the menu).
  - Status bar: Zoom (menu) · X/Y · Snap (click toggles, like G) · Grid (click: kGridSizeChoices menu, saved to the project settings) · context text: editing hint / build-tool hint / one object "Type X Y W x H" / several "3 nodes, 1 connector" / "Nothing selected" · project / chart · saved state.
  - Chart tree footer: "N objects, M connectors" (filtering: "k of n shown"). Ozgur: totals belong in the panel, not the status bar.
  - RESTYLE (Ozgur approved mockup 2026-11-27): status bar = menu-bar look, 26 px, Segoe 13 px; FIXED slots (kStatusBar*Width): zoom (menu arrow) · X/Y · Snap (green / grey dot) · Grid (menu arrow) · context (300 px, cut with "...", darker text); right end: green check "Saved" / red "Save error" and project / chart; messages left of those. `StatusItemStyle` (width, right, menu, primary, dot, colour, check).
  - Build toolbar: menu-bar look, rounded highlight (accent fill when active, grey on hover), thin-outline icons + Segoe captions (11 px), a line between Select and the build tools (kTool* constants).
  - ALL UI text now uses the app font: `UiText` / `UiTextWidth` helpers (font_cache.hpp) replaced raylib DrawText / MeasureText in tabs, buttons, popups, dialogs, Bin, text input, start screen. No raylib default-font text left.
  - Ozgur tuned (2026-11-28): kStatusBarHeight 36, kStatusBarFontSize 16, kPanelFontSize 16, kHandleOffset 12, kTabPaddingX 16, kToolCaptionSize 16, kPivotOffset 2.
  - Pivot offset (2026-11-28): `kPivotOffset` (connector_constants, screen px, now 2) draws AND hit-tests pivot dots outside the edge along their side; connectors still attach ON the edge. Resize handles are checked first. Keep offset + kPivotMainRadius <= kHandleOffset - kHandleSize/2 so mid-edge dots don't overlap mid-edge handles (or go beyond: >= kHandleOffset + kHandleSize/2 + radius).
  - Pivots (2026-11-28, Ozgur asked): corners are ONE pivot each (Pivot::corner, stored on Top/Bottom side, permille 0/1000; dot drawn diagonally out). An end on a corner leaves by whichever corner side faces the other end more (`CornerSide` in Path; ties keep the stored side).
  - Pivot BAND: pressing or dropping a dragged end from kPivotBandInside (4) inside the edge to kPivotBandOutside (10) outside picks the nearest pivot (`PickPivot`); a corner/edge-centre within kPivotMainPriority (10) wins. Round shapes: within kPivotMainPriority of a main dot. Ozgur: grabbing exactly on the border starts a connector (move by grabbing further inside). Resize handles still win. The pivot a press would pick is drawn highlighted while hovering. kPivotPressRadius / kPivotSnapRadius removed.
  - START SCREEN mockup approved (2026-11-28): left sidebar (FlowChart, New project [accent], Open project…, Import fonts folder, Settings, projects-folder path) · "Your projects" list (search, name + chart count, last opened) · selected project's charts column (Open button, double-click a chart opens it). DECIDED (2026-11-28): (1) Settings on the start screen shows app-level items only; "Import fonts folder" opens ImportedFonts in Explorer. (2) Right-click: project = Rename / Delete (confirm, no Bin above project level) / Show in Explorer; chart = Rename / Delete (to the project's Bin). (3) No auto-reopen: always show the start screen, last-opened project at the top and pre-selected.
  - START SCREEN BUILT (2026-11-28): sidebar = logo + "FlowChart", "+ New project" (accent; opens an inline name box + Create / Cancel, errors under it), "Open projects folder", "Open fonts folder" (Explorer), projects-folder path at the bottom · "Your projects": search box (typing goes there by default; Esc clears), rows = folder icon, name, "N charts", Last opened (project.json time; newest first; remembered last project pre-selected), Up/Down moves, Enter opens, double-click opens · charts column: project name + Open button, rows = name + Edited, double-click opens just that chart. Right-click project: Open / Rename / Delete (confirm, PERMANENT) / Show in Explorer; chart: Open / Rename / Delete (-> project Bin). Rename = inline box on the row; Enter or click away saves, Esc cancels, a refused name keeps the box open with the reason under the list. Start-screen edits keep project.json's time, so they don't count as "opened".
  - CHANGED vs the mockup: no Settings button on the start screen — removing "Reopen last project" left no app options; the App section of the Settings window is gone too (returns when there are app options). "Open project…" dropped (the list does it); "Import fonts folder" became "Open fonts folder".
  - FIX: Project::ListCharts listed settings.json as a chart called "settings" (since 11d-3). Now skipped. Chart names "project" / "settings" are refused on rename.
  - New: platform/shell, namespace SystemShell (renamed from Shell 2026-12-02: <shlobj.h> declares a global class Shell) (Show in Explorer via ShellExecuteW, shell32 linked on WIN32), Project::RenameProject / DeleteProject / RenameChart / DeleteChart, TextInput::SetText + Draw(size, focused, placeholder), kStart* constants (old start/list constants removed), kTextInputFocusOutline / kTextInputPlaceholder / kStartRowHover.

## Chart rename in the editor (decided 2026-11-28)
- BUILT 2026-11-28: Workspace::RenameChart / RawRenameChart + RenameChartCommand (by uid; undo/redo), Document::SetNameAndPath, TabBar draws a TextInput in the renamed tab (kTabRenameMinWidth), EditorScene StartTabRename / UpdateTabRename / FinishTabRename (blocks other input while open). Suite t27.
- Tab right-click > Rename, and Chart > Rename (active chart). NO double-click. Inline box on the tab: Enter / click away saves, Esc cancels; a refused name keeps the box open, reason in the status bar. Undoable (Ctrl+Z renames back); file, tab and project chart list follow.

## Phase 12 plan (decided 2026-11-28)
- Copy / Cut / Paste / Duplicate (Ctrl+C / X / V / D): copies keep all styling + text; a connector comes along only if BOTH ends are copied; a group copies with everything inside (new group, new copies). Works across charts of the same project (cross-project = system clipboard, later).
- Paste position: right-click > Paste = at the mouse; Ctrl+V = the original's spot + one grid step (each further paste steps again, no stacking).
- Groups: right-click Paste on a group's board joins that group; Ctrl+V keeps the original's group if it exists in this chart, else top level.
- 12a BUILT 2026-11-29: canvas/clipboard (Clipboard::FromSelection / Set / Get(project folder) / PasteInto), NodeEditor ActionCopy / Cut / Paste / PasteAt / Duplicate, CanCopy / CanPaste. Ctrl+C/X/V/D (node editor keys, not while editing text). Edit menu: Cut / Copy / Paste / Duplicate. Right-click object or connector: Cut / Copy / (Paste here) / Duplicate; canvas: Paste here. Paste = ONE undo step, copies selected. Cut of a group takes its contents (no prompt; they were copied). Paste-at offset is rounded to the grid. Duplicate (Ctrl+D) = +1 grid step, same group, leaves the clipboard alone. YES/NO slots of copied Questions follow copied connectors. Suite t28.
- 12a TUNED 2026-12-01 (Ozgur tested 12a, all OK): Paste here centres the copies on the mouse (Snap on: nearest grid point). Clipboard no longer tied to a project: pastes into any chart of any project for the app run (no group across charts/projects). Groups default 1 px heavier: kGroupOutlineWidth 3 (nodes kOutlineWidth 2; a project outline setting keeps groups +1), kGroupSeparatorWidth 2 (was 1). Existing groups without their own width change too.
- Arrange: Bring to front / Bring forward / Send backward / Send to back (menu, right-click, Ctrl+] / Ctrl+[, +Shift = all the way); inside a group, only within that group.
- 12b BUILT 2026-12-01: NodeEditor::ActionArrange(ArrangeOp Front / Forward / Backward / Back). Reorders SIBLINGS only: same parent (since the 2026-12-02 draw order rework, groups and objects alike; a group moves with its contents). Several selected keep their relative order; forward/backward step one sibling. Siblings keep their list slots, so other objects don't move. One undo step (snapshot); no change = no undo step. Arrange menu (4 items) + right-click object > Arrange submenu; keys Ctrl+] / Ctrl+[ (+Shift = all the way). Suite t29.
- Shortcuts pass: Help > Keyboard shortcuts window, shortcuts shown in menus, fill gaps (Select all, etc.).
- BUILT 2026-12-04 (installing, was TO DISCUSS 12-02). Decisions (Ozgur): per-user install, installer only (no portable zip yet), uninstall ASKS about settings/fonts, placeholder icon, version 1.0.0, publisher "Ozgur Kalay".
  - Locations: app = %LOCALAPPDATA%\Programs\FlowChart (per-user, no admin); app settings = %APPDATA%\FlowChart\app_settings.json; imported fonts = %APPDATA%\FlowChart\ImportedFonts\; projects unchanged (Documents\FlowChart Projects by default, or anywhere).
  - Code: platform/app_paths (AppPaths::IsInstalledBuild / SettingsFile / ImportedFontsDir, creates the fonts folder), SystemShell::AppDataFolder (Known Folder RoamingAppData). CMake option FLOWCHART_INSTALLED_BUILD (OFF = dev build: repo paths via FLOWCHART_APP_SETTINGS_FILE / FLOWCHART_IMPORTED_FONTS_DIR / FLOWCHART_DEV_PROJECTS_DIR, as before; ON = defines FLOWCHART_INSTALLED, none of the repo paths). FileConstants: kAppDataFolderName, kAppSettingsFileName, kImportedFontsFolderName.
  - resources/flowchart.ico (placeholder: blue tile, white boxes + diamond; 16-256 px) and resources/flowchart.rc.in (CMake configure_file: icon named GLFW_ICON = exe + window/taskbar icon via GLFW; VERSIONINFO with version, publisher, year). Exe already linked -static (no MSYS2 DLLs).
  - installer/flowchart.iss: AppId fixed (never change), {autopf} with PrivilegesRequired=lowest, Start menu shortcut, desktop shortcut (ticked option), creates %APPDATA%\FlowChart\ImportedFonts (+ readme.txt if missing) and Documents\FlowChart Projects, "Launch FlowChart" at the end, uninstaller asks "Also remove your FlowChart settings and imported fonts?" (default No; projects never touched). CMake target `installer` runs ISCC (found in the usual Inno Setup 6 folders); prints how to fix it when not the installer preset / Inno Setup missing.
  - Tests: t40 (AppPaths both modes, on Linux via XDG/HOME), .rc checked with llvm-windres. TESTED on Windows by Ozgur 2026-12-04 (Inno Setup 7): install, run, uninstall all work. Setup file ~3.4 MB.
- BUILT 2026-12-02 (projects folder, option A of the mockup): `document/projects_folder` (ProjectsFolder::Get/Set/Default/Init/Recent/MoveProjects). Stored in app_settings.json as "projectsFolder": {"current", "recent"[<=5]} (UTF-8). First start: Documents\FlowChart Projects (Shell::DocumentsFolder = Known Folder), created; the old dev folder <repo>/Projects (CMake define FLOWCHART_DEV_PROJECTS_DIR, replaces FLOWCHART_PROJECTS_DIR) is offered in the recent list. Start screen: sidebar footer (folder icon, "Projects folder", path cut from the start, chevron; tooltip = full path) opens a menu above it: Change folder... (Windows folder picker, IFileOpenDialog; ole32 + uuid linked) / Show in Explorer / recent folders (the one in use highlighted). Picking a new folder: if the current one has projects, "Move your projects?" -> Move projects / Leave them / Cancel. Move = rename per project folder (other drive: copy then delete); a name already used there is left behind and listed in the message. A folder inside the current projects folder is refused. Missing folder (not the default): not recreated; list shows "Projects folder not found" + Locate... / Use default; New project refused. The default is always recreated. "Open projects folder" sidebar button removed (in the footer menu now). Project::ListProjects no longer creates the folder (Create does). Tests: FLOWCHART_DEFAULT_PROJECTS_DIR overrides the default; t34.
- BUILT 2026-12-04 (group nesting popup, was TO DISCUSS 12-02): a GROUP dropped (centre rule) on a group it isn't already inside gets a popup at the mouse: Add to "<target title>" (first line, max kNestTitleMaxChars 28) / Don't add. Several dragged: "Add N items to ...", one choice for all. Esc / click away = Don't add. Add: the deepest group under the centre adopts them; anything above its header is pushed below it (subtree + inside connectors), then it and its ancestors stretch LEFT / RIGHT / DOWN, never up (Hierarchy::FitAroundChildren). Don't add: stays where dropped, at the target's level, on top. One undo step either way. No popup: moving inside the same parent, moving outwards, plain objects (auto-join), drawing a group inside a group, pasting. Code: NodeEditor NestRequest / TakeNestRequest / ResolveNest, EditorScene MenuKind::Nest. Suite t37. Ozgur: "use it and see if it needs changing". Awaiting Windows test.
- BUILT 2026-12-03 (unified Settings window): one window, sidebar groups "This project" (Canvas / Objects / Text / Connectors, unchanged: preview + Save / Reset / Import, Close asks if unsaved) and "App" (General, New projects: apply + save straight away; footer shows a note + Close only). General: projects folder (path, Change... = picker + "Move your projects?" prompt, only from the start screen; in the editor it says to go back to the start screen), Show in Explorer; imported fonts folder + Show in Explorer; Startup: "Open the last project when the app starts" (AppSettings.openLastProject, JSON "openLastProject"; main.cpp opens it, falls back to the start screen). New projects: "Use this project's settings" (copies the working settings into AppSettings.myDefaults, JSON "newProjectDefaults", same format as a project's settings.json) / "Use built-in defaults"; Workspace::NewProject writes them into the new project's settings.json. No autosave interval: autosave already saves after every change. Start screen: "Open fonts folder" button replaced by "Settings" (+ Ctrl+,): SettingsWindow::OpenApp (project pages greyed). Settings::FromJson / ToJson (project settings <-> JSON) split out of LoadProject / SaveProject; ProjectsFolder::IsInside / Describe shared by the start screen and Settings. Tests: t35 (t24 updated for the sidebar headings).
- REDESIGN 2026-12-03 (Ozgur: start screen folder menu + Settings clashed): ONE place changes the projects folder = Settings > App > General. Start screen: sidebar footer is just "Settings" (gear, Ctrl+,); the folder footer menu (Change / Explorer / recent) is GONE; the header shows "Your projects  [folder] ...\path  Change" (path is info only + tooltip when cut; "Change" opens Settings > General); "Locate..." on the not-found screen also opens Settings > General ("Use default" stays). Settings > General: clicking the projects folder path box drops down the recent folders (start screen only; in the editor it says to go back to the start screen). The "Move your projects?" prompt now lives only in Settings.
- BUILT 2026-12-04: Export project... — whole project folder (Bin included, *.tmp skipped) as ONE plain "stored" .zip (no compression, no library; CRC32, UTF-8 names, <Project name>/... inside), opens on Windows / macOS / Linux. ProjectExport::ToZip (document/project_export.*), written to .tmp then renamed; under 4 GB / 65535 files. Windows Save dialog (SystemShell::PickSaveZip: overwrite prompt, starts in Documents, <Name>.zip). From the start screen project right-click menu (after Show in Explorer) and File > Export project... in the editor (saves all open charts first: Workspace::SaveAll). Import stays unzipped folders only. Suite t38 (checked with Python zipfile + unzip -t). Awaiting Windows test.
- NAMING (Ozgur 2026-12-04): "Don't use rect anywhere, it's a node. Rect describes a shape, not a canvas object." BUILT same day: on-screen text says Node everywhere; enum NodeShape -> ObjectKind (not ObjectType: nlohmann/json uses that name), ObjectKind::Rect -> ObjectKind::Node, kActTypeRect / kActAddRect -> kActTypeNode / kActAddNode, comments. Save files write "shape": "node"; "rect" (and older "circle") still load. "rect" stays only for geometry (Recti, node.rect, InnerRect ...). The member is still called `shape` and the JSON key "shape" (renaming the key would break older saves). Suite t39 (old "rect" chart loads + re-saves as "node").
- BUILT 2026-12-03 (deleted projects / folders): Delete project (start screen right-click and Settings > App > Projects) and Settings > General "Delete folder..." send to the RECYCLE BIN (SystemShell::MoveToRecycleBin = SHFileOperationW FO_DELETE + FOF_ALLOWUNDO; other systems delete). Project::DeleteProject also clears "last project". Settings > App > Projects (new page): projects in the folder, chart counts, Delete (confirm); the open project shows "Open in editor"; wheel scrolls. Delete folder... (start screen only, folder must exist): confirm with project count -> ProjectsFolder::DeleteCurrent (Recycle Bin, off the recent list, switch to the default, recreate it). Recent folders dropdown is now our own list: folder in use ticked; missing folders greyed "(not found)" and not pickable; x removes an entry from the list (folder stays). Deleted outside the app: the default folder is recreated with a message on the start screen (ProjectsFolder::TakeRecreated); the start screen re-reads the folder when the window regains focus (IsWindowFocused); editor checks the open project's folder every kProjectFolderCheckFrames (60) or on a save error -> "Project folder deleted" dialog: Save it again (Workspace::RestoreProjectFolder: recreate + save open charts, project.json, settings) / Close project (nothing written). Settings::SaveProject no longer creates a missing project folder. Settings window 760 wide (was 640). Tests: t36 (t35 updated).
- REDESIGN 2026-12-04 (PROJECT LIST model, Godot / Unity Hub style; SUPERSEDES the single "projects folder" entries above: change / move / delete folder, recent folders, Settings > Projects page, folder line on the start screen are all GONE). document/project_list (ProjectList): app_settings.json "projects" = UTF-8 project FOLDER paths (anywhere), "defaultProjectLocation" ("" = <Documents>/FlowChart Projects), "lastProject" = a folder path now. Projects are identified by folder (start screen "key" = UTF-8 path; two projects may share a name). Start screen sidebar: "+ New project..." (dialog: Name, Location [Browse...], "Creates: <path>", Cancel / Create; Enter / Esc), "Import project..." (one project folder: needs project.json), "Scan folder..." (the folder + its direct sub-folders that are projects; "Added N projects"), Settings footer. Rows: name + location (grey), last opened + chart count on the right; missing projects greyed "(not found)" at the end with Locate... / Remove buttons. Right-click: Open / Rename (renames the folder where it is; list + last project follow) / Show in Explorer / Remove from list (files stay) / Delete (Recycle Bin, off the list). Opening a project from anywhere adds it to the list. Settings > General: "New projects go in" [path] Browse... (+ "Use Documents" when changed), Imported fonts, Startup. Settings "Import from project..." lists the other projects of the list. Migration (first start, AppSettings.hasProjectList false): scans the default location, the old "projectsFolder" current + recent folders and the dev folder; maps the old lastProject name to its folder. Workspace::NewProject(location, name) / OpenProject(folder) / OpenChart(folder, chart); Project::Create(location, name), RenameProject(folder, newName, outFolder), DeleteProject(folder). document/projects_folder.* deleted. Tests: t34 (rewritten), t35/t36 trimmed, t24/t26 updated.
- DONE 2026-12-04: the "new object" menu (connector released on empty canvas) says "Node" instead of "Rect". Contents stay Node / Junction / Question: only connectable objects; Group is created deliberately; Text and Note are NOT connectable (no pivots; decided by Ozgur).
- TO DISCUSS (Ozgur 2026-12-04): GitHub (repo setup, what goes in / .gitignore, how it fits the laptop <-> Claude sync).
- BUILT 2026-12-02 (group header fix): `Hierarchy::KeepContentsInBody(chart, groupId)` — if the group's direct children start above the body (InnerRect top), ALL its contents move down together by that overlap (connectors wholly inside shift their manual paths), then the group and its ancestors grow so the lowest child + kGroupMargin fits. Runs live while dragging the header divider (one SnapshotCommand on release) and when a title edit commits (one undo step with the text). Dragging back up does not pull children up. Test t33.
- DRAW ORDER REWORK (decided 2026-12-02, BUILT 2026-12-02: Hierarchy::DrawOrder = tree walk in list order; HitNode / NoteAt follow it; Arrange siblings = same parent; CreateGroup inserts after the frontmost adopted object; a Note lying on top still blocks the pivots under it. Suite t30 — replaces "groups first, then objects"): EVERYTHING except connectors (groups, objects, Notes too) is drawn and hit-tested in ONE stack in creation (list) order, newer on top. A group is a unit: drawn with all its contents straight after it (recursively), before the next sibling, so a group in front covers another group and its contents completely (no mixing). Arrange (12b) moves a group WITH its contents among all siblings at its level; inside a group, objects reorder among themselves. Grouping existing objects: the new group takes the stack spot of the frontmost member (nothing jumps). Notes lose "always on top". Connectors: see CONNECTOR STACKING below (they joined the stack the same day).
- CONNECTOR STACKING (Ozgur 2026-12-02, BUILT, option 2 = "a line is always drawn above the two objects it connects"): connectors join the stack. Level = deepest group holding both ends (Hierarchy::ConnectorLevel; a group <-> its own content: the group's level; one attached end: that end's parent; none: top level, drawn on top). Default spot: right after the higher of its two ends at that level (ConnectorLowestAnchor; after a group = after its contents). Connector::above (JSON "above", set by Arrange) lifts it to just after that sibling, only if higher than the default. Hierarchy::StackOrder = the full stack (objects + connectors); Draw walks it (labels with their line; the dragged draft + end handles on top). ConnectorOnTop decides clicks / hover / right-click between a line (or its label) and the topmost object there. Arrange on selected connectors: Front = top sibling, Back / Backward floor = the default spot; front/back also reorder among connectors on the same spot. Paste keeps `above` only if that sibling was copied too. Suite t31.
- 12c BUILT 2026-12-02: headers/shortcuts.hpp = every shortcut label in ONE place (Shortcuts::kSave ...) + Shortcuts::kTable (the Help list; kSecondColumnStart splits the columns). Menus read their labels from it. HelpWindow (help_window.hpp/.cpp, kHelp* constants): movable by its header, no dim, Esc / F1 / x close; tab "Keyboard shortcuts" (two columns, keys drawn as boxes, "A  B" = two boxes) and tab "How to use" (8 short sections, wheel scroll). Help menu: Keyboard shortcuts (F1) / How to use. NEW KEYS: F1 help, F2 rename chart, Ctrl+N new chart, Ctrl+, settings, Ctrl+= / Ctrl+- / Ctrl+0 zoom (keypad +/-/0 too), Enter = edit the single selected unlocked object's text (not in the same frame an edit / rename finished). Suite t32. Tuned same day (Ozgur): text +2 (16 / headings 16 / keys 15 / title 20), rows 26, window 920 x 720 capped to the screen, both tabs scroll; longest row 386 px in a 436 px column.
- (plan was) 12c HELP WINDOW (added 2026-12-02): one Help window with two tabs. (1) Shortcuts: every key, grouped (File / Edit / Canvas / Text / Arrange). (2) How to use: short sections, a few lines each (Projects and charts, Objects, Connectors, Groups, Text and styling, Copy and paste, Settings). Opens from Help > Keyboard shortcuts / How to use, and F1.

## Next steps
1. Later topic (TODO, may not change): arrowhead look + other head types. Current drawing: end = filled triangle, length thickness×`kArrowLengthFactor` (min `kMinArrowLength` screen px), width thickness×`kArrowWidthFactor`, last segment shortened to the triangle's base; start = filled circle radius thickness×`kStartDotFactor` (min `kMinStartDot`). Drawn in screen space each frame.
1a. BUILT 2026-11-26: View > "Show group grid" ✓ (global, session only until settings.json in 11d).
1a2. BUILT 2026-11-26: group header/body SEPARATOR width per group — style bar dropdown next to Header (groups selected); `NodeStyle::separatorWidth` (JSON "separatorWidth"), default `kGroupSeparatorWidth` 1, scales with zoom.
1a3. IDEA (later): chart-wide default style settings saved WITH the chart (global defaults per chart).
1b. Kept as DISCUSSIONS (may become features): toolbar keeps selection; old free ends not arms until dragged; manual path returns if a node moves back to the same spot; group grid look; connector grid snap.
2. DECIDED (2026-11-25): core features first — Phase 7 Circles → 8 Groups → 9 Connectors → 10 Text & Note objects. Phase 6b (rich text) is built TOGETHER with Phase 11 (style toolbar). Phase 9a built; Phase 9b split into 9b-1..9b-5, 9b-1 built — Ozgur tests. Phase 11 topics (incl. alpha) discussed when we get there.

## Session log
- 2026-11-23: Toolchain agreed. Ground build created and confirmed working on Windows by Ozgur.
- 2026-11-24: Full design discussion recorded. Build order approved. Phase 1 (Foundation) built + verified. Phase 2 (Canvas) built + verified. Phase 3 (Projects + saving) built + verified. Design change: tabs = view of project, recycle Bin. Phase 3b (Tabs + Bin) built + verified.
- 2026-11-25: Undo design (project-wide). Phase 4+5 merged and built (undo + rect nodes) + verified. uid fix for copied charts. Phase 6a (Text basics) built + verified. Order changed (core features first, 6b with Phase 11). Phase 7 (Circles) built + verified. Phase 8 (Groups) built.
- 2026-11-26 (later): Phase 11c-1 (rich text) built; all suites t7–t20 pass.
- 2026-11-27: 11c-1 extras (word select, underline fix) verified. Phase 11c-2 (alignment + justify) built; suites t7–t21 pass.
- 2026-11-27: Phase 11c-3 (fonts: registry scan, picker, fake bold/italic, ImportedFonts/) built; suites t7–t22 pass.
- 2026-11-27: 11c (rich text, alignment, fonts) all verified. Next: 11d discussion (panels, node tree, dockable toolbars, settings.json, status bar).
- 2026-11-27: Phase 11d-1 (panel dock + chart tree) built; suites t7–t23 pass.
- 2026-11-27: 11d-1 verified. Next: 11d-2 dockable toolbars (discussion).
- 2026-11-27: 11d-2 (dockable toolbars) DROPPED by Ozgur — not needed for now. Kept as a later idea (difficulty ~5/10; grows a little as more UI ties to the bar positions). Cheap alternative if ever wanted: View > Build toolbar Left / Right. Next: 11d-3 Settings + settings.json.
- 2026-11-27: Phase 11d-3 (settings: project/app/defaults, Settings window, import) built; suites t7–t24 pass.
- 2026-11-27: Settings window: per-item reset + movable (no dim). Suites t7–t24 pass.
- 2026-11-27: Phase 11d-4 (status bar items, Back to Start removed, chart tree totals) built; suites t7–t24 pass.
- 2026-11-27: 11d-4 verified; status bar + build toolbar restyled, app font everywhere. Next: start screen redesign, then Phase 12.
- 2026-11-28: kPivotOffset added (pivot dots outside the edge); tests t12/t15/t17 updated to use the constants; suites t7–t24 pass.
- 2026-11-28: Pivots: one per corner (side chosen by direction), pivot band picking with corner/centre priority, hover highlight. New suite t25; t7–t25 pass.
- 2026-11-28: Start screen redesign built (sidebar / projects / charts, inline new + rename, right-click menus); settings.json no longer listed as a chart; reopen-last-project option removed. New suite t26; t7–t26 pass.
- 2026-11-28: Chart rename in the editor (tab right-click > Rename, Chart > Rename chart; undoable). New suite t27; t7–t27 pass.
- 2026-11-29: 12a copy / cut / paste / duplicate built. New suite t28; t7–t28 pass.
- 2026-12-01: 12a tuning (paste-at centred, clipboard across projects), group lines 1 px heavier. t7–t28 pass.
- 2026-12-01: 12b arrange built. New suite t29; t7–t29 pass.
- 2026-12-02: Draw order rework (one stack in creation order, groups with their contents, Notes stack normally, connectors on top). New suite t30; t7–t30 pass.
- 2026-12-02: Connector stacking (lines in the stack, always above their own ends; Arrange works on lines). New suite t31; t7–t31 pass.
- 2026-12-02: 12c Help window + shortcut table + new keys (F1, F2, Ctrl+N, Ctrl+comma, Ctrl+=/-/0, Enter). New suite t32; t7–t32 pass.
- 2026-12-04: Installing: AppPaths (dev / installed), icon + version info, Inno Setup installer + CMake preset/target. Rect -> Node rename (ObjectKind). t39, t40; t7–t40 pass.
- 2026-12-04: Group nesting popup, Export project (plain zip), group grid as dots. New suites t37, t38; t7–t38 pass (t12/t26/t34 updated: nest answer, menu indices). Clang + GCC 0 warnings.
