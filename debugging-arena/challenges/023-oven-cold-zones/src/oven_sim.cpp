// PC simulation of an oven: first-order thermal model per zone, the real control code.
// Usage: oven_sim [ZONES]   (default 6, the XL oven; the standard oven has 4)
#include <array>
#include <cstdio>
#include <cstdlib>

#include "heater_bank.hpp"
#include "scheduler.hpp"

namespace {

constexpr double kAmbientC = 25.0;
constexpr std::size_t kMaxZones = 8;

// A heated plate: power in from the heater, losses to ambient.
class Plate final : public TempSensor {
public:
    double read_c() const override { return temperature_c_; }

    void step(double duty, double seconds)
    {
        const double heating = 6.0 * duty;                            // K/s at full power
        const double cooling = 0.012 * (temperature_c_ - kAmbientC);  // K/s
        temperature_c_ += (heating - cooling) * seconds;
    }

private:
    double temperature_c_{kAmbientC};
};

struct ZoneSpec {
    const char* name;
    double setpoint_c;
};

constexpr std::array<ZoneSpec, kMaxZones> kProfile{{
    {"preheat-1", 150.0}, {"preheat-2", 150.0}, {"soak-1", 180.0}, {"soak-2", 180.0},
    {"reflow-1", 245.0},  {"reflow-2", 245.0},  {"cool-1", 120.0}, {"cool-2", 60.0},
}};

}  // namespace

int main(int argc, char** argv)
{
    std::size_t zones = 6;
    if (argc > 1) {
        zones = static_cast<std::size_t>(std::strtoul(argv[1], nullptr, 10));
    }
    if (zones == 0 || zones > kMaxZones) {
        std::fprintf(stderr, "usage: oven_sim [ZONES 1..%zu]\n", kMaxZones);
        return 2;
    }

    std::array<Plate, kMaxZones> plates;
    Scheduler scheduler;
    HeaterBank bank(scheduler);
    for (std::size_t i = 0; i < zones; ++i) {
        bank.add_zone(kProfile[i].name, kProfile[i].setpoint_c, plates[i]);
    }

    std::printf("%zu-zone oven, warm-up from %.0f C\n", zones, kAmbientC);
    std::printf("   t [s]");
    for (std::size_t i = 0; i < zones; ++i) {
        std::printf(" %10s", bank.zone(i).name().c_str());
    }
    std::printf("\n");

    const Scheduler::Millis step{100};
    for (int tick = 1; tick <= 1800; ++tick) {            // three minutes
        scheduler.advance(step);
        for (std::size_t i = 0; i < zones; ++i) {
            plates[i].step(bank.zone(i).duty(), 0.1);
        }
        if (tick % 300 == 0) {
            std::printf("%8d", tick / 10);
            for (std::size_t i = 0; i < zones; ++i) {
                std::printf(" %10.1f", plates[i].read_c());
            }
            std::printf("\n");
        }
    }

    std::printf("\nzone        setpoint   actual   duty   control steps\n");
    int cold = 0;
    for (std::size_t i = 0; i < zones; ++i) {
        const Zone& z = bank.zone(i);
        const bool ok = plates[i].read_c() > z.setpoint_c() - 10.0;
        cold += ok ? 0 : 1;
        std::printf("%-10s %8.1f C %6.1f C %5.0f%% %8u   %s\n", z.name().c_str(), z.setpoint_c(),
                    plates[i].read_c(), 100.0 * z.duty(), static_cast<unsigned>(z.control_runs()),
                    ok ? "ok" : "COLD");
    }
    std::printf("%s\n", cold == 0 ? "oven ready" : "oven NOT ready");
    return cold == 0 ? 0 : 1;
}
