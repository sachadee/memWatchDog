#include <windows.h>
#include <shellapi.h>
#include <tchar.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <math.h>
#include <string>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <shlwapi.h>
#include <vector>
#include <fstream>
#include <winternl.h>
#include <cstdlib>

#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Psapi.lib")
#pragma comment(lib, "Advapi32.lib")
#pragma comment(lib, "Shlwapi.lib")
#pragma comment(lib, "Ntdll.lib")

#define WM_TRAYICON (WM_USER + 1)
#define WM_RELOAD_INI_SETTINGS (WM_USER + 100)
#define WM_FORCE_CLEAN_NOW     (WM_USER + 101)

constexpr auto ID_TRAY_EXIT = 1001;
constexpr auto IDT_MEMORY_TIMER = 2001;
constexpr auto ID_MENU_SETTINGS = 2002;
constexpr auto ID_MENU_SET_THRESHOLD = 2003;
constexpr auto ID_MENU_SET_INTERVAL = 2004;
constexpr auto ID_MENU_SUSPEND = 2005;
constexpr auto ID_MENU_HOW_TO_USE = 2006;
constexpr auto ID_MENU_ABOUT = 2007;

HINSTANCE hInst;
NOTIFYICONDATA nid = { 0 };
int cleanAt = 30;
int cleanCount = 0;
int cleanTotal = 0;
int loopSeconds = 4;
int suspendAt = 60;

int pid = 0;
int mmemL = 0;
std::wstring mostMemProcess;
std::wstring suspendedProcessName = L"";
bool isSuspended = false;
bool pushNotification = false;
BOOL isAdmin = FALSE;
unsigned long long freedBytes = 0;
HWND messBox = NULL;


bool single_instance(const char *name) {
	HANDLE h = CreateMutexA(NULL, FALSE, name);
	if (!h) return false; // error
	if (GetLastError() == ERROR_ALREADY_EXISTS) {
		CloseHandle(h);
		std::exit(EXIT_FAILURE);
	}
	return true;
}


struct EnumWindowsData {
	DWORD targetPid;
	HWND foundHwnd;
};


BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
	EnumWindowsData* data = reinterpret_cast<EnumWindowsData*>(lParam);

	DWORD lpdwProcessId = 0;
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


typedef LONG(NTAPI* NtSuspendProcess)(IN HANDLE ProcessHandle);
typedef LONG(NTAPI* NtResumeProcess)(IN HANDLE ProcessHandle);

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


void ShowPushNotification(const std::wstring& titulo, const std::wstring& mensagem) {
	NOTIFYICONDATAW nidPush = nid;

	nidPush.uFlags = NIF_INFO;
	nidPush.dwInfoFlags = NIIF_INFO;
	nidPush.uTimeout = 500;
	wcscpy_s(nidPush.szInfoTitle, titulo.c_str());
	wcscpy_s(nidPush.szInfo, mensagem.c_str());
	Shell_NotifyIconW(NIM_MODIFY, &nidPush);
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

BOOL EnablePrivilege(LPCWSTR privilegeName) {
	HANDLE hToken = NULL;
	if (!OpenProcessToken(GetCurrentProcess(),
	                      TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken))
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
	HANDLE hProcess = OpenProcess(
	                      PROCESS_QUERY_INFORMATION | PROCESS_SET_QUOTA,
	                      FALSE, pid);

	if (!hProcess) {
		hProcess = OpenProcess(
		               PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_QUOTA,
		               FALSE, pid);
	}
	if (!hProcess)
		return FALSE;
	BOOL result = EmptyWorkingSet(hProcess);
	CloseHandle(hProcess);
	return result;
}


static const SYSTEM_INFORMATION_CLASS SystemMemoryListInformation =
    static_cast<SYSTEM_INFORMATION_CLASS>(80);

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

void FlushSystemFileCache() {
	typedef BOOL(WINAPI* PSetSystemFileCacheSize)(SIZE_T, SIZE_T, DWORD);
	HMODULE hKernel32 = GetModuleHandle(L"kernel32.dll");
	if (hKernel32) {
		auto pSetSystemFileCacheSize = (PSetSystemFileCacheSize)
		                               GetProcAddress(hKernel32, "SetSystemFileCacheSize");
		if (pSetSystemFileCacheSize) {
			pSetSystemFileCacheSize((SIZE_T)-1, (SIZE_T)-1, 0);
		}
	}
}

BOOL EmptySystemWorkingSets() {
	HMODULE hNtdll = GetModuleHandleW(L"C:\\WINDOWS\\system32\\ntdll.dll");
	if (!hNtdll) return FALSE;
	auto NtSetSystemInformation =
	    (pNtSetSystemInformation)GetProcAddress(hNtdll, "NtSetSystemInformation");
	if (!NtSetSystemInformation) return FALSE;
	SYSTEM_MEMORY_LIST_COMMAND command = MemoryEmptyWorkingSets;
	NTSTATUS status = NtSetSystemInformation(
	                      SystemMemoryListInformation,
	                      &command,
	                      sizeof(command));
	if (!NT_SUCCESS(status)) {
		return FALSE;
	}
	return TRUE;
}

void  DoClean() {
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
		Sleep(700);
		EmptySystemWorkingSets();
		//FlushSystemFileCache();
	}
}


