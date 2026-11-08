#include "GameFont.h"
#include "FontLogic.h"
#include "InflateLogic.h"

#include <fstream>
#include <Windows.h>
#undef ERROR

namespace ngvr::gamefont
{
    namespace
    {
        std::filesystem::path DataFolder()
        {
            wchar_t exe[MAX_PATH]{};
            const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
            if (n == 0 || n >= MAX_PATH) return std::filesystem::path(L"Data");
            return std::filesystem::path(exe).parent_path() / L"Data";
        }

        std::optional<font::Bytes> ReadLoose(const std::filesystem::path& a_path)
        {
            std::ifstream in(a_path, std::ios::binary);
            if (!in) return std::nullopt;
            font::Bytes b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (b.empty()) return std::nullopt;
            return b;
        }

        // a_name, such as Interface\fonts_en.swf, from a general BA2, inflated if it's packed.
        std::optional<font::Bytes> ReadArchived(const std::filesystem::path& a_archive, std::string_view a_name)
        {
            std::ifstream in(a_archive, std::ios::binary);
            if (!in) return std::nullopt;
            auto read = [&in](std::uint64_t a_at, std::size_t a_n, std::uint8_t* a_out) {
                in.clear();
                in.seekg(static_cast<std::streamoff>(a_at));
                in.read(reinterpret_cast<char*>(a_out), static_cast<std::streamsize>(a_n));
                return static_cast<std::size_t>(in.gcount()) == a_n;
            };
            const auto entry = font::FindInArchive(read, a_name);
            if (!entry || entry->size == 0 || entry->size > (64u << 20)) return std::nullopt;
            font::Bytes raw(entry->packed ? entry->packed : entry->size);
            if (!read(entry->offset, raw.size(), raw.data())) return std::nullopt;
            if (!entry->packed) return raw;
            font::Bytes out;
            if (!inflate::Zlib(raw, entry->size, out) || out.size() != entry->size) return std::nullopt;
            return out;
        }
    }

    std::vector<std::uint8_t> Load(std::string_view a_name)
    {
        const auto data = DataFolder();
        const auto archive = data / L"Fallout4 - Interface.ba2";
        auto file = [&](std::string_view a_inData, std::string& a_from) -> std::optional<font::Bytes> {
            std::string relative(a_inData);
            std::ranges::replace(relative, '\\', '/');
            if (auto b = ReadLoose(data / std::filesystem::path(relative))) { a_from = "a loose file"; return b; }
            a_from = archive.filename().string();
            return ReadArchived(archive, a_inData);
        };
        std::string from;
        const auto configText = file("Interface\\FontConfig.txt", from);
        if (!configText) {
            REX::WARN("game font: no Interface\\FontConfig.txt, loose under {} or in {}", data.string(), archive.filename().string());
            return {};
        }
        const auto config = font::ReadFontConfig(std::string_view(reinterpret_cast<const char*>(configText->data()), configText->size()));
        const std::string want = font::FontFor(config, a_name);
        for (const auto& library : config.libraries) {
            const auto movie = file(library, from);
            if (!movie) { REX::WARN("game font: FontConfig.txt names {}, but it's neither loose nor in {}", library, archive.filename().string()); continue; }
            const auto body = font::MovieBody(*movie, inflate::Zlib);
            if (!body) { REX::WARN("game font: {} ({}) doesn't read as a Flash movie", library, from); continue; }
            const auto fonts = font::FontsIn(*body);
            for (const auto& f : fonts) {
                if (f.name != want) continue;
                auto ttf = font::BuildTrueType(f);
                REX::INFO("game font: {} is {}, from {} ({}): {} glyphs, ascent {} and descent {} of {}; {} bytes as TrueType", a_name, want, library, from,
                    f.glyphs.size(), f.ascent, f.descent, f.unitsPerEm, ttf.size());
                return ttf;
            }
            std::string names;
            for (const auto& f : fonts) names += (names.empty() ? "" : ", ") + f.name;
            REX::INFO("game font: {} has {}, not {}", library, names.empty() ? "no fonts" : names, want);
        }
        REX::WARN("game font: {} ({}) isn't in any of the {} font movies FontConfig.txt names", a_name, want, config.libraries.size());
        return {};
    }
}
