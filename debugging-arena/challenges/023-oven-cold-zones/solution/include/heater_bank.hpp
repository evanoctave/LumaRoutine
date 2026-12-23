/// @file heater_bank.hpp
/// @brief All heater zones of one oven.
#ifndef OVEN_HEATER_BANK_HPP
#define OVEN_HEATER_BANK_HPP

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "scheduler.hpp"
#include "zone.hpp"

class HeaterBank {
public:
    /// @param scheduler runs the zones' control loops; must outlive the bank.
    explicit HeaterBank(Scheduler& scheduler);

    /// Add a zone; its control loop starts with the next scheduler period. Zones can be
    /// added at any time (expansion modules are hot-pluggable).
    /// @param sensor must outlive the bank.
    /// @return the index of the new zone.
    std::size_t add_zone(std::string name, double setpoint_c, const TempSensor& sensor);

    std::size_t size() const noexcept;

    /// @throws std::out_of_range for an invalid index.
    Zone& zone(std::size_t index);
    const Zone& zone(std::size_t index) const;

    /// Sum of all zone duties (0 .. size()); the power stage uses it for load shedding.
    double total_duty() const noexcept;

    /// True when every zone's last reading is within @p tolerance_c of its setpoint.
    bool all_within(double tolerance_c) const noexcept;

private:
    Scheduler& scheduler_;
    // Each zone has its own allocation: growing the vector moves the pointers, not the zones.
    std::vector<std::unique_ptr<Zone>> zones_;
};

#endif // OVEN_HEATER_BANK_HPP
