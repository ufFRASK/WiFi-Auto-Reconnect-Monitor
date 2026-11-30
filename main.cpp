/*
 * WiFi自动重连监控软件 (WiFi Auto Reconnect Monitor)
 * Copyright (C) 2026 ufFRASK
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef _WIN32_IE
#define _WIN32_IE 0x0600
#endif

#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <ctime>
#include <cstring>
#include <cstdlib>
#include <cstdio>

// 自定义消息定义
#define WM_TRAYICON       (WM_USER + 1)
#define WM_PING_DONE      (WM_USER + 2)
#define WM_STATUS_UPDATE  (WM_USER + 3)
#define WM_NETINFO_DONE   (WM_USER + 4)

// 托盘菜单与定时器 ID
#define ID_MENU_SETTINGS  1001
#define ID_MENU_VIEWLOG   1002
#define ID_MENU_STARTUP   1003
#define ID_MENU_PAUSE     1004
#define ID_MENU_EXIT      1005
#define TIMER_CHECK_ID    1
#define TIMER_TICK_ID     2

// 主选项卡控件 ID
#define IDC_TAB_MAIN        2000

// Tab 0: 网络与连接
#define IDC_EDIT_SSID       2101
#define IDC_BTN_AUTODETECT  2102
#define IDC_EDIT_WIFIPASS   2103
#define IDC_CHK_SHOWPASS    2104
#define IDC_EDIT_RESETFAILS 2105
#define IDC_CHK_FLUSHDNS    2106
#define IDC_BTN_RECONN_NOW  2107
#define IDC_BTN_NETINFO     2108
#define IDC_BTN_FLUSHDNS    2109
#define IDC_EDIT_NETINFO    2110

// Tab 1: 检测与策略
#define IDC_EDIT_PINGHOST    2201
#define IDC_BTN_PINGTEST     2202
#define IDC_EDIT_BACKUPPING  2203
#define IDC_EDIT_INTERVAL    2204
#define IDC_EDIT_RETRIES     2205
#define IDC_EDIT_DELAY       2206
#define IDC_CHK_STOP_PROTECT 2207
#define IDC_EDIT_STOP_LIMIT  2208
#define IDC_RAD_STOP_COOL    2209
#define IDC_EDIT_COOL_SEC    2210
#define IDC_RAD_STOP_MANUAL  2211
#define IDC_EDIT_PINGRESULT  2212

// Tab 2: 开机与通知
#define IDC_CHK_AGGRESSIVE   2301
#define IDC_CHK_AGGR_DELAY   2302
#define IDC_EDIT_AGGR_DELAY  2303
#define IDC_STC_STARTUP_CUR  2304
#define IDC_BTN_CFG_STARTUP  2305
#define IDC_CHK_BALLOON      2306
#define IDC_CHK_PAUSE        2307

// Tab 3: 日志与维护
#define IDC_EDIT_LOGPATH     2401
#define IDC_BTN_BROWSE_LOG   2402
#define IDC_BTN_DEFAULT_LOG  2403
#define IDC_EDIT_MAXLOGKB    2404
#define IDC_BTN_OPEN_LOGDIR  2405
#define IDC_BTN_OPEN_INI     2406
#define IDC_BTN_CLEAR_LOG_UI 2407
#define IDC_BTN_RESET_ALL    2408

// 设置窗口底部公共控件
#define IDC_BTN_SAVE         2501
#define IDC_BTN_OPENLOG      2502
#define IDC_BTN_CLOSEUI      2503
#define IDC_STC_STATUS       2504
#define IDC_BTN_RETRY        2505

// 日志窗口控件 ID
#define IDC_EDIT_LOGVIEW     3001
#define IDC_BTN_LOG_REFRESH  3002
#define IDC_BTN_LOG_CLEAR    3003
#define IDC_BTN_LOG_CLOSE    3004

// 开机自启动方式选择窗口控件 ID
#define IDC_RAD_START_TASK   4001
#define IDC_RAD_START_SVC    4002
#define IDC_RAD_START_REG    4003
#define IDC_BTN_START_OK     4004
#define IDC_BTN_START_CANCEL 4005

static const char* TASK_NAME = "WiFiMonitor";
static const char* SVC_NAME  = "WiFiMonitorSvc";
static const char* REG_NAME  = "WiFiAutoReconnect";

enum StartupMode {
    STARTUP_NONE = 0,
    STARTUP_TASK = 1,
    STARTUP_SERVICE = 2,
    STARTUP_REGISTRY = 3
};

enum StopActionMode {
    STOP_ACTION_COOLDOWN = 0,
    STOP_ACTION_MANUAL   = 1
};

struct AppConfig {
    // Tab 0: 网络与连接
    std::string ssid;
    std::string wifiPassword;
    int resetFailThreshold;
    bool flushDnsOnReconnect;

    // Tab 1: 检测与策略
    std::string pingHost;
    std::string backupPingHost;
    int checkIntervalSec;
    int pingRetries;
    int pingDelayMs;
    bool stopProtectEnable;
    int stopFailLimit;
    int stopActionMode;
    int stopCooldownSec;

    // Tab 2: 开机与通知
    bool aggressiveMode;
    bool aggressiveDelayEnable;
    int aggressiveDelaySec;
    bool enableBalloon;
    bool pauseMonitor;

    // Tab 3: 日志与维护
    std::string customLogPath;
    int maxLogKB;
};

// 全局句柄与同步对象
HINSTANCE g_hInst = NULL;
NOTIFYICONDATA g_nid;
UINT g_wmTaskbarCreated = 0;
UINT g_wmShowSettings = 0;
static const WPARAM SHOW_SETTINGS_MAGIC_W = 0x57494649;
static const LPARAM SHOW_SETTINGS_MAGIC_L = 0x4D4F4E49;
bool g_trayIconAdded = false;
HWND g_hTrayWnd = NULL;
HWND g_hSettingsWnd = NULL;
HWND g_hLogWnd = NULL;
HWND g_hStartupWnd = NULL;
HWND g_hTabCtrl = NULL;
HFONT g_hFont = NULL;
HFONT g_hBoldFont = NULL;
HICON g_hBigIcon = NULL;
HICON g_hSmallIcon = NULL;

std::vector<HWND> g_tabControls[4];
int g_currentTab = 0;

CRITICAL_SECTION g_csConfig;
CRITICAL_SECTION g_csLog;
CRITICAL_SECTION g_csState;

AppConfig g_config;
std::string g_exeDir;
std::string g_iniPath;
std::string g_manualPingOutput;
std::string g_netInfoOutput;
std::string g_statusText = "正在初始化监控...";

volatile bool g_isRunning = true;
volatile bool g_isChecking = false;
volatile bool g_isFirstRun = true;
volatile bool g_isManualPinging = false;
volatile bool g_isNetActionBusy = false;

// 失败计数与停止保护状态
int g_passResetFailCount = 0;
int g_totalFailCount = 0;
volatile bool g_isStopped = false;
volatile bool g_isManualStop = false;
volatile int g_cooldownRemainSec = 0;

// Windows 服务状态
SERVICE_STATUS g_svcStatus;
SERVICE_STATUS_HANDLE g_svcStatusHandle = NULL;
HANDLE g_hServiceStopEvent = NULL;

// 前置声明
void ShowSettingsWindow();
void ShowLogWindow();
void ShowStartupModeWindow();
void RefreshLogContent();
void SyncStatusBarToUI(HWND hwnd);
void UpdateStartupLabelInSettings();

// ==========================================
// 1. 动态加载系统 DLL 与基础工具函数
// ==========================================
typedef BOOL (WINAPI *PFN_InitCommonControlsEx)(const INITCOMMONCONTROLSEX*);
typedef BOOL (WINAPI *PFN_GetSaveFileNameA)(LPOPENFILENAMEA);

void InitCommonControlsDynamic() {
    HMODULE hMod = LoadLibrary("comctl32.dll");
    if (hMod) {
        PFN_InitCommonControlsEx pfn = (PFN_InitCommonControlsEx)GetProcAddress(hMod, "InitCommonControlsEx");
        if (pfn) {
            INITCOMMONCONTROLSEX icc;
            icc.dwSize = sizeof(icc);
            icc.dwICC = ICC_TAB_CLASSES;
            pfn(&icc);
        }
    }
}

bool BrowseSaveLogFile(HWND hwndOwner, std::string& inOutPath) {
    HMODULE hMod = LoadLibrary("comdlg32.dll");
    if (!hMod) return false;
    PFN_GetSaveFileNameA pfn = (PFN_GetSaveFileNameA)GetProcAddress(hMod, "GetSaveFileNameA");
    if (!pfn) {
        FreeLibrary(hMod);
        return false;
    }

    char szFile[MAX_PATH] = { 0 };
    strncpy(szFile, inOutPath.c_str(), MAX_PATH - 1);

    OPENFILENAMEA ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwndOwner;
    ofn.lpstrFilter = "日志文件 (*.log)\0*.log\0文本文件 (*.txt)\0*.txt\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = "选择日志文件保存位置";
    ofn.lpstrDefExt = "log";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;

    BOOL ok = pfn(&ofn);
    FreeLibrary(hMod);
    if (ok) {
        inOutPath = szFile;
        return true;
    }
    return false;
}

void StartBackgroundThread(LPTHREAD_START_ROUTINE proc, LPVOID param = NULL) {
    HANDLE hThread = CreateThread(NULL, 0, proc, param, 0, NULL);
    if (hThread) {
        CloseHandle(hThread);
    }
}

std::string GetExeDirectory() {
    char szPath[MAX_PATH] = { 0 };
    GetModuleFileName(NULL, szPath, MAX_PATH);
    std::string path(szPath);
    size_t pos = path.find_last_of("\\/");
    if (pos != std::string::npos) {
        return path.substr(0, pos + 1);
    }
    return "";
}

std::string GetParentDirectory(const std::string& filePath) {
    size_t pos = filePath.find_last_of("\\/");
    if (pos != std::string::npos) {
        return filePath.substr(0, pos);
    }
    return g_exeDir;
}

std::string TrimString(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

bool IsValidHostInput(const std::string& host) {
    if (host.empty()) return false;
    const char* badChars = " &|;<>\"'\\";
    return (host.find_first_of(badChars) == std::string::npos);
}

bool IsValidSsidInput(const std::string& ssid) {
    if (ssid.empty() || ssid.size() > 64) return false;
    const char* badChars = "&|;<>\"'%^\r\n";
    return (ssid.find_first_of(badChars) == std::string::npos);
}

std::string GetControlText(HWND hCtrl) {
    int len = GetWindowTextLength(hCtrl);
    if (len <= 0) return "";
    char* buf = new char[len + 1];
    GetWindowText(hCtrl, buf, len + 1);
    std::string res(buf);
    delete[] buf;
    return res;
}

void ApplyFont(HWND hCtrl, bool bold = false) {
    HFONT f = bold ? g_hBoldFont : g_hFont;
    if (f && hCtrl) {
        SendMessage(hCtrl, WM_SETFONT, (WPARAM)f, TRUE);
    }
}

int CalcWrappedTextHeight(HWND hwnd, HFONT hFont, const char* text, int width) {
    HDC hdc = GetDC(hwnd);
    HFONT hOld = (HFONT)SelectObject(hdc, hFont);
    RECT rc = { 0, 0, width, 0 };
    DrawText(hdc, text, -1, &rc, DT_CALCRECT | DT_WORDBREAK);
    SelectObject(hdc, hOld);
    ReleaseDC(hwnd, hdc);
    return (rc.bottom - rc.top) + 6;
}

std::string NormalizeCRLF(const std::string& raw) {
    std::string out;
    out.reserve(raw.size() + 32);
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == '\n') {
            if (i == 0 || raw[i - 1] != '\r') out += "\r\n";
            else out += '\n';
        } else {
            out += raw[i];
        }
    }
    return out;
}

void SleepInterruptible(DWORD totalMs) {
    DWORD elapsed = 0;
    while (elapsed < totalMs && g_isRunning) {
        DWORD chunk = (totalMs - elapsed > 200) ? 200 : (totalMs - elapsed);
        if (g_hServiceStopEvent) {
            if (WaitForSingleObject(g_hServiceStopEvent, chunk) == WAIT_OBJECT_0) {
                g_isRunning = false;
                break;
            }
        } else {
            Sleep(chunk);
        }
        elapsed += chunk;
    }
}

std::string AnsiToUtf8(const std::string& ansiStr) {
    if (ansiStr.empty()) return "";
    int wlen = MultiByteToWideChar(CP_ACP, 0, ansiStr.c_str(), -1, NULL, 0);
    if (wlen <= 0) return ansiStr;
    wchar_t* wbuf = new wchar_t[wlen];
    MultiByteToWideChar(CP_ACP, 0, ansiStr.c_str(), -1, wbuf, wlen);

    int ulen = WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, NULL, 0, NULL, NULL);
    std::string res;
    if (ulen > 0) {
        char* ubuf = new char[ulen];
        WideCharToMultiByte(CP_UTF8, 0, wbuf, -1, ubuf, ulen, NULL, NULL);
        res = ubuf;
        delete[] ubuf;
    }
    delete[] wbuf;
    return res;
}

std::string ToHexUpper(const std::string& bytes) {
    static const char* hexDigits = "0123456789ABCDEF";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (size_t i = 0; i < bytes.size(); ++i) {
        unsigned char c = (unsigned char)bytes[i];
        out += hexDigits[(c >> 4) & 0x0F];
        out += hexDigits[c & 0x0F];
    }
    return out;
}

std::string EscapeXml(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        switch (s[i]) {
        case '&':  out += "&amp;";  break;
        case '<':  out += "&lt;";   break;
        case '>':  out += "&gt;";   break;
        case '"':  out += "&quot;"; break;
        case '\'': out += "&apos;"; break;
        default:   out += s[i];     break;
        }
    }
    return out;
}

// ==========================================
// 2. 配置读写、状态更新与日志系统
// ==========================================
AppConfig MakeDefaultConfig() {
    AppConfig cfg;
    cfg.ssid = "";
    cfg.wifiPassword = "";
    cfg.resetFailThreshold = 3;
    cfg.flushDnsOnReconnect = true;

    cfg.pingHost = "223.5.5.5";
    cfg.backupPingHost = "114.114.114.114";
    cfg.checkIntervalSec = 10;
    cfg.pingRetries = 10;
    cfg.pingDelayMs = 500;
    cfg.stopProtectEnable = true;
    cfg.stopFailLimit = 5;
    cfg.stopActionMode = STOP_ACTION_MANUAL;
    cfg.stopCooldownSec = 120;

    cfg.aggressiveMode = true;
    cfg.aggressiveDelayEnable = false;
    cfg.aggressiveDelaySec = 30;
    cfg.enableBalloon = true;
    cfg.pauseMonitor = false;

    cfg.customLogPath = "";
    cfg.maxLogKB = 1024;
    return cfg;
}

std::string GetEffectiveLogPath() {
    EnterCriticalSection(&g_csConfig);
    std::string p = TrimString(g_config.customLogPath);
    LeaveCriticalSection(&g_csConfig);
    if (p.empty()) return g_exeDir + "wifi_monitor.log";
    return p;
}

AppConfig GetConfigSnapshot() {
    EnterCriticalSection(&g_csConfig);
    AppConfig copy = g_config;
    LeaveCriticalSection(&g_csConfig);
    return copy;
}

void UpdateStatusText(const std::string& text) {
    EnterCriticalSection(&g_csState);
    g_statusText = text;
    LeaveCriticalSection(&g_csState);

    if (g_hSettingsWnd) {
        PostMessage(g_hSettingsWnd, WM_STATUS_UPDATE, 0, 0);
    }
}

void ShowTrayBalloon(const std::string& title, const std::string& msg, DWORD iconFlag = NIIF_INFO) {
    AppConfig cfg = GetConfigSnapshot();
    if (!cfg.enableBalloon || !g_hTrayWnd) return;

    NOTIFYICONDATA nid = g_nid;
    nid.uFlags = NIF_INFO;
    strncpy(nid.szInfoTitle, title.c_str(), sizeof(nid.szInfoTitle) - 1);
    nid.szInfoTitle[sizeof(nid.szInfoTitle) - 1] = '\0';
    strncpy(nid.szInfo, msg.c_str(), sizeof(nid.szInfo) - 1);
    nid.szInfo[sizeof(nid.szInfo) - 1] = '\0';
    nid.dwInfoFlags = iconFlag;
    Shell_NotifyIcon(NIM_MODIFY, &nid);
}

void LoadConfig() {
    EnterCriticalSection(&g_csConfig);
    AppConfig def = MakeDefaultConfig();
    char buf[MAX_PATH] = { 0 };

    GetPrivateProfileString("Settings", "SSID", def.ssid.c_str(), buf, sizeof(buf), g_iniPath.c_str());
    g_config.ssid = buf;

    ZeroMemory(buf, sizeof(buf));
    GetPrivateProfileString("Settings", "WiFiPassword", def.wifiPassword.c_str(), buf, sizeof(buf), g_iniPath.c_str());
    g_config.wifiPassword = buf;

    g_config.resetFailThreshold = GetPrivateProfileInt("Settings", "ResetFailThreshold", def.resetFailThreshold, g_iniPath.c_str());
    g_config.flushDnsOnReconnect = (GetPrivateProfileInt("Settings", "FlushDnsOnReconnect", def.flushDnsOnReconnect ? 1 : 0, g_iniPath.c_str()) != 0);

    ZeroMemory(buf, sizeof(buf));
    GetPrivateProfileString("Settings", "PingHost", def.pingHost.c_str(), buf, sizeof(buf), g_iniPath.c_str());
    g_config.pingHost = buf;

    ZeroMemory(buf, sizeof(buf));
    GetPrivateProfileString("Settings", "BackupPingHost", def.backupPingHost.c_str(), buf, sizeof(buf), g_iniPath.c_str());
    g_config.backupPingHost = buf;

    g_config.checkIntervalSec = GetPrivateProfileInt("Settings", "CheckIntervalSec", def.checkIntervalSec, g_iniPath.c_str());
    g_config.pingRetries = GetPrivateProfileInt("Settings", "PingRetries", def.pingRetries, g_iniPath.c_str());
    g_config.pingDelayMs = GetPrivateProfileInt("Settings", "PingDelayMs", def.pingDelayMs, g_iniPath.c_str());

    g_config.stopProtectEnable = (GetPrivateProfileInt("Settings", "StopProtectEnable", def.stopProtectEnable ? 1 : 0, g_iniPath.c_str()) != 0);
    g_config.stopFailLimit = GetPrivateProfileInt("Settings", "StopFailLimit", def.stopFailLimit, g_iniPath.c_str());
    g_config.stopActionMode = GetPrivateProfileInt("Settings", "StopActionMode", def.stopActionMode, g_iniPath.c_str());
    g_config.stopCooldownSec = GetPrivateProfileInt("Settings", "StopCooldownSec", def.stopCooldownSec, g_iniPath.c_str());

    g_config.aggressiveMode = (GetPrivateProfileInt("Settings", "AggressiveMode", def.aggressiveMode ? 1 : 0, g_iniPath.c_str()) != 0);
    g_config.aggressiveDelayEnable = (GetPrivateProfileInt("Settings", "AggressiveDelayEnable", def.aggressiveDelayEnable ? 1 : 0, g_iniPath.c_str()) != 0);
    g_config.aggressiveDelaySec = GetPrivateProfileInt("Settings", "AggressiveDelaySec", def.aggressiveDelaySec, g_iniPath.c_str());
    g_config.enableBalloon = (GetPrivateProfileInt("Settings", "EnableBalloon", def.enableBalloon ? 1 : 0, g_iniPath.c_str()) != 0);
    g_config.pauseMonitor = (GetPrivateProfileInt("Settings", "PauseMonitor", def.pauseMonitor ? 1 : 0, g_iniPath.c_str()) != 0);

    ZeroMemory(buf, sizeof(buf));
    GetPrivateProfileString("Settings", "CustomLogPath", def.customLogPath.c_str(), buf, sizeof(buf), g_iniPath.c_str());
    g_config.customLogPath = buf;
    g_config.maxLogKB = GetPrivateProfileInt("Settings", "MaxLogKB", def.maxLogKB, g_iniPath.c_str());

    // 边界钳位
    if (g_config.resetFailThreshold < 1) g_config.resetFailThreshold = 1;
    if (g_config.resetFailThreshold > 50) g_config.resetFailThreshold = 50;
    if (g_config.checkIntervalSec < 3) g_config.checkIntervalSec = 3;
    if (g_config.checkIntervalSec > 3600) g_config.checkIntervalSec = 3600;
    if (g_config.pingRetries < 0) g_config.pingRetries = 0;
    if (g_config.pingRetries > 100) g_config.pingRetries = 100;
    if (g_config.pingDelayMs < 100) g_config.pingDelayMs = 100;
    if (g_config.pingDelayMs > 60000) g_config.pingDelayMs = 60000;
    if (g_config.stopFailLimit < 1) g_config.stopFailLimit = 1;
    if (g_config.stopFailLimit > 100) g_config.stopFailLimit = 100;
    if (g_config.stopActionMode != STOP_ACTION_COOLDOWN && g_config.stopActionMode != STOP_ACTION_MANUAL)
        g_config.stopActionMode = STOP_ACTION_MANUAL;
    if (g_config.stopCooldownSec < 5) g_config.stopCooldownSec = 5;
    if (g_config.stopCooldownSec > 86400) g_config.stopCooldownSec = 86400;
    if (g_config.aggressiveDelaySec < 1) g_config.aggressiveDelaySec = 1;
    if (g_config.aggressiveDelaySec > 3600) g_config.aggressiveDelaySec = 3600;
    if (g_config.maxLogKB < 0) g_config.maxLogKB = 0;
    if (g_config.maxLogKB > 102400) g_config.maxLogKB = 102400;

    LeaveCriticalSection(&g_csConfig);
}

void SaveConfig(const AppConfig& cfg) {
    EnterCriticalSection(&g_csConfig);
    g_config = cfg;

    char numBuf[32];
    WritePrivateProfileString("Settings", "SSID", cfg.ssid.c_str(), g_iniPath.c_str());
    WritePrivateProfileString("Settings", "WiFiPassword", cfg.wifiPassword.c_str(), g_iniPath.c_str());
    sprintf(numBuf, "%d", cfg.resetFailThreshold);
    WritePrivateProfileString("Settings", "ResetFailThreshold", numBuf, g_iniPath.c_str());
    WritePrivateProfileString("Settings", "FlushDnsOnReconnect", cfg.flushDnsOnReconnect ? "1" : "0", g_iniPath.c_str());

    WritePrivateProfileString("Settings", "PingHost", cfg.pingHost.c_str(), g_iniPath.c_str());
    WritePrivateProfileString("Settings", "BackupPingHost", cfg.backupPingHost.c_str(), g_iniPath.c_str());
    sprintf(numBuf, "%d", cfg.checkIntervalSec);
    WritePrivateProfileString("Settings", "CheckIntervalSec", numBuf, g_iniPath.c_str());
    sprintf(numBuf, "%d", cfg.pingRetries);
    WritePrivateProfileString("Settings", "PingRetries", numBuf, g_iniPath.c_str());
    sprintf(numBuf, "%d", cfg.pingDelayMs);
    WritePrivateProfileString("Settings", "PingDelayMs", numBuf, g_iniPath.c_str());

    WritePrivateProfileString("Settings", "StopProtectEnable", cfg.stopProtectEnable ? "1" : "0", g_iniPath.c_str());
    sprintf(numBuf, "%d", cfg.stopFailLimit);
    WritePrivateProfileString("Settings", "StopFailLimit", numBuf, g_iniPath.c_str());
    sprintf(numBuf, "%d", cfg.stopActionMode);
    WritePrivateProfileString("Settings", "StopActionMode", numBuf, g_iniPath.c_str());
    sprintf(numBuf, "%d", cfg.stopCooldownSec);
    WritePrivateProfileString("Settings", "StopCooldownSec", numBuf, g_iniPath.c_str());

    WritePrivateProfileString("Settings", "AggressiveMode", cfg.aggressiveMode ? "1" : "0", g_iniPath.c_str());
    WritePrivateProfileString("Settings", "AggressiveDelayEnable", cfg.aggressiveDelayEnable ? "1" : "0", g_iniPath.c_str());
    sprintf(numBuf, "%d", cfg.aggressiveDelaySec);
    WritePrivateProfileString("Settings", "AggressiveDelaySec", numBuf, g_iniPath.c_str());
    WritePrivateProfileString("Settings", "EnableBalloon", cfg.enableBalloon ? "1" : "0", g_iniPath.c_str());
    WritePrivateProfileString("Settings", "PauseMonitor", cfg.pauseMonitor ? "1" : "0", g_iniPath.c_str());

    WritePrivateProfileString("Settings", "CustomLogPath", cfg.customLogPath.c_str(), g_iniPath.c_str());
    sprintf(numBuf, "%d", cfg.maxLogKB);
    WritePrivateProfileString("Settings", "MaxLogKB", numBuf, g_iniPath.c_str());

    LeaveCriticalSection(&g_csConfig);

    if (g_hTrayWnd) {
        std::string tip = "WiFi自动重连监控 (" + cfg.ssid + ")";
        if (cfg.pauseMonitor) tip += " [已暂停]";
        strncpy(g_nid.szTip, tip.c_str(), sizeof(g_nid.szTip) - 1);
        g_nid.szTip[sizeof(g_nid.szTip) - 1] = '\0';
        g_nid.uFlags = NIF_TIP;
        Shell_NotifyIcon(NIM_MODIFY, &g_nid);

        // 动态更新常规检测定时器周期
        SetTimer(g_hTrayWnd, TIMER_CHECK_ID, (UINT)(cfg.checkIntervalSec * 1000), NULL);
    }
}

void WriteLog(const std::string& msg) {
    AppConfig cfg = GetConfigSnapshot();
    std::string logFile = GetEffectiveLogPath();

    EnterCriticalSection(&g_csLog);

    // 超过设定体积上限时自动轮转归档为 .old
    if (cfg.maxLogKB > 0) {
        WIN32_FILE_ATTRIBUTE_DATA fad;
        if (GetFileAttributesEx(logFile.c_str(), GetFileExInfoStandard, &fad)) {
            ULONGLONG fSize = (((ULONGLONG)fad.nFileSizeHigh) << 32) | fad.nFileSizeLow;
            if (fSize >= (ULONGLONG)cfg.maxLogKB * 1024ULL) {
                std::string oldPath = logFile + ".old";
                MoveFileEx(logFile.c_str(), oldPath.c_str(), MOVEFILE_REPLACE_EXISTING);
            }
        }
    }

    std::ofstream out(logFile.c_str(), std::ios::app);
    if (out.is_open()) {
        time_t now = time(0);
        tm* ltm = localtime(&now);
        char dt[64];
        strftime(dt, sizeof(dt), "%Y/%m/%d-%H:%M:%S", ltm);
        out << "[" << dt << "] " << msg << "\n";
        out.close();
    }
    LeaveCriticalSection(&g_csLog);
}

// ==========================================
// 3. 管理员提权与静默 CMD 执行
// ==========================================
bool IsAdmin() {
    bool fRet = false;
    HANDLE hToken = NULL;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
        TOKEN_ELEVATION Elevation;
        DWORD cbSize = sizeof(TOKEN_ELEVATION);
        if (GetTokenInformation(hToken, TokenElevation, &Elevation, sizeof(Elevation), &cbSize)) {
            fRet = (Elevation.TokenIsElevated != 0);
        }
    }
    if (hToken) CloseHandle(hToken);
    return fRet;
}

void RunAsAdmin() {
    char szPath[MAX_PATH];
    if (GetModuleFileName(NULL, szPath, ARRAYSIZE(szPath))) {
        SHELLEXECUTEINFO sei = { sizeof(sei) };
        sei.lpVerb = "runas";
        sei.lpFile = szPath;
        sei.hwnd = NULL;
        sei.nShow = SW_NORMAL;
        if (!ShellExecuteEx(&sei)) {
            WriteLog("用户拒绝了管理员权限，程序退出。");
            exit(1);
        }
        exit(0);
    }
}

std::string ExecCmdSilent(const std::string& cmd, DWORD timeoutMs = 5000) {
    SECURITY_ATTRIBUTES sa;
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle = TRUE;

    HANDLE hPipeRead, hPipeWrite;
    if (!CreatePipe(&hPipeRead, &hPipeWrite, &sa, 0)) return "";

    STARTUPINFO si;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hPipeWrite;
    si.hStdError = hPipeWrite;

    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));
    std::string fullCmd = "cmd.exe /c " + cmd;
    char cmdLine[1024];
    strncpy(cmdLine, fullCmd.c_str(), sizeof(cmdLine) - 1);
    cmdLine[sizeof(cmdLine) - 1] = '\0';

    if (CreateProcess(NULL, cmdLine, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        DWORD waitRes = WaitForSingleObject(pi.hProcess, timeoutMs);
        if (waitRes == WAIT_TIMEOUT) {
            TerminateProcess(pi.hProcess, 1);
        }
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    CloseHandle(hPipeWrite);

    std::string result = "";
    char buffer[256];
    DWORD bytesRead;
    while (ReadFile(hPipeRead, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0) {
        buffer[bytesRead] = '\0';
        result += buffer;
    }
    CloseHandle(hPipeRead);
    return result;
}

// ==========================================
// 4. WiFi 检测、密码重置重连、Ping 与多模式自启动
// ==========================================
std::string DetectCurrentWiFiSSID() {
    std::string output = ExecCmdSilent("netsh wlan show interfaces");
    std::istringstream iss(output);
    std::string line;
    while (std::getline(iss, line)) {
        if (line.find("SSID") != std::string::npos && line.find("BSSID") == std::string::npos) {
            size_t colonPos = line.find(':');
            if (colonPos != std::string::npos) {
                return TrimString(line.substr(colonPos + 1));
            }
        }
    }
    return "";
}

bool TestPing(const std::string& host, std::string* rawOut = NULL) {
    if (!IsValidHostInput(host)) return false;
    std::string pingResult = ExecCmdSilent("ping -n 1 -w 1000 " + host, 4000);
    if (rawOut) *rawOut = pingResult;
    return (pingResult.find("TTL=") != std::string::npos || pingResult.find("ttl=") != std::string::npos);
}

void ResetAndReconnectWithPassword(const std::string& ssid, const std::string& password, bool flushDns) {
    if (!IsValidSsidInput(ssid)) {
        WriteLog("错误：目标 SSID 包含非法字符或为空，已中止密码重置重连。");
        return;
    }
    WriteLog("触发密码重置流程：正在忘记 [" + ssid + "] 的旧配置并用设定密码重新连接...");
    UpdateStatusText("正在忘记旧配置并用密码重连 [" + ssid + "]...");

    ExecCmdSilent("netsh wlan disconnect");
    if (flushDns) ExecCmdSilent("ipconfig /flushdns");
    SleepInterruptible(800);
    if (!g_isRunning) return;

    ExecCmdSilent("netsh wlan delete profile name=\"" + ssid + "\"");
    SleepInterruptible(500);
    if (!g_isRunning) return;

    std::string ssidUtf8 = AnsiToUtf8(ssid);
    std::string passUtf8 = AnsiToUtf8(password);
    std::string ssidEsc = EscapeXml(ssidUtf8);
    std::string passEsc = EscapeXml(passUtf8);
    std::string ssidHex = ToHexUpper(ssidUtf8);

    std::ostringstream xml;
    xml << "<?xml version=\"1.0\"?>\r\n"
        << "<WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\">\r\n"
        << "  <name>" << ssidEsc << "</name>\r\n"
        << "  <SSIDConfig>\r\n"
        << "    <SSID>\r\n"
        << "      <hex>" << ssidHex << "</hex>\r\n"
        << "      <name>" << ssidEsc << "</name>\r\n"
        << "    </SSID>\r\n"
        << "  </SSIDConfig>\r\n"
        << "  <connectionType>ESS</connectionType>\r\n"
        << "  <connectionMode>auto</connectionMode>\r\n"
        << "  <MSM>\r\n"
        << "    <security>\r\n"
        << "      <authEncryption>\r\n"
        << "        <authentication>WPA2PSK</authentication>\r\n"
        << "        <encryption>AES</encryption>\r\n"
        << "        <useOneX>false</useOneX>\r\n"
        << "      </authEncryption>\r\n"
        << "      <sharedKey>\r\n"
        << "        <keyType>passPhrase</keyType>\r\n"
        << "        <protected>false</protected>\r\n"
        << "        <keyMaterial>" << passEsc << "</keyMaterial>\r\n"
        << "      </sharedKey>\r\n"
        << "    </security>\r\n"
        << "  </MSM>\r\n"
        << "</WLANProfile>\r\n";

    std::string xmlPath = g_exeDir + "wifi_profile_tmp.xml";
    std::ofstream out(xmlPath.c_str(), std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        WriteLog("错误：无法创建临时 WiFi 配置文件，改用普通重连。");
        ExecCmdSilent("netsh wlan connect name=\"" + ssid + "\"");
        return;
    }
    std::string xmlStr = xml.str();
    out.write(xmlStr.c_str(), (std::streamsize)xmlStr.size());
    out.close();

    ExecCmdSilent("netsh wlan add profile filename=\"" + xmlPath + "\" user=all");
    DeleteFile(xmlPath.c_str());

    SleepInterruptible(500);
    if (!g_isRunning) return;

    ExecCmdSilent("netsh wlan connect name=\"" + ssid + "\"");
    WriteLog("已重新导入 [" + ssid + "] 的密码配置并发送连接指令。");
}

// 自启动状态检测与操作
bool IsTaskStartupEnabled() {
    std::string res = ExecCmdSilent(std::string("schtasks /query /tn \"") + TASK_NAME + "\"");
    return res.find(TASK_NAME) != std::string::npos;
}

bool IsServiceStartupEnabled() {
    SC_HANDLE hSCM = OpenSCManager(NULL, NULL, SC_MANAGER_CONNECT);
    if (!hSCM) return false;
    SC_HANDLE hSvc = OpenService(hSCM, SVC_NAME, SERVICE_QUERY_STATUS);
    bool exists = (hSvc != NULL);
    if (hSvc) CloseServiceHandle(hSvc);
    CloseServiceHandle(hSCM);
    return exists;
}

bool IsRegistryStartupEnabled() {
    HKEY hKey;
    bool exists = false;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD type = 0, size = 0;
        if (RegQueryValueEx(hKey, REG_NAME, NULL, &type, NULL, &size) == ERROR_SUCCESS) {
            exists = true;
        }
        RegCloseKey(hKey);
    }
    return exists;
}

StartupMode GetCurrentStartupMode() {
    if (IsTaskStartupEnabled()) return STARTUP_TASK;
    if (IsServiceStartupEnabled()) return STARTUP_SERVICE;
    if (IsRegistryStartupEnabled()) return STARTUP_REGISTRY;
    return STARTUP_NONE;
}

const char* GetStartupModeName(StartupMode mode) {
    switch (mode) {
    case STARTUP_TASK:     return "计划任务";
    case STARTUP_SERVICE:  return "Windows 服务";
    case STARTUP_REGISTRY: return "注册表";
    default:               return "未启用";
    }
}

void RemoveAllStartupEntries() {
    if (IsTaskStartupEnabled()) {
        ExecCmdSilent(std::string("schtasks /delete /tn \"") + TASK_NAME + "\" /f");
    }
    if (IsServiceStartupEnabled()) {
        ExecCmdSilent(std::string("sc stop ") + SVC_NAME);
        Sleep(500);
        ExecCmdSilent(std::string("sc delete ") + SVC_NAME);
    }
    if (IsRegistryStartupEnabled()) {
        HKEY hKey;
        if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_WRITE, &hKey) == ERROR_SUCCESS) {
            RegDeleteValue(hKey, REG_NAME);
            RegCloseKey(hKey);
        }
    }
}

bool EnableStartupMode(StartupMode mode) {
    char szPath[MAX_PATH] = { 0 };
    GetModuleFileName(NULL, szPath, MAX_PATH);
    RemoveAllStartupEntries();

    if (mode == STARTUP_TASK) {
        std::string cmd = std::string("schtasks /create /tn \"") + TASK_NAME +
            "\" /tr \"\\\"" + szPath + "\\\"\" /sc onlogon /rl highest /f";
        ExecCmdSilent(cmd);
        return IsTaskStartupEnabled();
    } else if (mode == STARTUP_SERVICE) {
        std::string cmd = std::string("sc create ") + SVC_NAME +
            " binPath= \"\\\"" + szPath + "\\\" --service\" start= auto DisplayName= \"WiFi Auto Reconnect Monitor\"";
        ExecCmdSilent(cmd);
        return IsServiceStartupEnabled();
    } else if (mode == STARTUP_REGISTRY) {
        HKEY hKey;
        if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_WRITE, &hKey) == ERROR_SUCCESS) {
            std::string val = std::string("\"") + szPath + "\"";
            LONG res = RegSetValueEx(hKey, REG_NAME, 0, REG_SZ, (const BYTE*)val.c_str(), (DWORD)(val.size() + 1));
            RegCloseKey(hKey);
            return (res == ERROR_SUCCESS);
        }
    }
    return false;
}

// ==========================================
// 5. 核心网络监控与失败停止保护逻辑
// ==========================================
void TriggerStopProtection(const AppConfig& cfg) {
    g_isStopped = true;
    g_isFirstRun = false;

    if (cfg.stopActionMode == STOP_ACTION_MANUAL) {
        g_isManualStop = true;
        g_cooldownRemainSec = 0;

        std::ostringstream oss;
        oss << "已停止（连续重连失败已达 " << cfg.stopFailLimit << " 次，请点击“重试”按钮恢复）";
        WriteLog("触发停止保护：连续重连失败已达上限，已停止自动重连，等待手动点击“重试”。");
        UpdateStatusText(oss.str());
        ShowTrayBalloon("WiFi 监控已停止重连", oss.str(), NIIF_WARNING);
    } else {
        g_isManualStop = false;
        g_cooldownRemainSec = cfg.stopCooldownSec;

        std::ostringstream oss;
        oss << "已停止（连续失败 " << cfg.stopFailLimit << " 次，将于 " << cfg.stopCooldownSec << " 秒后自动重试，也可手动点击“重试”）";
        WriteLog("触发停止保护：连续重连失败已达上限，进入冷却等待 (" +
            std::string(oss.str()) + ")");
        UpdateStatusText(oss.str());
        ShowTrayBalloon("WiFi 监控进入冷却等待", oss.str(), NIIF_WARNING);
    }
}

void ResumeFromStoppedState(bool byUserClick) {
    g_totalFailCount = 0;
    g_passResetFailCount = 0;
    g_isStopped = false;
    g_isManualStop = false;
    g_cooldownRemainSec = 0;

    if (byUserClick) {
        WriteLog("用户点击“重试”按钮，已恢复 WiFi 自动检测与重连。");
        UpdateStatusText("正在重新检测网络连接...");
    } else {
        WriteLog("冷却时间结束，自动恢复 WiFi 检测与重连。");
        UpdateStatusText("冷却结束，正在自动重新检测网络...");
    }

    if (g_hTrayWnd) {
        PostMessage(g_hTrayWnd, WM_TIMER, TIMER_CHECK_ID, 0);
    }
}

// 返回 false 表示已触发停止保护，调用方应终止重连循环
bool ExecuteReconnectStep(const AppConfig& cfg, bool isAggressive) {
    if (!IsValidSsidInput(cfg.ssid)) {
        UpdateStatusText("目标 WiFi 名称为空或包含非法字符，请在设置中检查");
        return false;
    }
    // 若已达到最大连续失败上限，说明前 N 次重连均未成功 -> 停止重连
    if (cfg.stopProtectEnable && g_totalFailCount >= cfg.stopFailLimit) {
        TriggerStopProtection(cfg);
        return false;
    }

    g_totalFailCount++;
    g_passResetFailCount++;

    if (!cfg.wifiPassword.empty() && g_passResetFailCount >= cfg.resetFailThreshold) {
        std::ostringstream oss;
        oss << "连续重连失败第 " << g_totalFailCount << " 次（达密码重置阈值），尝试忘记配置并用密码重连 [" << cfg.ssid << "]...";
        WriteLog(oss.str());
        ShowTrayBalloon("WiFi 正在重置密码重连", "正在忘记旧配置并重新连接 " + cfg.ssid, NIIF_INFO);
        ResetAndReconnectWithPassword(cfg.ssid, cfg.wifiPassword, cfg.flushDnsOnReconnect);
        g_passResetFailCount = 0;
        return true;
    }

    std::ostringstream st;
    st << "正在" << (isAggressive ? "激进" : "") << "重连 [" << cfg.ssid << "]（第 " << g_totalFailCount << " 次尝试）...";
    UpdateStatusText(st.str());
    WriteLog(st.str());

    if (!isAggressive && g_totalFailCount == 1) {
        ShowTrayBalloon("检测到网络异常", "正在尝试重新连接 WiFi：" + cfg.ssid, NIIF_WARNING);
    }

    ExecCmdSilent("netsh wlan disconnect");
    if (cfg.flushDnsOnReconnect) {
        ExecCmdSilent("ipconfig /flushdns");
    }
    SleepInterruptible(isAggressive ? 1000 : 2000);
    if (g_isRunning) {
        ExecCmdSilent("netsh wlan connect name=\"" + cfg.ssid + "\"");
        if (!isAggressive) {
            WriteLog("已发送重连命令。");
        }
    }
    return true;
}

void RunNetworkCheckCycle() {
    AppConfig cfg = GetConfigSnapshot();

    if (cfg.pauseMonitor) {
        UpdateStatusText("已暂停后台监控（可在“开机与通知”分栏或托盘菜单恢复）");
        return;
    }

    if (cfg.ssid.empty()) {
        UpdateStatusText("尚未配置目标 WiFi，请右键托盘打开“设置”填写或自动识别 SSID");
        return;
    }

    if (g_isStopped) {
        return;
    }

    // ---------------- 刚开机/首次运行激进模式 ----------------
    if (g_isFirstRun) {
        if (cfg.aggressiveMode) {
            if (cfg.aggressiveDelayEnable && cfg.aggressiveDelaySec > 0) {
                std::ostringstream waitMsg;
                waitMsg << "开机激进模式已启用延迟，将在 " << cfg.aggressiveDelaySec << " 秒后开始激进连接...";
                WriteLog(waitMsg.str());

                for (int s = cfg.aggressiveDelaySec; s > 0 && g_isRunning; --s) {
                    AppConfig latest = GetConfigSnapshot();
                    if (!latest.aggressiveMode || latest.pauseMonitor) {
                        WriteLog("延迟等待期间激进模式被关闭或监控暂停，退出等待。");
                        g_isFirstRun = false;
                        return;
                    }
                    std::ostringstream st;
                    st << "开机激进模式延迟等待中（剩余 " << s << " 秒后开始）...";
                    UpdateStatusText(st.str());
                    SleepInterruptible(1000);
                }
                if (!g_isRunning) return;
                cfg = GetConfigSnapshot();
            }

            WriteLog("--- 进入开机激进重连模式 (目标 WiFi: " + cfg.ssid + ") ---");
            while (g_isFirstRun && g_isRunning && !g_isStopped) {
                cfg = GetConfigSnapshot();
                if (!cfg.aggressiveMode || cfg.pauseMonitor) {
                    g_isFirstRun = false;
                    WriteLog("激进模式已关闭或暂停，切换至常规监控。");
                    break;
                }

                UpdateStatusText("开机激进模式：正在检测 [" + cfg.ssid + "] 连通性...");
                std::string currentSSID = DetectCurrentWiFiSSID();
                bool netOk = (currentSSID == cfg.ssid) &&
                    (TestPing(cfg.pingHost) || (!cfg.backupPingHost.empty() && TestPing(cfg.backupPingHost)));

                if (netOk) {
                    g_isFirstRun = false;
                    g_totalFailCount = 0;
                    g_passResetFailCount = 0;
                    WriteLog("网络连接成功且可正常上网！退出激进模式，进入常规监控。");
                    UpdateStatusText("运行正常 - 已连接 [" + cfg.ssid + "]，网络畅通");
                    ShowTrayBalloon("WiFi 连接成功", "已成功连接 " + cfg.ssid + " 并可正常上网。", NIIF_INFO);
                    break;
                } else {
                    if (!ExecuteReconnectStep(cfg, true)) {
                        break;
                    }
                    SleepInterruptible(5000);
                }
            }
            return;
        } else {
            g_isFirstRun = false;
            WriteLog("开机激进模式已关闭，直接进入常规监控。");
        }
    }

    // ---------------- 常规监控模式 ----------------
    std::string currentSSID = DetectCurrentWiFiSSID();
    bool needReconnect = false;

    if (currentSSID != cfg.ssid) {
        WriteLog("检测到 WiFi 未连接或当前为 [" + (currentSSID.empty() ? "未连接" : currentSSID) + "]，目标为 [" + cfg.ssid + "]。");
        UpdateStatusText("检测到 WiFi 断开或偏离目标 [" + cfg.ssid + "]...");
        needReconnect = true;
    } else {
        if (!TestPing(cfg.pingHost)) {
            std::ostringstream oss;
            oss << "主目标 (" << cfg.pingHost << ") 首次 Ping 失败，开始最多 " << cfg.pingRetries << " 次重试...";
            WriteLog(oss.str());

            bool pingSuccess = false;
            for (int i = 0; i < cfg.pingRetries && g_isRunning; ++i) {
                std::ostringstream st;
                st << "网络异常，Ping 重试中 (" << (i + 1) << "/" << cfg.pingRetries << ")...";
                UpdateStatusText(st.str());

                SleepInterruptible((DWORD)cfg.pingDelayMs);
                if (!g_isRunning) break;
                if (TestPing(cfg.pingHost)) {
                    pingSuccess = true;
                    std::ostringstream okMsg;
                    okMsg << "第 " << (i + 1) << " 次 Ping 重试成功，网络恢复正常。";
                    WriteLog(okMsg.str());
                    break;
                }
            }

            // 若配置了备用 Ping 目标，主目标全失败时补测一次防误判
            if (!pingSuccess && g_isRunning && !cfg.backupPingHost.empty() && IsValidHostInput(cfg.backupPingHost)) {
                UpdateStatusText("主目标不通，正在补测备用目标 (" + cfg.backupPingHost + ")...");
                if (TestPing(cfg.backupPingHost)) {
                    pingSuccess = true;
                    WriteLog("主目标不可达，但备用目标 (" + cfg.backupPingHost + ") 连通正常，跳过重连。");
                }
            }

            if (!pingSuccess && g_isRunning) {
                WriteLog("Ping 检测全部失败，判定网络不可用。");
                needReconnect = true;
            }
        }
    }

    if (needReconnect && g_isRunning) {
        ExecuteReconnectStep(cfg, false);
    } else if (g_isRunning) {
        bool recovered = (g_totalFailCount > 0);
        g_totalFailCount = 0;
        g_passResetFailCount = 0;
        UpdateStatusText("运行正常 - 已连接 [" + cfg.ssid + "]，网络畅通");
        if (recovered) {
            WriteLog("WiFi [" + cfg.ssid + "] 已成功恢复正常联网。");
            ShowTrayBalloon("WiFi 网络已恢复", "已重新连接至 " + cfg.ssid + "，网络恢复正常。", NIIF_INFO);
        }
    }
}

DWORD WINAPI CheckNetworkThread(LPVOID lpParam) {
    RunNetworkCheckCycle();
    g_isChecking = false;
    return 0;
}

DWORD WINAPI ManualPingThread(LPVOID lpParam) {
    char* hostPtr = (char*)lpParam;
    std::string host(hostPtr);
    delete[] hostPtr;

    std::string rawOut;
    bool ok = TestPing(host, &rawOut);
    std::string header = ok ? "[测试成功] 目标可连通\r\n" : "[测试失败] 无法连通或超时\r\n";
    WriteLog("手动 Ping 测试 (" + host + ") 结果: " + (ok ? "成功" : "失败"));

    EnterCriticalSection(&g_csState);
    g_manualPingOutput = header + TrimString(NormalizeCRLF(rawOut));
    LeaveCriticalSection(&g_csState);

    g_isManualPinging = false;
    if (g_hSettingsWnd) {
        PostMessage(g_hSettingsWnd, WM_PING_DONE, 0, 0);
    }
    return 0;
}

// Tab 0 快捷后台任务线程 (1=立即重连, 2=查看网卡状态, 3=刷新DNS)
DWORD WINAPI QuickNetActionThread(LPVOID lpParam) {
    int action = (int)(INT_PTR)lpParam;
    AppConfig cfg = GetConfigSnapshot();
    std::string output;

    if (action == 1) {
        if (!IsValidSsidInput(cfg.ssid)) {
            output = "[手动重连] 目标 WiFi 名称为空或包含非法字符，请先保存有效 SSID。";
            UpdateStatusText("目标 WiFi 无效，无法执行手动重连");
        } else {
        WriteLog("用户在界面点击“立即重连 WiFi” (" + cfg.ssid + ")。");
        UpdateStatusText("正在执行手动重连 [" + cfg.ssid + "]...");
        ExecCmdSilent("netsh wlan disconnect");
        if (cfg.flushDnsOnReconnect) ExecCmdSilent("ipconfig /flushdns");
        Sleep(1200);
        std::string res = ExecCmdSilent("netsh wlan connect name=\"" + cfg.ssid + "\"");
        output = "[手动重连] 已发送连接至 [" + cfg.ssid + "] 的指令：\r\n" + TrimString(NormalizeCRLF(res));
        }
        if (g_isStopped) {
            ResumeFromStoppedState(true);
        }
    } else if (action == 2) {
        std::string wlan = ExecCmdSilent("netsh wlan show interfaces");
        std::string ip = ExecCmdSilent("ipconfig");
        std::ostringstream oss;
        oss << "--- 无线网卡状态 ---\r\n";
        std::istringstream iss(wlan);
        std::string line;
        while (std::getline(iss, line)) {
            if (line.find("SSID") != std::string::npos ||
                line.find("State") != std::string::npos || line.find("状态") != std::string::npos ||
                line.find("Signal") != std::string::npos || line.find("信号") != std::string::npos ||
                line.find("Radio") != std::string::npos || line.find("无线电") != std::string::npos) {
                oss << TrimString(line) << "\r\n";
            }
        }
        oss << "--- IPv4 地址 ---\r\n";
        std::istringstream ipss(ip);
        while (std::getline(ipss, line)) {
            if (line.find("IPv4") != std::string::npos) {
                oss << TrimString(line) << "\r\n";
            }
        }
        output = oss.str();
    } else if (action == 3) {
        std::string res = ExecCmdSilent("ipconfig /flushdns");
        WriteLog("用户手动刷新了本地 DNS 缓存。");
        output = "[刷新 DNS 缓存结果]\r\n" + TrimString(NormalizeCRLF(res));
    }

    EnterCriticalSection(&g_csState);
    g_netInfoOutput = output;
    LeaveCriticalSection(&g_csState);

    g_isNetActionBusy = false;
    if (g_hSettingsWnd) {
        PostMessage(g_hSettingsWnd, WM_NETINFO_DONE, 0, 0);
    }
    return 0;
}

// ==========================================
// 6. 修复后的开机自启动方式选择弹窗（自适应高度不截字）
// ==========================================
LRESULT CALLBACK StartupModeWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        const int clientW = 560;
        const int descX = 40;
        const int descW = clientW - descX - 24;
        int curY = 16;

        ApplyFont(CreateWindow("STATIC", "请选择开机自启动方式：", WS_CHILD | WS_VISIBLE,
            20, curY, clientW - 40, 22, hwnd, NULL, g_hInst, NULL), true);
        curY += 32;

        struct ModeOption {
            int id;
            const char* title;
            const char* desc;
        };
        ModeOption opts[3] = {
            {
                IDC_RAD_START_TASK,
                "1. 计划任务 - 最高权限登录启动（推荐）",
                "优点：启动快、无 UAC 弹窗拦截、可正常显示右下角托盘图标和设置页面。\r\n"
                "缺点：需等待用户登录桌面后启动，依赖系统计划任务服务。"
            },
            {
                IDC_RAD_START_SVC,
                "2. Windows 服务 - 系统级后台守护",
                "优点：系统开机最早自动启动（早于登录界面）、无 UAC 弹窗、后台最稳定。\r\n"
                "缺点：受 Session 0 隔离限制，后台运行时无法显示托盘图标与 UI，修改配置需手动双击本程序。"
            },
            {
                IDC_RAD_START_REG,
                "3. 注册表启动项 (HKLM\\Run) - 传统兼容模式",
                "优点：结构最简单、兼容全部 Windows 版本，不依赖计划任务或服务。\r\n"
                "缺点：因程序需要管理员权限，开机时会弹出 UAC 确认框拦截，启动速度较慢。"
            }
        };

        for (int i = 0; i < 3; ++i) {
            DWORD style = WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | (i == 0 ? WS_GROUP : 0);
            HWND hRad = CreateWindow("BUTTON", opts[i].title, style,
                20, curY, clientW - 40, 24, hwnd, (HMENU)(INT_PTR)opts[i].id, g_hInst, NULL);
            ApplyFont(hRad, true);
            curY += 26;

            int descH = CalcWrappedTextHeight(hwnd, g_hFont, opts[i].desc, descW);
            HWND hDesc = CreateWindow("STATIC", opts[i].desc, WS_CHILD | WS_VISIBLE,
                descX, curY, descW, descH, hwnd, NULL, g_hInst, NULL);
            ApplyFont(hDesc);
            curY += descH + 14;
        }

        SendMessage(GetDlgItem(hwnd, IDC_RAD_START_TASK), BM_SETCHECK, BST_CHECKED, 0);

        curY += 6;
        ApplyFont(CreateWindow("BUTTON", "确认启用", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
            clientW - 230, curY, 100, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_START_OK, g_hInst, NULL));
        ApplyFont(CreateWindow("BUTTON", "取消", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            clientW - 118, curY, 98, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_START_CANCEL, g_hInst, NULL));

        int clientH = curY + 46;
        RECT rc = { 0, 0, clientW, clientH };
        AdjustWindowRectEx(&rc, GetWindowLong(hwnd, GWL_STYLE), FALSE, GetWindowLong(hwnd, GWL_EXSTYLE));
        SetWindowPos(hwnd, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER);
        break;
    }

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDC_BTN_START_OK) {
            StartupMode chosen = STARTUP_TASK;
            if (SendMessage(GetDlgItem(hwnd, IDC_RAD_START_SVC), BM_GETCHECK, 0, 0) == BST_CHECKED) {
                chosen = STARTUP_SERVICE;
            } else if (SendMessage(GetDlgItem(hwnd, IDC_RAD_START_REG), BM_GETCHECK, 0, 0) == BST_CHECKED) {
                chosen = STARTUP_REGISTRY;
            }

            if (EnableStartupMode(chosen)) {
                std::string msg = std::string("已成功启用开机自启动（方式：") + GetStartupModeName(chosen) + "）！";
                if (chosen == STARTUP_SERVICE) {
                    msg += "\n\n提示：Windows 服务将在下次开机时以纯后台方式自动运行（无托盘图标），读取同目录 wifi_config.ini 配置。";
                }
                WriteLog(std::string("用户启用了开机自启动 -> 方式: ") + GetStartupModeName(chosen));
                UpdateStartupLabelInSettings();
                MessageBox(hwnd, msg.c_str(), "设置成功", MB_OK | MB_ICONINFORMATION);
                ShowWindow(hwnd, SW_HIDE);
            } else {
                MessageBox(hwnd, "启用自启动失败，请检查安全软件是否拦截或确认具有管理员权限。", "错误", MB_OK | MB_ICONERROR);
            }
        } else if (id == IDC_BTN_START_CANCEL) {
            ShowWindow(hwnd, SW_HIDE);
        }
        break;
    }

    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return 0;

    default:
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    return 0;
}

void ShowStartupModeWindow() {
    if (!g_hStartupWnd) {
        g_hStartupWnd = CreateWindowEx(0, "WiFiStartupModeClass", "选择开机自启动方式",
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
            CW_USEDEFAULT, CW_USEDEFAULT, 580, 460,
            NULL, NULL, g_hInst, NULL);
    }
    ShowWindow(g_hStartupWnd, SW_SHOW);
    SetForegroundWindow(g_hStartupWnd);
}

void HandleStartupMenuClick() {
    StartupMode cur = GetCurrentStartupMode();
    if (cur != STARTUP_NONE) {
        std::string tip = std::string("当前已通过【") + GetStartupModeName(cur) + "】启用开机自启动。\n确定要取消开机自启动吗？";
        if (MessageBox(NULL, tip.c_str(), "取消开机自启动", MB_YESNO | MB_ICONQUESTION) == IDYES) {
            RemoveAllStartupEntries();
            UpdateStartupLabelInSettings();
            if (GetCurrentStartupMode() == STARTUP_NONE) {
                WriteLog(std::string("用户取消了开机自启动（原方式：") + GetStartupModeName(cur) + "）。");
                MessageBox(NULL, "已成功取消开机自启动！", "提示", MB_OK | MB_ICONINFORMATION);
            } else {
                MessageBox(NULL, "取消自启动未完全成功，请检查权限或安全软件。", "警告", MB_OK | MB_ICONWARNING);
            }
        }
    } else {
        ShowStartupModeWindow();
    }
}

// ==========================================
// 7. 独立日志查看窗口
// ==========================================
void RefreshLogContent() {
    if (!g_hLogWnd) return;
    HWND hEdit = GetDlgItem(g_hLogWnd, IDC_EDIT_LOGVIEW);
    if (!hEdit) return;

    std::string logPath = GetEffectiveLogPath();
    EnterCriticalSection(&g_csLog);
    std::ifstream in(logPath.c_str(), std::ios::binary);
    std::string content;
    if (in.is_open()) {
        in.seekg(0, std::ios::end);
        std::streamoff fileSize = in.tellg();
        const std::streamoff maxRead = 200 * 1024;
        if (fileSize > maxRead) {
            in.seekg(fileSize - maxRead, std::ios::beg);
            content = "...(日志较长，仅显示最新部分)...\r\n";
        } else {
            in.seekg(0, std::ios::beg);
        }
        std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        in.close();
        content += NormalizeCRLF(raw);
    } else {
        content = "暂无日志记录（当前路径：" + logPath + "）。";
    }
    LeaveCriticalSection(&g_csLog);

    SetWindowText(hEdit, content.c_str());
    int textLen = GetWindowTextLength(hEdit);
    SendMessage(hEdit, EM_SETSEL, (WPARAM)textLen, (LPARAM)textLen);
    SendMessage(hEdit, EM_SCROLLCARET, 0, 0);
}

LRESULT CALLBACK LogWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        HWND hEdit = CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
            10, 10, 620, 350, hwnd, (HMENU)(INT_PTR)IDC_EDIT_LOGVIEW, g_hInst, NULL);
        SendMessage(hEdit, EM_SETLIMITTEXT, (WPARAM)(512 * 1024), 0);
        ApplyFont(hEdit);

        ApplyFont(CreateWindow("BUTTON", "刷新日志", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            10, 370, 90, 28, hwnd, (HMENU)(INT_PTR)IDC_BTN_LOG_REFRESH, g_hInst, NULL));
        ApplyFont(CreateWindow("BUTTON", "清空日志", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            110, 370, 90, 28, hwnd, (HMENU)(INT_PTR)IDC_BTN_LOG_CLEAR, g_hInst, NULL));
        ApplyFont(CreateWindow("BUTTON", "关闭", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            540, 370, 90, 28, hwnd, (HMENU)(INT_PTR)IDC_BTN_LOG_CLOSE, g_hInst, NULL));
        break;
    }

    case WM_SIZE: {
        int w = LOWORD(lParam);
        int h = HIWORD(lParam);
        if (w < 320) w = 320;
        if (h < 200) h = 200;
        MoveWindow(GetDlgItem(hwnd, IDC_EDIT_LOGVIEW), 10, 10, w - 20, h - 58, TRUE);
        MoveWindow(GetDlgItem(hwnd, IDC_BTN_LOG_REFRESH), 10, h - 38, 90, 28, TRUE);
        MoveWindow(GetDlgItem(hwnd, IDC_BTN_LOG_CLEAR), 110, h - 38, 90, 28, TRUE);
        MoveWindow(GetDlgItem(hwnd, IDC_BTN_LOG_CLOSE), w - 100, h - 38, 90, 28, TRUE);
        break;
    }

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDC_BTN_LOG_REFRESH) {
            RefreshLogContent();
        } else if (id == IDC_BTN_LOG_CLEAR) {
            if (MessageBox(hwnd, "确定要清空当前本地日志文件吗？", "确认", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                std::string logPath = GetEffectiveLogPath();
                EnterCriticalSection(&g_csLog);
                std::ofstream out(logPath.c_str(), std::ios::trunc);
                out.close();
                LeaveCriticalSection(&g_csLog);
                WriteLog("日志已由用户清空。");
                RefreshLogContent();
            }
        } else if (id == IDC_BTN_LOG_CLOSE) {
            ShowWindow(hwnd, SW_HIDE);
        }
        break;
    }

    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return 0;

    default:
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    return 0;
}

void ShowLogWindow() {
    if (!g_hLogWnd) {
        g_hLogWnd = CreateWindowEx(0, "WiFiLogClass", "WiFi 监控运行日志",
            WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, 660, 450,
            NULL, NULL, g_hInst, NULL);
    }
    RefreshLogContent();
    ShowWindow(g_hLogWnd, SW_SHOW);
    SetForegroundWindow(g_hLogWnd);
}

// ==========================================
// 8. 分栏式主设置窗口（含底部状态栏与重试按钮）
// ==========================================
HWND AddTabControl(int tabIdx, HWND hCtrl, bool bold = false) {
    ApplyFont(hCtrl, bold);
    g_tabControls[tabIdx].push_back(hCtrl);
    return hCtrl;
}

void UpdateAggressiveControlsState(HWND hwnd) {
    bool aggrOn = (SendMessage(GetDlgItem(hwnd, IDC_CHK_AGGRESSIVE), BM_GETCHECK, 0, 0) == BST_CHECKED);
    bool delayOn = (SendMessage(GetDlgItem(hwnd, IDC_CHK_AGGR_DELAY), BM_GETCHECK, 0, 0) == BST_CHECKED);
    EnableWindow(GetDlgItem(hwnd, IDC_CHK_AGGR_DELAY), aggrOn ? TRUE : FALSE);
    EnableWindow(GetDlgItem(hwnd, IDC_EDIT_AGGR_DELAY), (aggrOn && delayOn) ? TRUE : FALSE);
}

void UpdateStopProtectControlsState(HWND hwnd) {
    bool on = (SendMessage(GetDlgItem(hwnd, IDC_CHK_STOP_PROTECT), BM_GETCHECK, 0, 0) == BST_CHECKED);
    bool isCool = (SendMessage(GetDlgItem(hwnd, IDC_RAD_STOP_COOL), BM_GETCHECK, 0, 0) == BST_CHECKED);
    EnableWindow(GetDlgItem(hwnd, IDC_EDIT_STOP_LIMIT), on ? TRUE : FALSE);
    EnableWindow(GetDlgItem(hwnd, IDC_RAD_STOP_COOL), on ? TRUE : FALSE);
    EnableWindow(GetDlgItem(hwnd, IDC_EDIT_COOL_SEC), (on && isCool) ? TRUE : FALSE);
    EnableWindow(GetDlgItem(hwnd, IDC_RAD_STOP_MANUAL), on ? TRUE : FALSE);
}

void UpdateStartupLabelInSettings() {
    if (!g_hSettingsWnd) return;
    StartupMode m = GetCurrentStartupMode();
    std::string txt = GetStartupModeName(m);
    if (m != STARTUP_NONE) txt = "已启用（" + txt + "）";
    SetWindowText(GetDlgItem(g_hSettingsWnd, IDC_STC_STARTUP_CUR), txt.c_str());
}

void SwitchSettingsTab(int tabIdx) {
    if (tabIdx < 0 || tabIdx >= 4) return;
    g_currentTab = tabIdx;
    for (int t = 0; t < 4; ++t) {
        int cmd = (t == tabIdx) ? SW_SHOW : SW_HIDE;
        for (size_t i = 0; i < g_tabControls[t].size(); ++i) {
            ShowWindow(g_tabControls[t][i], cmd);
        }
    }
    if (tabIdx == 2) {
        UpdateStartupLabelInSettings();
    }
}

void SyncStatusBarToUI(HWND hwnd) {
    if (!hwnd) return;
    EnterCriticalSection(&g_csState);
    std::string status = g_statusText;
    LeaveCriticalSection(&g_csState);

    std::string full = "当前状态：" + status;
    SetWindowText(GetDlgItem(hwnd, IDC_STC_STATUS), full.c_str());
    // 平时不可按，仅在触发“停止重连”或“冷却等待”状态时可按
    EnableWindow(GetDlgItem(hwnd, IDC_BTN_RETRY), g_isStopped ? TRUE : FALSE);
}

void LoadConfigToUI(HWND hwnd) {
    AppConfig cfg = GetConfigSnapshot();
    char buf[32];

    // Tab 0
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_SSID), cfg.ssid.c_str());
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_WIFIPASS), cfg.wifiPassword.c_str());
    sprintf(buf, "%d", cfg.resetFailThreshold);
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_RESETFAILS), buf);
    SendMessage(GetDlgItem(hwnd, IDC_CHK_FLUSHDNS), BM_SETCHECK, cfg.flushDnsOnReconnect ? BST_CHECKED : BST_UNCHECKED, 0);

    // Tab 1
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_PINGHOST), cfg.pingHost.c_str());
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_BACKUPPING), cfg.backupPingHost.c_str());
    sprintf(buf, "%d", cfg.checkIntervalSec);
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_INTERVAL), buf);
    sprintf(buf, "%d", cfg.pingRetries);
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_RETRIES), buf);
    sprintf(buf, "%d", cfg.pingDelayMs);
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_DELAY), buf);

    SendMessage(GetDlgItem(hwnd, IDC_CHK_STOP_PROTECT), BM_SETCHECK, cfg.stopProtectEnable ? BST_CHECKED : BST_UNCHECKED, 0);
    sprintf(buf, "%d", cfg.stopFailLimit);
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_STOP_LIMIT), buf);
    SendMessage(GetDlgItem(hwnd, IDC_RAD_STOP_COOL), BM_SETCHECK, cfg.stopActionMode == STOP_ACTION_COOLDOWN ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessage(GetDlgItem(hwnd, IDC_RAD_STOP_MANUAL), BM_SETCHECK, cfg.stopActionMode == STOP_ACTION_MANUAL ? BST_CHECKED : BST_UNCHECKED, 0);
    sprintf(buf, "%d", cfg.stopCooldownSec);
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_COOL_SEC), buf);

    // Tab 2
    SendMessage(GetDlgItem(hwnd, IDC_CHK_AGGRESSIVE), BM_SETCHECK, cfg.aggressiveMode ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessage(GetDlgItem(hwnd, IDC_CHK_AGGR_DELAY), BM_SETCHECK, cfg.aggressiveDelayEnable ? BST_CHECKED : BST_UNCHECKED, 0);
    sprintf(buf, "%d", cfg.aggressiveDelaySec);
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_AGGR_DELAY), buf);
    SendMessage(GetDlgItem(hwnd, IDC_CHK_BALLOON), BM_SETCHECK, cfg.enableBalloon ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessage(GetDlgItem(hwnd, IDC_CHK_PAUSE), BM_SETCHECK, cfg.pauseMonitor ? BST_CHECKED : BST_UNCHECKED, 0);
    UpdateStartupLabelInSettings();

    // Tab 3
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_LOGPATH), GetEffectiveLogPath().c_str());
    sprintf(buf, "%d", cfg.maxLogKB);
    SetWindowText(GetDlgItem(hwnd, IDC_EDIT_MAXLOGKB), buf);

    UpdateAggressiveControlsState(hwnd);
    UpdateStopProtectControlsState(hwnd);
    SyncStatusBarToUI(hwnd);
}

LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        for (int t = 0; t < 4; ++t) g_tabControls[t].clear();

        // 创建分栏选项卡控件
        g_hTabCtrl = CreateWindowEx(0, WC_TABCONTROL, "",
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
            12, 10, 536, 395, hwnd, (HMENU)(INT_PTR)IDC_TAB_MAIN, g_hInst, NULL);
        ApplyFont(g_hTabCtrl);

        const char* tabNames[4] = { "网络与连接", "检测与策略", "开机与通知", "日志与维护" };
        for (int i = 0; i < 4; ++i) {
            TCITEM tie;
            ZeroMemory(&tie, sizeof(tie));
            tie.mask = TCIF_TEXT;
            char titleBuf[64];
            strcpy(titleBuf, tabNames[i]);
            tie.pszText = titleBuf;
            SendMessage(g_hTabCtrl, TCM_INSERTITEM, (WPARAM)i, (LPARAM)&tie);
        }

        // ==================== Tab 0: 网络与连接 ====================
        AddTabControl(0, CreateWindow("STATIC", "目标 WiFi 名称:", WS_CHILD,
            28, 56, 112, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(0, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_AUTOHSCROLL,
            144, 52, 260, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_SSID, g_hInst, NULL));
        AddTabControl(0, CreateWindow("BUTTON", "自动检测", WS_CHILD | BS_PUSHBUTTON,
            414, 51, 110, 26, hwnd, (HMENU)(INT_PTR)IDC_BTN_AUTODETECT, g_hInst, NULL));

        AddTabControl(0, CreateWindow("STATIC", "WiFi 密码(选填):", WS_CHILD,
            28, 94, 112, 22, hwnd, NULL, g_hInst, NULL));
        HWND hPass = AddTabControl(0, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "",
            WS_CHILD | ES_PASSWORD | ES_AUTOHSCROLL,
            144, 90, 260, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_WIFIPASS, g_hInst, NULL));
        SendMessage(hPass, EM_SETPASSWORDCHAR, (WPARAM)'*', 0);
        AddTabControl(0, CreateWindow("BUTTON", "显示密码", WS_CHILD | BS_AUTOCHECKBOX,
            414, 92, 110, 22, hwnd, (HMENU)(INT_PTR)IDC_CHK_SHOWPASS, g_hInst, NULL));

        AddTabControl(0, CreateWindow("STATIC", "密码重置策略:", WS_CHILD,
            28, 132, 112, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(0, CreateWindow("STATIC", "连续失败", WS_CHILD,
            144, 132, 60, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(0, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_NUMBER,
            208, 128, 52, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_RESETFAILS, g_hInst, NULL));
        AddTabControl(0, CreateWindow("STATIC", "次后忘记旧配置并用上方密码重连", WS_CHILD,
            266, 132, 260, 22, hwnd, NULL, g_hInst, NULL));

        AddTabControl(0, CreateWindow("BUTTON", "重连前自动刷新本地 DNS 缓存 (ipconfig /flushdns)",
            WS_CHILD | BS_AUTOCHECKBOX,
            28, 168, 490, 24, hwnd, (HMENU)(INT_PTR)IDC_CHK_FLUSHDNS, g_hInst, NULL));

        AddTabControl(0, CreateWindow("STATIC", "快捷网络操作与诊断：", WS_CHILD,
            28, 204, 220, 20, hwnd, NULL, g_hInst, NULL), true);
        AddTabControl(0, CreateWindow("BUTTON", "立即重连 WiFi", WS_CHILD | BS_PUSHBUTTON,
            28, 230, 152, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_RECONN_NOW, g_hInst, NULL));
        AddTabControl(0, CreateWindow("BUTTON", "查看当前网卡状态", WS_CHILD | BS_PUSHBUTTON,
            194, 230, 160, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_NETINFO, g_hInst, NULL));
        AddTabControl(0, CreateWindow("BUTTON", "手动刷新 DNS", WS_CHILD | BS_PUSHBUTTON,
            368, 230, 156, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_FLUSHDNS, g_hInst, NULL));

        AddTabControl(0, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT",
            "点击上方按钮可立即重连、查看当前 WiFi 信号与 IPv4 信息或刷新 DNS。",
            WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
            28, 270, 496, 120, hwnd, (HMENU)(INT_PTR)IDC_EDIT_NETINFO, g_hInst, NULL));

        // ==================== Tab 1: 检测与策略 ====================
        AddTabControl(1, CreateWindow("STATIC", "主 Ping 目标:", WS_CHILD,
            28, 54, 100, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(1, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_AUTOHSCROLL,
            132, 50, 268, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_PINGHOST, g_hInst, NULL));
        AddTabControl(1, CreateWindow("BUTTON", "手动 Ping", WS_CHILD | BS_PUSHBUTTON,
            410, 49, 114, 26, hwnd, (HMENU)(INT_PTR)IDC_BTN_PINGTEST, g_hInst, NULL));

        AddTabControl(1, CreateWindow("STATIC", "备用 Ping 目标:", WS_CHILD,
            28, 90, 100, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(1, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_AUTOHSCROLL,
            132, 86, 268, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_BACKUPPING, g_hInst, NULL));
        AddTabControl(1, CreateWindow("STATIC", "(选填,防误判)", WS_CHILD,
            410, 90, 114, 22, hwnd, NULL, g_hInst, NULL));

        AddTabControl(1, CreateWindow("STATIC", "检测间隔:", WS_CHILD,
            28, 126, 68, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(1, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_NUMBER,
            98, 122, 52, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_INTERVAL, g_hInst, NULL));
        AddTabControl(1, CreateWindow("STATIC", "秒", WS_CHILD,
            154, 126, 22, 22, hwnd, NULL, g_hInst, NULL));

        AddTabControl(1, CreateWindow("STATIC", "Ping重试:", WS_CHILD,
            190, 126, 68, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(1, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_NUMBER,
            260, 122, 50, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_RETRIES, g_hInst, NULL));
        AddTabControl(1, CreateWindow("STATIC", "次", WS_CHILD,
            314, 126, 22, 22, hwnd, NULL, g_hInst, NULL));

        AddTabControl(1, CreateWindow("STATIC", "重试延时:", WS_CHILD,
            350, 126, 66, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(1, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_NUMBER,
            418, 122, 68, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_DELAY, g_hInst, NULL));
        AddTabControl(1, CreateWindow("STATIC", "ms", WS_CHILD,
            490, 126, 28, 22, hwnd, NULL, g_hInst, NULL));

        // 连续失败停止保护区域
        AddTabControl(1, CreateWindow("BUTTON", "连续重连失败保护：失败", WS_CHILD | BS_AUTOCHECKBOX,
            28, 162, 185, 24, hwnd, (HMENU)(INT_PTR)IDC_CHK_STOP_PROTECT, g_hInst, NULL));
        AddTabControl(1, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_NUMBER,
            218, 160, 54, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_STOP_LIMIT, g_hInst, NULL));
        AddTabControl(1, CreateWindow("STATIC", "次后停止重连，并执行：", WS_CHILD,
            278, 164, 220, 22, hwnd, NULL, g_hInst, NULL));

        AddTabControl(1, CreateWindow("BUTTON", "等待冷却", WS_CHILD | BS_AUTORADIOBUTTON | WS_GROUP,
            52, 194, 88, 24, hwnd, (HMENU)(INT_PTR)IDC_RAD_STOP_COOL, g_hInst, NULL));
        AddTabControl(1, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_NUMBER,
            144, 192, 68, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_COOL_SEC, g_hInst, NULL));
        AddTabControl(1, CreateWindow("STATIC", "秒后自动恢复重试", WS_CHILD,
            218, 196, 220, 22, hwnd, NULL, g_hInst, NULL));

        AddTabControl(1, CreateWindow("BUTTON", "停止重连，直到手动点击下方“重试”按钮",
            WS_CHILD | BS_AUTORADIOBUTTON,
            52, 224, 440, 24, hwnd, (HMENU)(INT_PTR)IDC_RAD_STOP_MANUAL, g_hInst, NULL));

        AddTabControl(1, CreateWindow("STATIC", "手动 Ping 测试结果:", WS_CHILD | WS_GROUP,
            28, 256, 180, 20, hwnd, NULL, g_hInst, NULL));
        AddTabControl(1, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT",
            "点击“手动 Ping”测试当前主 Ping 目标地址...",
            WS_CHILD | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
            28, 278, 496, 112, hwnd, (HMENU)(INT_PTR)IDC_EDIT_PINGRESULT, g_hInst, NULL));

        // ==================== Tab 2: 开机与通知 ====================
        AddTabControl(2, CreateWindow("BUTTON", "开启开机激进重连模式 (启动时持续重连直至可联网)",
            WS_CHILD | BS_AUTOCHECKBOX,
            28, 56, 490, 24, hwnd, (HMENU)(INT_PTR)IDC_CHK_AGGRESSIVE, g_hInst, NULL));

        AddTabControl(2, CreateWindow("BUTTON", "延迟开启激进模式", WS_CHILD | BS_AUTOCHECKBOX,
            52, 88, 150, 24, hwnd, (HMENU)(INT_PTR)IDC_CHK_AGGR_DELAY, g_hInst, NULL));
        AddTabControl(2, CreateWindow("STATIC", "延迟时间:", WS_CHILD,
            210, 92, 68, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(2, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_NUMBER,
            282, 88, 72, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_AGGR_DELAY, g_hInst, NULL));
        AddTabControl(2, CreateWindow("STATIC", "秒后再开始激进连接", WS_CHILD,
            362, 92, 160, 22, hwnd, NULL, g_hInst, NULL));

        AddTabControl(2, CreateWindow("STATIC", "当前开机自启动状态:", WS_CHILD,
            28, 134, 142, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(2, CreateWindow("STATIC", "检测中...", WS_CHILD,
            174, 134, 205, 22, hwnd, (HMENU)(INT_PTR)IDC_STC_STARTUP_CUR, g_hInst, NULL), true);
        AddTabControl(2, CreateWindow("BUTTON", "配置 / 取消自启动", WS_CHILD | BS_PUSHBUTTON,
            386, 129, 138, 28, hwnd, (HMENU)(INT_PTR)IDC_BTN_CFG_STARTUP, g_hInst, NULL));

        AddTabControl(2, CreateWindow("BUTTON", "断网重连、恢复联网或停止保护时弹出 Windows 托盘气泡通知",
            WS_CHILD | BS_AUTOCHECKBOX,
            28, 178, 496, 24, hwnd, (HMENU)(INT_PTR)IDC_CHK_BALLOON, g_hInst, NULL));

        AddTabControl(2, CreateWindow("BUTTON", "暂停后台自动监控（临时连接手机热点或手动调试网络时勾选）",
            WS_CHILD | BS_AUTOCHECKBOX,
            28, 212, 496, 24, hwnd, (HMENU)(INT_PTR)IDC_CHK_PAUSE, g_hInst, NULL));

        AddTabControl(2, CreateWindowEx(WS_EX_STATICEDGE, "STATIC",
            "说明：\r\n"
            "? 开机激进模式：适用于开机网卡初始化慢或校园网/路由器 DHCP 响应慢的场景；开启“延迟开启”可避免刚进桌面时与系统自动连接冲突。\r\n"
            "? 若选择了【Windows 服务】方式自启动，系统重启后会在纯后台运行，修改此界面中的配置并保存后，服务会在下一检测周期自动热加载生效。",
            WS_CHILD, 28, 256, 496, 126, hwnd, NULL, g_hInst, NULL));

        // ==================== Tab 3: 日志与维护 ====================
        AddTabControl(3, CreateWindow("STATIC", "自定义日志文件保存路径:", WS_CHILD,
            28, 56, 180, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(3, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_AUTOHSCROLL,
            28, 82, 316, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_LOGPATH, g_hInst, NULL));
        AddTabControl(3, CreateWindow("BUTTON", "浏览...", WS_CHILD | BS_PUSHBUTTON,
            352, 81, 80, 26, hwnd, (HMENU)(INT_PTR)IDC_BTN_BROWSE_LOG, g_hInst, NULL));
        AddTabControl(3, CreateWindow("BUTTON", "恢复默认", WS_CHILD | BS_PUSHBUTTON,
            440, 81, 84, 26, hwnd, (HMENU)(INT_PTR)IDC_BTN_DEFAULT_LOG, g_hInst, NULL));

        AddTabControl(3, CreateWindow("STATIC", "日志文件体积上限:", WS_CHILD,
            28, 124, 126, 22, hwnd, NULL, g_hInst, NULL));
        AddTabControl(3, CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD | ES_NUMBER,
            158, 120, 74, 24, hwnd, (HMENU)(INT_PTR)IDC_EDIT_MAXLOGKB, g_hInst, NULL));
        AddTabControl(3, CreateWindow("STATIC", "KB（超限自动归档为 .old，填 0 不限制）", WS_CHILD,
            238, 124, 290, 22, hwnd, NULL, g_hInst, NULL));

        AddTabControl(3, CreateWindow("STATIC", "快捷维护工具：", WS_CHILD,
            28, 166, 160, 20, hwnd, NULL, g_hInst, NULL), true);
        AddTabControl(3, CreateWindow("BUTTON", "打开日志所在目录", WS_CHILD | BS_PUSHBUTTON,
            28, 194, 156, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_OPEN_LOGDIR, g_hInst, NULL));
        AddTabControl(3, CreateWindow("BUTTON", "打开配置文件 (INI)", WS_CHILD | BS_PUSHBUTTON,
            198, 194, 156, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_OPEN_INI, g_hInst, NULL));
        AddTabControl(3, CreateWindow("BUTTON", "清空当前日志", WS_CHILD | BS_PUSHBUTTON,
            368, 194, 156, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_CLEAR_LOG_UI, g_hInst, NULL));

        AddTabControl(3, CreateWindow("BUTTON", "恢复全部默认设置", WS_CHILD | BS_PUSHBUTTON,
            28, 240, 156, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_RESET_ALL, g_hInst, NULL));

        std::string maintInfo = "配置文件位置：\r\n" + g_iniPath +
            "\r\n\r\n提示：修改日志路径并点击“保存设置”后，新产生的日志将写入目标路径；若目标目录无写入权限，请更换到有读写权限的文件夹。";
        AddTabControl(3, CreateWindowEx(WS_EX_STATICEDGE, "STATIC", maintInfo.c_str(),
            WS_CHILD, 28, 286, 496, 98, hwnd, NULL, g_hInst, NULL));

        // ==================== 底部常驻操作栏与实时状态栏 ====================
        ApplyFont(CreateWindow("BUTTON", "保存设置", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
            14, 414, 116, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_SAVE, g_hInst, NULL));
        ApplyFont(CreateWindow("BUTTON", "查看日志", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            142, 414, 116, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_OPENLOG, g_hInst, NULL));
        ApplyFont(CreateWindow("BUTTON", "隐藏窗口", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            432, 414, 116, 30, hwnd, (HMENU)(INT_PTR)IDC_BTN_CLOSEUI, g_hInst, NULL));

        CreateWindow("STATIC", "", WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ,
            12, 454, 536, 2, hwnd, NULL, g_hInst, NULL);

        ApplyFont(CreateWindowEx(WS_EX_STATICEDGE, "STATIC", "当前状态：正在初始化...",
            WS_CHILD | WS_VISIBLE,
            14, 464, 424, 52, hwnd, (HMENU)(INT_PTR)IDC_STC_STATUS, g_hInst, NULL));

        HWND hBtnRetry = CreateWindow("BUTTON", "重试", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            448, 472, 100, 36, hwnd, (HMENU)(INT_PTR)IDC_BTN_RETRY, g_hInst, NULL);
        ApplyFont(hBtnRetry, true);
        EnableWindow(hBtnRetry, FALSE); // 平时不可按

        // 自适应精确客户区大小 560 x 530
        RECT rc = { 0, 0, 560, 530 };
        AdjustWindowRectEx(&rc, GetWindowLong(hwnd, GWL_STYLE), FALSE, GetWindowLong(hwnd, GWL_EXSTYLE));
        SetWindowPos(hwnd, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER);

        LoadConfigToUI(hwnd);
        SwitchSettingsTab(0);
        break;
    }

    case WM_NOTIFY: {
        NMHDR* pnm = (NMHDR*)lParam;
        if (pnm && pnm->idFrom == IDC_TAB_MAIN && pnm->code == TCN_SELCHANGE) {
            int sel = (int)SendMessage(pnm->hwndFrom, TCM_GETCURSEL, 0, 0);
            SwitchSettingsTab(sel);
        }
        break;
    }

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDC_CHK_SHOWPASS) {
            bool show = (SendMessage(GetDlgItem(hwnd, IDC_CHK_SHOWPASS), BM_GETCHECK, 0, 0) == BST_CHECKED);
            HWND hPassEdit = GetDlgItem(hwnd, IDC_EDIT_WIFIPASS);
            SendMessage(hPassEdit, EM_SETPASSWORDCHAR, show ? 0 : (WPARAM)'*', 0);
            InvalidateRect(hPassEdit, NULL, TRUE);
        } else if (id == IDC_CHK_AGGRESSIVE || id == IDC_CHK_AGGR_DELAY) {
            UpdateAggressiveControlsState(hwnd);
        } else if (id == IDC_CHK_STOP_PROTECT || id == IDC_RAD_STOP_COOL || id == IDC_RAD_STOP_MANUAL) {
            UpdateStopProtectControlsState(hwnd);
        } else if (id == IDC_BTN_AUTODETECT) {
            std::string detected = DetectCurrentWiFiSSID();
            if (!detected.empty()) {
                SetWindowText(GetDlgItem(hwnd, IDC_EDIT_SSID), detected.c_str());
                SetWindowText(GetDlgItem(hwnd, IDC_EDIT_NETINFO),
                    ("已自动检测到当前连接的 WiFi：" + detected + "\r\n请点击下方“保存设置”生效。").c_str());
            } else {
                MessageBox(hwnd, "未检测到已连接的 WiFi，请先手动连接或直接输入名称。", "自动检测", MB_OK | MB_ICONWARNING);
            }
        } else if (id == IDC_BTN_RECONN_NOW || id == IDC_BTN_NETINFO || id == IDC_BTN_FLUSHDNS) {
            if (g_isNetActionBusy) break;
            g_isNetActionBusy = true;
            EnableWindow(GetDlgItem(hwnd, IDC_BTN_RECONN_NOW), FALSE);
            EnableWindow(GetDlgItem(hwnd, IDC_BTN_NETINFO), FALSE);
            EnableWindow(GetDlgItem(hwnd, IDC_BTN_FLUSHDNS), FALSE);
            SetWindowText(GetDlgItem(hwnd, IDC_EDIT_NETINFO), "正在执行操作，请稍候...");
            int act = (id == IDC_BTN_RECONN_NOW) ? 1 : (id == IDC_BTN_NETINFO ? 2 : 3);
            StartBackgroundThread(QuickNetActionThread, (LPVOID)(INT_PTR)act);
        } else if (id == IDC_BTN_PINGTEST) {
            if (g_isManualPinging) break;
            std::string host = TrimString(GetControlText(GetDlgItem(hwnd, IDC_EDIT_PINGHOST)));
            if (!IsValidHostInput(host)) {
                MessageBox(hwnd, "请输入有效的 IP 地址或域名（不能包含空格或特殊符号）。", "输入无效", MB_OK | MB_ICONWARNING);
                break;
            }
            g_isManualPinging = true;
            EnableWindow(GetDlgItem(hwnd, IDC_BTN_PINGTEST), FALSE);
            SetWindowText(GetDlgItem(hwnd, IDC_EDIT_PINGRESULT), ("正在 Ping " + host + "，请稍候...").c_str());

            char* hostArg = new char[host.size() + 1];
            strcpy(hostArg, host.c_str());
            StartBackgroundThread(ManualPingThread, hostArg);
        } else if (id == IDC_BTN_CFG_STARTUP) {
            HandleStartupMenuClick();
        } else if (id == IDC_BTN_BROWSE_LOG) {
            std::string curPath = TrimString(GetControlText(GetDlgItem(hwnd, IDC_EDIT_LOGPATH)));
            if (curPath.empty()) curPath = g_exeDir + "wifi_monitor.log";
            if (BrowseSaveLogFile(hwnd, curPath)) {
                SetWindowText(GetDlgItem(hwnd, IDC_EDIT_LOGPATH), curPath.c_str());
            }
        } else if (id == IDC_BTN_DEFAULT_LOG) {
            SetWindowText(GetDlgItem(hwnd, IDC_EDIT_LOGPATH), (g_exeDir + "wifi_monitor.log").c_str());
        } else if (id == IDC_BTN_OPEN_LOGDIR) {
            std::string dir = GetParentDirectory(GetEffectiveLogPath());
            ShellExecute(hwnd, "open", dir.c_str(), NULL, NULL, SW_SHOWNORMAL);
        } else if (id == IDC_BTN_OPEN_INI) {
            ShellExecute(hwnd, "open", g_iniPath.c_str(), NULL, NULL, SW_SHOWNORMAL);
        } else if (id == IDC_BTN_CLEAR_LOG_UI) {
            if (MessageBox(hwnd, "确定要清空当前日志文件吗？", "确认", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                std::string logPath = GetEffectiveLogPath();
                EnterCriticalSection(&g_csLog);
                std::ofstream out(logPath.c_str(), std::ios::trunc);
                out.close();
                LeaveCriticalSection(&g_csLog);
                WriteLog("日志已由用户清空。");
                if (g_hLogWnd && IsWindowVisible(g_hLogWnd)) RefreshLogContent();
                MessageBox(hwnd, "日志已清空！", "提示", MB_OK | MB_ICONINFORMATION);
            }
        } else if (id == IDC_BTN_RESET_ALL) {
            if (MessageBox(hwnd, "确定要将全部参数恢复为出厂默认设置吗？", "确认重置", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                AppConfig def = MakeDefaultConfig();
                SaveConfig(def);
                LoadConfigToUI(hwnd);
                WriteLog("用户将全部设置恢复为默认值。");
                MessageBox(hwnd, "已恢复默认设置并生效！", "提示", MB_OK | MB_ICONINFORMATION);
            }
        } else if (id == IDC_BTN_RETRY) {
            if (g_isStopped) {
                ResumeFromStoppedState(true);
                SyncStatusBarToUI(hwnd);
            }
        } else if (id == IDC_BTN_SAVE) {
            AppConfig newCfg;
            newCfg.ssid = TrimString(GetControlText(GetDlgItem(hwnd, IDC_EDIT_SSID)));
            newCfg.wifiPassword = GetControlText(GetDlgItem(hwnd, IDC_EDIT_WIFIPASS));
            newCfg.resetFailThreshold = atoi(GetControlText(GetDlgItem(hwnd, IDC_EDIT_RESETFAILS)).c_str());
            newCfg.flushDnsOnReconnect = (SendMessage(GetDlgItem(hwnd, IDC_CHK_FLUSHDNS), BM_GETCHECK, 0, 0) == BST_CHECKED);

            newCfg.pingHost = TrimString(GetControlText(GetDlgItem(hwnd, IDC_EDIT_PINGHOST)));
            newCfg.backupPingHost = TrimString(GetControlText(GetDlgItem(hwnd, IDC_EDIT_BACKUPPING)));
            newCfg.checkIntervalSec = atoi(GetControlText(GetDlgItem(hwnd, IDC_EDIT_INTERVAL)).c_str());
            newCfg.pingRetries = atoi(GetControlText(GetDlgItem(hwnd, IDC_EDIT_RETRIES)).c_str());
            newCfg.pingDelayMs = atoi(GetControlText(GetDlgItem(hwnd, IDC_EDIT_DELAY)).c_str());

            newCfg.stopProtectEnable = (SendMessage(GetDlgItem(hwnd, IDC_CHK_STOP_PROTECT), BM_GETCHECK, 0, 0) == BST_CHECKED);
            newCfg.stopFailLimit = atoi(GetControlText(GetDlgItem(hwnd, IDC_EDIT_STOP_LIMIT)).c_str());
            newCfg.stopActionMode = (SendMessage(GetDlgItem(hwnd, IDC_RAD_STOP_COOL), BM_GETCHECK, 0, 0) == BST_CHECKED)
                ? STOP_ACTION_COOLDOWN : STOP_ACTION_MANUAL;
            newCfg.stopCooldownSec = atoi(GetControlText(GetDlgItem(hwnd, IDC_EDIT_COOL_SEC)).c_str());

            newCfg.aggressiveMode = (SendMessage(GetDlgItem(hwnd, IDC_CHK_AGGRESSIVE), BM_GETCHECK, 0, 0) == BST_CHECKED);
            newCfg.aggressiveDelayEnable = (SendMessage(GetDlgItem(hwnd, IDC_CHK_AGGR_DELAY), BM_GETCHECK, 0, 0) == BST_CHECKED);
            newCfg.aggressiveDelaySec = atoi(GetControlText(GetDlgItem(hwnd, IDC_EDIT_AGGR_DELAY)).c_str());
            newCfg.enableBalloon = (SendMessage(GetDlgItem(hwnd, IDC_CHK_BALLOON), BM_GETCHECK, 0, 0) == BST_CHECKED);
            newCfg.pauseMonitor = (SendMessage(GetDlgItem(hwnd, IDC_CHK_PAUSE), BM_GETCHECK, 0, 0) == BST_CHECKED);

            newCfg.customLogPath = TrimString(GetControlText(GetDlgItem(hwnd, IDC_EDIT_LOGPATH)));
            if (newCfg.customLogPath == g_exeDir + "wifi_monitor.log") {
                newCfg.customLogPath = "";
            }
            newCfg.maxLogKB = atoi(GetControlText(GetDlgItem(hwnd, IDC_EDIT_MAXLOGKB)).c_str());

            // 表单合法性校验
            if (newCfg.ssid.empty()) {
                MessageBox(hwnd, "目标 WiFi 名称不能为空！", "输入错误", MB_OK | MB_ICONERROR);
                break;
            }
            if (!IsValidSsidInput(newCfg.ssid)) {
                MessageBox(hwnd, "目标 WiFi 名称包含不允许的特殊字符（如 & | ; < > \" ' % ^）或长度超限！", "输入错误", MB_OK | MB_ICONERROR);
                break;
            }
            if (newCfg.resetFailThreshold < 1 || newCfg.resetFailThreshold > 50) {
                MessageBox(hwnd, "密码重置连续失败次数请设置在 1 ~ 50 之间！", "输入错误", MB_OK | MB_ICONWARNING);
                break;
            }
            if (!IsValidHostInput(newCfg.pingHost)) {
                MessageBox(hwnd, "主 Ping 目标格式无效，请输入正确的 IP 或域名！", "输入错误", MB_OK | MB_ICONERROR);
                break;
            }
            if (!newCfg.backupPingHost.empty() && !IsValidHostInput(newCfg.backupPingHost)) {
                MessageBox(hwnd, "备用 Ping 目标格式无效（若不需要请留空）！", "输入错误", MB_OK | MB_ICONERROR);
                break;
            }
            if (newCfg.checkIntervalSec < 3 || newCfg.checkIntervalSec > 3600) {
                MessageBox(hwnd, "常规检测间隔请设置在 3 ~ 3600 秒之间！", "输入错误", MB_OK | MB_ICONWARNING);
                break;
            }
            if (newCfg.pingRetries < 0 || newCfg.pingRetries > 100) {
                MessageBox(hwnd, "Ping 重试次数请设置在 0 ~ 100 之间！", "输入错误", MB_OK | MB_ICONWARNING);
                break;
            }
            if (newCfg.pingDelayMs < 100 || newCfg.pingDelayMs > 60000) {
                MessageBox(hwnd, "Ping 重试延时请设置在 100 ~ 60000 毫秒之间！", "输入错误", MB_OK | MB_ICONWARNING);
                break;
            }
            if (newCfg.stopProtectEnable && (newCfg.stopFailLimit < 1 || newCfg.stopFailLimit > 100)) {
                MessageBox(hwnd, "停止重连的连续失败次数请设置在 1 ~ 100 之间！", "输入错误", MB_OK | MB_ICONWARNING);
                break;
            }
            if (newCfg.stopProtectEnable && newCfg.stopActionMode == STOP_ACTION_COOLDOWN &&
                (newCfg.stopCooldownSec < 5 || newCfg.stopCooldownSec > 86400)) {
                MessageBox(hwnd, "自动重试冷却时间请设置在 5 ~ 86400 秒之间！", "输入错误", MB_OK | MB_ICONWARNING);
                break;
            }
            if (newCfg.aggressiveMode && newCfg.aggressiveDelayEnable &&
                (newCfg.aggressiveDelaySec < 1 || newCfg.aggressiveDelaySec > 3600)) {
                MessageBox(hwnd, "激进模式延迟时间请设置在 1 ~ 3600 秒之间！", "输入错误", MB_OK | MB_ICONWARNING);
                break;
            }
            if (newCfg.maxLogKB < 0 || newCfg.maxLogKB > 102400) {
                MessageBox(hwnd, "日志体积上限请设置在 0 ~ 102400 KB 之间！", "输入错误", MB_OK | MB_ICONWARNING);
                break;
            }

            // 若自定义了日志路径，预测试一次写入权限
            if (!newCfg.customLogPath.empty()) {
                std::ofstream testOut(newCfg.customLogPath.c_str(), std::ios::app);
                if (!testOut.is_open()) {
                    MessageBox(hwnd, "无法写入所选日志路径，请确认目录存在且具有写入权限！", "路径无效", MB_OK | MB_ICONERROR);
                    break;
                }
                testOut.close();
            }

            SaveConfig(newCfg);
            if (!newCfg.stopProtectEnable && g_isStopped) {
                ResumeFromStoppedState(false);
            }
            if (newCfg.pauseMonitor) {
                UpdateStatusText("已暂停后台监控（可在“开机与通知”分栏或托盘菜单恢复）");
            }
            WriteLog("用户已保存新设置 -> WiFi:" + newCfg.ssid +
                ", Ping:" + newCfg.pingHost +
                ", 日志:" + GetEffectiveLogPath());
            MessageBox(hwnd, "设置已保存并立即生效！", "提示", MB_OK | MB_ICONINFORMATION);
        } else if (id == IDC_BTN_OPENLOG) {
            ShowLogWindow();
        } else if (id == IDC_BTN_CLOSEUI) {
            ShowWindow(hwnd, SW_HIDE);
        }
        break;
    }

    case WM_PING_DONE: {
        EnterCriticalSection(&g_csState);
        std::string res = g_manualPingOutput;
        LeaveCriticalSection(&g_csState);
        SetWindowText(GetDlgItem(hwnd, IDC_EDIT_PINGRESULT), res.c_str());
        EnableWindow(GetDlgItem(hwnd, IDC_BTN_PINGTEST), TRUE);
        break;
    }

    case WM_NETINFO_DONE: {
        EnterCriticalSection(&g_csState);
        std::string res = g_netInfoOutput;
        LeaveCriticalSection(&g_csState);
        SetWindowText(GetDlgItem(hwnd, IDC_EDIT_NETINFO), res.c_str());
        EnableWindow(GetDlgItem(hwnd, IDC_BTN_RECONN_NOW), TRUE);
        EnableWindow(GetDlgItem(hwnd, IDC_BTN_NETINFO), TRUE);
        EnableWindow(GetDlgItem(hwnd, IDC_BTN_FLUSHDNS), TRUE);
        break;
    }

    case WM_STATUS_UPDATE: {
        SyncStatusBarToUI(hwnd);
        break;
    }

    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return 0;

    default:
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    return 0;
}

void ShowSettingsWindow() {
    if (!g_hSettingsWnd) {
        g_hSettingsWnd = CreateWindowEx(0, "WiFiSettingsClass", "WiFi 自动重连监控 - 设置",
            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
            CW_USEDEFAULT, CW_USEDEFAULT, 580, 580,
            NULL, NULL, g_hInst, NULL);
    } else {
        LoadConfigToUI(g_hSettingsWnd);
    }
    ShowWindow(g_hSettingsWnd, SW_SHOW);
    SetForegroundWindow(g_hSettingsWnd);
}

// ==========================================
// 9. 隐藏托盘主窗口过程
// ==========================================
typedef BOOL (WINAPI *PFN_ChangeWindowMessageFilter)(UINT, DWORD);

void AllowUipiMessage(UINT msg) {
    if (msg == 0) return;
    HMODULE hUser32 = GetModuleHandle("user32.dll");
    if (!hUser32) return;
    PFN_ChangeWindowMessageFilter pfn =
        (PFN_ChangeWindowMessageFilter)GetProcAddress(hUser32, "ChangeWindowMessageFilter");
    if (pfn) {
        pfn(msg, 1 /* MSGFLT_ADD */);
    }
}

