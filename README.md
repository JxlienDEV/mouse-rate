# mouse-rate

[![Tests](https://github.com/JxlienDEV/mouse-rate/actions/workflows/test.yml/badge.svg)](https://github.com/JxlienDEV/mouse-rate/actions/workflows/test.yml)

A small Windows console program that measures how many times per second a mouse reports its movement. This number is called the polling rate and is given in Hz.

The box of a mouse may say 1000 Hz, but the setting in its software, a wireless connection or Windows can lower that. mouse-rate counts the reports that really reach a program.

**On Windows 11 the result can be too low.** Windows 11 [limits how many mouse messages background programs get](https://blogs.windows.com/windowsdeveloper/2023/05/26/delivering-delightful-performance-for-more-than-one-billion-users-worldwide/), and mouse-rate counts as one, because its window is invisible and never has the focus.

**A result near 125 Hz on Windows 11 is usually this limit and says nothing about the mouse.** Microsoft does not give a number in that post. On the one Windows 11 PC where this was checked, almost all reports arrived about 8 ms apart, which is 125 Hz, although the cursor moved much more often. A 1000 Hz mouse can therefore be shown as 125 Hz. The program prints a note next to such a result.

## Build

You need Visual Studio 2022 with "Desktop development with C++" and its component "C++ CMake tools for Windows". Open the "Developer PowerShell for VS 2022":

```
git clone https://github.com/JxlienDEV/mouse-rate.git
cd mouse-rate
cmake -S . -B build
cmake --build build --config Release
```

The program is then `build\Release\mouse-rate.exe`. It is a single file that also runs on a PC without Visual Studio.

## Usage

In the same PowerShell window, still in the `mouse-rate` folder:

```
.\build\Release\mouse-rate.exe --seconds 10
```

`--seconds` is optional and takes a number from 1 to 60. Without it the program measures for 5 seconds. Move the mouse quickly in circles during that time. A mouse only sends a report when it has moved, so slow movement gives a lower rate.

Example of the output. The numbers are made up to show the format, they are not a measurement:

```
Move the mouse quickly in circles for 5 seconds.

Reports:       4800
Typical rate:  1000 Hz
Average rate:  968 Hz while moving
Standard rate: 1000 Hz is the closest
Regular:       94 % of the intervals are within 20 % of the typical one

Intervals, sorted by the closest standard rate:
  125 Hz (8.000 ms)   0.0 %
  250 Hz (4.000 ms)   0.5 %
  500 Hz (2.000 ms)   2.0 % #
 1000 Hz (1.000 ms)  97.0 % #################################################
 2000 Hz (0.500 ms)   0.5 %
 4000 Hz (0.250 ms)   0.0 %
 8000 Hz (0.125 ms)   0.0 %

Windows 11 can slow down reports for background programs like this one.
The real rate of the mouse can be higher, see the README.
```

| Exit code | Meaning |
|---|---|
| 0 | The measurement worked |
| 1 | Too few reports, the mouse was not moved enough |
| 2 | Wrong arguments |
| 3 | Windows did not allow the program to receive mouse reports |

## How it measures

1. An invisible window asks Windows for the reports of all mice (Raw Input).
2. When reports arrive, the program reads the high-resolution clock of Windows (`QueryPerformanceCounter`) once and gives this time to all reports that are waiting.
3. Only the mouse with the most reports counts. The reports of two mice are never mixed.
4. Gaps of more than 20 ms are pauses in the movement and are left out.
5. The typical rate comes from the median, the interval in the middle when all are sorted by length. A few long intervals do not change it, but they do lower the average.

The time says when the program received the report, not when the mouse sent it. At high rates several reports can be waiting at the same moment. Reports with the same time, or less than 0.03 ms apart, are treated as one group, and the time since the previous group is divided equally between them. How regular the reports inside a group were is lost. On a very busy PC a group can also be split, and then the typical rate is too high. If it is far above the average rate, do not trust it and measure again. For 4000 and 8000 Hz, "Regular" and the histogram say more about the PC than about the mouse.

The program reads movement only. It ignores buttons and the wheel, does not read the keyboard, writes no files and does not use the network.

## Limits

- The PC can delay reports when it is busy. Close games and other heavy programs before you measure.
- The closest standard rate is only a comparison. A mouse with 1500 Hz is shown as 1000 or 2000 Hz.
- Touchpads and remote desktop connections do not work like a normal mouse, so their numbers mean little.

## Tests

```
ctest --test-dir build -C Release --output-on-failure
```

The tests check the calculation with made-up times: all standard rates, pauses, groups of reports, irregular intervals and two mice at once. They do not move a mouse, so the part that receives reports from Windows is not covered. GitHub Actions also checks the exit code for a wrong argument.

## License

[MIT](LICENSE)
