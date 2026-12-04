#pragma once

#include <filesystem>
#include <string>

// Export project... (2026-12-04): the whole project folder (charts, project.json, settings.json, Bin) as ONE
// .zip that Windows / macOS / Linux open without extra software. Plain "stored" zip (no compression, no
// library): <Project name>/<files> inside, UTF-8 names. Written to a temp file first, then renamed.
namespace ProjectExport
{
    // "" = done; else what went wrong.
    std::string ToZip(const std::filesystem::path& projectFolder, const std::filesystem::path& zipFile);
}
