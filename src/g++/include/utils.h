// utils.h
#ifndef UTILS_H
#define UTILS_H

#include <windows.h>
#include <string>

// Protótipos das funções utilitárias
bool single_instance(const char *name);
std::wstring FormatBytes(unsigned long long bytes);
std::wstring getProcessUsingMostMemory();
bool IsRunningAsAdmin();

#endif // UTILS_H