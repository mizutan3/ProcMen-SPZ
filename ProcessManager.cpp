#include <iostream>
#include <iomanip>
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <string>
#include <vector>
#include <algorithm>
#include <Shlwapi.h>

#pragma comment(lib, "Shlwapi.lib")
#pragma comment(lib, "psapi.lib")

using namespace std;

struct ProcessInfo {
    DWORD pid;
    string name;
    SIZE_T memory;         // WorkingSetSize in bytes
    ULONGLONG cpuTimeSec;  // Cumulative kernel + user time in seconds
    DWORD numThreads;
};

// ────────────────────────────────────────────────
// Helper: Get last error as string
// ────────────────────────────────────────────────
string GetLastErrorAsString() {
    DWORD error = GetLastError();
    if (error == 0) return "No error";

    LPSTR buffer = nullptr;
    FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, error, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPSTR)&buffer, 0, nullptr);

    string msg = buffer ? buffer : "Unknown error";
    if (buffer) LocalFree(buffer);
    return msg + " (code " + to_string(error) + ")";
}

// ────────────────────────────────────────────────
// Check if running elevated
// ────────────────────────────────────────────────
bool IsElevated() {
    BOOL elevated = FALSE;
    HANDLE token = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        TOKEN_ELEVATION info;
        DWORD size = sizeof(info);
        if (GetTokenInformation(token, TokenElevation, &info, sizeof(info), &size)) {
            elevated = info.TokenIsElevated;
        }
        CloseHandle(token);
    }
    return elevated != FALSE;
}

// ────────────────────────────────────────────────
// Get process executable name
// ────────────────────────────────────────────────
string GetProcessName(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!h) return "<access denied>";

    WCHAR path[MAX_PATH] = L"<unknown>";
    DWORD len = MAX_PATH;
    string name = "<unknown>";

    if (QueryFullProcessImageNameW(h, 0, path, &len)) {
        WCHAR* filename = PathFindFileNameW(path);
        wstring ws(filename);
        name = string(ws.begin(), ws.end());
    }

    CloseHandle(h);
    return name;
}

// ────────────────────────────────────────────────
// Collect process list
// ────────────────────────────────────────────────
vector<ProcessInfo> GetProcesses() {
    vector<ProcessInfo> procs;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        cout << "CreateToolhelp32Snapshot failed: " << GetLastErrorAsString() << "\n";
        return procs;
    }

    PROCESSENTRY32 pe{};
    pe.dwSize = sizeof(pe);

    if (!Process32First(snap, &pe)) {
        cout << "Process32First failed: " << GetLastErrorAsString() << "\n";
        CloseHandle(snap);
        return procs;
    }

    do {
        string name = GetProcessName(pe.th32ProcessID);
        if (name == "<access denied>" || name == "<unknown>") continue;

        HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pe.th32ProcessID);
        if (!h) continue;

        PROCESS_MEMORY_COUNTERS mem{};
        ULONGLONG cpuSec = 0;

        if (GetProcessMemoryInfo(h, &mem, sizeof(mem))) {
            FILETIME ftCreate, ftExit, ftKernel, ftUser;
            if (GetProcessTimes(h, &ftCreate, &ftExit, &ftKernel, &ftUser)) {
                ULARGE_INTEGER u, k;
                u.LowPart = ftUser.dwLowDateTime;   u.HighPart = ftUser.dwHighDateTime;
                k.LowPart = ftKernel.dwLowDateTime; k.HighPart = ftKernel.dwHighDateTime;
                ULONGLONG total = u.QuadPart + k.QuadPart;
                cpuSec = total / 10000000ULL;  // 100-ns intervals → seconds
            }
        }

        procs.push_back({ pe.th32ProcessID, name, mem.WorkingSetSize, cpuSec, pe.cntThreads });

        CloseHandle(h);
    } while (Process32Next(snap, &pe));

    CloseHandle(snap);
    return procs;
}