bool EnsureTrayIcon(bool forceReadd) {
    if (!g_hTrayWnd) return false;
    if (FindWindow("Shell_TrayWnd", NULL) == NULL) {
        g_trayIconAdded = false;
        return false;
    }

    AppConfig cfg = GetConfigSnapshot();
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(NOTIFYICONDATA);
    g_nid.hWnd = g_hTrayWnd;
    g_nid.uID = 100;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = g_hSmallIcon;
    std::string tip = cfg.ssid.empty()
        ? "WiFi自动重连监控 (未配置)"
        : ("WiFi自动重连监控 (" + cfg.ssid + ")");
    strncpy(g_nid.szTip, tip.c_str(), sizeof(g_nid.szTip) - 1);

    if (forceReadd) {
        Shell_NotifyIcon(NIM_DELETE, &g_nid);
    }

    BOOL ok = Shell_NotifyIcon(NIM_ADD, &g_nid);
    if (!ok && !forceReadd) {
        // 若图标已存在导致 NIM_ADD 失败，则尝试更新
        ok = Shell_NotifyIcon(NIM_MODIFY, &g_nid);
    }
    bool wasAdded = g_trayIconAdded;
    g_trayIconAdded = (ok == TRUE);
    if (g_trayIconAdded && !wasAdded) {
        WriteLog("系统托盘图标已注册。");
    }
    return g_trayIconAdded;
}

LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (g_wmTaskbarCreated != 0 && uMsg == g_wmTaskbarCreated) {
        g_trayIconAdded = false;
        EnsureTrayIcon(true);
        return 0;
    }

    if (g_wmShowSettings != 0 && uMsg == g_wmShowSettings &&
        wParam == SHOW_SETTINGS_MAGIC_W && lParam == SHOW_SETTINGS_MAGIC_L) {
        EnsureTrayIcon(true);
        ShowSettingsWindow();
        return 0;
    }

    switch (uMsg) {
    case WM_TIMER:
        if (wParam == TIMER_CHECK_ID && !g_isChecking && g_isRunning) {
            g_isChecking = true;
            StartBackgroundThread(CheckNetworkThread);
        } else if (wParam == TIMER_TICK_ID && g_isRunning) {
            // 若开机自启时任务栏尚未就绪导致托盘图标未注册，每秒自动重试直到成功
            if (!g_trayIconAdded) {
                EnsureTrayIcon(false);
            }
            // 每秒更新一次冷却倒计时
            if (g_isStopped && !g_isManualStop && g_cooldownRemainSec > 0) {
                g_cooldownRemainSec--;
                if (g_cooldownRemainSec <= 0) {
                    ResumeFromStoppedState(false);
                } else {
                    AppConfig cfg = GetConfigSnapshot();
                    std::ostringstream oss;
                    oss << "已停止（连续失败 " << cfg.stopFailLimit << " 次，剩余 " << g_cooldownRemainSec
                        << " 秒后自动重试，可点击“重试”立即恢复）";
                    UpdateStatusText(oss.str());
                }
            }
        }
        break;

    case WM_TRAYICON:
        if (lParam == WM_LBUTTONDBLCLK) {
            ShowSettingsWindow();
        } else if (lParam == WM_RBUTTONUP) {
            POINT pt;
            GetCursorPos(&pt);
            HMENU hMenu = CreatePopupMenu();

            StartupMode curStartup = GetCurrentStartupMode();
            UINT startupFlags = MF_STRING | (curStartup != STARTUP_NONE ? MF_CHECKED : MF_UNCHECKED);
            std::string startupLabel = "开机自启动";
            if (curStartup != STARTUP_NONE) {
                startupLabel += std::string(" (") + GetStartupModeName(curStartup) + ")";
            }

            AppConfig cfg = GetConfigSnapshot();
            UINT pauseFlags = MF_STRING | (cfg.pauseMonitor ? MF_CHECKED : MF_UNCHECKED);

            AppendMenu(hMenu, MF_STRING, ID_MENU_SETTINGS, "设置");
            AppendMenu(hMenu, MF_STRING, ID_MENU_VIEWLOG, "查看日志");
            AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenu(hMenu, pauseFlags, ID_MENU_PAUSE, "暂停后台监控");
            AppendMenu(hMenu, startupFlags, ID_MENU_STARTUP, startupLabel.c_str());
            AppendMenu(hMenu, MF_SEPARATOR, 0, NULL);
            AppendMenu(hMenu, MF_STRING, ID_MENU_EXIT, "退出");

            SetForegroundWindow(hwnd);
            int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, NULL);
            DestroyMenu(hMenu);

            if (cmd == ID_MENU_SETTINGS) {
                ShowSettingsWindow();
            } else if (cmd == ID_MENU_VIEWLOG) {
                ShowLogWindow();
            } else if (cmd == ID_MENU_PAUSE) {
                cfg.pauseMonitor = !cfg.pauseMonitor;
                SaveConfig(cfg);
                WriteLog(cfg.pauseMonitor ? "用户从托盘暂停了后台监控。" : "用户从托盘恢复了后台监控。");
                if (cfg.pauseMonitor) {
                    UpdateStatusText("已暂停后台监控（可在“开机与通知”分栏或托盘菜单恢复）");
                } else {
                    UpdateStatusText("已恢复监控，正在检测网络...");
                    PostMessage(hwnd, WM_TIMER, TIMER_CHECK_ID, 0);
                }
                if (g_hSettingsWnd && IsWindowVisible(g_hSettingsWnd)) {
                    LoadConfigToUI(g_hSettingsWnd);
                }
            } else if (cmd == ID_MENU_STARTUP) {
                HandleStartupMenuClick();
            } else if (cmd == ID_MENU_EXIT) {
                g_isRunning = false;
                if (g_hStartupWnd) DestroyWindow(g_hStartupWnd);
                if (g_hSettingsWnd) DestroyWindow(g_hSettingsWnd);
                if (g_hLogWnd) DestroyWindow(g_hLogWnd);
                Shell_NotifyIcon(NIM_DELETE, &g_nid);
                PostQuitMessage(0);
            }
        }
        break;

    case WM_DESTROY:
        g_isRunning = false;
        Shell_NotifyIcon(NIM_DELETE, &g_nid);
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
    return 0;
}

