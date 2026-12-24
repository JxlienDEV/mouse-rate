#include "stats.h"

#include <algorithm>
#include <cmath>
#include <map>

const std::vector<int> standardRates = {125, 250, 500, 1000, 2000, 4000, 8000};

// Even at 8000 Hz there are 125 us between two reports. Reports that are much
// closer were waiting together and were handed over at the same moment.
const double sameMomentUs = 30;

// The slowest standard rate has 8 ms between two reports. After 20 ms without
// a report the mouse was not moving.
const double pauseUs = 20000;

std::vector<double> timesOfBusiestMouse(const std::vector<Report>& reports) {
    std::map<const void*, std::vector<double>> timesPerMouse;
    for (const Report& report : reports) {
        timesPerMouse[report.mouse].push_back(report.timeUs);
    }

    std::vector<double> busiest;
    for (const auto& entry : timesPerMouse) {
        if (entry.second.size() > busiest.size()) {
            busiest = entry.second;
        }
    }
    return busiest;
}

std::vector<double> reportIntervals(const std::vector<double>& timesUs) {
    std::vector<double> intervals;
    double previousGroupStart = 0;
    bool firstGroup = true;

    size_t i = 0;
    while (i < timesUs.size()) {
        // Collect all reports that arrived at the same moment.
        const double groupStart = timesUs[i];
        int groupSize = 1;
        i++;
        while (i < timesUs.size() && timesUs[i] - timesUs[i - 1] < sameMomentUs) {
            groupSize++;
            i++;
        }

        // The mouse sent the whole group since the previous one, so the
        // reports share that time equally.
        const double gap = groupStart - previousGroupStart;
        if (!firstGroup && gap <= pauseUs) {
            intervals.insert(intervals.end(), groupSize, gap / groupSize);
        }
        previousGroupStart = groupStart;
        firstGroup = false;
    }
    return intervals;
}

double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    const size_t middle = values.size() / 2;
    if (values.size() % 2 == 1) {
        return values[middle];
    }
    return (values[middle - 1] + values[middle]) / 2;
}

int nearestStandardRate(double hz) {
    int nearest = standardRates[0];
    for (int rate : standardRates) {
        if (std::abs(rate - hz) < std::abs(nearest - hz)) {
            nearest = rate;
        }
    }
    return nearest;
}

Stats calculateStats(const std::vector<double>& intervalsUs) {
    const double medianUs = median(intervalsUs);
    double sumUs = 0;
    int regular = 0;
    for (double interval : intervalsUs) {
        sumUs += interval;
        if (std::abs(interval - medianUs) <= medianUs * 0.2) {
            regular++;
        }
    }

    Stats stats;
    stats.typicalHz = 1000000 / medianUs;
    stats.averageHz = 1000000 * intervalsUs.size() / sumUs;
    stats.nearestHz = nearestStandardRate(stats.typicalHz);
    stats.regularPercent = 100.0 * regular / intervalsUs.size();
    return stats;
}

std::vector<int> countPerRate(const std::vector<double>& intervalsUs) {
    std::vector<int> counts(standardRates.size(), 0);
    for (double interval : intervalsUs) {
        const int rate = nearestStandardRate(1000000 / interval);
        for (size_t i = 0; i < standardRates.size(); i++) {
            if (standardRates[i] == rate) {
                counts[i]++;
            }
        }
    }
    return counts;
}
