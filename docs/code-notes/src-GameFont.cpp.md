# Comments from src/GameFont.cpp

The comments taken out of `src/GameFont.cpp` in the cleanup of 15 December 2026, word for word as they stood at f2781df, each with its line there and the code line it was beside. History: the code may have changed since.

**Line 30**, before `std::optional<font::Bytes> ReadArchived(const std::filesystem::path& a_archive, std::string_view a_name)`:

a_name, such as Interface\fonts_en.swf, from a general BA2, inflated if it's packed.
