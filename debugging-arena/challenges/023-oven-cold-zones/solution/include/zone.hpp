/// @file zone.hpp
/// @brief One heater zone of the reflow oven: a thermocouple, a setpoint and a PI loop.
#ifndef OVEN_ZONE_HPP
#define OVEN_ZONE_HPP

#include <cstdint>
#include <string>

#include "scheduler.hpp"

/// Source of a temperature reading in degrees Celsius. The sensor object must outlive
/// every Zone that uses it.
class TempSensor {
public:
    virtual ~TempSensor() = default;
    virtual double read_c() const = 0;
};

/// A zone owns its control loop: constructing a Zone registers a periodic control task
/// with the scheduler, destroying it removes the task again (RAII).
class Zone {
public:
    /// Period of the control loop.
    static constexpr Scheduler::Millis kControlPeriod{100};
    /// Above this reading the zone switches its heater off and latches a fault.
    static constexpr double kTripTemperatureC = 320.0;

    Zone(std::string name, double setpoint_c, const TempSensor& sensor, Scheduler& scheduler);
    ~Zone();

    // A zone's address is part of its identity: the scheduled task refers to this object.
    // Owners that need to relocate zones must hold them through a pointer.
    Zone(const Zone&) = delete;
    Zone& operator=(const Zone&) = delete;
    Zone(Zone&&) = delete;
    Zone& operator=(Zone&&) = delete;

    const std::string& name() const noexcept { return name_; }
    double setpoint_c() const noexcept { return setpoint_c_; }
    void set_setpoint_c(double value) noexcept { setpoint_c_ = value; }

    /// Heater drive computed by the most recent control step, 0.0 (off) to 1.0 (full power).
    double duty() const noexcept { return duty_; }
    /// Temperature seen by the most recent control step; 0.0 before the first one.
    double last_temperature_c() const noexcept { return last_temperature_c_; }
    /// Number of control steps this zone has executed.
    std::uint32_t control_runs() const noexcept { return control_runs_; }
    /// True once the over-temperature trip has fired.
    bool fault() const noexcept { return fault_; }

private:
    void control_step();

    std::string name_;
    double setpoint_c_;
    const TempSensor* sensor_;
    Scheduler* scheduler_;
    Scheduler::TaskId task_{Scheduler::kNoTask};

    double integral_{0.0};
    double duty_{0.0};
    double last_temperature_c_{0.0};
    std::uint32_t control_runs_{0};
    bool fault_{false};
};

#endif // OVEN_ZONE_HPP
