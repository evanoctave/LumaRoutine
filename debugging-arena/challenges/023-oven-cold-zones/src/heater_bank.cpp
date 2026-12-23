#include "heater_bank.hpp"

#include <cmath>
#include <utility>

HeaterBank::HeaterBank(Scheduler& scheduler) : scheduler_(scheduler)
{
    zones_.reserve(kStandardZones);   // the standard oven: no allocation while it starts up
}

std::size_t HeaterBank::add_zone(std::string name, double setpoint_c, const TempSensor& sensor)
{
    zones_.emplace_back(std::move(name), setpoint_c, sensor, scheduler_);
    return zones_.size() - 1;
}

std::size_t HeaterBank::size() const noexcept
{
    return zones_.size();
}

Zone& HeaterBank::zone(std::size_t index)
{
    return zones_.at(index);
}

const Zone& HeaterBank::zone(std::size_t index) const
{
    return zones_.at(index);
}

double HeaterBank::total_duty() const noexcept
{
    double sum = 0.0;
    for (const Zone& z : zones_) {
        sum += z.duty();
    }
    return sum;
}

bool HeaterBank::all_within(double tolerance_c) const noexcept
{
    for (const Zone& z : zones_) {
        if (std::abs(z.last_temperature_c() - z.setpoint_c()) > tolerance_c) {
            return false;
        }
    }
    return true;
}
