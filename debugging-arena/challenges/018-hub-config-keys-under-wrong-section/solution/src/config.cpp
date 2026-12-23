#include "hubconf/config.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <istream>
#include <sstream>
#include <utility>

namespace hubconf {
namespace {

// The helpers below work on views of the line being parsed: nothing is copied until an
// assignment is stored. A 40 000-line fleet configuration used to cost three allocations
// per line; now it costs one per stored value.
//
// Rule for this file: a std::string_view derived from `line` may be used only until the next
// std::getline. Anything that must live longer is copied into a std::string.

bool is_blank(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

std::string_view trim(std::string_view text)
{
    while (!text.empty() && is_blank(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && is_blank(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

// Cut a trailing comment. '#' and ';' start a comment unless they are inside double quotes.
std::string_view strip_comment(std::string_view text)
{
    bool quoted = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quoted && c == '\\' && i + 1 < text.size()) {
            ++i;                              // skip the escaped character
        } else if (c == '"') {
            quoted = !quoted;
        } else if (!quoted && (c == '#' || c == ';')) {
            return text.substr(0, i);
        }
    }
    return text;
}

bool is_name(std::string_view text)
{
    if (text.empty()) {
        return false;
    }
    return std::all_of(text.begin(), text.end(), [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '-' || c == '.';
    });
}

// Remove surrounding quotes and resolve the two escapes. Returns nullopt for an
// unterminated quote. An unquoted value is returned as it is.
std::optional<std::string> unquote(std::string_view text)
{
    if (text.empty() || text.front() != '"') {
        return std::string(text);
    }
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 1; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '\\' && i + 1 < text.size() && (text[i + 1] == '"' || text[i + 1] == '\\')) {
            out.push_back(text[++i]);
        } else if (c == '"') {
            // The closing quote must be the last character of the value.
            return (i + 1 == text.size()) ? std::optional<std::string>(std::move(out)) : std::nullopt;
        } else {
            out.push_back(c);
        }
    }
    return std::nullopt;
}

bool equals_ignore_case(std::string_view a, std::string_view b)
{
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) ==
                      std::tolower(static_cast<unsigned char>(y));
           });
}

} // namespace

Config Config::parse(std::istream& in)
{
    Config cfg;
    std::string line;
    // Owned copy: the name of the current section has to survive the line it was read from.
    // (`line` is overwritten by every std::getline; a view into it would not.)
    std::string section{kGlobalSection};
    int lineno = 0;

    while (std::getline(in, line)) {
        ++lineno;
        const std::string_view text = trim(strip_comment(line));
        if (text.empty()) {
            continue;
        }

        if (text.front() == '[') {
            const std::string_view name =
                (text.back() == ']') ? trim(text.substr(1, text.size() - 2)) : std::string_view{};
            if (!is_name(name)) {
                cfg.diagnostics_.push_back({lineno, "malformed section header"});
                continue;
            }
            section.assign(name);         // copies the characters out of `line`
            continue;
        }

        const std::size_t eq = text.find('=');
        if (eq == std::string_view::npos) {
            cfg.diagnostics_.push_back({lineno, "expected 'key = value'"});
            continue;
        }
        const std::string_view key = trim(text.substr(0, eq));
        if (!is_name(key)) {
            cfg.diagnostics_.push_back({lineno, "invalid key name"});
            continue;
        }
        std::optional<std::string> value = unquote(trim(text.substr(eq + 1)));
        if (!value) {
            cfg.diagnostics_.push_back({lineno, "unterminated or malformed quoted value"});
            continue;
        }
        cfg.assign(section, key, std::move(*value), lineno);
    }
    return cfg;
}

Config Config::parse_text(std::string_view text)
{
    std::istringstream in{std::string(text)};
    return parse(in);
}

void Config::assign(std::string_view section, std::string_view key, std::string value, int line)
{
    for (Entry& e : entries_) {
        if (e.section == section && e.key == key) {
            e.value = std::move(value);       // later assignment wins, position is kept
            e.line = line;
            return;
        }
    }
    entries_.push_back(Entry{std::string(section), std::string(key), std::move(value), line});
}

const Entry* Config::find(std::string_view section, std::string_view key) const
{
    for (const Entry& e : entries_) {
        if (e.section == section && e.key == key) {
            return &e;
        }
    }
    return nullptr;
}

std::optional<std::string_view> Config::get(std::string_view section, std::string_view key) const
{
    const Entry* e = find(section, key);
    if (e == nullptr) {
        return std::nullopt;
    }
    return std::string_view(e->value);
}

std::string Config::get_or(std::string_view section, std::string_view key,
                           std::string_view fallback) const
{
    return std::string(get(section, key).value_or(fallback));
}

std::optional<long> Config::get_int(std::string_view section, std::string_view key) const
{
    const std::optional<std::string_view> text = get(section, key);
    if (!text || text->empty()) {
        return std::nullopt;
    }
    std::string_view digits = *text;
    bool negative = false;
    int base = 10;
    if (digits.front() == '-' || digits.front() == '+') {
        negative = digits.front() == '-';
        digits.remove_prefix(1);
    }
    if (digits.size() > 2 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X')) {
        base = 16;
        digits.remove_prefix(2);
    }
    long value = 0;
    const char* const end = digits.data() + digits.size();
    const auto [ptr, ec] = std::from_chars(digits.data(), end, value, base);
    if (ec != std::errc{} || ptr != end || digits.empty()) {
        return std::nullopt;
    }
    return negative ? -value : value;
}

std::optional<bool> Config::get_bool(std::string_view section, std::string_view key) const
{
    const std::optional<std::string_view> text = get(section, key);
    if (!text) {
        return std::nullopt;
    }
    for (std::string_view yes : {"true", "yes", "on", "1"}) {
        if (equals_ignore_case(*text, yes)) {
            return true;
        }
    }
    for (std::string_view no : {"false", "no", "off", "0"}) {
        if (equals_ignore_case(*text, no)) {
            return false;
        }
    }
    return std::nullopt;
}

int Config::line_of(std::string_view section, std::string_view key) const
{
    const Entry* e = find(section, key);
    return (e != nullptr) ? e->line : 0;
}

std::vector<std::string> Config::sections() const
{
    std::vector<std::string> names;
    for (const Entry& e : entries_) {
        if (std::find(names.begin(), names.end(), e.section) == names.end()) {
            names.push_back(e.section);
        }
    }
    return names;
}

} // namespace hubconf
