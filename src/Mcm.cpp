#include "Mcm.h"
#include "Config.h"

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <set>
#include <system_error>

namespace ngvr::mcm
{
    namespace
    {
        std::vector<Mod>      g_mods;
        std::set<std::string> g_backedUp;   // the Settings files copied this session before their first change

        constexpr std::uintmax_t kMostBytes = 4u << 20;   // a config, settings or translation file bigger than this isn't read

        // A file's bytes, or nothing if it isn't there, is too big or can't be read.
        std::optional<std::string> ReadFile(const std::filesystem::path& a_path, std::string* a_why = nullptr)
        {
            std::error_code ec;
            const auto size = std::filesystem::file_size(a_path, ec);
            if (ec) { if (a_why) *a_why = "not there"; return std::nullopt; }
            if (size > kMostBytes) { if (a_why) *a_why = std::format("{} bytes, more than {}", size, kMostBytes); return std::nullopt; }
            std::ifstream in(a_path, std::ios::binary);
            if (!in) { if (a_why) *a_why = "can't be opened"; return std::nullopt; }
            return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        }

        std::filesystem::path Root() { return std::filesystem::path(GetSettings().mcmFolder); }
        // The game's Data folder: sMcmFolder's parent ("Data\MCM" by default).
        std::filesystem::path DataFolder() { return Root().parent_path(); }

        std::filesystem::path SettingsPathOf(const Mod& a_mod) { return Root() / "Settings" / (a_mod.config.modName + ".ini"); }

        // The mod's words: Interface\Translations\<modName>_<language>.txt, as the game's translations are kept, then any
        // *_<language>.txt in its Config folder's Translation folder (FallUI's and FIS's), the first file read for a key winning.
        void ReadWords(Mod& a_mod)
        {
            const auto language = config::lower(GetSettings().mcmLanguage);
            const auto add = [&](const std::filesystem::path& a_path) {
                if (auto bytes = ReadFile(a_path)) {
                    for (auto& [k, v] : ReadTranslations(Decode(*bytes).utf8)) a_mod.words.try_emplace(k, std::move(v));
                }
            };
            add(DataFolder() / "Interface" / "Translations" / (a_mod.config.modName + "_" + language + ".txt"));
            std::error_code ec;
            const auto folder = Root() / "Config" / a_mod.folder / "Translation";
            std::vector<std::filesystem::path> files;
            for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
                const auto name = config::lower(it->path().filename().string());
                const auto tail = "_" + language + ".txt";
                if (name.size() > tail.size() && name.compare(name.size() - tail.size(), tail.size(), tail) == 0) files.push_back(it->path());
            }
            std::sort(files.begin(), files.end());
            for (const auto& f : files) add(f);
        }

        // The Settings file's values, and whether it would be written back unchanged: decoded and encoded again it must be the same
        // bytes, and setting each of its values to itself must leave it as it is.
        void ReadValues(Mod& a_mod)
        {
            const auto path = SettingsPathOf(a_mod);
            a_mod.settingsFile = (std::filesystem::path("MCM") / "Settings" / path.filename()).string();
            std::string why;
            const auto bytes = ReadFile(path, &why);
            if (!bytes) {
                if (why != "not there") a_mod.writeProblem = std::format("{} {}", a_mod.settingsFile, why);
                return;   // none yet: made at the first change
            }
            const auto text = Decode(*bytes);
            if (Encode(text.utf8, text.encoding) != *bytes) {
                a_mod.writeProblem = std::format("{} doesn't read back as the same bytes", a_mod.settingsFile);
                REX::WARN("mcm: {}: {}; its values are shown, not changed", a_mod.config.modName, a_mod.writeProblem);
            }
            a_mod.values = ReadIni(text.utf8);
            if (!a_mod.writeProblem.empty()) return;
            for (const auto& [name, value] : a_mod.values) {
                const auto dot = name.rfind('.');
                const auto same = SetIni(text.utf8, name.substr(0, dot), name.substr(dot + 1), value);
                if (!same || *same != text.utf8) {
                    a_mod.writeProblem = std::format("{} wouldn't keep its other settings as they are ({})", a_mod.settingsFile, name);
                    REX::WARN("mcm: {}: {}; its values are shown, not changed", a_mod.config.modName, a_mod.writeProblem);
                    return;
                }
            }
            REX::INFO("mcm: {}: {} reads and writes back unchanged ({}, {} settings)", a_mod.config.modName, a_mod.settingsFile,
                text.encoding == Encoding::Utf16Le ? "UTF-16" : text.encoding == Encoding::Utf8Bom ? "UTF-8 with its mark" : "UTF-8", a_mod.values.size());
        }

