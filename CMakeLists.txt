cmake_minimum_required(VERSION 3.25)
project(FlowChart VERSION 1.0.0 LANGUAGES C CXX)

# Shown in Windows (exe properties, installer, installed apps list).
set(FLOWCHART_PUBLISHER "Ozgur Kalay")

# OFF (default) = dev build: app settings + imported fonts in the repo folder.
# ON = installed build: %APPDATA%/FlowChart (used by the "installer" preset).
option(FLOWCHART_INSTALLED_BUILD "Keep app settings and imported fonts in %APPDATA%/FlowChart" OFF)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
# raylib (local static build, Clang UCRT64)
# ---------------------------------------------------------------------------
set(RAYLIB_ROOT "C:/Development/GameEngines/raylib/build/raylib" CACHE PATH "Local raylib build directory")

add_library(raylib STATIC IMPORTED)
set_target_properties(raylib PROPERTIES
    IMPORTED_CONFIGURATIONS          "DEBUG;RELEASE;RELWITHDEBINFO"
    IMPORTED_LOCATION_DEBUG          "${RAYLIB_ROOT}/Debug/libraylib.a"
    IMPORTED_LOCATION_RELEASE        "${RAYLIB_ROOT}/Release/libraylib.a"
    IMPORTED_LOCATION_RELWITHDEBINFO "${RAYLIB_ROOT}/RelWithDebInfo/libraylib.a"
    MAP_IMPORTED_CONFIG_MINSIZEREL   "Release"
    INTERFACE_INCLUDE_DIRECTORIES    "${RAYLIB_ROOT}/include"
    INTERFACE_LINK_LIBRARIES         "winmm;gdi32;opengl32"
)

# ---------------------------------------------------------------------------
# FlowChart
# ---------------------------------------------------------------------------
add_executable(FlowChart
    src/main.cpp
    src/settings.cpp
    src/settings_window.cpp
    src/help_window.cpp
    src/app_window.cpp
    src/ui_button.cpp
    src/status_bar.cpp
    src/colour_picker.cpp
    src/font_picker.cpp
    src/panel_dock.cpp
    src/chart_tree_panel.cpp
    src/menu.cpp
    src/style_toolbar.cpp
    src/popup_menu.cpp
    src/confirm_dialog.cpp
    src/bin_window.cpp
    src/text_input.cpp
    src/tab_bar.cpp
    src/document/name_rules.cpp
    src/document/document.cpp
    src/document/project.cpp
    src/document/project_list.cpp
    src/document/project_export.cpp
    src/document/workspace.cpp
    src/document/command.cpp
    src/document/hierarchy.cpp
    src/canvas/canvas_camera.cpp
    src/canvas/grid.cpp
    src/canvas/alignment.cpp
    src/canvas/node_editor.cpp
    src/canvas/connector_geometry.cpp
    src/canvas/connector_routing.cpp
    src/canvas/style.cpp
    src/canvas/text_editor.cpp
    src/canvas/clipboard.cpp
    src/text/font_cache.cpp
    src/text/rich_text.cpp
    src/text/font_registry.cpp
    src/text/text_layout.cpp
    src/scenes/scene_manager.cpp
    src/scenes/start_scene.cpp
    src/scenes/editor_scene.cpp
    src/platform/shell.cpp
    src/platform/app_paths.cpp
)

target_include_directories(FlowChart PRIVATE headers)

# Header-only third party libs (nlohmann/json). SYSTEM silences their warnings.
target_include_directories(FlowChart SYSTEM PRIVATE third_party)
target_link_libraries(FlowChart PRIVATE raylib)
if(WIN32)
    # shell32: Show in Explorer, Documents folder; ole32 + uuid: the folder picker (start screen)
    target_link_libraries(FlowChart PRIVATE shell32 ole32 uuid)
endif()

# Where the app keeps its own files: see headers/platform/app_paths.hpp. Projects can live anywhere.
if(FLOWCHART_INSTALLED_BUILD)
    target_compile_definitions(FlowChart PRIVATE FLOWCHART_INSTALLED)
