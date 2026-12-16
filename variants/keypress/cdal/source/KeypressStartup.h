#pragma once
#include <cstdint>
namespace superjump::startup {
// The worker may be paused externally during startup. Only defer hook setup
// for the part of the INI delay that public resolution has not already used.
template<class Clock, class SleepFor, class Resolve, class Report>
bool ResolveBeforeDelay(int delay, Clock now, SleepFor sleepFor, Resolve resolve, Report report) {
    const auto start = now();
    if (!resolve()) return false;
    const std::uint64_t budget = delay > 0 ? static_cast<unsigned>(delay) : 0;
    const std::uint64_t spent = now() - start;
    const unsigned remaining = spent < budget ? static_cast<unsigned>(budget - spent) : 0;
    report(budget, spent, remaining);
    if (remaining) sleepFor(remaining);
    return true;
}
} // namespace superjump::startup