// ==========================================
// 10. Windows 服务运行模式 (--service)
// ==========================================
void WINAPI ServiceCtrlHandler(DWORD ctrlCode) {
    if (ctrlCode == SERVICE_CONTROL_STOP || ctrlCode == SERVICE_CONTROL_SHUTDOWN) {
        g_svcStatus.dwCurrentState = SERVICE_STOP_PENDING;
        SetServiceStatus(g_svcStatusHandle, &g_svcStatus);
        g_isRunning = false;
        if (g_hServiceStopEvent) SetEvent(g_hServiceStopEvent);
    }
}

void WINAPI ServiceMain(DWORD argc, LPTSTR* argv) {
    g_svcStatusHandle = RegisterServiceCtrlHandler(SVC_NAME, ServiceCtrlHandler);
    if (!g_svcStatusHandle) return;

    ZeroMemory(&g_svcStatus, sizeof(g_svcStatus));
    g_svcStatus.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    g_svcStatus.dwControlsAccepted = SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN;
    g_svcStatus.dwCurrentState = SERVICE_RUNNING;
    SetServiceStatus(g_svcStatusHandle, &g_svcStatus);

    g_hServiceStopEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    LoadConfig();
    WriteLog("=========================================");
    WriteLog("WiFi 自动重连监控已以 [Windows 服务] 模式启动 (目标: " + g_config.ssid + ")");

    while (g_isRunning) {
        LoadConfig();
        AppConfig cfg = GetConfigSnapshot();

        if (g_isStopped && !g_isManualStop && g_cooldownRemainSec > 0) {
            SleepInterruptible((DWORD)g_cooldownRemainSec * 1000);
            if (!g_isRunning) break;
            ResumeFromStoppedState(false);
        }

        RunNetworkCheckCycle();
        if (!g_isRunning) break;
        if (WaitForSingleObject(g_hServiceStopEvent, (DWORD)cfg.checkIntervalSec * 1000) == WAIT_OBJECT_0) {
            break;
        }
    }

    WriteLog("--- Windows 服务已停止 ---");
    if (g_hServiceStopEvent) CloseHandle(g_hServiceStopEvent);

    g_svcStatus.dwCurrentState = SERVICE_STOPPED;
    SetServiceStatus(g_svcStatusHandle, &g_svcStatus);
}

