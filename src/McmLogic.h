#pragma once
// McmLogic.h - Mod Configuration Menu's files read as MCM reads them, for the settings menu's MCM tab ([Menu] bMcm; Mcm.cpp, Menu.cpp).
// A mod with an MCM menu ships Data\MCM\Config\<mod>\config.json (its pages and controls) and settings.ini (each setting's default);
// what the player changes goes into Data\MCM\Settings\<modName>.ini. A control's id is "key:section", its key in that section of both
// INIs (measured on FallUI's, FIS's and XDI's configs, 2026-11-13: every id of theirs has its default there). MCM's own documentation
// (github.com/Neanka/MCM_0.1_AS3/wiki: Control Types, Display Conditions, Setting Types) names the control types and the group rules:
// a control with "groupCondition" is shown while the controls whose "groupControl" it names are on, by a number or a list (any of them),
// {"OR": [...]}, {"AND": [...]}, or {"ONLY": [...]} (those on, every other group of the page off). It doesn't say when a dropdown or a
// stepper that controls a group is on; here any choice but the first is (inferred: FallUI's and FIS's put "Custom" second and what it
// governs under it).
//
// Everything here is pure, for the tests. These files are untrusted: the parser caps depth and reports where it stopped.
#include "ConfigLogic.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ngvr::mcm
{
    // ---- JSON --------------------------------------------------------------------------------------------------------------------

    struct Json
    {
        enum class Kind { Null, Bool, Number, String, Array, Object };
        Kind                                      kind = Kind::Null;
        bool                                      b = false;
        double                                    n = 0;
        std::string                               s;
        std::vector<Json>                         items;    // an array's
        std::vector<std::pair<std::string, Json>> fields;   // an object's, in the file's order

        const Json* get(std::string_view a_key) const
        {
            for (const auto& [k, v] : fields)
                if (k == a_key) return &v;
            return nullptr;
        }
        // A field's text if it's a string, else a_else.
        std::string text(std::string_view a_key, std::string_view a_else = {}) const
        {
            const auto* v = get(a_key);
            return v && v->kind == Kind::String ? v->s : std::string(a_else);
        }
        std::optional<double> number(std::string_view a_key) const
        {
            const auto* v = get(a_key);
            if (v && v->kind == Kind::Number) return v->n;
            return std::nullopt;
        }
        // true, or a number other than 0 ("html": 1 is as good as true in FallUI's).
        bool truthy() const { return (kind == Kind::Bool && b) || (kind == Kind::Number && n != 0); }
    };

    namespace detail
    {
        inline void AppendUtf8(std::string& a_out, std::uint32_t a_c)
        {
            if (a_c < 0x80) a_out.push_back(static_cast<char>(a_c));
            else if (a_c < 0x800) {
                a_out.push_back(static_cast<char>(0xC0 | (a_c >> 6)));
                a_out.push_back(static_cast<char>(0x80 | (a_c & 0x3F)));
            } else if (a_c < 0x10000) {
                a_out.push_back(static_cast<char>(0xE0 | (a_c >> 12)));
                a_out.push_back(static_cast<char>(0x80 | ((a_c >> 6) & 0x3F)));
                a_out.push_back(static_cast<char>(0x80 | (a_c & 0x3F)));
            } else {
                a_out.push_back(static_cast<char>(0xF0 | (a_c >> 18)));
                a_out.push_back(static_cast<char>(0x80 | ((a_c >> 12) & 0x3F)));
                a_out.push_back(static_cast<char>(0x80 | ((a_c >> 6) & 0x3F)));
                a_out.push_back(static_cast<char>(0x80 | (a_c & 0x3F)));
            }
        }

        struct Parser
        {
            std::string_view t;
            std::size_t      at = 0;
            std::string      error;
            static constexpr int kMaxDepth = 64;

            bool Fail(std::string_view a_what)
            {
                if (!error.empty()) return false;
                std::size_t line = 1, col = 1;
                for (std::size_t i = 0; i < at && i < t.size(); ++i) {
                    if (t[i] == '\n') { ++line; col = 1; }
                    else ++col;
                }
                error = std::string(a_what) + " at line " + std::to_string(line) + ", column " + std::to_string(col);
                return false;
            }
            // Whitespace, and // and /* */ comments, which some hand-written configs carry.
            void Skip()
            {
                while (at < t.size()) {
                    const char c = t[at];
                    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { ++at; continue; }
                    if (c == '/' && at + 1 < t.size() && t[at + 1] == '/') {
                        while (at < t.size() && t[at] != '\n') ++at;
                        continue;
                    }
                    if (c == '/' && at + 1 < t.size() && t[at + 1] == '*') {
                        const auto end = t.find("*/", at + 2);
                        at = end == std::string_view::npos ? t.size() : end + 2;
                        continue;
                    }
                    break;
                }
            }
            bool Hex4(std::uint32_t& a_out)
            {
                if (at + 4 > t.size()) return Fail("a short \\u escape");
                a_out = 0;
                for (int i = 0; i < 4; ++i) {
                    const char c = t[at++];
                    a_out <<= 4;
                    if (c >= '0' && c <= '9') a_out |= static_cast<std::uint32_t>(c - '0');
                    else if (c >= 'a' && c <= 'f') a_out |= static_cast<std::uint32_t>(c - 'a' + 10);
                    else if (c >= 'A' && c <= 'F') a_out |= static_cast<std::uint32_t>(c - 'A' + 10);
                    else return Fail("a bad \\u escape");
                }
                return true;
            }
            bool String(std::string& a_out)
            {
                ++at;   // the opening quote
                while (true) {
                    if (at >= t.size()) return Fail("an unclosed string");
                    const char c = t[at++];
                    if (c == '"') return true;
                    if (c != '\\') { a_out.push_back(c); continue; }
                    if (at >= t.size()) return Fail("an unclosed string");
                    const char e = t[at++];
                    switch (e) {
                    case '"': a_out.push_back('"'); break;
                    case '\\': a_out.push_back('\\'); break;
                    case '/': a_out.push_back('/'); break;
                    case 'b': a_out.push_back('\b'); break;
                    case 'f': a_out.push_back('\f'); break;
                    case 'n': a_out.push_back('\n'); break;
                    case 'r': a_out.push_back('\r'); break;
                    case 't': a_out.push_back('\t'); break;
                    case 'u': {
                        std::uint32_t c1 = 0;
                        if (!Hex4(c1)) return false;
                        if (c1 >= 0xD800 && c1 < 0xDC00 && at + 1 < t.size() && t[at] == '\\' && t[at + 1] == 'u') {
                            at += 2;
                            std::uint32_t c2 = 0;
                            if (!Hex4(c2)) return false;
                            if (c2 >= 0xDC00 && c2 < 0xE000) c1 = 0x10000 + ((c1 - 0xD800) << 10) + (c2 - 0xDC00);
                            else { AppendUtf8(a_out, 0xFFFD); c1 = c2; }
                        }
                        if (c1 >= 0xD800 && c1 < 0xE000) c1 = 0xFFFD;
                        AppendUtf8(a_out, c1);
                        break;
                    }
                    default: return Fail("a bad escape");
                    }
                }
            }
            bool Value(Json& a_out, int a_depth)
            {
                if (a_depth > kMaxDepth) return Fail("nesting deeper than 64");
                Skip();
                if (at >= t.size()) return Fail("the end where a value should be");
                const char c = t[at];
                if (c == '{') {
                    a_out.kind = Json::Kind::Object;
                    ++at;
                    while (true) {
                        Skip();
                        if (at < t.size() && t[at] == '}') { ++at; return true; }   // empty, or after a trailing comma
                        if (at >= t.size() || t[at] != '"') return Fail("a field without a quoted name");
                        std::string key;
                        if (!String(key)) return false;
                        Skip();
                        if (at >= t.size() || t[at] != ':') return Fail("a field without ':'");
                        ++at;
                        Json v;
                        if (!Value(v, a_depth + 1)) return false;
                        a_out.fields.emplace_back(std::move(key), std::move(v));
                        Skip();
                        if (at < t.size() && t[at] == ',') { ++at; continue; }
                        if (at < t.size() && t[at] == '}') { ++at; return true; }
                        return Fail("an object without ',' or '}'");
                    }
                }
                if (c == '[') {
                    a_out.kind = Json::Kind::Array;
                    ++at;
                    while (true) {
                        Skip();
                        if (at < t.size() && t[at] == ']') { ++at; return true; }
                        Json v;
                        if (!Value(v, a_depth + 1)) return false;
                        a_out.items.push_back(std::move(v));
                        Skip();
                        if (at < t.size() && t[at] == ',') { ++at; continue; }
                        if (at < t.size() && t[at] == ']') { ++at; return true; }
                        return Fail("an array without ',' or ']'");
                    }
                }
                if (c == '"') {
                    a_out.kind = Json::Kind::String;
                    return String(a_out.s);
                }
                if (t.substr(at, 4) == "true") { at += 4; a_out.kind = Json::Kind::Bool; a_out.b = true; return true; }
                if (t.substr(at, 5) == "false") { at += 5; a_out.kind = Json::Kind::Bool; return true; }
                if (t.substr(at, 4) == "null") { at += 4; return true; }
                if (c == '-' || (c >= '0' && c <= '9')) {
                    std::size_t end = at + 1;
                    while (end < t.size() && (std::isdigit(static_cast<unsigned char>(t[end])) || t[end] == '.' || t[end] == 'e' || t[end] == 'E' || t[end] == '+' || t[end] == '-')) ++end;
                    double v = 0;
                    const auto r = std::from_chars(t.data() + at, t.data() + end, v);
                    if (r.ec != std::errc{} || r.ptr != t.data() + end) return Fail("a bad number");
                    a_out.kind = Json::Kind::Number;
                    a_out.n = v;
                    at = end;
                    return true;
                }
                return Fail("an unexpected character");
            }
        };
    }

    // The whole text as one JSON value; a_why says where it stopped if it isn't one. A UTF-8 byte order mark is skipped.
    inline std::optional<Json> ParseJson(std::string_view a_text, std::string& a_why)
    {
        if (a_text.substr(0, 3) == "\xEF\xBB\xBF") a_text.remove_prefix(3);
        detail::Parser p{ a_text };
        Json out;
        if (!p.Value(out, 0)) { a_why = p.error; return std::nullopt; }
        p.Skip();
        if (p.at != a_text.size()) { p.Fail("more after the value"); a_why = p.error; return std::nullopt; }
        return out;
    }

    // ---- Text files: UTF-8 (with or without its mark) or UTF-16 little-endian with its mark, as the game's translation files and
    // FallUI's HUD settings are. Each is edited as UTF-8 and written back in its own encoding. -----------------------------------

    enum class Encoding { Utf8, Utf8Bom, Utf16Le };

    struct Text
    {
        std::string utf8;
        Encoding    encoding = Encoding::Utf8;
    };

    inline Text Decode(std::string_view a_bytes)
    {
        Text out;
        if (a_bytes.size() >= 2 && static_cast<unsigned char>(a_bytes[0]) == 0xFF && static_cast<unsigned char>(a_bytes[1]) == 0xFE) {
            out.encoding = Encoding::Utf16Le;
            const std::size_t n = (a_bytes.size() - 2) / 2;
            for (std::size_t i = 0; i < n; ++i) {
                const auto unit = [&](std::size_t a_i) {
                    return static_cast<std::uint32_t>(static_cast<unsigned char>(a_bytes[2 + 2 * a_i])) | (static_cast<std::uint32_t>(static_cast<unsigned char>(a_bytes[3 + 2 * a_i])) << 8);
                };
                std::uint32_t c = unit(i);
                if (c >= 0xD800 && c < 0xDC00 && i + 1 < n && unit(i + 1) >= 0xDC00 && unit(i + 1) < 0xE000) {
                    c = 0x10000 + ((c - 0xD800) << 10) + (unit(i + 1) - 0xDC00);
                    ++i;
                } else if (c >= 0xD800 && c < 0xE000) {
                    c = 0xFFFD;   // a lone surrogate: the round trip will differ, and the file won't be written
                }
                detail::AppendUtf8(out.utf8, c);
            }
            if (a_bytes.size() % 2) out.utf8.push_back('\0');   // an odd last byte: also fails the round trip
            return out;
        }
        if (a_bytes.substr(0, 3) == "\xEF\xBB\xBF") {
            out.encoding = Encoding::Utf8Bom;
            a_bytes.remove_prefix(3);
        }
        out.utf8.assign(a_bytes);
        return out;
    }

    inline std::string Encode(std::string_view a_utf8, Encoding a_encoding)
    {
        if (a_encoding == Encoding::Utf8) return std::string(a_utf8);
        if (a_encoding == Encoding::Utf8Bom) return "\xEF\xBB\xBF" + std::string(a_utf8);
        std::string out = "\xFF\xFE";
        const auto put = [&](std::uint32_t a_unit) {
            out.push_back(static_cast<char>(a_unit & 0xFF));
            out.push_back(static_cast<char>(a_unit >> 8));
        };
        for (std::size_t i = 0; i < a_utf8.size();) {
            const auto b0 = static_cast<unsigned char>(a_utf8[i]);
            std::uint32_t c = 0xFFFD;
            std::size_t   len = 1;
            if (b0 < 0x80) c = b0;
            else if ((b0 >> 5) == 6 && i + 1 < a_utf8.size()) { c = ((b0 & 0x1Fu) << 6) | (static_cast<unsigned char>(a_utf8[i + 1]) & 0x3Fu); len = 2; }
            else if ((b0 >> 4) == 14 && i + 2 < a_utf8.size()) {
                c = ((b0 & 0x0Fu) << 12) | ((static_cast<unsigned char>(a_utf8[i + 1]) & 0x3Fu) << 6) | (static_cast<unsigned char>(a_utf8[i + 2]) & 0x3Fu);
                len = 3;
            } else if ((b0 >> 3) == 30 && i + 3 < a_utf8.size()) {
                c = ((b0 & 0x07u) << 18) | ((static_cast<unsigned char>(a_utf8[i + 1]) & 0x3Fu) << 12) | ((static_cast<unsigned char>(a_utf8[i + 2]) & 0x3Fu) << 6) |
                    (static_cast<unsigned char>(a_utf8[i + 3]) & 0x3Fu);
                len = 4;
            }
            i += len;
            if (c >= 0x10000) {
                c -= 0x10000;
                put(0xD800 + (c >> 10));
                put(0xDC00 + (c & 0x3FF));
            } else {
                put(c);
            }
        }
        return out;
    }

    // ---- INI, as MCM's files are read: a comment is a line starting with ';' or '#', and a value runs to the line's end, so "a ; b"
    // is all value. A key set twice counts at its first, as Windows' own INI reading has it; a change goes to every line that sets it. -

    // "section.key" in lower case to its value.
    inline std::map<std::string, std::string> ReadIni(std::string_view a_text)
    {
        std::map<std::string, std::string> out;
        std::string section;
        while (!a_text.empty()) {
            const auto nl = a_text.find('\n');
            std::string_view line = config::trim(a_text.substr(0, nl));
            a_text.remove_prefix(nl == std::string_view::npos ? a_text.size() : nl + 1);
            if (line.empty() || line.front() == ';' || line.front() == '#') continue;
            if (line.front() == '[') {
                const auto e = line.find(']');
                if (e != std::string_view::npos) section = config::lower(config::trim(line.substr(1, e - 1)));
                continue;
            }
            const auto eq = line.find('=');
            if (eq == std::string_view::npos) continue;
            out.try_emplace(section + "." + config::lower(config::trim(line.substr(0, eq))), std::string(config::trim(line.substr(eq + 1))));
        }
        return out;
    }

    // The text with one setting's value changed and everything else as it was, byte for byte: each line's spacing round the '=', the
    // comments and blank lines, the line endings. A setting the file doesn't have goes after the last setting of its section, or into a
    // new section at the end (with the file's line ending, CRLF for an empty one). Nothing if the value has a line break or space at
    // either end, which wouldn't read back.
    inline std::optional<std::string> SetIni(std::string_view a_text, std::string_view a_section, std::string_view a_key, std::string_view a_value)
    {
        if (a_value.find_first_of("\r\n") != std::string_view::npos || config::trim(a_value) != a_value) return std::nullopt;
        const std::string section = config::lower(config::trim(a_section)), key = config::lower(config::trim(a_key));
        const std::string_view eol = a_text.empty() || a_text.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";
        std::string out;
        out.reserve(a_text.size() + a_key.size() + a_value.size() + 16);
        std::string current;
        bool found = false, sawSection = false;
        std::size_t insertAt = std::string::npos;
        std::string_view text = a_text;
        while (!text.empty()) {
            const auto nl = text.find('\n');
            const std::string_view whole = text.substr(0, nl == std::string_view::npos ? text.size() : nl + 1);
            text.remove_prefix(whole.size());
            std::string_view content = whole;
            if (!content.empty() && content.back() == '\n') content.remove_suffix(1);
            if (!content.empty() && content.back() == '\r') content.remove_suffix(1);
            const std::string_view ending = whole.substr(content.size());
            const std::string_view meaning = config::trim(content);
            if (!meaning.empty() && meaning.front() == '[') {
                if (const auto e = meaning.find(']'); e != std::string_view::npos) {
                    current = config::lower(config::trim(meaning.substr(1, e - 1)));
                    out.append(whole);
                    if (current == section) { sawSection = true; insertAt = out.size(); }
                    continue;
                }
            }
            const bool comment = !meaning.empty() && (meaning.front() == ';' || meaning.front() == '#');
            const auto eq = meaning.empty() || comment ? std::string_view::npos : content.find('=');
            if (current == section && eq != std::string_view::npos) {
                if (config::lower(config::trim(content.substr(0, eq))) == key) {
                    std::size_t begin = eq + 1, end = content.size();
                    while (begin < end && (content[begin] == ' ' || content[begin] == '\t')) ++begin;
                    while (end > begin && (content[end - 1] == ' ' || content[end - 1] == '\t')) --end;
                    if (begin == end) begin = end = eq + 1 + (eq + 1 < content.size() && content[eq + 1] == ' ' ? 1 : 0);
                    out.append(content.substr(0, begin));
                    out.append(a_value);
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
            const std::string line = std::string(config::trim(a_key)) + "=" + std::string(a_value) + std::string(eol);
            if (sawSection) {
                if (insertAt > 0 && out[insertAt - 1] != '\n') { out.insert(insertAt, eol); insertAt += eol.size(); }
                out.insert(insertAt, line);
            } else {
                if (!out.empty() && out.back() != '\n') out.append(eol);
                out.append("[" + std::string(config::trim(a_section)) + "]").append(eol).append(line);
            }
        }
        const auto read = ReadIni(out);
        const auto it = read.find(section + "." + key);
        if (it == read.end() || it->second != a_value) return std::nullopt;
        return out;
    }

    // ---- Words: "$Key" and "${Key}" from the mod's translation files, and HTML text as plain text. -------------------------------

    // A translation file's lines, "$Key<TAB>words": the key with its '$', as written, to the words.
    inline std::map<std::string, std::string> ReadTranslations(std::string_view a_text)
    {
        std::map<std::string, std::string> out;
        while (!a_text.empty()) {
            const auto nl = a_text.find('\n');
            std::string_view line = a_text.substr(0, nl);
            a_text.remove_prefix(nl == std::string_view::npos ? a_text.size() : nl + 1);
            if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
            const auto tab = line.find('\t');
            if (line.empty() || line.front() != '$' || tab == std::string_view::npos) continue;
            out.try_emplace(std::string(line.substr(0, tab)), std::string(line.substr(tab + 1)));
        }
        return out;
    }

    // A key's words, found as written, else ignoring case; else the key without its '$' and with spaces for underscores.
    inline std::string Word(const std::map<std::string, std::string>& a_words, std::string_view a_key)
    {
        if (const auto it = a_words.find(std::string(a_key)); it != a_words.end()) return it->second;
        const auto low = config::lower(a_key);
        for (const auto& [k, v] : a_words)
            if (config::lower(k) == low) return v;
        std::string plain(a_key.substr(a_key.empty() || a_key.front() != '$' ? 0 : 1));
        std::replace(plain.begin(), plain.end(), '_', ' ');
        return plain;
    }

    // A text as shown: the whole of it a key ("$Show_version_notification"), or keys within it ("${Variation}: ${Weapons}").
    inline std::string Translate(std::string_view a_text, const std::map<std::string, std::string>& a_words)
    {
        const auto whole = config::trim(a_text);
        if (whole.size() > 1 && whole.front() == '$' && whole[1] != '{' && whole.find_first_of(" \t") == std::string_view::npos) return Word(a_words, whole);
        std::string out;
        for (std::size_t i = 0; i < a_text.size();) {
            if (a_text[i] == '$' && i + 1 < a_text.size() && a_text[i + 1] == '{') {
                const auto close = a_text.find('}', i + 2);
                if (close != std::string_view::npos) {
                    out += Word(a_words, "$" + std::string(a_text.substr(i + 2, close - i - 2)));
                    i = close + 1;
                    continue;
                }
            }
            out.push_back(a_text[i++]);
        }
        return out;
    }

    // HTML as Flash's text fields take it, as plain text: <br> and the end of a paragraph are line breaks, other tags go, the common
    // entities and numbered ones become their characters, and line breaks at either end go.
    inline std::string PlainText(std::string_view a_html)
    {
        std::string out;
        for (std::size_t i = 0; i < a_html.size();) {
            const char c = a_html[i];
            if (c == '<') {
                const auto close = a_html.find('>', i);
                if (close == std::string_view::npos) { out.append(a_html.substr(i)); break; }
                const auto tag = config::lower(config::trim(a_html.substr(i + 1, close - i - 1)));
                if (tag == "br" || tag == "br/" || tag == "br /" || tag == "/p") out.push_back('\n');
                i = close + 1;
                continue;
            }
            if (c == '&') {
                const auto semi = a_html.find(';', i);
                if (semi != std::string_view::npos && semi - i <= 10) {
                    const auto name = a_html.substr(i + 1, semi - i - 1);
                    std::uint32_t code = 0;
                    bool ok = true;
                    if (name == "amp") code = '&';
                    else if (name == "lt") code = '<';
                    else if (name == "gt") code = '>';
                    else if (name == "quot") code = '"';
                    else if (name == "apos") code = '\'';
                    else if (name == "nbsp") code = ' ';
                    else if (name.size() > 1 && name[0] == '#') {
                        const bool hex = name[1] == 'x' || name[1] == 'X';
                        const auto digits = name.substr(hex ? 2 : 1);
                        ok = !digits.empty() && std::from_chars(digits.data(), digits.data() + digits.size(), code, hex ? 16 : 10).ptr == digits.data() + digits.size() &&
                             code > 0 && code < 0x110000;
                    } else ok = false;
                    if (ok) {
                        detail::AppendUtf8(out, code);
                        i = semi + 1;
                        continue;
                    }
                }
            }
            out.push_back(c);
            ++i;
        }
        const auto first = out.find_first_not_of("\r\n \t");
        if (first == std::string::npos) return {};
        const auto last = out.find_last_not_of("\r\n \t");
        return out.substr(first, last - first + 1);
    }

    // ---- The menu's model ------------------------------------------------------------------------------------------------------

    enum class Control { Text, Section, Spacer, Image, Switcher, HiddenSwitcher, Slider, Stepper, Dropdown, DropdownFiles, TextInput, TextInputInt, TextInputFloat, Hotkey, Button, Positioner, Empty, Other };
    enum class Source { None, ModBool, ModInt, ModFloat, ModString, Other };

    inline Control ControlOf(std::string_view a_type)
    {
        static constexpr std::pair<std::string_view, Control> kTypes[]{ { "text", Control::Text }, { "section", Control::Section }, { "spacer", Control::Spacer },
            { "image", Control::Image }, { "switcher", Control::Switcher }, { "hiddenswitcher", Control::HiddenSwitcher }, { "slider", Control::Slider },
            { "stepper", Control::Stepper }, { "dropdown", Control::Dropdown }, { "dropdownfiles", Control::DropdownFiles }, { "textinput", Control::TextInput },
            { "textinputint", Control::TextInputInt }, { "textinputfloat", Control::TextInputFloat }, { "hotkey", Control::Hotkey }, { "button", Control::Button },
            { "positioner", Control::Positioner }, { "empty", Control::Empty } };
        const auto low = config::lower(a_type);
        for (const auto& [name, c] : kTypes)
            if (low == name) return c;
        return Control::Other;
    }

    inline Source SourceOf(std::string_view a_type)
    {
        const auto low = config::lower(a_type);
        if (low.empty()) return Source::None;
        if (low == "modsettingbool") return Source::ModBool;
        if (low == "modsettingint") return Source::ModInt;
        if (low == "modsettingfloat") return Source::ModFloat;
        if (low == "modsettingstring") return Source::ModString;
        return Source::Other;
    }

    // Who decides whether a control shows: none (always), any of the groups, all of them, or only them on the page.
    struct Condition
    {
        enum class Op { Always, Any, All, Only };
        Op               op = Op::Always;
        std::vector<int> groups;
    };

    inline Condition ConditionOf(const Json& a_j)
    {
        Condition out;
        const auto ids = [&](const Json& a_list) {
            std::vector<int> v;
            if (a_list.kind == Json::Kind::Number) v.push_back(static_cast<int>(a_list.n));
            for (const auto& x : a_list.items)
                if (x.kind == Json::Kind::Number) v.push_back(static_cast<int>(x.n));
            return v;
        };
        if (a_j.kind == Json::Kind::Number || a_j.kind == Json::Kind::Array) {
            out.op = Condition::Op::Any;
            out.groups = ids(a_j);
        } else if (a_j.kind == Json::Kind::Object && !a_j.fields.empty()) {
            const auto op = config::lower(a_j.fields.front().first);
            out.op = op == "and" ? Condition::Op::All : op == "only" ? Condition::Op::Only : op == "or" ? Condition::Op::Any : Condition::Op::Always;
            if (out.op != Condition::Op::Always) out.groups = ids(a_j.fields.front().second);
        }
        if (out.groups.empty()) out.op = Condition::Op::Always;
        return out;
    }

    // a_on: each group of the page that some control sets, and whether it's on; a group nothing sets is off.
    inline bool Shown(const Condition& a_c, const std::map<int, bool>& a_on)
    {
        const auto on = [&](int a_g) { const auto it = a_on.find(a_g); return it != a_on.end() && it->second; };
        switch (a_c.op) {
        case Condition::Op::Always: return true;
        case Condition::Op::Any: return std::any_of(a_c.groups.begin(), a_c.groups.end(), on);
        case Condition::Op::All: return std::all_of(a_c.groups.begin(), a_c.groups.end(), on);
        case Condition::Op::Only:
            if (!std::all_of(a_c.groups.begin(), a_c.groups.end(), on)) return false;
            for (const auto& [g, v] : a_on)
                if (v && std::find(a_c.groups.begin(), a_c.groups.end(), g) == a_c.groups.end()) return false;
            return true;
        }
        return true;
    }

    struct Item
    {
        Control                  control = Control::Other;
        std::string              type;           // as the file has it
        std::string              text, help;     // as the file has them, before translating
        bool                     html = false;
        std::string              id, key, section;   // id "key:section"
        Source                   source = Source::None;
        std::string              sourceType;     // as the file has it
        std::optional<double>    min, max, step;
        std::vector<std::string> options;
        std::string              path, mask;     // a dropdownFiles' folder, from the game's, and its file pattern
        int                      lines = 1;      // a spacer's
        int                      groupControl = 0;
        Condition                condition;
    };

    struct Page
    {
        std::string       name;
        std::vector<Item> items;
    };

    struct Config
    {
        std::string              modName, displayName;
        std::vector<std::string> plugins;
        std::vector<Page>        pages;   // the first is the mod's own "content", named after it
    };

    inline Item ItemOf(const Json& a_j)
    {
        Item it;
        it.type = a_j.text("type");
        it.control = ControlOf(it.type);
        it.text = a_j.text("text");
        it.help = a_j.text("help");
        if (it.help.empty()) it.help = a_j.text("$help");   // FallUI's: a key alone
        if (const auto* h = a_j.get("html")) it.html = h->truthy();
        it.id = a_j.text("id");
        if (const auto colon = it.id.find(':'); colon != std::string::npos) {
            it.key = it.id.substr(0, colon);
            it.section = it.id.substr(colon + 1);
        }
        if (const auto* vo = a_j.get("valueOptions"); vo && vo->kind == Json::Kind::Object) {
            it.sourceType = vo->text("sourceType");
            it.source = SourceOf(it.sourceType);
            it.min = vo->number("min");
            it.max = vo->number("max");
            it.step = vo->number("step");
            if (const auto* o = vo->get("options"))
                for (const auto& x : o->items)
                    if (x.kind == Json::Kind::String) it.options.push_back(x.s);
            it.path = vo->text("path");
            it.mask = vo->text("mask");
        }
        if (it.source != Source::None && it.key.empty()) it.source = Source::Other;   // a mod setting needs "key:section"
        if (const auto n = a_j.number("numLines")) it.lines = std::clamp(static_cast<int>(*n), 0, 20);
        if (const auto g = a_j.number("groupControl")) it.groupControl = static_cast<int>(*g);
        if (const auto* c = a_j.get("groupCondition")) it.condition = ConditionOf(*c);
        return it;
    }

    // A name that is one file in its folder and nothing more: what modName must be, as it names the Settings file written. No folder
    // separators, no drive, no "." or "..", none of the characters Windows refuses in a name, and no space or dot at its end.
    inline bool PlainFileName(std::string_view a_name)
    {
        if (a_name.empty() || a_name.size() > 128 || a_name == "." || a_name == "..") return false;
        if (a_name.back() == ' ' || a_name.back() == '.') return false;
        for (const char c : a_name)
            if (static_cast<unsigned char>(c) < 0x20 || std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos) return false;
        return true;
    }

    // The mod's menu from its config.json; a_why says what's missing if it isn't one.
    inline std::optional<Config> ConfigOf(const Json& a_j, std::string& a_why)
    {
        if (a_j.kind != Json::Kind::Object) { a_why = "not a JSON object"; return std::nullopt; }
        Config out;
        out.modName = a_j.text("modName");
        out.displayName = a_j.text("displayName", out.modName);
        if (out.modName.empty()) { a_why = "no modName"; return std::nullopt; }
        if (!PlainFileName(out.modName)) { a_why = "modName '" + out.modName + "' isn't a plain file name"; return std::nullopt; }
        if (const auto* p = a_j.get("pluginRequirements"))
            for (const auto& x : p->items)
                if (x.kind == Json::Kind::String) out.plugins.push_back(x.s);
        Page main{ out.displayName, {} };
        if (const auto* c = a_j.get("content"))
            for (const auto& x : c->items)
                if (x.kind == Json::Kind::Object) main.items.push_back(ItemOf(x));
        out.pages.push_back(std::move(main));
        if (const auto* ps = a_j.get("pages"))
            for (const auto& p : ps->items) {
                if (p.kind != Json::Kind::Object) continue;
                Page page{ p.text("pageDisplayName"), {} };
                if (const auto* c = p.get("content"))
                    for (const auto& x : c->items)
                        if (x.kind == Json::Kind::Object) page.items.push_back(ItemOf(x));
                out.pages.push_back(std::move(page));
            }
        return out;
    }

    // A control that sets a group: on with a true switch or any choice but the first (see the top).
    inline bool On(std::string_view a_value)
    {
        float v = 0;
        if (config::parseFloat(a_value, v)) return v != 0;
        const auto low = config::lower(config::trim(a_value));
        return low == "true" || low == "on" || low == "yes";
    }

    // Each group a page's controls set, from their values now (a_valueOf: an item's value text).
    template <class ValueOf>
    std::map<int, bool> Groups(const Page& a_page, ValueOf&& a_valueOf)
    {
        std::map<int, bool> out;
        for (const auto& it : a_page.items)
            if (it.groupControl != 0) out[it.groupControl] = out[it.groupControl] || On(a_valueOf(it));
        return out;
    }

    // ---- Numbers ---------------------------------------------------------------------------------------------------------------

    // Digits after the point in a number as written ("0.01" 2, "5" 0, "1e-3" 3).
    inline int DecimalsIn(std::string_view a_text)
    {
        a_text = config::trim(a_text);
        if (const auto e = a_text.find_first_of("eE"); e != std::string_view::npos) {
            int exp = 0;
            std::from_chars(a_text.data() + e + 1 + (e + 1 < a_text.size() && a_text[e + 1] == '+' ? 1 : 0), a_text.data() + a_text.size(), exp);
            const auto dot = a_text.find('.');
            const int frac = dot == std::string_view::npos || dot > e ? 0 : static_cast<int>(e - dot - 1);
            return std::clamp(frac - exp, 0, 6);
        }
        const auto dot = a_text.find('.');
        return dot == std::string_view::npos ? 0 : std::clamp(static_cast<int>(a_text.size() - dot - 1), 0, 6);
    }

    inline int DecimalsOfStep(double a_step)
    {
        for (int d = 0; d <= 6; ++d) {
            const double scaled = a_step * std::pow(10.0, d);
            if (std::fabs(scaled - std::round(scaled)) < 1e-6) return d;
        }
        return 6;
    }

    // A value onto the control's range and steps, from its least.
    inline double Snapped(double a_v, std::optional<double> a_min, std::optional<double> a_max, std::optional<double> a_step)
    {
        if (a_min && a_max && *a_max >= *a_min) a_v = std::clamp(a_v, *a_min, *a_max);
        if (a_step && *a_step > 0) {
            const double from = a_min.value_or(0.0);
            a_v = from + std::round((a_v - from) / *a_step) * *a_step;
            if (a_max && a_min && *a_max >= *a_min) a_v = std::clamp(a_v, *a_min, *a_max);
        }
        return a_v;
    }

    // A number as the setting's file should have it: whole for an int; for a float as many decimals as its step or its default has,
    // trailing zeros kept to that.
    inline std::string NumberText(double a_v, Source a_source, std::optional<double> a_step, std::string_view a_default)
    {
        if (a_source == Source::ModInt || a_source == Source::ModBool) return std::to_string(static_cast<long long>(std::llround(a_v)));
        int decimals = DecimalsIn(a_default);
        if (a_step && *a_step > 0) decimals = std::max(decimals, DecimalsOfStep(*a_step));
        char buffer[64];
        std::snprintf(buffer, sizeof buffer, "%.*f", decimals, a_v);
        std::string out = buffer;
        if (!out.empty() && out.front() == '-' && out.find_first_not_of("-0.") == std::string::npos) out.erase(0, 1);   // no "-0.0"
        return out;
    }

    // ---- Files -----------------------------------------------------------------------------------------------------------------

    // A file name against a dropdownFiles' mask, '*' any run and '?' one character, ignoring case: "(Weapon)*.xml".
    inline bool MatchMask(std::string_view a_name, std::string_view a_mask)
    {
        const auto low = [](char c) { return static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c); };
        std::size_t n = 0, m = 0, star = std::string_view::npos, from = 0;
        while (n < a_name.size()) {
            if (m < a_mask.size() && (a_mask[m] == '?' || low(a_mask[m]) == low(a_name[n]))) { ++n; ++m; }
            else if (m < a_mask.size() && a_mask[m] == '*') { star = m++; from = n; }
            else if (star != std::string_view::npos) { m = star + 1; n = ++from; }
            else return false;
        }
        while (m < a_mask.size() && a_mask[m] == '*') ++m;
        return m == a_mask.size();
    }
}
