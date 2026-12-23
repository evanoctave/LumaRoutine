#include "zone.hpp"

#include <algorithm>
#include <utility>

namespace {
// PI gains tuned on the four-zone oven: full power while more than 25 K below the setpoint.
constexpr double kProportionalGain = 0.04;   // duty per kelvin
constexpr double kIntegralGain = 0.002;      // duty per kelvin-second
constexpr double kIntegralLimit = 0.6;       // anti-windup clamp on the integral term
}  // namespace

Zone::Zone(std::string name, double setpoint_c, const TempSensor& sensor, Scheduler& scheduler)
    : name_(std::move(name)), setpoint_c_(setpoint_c), sensor_(&sensor), scheduler_(&scheduler)
{
    task_ = scheduler_->every(kControlPeriod, [this] { control_step(); });
}

Zone::~Zone()
{
    scheduler_->cancel(task_);
}

void Zone::control_step()
{
    const double seconds = std::chrono::duration<double>(kControlPeriod).count();
    const double temperature = sensor_->read_c();

    last_temperature_c_ = temperature;
    ++control_runs_;

    if (fault_ || temperature > kTripTemperatureC) {
        fault_ = true;
        integral_ = 0.0;
        duty_ = 0.0;
        return;
    }

    const double error = setpoint_c_ - temperature;
    integral_ = std::clamp(integral_ + kIntegralGain * error * seconds, 0.0, kIntegralLimit);
    duty_ = std::clamp(kProportionalGain * error + integral_, 0.0, 1.0);
}
