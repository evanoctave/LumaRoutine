// hubconf-check - show what sensorhubd would make of a configuration file.
//
//   hubconf-check FILE
//
// Prints every assignment the reader stored, the diagnostics, and the effective value of the
// settings the daemon reads at start-up (with the built-in default where the file has none).
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <string_view>

#include "hubconf/config.hpp"

namespace {

// Print text with C escapes for anything that is not printable ASCII, so that odd bytes are
// visible in a terminal and in a bug report.
std::string escaped(std::string_view text)
{
    std::string out;
    for (const char c : text) {
        const auto u = static_cast<unsigned char>(c);
        if (u >= 0x20 && u < 0x7F && c != '\\') {
            out.push_back(c);
        } else {
            char buf[8];
            std::snprintf(buf, sizeof buf, "\\x%02X", static_cast<unsigned>(u));
            out += buf;
        }
    }
    return out;
}

struct Setting {
    std::string_view section;
    std::string_view key;
    std::string_view fallback;
};

constexpr Setting kSettings[] = {
    {"global", "log_level", "warning"},
    {"mqtt", "host", "localhost"},
    {"mqtt", "port", "1883"},
    {"mqtt", "client_id", "sensorhub"},
    {"mqtt", "keepalive", "60"},
    {"sensors.bme280", "bus", "i2c-0"},
    {"sensors.bme280", "address", "0x77"},
    {"sensors.bme280", "interval", "60"},
    {"sensors.sht31", "address", "0x44"},
    {"alerts", "temp_high", "40.0"},
    {"alerts", "message", "over temperature"},
};

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::cerr << "usage: " << argv[0] << " FILE\n";
        return 2;
    }
    std::ifstream in(argv[1]);
    if (!in) {
        std::cerr << argv[1] << ": cannot open\n";
        return 1;
    }
    const hubconf::Config cfg = hubconf::Config::parse(in);

    std::cout << "stored assignments:\n";
    for (const hubconf::Entry& e : cfg.entries()) {
        std::cout << "  line " << std::setw(2) << e.line << "  [" << escaped(e.section) << "] "
                  << escaped(e.key) << " = " << escaped(e.value) << '\n';
    }
    for (const hubconf::Diagnostic& d : cfg.diagnostics()) {
        std::cout << "  line " << std::setw(2) << d.line << "  skipped: " << d.message << '\n';
    }

    std::cout << "\neffective settings:\n";
    int from_file = 0;
    for (const Setting& s : kSettings) {
        const bool present = cfg.get(s.section, s.key).has_value();
        from_file += present ? 1 : 0;
        std::string name = std::string(s.section) + "." + std::string(s.key);
        std::cout << "  " << std::left << std::setw(26) << name << " = " << std::setw(28)
                  << escaped(cfg.get_or(s.section, s.key, s.fallback))
                  << (present ? "(file)" : "(DEFAULT)") << '\n';
    }
    std::cout << from_file << " of " << std::size(kSettings) << " settings taken from the file\n";
    return 0;
}
