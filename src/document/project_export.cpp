#include "document/project_export.hpp"

#include "document/project_list.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <iterator>
#include <vector>

namespace fs = std::filesystem;

namespace
{
    // ZIP format (PKWARE APPNOTE): local headers + data, then the central directory, then its end record.
    constexpr std::uint32_t kLocalHeaderSig = 0x04034b50;
    constexpr std::uint32_t kCentralHeaderSig = 0x02014b50;
    constexpr std::uint32_t kEndSig = 0x06054b50;
    constexpr std::uint16_t kVersion = 20;    // 2.0
    constexpr std::uint16_t kFlagUtf8 = 0x0800; // names are UTF-8
    constexpr std::uint16_t kMethodStored = 0;
    constexpr std::uint64_t kMaxPlain = 0xFFFFFFFFull; // no Zip64: files and the whole zip stay under 4 GB

    std::uint32_t Crc32(const std::vector<char>& data)
    {
        static const std::array<std::uint32_t, 256> table = [] {
            std::array<std::uint32_t, 256> t{};
            for (std::uint32_t i = 0; i < 256; ++i)
            {
                std::uint32_t c = i;
                for (int k = 0; k < 8; ++k)
                    c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                t[i] = c;
            }
            return t;
        }();
        std::uint32_t crc = 0xFFFFFFFFu;
        for (const char ch : data)
            crc = table[(crc ^ static_cast<unsigned char>(ch)) & 0xFFu] ^ (crc >> 8);
        return crc ^ 0xFFFFFFFFu;
    }

    void Put16(std::vector<char>& out, std::uint16_t v)
    {
        out.push_back(static_cast<char>(v & 0xFF));
        out.push_back(static_cast<char>(v >> 8));
    }

    void Put32(std::vector<char>& out, std::uint32_t v)
    {
        for (int i = 0; i < 4; ++i)
            out.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
    }

    // MS-DOS date / time of the file's last change (local time).
    void DosTime(const fs::path& file, std::uint16_t& date, std::uint16_t& time)
    {
        std::error_code ec;
        const fs::file_time_type ft = fs::last_write_time(file, ec);
        std::time_t t = std::time(nullptr);
        if (!ec)
        {
            using namespace std::chrono;
            t = system_clock::to_time_t(
                time_point_cast<system_clock::duration>(ft - fs::file_time_type::clock::now() + system_clock::now()));
        }
        const std::tm tm = *std::localtime(&t);
        const int year = std::max(1980, tm.tm_year + 1900);
        date = static_cast<std::uint16_t>(((year - 1980) << 9) | ((tm.tm_mon + 1) << 5) | tm.tm_mday);
        time = static_cast<std::uint16_t>((tm.tm_hour << 11) | (tm.tm_min << 5) | (tm.tm_sec / 2));
    }

    struct Entry
    {
        std::string name; // UTF-8, '/' separators
        std::uint32_t crc = 0, size = 0, offset = 0;
        std::uint16_t date = 0, time = 0;
    };
}

namespace ProjectExport
{
    std::string ToZip(const fs::path& projectFolder, const fs::path& zipFile)
    {
        std::error_code ec;
        if (!fs::is_directory(projectFolder, ec))
            return "The project folder wasn't found.";

        // Every file, in a stable order (folders come with their files).
        std::vector<fs::path> files;
        for (auto it = fs::recursive_directory_iterator(projectFolder, ec); !ec && it != fs::recursive_directory_iterator();
             it.increment(ec))
            if (it->is_regular_file(ec) && it->path().extension() != ".tmp")
                files.push_back(it->path());
        if (ec)
            return "Could not read the project folder.";
        std::sort(files.begin(), files.end());
        if (files.size() > 0xFFFF)
            return "The project has too many files for a zip.";

        const std::string root = ProjectList::ToUtf8(projectFolder.filename());
        const fs::path temp = zipFile.string() + ".tmp";
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out)
            return "Could not write the zip there.";

        std::vector<Entry> entries;
        std::uint64_t offset = 0;
        for (const fs::path& file : files)
        {
            std::ifstream in(file, std::ios::binary);
            if (!in)
            {
                out.close();
                fs::remove(temp, ec);
                return "Could not read " + ProjectList::ToUtf8(file.filename()) + " (is it open?).";
            }
            const std::vector<char> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (data.size() > kMaxPlain || offset > kMaxPlain)
            {
                out.close();
                fs::remove(temp, ec);
                return "The project is too big for a plain zip (over 4 GB).";
            }
            Entry e;
            const std::u8string relative = file.lexically_relative(projectFolder).generic_u8string(); // '/' separators
            e.name = root + "/" + std::string(relative.begin(), relative.end());
            e.crc = Crc32(data);
            e.size = static_cast<std::uint32_t>(data.size());
            e.offset = static_cast<std::uint32_t>(offset);
            DosTime(file, e.date, e.time);

            std::vector<char> header;
            Put32(header, kLocalHeaderSig);
            Put16(header, kVersion);
            Put16(header, kFlagUtf8);
            Put16(header, kMethodStored);
            Put16(header, e.time);
            Put16(header, e.date);
            Put32(header, e.crc);
            Put32(header, e.size); // compressed = stored size
            Put32(header, e.size);
            Put16(header, static_cast<std::uint16_t>(e.name.size()));
            Put16(header, 0); // extra field
            header.insert(header.end(), e.name.begin(), e.name.end());
            out.write(header.data(), static_cast<std::streamsize>(header.size()));
            out.write(data.data(), static_cast<std::streamsize>(data.size()));
            offset += header.size() + data.size();
            entries.push_back(std::move(e));
        }

        // Central directory + end record.
        std::vector<char> central;
        for (const Entry& e : entries)
        {
            Put32(central, kCentralHeaderSig);
            Put16(central, kVersion); // made by
            Put16(central, kVersion); // needed
            Put16(central, kFlagUtf8);
            Put16(central, kMethodStored);
            Put16(central, e.time);
            Put16(central, e.date);
            Put32(central, e.crc);
            Put32(central, e.size);
            Put32(central, e.size);
            Put16(central, static_cast<std::uint16_t>(e.name.size()));
            Put16(central, 0); // extra
            Put16(central, 0); // comment
            Put16(central, 0); // disk
            Put16(central, 0); // internal attributes
            Put32(central, 0); // external attributes
            Put32(central, e.offset);
            central.insert(central.end(), e.name.begin(), e.name.end());
        }
        if (offset + central.size() > kMaxPlain)
        {
            out.close();
            fs::remove(temp, ec);
            return "The project is too big for a plain zip (over 4 GB).";
        }
        std::vector<char> end;
        Put32(end, kEndSig);
        Put16(end, 0); // this disk
        Put16(end, 0); // disk with the central directory
        Put16(end, static_cast<std::uint16_t>(entries.size()));
        Put16(end, static_cast<std::uint16_t>(entries.size()));
        Put32(end, static_cast<std::uint32_t>(central.size()));
        Put32(end, static_cast<std::uint32_t>(offset));
        Put16(end, 0); // comment
        out.write(central.data(), static_cast<std::streamsize>(central.size()));
        out.write(end.data(), static_cast<std::streamsize>(end.size()));
        out.close();
        if (!out)
        {
            fs::remove(temp, ec);
            return "Could not write the zip there.";
        }
        fs::rename(temp, zipFile, ec); // replaces an existing file (the Save dialog asked first)
        if (ec)
        {
            fs::remove(zipFile, ec);
            fs::rename(temp, zipFile, ec);
        }
        if (ec)
        {
            fs::remove(temp, ec);
            return "Could not write the zip there (is it open?).";
        }
        return {};
    }
}
