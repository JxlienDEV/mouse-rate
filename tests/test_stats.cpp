// Tests for the calculation. All times are made up, no mouse is needed.
#include "../src/stats.h"

#include <cmath>
#include <cstdio>

int failures = 0;

// A macro, because only a macro can print the line and the text of the check.
#define CHECK(condition)                                        \
    if (!(condition)) {                                         \
        std::printf("line %d failed: %s\n", __LINE__, #condition); \
        failures++;                                             \
    }

bool isNear(double a, double b) {
    return std::abs(a - b) < 0.01;
}

// Adds reports with the same distance, starting one interval after the last one.
void addReports(std::vector<double>& times, int count, double intervalUs) {
    double time = times.empty() ? 0 : times.back();
    for (int i = 0; i < count; i++) {
        time += intervalUs;
        times.push_back(time);
    }
}

void testEveryStandardRate() {
    for (int rate : standardRates) {
        std::vector<double> times;
        addReports(times, 1001, 1000000.0 / rate);
        const std::vector<double> intervals = reportIntervals(times);
        const Stats stats = calculateStats(intervals);
        CHECK(intervals.size() == 1000);
        CHECK(isNear(stats.typicalHz, rate));
        CHECK(isNear(stats.averageHz, rate));
        CHECK(stats.nearestHz == rate);
        CHECK(isNear(stats.regularPercent, 100));
    }
}

void testPauseIsLeftOut() {
    std::vector<double> times;
    addReports(times, 101, 1000);
    addReports(times, 1, 700000);
    addReports(times, 100, 1000);
    const std::vector<double> intervals = reportIntervals(times);
    CHECK(intervals.size() == 200);
    CHECK(isNear(calculateStats(intervals).averageHz, 1000));
}

void testPauseBeforeAGroupIsLeftOut() {
    // 60 ms shared by 10 reports would look like 6 ms per report.
    std::vector<double> times = {0};
    addReports(times, 1, 60000);
    addReports(times, 9, 2);
    CHECK(reportIntervals(times).empty());
}

void testReportsAtTheSameMoment() {
    // An 8000 Hz mouse, but the program gets 8 reports at once every 1 ms.
    std::vector<double> times;
    for (int group = 0; group < 101; group++) {
        for (int i = 0; i < 8; i++) {
            times.push_back(group * 1000.0 + i * 2);
        }
    }
    const std::vector<double> intervals = reportIntervals(times);
    const Stats stats = calculateStats(intervals);
    CHECK(intervals.size() == 800);
    CHECK(isNear(stats.typicalHz, 8000));
    CHECK(isNear(stats.averageHz, 8000));
}

void testReportsWithTheSameTime() {
    // A 4000 Hz mouse, 4 reports were waiting each time the program woke up.
    std::vector<double> times;
    for (int group = 0; group < 101; group++) {
        for (int i = 0; i < 4; i++) {
            times.push_back(group * 1000.0);
        }
    }
    const std::vector<double> intervals = reportIntervals(times);
    const Stats stats = calculateStats(intervals);
    CHECK(intervals.size() == 400);
    CHECK(isNear(stats.typicalHz, 4000));
    CHECK(isNear(stats.averageHz, 4000));
}

void testIrregularIntervals() {
    // 80 intervals of 1 ms and 20 of 3 ms: 100 reports in 140 ms.
    std::vector<double> times = {0};
    for (int i = 0; i < 20; i++) {
        addReports(times, 4, 1000);
        addReports(times, 1, 3000);
    }
    const Stats stats = calculateStats(reportIntervals(times));
    CHECK(isNear(stats.typicalHz, 1000));
    CHECK(isNear(stats.averageHz, 714.29));
    CHECK(isNear(stats.regularPercent, 80));
}

void testNoIntervals() {
    CHECK(reportIntervals({}).empty());
    CHECK(reportIntervals({5}).empty());
    CHECK(reportIntervals({5, 5, 5}).empty());
}

void testMiceAreNotMixed() {
    const int mouseA = 0;
    const int mouseB = 0;
    std::vector<Report> reports;
    for (int i = 0; i < 100; i++) {
        reports.push_back({&mouseA, i * 1000.0});
        if (i % 2 == 0) {
            reports.push_back({&mouseB, i * 1000.0 + 500});
        }
    }
    const std::vector<double> times = timesOfBusiestMouse(reports);
    CHECK(times.size() == 100);
    CHECK(isNear(calculateStats(reportIntervals(times)).typicalHz, 1000));
    CHECK(timesOfBusiestMouse({}).empty());
}

void testMedian() {
    CHECK(isNear(median({3, 1, 2}), 2));
    CHECK(isNear(median({4, 1, 2, 3}), 2.5));
}

void testNearestStandardRate() {
    CHECK(nearestStandardRate(10) == 125);
    CHECK(nearestStandardRate(970) == 1000);
    CHECK(nearestStandardRate(20000) == 8000);
}

void testCountPerRate() {
    const std::vector<int> expected = {1, 0, 0, 2, 0, 0, 1};
    CHECK(countPerRate({8000, 1000, 990, 125}) == expected);
}

int main() {
    testEveryStandardRate();
    testPauseIsLeftOut();
    testPauseBeforeAGroupIsLeftOut();
    testReportsAtTheSameMoment();
    testReportsWithTheSameTime();
    testIrregularIntervals();
    testNoIntervals();
    testMiceAreNotMixed();
    testMedian();
    testNearestStandardRate();
    testCountPerRate();

    if (failures > 0) {
        std::printf("%d checks failed\n", failures);
        return 1;
    }
    std::printf("all tests passed\n");
    return 0;
}
