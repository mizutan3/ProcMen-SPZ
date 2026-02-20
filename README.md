# ProcMen-SPZ - Windows Process Manager (Mini Task Manager)

Console-based process viewer and manager for Windows — educational project demonstrating usage of **Windows API** for process enumeration, memory stats, priority control and termination.

Similar to a very simplified version of Task Manager.

https://github.com/YOUR_USERNAME/YOUR_REPO_NAME

## Features

- List running processes with sorting (by PID, memory, threads, CPU time)
- Show memory usage (in MB), thread count, cumulative CPU time
- Terminate (kill) any process (with confirmation)
- Change process priority class
- View detailed info: full path, file size, creation date, priority

##  Example process list:
PID      Mem (MB)    Threads   CPU time (s)   Process
1234     45.2        12        1842           explorer.exe
5678     320.1       45        12450          chrome.exe

## Requirements

- Windows 10 / 11 (tested on Windows 10+)
- Visual Studio 2019 / 2022 or compatible C++ compiler
- Run as Administrator for full access to all processes

## Build & Run

1. Open the project in Visual Studio
2. Build `ProcessManager.cpp` → produces `ProcessManager.exe`
3. (Optional) Build `Launcher.cpp` → simple starter that runs the manager
4. Run `ProcessManager.exe` (preferably as Administrator)

Or from command line (if using MSVC):

```bash
cl ProcessManager.cpp /EHsc /link psapi.lib Shlwapi.lib
