/**
 * @file config.hpp
 * @brief Configuration file reader of sensorhubd.
 *
 * Grammar (line oriented):
 *
 *     # comment            ; also a comment          (to the end of the line, outside quotes)
 *     [section.name]       letters, digits, '_', '-', '.'
 *     key = value          key: letters, digits, '_', '-', '.'
 *     key = "quoted #1"    quotes keep blanks and comment characters; \" and \\ are escapes
 *
 * Keys that appear before the first section header belong to the section "global".
 * Section and key names are case-sensitive. If a key is assigned twice in the same section the
 * later assignment wins. A line that cannot be parsed is reported as a diagnostic and skipped;
 * it never aborts the load.
 */
#ifndef HUBCONF_CONFIG_HPP
#define HUBCONF_CONFIG_HPP

#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hubconf {

/** One `key = value` assignment. */
struct Entry {
    std::string section;
    std::string key;
    std::string value;
    int         line = 0;     ///< 1-based line of the (last) assignment
};

/** A line that was skipped, and why. */
struct Diagnostic {
    int         line = 0;
    std::string message;
};

class Config {
public:
    /// Name of the section for keys that precede the first header.
    static constexpr std::string_view kGlobalSection = "global";

    /** Read a configuration from a stream. Never throws on malformed input. */
    static Config parse(std::istream& in);

    /** Convenience for tests and tools: parse a string. */
    static Config parse_text(std::string_view text);

    /**
     * @brief Look up a value.
     * @return a view of the stored value, valid for as long as this Config object is alive
     *         and unmodified; std::nullopt if the section or key does not exist
     */
    [[nodiscard]] std::optional<std::string_view> get(std::string_view section,
                                                      std::string_view key) const;

    /** Value as text, or `fallback` if absent. */
    [[nodiscard]] std::string get_or(std::string_view section, std::string_view key,
                                     std::string_view fallback) const;

    /** Value as an integer (decimal, or hexadecimal with 0x); nullopt if absent or not a number. */
    [[nodiscard]] std::optional<long> get_int(std::string_view section, std::string_view key) const;

    /** Value as a boolean: true/yes/on/1 and false/no/off/0 (any case); nullopt otherwise. */
    [[nodiscard]] std::optional<bool> get_bool(std::string_view section, std::string_view key) const;

    /** Line of the assignment that is in effect, or 0 if the key does not exist. */
    [[nodiscard]] int line_of(std::string_view section, std::string_view key) const;

    /** Section names in order of first appearance (only sections that contain a key). */
    [[nodiscard]] std::vector<std::string> sections() const;

    [[nodiscard]] const std::vector<Entry>& entries() const noexcept { return entries_; }
    [[nodiscard]] const std::vector<Diagnostic>& diagnostics() const noexcept { return diagnostics_; }

private:
    const Entry* find(std::string_view section, std::string_view key) const;
    void assign(std::string_view section, std::string_view key, std::string value, int line);

    std::vector<Entry>      entries_;
    std::vector<Diagnostic> diagnostics_;
};

} // namespace hubconf

#endif // HUBCONF_CONFIG_HPP