        void CheckPlugins(Mod& a_mod)
        {
            auto* const data = RE::TESDataHandler::GetSingleton();
            if (!data) return;
            for (const auto& p : a_mod.config.plugins)
                if (!data->LookupLoadedModByName(p) && !data->LookupLoadedLightModByName(p)) a_mod.missingPlugins.push_back(p);
        }

        std::string Lookup(const std::map<std::string, std::string>& a_map, const Item& a_item)
        {
            const auto it = a_map.find(config::lower(a_item.section) + "." + config::lower(a_item.key));
            return it == a_map.end() ? std::string{} : it->second;
        }
    }

    void Load()
    {
        g_mods.clear();
        std::error_code ec;
        const auto configs = Root() / "Config";
        std::vector<std::filesystem::path> folders;
        for (std::filesystem::directory_iterator it(configs, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_directory()) folders.push_back(it->path());
        if (ec) REX::WARN("mcm: {} can't be listed: {}", configs.string(), ec.message());
        std::sort(folders.begin(), folders.end());
        for (const auto& folder : folders) {
            const auto jsonPath = folder / "config.json";
            if (!std::filesystem::exists(jsonPath, ec)) continue;   // a folder of settings only, as FallUI's layout export
            Mod mod;
            mod.folder = folder.filename().string();
            std::string why;
            const auto bytes = ReadFile(jsonPath, &why);
            std::optional<Json> json;
            std::optional<Config> config;
            if (!bytes) mod.problem = "config.json " + why;
            else if (json = ParseJson(Decode(*bytes).utf8, why); !json) mod.problem = "config.json: " + why;
            else if (config = ConfigOf(*json, why); !config) mod.problem = "config.json: " + why;
            if (!mod.problem.empty()) {
                mod.config.modName = mod.config.displayName = mod.folder;
                REX::WARN("mcm: {}: {}", mod.folder, mod.problem);
                g_mods.push_back(std::move(mod));
                continue;
            }
            mod.config = std::move(*config);
            if (const auto defaults = ReadFile(folder / "settings.ini")) mod.defaults = ReadIni(Decode(*defaults).utf8);
            ReadWords(mod);
            ReadValues(mod);
            CheckPlugins(mod);
            std::size_t controls = 0;
            for (const auto& page : mod.config.pages) controls += page.items.size();
            REX::INFO("mcm: {} ('{}'): {} pages, {} controls, {} defaults, {} set, {} words{}", mod.config.modName, mod.config.displayName, mod.config.pages.size(),
                controls, mod.defaults.size(), mod.values.size(), mod.words.size(), mod.missingPlugins.empty() ? std::string{} : ", needs plugins not loaded");
            g_mods.push_back(std::move(mod));
        }
        REX::INFO("mcm: {} menus in {}", g_mods.size(), configs.string());
    }

    const std::vector<Mod>& Mods() { return g_mods; }

    std::string ValueOf(const Mod& a_mod, const Item& a_item)
    {
        const auto key = config::lower(a_item.section) + "." + config::lower(a_item.key);
        if (const auto it = a_mod.values.find(key); it != a_mod.values.end()) return it->second;
        return Lookup(a_mod.defaults, a_item);
    }

    std::string DefaultOf(const Mod& a_mod, const Item& a_item) { return Lookup(a_mod.defaults, a_item); }

    bool Set(std::size_t a_mod, const Item& a_item, const std::string& a_value)
    {
        if (a_mod >= g_mods.size()) return false;
        auto& mod = g_mods[a_mod];
        const auto name = a_item.id;
        if (!mod.writeProblem.empty()) {
            REX::WARN("mcm: {} {} not set to '{}': {}", mod.config.modName, name, a_value, mod.writeProblem);
            return false;
        }
        const auto path = SettingsPathOf(mod);
        // The file as it is now, in case something else wrote it since it was read.
        std::string why;
        const auto bytes = ReadFile(path, &why);
        if (!bytes && why != "not there") {
            REX::WARN("mcm: {} {} not set: {} {}", mod.config.modName, name, mod.settingsFile, why);
            return false;
        }
        const auto text = bytes ? Decode(*bytes) : Text{ {}, Encoding::Utf8 };
        if (bytes && Encode(text.utf8, text.encoding) != *bytes) {
            mod.writeProblem = std::format("{} doesn't read back as the same bytes", mod.settingsFile);
            REX::WARN("mcm: {} {} not set: {}", mod.config.modName, name, mod.writeProblem);
            return false;
        }
        const auto next = SetIni(text.utf8, a_item.section, a_item.key, a_value);
        if (!next) {
            REX::WARN("mcm: {} {} not set: '{}' wouldn't read back from an INI", mod.config.modName, name, a_value);
            return false;
        }
        std::error_code ec;
        if (bytes && g_backedUp.insert(path.string()).second) {
            const auto backups = PluginFile(L"NGVR-MCM-backup");
            std::filesystem::create_directories(backups, ec);
            const auto copy = backups / path.filename();
            if (!std::filesystem::exists(copy, ec)) {   // the first one kept: the file as it was before NGVR ever changed it
                std::filesystem::copy_file(path, copy, ec);
                if (ec) REX::WARN("mcm: couldn't keep a copy of {} in {}: {}", mod.settingsFile, backups.string(), ec.message());
                else REX::INFO("mcm: kept a copy of {} as it was in {}", mod.settingsFile, copy.string());
            }
        }
        std::filesystem::create_directories(path.parent_path(), ec);
        auto temp = path;
        temp += ".ngvr-new";
        {
            const auto out = Encode(*next, text.encoding);
            std::ofstream file(temp, std::ios::binary | std::ios::trunc);
            file.write(out.data(), static_cast<std::streamsize>(out.size()));
            if (!file) {
                REX::WARN("mcm: {} {} not set: {} couldn't be written", mod.config.modName, name, temp.string());
                return false;
            }
        }
        std::filesystem::rename(temp, path, ec);
        if (ec) {
            REX::WARN("mcm: {} {} not set: {} couldn't be replaced: {}", mod.config.modName, name, mod.settingsFile, ec.message());
            std::filesystem::remove(temp, ec);
            return false;
        }
        const auto was = ValueOf(mod, a_item);
        mod.values[config::lower(a_item.section) + "." + config::lower(a_item.key)] = a_value;
        REX::INFO("mcm: set {} {} from '{}' to '{}' in {}", mod.config.modName, name, was, a_value, mod.settingsFile);
        return true;
    }

    std::string Words(const Mod& a_mod, std::string_view a_text, bool a_html)
    {
        auto out = Translate(a_text, a_mod.words);
        return a_html ? PlainText(out) : out;
    }

    std::vector<std::string> FilesFor(const Item& a_item)
    {
        std::vector<std::string> out;
        if (a_item.path.empty()) return out;
        std::string folder = a_item.path;
        std::replace(folder.begin(), folder.end(), '/', '\\');
        std::error_code ec;
        for (std::filesystem::directory_iterator it(std::filesystem::path(folder), ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            const auto name = it->path().filename().string();
            if (a_item.mask.empty() || MatchMask(name, a_item.mask)) out.push_back(name);
        }
        std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) { return config::lower(a) < config::lower(b); });
        return out;
    }
}
