// Unit tests for the sensorhubd configuration reader. Do not edit: `make test` must pass with
// this file as it is. Only the public interface in hubconf/config.hpp is used.
#include <cstdio>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "hubconf/config.hpp"

using hubconf::Config;

namespace {

int g_checks = 0;
int g_failed = 0;

std::string show(std::string_view text)
{
    std::string out = "\"";
    for (const char c : text) {
        const auto u = static_cast<unsigned char>(c);
        if (u >= 0x20 && u < 0x7F) {
            out.push_back(c);
        } else {
            char buf[8];
            std::snprintf(buf, sizeof buf, "\\x%02X", static_cast<unsigned>(u));
            out += buf;
        }
    }
    return out + "\"";
}

void check(bool ok, const char* file, int line, const std::string& what)
{
    ++g_checks;
    if (!ok) {
        ++g_failed;
        std::printf("  FAIL %s:%d: %s\n", file, line, what.c_str());
    }
}

#define CHECK(cond) check((cond), __FILE__, __LINE__, #cond)

void expect_value(const Config& cfg, std::string_view section, std::string_view key,
                  std::string_view want, const char* file, int line)
{
    const auto got = cfg.get(section, key);
    std::string what = "[" + std::string(section) + "] " + std::string(key) + ": expected " +
                       show(want) + ", got " + (got ? show(*got) : std::string("nothing"));
    check(got.has_value() && *got == want, file, line, what);
}

#define EXPECT_VALUE(cfg, section, key, want) expect_value((cfg), (section), (key), (want), __FILE__, __LINE__)

void expect_sections(const Config& cfg, const std::vector<std::string>& want, const char* file, int line)
{
    const std::vector<std::string> got = cfg.sections();
    std::string what = "sections: expected {";
    for (const auto& s : want) { what += show(s) + " "; }
    what += "}, got {";
    for (const auto& s : got) { what += show(s) + " "; }
    what += "}";
    check(got == want, file, line, what);
}

#define EXPECT_SECTIONS(cfg, ...) expect_sections((cfg), std::vector<std::string>{__VA_ARGS__}, __FILE__, __LINE__)

// The shape of a real deployment file: a banner, global keys, several sections.
constexpr std::string_view kRackFile =
    "# ------------------------------------------------------------------------------\n"
    "# sensorhubd configuration - rack 3, environmental monitoring\n"
    "# ------------------------------------------------------------------------------\n"
    "log_level = info\n"
    "pid_file  = /run/sensorhubd.pid\n"
    "\n"
    "[mqtt]\n"
    "host      = broker.example.com\n"
    "port      = 8883\n"
    "client_id = \"hub-rack3\"\n"
    "keepalive = 30            ; seconds\n"
    "\n"
    "[sensors.bme280]\n"
    "bus      = i2c-1\n"
    "address  = 0x76\n"
    "interval = 5\n"
    "\n"
    "[sensors.sht31]\n"
    "bus      = i2c-1\n"
    "address  = 0x45\n"
    "interval = 10\n"
    "\n"
    "[alerts]\n"
    "temp_high = 35.5\n"
    "message   = \"Rack 3 #overheat; check CRAC unit\"\n";

void test_rack_file()
{
    const Config cfg = Config::parse_text(kRackFile);

    CHECK(cfg.diagnostics().empty());
    CHECK(cfg.entries().size() == 14);
    EXPECT_SECTIONS(cfg, "global", "mqtt", "sensors.bme280", "sensors.sht31", "alerts");

    EXPECT_VALUE(cfg, "global", "log_level", "info");
    EXPECT_VALUE(cfg, "global", "pid_file", "/run/sensorhubd.pid");
    EXPECT_VALUE(cfg, "mqtt", "host", "broker.example.com");
    EXPECT_VALUE(cfg, "mqtt", "port", "8883");
    EXPECT_VALUE(cfg, "mqtt", "client_id", "hub-rack3");
    EXPECT_VALUE(cfg, "mqtt", "keepalive", "30");
    EXPECT_VALUE(cfg, "sensors.bme280", "bus", "i2c-1");
    EXPECT_VALUE(cfg, "sensors.bme280", "address", "0x76");
    EXPECT_VALUE(cfg, "sensors.bme280", "interval", "5");
    EXPECT_VALUE(cfg, "sensors.sht31", "address", "0x45");
    EXPECT_VALUE(cfg, "sensors.sht31", "interval", "10");
    EXPECT_VALUE(cfg, "alerts", "temp_high", "35.5");
    EXPECT_VALUE(cfg, "alerts", "message", "Rack 3 #overheat; check CRAC unit");

    CHECK(cfg.get_int("mqtt", "port") == 8883L);
    CHECK(cfg.get_int("sensors.bme280", "address") == 0x76L);
    CHECK(cfg.line_of("mqtt", "host") == 8);
    CHECK(cfg.line_of("alerts", "message") == 25);
    CHECK(!cfg.get("mqtt", "bus").has_value());
    CHECK(!cfg.get("global", "host").has_value());
}

// Every stored entry must carry the exact name of the header it was written under.
void test_entries_carry_their_section()
{
    const Config cfg = Config::parse_text(
        "# fleet file, generated ------------------------------------------------------\n"
        "[a]\n"
        "x = 1\n"
        "[bb]\n"
        "x = 2\n"
        "yy = 3\n"
        "[c-c.c_c]\n"
        "a_rather_long_key_name = and a value that is longer than anything before it\n"
        "x = 4\n"
        "\n"
        "   [ spaced ]   # header with blanks\n"
        "x = 5\n");
    const char* const want_section[] = {"a", "bb", "bb", "c-c.c_c", "c-c.c_c", "spaced"};

    CHECK(cfg.diagnostics().empty());
    CHECK(cfg.entries().size() == 6);
    for (std::size_t i = 0; i < cfg.entries().size() && i < 6; ++i) {
        const hubconf::Entry& e = cfg.entries()[i];
        check(e.section == want_section[i], __FILE__, __LINE__,
              "entry " + std::to_string(i) + " (" + e.key + ", line " + std::to_string(e.line) +
                  "): section " + show(e.section) + ", expected " + show(want_section[i]));
    }
    EXPECT_VALUE(cfg, "a", "x", "1");
    EXPECT_VALUE(cfg, "bb", "x", "2");
    EXPECT_VALUE(cfg, "c-c.c_c", "x", "4");
    EXPECT_VALUE(cfg, "spaced", "x", "5");
}

// The same section opened twice continues the first one; later assignment wins.
void test_reopened_section_and_overrides()
{
    const Config cfg = Config::parse_text(
        "# -------------------------------- overrides --------------------------------\n"
        "mode = a\n"
        "[net]\n"
        "mtu = 1500\n"
        "name = eth0\n"
        "[log]\n"
        "level = debug\n"
        "[net]\n"
        "mtu = 9000\n"
        "mode = b\n");

    CHECK(cfg.entries().size() == 5);
    EXPECT_SECTIONS(cfg, "global", "net", "log");
    EXPECT_VALUE(cfg, "global", "mode", "a");
    EXPECT_VALUE(cfg, "net", "mtu", "9000");
    EXPECT_VALUE(cfg, "net", "mode", "b");
    EXPECT_VALUE(cfg, "net", "name", "eth0");
    EXPECT_VALUE(cfg, "log", "level", "debug");
    CHECK(cfg.line_of("net", "mtu") == 9);
}

// A small hand-written file without a banner: every line is short.
void test_short_lines()
{
    const Config cfg = Config::parse_text("a=1\n[s]\nb=2\nc=3\n[t]\nd=4\n");

    CHECK(cfg.entries().size() == 4);
    EXPECT_SECTIONS(cfg, "global", "s", "t");
    EXPECT_VALUE(cfg, "global", "a", "1");
    EXPECT_VALUE(cfg, "s", "b", "2");
    EXPECT_VALUE(cfg, "s", "c", "3");
    EXPECT_VALUE(cfg, "t", "d", "4");
}

void test_quotes_and_comments()
{
    const Config cfg = Config::parse_text(
        "# ------------------------------------------------------------------- quoting\n"
        "[text]\n"
        "plain   = value with blanks   # comment\n"
        "quoted  = \"  keep ; these # characters  \"   ; comment\n"
        "escaped = \"say \\\"hi\\\" and a backslash \\\\\"\n"
        "empty   =\n"
        "empty_q = \"\"\n"
        "url     = http://example.com/a?b=c\n");

    CHECK(cfg.diagnostics().empty());
    EXPECT_VALUE(cfg, "text", "plain", "value with blanks");
    EXPECT_VALUE(cfg, "text", "quoted", "  keep ; these # characters  ");
    EXPECT_VALUE(cfg, "text", "escaped", "say \"hi\" and a backslash \\");
    EXPECT_VALUE(cfg, "text", "empty", "");
    EXPECT_VALUE(cfg, "text", "empty_q", "");
    EXPECT_VALUE(cfg, "text", "url", "http://example.com/a?b=c");
}

void test_diagnostics()
{
    const Config cfg = Config::parse_text(
        "# ---------------------------------------------------------------- diagnostics\n"
        "[good]\n"
        "a = 1\n"
        "[bad section]\n"
        "b = 2\n"
        "[unclosed\n"
        "just some words\n"
        "bad key = 3\n"
        "q = \"unterminated\n"
        "c = 4\n");

    CHECK(cfg.diagnostics().size() == 5);
    if (cfg.diagnostics().size() == 5) {
        CHECK(cfg.diagnostics()[0].line == 4);
        CHECK(cfg.diagnostics()[1].line == 6);
        CHECK(cfg.diagnostics()[2].line == 7);
        CHECK(cfg.diagnostics()[3].line == 8);
        CHECK(cfg.diagnostics()[4].line == 9);
    }
    // A rejected header does not open a section: the keys stay in the last valid one.
    EXPECT_SECTIONS(cfg, "good");
    EXPECT_VALUE(cfg, "good", "a", "1");
    EXPECT_VALUE(cfg, "good", "b", "2");
    EXPECT_VALUE(cfg, "good", "c", "4");
}

void test_typed_getters()
{
    const Config cfg = Config::parse_text(
        "# ---------------------------------------------------------------------- types\n"
        "[n]\n"
        "dec = 42\nneg = -17\nhex = 0x1F\nbad = 12abc\nbig = 99999999999999999999999\n"
        "[b]\n"
        "t1 = true\nt2 = Yes\nt3 = ON\nt4 = 1\nf1 = false\nf2 = no\nf3 = Off\nf4 = 0\nwhat = maybe\n");

    CHECK(cfg.get_int("n", "dec") == 42L);
    CHECK(cfg.get_int("n", "neg") == -17L);
    CHECK(cfg.get_int("n", "hex") == 31L);
    CHECK(!cfg.get_int("n", "bad").has_value());
    CHECK(!cfg.get_int("n", "big").has_value());
    CHECK(!cfg.get_int("n", "missing").has_value());
    for (const char* key : {"t1", "t2", "t3", "t4"}) {
        check(cfg.get_bool("b", key) == true, __FILE__, __LINE__, std::string("get_bool b.") + key);
    }
    for (const char* key : {"f1", "f2", "f3", "f4"}) {
        check(cfg.get_bool("b", key) == false, __FILE__, __LINE__, std::string("get_bool b.") + key);
    }
    CHECK(!cfg.get_bool("b", "what").has_value());
    CHECK(cfg.get_or("b", "missing", "fallback") == "fallback");
    CHECK(cfg.get_or("n", "dec", "fallback") == "42");
}

// A generated fleet file: many sections, lines of very different lengths, read from a stream.
void test_generated_fleet_file()
{
    constexpr int kNodes = 120;
    std::ostringstream text;
    text << "# " << std::string(200, '=') << "\n";
    text << "fleet = hall-2\n";
    for (int i = 0; i < kNodes; ++i) {
        text << "[node." << i << "]\n";
        text << "address = 0x" << std::hex << (0x10 + i) << std::dec << "\n";
        text << "label = \"" << std::string(static_cast<std::size_t>(i % 37), 'L') << i << "\"\n";
        if (i % 3 == 0) {
            text << "\n# " << std::string(static_cast<std::size_t>(i), '-') << "\n";
        }
        text << "interval = " << (i * 7 % 61) << "\n";
    }
    std::istringstream in(text.str());
    Config cfg = Config::parse(in);
    const Config moved = std::move(cfg);          // results must not depend on the parser's storage

    CHECK(moved.diagnostics().empty());
    CHECK(moved.entries().size() == static_cast<std::size_t>(1 + 3 * kNodes));
    CHECK(moved.sections().size() == static_cast<std::size_t>(1 + kNodes));
    int wrong = 0;
    for (int i = 0; i < kNodes; ++i) {
        const std::string section = "node." + std::to_string(i);
        const std::string label = std::string(static_cast<std::size_t>(i % 37), 'L') + std::to_string(i);
        const bool ok = moved.get_int(section, "address") == static_cast<long>(0x10 + i) &&
                        moved.get(section, "label") == std::string_view(label) &&
                        moved.get_int(section, "interval") == static_cast<long>(i * 7 % 61);
        if (!ok && wrong++ < 3) {
            std::printf("  section %s: keys missing or wrong\n", section.c_str());
        }
    }
    check(wrong == 0, __FILE__, __LINE__,
          std::to_string(wrong) + " of " + std::to_string(kNodes) + " node sections are wrong");
}

} // namespace

int main()
{
    const struct { const char* name; void (*fn)(); } tests[] = {
        {"quotes_and_comments", test_quotes_and_comments},
        {"typed_getters", test_typed_getters},
        {"rack_file", test_rack_file},
        {"entries_carry_their_section", test_entries_carry_their_section},
        {"reopened_section_and_overrides", test_reopened_section_and_overrides},
        {"short_lines", test_short_lines},
        {"diagnostics", test_diagnostics},
        {"generated_fleet_file", test_generated_fleet_file},
    };

    for (const auto& t : tests) {
        const int before = g_failed;
        std::printf("run  %s\n", t.name);
        std::fflush(stdout);
        t.fn();
        std::printf("%-4s %s\n", (g_failed == before) ? "ok" : "FAIL", t.name);
    }
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return (g_failed == 0) ? 0 : 1;
}