// ────────────────────────────────────────────────
// List & sort processes
// ────────────────────────────────────────────────
void ListProcesses() {
    auto procs = GetProcesses();
    if (procs.empty()) {
        cout << "No accessible processes found.\n";
        return;
    }

    cout << "\nSort by:\n"
         << " 1. PID ↑     2. PID ↓\n"
         << " 3. Memory ↑  4. Memory ↓\n"
         << " 5. Threads ↑ 6. Threads ↓\n"
         << " 7. CPU time ↑ 8. CPU time ↓\n"
         << "Choice: ";
    int opt;
    cin >> opt;

    auto cmp = [](const ProcessInfo& a, const ProcessInfo& b) { return false; };

    switch (opt) {
        case 1: cmp = [](auto& a, auto& b){ return a.pid < b.pid; }; break;
        case 2: cmp = [](auto& a, auto& b){ return a.pid > b.pid; }; break;
        case 3: cmp = [](auto& a, auto& b){ return a.memory < b.memory; }; break;
        case 4: cmp = [](auto& a, auto& b){ return a.memory > b.memory; }; break;
        case 5: cmp = [](auto& a, auto& b){ return a.numThreads < b.numThreads; }; break;
        case 6: cmp = [](auto& a, auto& b){ return a.numThreads > b.numThreads; }; break;
        case 7: cmp = [](auto& a, auto& b){ return a.cpuTimeSec < b.cpuTimeSec; }; break;
        case 8: cmp = [](auto& a, auto& b){ return a.cpuTimeSec > b.cpuTimeSec; }; break;
        default:
            cout << "Invalid → sorting by PID\n";
            cmp = [](auto& a, auto& b){ return a.pid < b.pid; };
    }

    sort(procs.begin(), procs.end(), cmp);

    cout << "\n"
         << left
         << setw(8)  << "PID"
         << setw(12) << "Mem (MB)"
         << setw(9)  << "Threads"
         << setw(14) << "CPU time (s)"
         << "Process\n"
         << string(65, '-') << "\n";

    for (const auto& p : procs) {
        cout << left
             << setw(8)  << p.pid
             << setw(12) << fixed << setprecision(1) << (p.memory / 1048576.0)
             << setw(9)  << p.numThreads
             << setw(14) << p.cpuTimeSec
             << p.name << "\n";
    }
}

// ────────────────────────────────────────────────
// Terminate process (with confirmation)
// ────────────────────────────────────────────────
void KillProcess(DWORD pid) {
    cout << "\nWARNING: Terminating PID " << pid << ".\n"
         << "This cannot be undone. Proceed? (y/n): ";
    char c;
    cin >> c;
    if (tolower(c) != 'y') {
        cout << "Cancelled.\n";
        return;
    }

    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (!h) {
        cout << "Cannot open process: " << GetLastErrorAsString() << "\n";
        return;
    }

    if (TerminateProcess(h, 1)) {
        cout << "Process " << pid << " terminated.\n";
    } else {
        cout << "Failed to terminate: " << GetLastErrorAsString() << "\n";
    }

    CloseHandle(h);
}

// ────────────────────────────────────────────────
// Change process priority (your original logic + better errors)
// ────────────────────────────────────────────────
void SetProcessPriority(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
    if (!h) {
        cout << "Cannot open process: " << GetLastErrorAsString() << "\n";
        return;
    }

    cout << "\nPriority for PID " << pid << ":\n"
         << "1. Realtime     2. High\n"
         << "3. Above Normal 4. Normal\n"
         << "5. Below Normal 6. Idle\n"
         << "Choice: ";
    int ch;
    cin >> ch;

    DWORD prio = 0;
    switch (ch) {
        case 1: prio = REALTIME_PRIORITY_CLASS;  break;
        case 2: prio = HIGH_PRIORITY_CLASS;      break;
        case 3: prio = ABOVE_NORMAL_PRIORITY_CLASS; break;
        case 4: prio = NORMAL_PRIORITY_CLASS;    break;
        case 5: prio = BELOW_NORMAL_PRIORITY_CLASS; break;
        case 6: prio = IDLE_PRIORITY_CLASS;      break;
        default:
            cout << "Invalid choice.\n";
            CloseHandle(h);
            return;
    }

    if (SetPriorityClass(h, prio)) {
        cout << "Priority changed.\n";
    } else {
        cout << "Failed to set priority: " << GetLastErrorAsString() << "\n";
    }

    CloseHandle(h);
}

