#pragma once

#include <vector>

// One movement report: which mouse sent it and when it arrived.
struct Report {
    const void* mouse;
    double timeUs;  // microseconds since the start of the measurement
};

struct Stats {
    double typicalHz;       // from the median interval
    double averageHz;       // while the mouse was moving
    int nearestHz;          // the standard rate closest to typicalHz
    double regularPercent;  // intervals that differ at most 20 % from the median
};

// The rates that mice are sold with, slowest first.
extern const std::vector<int> standardRates;

// Fewer intervals than this say nothing reliable about a mouse.
const int minIntervals = 50;

// Arrival times of the mouse that sent the most reports. Other mice are left out.
std::vector<double> timesOfBusiestMouse(const std::vector<Report>& reports);

// Time per report in microseconds, without pauses in the movement.
std::vector<double> reportIntervals(const std::vector<double>& timesUs);

double median(std::vector<double> values);

int nearestStandardRate(double hz);

// Needs at least one interval.
Stats calculateStats(const std::vector<double>& intervalsUs);

// How many intervals belong to each rate in standardRates, in the same order.
std::vector<int> countPerRate(const std::vector<double>& intervalsUs);