else()
    target_compile_definitions(FlowChart PRIVATE
        # The old dev folder <repo>/Projects: its projects are added to the list once (first start).
        FLOWCHART_DEV_PROJECTS_DIR="${CMAKE_SOURCE_DIR}/Projects"
        # Fonts the user adds (11c-3) and app settings (11d-3): in the repo folder while developing.
        FLOWCHART_IMPORTED_FONTS_DIR="${CMAKE_SOURCE_DIR}/ImportedFonts"
        FLOWCHART_APP_SETTINGS_FILE="${CMAKE_SOURCE_DIR}/app_settings.json")
endif()

# Icon (exe, window, taskbar) + version info shown in the exe's Properties.
if(WIN32)
    enable_language(RC)
    set(FLOWCHART_ICON_FILE "${CMAKE_SOURCE_DIR}/resources/flowchart.ico")
    string(TIMESTAMP FLOWCHART_YEAR "%Y")
    configure_file(resources/flowchart.rc.in "${CMAKE_BINARY_DIR}/flowchart.rc" @ONLY)
    target_sources(FlowChart PRIVATE "${CMAKE_BINARY_DIR}/flowchart.rc")
endif()
target_compile_options(FlowChart PRIVATE -Wall -Wextra -Wpedantic)

# Fully static: no MSYS2 runtime DLLs needed next to the exe.
target_link_options(FlowChart PRIVATE -static)

# No console window in Release.
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set_target_properties(FlowChart PROPERTIES WIN32_EXECUTABLE ON)
endif()

# ---------------------------------------------------------------------------
# Installer: cmake --preset installer
#            cmake --build --preset installer --target installer
# Needs Inno Setup 7 or 6 (free): https://jrsoftware.org/isdl.php
# Output: build/installer/FlowChart-Setup-<version>.exe
# ---------------------------------------------------------------------------
# Inno Setup 7 (recommended) or 6. Elsewhere? cmake --preset installer -DFLOWCHART_ISCC="<folder>/ISCC.exe"
find_program(FLOWCHART_ISCC NAMES ISCC iscc
    PATHS "$ENV{LOCALAPPDATA}/Programs/Inno Setup 7" "C:/Program Files/Inno Setup 7" "C:/Program Files (x86)/Inno Setup 7"
          "$ENV{LOCALAPPDATA}/Programs/Inno Setup 6" "C:/Program Files/Inno Setup 6" "C:/Program Files (x86)/Inno Setup 6")
if(NOT FLOWCHART_INSTALLED_BUILD)
    add_custom_target(installer
        COMMAND ${CMAKE_COMMAND} -E echo "The installer needs the installed build: use  cmake --preset installer  first."
        COMMAND ${CMAKE_COMMAND} -E false)
elseif(NOT FLOWCHART_ISCC)
    add_custom_target(installer
        COMMAND ${CMAKE_COMMAND} -E echo "Inno Setup not found. Install Inno Setup 7 from https://jrsoftware.org/isdl.php and run  cmake --preset installer  again."
        COMMAND ${CMAKE_COMMAND} -E false)
else()
    add_custom_target(installer
        COMMAND "${FLOWCHART_ISCC}" /Q
                "/DAppVersion=${PROJECT_VERSION}"
                "/DPublisher=${FLOWCHART_PUBLISHER}"
                "/DSourceRoot=${CMAKE_SOURCE_DIR}"
                "/DExePath=$<TARGET_FILE:FlowChart>"
                "/DOutputDir=${CMAKE_BINARY_DIR}"
                "${CMAKE_SOURCE_DIR}/installer/flowchart.iss"
        COMMAND ${CMAKE_COMMAND} -E echo "Made ${CMAKE_BINARY_DIR}/FlowChart-Setup-${PROJECT_VERSION}.exe"
        DEPENDS FlowChart
        VERBATIM)
endif()
