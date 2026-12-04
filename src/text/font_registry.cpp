#include "text/font_registry.hpp"
#include "platform/app_paths.hpp"

#include "constants/file_constants.hpp"
#include "constants/text_constants.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <map>

namespace fs = std::filesystem;

namespace
{
    // ---- Reading big-endian values from an open font file ----
    bool ReadBytes(std::ifstream& in, std::uint32_t offset, char* out, std::size_t count)
    {
        in.clear();
        in.seekg(offset);
        in.read(out, static_cast<std::streamsize>(count));
        return static_cast<std::size_t>(in.gcount()) == count;
    }

    std::uint16_t U16(const unsigned char* p) { return static_cast<std::uint16_t>((p[0] << 8) | p[1]); }
    std::uint32_t U32(const unsigned char* p)
    {
        return (static_cast<std::uint32_t>(p[0]) << 24) | (static_cast<std::uint32_t>(p[1]) << 16) |
               (static_cast<std::uint32_t>(p[2]) << 8) | p[3];
    }

    struct TableRef
    {
        std::uint32_t offset = 0, length = 0;
    };

    // A name string: UTF-16BE (Windows) or one byte per char (Mac Roman). Only printable ASCII is accepted,
    // because the app's text is ASCII for now.
    std::optional<std::string> DecodeName(const std::vector<unsigned char>& raw, bool utf16)
    {
        std::string out;
        const std::size_t step = utf16 ? 2 : 1;
        for (std::size_t i = 0; i + step - 1 < raw.size(); i += step)
        {
            const unsigned c = utf16 ? U16(&raw[i]) : raw[i];
            if (c < 32 || c > 126)
                return std::nullopt;
            out.push_back(static_cast<char>(c));
        }
        while (!out.empty() && out.back() == ' ')
            out.pop_back();
        if (out.empty())
            return std::nullopt;
        return out;
    }

