#pragma once
// Mcm.h - the mods' MCM menus, read from their files for the settings menu's MCM tab ([Menu] bMcm; the format in McmLogic.h). Each mod
// folder under [Menu] sMcmFolder's Config with a config.json is a menu; its defaults come from settings.ini beside it, the player's
// values from Settings\<modName>.ini, its words from its translation files ([Menu] sMcmLanguage). A change is written into that
// Settings file at once, as MCM writes it, each other byte kept and in the file's own encoding; before its first change the file is
// copied, once ever, into NGVR-MCM-backup beside NGVR.ini. A modName that isn't a plain file name is refused, as it names that file. A mod reads the file when it does: FallUI's menus as they open, XDI and others
// maybe only at the next start. Mods that read their settings through MCM's own Papyrus functions, or wait for its change event, get
// nothing from here without MCM's DLL, and with it MCM may hold its own copy until the game restarts. All on the render thread.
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
        std::string                        folder;           // its folder under Config
        Config                             config;
        std::string                        problem;          // why its menu couldn't be read; empty if it was
        std::map<std::string, std::string> words;            // its translations
        std::map<std::string, std::string> defaults;         // settings.ini, "section.key" in lower case
        std::map<std::string, std::string> values;           // Settings\<modName>.ini
        std::string                        settingsFile;     // that file, as it'd be named in a message
        std::string                        writeProblem;     // why that file won't be written, if it won't
        std::vector<std::string>           missingPlugins;   // its pluginRequirements the game hasn't loaded
    };

    // Every mod's menu read again from its files. The menu calls it as the MCM tab first shows after the menu opens.
    void Load();
    const std::vector<Mod>& Mods();

    // A setting's value now: the player's, else its default, else empty. And its default alone.
    std::string ValueOf(const Mod& a_mod, const Item& a_item);
    std::string DefaultOf(const Mod& a_mod, const Item& a_item);
    // Writes a setting into the mod's Settings file and logs it; false, with the reason logged, if it wasn't written.
    bool Set(std::size_t a_mod, const Item& a_item, const std::string& a_value);
    // A text as the menu shows it: translated from the mod's words, and as plain text if a_html.
    std::string Words(const Mod& a_mod, std::string_view a_text, bool a_html = false);
    // A dropdownFiles' choices: the files in its folder (from the game's) that match its mask, sorted.
    std::vector<std::string> FilesFor(const Item& a_item);
}
