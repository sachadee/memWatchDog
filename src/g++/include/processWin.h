// processWin.h
#ifndef PROCESS_WIN_H
#define PROCESS_WIN_H

#include <windows.h>
#include <string>

extern int cleanCount;
extern int cleanTotal;
extern unsigned long long freedBytes;
extern int mmemL;
extern BOOL isAdmin;
extern std::wstring suspendedProcessName;

void MinimizeProcessWindow(DWORD pid);
void ChangeProcessWindowState(DWORD pid, int nCmdShow);
BOOL EnablePrivilege(LPCWSTR privilegeName);
BOOL EmptyOneProcess(DWORD pid);
BOOL EmptySystemWorkingSets();
void DoClean();
void SuspendOrResumeByName(const std::wstring& processName, bool suspend);

#endif // PROCESS_WIN_H
