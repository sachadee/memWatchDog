#include "include/utils.h"
#include "include/processWin.h"
#include <windows.h>
#include <shellapi.h>
#include <tchar.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <math.h>
#include <string>
#include <iostream>
#include <shlwapi.h>
#include <vector>
#include <fstream>
#include <winternl.h>
#include "include/config.h"


//taskkill /f /im memWatchDog.exe & g++ -s -O2 main.cpp include/processWin.cpp include/config.cpp include/utils.cpp memWatchDog.res -o ../../memWatchDog/memWatchDog.exe -DUNICODE -D_UNICODE -mwindows -municode -lpsapi -lshlwapi -luser32 -ladvapi32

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


int pid = 0;
std::wstring mostMemProcess;

bool isSuspended = false;
bool pushNotification = false;

HWND messBox = NULL;


void ShowPushNotification(const std::wstring& titulo, const std::wstring& mensagem) {
	NOTIFYICONDATAW nidPush = nid;

	nidPush.uFlags = NIF_INFO;
	nidPush.dwInfoFlags = NIIF_INFO;
	nidPush.uTimeout = 500;
	wcscpy_s(nidPush.szInfoTitle, titulo.c_str());
	wcscpy_s(nidPush.szInfo, mensagem.c_str());
	Shell_NotifyIconW(NIM_MODIFY, &nidPush);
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
