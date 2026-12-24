// utils.cpp
#include "utils.h"
#include <psapi.h>     // Necessário para GetProcessMemoryInfo e PROCESS_MEMORY_COUNTERS
#include <tlhelp32.h>  // Necessário para CreateToolhelp32Snapshot e PROCESSENTRY32W
#include <sstream>     // Necessário para std::wstringstream
#include <iomanip>     // Necessário para std::setprecision
#include <iostream>    // Necessário para std::wcerr e std::endl
#include <cstdlib>     // Necessário para std::exit

extern BOOL isAdmin; 

bool single_instance(const char *name) {
    HANDLE h = CreateMutexA(NULL, FALSE, name);
    if (!h) return false; // erro
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(h);
        std::exit(EXIT_FAILURE);
    }
    return true;
}

std::wstring FormatBytes(unsigned long long bytes) {
    std::wstringstream ss;
    ss << std::fixed << std::setprecision(0);
    if (bytes < 1024ULL) {
        ss << bytes << L" octets";
    }
    else if (bytes < 1024ULL * 1024ULL) {
        ss << (bytes / 1024.0) << L" KB";
    }
    else if (bytes < 1024ULL * 1024ULL * 1024ULL) {
        ss << (bytes / (1024.0 * 1024.0)) << L" MB";
    }
    else {
        ss << (bytes / (1024.0 * 1024.0 * 1024.0)) << L" GB";
    }
    return ss.str();
}

std::wstring getProcessUsingMostMemory() {
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        std::wcerr << L"Failed to create snapshot." << std::endl;
        return L"Unknown";
    }

    PROCESSENTRY32W pe32;
    pe32.dwSize = sizeof(PROCESSENTRY32W);

    if (!Process32FirstW(hSnapshot, &pe32)) {
        CloseHandle(hSnapshot);
        return L"Unknown";
    }

    DWORD maxPid = 0;
    std::wstring maxProcessName = L"";
    SIZE_T maxMemory = 0;

    do {
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pe32.th32ProcessID);
        if (hProcess != NULL) {
            PROCESS_MEMORY_COUNTERS pmc;
            if (GetProcessMemoryInfo(hProcess, (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc))) {
                if (pmc.WorkingSetSize > maxMemory) {
                    maxMemory = pmc.WorkingSetSize;
                    maxPid = pe32.th32ProcessID;
                    maxProcessName = pe32.szExeFile;
                }
            }
            CloseHandle(hProcess);
        }
    } while (Process32NextW(hSnapshot, &pe32));

    CloseHandle(hSnapshot);

    return maxProcessName;
}


bool IsRunningAsAdmin() {
    PSID adminGroup = NULL;
    SID_IDENTIFIER_AUTHORITY NtAuthority = SECURITY_NT_AUTHORITY;

    if (AllocateAndInitializeSid(&NtAuthority, 2,
                                 SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS,
                                 0, 0, 0, 0, 0, 0,
                                 &adminGroup))
    {
        CheckTokenMembership(NULL, adminGroup, &isAdmin);
        FreeSid(adminGroup);
    }
    return isAdmin == TRUE;
}