    std::string Lower(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    bool IsFontFile(const fs::path& p)
    {
        const std::string ext = Lower(p.extension().string());
        return ext == ".ttf" || ext == ".otf";
    }

    std::vector<fs::path> SystemFontDirs()
    {
        std::vector<fs::path> dirs;
        const char* windir = std::getenv("WINDIR");
        dirs.push_back(fs::path(windir ? windir : TextConstants::kWindowsDirFallback) / "Fonts");
        if (const char* local = std::getenv("LOCALAPPDATA")) // fonts installed for this user only
            dirs.push_back(fs::path(local) / "Microsoft" / "Windows" / "Fonts");
        return dirs;
    }
}

FontRegistry& FontRegistry::GetInstance()
{
    static FontRegistry instance;
    return instance;
}

FontRegistry::~FontRegistry()
{
    Shutdown();
}

std::optional<FontFileInfo> FontRegistry::ReadFontFile(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return std::nullopt;

    unsigned char head[12];
    if (!ReadBytes(in, 0, reinterpret_cast<char*>(head), sizeof head))
        return std::nullopt;
    const std::uint32_t version = U32(head);
    // TrueType (0x00010000 / 'true') or CFF ('OTTO'). Collections ('ttcf') are skipped: raylib loads one font
    // per file.
    if (version != 0x00010000u && version != 0x74727565u && version != 0x4F54544Fu)
        return std::nullopt;
    const int numTables = U16(head + 4);
    if (numTables <= 0 || numTables > 200)
        return std::nullopt;

    std::vector<unsigned char> dir(static_cast<std::size_t>(numTables) * 16);
    if (!ReadBytes(in, 12, reinterpret_cast<char*>(dir.data()), dir.size()))
        return std::nullopt;
    TableRef nameTable, os2, headTable;
    for (int i = 0; i < numTables; ++i)
    {
        const unsigned char* r = &dir[static_cast<std::size_t>(i) * 16];
        const std::string tag(reinterpret_cast<const char*>(r), 4);
        const TableRef ref{ U32(r + 8), U32(r + 12) };
        if (tag == "name")
            nameTable = ref;
        else if (tag == "OS/2")
            os2 = ref;
        else if (tag == "head")
            headTable = ref;
    }
    if (nameTable.length < 6)
        return std::nullopt;

    // ---- name table: family name (ID 1), Windows English first ----
    std::vector<unsigned char> names(nameTable.length);
    if (!ReadBytes(in, nameTable.offset, reinterpret_cast<char*>(names.data()), names.size()))
        return std::nullopt;
    const int count = U16(&names[2]);
    const std::size_t stringBase = U16(&names[4]);
    FontFileInfo info;
    int bestRank = 99;
    for (int i = 0; i < count; ++i)
    {
        const std::size_t rec = 6 + static_cast<std::size_t>(i) * 12;
        if (rec + 12 > names.size())
            break;
        const int platform = U16(&names[rec]), encoding = U16(&names[rec + 2]), language = U16(&names[rec + 4]);
        const int nameId = U16(&names[rec + 6]);
        const std::size_t length = U16(&names[rec + 8]), offset = U16(&names[rec + 10]);
        if (platform == 3 && encoding == 0)
            info.symbol = true; // Windows "symbol" encoding
        if (nameId != 1)
            continue;
        int rank = 99;
        if (platform == 3 && language == 0x409)
            rank = 0;
        else if (platform == 3)
            rank = 1;
        else if (platform == 1 && encoding == 0)
            rank = 2;
        else if (platform == 0)
            rank = 3;
        if (rank >= bestRank || stringBase + offset + length > names.size())
            continue;
        const std::vector<unsigned char> raw(names.begin() + static_cast<std::ptrdiff_t>(stringBase + offset),
                                             names.begin() + static_cast<std::ptrdiff_t>(stringBase + offset + length));
        if (const auto decoded = DecodeName(raw, platform != 1))
        {
            info.family = *decoded;
            bestRank = rank;
        }
    }
    if (info.family.empty())
        return std::nullopt;

    // ---- style: OS/2 fsSelection (bit 0 italic, bit 5 bold), else head macStyle (bit 0 bold, bit 1 italic) ----
    unsigned char two[2];
    if (os2.length >= 64 && ReadBytes(in, os2.offset + 62, reinterpret_cast<char*>(two), 2))
    {
        const int fsSelection = U16(two);
        info.italic = (fsSelection & 0x01) != 0;
        info.bold = (fsSelection & 0x20) != 0;
    }
    else if (headTable.length >= 46 && ReadBytes(in, headTable.offset + 44, reinterpret_cast<char*>(two), 2))
    {
        const int macStyle = U16(two);
        info.bold = (macStyle & 0x01) != 0;
        info.italic = (macStyle & 0x02) != 0;
    }
    return info;
}

void FontRegistry::ScanFolders(const std::vector<fs::path>& systemDirs, const std::vector<fs::path>& importedDirs)
{
    // Key: (imported?, lower-case name) so a system and an imported font of the same name stay separate.
    std::map<std::pair<bool, std::string>, FontFamily> found;
    const auto scan = [&](const fs::path& dir, bool imported) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec))
            return;
        for (fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end;
             it.increment(ec))
        {
            if (!it->is_regular_file(ec) || !IsFontFile(it->path()))
                continue;
            const auto info = ReadFontFile(it->path());
            if (!info)
                continue;
            FontFamily& family = found[{ imported, Lower(info->family) }];
            if (family.name.empty())
                family.name = info->family;
            family.imported = imported;
            family.symbol = family.symbol || info->symbol;
            const int face = (info->bold ? 1 : 0) + (info->italic ? 2 : 0); // FontFace order
            if (family.files[static_cast<std::size_t>(face)].empty())     // first file wins
                family.files[static_cast<std::size_t>(face)] = it->path().generic_string();
        }
    };
    for (const fs::path& d : systemDirs)
        scan(d, false);
    for (const fs::path& d : importedDirs)
        scan(d, true);

    // std::map order = system first, then imported, each A-Z (case-insensitive).
    std::vector<FontFamily> families;
    families.reserve(found.size());
    for (auto& [key, family] : found)
    {
        // A family without a regular file uses its first other face as the regular one.
        if (family.files[0].empty())
            for (const std::string& f : family.files)
                if (!f.empty())
                {
                    family.files[0] = f;
                    break;
                }
        families.push_back(std::move(family));
    }
    {
        std::lock_guard lock(m_mutex);
        m_families = std::move(families);
    }
    m_ready.store(true);
}

void FontRegistry::StartScan()
{
    if (m_started)
        return;
    m_started = true;
    m_thread = std::thread([this] {
        ScanFolders(SystemFontDirs(), { AppPaths::ImportedFontsDir() });
    });
}

void FontRegistry::Shutdown()
{
    if (m_thread.joinable())
        m_thread.join();
}

std::vector<FontFamily> FontRegistry::Families() const
{
    std::lock_guard lock(m_mutex);
    return m_families;
}

std::optional<std::array<std::string, 4>> FontRegistry::Files(const std::string& family) const
{
    if (!m_ready.load())
        return std::nullopt;
    const std::string key = Lower(family);
    std::lock_guard lock(m_mutex);
    for (const FontFamily& f : m_families) // system fonts come first
        if (Lower(f.name) == key)
            return f.files;
    return std::nullopt;
}
