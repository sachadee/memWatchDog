// processWin.cpp
#include "utils.h"
#include "processWin.h"
#include "config.h"   // Necessário se GetMemoryLoad() estiver aqui
#include <windows.h>
#include <tlhelp32.h>
#include <winternl.h>
#include <psapi.h>     // Necessário para EmptyWorkingSet
#include <vector>
#include <fstream>
#include <string>

// 1. Definição das variáveis de estado da limpeza
int cleanCount = 0;
int cleanTotal = 0;
BOOL isAdmin = FALSE;
unsigned long long freedBytes = 0;
int mmemL = 0;
std::wstring suspendedProcessName = L"None";

// 2. Funções externas que estão no main.cpp ou em outro utilitário
// (Adicionei aqui como declaração externa para compilar sem erros)

extern std::wstring getProcessUsingMostMemory();

// 3. Estruturas internas para manipulação de janelas (as que já tínhamos)
struct EnumWindowsData {
    DWORD targetPid;
    HWND foundHwnd;
};

static BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
    EnumWindowsData* data = reinterpret_cast<EnumWindowsData*>(lParam);
    DWORD lpdwProcessId;
    GetWindowThreadProcessId(hwnd, &lpdwProcessId);
    if (lpdwProcessId == data->targetPid && GetWindow(hwnd, GW_OWNER) == NULL && IsWindowVisible(hwnd)) {
        data->foundHwnd = hwnd;
        return FALSE;
    }
    return TRUE;
}

void MinimizeProcessWindow(DWORD pid) {
    EnumWindowsData data = { pid, NULL };
    EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&data));
    if (data.foundHwnd != NULL) {
        ShowWindowAsync(data.foundHwnd, SW_MINIMIZE);
        Sleep(30);
    }
}

void ChangeProcessWindowState(DWORD pid, int nCmdShow) {
    EnumWindowsData data = { pid, NULL };
    EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&data));
    if (data.foundHwnd != NULL) {
        ShowWindowAsync(data.foundHwnd, nCmdShow);
        if (nCmdShow == SW_RESTORE || nCmdShow == SW_MAXIMIZE) {
            SetForegroundWindow(data.foundHwnd);
        }
        Sleep(50);
    }
}

// 4. Suas novas funções de limpeza e privilégios
BOOL EnablePrivilege(LPCWSTR privilegeName) {
    HANDLE hToken = NULL;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken))
        return FALSE;

    TOKEN_PRIVILEGES tp = {};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    if (!LookupPrivilegeValueW(NULL, privilegeName, &tp.Privileges[0].Luid)) {
        CloseHandle(hToken);
        return FALSE;
    }

    BOOL ok = AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(tp), NULL, NULL);
    DWORD err = GetLastError();
    CloseHandle(hToken);
    return ok && err == ERROR_SUCCESS;
}

BOOL EmptyOneProcess(DWORD pid) {
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_SET_QUOTA, FALSE, pid);
    if (!hProcess) {
        hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_QUOTA, FALSE, pid);
    }
    if (!hProcess)
        return FALSE;
    BOOL result = EmptyWorkingSet(hProcess);
    CloseHandle(hProcess);
    return result;
}

static const SYSTEM_INFORMATION_CLASS SystemMemoryListInformation = static_cast<SYSTEM_INFORMATION_CLASS>(80);

enum SYSTEM_MEMORY_LIST_COMMAND {
    MemoryCaptureAccessedBits         = 0,
    MemoryCaptureAndResetAccessedBits = 1,
    MemoryEmptyWorkingSets            = 2,
    MemoryFlushModifiedList           = 3,
    MemoryPurgeStandbyList            = 4,
    MemoryPurgeLowPriorityStandbyList = 5
};

typedef NTSTATUS (WINAPI *pNtSetSystemInformation)(
    SYSTEM_INFORMATION_CLASS SystemInformationClass,
    PVOID SystemInformation,
    ULONG SystemInformationLength
);

