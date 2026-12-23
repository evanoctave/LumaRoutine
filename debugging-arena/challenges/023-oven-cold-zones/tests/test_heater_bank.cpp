// Tests for the heater bank. Do not edit: `make test` must pass with this file as it is.
//
// Built with AddressSanitizer + UBSan (see the Makefile). The tests use only the public
// interface of HeaterBank, Zone's accessors, TempSensor and Scheduler, so the zones may be
// stored and wired up in any way that keeps that interface working.
#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "heater_bank.hpp"
#include "scheduler.hpp"

namespace {

int g_failures = 0;

#define CHECK(cond)                                                                     \
    do {                                                                                \
        if (!(cond)) {                                                                  \
            std::printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);             \
            ++g_failures;                                                               \
        }                                                                               \
    } while (false)

#define RUN(test)                                                                       \
    do {                                                                                \
        std::printf("[ RUN  ] %s\n", #test);                                            \
        std::fflush(stdout);                                                            \
        const int before = g_failures;                                                  \
        test();                                                                         \
        std::printf("[ %s ] %s\n", g_failures == before ? " OK " : "FAIL", #test);      \
        std::fflush(stdout);                                                            \
    } while (false)

using Millis = Scheduler::Millis;

// A thermocouple the test controls directly.
class FakeSensor final : public TempSensor {
public:
    double read_c() const override { return value_c; }
    double value_c{25.0};
};

// A heated plate with losses, the same model the simulator uses.
class Plate final : public TempSensor {
public:
    double read_c() const override { return temperature_c; }
    void step(double duty, double seconds)
    {
        temperature_c += (6.0 * duty - 0.012 * (temperature_c - 25.0)) * seconds;
    }
    double temperature_c{25.0};
};

// Zones keep a reference to their sensor, so sensors live in individually allocated
// objects whose addresses never change.
template <typename T>
std::vector<std::unique_ptr<T>> make_sensors(std::size_t n)
{
    std::vector<std::unique_ptr<T>> sensors;
    for (std::size_t i = 0; i < n; ++i) {
        sensors.push_back(std::make_unique<T>());
    }
    return sensors;
}

// Every zone of a cold oven must have run `runs` control steps and ask for full power.
void expect_all_heating(const HeaterBank& bank, std::uint32_t runs)
{
    for (std::size_t i = 0; i < bank.size(); ++i) {
        const Zone& z = bank.zone(i);
        if (z.control_runs() != runs || z.duty() != 1.0 || z.last_temperature_c() != 25.0) {
            std::printf("    zone %zu (%s): %u control steps, duty %.2f, last reading %.1f C\n", i,
                        z.name().c_str(), static_cast<unsigned>(z.control_runs()), z.duty(),
                        z.last_temperature_c());
            CHECK(z.control_runs() == runs);
            CHECK(z.duty() == 1.0);
            CHECK(z.last_temperature_c() == 25.0);
        }
    }
}

void test_standard_oven_four_zones()
{
    auto sensors = make_sensors<FakeSensor>(4);
    Scheduler scheduler;
    HeaterBank bank(scheduler);

    for (std::size_t i = 0; i < 4; ++i) {
        CHECK(bank.add_zone("zone-" + std::to_string(i), 150.0, *sensors[i]) == i);
    }
    CHECK(bank.size() == 4);
    CHECK(scheduler.task_count() == 4);
    CHECK(bank.zone(2).name() == "zone-2");
    for (std::size_t i = 0; i < 4; ++i) {              // nothing has run yet
        CHECK(bank.zone(i).control_runs() == 0);
        CHECK(bank.zone(i).duty() == 0.0);
    }

    scheduler.advance(Millis{1000});
    expect_all_heating(bank, 10);
    CHECK(bank.total_duty() == 4.0);

    bool threw = false;
    try {
        (void)bank.zone(4);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

void test_xl_oven_six_zones()
{
    auto sensors = make_sensors<FakeSensor>(6);
    Scheduler scheduler;
    HeaterBank bank(scheduler);

    for (std::size_t i = 0; i < 6; ++i) {
        CHECK(bank.add_zone("zone-" + std::to_string(i), 180.0, *sensors[i]) == i);
    }
    CHECK(scheduler.task_count() == 6);

    scheduler.advance(Millis{1000});
    expect_all_heating(bank, 10);
    CHECK(bank.total_duty() == 6.0);
    for (std::size_t i = 0; i < 6; ++i) {
        CHECK(bank.zone(i).name() == "zone-" + std::to_string(i));
        CHECK(bank.zone(i).setpoint_c() == 180.0);
    }
}

void test_each_zone_follows_its_own_sensor_and_setpoint()
{
    auto sensors = make_sensors<FakeSensor>(7);
    Scheduler scheduler;
    HeaterBank bank(scheduler);

    for (std::size_t i = 0; i < 7; ++i) {
        bank.add_zone("z" + std::to_string(i), 100.0 + 10.0 * static_cast<double>(i), *sensors[i]);
        sensors[i]->value_c = 30.0 + static_cast<double>(i);
    }
    scheduler.advance(Millis{100});
    for (std::size_t i = 0; i < 7; ++i) {
        CHECK(bank.zone(i).control_runs() == 1);
        CHECK(bank.zone(i).last_temperature_c() == 30.0 + static_cast<double>(i));
    }

    // Operator lowers one setpoint below the current temperature: that heater goes off at
    // the next control step, the others keep heating.
    bank.zone(1).set_setpoint_c(20.0);
    sensors[5]->value_c = 400.0;                        // and one thermocouple reads a fire
    scheduler.advance(Millis{100});
    for (std::size_t i = 0; i < 7; ++i) {
        CHECK(bank.zone(i).control_runs() == 2);
    }
    CHECK(bank.zone(1).duty() == 0.0);
    CHECK(bank.zone(5).duty() == 0.0);
    CHECK(bank.zone(5).fault());
    CHECK(!bank.zone(4).fault());
    CHECK(bank.zone(0).duty() == 1.0);
    CHECK(bank.zone(6).duty() == 1.0);
    CHECK(bank.total_duty() == 5.0);
}

void test_closed_loop_reaches_setpoints()
{
    constexpr std::size_t kZones = 6;
    constexpr double setpoints[kZones] = {150.0, 150.0, 180.0, 180.0, 245.0, 245.0};
    auto plates = make_sensors<Plate>(kZones);
    Scheduler scheduler;
    HeaterBank bank(scheduler);

    for (std::size_t i = 0; i < kZones; ++i) {
        bank.add_zone("plate-" + std::to_string(i), setpoints[i], *plates[i]);
    }
    CHECK(!bank.all_within(2.0));
    for (int tick = 0; tick < 1800; ++tick) {           // three simulated minutes
        scheduler.advance(Millis{100});
        for (std::size_t i = 0; i < kZones; ++i) {
            plates[i]->step(bank.zone(i).duty(), 0.1);
        }
    }
    for (std::size_t i = 0; i < kZones; ++i) {
        if (std::abs(plates[i]->temperature_c - setpoints[i]) > 2.0) {
            std::printf("    plate %zu: %.1f C, setpoint %.1f C\n", i, plates[i]->temperature_c,
                        setpoints[i]);
            CHECK(std::abs(plates[i]->temperature_c - setpoints[i]) <= 2.0);
        }
    }
    CHECK(bank.all_within(2.0));
}

void test_hot_plugged_expansion_modules()
{
    // Start with two zones; plug in one more every second until there are 40.
    constexpr std::size_t kFinal = 40;
    auto sensors = make_sensors<FakeSensor>(kFinal);
    Scheduler scheduler;
    HeaterBank bank(scheduler);

    bank.add_zone("base-0", 200.0, *sensors[0]);
    bank.add_zone("base-1", 200.0, *sensors[1]);
    std::uint32_t seconds = 0;
    while (bank.size() < kFinal) {
        scheduler.advance(Millis{1000});
        ++seconds;
        bank.add_zone("exp-" + std::to_string(bank.size()), 200.0, *sensors[bank.size()]);
    }
    scheduler.advance(Millis{1000});
    ++seconds;

    CHECK(scheduler.task_count() == kFinal);
    for (std::size_t i = 0; i < kFinal; ++i) {
        // zones 0 and 1 ran from the start, zone i >= 2 was added after (i - 1) seconds
        const std::uint32_t alive = seconds - (i < 2 ? 0u : static_cast<std::uint32_t>(i - 1));
        const Zone& z = bank.zone(i);
        if (z.control_runs() != 10 * alive || z.duty() != 1.0) {
            std::printf("    zone %zu (%s): %u control steps, expected %u; duty %.2f\n", i,
                        z.name().c_str(), static_cast<unsigned>(z.control_runs()),
                        static_cast<unsigned>(10 * alive), z.duty());
            CHECK(z.control_runs() == 10 * alive);
            CHECK(z.duty() == 1.0);
        }
    }
    CHECK(bank.total_duty() == static_cast<double>(kFinal));
}

void test_large_installation()
{
    // A tunnel oven line as one logical bank. Nothing in the interface limits the count.
    constexpr std::size_t kZones = 1500;
    auto sensors = make_sensors<FakeSensor>(kZones);
    Scheduler scheduler;
    HeaterBank bank(scheduler);

    for (std::size_t i = 0; i < kZones; ++i) {
        bank.add_zone("t" + std::to_string(i), 150.0, *sensors[i]);
    }
    scheduler.advance(Millis{200});
    expect_all_heating(bank, 2);
    CHECK(bank.total_duty() == static_cast<double>(kZones));
}

void test_destroying_a_bank_stops_its_control_loops()
{
    auto sensors = make_sensors<FakeSensor>(20);
    Scheduler scheduler;
    HeaterBank keeper(scheduler);
    for (std::size_t i = 0; i < 3; ++i) {
        keeper.add_zone("keep-" + std::to_string(i), 150.0, *sensors[i]);
    }
    {
        HeaterBank temporary(scheduler);
        for (std::size_t i = 3; i < 20; ++i) {
            temporary.add_zone("temp-" + std::to_string(i), 150.0, *sensors[i]);
        }
        CHECK(scheduler.task_count() == 20);
        scheduler.advance(Millis{300});
        expect_all_heating(temporary, 3);
    }
    CHECK(scheduler.task_count() == 3);
    scheduler.advance(Millis{300});
    expect_all_heating(keeper, 6);
}

}  // namespace

int main()
{
    RUN(test_standard_oven_four_zones);
    RUN(test_xl_oven_six_zones);
    RUN(test_each_zone_follows_its_own_sensor_and_setpoint);
    RUN(test_closed_loop_reaches_setpoints);
    RUN(test_hot_plugged_expansion_modules);
    RUN(test_large_installation);
    RUN(test_destroying_a_bank_stops_its_control_loops);

    if (g_failures != 0) {
        std::printf("\n%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("\nall tests passed\n");
    return 0;
}
