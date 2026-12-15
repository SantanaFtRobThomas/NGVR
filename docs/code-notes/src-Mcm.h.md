# Comments from src/Mcm.h

Every comment taken out of `src/Mcm.h` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 2**, before `#include "McmLogic.h"`:

Mcm.h - the mods' MCM menus, read from their files for the settings menu's MCM tab ([Menu] bMcm; the format in McmLogic.h). Each mod
folder under [Menu] sMcmFolder's Config with a config.json is a menu; its defaults come from settings.ini beside it, the player's
values from Settings\<modName>.ini, its words from its translation files ([Menu] sMcmLanguage). A change is written into that
Settings file at once, as MCM writes it, each other byte kept and in the file's own encoding; before its first change the file is
copied, once ever, into NGVR-MCM-backup beside NGVR.ini. A modName that isn't a plain file name is refused, as it names that file. A mod reads the file when it does: FallUI's menus as they open, XDI and others
maybe only at the next start. Mods that read their settings through MCM's own Papyrus functions, or wait for its change event, get
nothing from here without MCM's DLL, and with it MCM may hold its own copy until the game restarts. All on the render thread.

**Line 21**, after `std::string                        folder;`: its folder under Config

**Line 24**, after `std::map<std::string, std::string> words;`: its translations

**Line 26**, after `std::map<std::string, std::string> values;`: Settings\<modName>.ini

**Line 27**, after `std::string                        settingsFile;`: that file, as it'd be named in a message

**Line 28**, after `std::string                        writeProblem;`: why that file won't be written, if it won't

**Line 29**, after `std::vector<std::string>           missingPlugins;`: its pluginRequirements the game hasn't loaded

**Line 32**, before `void Load();`:

Every mod's menu read again from its files. The menu calls it as the MCM tab first shows after the menu opens.

**Line 36**, before `std::string ValueOf(const Mod& a_mod, const Item& a_item);`:

A setting's value now: the player's, else its default, else empty. And its default alone.

**Line 39**, before `bool Set(std::size_t a_mod, const Item& a_item, const std::string& a_value);`:

Writes a setting into the mod's Settings file and logs it; false, with the reason logged, if it wasn't written.

**Line 41**, before `std::string Words(const Mod& a_mod, std::string_view a_text, bool a_html = false);`:

A text as the menu shows it: translated from the mod's words, and as plain text if a_html.

**Line 43**, before `std::vector<std::string> FilesFor(const Item& a_item);`:

A dropdownFiles' choices: the files in its folder (from the game's) that match its mask, sorted.