void AddTrayIcon(HWND hwnd) {
	nid.cbSize = sizeof(NOTIFYICONDATA);
	nid.hWnd = hwnd;
	nid.uID = 1;
	nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
	nid.uCallbackMessage = WM_TRAYICON;
	nid.hIcon = LoadIcon(NULL, IDI_APPLICATION);
	_tcscpy_s(nid.szTip, _T("Memory Monitor"));
	Shell_NotifyIcon(NIM_ADD, &nid);
}

void RemoveTrayIcon(HWND hwnd) {
	Shell_NotifyIcon(NIM_DELETE, &nid);
}


HICON CreateTrayIconGauge(int memLoad) {
	const int size = 32;

	HDC hdc = GetDC(NULL);
	HDC hMemDC = CreateCompatibleDC(hdc);
	HBITMAP hBmp = CreateCompatibleBitmap(hdc, size, size);
	HBITMAP hOldBmp = (HBITMAP)SelectObject(hMemDC, hBmp);

	HBRUSH bgBrush = CreateSolidBrush(RGB(255, 255, 255));
	RECT rc = { 0, 0, size, size };
	FillRect(hMemDC, &rc, bgBrush);
	DeleteObject(bgBrush);

	COLORREF gaugeColor;
	if (memLoad < cleanAt) gaugeColor = RGB(0, 200, 0);
	else if (memLoad < 90) gaugeColor = RGB(255, 200, 0);
	else gaugeColor = RGB(200, 0, 0);

	int filledHeight = (size * memLoad) / 100;
	RECT gaugeRect = { 0, size - filledHeight, size, size };
	HBRUSH gaugeBrush = CreateSolidBrush(gaugeColor);
	FillRect(hMemDC, &gaugeRect, gaugeBrush);
	DeleteObject(gaugeBrush);

	SetBkMode(hMemDC, TRANSPARENT);
	SetTextColor(hMemDC, RGB(0, 0, 0));
	HFONT hFont = CreateFont(20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
	                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
	                         CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
	                         DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
	HGDIOBJ oldFont = SelectObject(hMemDC, hFont);
	TCHAR buf[8];
	_stprintf_s(buf, _T("%d"), memLoad);
	TextOut(hMemDC, 6, 6, buf, lstrlen(buf));
	SelectObject(hMemDC, oldFont);
	DeleteObject(hFont);

	HBITMAP hMask = CreateBitmap(size, size, 1, 1, NULL);
	ICONINFO ii = { 0 };
	ii.fIcon = TRUE;
	ii.hbmColor = hBmp;
	ii.hbmMask = hMask;
	HICON hIcon = CreateIconIndirect(&ii);

	SelectObject(hMemDC, hOldBmp);
	DeleteObject(hBmp);
	DeleteObject(hMask);
	DeleteDC(hMemDC);
	ReleaseDC(NULL, hdc);

	return hIcon;
}


void UpdateTrayIcon(int memLoad) {
	HICON hIcon = CreateTrayIconGauge(memLoad);
	if (nid.hIcon) DestroyIcon(nid.hIcon);
	nid.hIcon = hIcon;

	SendMessage(messBox, WM_SETICON, ICON_SMALL, (LPARAM)nid.hIcon);
	mostMemProcess = getProcessUsingMostMemory();

	std::wstring freedStr = FormatBytes(freedBytes);
	std::wstring prefixo = L"isAd: " + std::to_wstring(isAdmin) +
	                       L" | Memory: " + std::to_wstring(memLoad) +
	                       L"% | Cleaned: " + std::to_wstring(cleanCount) +
	                       L" | Freed: " + freedStr +
	                       L" | Most Consumer: ";

	const size_t MAX_ALLOWED = 127;
	std::wstring textoFinal = prefixo;
	std::wstring processoExibicao = mostMemProcess;

	if (prefixo.length() < MAX_ALLOWED) {
		size_t espacoDisponivel = MAX_ALLOWED - prefixo.length();

		if (processoExibicao.length() > espacoDisponivel) {
			if (espacoDisponivel > 3) {
				processoExibicao = processoExibicao.substr(0, espacoDisponivel - 3) + L"...";
			}
			else {
				processoExibicao = processoExibicao.substr(0, espacoDisponivel);
			}
		}
		textoFinal += processoExibicao;
	}
	else {
		textoFinal = prefixo.substr(0, MAX_ALLOWED);
	}

	_tcscpy_s(nid.szTip, textoFinal.c_str());

	freedBytes = 0;
	Shell_NotifyIcon(NIM_MODIFY, &nid);
}

INT_PTR CALLBACK InputDlgProc(HWND hDlg, UINT msg, WPARAM wParam, LPARAM lParam) {
	static int* pValue = nullptr;
	messBox = hDlg;
	switch (msg) {
	case WM_INITDIALOG:
		pValue = (int*)lParam;
		if (pValue) {
			TCHAR buf[16];
			_stprintf_s(buf, _T("%d"), *pValue);
			SetDlgItemText(hDlg, 1001, buf);
		}

		SendMessage(hDlg, WM_SETICON, ICON_SMALL, (LPARAM)nid.hIcon);

		return TRUE;


	case WM_COMMAND:
		switch (LOWORD(wParam)) {
		case IDOK: {
			if (pValue) {
				TCHAR buf[16];
				GetDlgItemText(hDlg, 1001, buf, 16);
				*pValue = _ttoi(buf);
			}
			EndDialog(hDlg, IDOK);
			return TRUE;
		}
		case IDCANCEL:
			EndDialog(hDlg, IDCANCEL);
			return TRUE;
		}
		break;
	}
	return FALSE;
}

bool PromptForNumber(HWND hwndOwner, LPCTSTR title, LPCTSTR prompt, int& value) {
	DLGTEMPLATE dlg = { 0 };
	dlg.style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_CENTER | DS_SETFONT;
	dlg.cx = 200;
	dlg.cy = 100;
	dlg.cdit = 4;

	BYTE dlgBuffer[1024] = { 0 };
	memcpy(dlgBuffer, &dlg, sizeof(dlg));

	WORD* p = (WORD*)(dlgBuffer + sizeof(DLGTEMPLATE));
	*p++ = 0;
	*p++ = 0;

	lstrcpyW((LPWSTR)p, title);
	p += lstrlenW((LPCWSTR)p) + 1;

	*p++ = 8;
	lstrcpyW((LPWSTR)p, L"MS Shell Dlg");
	p += lstrlenW((LPCWSTR)p) + 1;
	p = (WORD*)(((ULONG_PTR)p + 3) & ~3);

	DLGITEMTEMPLATE* pit = (DLGITEMTEMPLATE*)p;
	pit->x = 5;
	pit->y = 5;
	pit->cx = 180;
	pit->cy = 12;
	pit->id = -1;
	pit->style = WS_CHILD | WS_VISIBLE | SS_LEFT;
	p = (WORD*)(pit + 1);
	*p++ = 0xFFFF;
	*p++ = 0x0082;
	lstrcpyW((LPWSTR)p, prompt);
	p += lstrlenW((LPCWSTR)p) + 1;
	*p++ = 0;
	p = (WORD*)(((ULONG_PTR)p + 3) & ~3);

	pit = (DLGITEMTEMPLATE*)p;
	pit->x = 5;
	pit->y = 25;
	pit->cx = 60;
	pit->cy = 14;
	pit->id = 1001;
	pit->style = WS_CHILD | WS_VISIBLE | WS_BORDER | ES_NUMBER | ES_LEFT;
	p = (WORD*)(pit + 1);
	*p++ = 0xFFFF;
	*p++ = 0x0081;
	*p++ = 0;
	*p++ = 0;
	p = (WORD*)(((ULONG_PTR)p + 3) & ~3);

	pit = (DLGITEMTEMPLATE*)p;
	pit->x = 80;
	pit->y = 60;
	pit->cx = 50;
	pit->cy = 14;
	pit->id = IDOK;
	pit->style = WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON;
	p = (WORD*)(pit + 1);
	*p++ = 0xFFFF;
	*p++ = 0x0080;
	lstrcpyW((LPWSTR)p, L"OK");
	p += lstrlenW((LPCWSTR)p) + 1;
	*p++ = 0;
	p = (WORD*)(((ULONG_PTR)p + 3) & ~3);

	pit = (DLGITEMTEMPLATE*)p;
	pit->x = 140;
	pit->y = 60;
	pit->cx = 50;
	pit->cy = 14;
	pit->id = IDCANCEL;
	pit->style = WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON;
	p = (WORD*)(pit + 1);
	*p++ = 0xFFFF;
	*p++ = 0x0080;
	lstrcpyW((LPWSTR)p, L"Cancelar");
	p += lstrlenW((LPCWSTR)p) + 1;
	*p++ = 0;
	p = (WORD*)(((ULONG_PTR)p + 3) & ~3);

	INT_PTR ret = DialogBoxIndirectParam(GetModuleHandle(NULL),
	                                     (LPCDLGTEMPLATE)dlgBuffer,
	                                     hwndOwner,
	                                     InputDlgProc,
	                                     (LPARAM)&value);

	return (ret == IDOK);
}


LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
	switch (msg) {
	case WM_TRAYICON:

		if (lParam == WM_RBUTTONUP) {
			POINT pt;
			GetCursorPos(&pt);
			HMENU hMenu = CreatePopupMenu();

			AppendMenu(hMenu, MF_STRING, ID_MENU_HOW_TO_USE, _T("How to use…"));
			AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenu(hMenu, MF_STRING, ID_MENU_SETTINGS, _T("Live Monitor…"));
			AppendMenu(hMenu, MF_STRING, ID_MENU_SET_THRESHOLD, _T("Set Clean Threshold…"));
			AppendMenu(hMenu, MF_STRING, ID_MENU_SET_INTERVAL, _T("Set Loop Interval…"));
			AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);

			UINT suspendMenuFlags = MF_STRING;
			if (suspendAt > 0) {
				suspendMenuFlags |= MF_CHECKED;
			}
			AppendMenu(hMenu, suspendMenuFlags, ID_MENU_SUSPEND, _T("Enable Suspend Threshold…"));

			if (isSuspended && !suspendedProcessName.empty()) {
				AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
				TCHAR itemCongelado[256];
				_stprintf_s(itemCongelado, _T("❄️ Frozen: %ls"), suspendedProcessName.c_str());
				AppendMenu(hMenu, MF_STRING | MF_GRAYED, 0, itemCongelado);
			}
			AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenu(hMenu, MF_STRING, ID_MENU_ABOUT, _T("About"));
			AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
			AppendMenu(hMenu, MF_STRING, ID_TRAY_EXIT, _T("Exit"));

			SetForegroundWindow(hwnd);
			TrackPopupMenu(hMenu, TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, hwnd, NULL);
			DestroyMenu(hMenu);
		}
		break;
	case WM_RELOAD_INI_SETTINGS:
		LoadSettings();
		if (nid.hIcon) DestroyIcon(nid.hIcon);
		nid.hIcon = CreateTrayIconGauge(GetMemoryLoad());
		Shell_NotifyIcon(NIM_MODIFY, &nid);
		return 0;
	case WM_FORCE_CLEAN_NOW:
		DoClean();
		Sleep(1000);
		DoClean();
		Sleep(1000);
		DoClean();
		if (nid.hIcon) DestroyIcon(nid.hIcon);
		nid.hIcon = CreateTrayIconGauge(GetMemoryLoad());
		Shell_NotifyIcon(NIM_MODIFY, &nid);
		return 0;
	case WM_COMMAND: {
		TCHAR buf[128];
		switch (LOWORD(wParam)) {

		case ID_MENU_HOW_TO_USE: {
			std::wstring helpText =
			    L"1. Set Clean Threshold (%):\n"
			    L"Sets the RAM usage limit to trigger automatic cleaning. \n"
			    L"When the PC reaches this percentage, the app will free up memory in the background.\n\n"
			    L"2. Set Loop Interval (seconds):\n"
			    L"Adjusts how often the application checks the system status and \n"
			    L"updates the taskbar icon information.\n\n"
			    L"3. Set Suspend Threshold (%):\n"
			    L"An extreme safety measure. If memory usage reaches this level, the system's \n"
			    L"heaviest process (e.g., browser tabs) will be minimized and temporarily frozen to "
			    L"prevent Windows from freezing completely. It automatically unfreezes when memory usage drops.\n"
			    L"[Set to 0 to disable this function]\n\n"
			    L"All your settings are saved automatically.";

			MessageBoxW(hwnd, helpText.c_str(), L"How to use / Help", MB_OK | MB_ICONINFORMATION);
			break;
		}


		case ID_MENU_SETTINGS:
		{
			TCHAR szArgs[64];
			_stprintf_s(szArgs, _T("0x%p"), hwnd);
			ShellExecute(hwnd, _T("open"), _T("visDashboard.hta"), szArgs, NULL, SW_SHOWNORMAL);
			break;
		}
		case ID_MENU_SET_THRESHOLD:
			_stprintf_s(buf, _T("Set Clean Threshold - Current: %d%%"), cleanAt);
			PromptForNumber(hwnd, buf, _T("Enter memory % to trigger cleanup:"), cleanAt);
			SaveSettings();
			break;

		case ID_MENU_SET_INTERVAL:
			_stprintf_s(buf, _T("Set Loop Interval - Current: %d sec"), loopSeconds);
			PromptForNumber(hwnd, buf, _T("Enter loop interval in seconds:"), loopSeconds);
			SaveSettings();
			if (loopSeconds > 0) {
				KillTimer(hwnd, IDT_MEMORY_TIMER);
				SetTimer(hwnd, IDT_MEMORY_TIMER, 2 * 1000, NULL);
			}
			break;

		case ID_MENU_SUSPEND: {
			int oldSuspendAt = suspendAt;
			_stprintf_s(buf, _T("Suspend Most using process - Current: %d%%"), suspendAt);
			PromptForNumber(hwnd, buf, _T("Enter memory % to trigger Suspend [0 for Disabled]:"), suspendAt);
			SaveSettings();

			if (isSuspended && (suspendAt == 0 || GetMemoryLoad() < suspendAt)) {
				if (!suspendedProcessName.empty()) {
					SuspendOrResumeByName(suspendedProcessName, false);
					suspendedProcessName = L"";
				}
				isSuspended = false;
			}
			break;
		}

		case ID_MENU_ABOUT: {
			std::wstring aboutText =
			    L"MemOptimizerWatchDog & High consume Process suspend:\n"
			    L"Developped by SachaDee - 2026:\n\n"
			    L"sachadehe@gmail.com for any suggestion or bug:\n\n"
			    L"Inspired by Sysinternals tools,\n"
			    L"and wmc: https://github.com/shmider/wmc:\n\n";

			MessageBoxW(hwnd, aboutText.c_str(), L"About", MB_OK | MB_ICONINFORMATION);
			break;
		}
		case ID_TRAY_EXIT:
			DestroyWindow(hwnd);
			break;
		}
		break;
	}

	case WM_TIMER:
		if (wParam == IDT_MEMORY_TIMER) {
			int memLoad = GetMemoryLoad();
			if (memLoad >= 0) {
				UpdateTrayIcon(memLoad);

				if (memLoad >= cleanAt) {
					DoClean();
				}

				if (suspendAt > 0) {
					if (memLoad >= suspendAt && !isSuspended) {
						suspendedProcessName = mostMemProcess;
						ShowPushNotification(L"Processo Suspenso", suspendedProcessName + L" foi congelado.");

						SuspendOrResumeByName(suspendedProcessName, true);
						isSuspended = true;
					}
					else if (memLoad <= suspendAt-20 && isSuspended) {
						SuspendOrResumeByName(suspendedProcessName, false);
						suspendedProcessName = L"";
						isSuspended = false;
					}
				}
			}
		}
		break;


	case WM_DESTROY:
		if (isSuspended && !suspendedProcessName.empty()) {
			SuspendOrResumeByName(suspendedProcessName, false);
			isSuspended = false;
			suspendedProcessName = L"";
		}
		Shell_NotifyIcon(NIM_DELETE, &nid);
		PostQuitMessage(0);
		break;

	default:
		return DefWindowProc(hwnd, msg, wParam, lParam);
	}
	return 0;
}


//extern "C"
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
	single_instance("memWatchDog.exe");
	std::wofstream log(L".\\taskcheck.log");
	hInst = hInstance;
	LoadSettings();
	WNDCLASS wc = { 0 };
	wc.lpfnWndProc = WndProc;
	wc.hInstance = hInstance;
	wc.lpszClassName = _T("MemTrayClass");
	RegisterClass(&wc);

	HWND hwnd = CreateWindow(wc.lpszClassName, _T("Memory Tray Monitor"),
	                         WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
	                         300, 200, NULL, NULL, hInstance, NULL);

	if (!hwnd) return 0;
	AddTrayIcon(hwnd);
	ShowPushNotification(L"Memory WatchDog:", L" By SachaDee 2026 | sachadehe@gmail.com");
	SetTimer(hwnd, IDT_MEMORY_TIMER, loopSeconds * 1000, NULL);
	MSG msg;
	while (GetMessage(&msg, NULL, 0, 0)) {
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}
	return (int)msg.wParam;
}
