// config.cpp
#include "config.h"
#include <windows.h>
#include <shlwapi.h> // Necessário para PathRemoveFileSpecW

// 1. Definição real das variáveis globais (com valores padrão iniciais)
int cleanAt = 30;
int suspendAt = 0;
int loopSeconds = 4;

// 2. Implementação das suas funções
std::wstring GetConfigFilePath() {
    wchar_t buffer[MAX_PATH];
    GetModuleFileNameW(NULL, buffer, MAX_PATH);
    PathRemoveFileSpecW(buffer);
    std::wstring path = buffer;
    path += L"\\config.ini";
    return path;
}

int GetMemoryLoad() {
    MEMORYSTATUSEX memStatus;
    memStatus.dwLength = sizeof(memStatus);
    if (GlobalMemoryStatusEx(&memStatus)) {
        return (int)memStatus.dwMemoryLoad;
    }
    return -1;
}

void LoadSettings() {
    std::wstring iniPath = GetConfigFilePath();
    cleanAt = GetPrivateProfileIntW(L"Settings", L"CleanAt", 50, iniPath.c_str());
    suspendAt = GetPrivateProfileIntW(L"Settings", L"SuspendAt", 0, iniPath.c_str());
    loopSeconds = GetPrivateProfileIntW(L"Settings", L"LoopSeconds", 3, iniPath.c_str());
}

void SaveSettings() {
    std::wstring iniPath = GetConfigFilePath();

    WritePrivateProfileStringW(L"Settings", L"CleanAt", std::to_wstring(cleanAt).c_str(), iniPath.c_str());
    WritePrivateProfileStringW(L"Settings", L"SuspendAt", std::to_wstring(suspendAt).c_str(), iniPath.c_str());
    WritePrivateProfileStringW(L"Settings", L"LoopSeconds", std::to_wstring(loopSeconds).c_str(), iniPath.c_str());
}
