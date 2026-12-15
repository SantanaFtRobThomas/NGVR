#pragma once
// all on the render thread
#include "McmLogic.h"

#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::mcm
{
    struct Mod
    {
        std::string                        folder;
        Config                             config;
        std::string                        problem;          // why its menu couldn't be read; empty if it was
        std::map<std::string, std::string> words;
        std::map<std::string, std::string> defaults;         // settings.ini, "section.key" in lower case
        std::map<std::string, std::string> values;
        std::string                        settingsFile;
        std::string                        writeProblem;     // why the Settings file won't be written, if it won't
        std::vector<std::string>           missingPlugins;
    };

    void Load();
    const std::vector<Mod>& Mods();

    std::string ValueOf(const Mod& a_mod, const Item& a_item);
    std::string DefaultOf(const Mod& a_mod, const Item& a_item);
    bool Set(std::size_t a_mod, const Item& a_item, const std::string& a_value);
    std::string Words(const Mod& a_mod, std::string_view a_text, bool a_html = false);
    std::vector<std::string> FilesFor(const Item& a_item);
}
