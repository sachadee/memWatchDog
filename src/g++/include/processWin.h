// processWin.h
#ifndef PROCESS_WIN_H
#define PROCESS_WIN_H

#include <windows.h>
#include <string>

// Variáveis globais compartilhadas (Corrigidas para casar com o main)
extern int cleanCount;
extern int cleanTotal;
extern unsigned long long freedBytes; // Mudado para unsigned long long
extern int mmemL;
extern BOOL isAdmin;                  // Mudado de bool para BOOL (tipo do Windows)
extern std::wstring suspendedProcessName;

// Protótipos das funções
void MinimizeProcessWindow(DWORD pid);
void ChangeProcessWindowState(DWORD pid, int nCmdShow);
BOOL EnablePrivilege(LPCWSTR privilegeName);
BOOL EmptyOneProcess(DWORD pid);
BOOL EmptySystemWorkingSets();
void DoClean();
void SuspendOrResumeByName(const std::wstring& processName, bool suspend);

#endif // PROCESS_WIN_H
