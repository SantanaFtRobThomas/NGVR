#pragma once
// ConfigLogic.h - the INI reader, pure: no Windows, no game. Tested in tests/ConfigTests.cpp.
//
// Format: [Section] headers, key=value lines, ';' or '#' comments (whole-line, or trailing after whitespace), whitespace trimmed,
// keys matched without case. A key not in the file (or unparsable) keeps its code default, and every key the code
// asks for is remembered with its default and type, so the whole schema can be written out as a documented INI.
#include <algorithm>
#include <cctype>
#include <charconv>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ngvr::config
{
    inline std::string lower(std::string_view s)
    {
        std::string r(s);
        for (auto& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return r;
    }

    inline std::string_view trim(std::string_view s)
    {
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
        while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
        return s;
    }

    // Parsed file: "section.key" (lower case) -> raw value text.
    struct Values
    {
        std::map<std::string, std::string> entries;
        std::vector<std::string>           problems;  // lines that were neither a header, a pair, nor empty

        void parse(std::string_view text)
        {
            std::string section;
            std::size_t lineNo = 0;
            while (!text.empty()) {
                ++lineNo;
                const auto nl = text.find('\n');
                std::string_view line = text.substr(0, nl);
                text.remove_prefix(nl == std::string_view::npos ? text.size() : nl + 1);
                if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
                // A comment starts at ';' or '#' at the line's start or after whitespace, so "a; b" is a value.
                for (std::size_t c = 0; c < line.size(); ++c) {
                    if ((line[c] == ';' || line[c] == '#') && (c == 0 || line[c - 1] == ' ' || line[c - 1] == '\t')) {
                        line = line.substr(0, c);
                        break;
                    }
                }
                line = trim(line);
                if (line.empty()) continue;
                if (line.front() == '[') {
                    const auto e = line.find(']');
                    if (e == std::string_view::npos) { problems.push_back("line " + std::to_string(lineNo) + ": unterminated section"); continue; }
                    section = lower(trim(line.substr(1, e - 1)));
                    continue;
                }
                const auto eq = line.find('=');
                if (eq == std::string_view::npos) { problems.push_back("line " + std::to_string(lineNo) + ": not key=value"); continue; }
                entries[section + "." + lower(trim(line.substr(0, eq)))] = std::string(trim(line.substr(eq + 1)));
            }
        }

        const std::string* find(std::string_view section, std::string_view key) const
        {
            const auto it = entries.find(lower(section) + "." + lower(key));
            return it == entries.end() ? nullptr : &it->second;
        }
    };

    inline bool parseBool(std::string_view v, bool& out)
    {
        const auto l = lower(trim(v));
        if (l == "1" || l == "true" || l == "yes" || l == "on") { out = true; return true; }
        if (l == "0" || l == "false" || l == "no" || l == "off") { out = false; return true; }
        return false;
    }

    inline bool parseInt(std::string_view v, int& out)
    {
        v = trim(v);
        const auto r = std::from_chars(v.data(), v.data() + v.size(), out);
        return r.ec == std::errc{} && r.ptr == v.data() + v.size();
    }

    inline bool parseFloat(std::string_view v, float& out)
    {
        v = trim(v);
        if (v.empty()) return false;
        // from_chars for float isn't universal across standard libraries; strtof is, and we check the whole string was used.
        std::string s(v);
        char* end = nullptr;
        const float f = std::strtof(s.c_str(), &end);
        if (end != s.c_str() + s.size()) return false;
        out = f;
        return true;
    }

    // One setting the code asked for: its place, default and what was read, for logging and for writing the schema.
    struct Record
    {
        std::string section, key, type, defaultText, valueText;
        bool        fromFile = false, parseError = false;
    };

    class Reader
    {
    public:
        explicit Reader(const Values& v) : m_values(v) {}

        bool getBool(std::string_view section, std::string_view key, bool def)
        {
            bool out = def;
            note(section, key, "bool", def ? "1" : "0", [&](std::string_view t) { return parseBool(t, out); });
            return out;
        }
        int getInt(std::string_view section, std::string_view key, int def)
        {
            int out = def;
            note(section, key, "int", std::to_string(def), [&](std::string_view t) { return parseInt(t, out); });
            return out;
        }
        float getFloat(std::string_view section, std::string_view key, float def)
        {
            float out = def;
            char buf[32];
            std::snprintf(buf, sizeof buf, "%g", static_cast<double>(def));
            note(section, key, "float", buf, [&](std::string_view t) { return parseFloat(t, out); });
            return out;
        }
        std::string getString(std::string_view section, std::string_view key, std::string_view def)
        {
            std::string out(def);
            note(section, key, "string", std::string(def), [&](std::string_view t) { out = std::string(t); return true; });
            return out;
        }

        const std::vector<Record>& records() const { return m_records; }

    private:
        template <class F>
        void note(std::string_view section, std::string_view key, const char* type, std::string def, F&& parse)
        {
            Record r{ std::string(section), std::string(key), type, def, def };
            if (const auto* raw = m_values.find(section, key)) {
                r.fromFile = true;
                r.valueText = *raw;
                if (!parse(*raw)) { r.parseError = true; r.valueText = def; }
            }
            m_records.push_back(std::move(r));
        }

        const Values&       m_values;
        std::vector<Record> m_records;
    };
}
