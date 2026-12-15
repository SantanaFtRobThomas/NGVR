# Comments from src/Mcm.cpp

The comments taken out of `src/Mcm.cpp` in the cleanup of 15 December 2026, word for word as they stood at 4ba07ca, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 20**, before `std::optional<std::string> ReadFile(const std::filesystem::path& a_path, std::string* a_why = nullptr)`:

A file's bytes, or nothing if it isn't there, is too big or can't be read.

**Line 33**, before `std::filesystem::path DataFolder() { return Root().parent_path(); }`:

The game's Data folder: sMcmFolder's parent ("Data\MCM" by default).

**Line 38**, before `void ReadWords(Mod& a_mod)`:

The mod's words: Interface\Translations\<modName>_<language>.txt, as the game's translations are kept, then any
*_<language>.txt in its Config folder's Translation folder (FallUI's and FIS's), the first file read for a key winning.

**Line 61**, before `void ReadValues(Mod& a_mod)`:

The Settings file's values, and whether it would be written back unchanged: decoded and encoded again it must be the same
bytes, and setting each of its values to itself must leave it as it is.

**Line 171**, before `std::string why;`:

The file as it is now, in case something else wrote it since it was read.
