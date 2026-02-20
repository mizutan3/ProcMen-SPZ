#include <iostream>
#include <windows.h>
#include <string>

using namespace std;

int main() {
    wstring exe = L"ProcessManager.exe";

    wstring cmd = L"\"" + exe + L"\"";

    STARTUPINFOW si{};
    PROCESS_INFORMATION pi{};
    si.cb = sizeof(si);

    if (!CreateProcessW(
        nullptr,
        const_cast<wchar_t*>(cmd.c_str()),
        nullptr, nullptr,
        FALSE, 0,
        nullptr, nullptr,
        &si, &pi))
    {
        cerr << "Failed to start " << string(exe.begin(), exe.end())
             << " - Error: " << GetLastError() << "\n";
        return 1;
    }

    WaitForSingleObject(pi.hProcess, INFINITE);

    DWORD exitCode;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    cout << "ProcessManager exited with code " << exitCode << ".\n";
    return 0;
}
