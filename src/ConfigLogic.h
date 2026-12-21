#pragma once
#include <algorithm>
#include <cctype>
#include <charconv>
#include <map>
#include <optional>
#include <functional>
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

    inline std::size_t CommentStart(std::string_view a_line)
    {
        for (std::size_t c = 0; c < a_line.size(); ++c)
            if ((a_line[c] == ';' || a_line[c] == '#') && (c == 0 || a_line[c - 1] == ' ' || a_line[c - 1] == '\t')) return c;
        return a_line.size();
    }

    struct Values
    {
        std::map<std::string, std::string> entries;
        std::vector<std::string>           problems;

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
                // a comment needs ';' or '#' at the line's start or after whitespace, so "a; b" stays a value
                line = trim(line.substr(0, CommentStart(line)));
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

        void set(std::string_view section, std::string_view key, std::string value) { entries[lower(section) + "." + lower(key)] = std::move(value); }
    };

    inline std::vector<std::string> ChangedEntries(const Values& a_was, const Values& a_now)
    {
        std::vector<std::string> out;
        for (const auto& [name, value] : a_now.entries)
            if (const auto it = a_was.entries.find(name); it == a_was.entries.end() || it->second != value) out.push_back(name);
        for (const auto& [name, value] : a_was.entries)
            if (a_now.entries.find(name) == a_now.entries.end()) out.push_back(name);
        return out;
    }

    // every line setting the key changes, since the last one read is the one that counts
    inline std::optional<std::string> WithValue(std::string_view a_text, std::string_view a_section, std::string_view a_key, std::string_view a_value)
    {
        if (a_value.find_first_of("\r\n") != std::string_view::npos || trim(a_value) != a_value) return std::nullopt;
        const std::string section = lower(trim(a_section)), key = lower(trim(a_key));
        const std::string_view eol = a_text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
        std::string out;
        out.reserve(a_text.size() + a_key.size() + a_value.size() + 8);
        std::string current;
        bool found = false, sawSection = false;
        std::size_t insertAt = std::string::npos;   // in out: after the last line of the section's last setting, or its header
        std::string_view text = a_text;
        while (!text.empty()) {
            const auto nl = text.find('\n');
            const std::string_view whole = text.substr(0, nl == std::string_view::npos ? text.size() : nl + 1);
            text.remove_prefix(whole.size());
            std::string_view content = whole;
            if (!content.empty() && content.back() == '\n') content.remove_suffix(1);
            if (!content.empty() && content.back() == '\r') content.remove_suffix(1);
            const std::string_view ending = whole.substr(content.size());
            const std::size_t comment = CommentStart(content);
            const std::string_view meaning = trim(content.substr(0, comment));
            if (!meaning.empty() && meaning.front() == '[') {
                if (const auto e = meaning.find(']'); e != std::string_view::npos) {
                    current = lower(trim(meaning.substr(1, e - 1)));
                    if (current == section) { sawSection = true; out.append(whole); insertAt = out.size(); continue; }
                }
            }
            const auto eq = meaning.empty() ? std::string_view::npos : content.find('=');
            if (current == section && eq != std::string_view::npos && eq < comment) {
                if (lower(trim(content.substr(0, eq))) == key) {
                    std::size_t begin = eq + 1, end = comment;
                    while (begin < end && (content[begin] == ' ' || content[begin] == '\t')) ++begin;
                    while (end > begin && (content[end - 1] == ' ' || content[end - 1] == '\t')) --end;
                    if (begin == end) begin = end = eq + 1;   // no value: the new one goes straight after the '=', the spacing stays before the comment
                    out.append(content.substr(0, begin));
                    out.append(a_value);
                    if (end == comment && comment < content.size()) out.push_back(' ');   // a comment needs a space before it
                    out.append(content.substr(end));
                    out.append(ending);
                    found = true;
                    insertAt = out.size();
                    continue;
                }
                out.append(whole);
                insertAt = out.size();
                continue;
            }
            out.append(whole);
        }
        if (!found) {
            const std::string line = std::string(trim(a_key)) + "=" + std::string(a_value) + std::string(eol);
            if (sawSection) {
                if (insertAt > 0 && out[insertAt - 1] != '\n') { out.insert(insertAt, eol); insertAt += eol.size(); }
                out.insert(insertAt, line);
            } else {
                if (!out.empty() && out.back() != '\n') out.append(eol);
                out.append("[" + std::string(trim(a_section)) + "]").append(eol).append(line);
            }
        }
        Values check;
        check.parse(out);
        const auto* read = check.find(a_section, a_key);
        if (!read || *read != a_value) return std::nullopt;
        return out;
    }

    inline std::map<std::string, std::string> Comments(std::string_view a_text)
    {
        std::map<std::string, std::string> out;
        std::string section, run, shared;
        bool inRun = false;   // the line before was a comment line
        while (!a_text.empty()) {
            const auto nl = a_text.find('\n');
            std::string_view line = a_text.substr(0, nl);
            a_text.remove_prefix(nl == std::string_view::npos ? a_text.size() : nl + 1);
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            const auto c = CommentStart(line);
            const auto body = trim(line.substr(0, c));
            const auto note = c < line.size() ? trim(line.substr(c + 1)) : std::string_view{};
            if (body.empty()) {
                if (c == line.size()) { run.clear(); shared.clear(); inRun = false; continue; }
                if (!inRun) run.clear();
                if (!run.empty() && !note.empty()) run += ' ';
                run += note;
                inRun = true;
                continue;
            }
            if (body.front() == '[') {
                const auto close = body.find(']');
                section = std::string(trim(body.substr(1, close == std::string_view::npos ? std::string_view::npos : close - 1)));
                run.clear(); shared.clear(); inRun = false;
                continue;
            }
            const auto eq = body.find('=');
            if (inRun) { shared = run; inRun = false; }
            if (eq == std::string_view::npos) continue;
            std::string text = shared;
            if (!note.empty()) { if (!text.empty()) text += ' '; text += note; }
            out[lower(section) + "." + lower(trim(body.substr(0, eq)))] = std::move(text);
        }
        return out;
    }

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
        // from_chars for float isn't in every standard library; strtof is
        std::string s(v);
        char* end = nullptr;
        const float f = std::strtof(s.c_str(), &end);
        if (end != s.c_str() + s.size()) return false;
        out = f;
        return true;
    }

    struct Record
    {
        std::string section, key, type, defaultText, valueText;
        std::string badText;   // with parseError, what the file had, which valueText (the default then) isn't
        bool        fromFile = false, parseError = false;
        bool        atLoad = false;   // read only as the game starts, so a change takes a restart
        bool        dev = false;      // a developer's setting (ConfigDev.h): not in the shipped NGVR.ini, off the menu unless [Menu] bShowDevSettings
    };

    class Reader
    {
    public:
        explicit Reader(const Values& v, const Values* a_shipped = nullptr) : m_values(v), m_shipped(a_shipped) {}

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
            if (listWith) out = listWith(section, key, out);
            return out;
        }

        // compatibility patches' gun lists (Api.cpp) join in here; records keep the file's text so the menu saves only the player's
        std::function<std::string(std::string_view a_section, std::string_view a_key, std::string_view a_value)> listWith;

        const std::vector<Record>& records() const { return m_records; }

    private:
        template <class F>
        void note(std::string_view section, std::string_view key, const char* type, std::string def, F&& parse)
        {
            if (const auto* shipped = m_shipped ? m_shipped->find(section, key) : nullptr; shipped && parse(*shipped)) def = *shipped;
            Record r{ std::string(section), std::string(key), type, def, def };
            if (const auto* raw = m_values.find(section, key)) {
                r.fromFile = true;
                r.valueText = *raw;
                if (!parse(*raw)) { r.parseError = true; r.badText = *raw; r.valueText = def; }
            }
            m_records.push_back(std::move(r));
        }

        const Values&       m_values;
        const Values*       m_shipped;   // the shipped file's values, for a key missing from the player's
        std::vector<Record> m_records;
    };

    // a key under the wrong section otherwise does nothing, said nowhere
    struct Unread
    {
        std::string name, elsewhere;
    };

    inline std::vector<Unread> UnreadKeys(const Values& a_values, const std::vector<Record>& a_records)
    {
        std::vector<Unread> out;
        for (const auto& [name, value] : a_values.entries) {
            const auto dot = name.rfind('.');   // a section may hold dots (HandHud.Health), a key never does
            const std::string_view section = std::string_view(name).substr(0, dot == std::string::npos ? 0 : dot);
            const std::string_view key = dot == std::string::npos ? std::string_view(name) : std::string_view(name).substr(dot + 1);
            const auto same = [&](const Record& r) { return lower(r.section) == section && lower(r.key) == key; };
            if (std::any_of(a_records.begin(), a_records.end(), same)) continue;
            Unread u{ name, {} };
            int found = 0;
            for (const auto& r : a_records)
                if (lower(r.key) == key && (found == 0 || u.elsewhere != "[" + r.section + "] " + r.key)) { ++found; u.elsewhere = "[" + r.section + "] " + r.key; }
            if (found != 1) u.elsewhere.clear();
            out.push_back(std::move(u));
        }
        return out;
    }
}
