// Measures how often a mouse reports its movement.
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "stats.h"

const int exitOk = 0;
const int exitNoResult = 1;
const int exitWrongArguments = 2;
const int exitWindowsError = 3;

const int defaultSeconds = 5;
const int maxSeconds = 60;
const int focusWaitMs = 10000;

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

// Opens a small window in the middle of the screen. Windows 11 slows down mouse
// reports for programs in the background, so this one has to be in front.
HWND openWindow() {
    const int width = 480;
    const int height = 200;
    const int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    const int y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
    // The built-in class "STATIC" already draws its text. SS_NOTIFY lets it
    // react to clicks, so the user can bring it to the front.
    HWND window = CreateWindowExW(
        WS_EX_TOPMOST, L"STATIC",
        L"mouse-rate\n\nMove the mouse quickly in circles.\nIf nothing happens, click here.",
        WS_CAPTION | WS_SYSMENU | WS_VISIBLE | SS_CENTER | SS_NOTIFY,
        x, y, width, height, nullptr, nullptr, nullptr, nullptr);
    // Without this Windows uses its font from the 1990s.
    HFONT font = CreateFontW(24, 0, 0, 0, FW_NORMAL, 0, 0, 0, 0, 0, 0, 0, 0, L"Segoe UI");
    SendMessageW(window, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    return window;
}

// Asks Windows to send the reports of all mice while the window is in front.
bool registerForMouseReports(HWND window) {
    RAWINPUTDEVICE device = {};
    device.usUsagePage = 0x01;  // generic desktop devices
    device.usUsage = 0x02;      // mouse
    device.hwndTarget = window;
    return RegisterRawInputDevices(&device, 1, sizeof(device)) != FALSE;
}

// Windows decides which program is in front. If it does not allow this one,
// the user has a few seconds to click the window.
bool waitForFocus(HWND window) {
    SetForegroundWindow(window);
    const ULONGLONG end = GetTickCount64() + focusWaitMs;
    while (GetForegroundWindow() != window) {
        // IsWindow is false when the user has closed it.
        if (!IsWindow(window) || GetTickCount64() >= end) {
            return false;
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            DispatchMessageW(&message);
        }
    }
    return true;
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
// Returns false if the window was closed or another one came to the front.
bool measure(HWND window, int seconds, std::vector<Report>& reports) {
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

        if (GetForegroundWindow() != window) {
            return false;
        }
    }
    return true;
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

    const HWND window = openWindow();
    if (window == nullptr || !registerForMouseReports(window)) {
        std::fprintf(stderr, "Windows does not deliver mouse reports, error %lu\n",
                     GetLastError());
        return exitWindowsError;
    }

    std::printf("Move the mouse quickly in circles for %d seconds.\n", seconds);
    std::fflush(stdout);  // show the text now, also when the output is redirected

    std::vector<Report> reports;
    const bool complete = waitForFocus(window) && measure(window, seconds, reports);
    DestroyWindow(window);
    if (!complete) {
        std::fprintf(stderr, "The window has to stay in front during the measurement.\n");
        return exitNoResult;
    }

    const std::vector<double> times = timesOfBusiestMouse(reports);
    const std::vector<double> intervals = reportIntervals(times);
    if (intervals.size() < minIntervals) {
        std::fprintf(stderr, "Too few reports (%zu). Keep the mouse moving the whole time.\n",
                     times.size());
        return exitNoResult;
    }

    const Stats stats = calculateStats(intervals);
    std::printf("\nReports:       %zu\n", times.size());
    std::printf("Typical rate:  %.0f Hz\n", stats.typicalHz);
    std::printf("Average rate:  %.0f Hz while moving\n", stats.averageHz);
    std::printf("Standard rate: %d Hz is the closest\n", stats.nearestHz);
    std::printf("Regular:       %.0f %% of the intervals are within 20 %% of the typical one\n",
                stats.regularPercent);
    printHistogram(intervals);
    return exitOk;
}