void RunAsWindowsService() {
    char svcNameBuf[64];
    strcpy(svcNameBuf, SVC_NAME);
    SERVICE_TABLE_ENTRY serviceTable[] = {
        { svcNameBuf, (LPSERVICE_MAIN_FUNCTION)ServiceMain },
        { NULL, NULL }
    };
    StartServiceCtrlDispatcher(serviceTable);
}

// ==========================================
// 11. 程序入口
// ==========================================
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    g_hInst = hInstance;
    InitializeCriticalSection(&g_csConfig);
    InitializeCriticalSection(&g_csLog);
    InitializeCriticalSection(&g_csState);

    g_exeDir = GetExeDirectory();
    g_iniPath = g_exeDir + "wifi_config.ini";

    if (lpCmdLine && strstr(lpCmdLine, "--service") != NULL) {
        RunAsWindowsService();
        DeleteCriticalSection(&g_csConfig);
        DeleteCriticalSection(&g_csLog);
        DeleteCriticalSection(&g_csState);
        return 0;
    }

    if (!IsAdmin()) {
        RunAsAdmin();
    }

    g_wmShowSettings = RegisterWindowMessage("WiFiAutoReconnectMonitor_ShowSettings_v1");

    HANDLE hSingleMutex = CreateMutex(NULL, FALSE, "Local\\WiFiAutoReconnectMonitor_SingleInstance");
    if (hSingleMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND hExisting = FindWindow("WiFiMonitorTrayClass", "WiFiMonitor");
        if (hExisting && g_wmShowSettings != 0) {
            PostMessage(hExisting, g_wmShowSettings, SHOW_SETTINGS_MAGIC_W, SHOW_SETTINGS_MAGIC_L);
        } else {
            MessageBox(NULL, "WiFi 自动重连监控程序已在后台运行，请查看系统托盘图标。", "提示", MB_OK | MB_ICONINFORMATION);
        }
        CloseHandle(hSingleMutex);
        DeleteCriticalSection(&g_csConfig);
        DeleteCriticalSection(&g_csLog);
        DeleteCriticalSection(&g_csState);
        return 0;
    }

    InitCommonControlsDynamic();
    LoadConfig();

    WriteLog("=========================================");
    WriteLog("WiFi 自动重连监控程序已启动 (目标: " + g_config.ssid + ", Ping: " + g_config.pingHost + ")");

    // 加载项目属性中嵌入的图标资源 ("A")
    g_hBigIcon = (HICON)LoadImage(hInstance, "A", IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR | LR_SHARED);
    g_hSmallIcon = (HICON)LoadImage(hInstance, "A", IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED);
    if (!g_hBigIcon) g_hBigIcon = LoadIcon(NULL, IDI_APPLICATION);
    if (!g_hSmallIcon) g_hSmallIcon = g_hBigIcon;

    g_hFont = CreateFont(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Microsoft YaHei");
    g_hBoldFont = CreateFont(-14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, "Microsoft YaHei");

    WNDCLASS wcTray = { 0 };
    wcTray.lpfnWndProc = TrayWndProc;
    wcTray.hInstance = hInstance;
    wcTray.lpszClassName = "WiFiMonitorTrayClass";
    RegisterClass(&wcTray);

    WNDCLASSEX wcSettings = { 0 };
    wcSettings.cbSize = sizeof(WNDCLASSEX);
    wcSettings.lpfnWndProc = SettingsWndProc;
    wcSettings.hInstance = hInstance;
    wcSettings.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcSettings.hIcon = g_hBigIcon;
    wcSettings.hIconSm = g_hSmallIcon;
    wcSettings.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wcSettings.lpszClassName = "WiFiSettingsClass";
    RegisterClassEx(&wcSettings);

    WNDCLASSEX wcLog = { 0 };
    wcLog.cbSize = sizeof(WNDCLASSEX);
    wcLog.lpfnWndProc = LogWndProc;
    wcLog.hInstance = hInstance;
    wcLog.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcLog.hIcon = g_hBigIcon;
    wcLog.hIconSm = g_hSmallIcon;
    wcLog.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wcLog.lpszClassName = "WiFiLogClass";
    RegisterClassEx(&wcLog);

    WNDCLASSEX wcStartup = { 0 };
    wcStartup.cbSize = sizeof(WNDCLASSEX);
    wcStartup.lpfnWndProc = StartupModeWndProc;
    wcStartup.hInstance = hInstance;
    wcStartup.hCursor = LoadCursor(NULL, IDC_ARROW);
    wcStartup.hIcon = g_hBigIcon;
    wcStartup.hIconSm = g_hSmallIcon;
    wcStartup.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wcStartup.lpszClassName = "WiFiStartupModeClass";
    RegisterClassEx(&wcStartup);

    // 注册任务栏创建/重建广播消息并放行 UIPI（管理员权限进程接收 explorer.exe 广播所需）
    g_wmTaskbarCreated = RegisterWindowMessage("TaskbarCreated");
    AllowUipiMessage(g_wmTaskbarCreated);

    // 必须使用隐藏顶层窗口而非 HWND_MESSAGE，才能收到 TaskbarCreated 广播和 FindWindow 唤醒
    g_hTrayWnd = CreateWindowEx(WS_EX_TOOLWINDOW, "WiFiMonitorTrayClass", "WiFiMonitor",
        WS_OVERLAPPED, 0, 0, 0, 0, NULL, NULL, hInstance, NULL);

    if (!EnsureTrayIcon(false)) {
        WriteLog("当前任务栏尚未就绪，将等待任务栏启动后自动注册托盘图标。");
    }

    SetTimer(g_hTrayWnd, TIMER_CHECK_ID, (UINT)(g_config.checkIntervalSec * 1000), NULL);
    SetTimer(g_hTrayWnd, TIMER_TICK_ID, 1000, NULL);
    SendMessage(g_hTrayWnd, WM_TIMER, TIMER_CHECK_ID, 0);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    WriteLog("--- 程序已退出 ---");
    if (hSingleMutex) CloseHandle(hSingleMutex);
    if (g_hFont) DeleteObject(g_hFont);
    if (g_hBoldFont) DeleteObject(g_hBoldFont);
    DeleteCriticalSection(&g_csConfig);
    DeleteCriticalSection(&g_csLog);
    DeleteCriticalSection(&g_csState);
    return 0;
}