BOOL EmptySystemWorkingSets() {
    HMODULE hNtdll = GetModuleHandleW(L"C:\\WINDOWS\\system32\\ntdll.dll");
    if (!hNtdll) return FALSE;
    auto NtSetSystemInformation = (pNtSetSystemInformation)GetProcAddress(hNtdll, "NtSetSystemInformation");
    if (!NtSetSystemInformation) return FALSE;
    SYSTEM_MEMORY_LIST_COMMAND command = MemoryEmptyWorkingSets;
    NTSTATUS status = NtSetSystemInformation(SystemMemoryListInformation, &command, sizeof(command));
    return NT_SUCCESS(status);
}

void DoClean() {
    if (IsRunningAsAdmin()) {
        MEMORYSTATUSEX memBefore = { sizeof(memBefore) };
        GlobalMemoryStatusEx(&memBefore);

        EnablePrivilege(SE_DEBUG_NAME);
        EnablePrivilege(SE_INCREASE_QUOTA_NAME);
        EnablePrivilege(SE_PROF_SINGLE_PROCESS_NAME);
        
        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnapshot == INVALID_HANDLE_VALUE) {
            return;
        }

        PROCESSENTRY32W pe = {};
        pe.dwSize = sizeof(pe);

        std::vector<DWORD> pids;
        if (Process32FirstW(hSnapshot, &pe)) {
            do {
                pids.push_back(pe.th32ProcessID);
            } while (Process32NextW(hSnapshot, &pe));
        }
        CloseHandle(hSnapshot);

        int success = 0, accessDenied = 0, failed = 0;

        for (DWORD pid : pids) {
            if (pid == 0) continue;

            if (EmptyOneProcess(pid)) {
                ++success;
            } else {
                DWORD err = GetLastError();
                if (err == ERROR_ACCESS_DENIED) {
                    ++accessDenied;
                } else {
                    ++failed;
                }
            }
        }
        EmptySystemWorkingSets();

        MEMORYSTATUSEX memAfter = { sizeof(memAfter) };
        GlobalMemoryStatusEx(&memAfter);
        if (memAfter.ullAvailPhys > memBefore.ullAvailPhys) {
            freedBytes = memAfter.ullAvailPhys - memBefore.ullAvailPhys;
        }
        cleanCount++;
        cleanTotal = cleanTotal + int(freedBytes);
        mmemL = GetMemoryLoad();
        std::wstring freedStr = FormatBytes(freedBytes);
        std::wstring pref = L"isAd: " + std::to_wstring(isAdmin) +
                            L" | Memory: " + std::to_wstring(mmemL) +
                            L"% | Cleaned: " + std::to_wstring(cleanCount) +
                            L" | Freed: " + freedStr +
                            L" | Most Consumer: " + getProcessUsingMostMemory() +
                            L" | Suspended : " + suspendedProcessName;

        std::wofstream log(L".\\taskcheck.log", std::ios::app);
        log << L"Emptied: " << success
            << L"  System: " << accessDenied
            << L"  OtherFailures: " << failed << L"\n"
            << pref << L"\n";
    }
}


typedef LONG(NTAPI* NtSuspendProcess)(IN HANDLE ProcessHandle);
typedef LONG(NTAPI* NtResumeProcess)(IN HANDLE ProcessHandle);

// Caso PROCESS_SUSPEND_RESUME não esteja definida nos headers padrões do MinGW:
#ifndef PROCESS_SUSPEND_RESUME
#define PROCESS_SUSPEND_RESUME (0x0800)
#endif

void SuspendOrResumeByName(const std::wstring& processName, bool suspend) {
    if (processName.empty()) return;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);

    NtSuspendProcess pfnNtSuspendProcess =
        (NtSuspendProcess)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtSuspendProcess");
    NtResumeProcess pfnNtResumeProcess =
        (NtResumeProcess)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtResumeProcess");

    if (!pfnNtSuspendProcess || !pfnNtResumeProcess) {
        CloseHandle(snap);
        return;
    }

    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, processName.c_str()) == 0) {

                if (suspend) {
                    MinimizeProcessWindow(pe.th32ProcessID);
                }

                HANDLE hProc = OpenProcess(PROCESS_SUSPEND_RESUME | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                if (hProc) {
                    if (suspend)
                        pfnNtSuspendProcess(hProc);
                    else
                        pfnNtResumeProcess(hProc);
                    CloseHandle(hProc);
                }

                if (!suspend) {
                    ChangeProcessWindowState(pe.th32ProcessID, SW_RESTORE);
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}