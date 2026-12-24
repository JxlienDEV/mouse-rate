// Measures how often a mouse reports its movement.
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "stats.h"

const int exitOk = 0;
const int exitTooFewReports = 1;
const int exitWrongArguments = 2;
const int exitWindowsError = 3;

const int defaultSeconds = 5;
const int maxSeconds = 60;

// Returns 0 if the arguments are wrong.
int readSeconds(int argc, char* argv[]) {
    if (argc == 1) {
        return defaultSeconds;
    }
    if (argc != 3 || std::strcmp(argv[1], "--seconds") != 0) {
        return 0;
    }
    char* end = nullptr;
    const long seconds = std::strtol(argv[2], &end, 10);
    // *end is the first character that is not part of the number, as in "5x".
    if (*end != '\0' || seconds < 1 || seconds > maxSeconds) {
        return 0;
    }
    return static_cast<int>(seconds);
}

// Asks Windows to send the reports of all mice to a window nobody can see.
bool registerForMouseReports() {
    // Raw Input needs a window. The built-in class "STATIC" is enough, because
    // the messages are read in measure() and not in a window procedure.
    HWND window = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0,
                                  HWND_MESSAGE, nullptr, nullptr, nullptr);
    if (window == nullptr) {
        return false;
    }

    RAWINPUTDEVICE device = {};
    device.usUsagePage = 0x01;  // generic desktop devices
    device.usUsage = 0x02;      // mouse
    // The window never has the focus. Without this flag it would get nothing.
    device.dwFlags = RIDEV_INPUTSINK;
    device.hwndTarget = window;
    return RegisterRawInputDevices(&device, 1, sizeof(device)) != FALSE;
}

// Adds the report to the list if the mouse moved.
void addMovement(HRAWINPUT handle, double timeUs, std::vector<Report>& reports) {
    RAWINPUT input;
    UINT size = sizeof(input);
    const UINT copied = GetRawInputData(handle, RID_INPUT, &input, &size,
                                        sizeof(RAWINPUTHEADER));
    if (copied == static_cast<UINT>(-1) || input.header.dwType != RIM_TYPEMOUSE) {
        return;
    }
    // Clicks and the wheel arrive here too, but without movement.
    if (input.data.mouse.lLastX != 0 || input.data.mouse.lLastY != 0) {
        reports.push_back({input.header.hDevice, timeUs});
    }
}

// Collects reports until the time is over. Prints nothing meanwhile, because
// writing to the console is slow and would delay the next report.
std::vector<Report> measure(int seconds) {
    std::vector<Report> reports;
    LARGE_INTEGER frequency;
    LARGE_INTEGER start;
    LARGE_INTEGER now;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);

    const double endUs = seconds * 1000000.0;
    double timeUs = 0;
    while (timeUs < endUs) {
        // Sleep until the next message arrives or the time is over.
        const DWORD remainingMs = static_cast<DWORD>((endUs - timeUs) / 1000) + 1;
        MsgWaitForMultipleObjects(0, nullptr, FALSE, remainingMs, QS_ALLINPUT);

        // Reports that were waiting together all get this one time. A new time
        // for each of them would measure how fast this program works.
        QueryPerformanceCounter(&now);
        timeUs = (now.QuadPart - start.QuadPart) * 1000000.0 / frequency.QuadPart;

        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_INPUT) {
                addMovement(reinterpret_cast<HRAWINPUT>(message.lParam), timeUs, reports);
            }
            // Windows frees the data of the report here.
            DispatchMessageW(&message);
        }
    }
    return reports;
}

void printHistogram(const std::vector<double>& intervalsUs) {
    const std::vector<int> counts = countPerRate(intervalsUs);
    std::printf("\nIntervals, sorted by the closest standard rate:\n");
    for (size_t i = 0; i < counts.size(); i++) {
        const double percent = 100.0 * counts[i] / intervalsUs.size();
        std::printf("%5d Hz (%.3f ms) %5.1f %% ", standardRates[i],
                    1000.0 / standardRates[i], percent);
        // One character stands for 2 %.
        for (int bar = 0; bar < static_cast<int>(percent / 2 + 0.5); bar++) {
            std::printf("#");
        }
        std::printf("\n");
    }
}

int main(int argc, char* argv[]) {
    const int seconds = readSeconds(argc, argv);
    if (seconds == 0) {
        std::fprintf(stderr, "Usage: mouse-rate [--seconds N], N from 1 to %d\n", maxSeconds);
        return exitWrongArguments;
    }

    if (!registerForMouseReports()) {
        std::fprintf(stderr, "Windows does not deliver mouse reports, error %lu\n",
                     GetLastError());
        return exitWindowsError;
    }

    std::printf("Move the mouse quickly in circles for %d seconds.\n", seconds);
    std::fflush(stdout);  // show the text now, also when the output is redirected

    const std::vector<double> times = timesOfBusiestMouse(measure(seconds));
    const std::vector<double> intervals = reportIntervals(times);
    if (intervals.size() < minIntervals) {
        std::fprintf(stderr, "Too few reports (%zu). Keep the mouse moving the whole time.\n",
                     times.size());
        return exitTooFewReports;
    }

    const Stats stats = calculateStats(intervals);
    std::printf("\nReports:       %zu\n", times.size());
    std::printf("Typical rate:  %.0f Hz\n", stats.typicalHz);
    std::printf("Average rate:  %.0f Hz while moving\n", stats.averageHz);
    std::printf("Standard rate: %d Hz is the closest\n", stats.nearestHz);
    if (stats.nearestHz == 125) {
        // Without this the user would take the limit for the rate of the mouse.
        std::printf("               On Windows 11 this is usually the limit for background\n"
                    "               programs and says nothing about the mouse.\n");
    }
    std::printf("Regular:       %.0f %% of the intervals are within 20 %% of the typical one\n",
                stats.regularPercent);
    printHistogram(intervals);
    std::printf("\nWindows 11 can slow down reports for background programs like this one.\n"
                "The real rate of the mouse can be higher, see the README.\n");
    return exitOk;
}