// ────────────────────────────────────────────────
// Show detailed info about one process
// ────────────────────────────────────────────────
void ShowProcessDetails(DWORD pid) {
    HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!h) {
        cout << "Cannot open process: " << GetLastErrorAsString() << "\n";
        return;
    }

    WCHAR path[MAX_PATH] = L"<unknown>";
    if (GetModuleFileNameExW(h, nullptr, path, MAX_PATH)) {
        wstring ws(path);
        string fullPath(ws.begin(), ws.end());
        cout << "Path: " << fullPath << "\n";

        WIN32_FILE_ATTRIBUTE_DATA attr{};
        if (GetFileAttributesExW(path, GetFileExInfoStandard, &attr)) {
            cout << "Size: " << attr.nFileSizeLow << " bytes\n";

            FILETIME ft = attr.ftCreationTime;
            SYSTEMTIME stUTC, stLocal;
            FileTimeToSystemTime(&ft, &stUTC);
            SystemTimeToTzSpecificLocalTime(nullptr, &stUTC, &stLocal);

            cout << "Created: "
                 << stLocal.wYear << "-" << setfill('0') << setw(2) << stLocal.wMonth << "-"
                 << setw(2) << stLocal.wDay << " "
                 << setw(2) << stLocal.wHour << ":"
                 << setw(2) << stLocal.wMinute << ":"
                 << setw(2) << stLocal.wSecond << "\n";
        }
    }

    DWORD prio = GetPriorityClass(h);
    if (prio) {
        cout << "Priority: ";
        switch (prio) {
            case REALTIME_PRIORITY_CLASS:      cout << "Realtime";      break;
            case HIGH_PRIORITY_CLASS:          cout << "High";          break;
            case ABOVE_NORMAL_PRIORITY_CLASS:  cout << "Above Normal";  break;
            case NORMAL_PRIORITY_CLASS:        cout << "Normal";        break;
            case BELOW_NORMAL_PRIORITY_CLASS:  cout << "Below Normal";  break;
            case IDLE_PRIORITY_CLASS:          cout << "Idle";          break;
            default:                           cout << "Unknown";
        }
        cout << "\n";
    }

    CloseHandle(h);
}

// ────────────────────────────────────────────────
// Main
// ────────────────────────────────────────────────
int main() {
    SetConsoleOutputCP(65001);  // UTF-8 (recommended)
    // setlocale(LC_ALL, "Ukrainian");  // optional – comment if you prefer English

    if (!IsElevated()) {
        cout << "\nWARNING: Run as Administrator for full access to all processes.\n\n";
    }

    int choice, pid;
    do {
        cout << "=== Process Manager ===\n"
             << "1. List processes\n"
             << "2. Kill process\n"
             << "3. Change priority\n"
             << "4. Show details\n"
             << "5. Exit\n"
             << "→ ";
        cin >> choice;

        switch (choice) {
            case 1: ListProcesses(); break;
            case 2:
                cout << "PID: "; cin >> pid;
                KillProcess(pid);
                break;
            case 3:
                cout << "PID: "; cin >> pid;
                SetProcessPriority(pid);
                break;
            case 4:
                cout << "PID: "; cin >> pid;
                ShowProcessDetails(pid);
                break;
            case 5: cout << "Goodbye.\n"; break;
            default: cout << "Invalid choice.\n";
        }
    } while (choice != 5);

    return 0;
}
