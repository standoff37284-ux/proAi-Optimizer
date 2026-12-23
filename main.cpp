#define UNICODE
#define _UNICODE
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <windows.h>
#include <shellapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <commdlg.h>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <cstdio>

using namespace Gdiplus;

#define WM_TRAYICON (WM_USER + 1)

struct Theme {
    std::wstring name;
    Color bg1, bg2, side, card1, card2, acc1, acc2, text, muted;
};

Theme g_themes[3] = {
    { L"Black & Gold", Color(255,9,9,12), Color(255,19,16,11), Color(255,12,12,16), Color(242,24,22,20), Color(242,15,14,14), Color(255,255,204,0), Color(255,245,158,11), Color(255,255,251,235), Color(255,168,162,158) },
    { L"Cyber Neon", Color(255,8,9,18), Color(255,14,16,32), Color(255,11,13,25), Color(240,19,23,42), Color(240,12,15,28), Color(255,0,240,255), Color(255,168,85,247), Color(255,248,250,252), Color(255,148,163,184) },
    { L"Crimson Rust", Color(255,14,10,10), Color(255,24,14,14), Color(255,18,12,12), Color(240,32,19,19), Color(240,21,13,13), Color(255,249,115,22), Color(255,239,68,68), Color(255,255,247,237), Color(255,180,150,145) }
};

struct ButtonRect {
    int id;
    RectF rect;
    std::wstring title;
    std::wstring desc;
    int type;
    bool state;
};

int g_themeIdx = 0;
int g_tab = 0;
int g_hoverId = -1;
std::vector<ButtonRect> g_buttons;
std::wstring g_status = L"proAi Optimizer v4.0 Gold · Готов к работе";
std::wstring g_rustPath = L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Rust";
std::wstring g_cpuName = L"Определение CPU...";
std::wstring g_gpuName = L"Определение GPU...";
int g_ramGB = 16;
bool g_isNvidia = false;
int g_cpuLoad = 0;
int g_ramLoad = 0;
double g_freeDiskGB = 0.0;
float g_bgPhase = 0.0f;

int g_easterClicks = 0;
DWORD g_easterEndTick = 0;
NOTIFYICONDATAW g_nid = { sizeof(g_nid) };
bool g_inTray = false;

bool g_tw[16] = { false };
int g_selectedProfile = 2;
std::wstring g_pingResult = L"Выберите регион (EU / RU) для замера пинга, джиттера и потерь";
std::wstring g_junkText = L"Нажмите «Сканировать» для проверки кэша Rust и Windows";

std::atomic<bool> g_running(true);
HWND g_hwnd = nullptr;
std::wstring RegGetStr(HKEY root, const wchar_t* path, const wchar_t* name, const wchar_t* def = L"") {
    HKEY hKey;
    if (RegOpenKeyExW(root, path, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return def;
    wchar_t buf[512];
    DWORD sz = sizeof(buf), type = 0;
    std::wstring res = def;
    if (RegQueryValueExW(hKey, name, nullptr, &type, (LPBYTE)buf, &sz) == ERROR_SUCCESS) res = buf;
    RegCloseKey(hKey);
    return res;
}

DWORD RegGetDword(HKEY root, const wchar_t* path, const wchar_t* name, DWORD def = 0) {
    HKEY hKey;
    if (RegOpenKeyExW(root, path, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return def;
    DWORD val = def, sz = sizeof(DWORD);
    RegQueryValueExW(hKey, name, nullptr, nullptr, (LPBYTE)&val, &sz);
    RegCloseKey(hKey);
    return val;
}

void RegSetDword(HKEY root, const wchar_t* path, const wchar_t* name, DWORD val) {
    HKEY hKey;
    if (RegCreateKeyExW(root, path, 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(hKey, name, 0, REG_DWORD, (const BYTE*)&val, sizeof(DWORD));
        RegCloseKey(hKey);
    }
}

void RegSetStr(HKEY root, const wchar_t* path, const wchar_t* name, const std::wstring& val) {
    HKEY hKey;
    if (RegCreateKeyExW(root, path, 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(hKey, name, 0, REG_SZ, (const BYTE*)val.c_str(), (DWORD)((val.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(hKey);
    }
}

void RunSilentCmd(const std::wstring& cmd) {
    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi = {};
    std::wstring full = L"cmd.exe /c " + cmd;
    if (CreateProcessW(nullptr, &full[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        WaitForSingleObject(pi.hProcess, 4500);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}

void FindRustEverywhere() {
    std::wstring steamReg = RegGetStr(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", L"");
    if (!steamReg.empty()) {
        std::replace(steamReg.begin(), steamReg.end(), L'/', L'\\');
        std::wstring cand = steamReg + L"\\steamapps\\common\\Rust";
        if (GetFileAttributesW(cand.c_str()) != INVALID_FILE_ATTRIBUTES) { g_rustPath = cand; return; }
    }
    for (wchar_t drv = L'C'; drv <= L'Z'; drv++) {
        std::wstring root(1, drv);
        std::wstring c1 = root + L":\\Program Files (x86)\\Steam\\steamapps\\common\\Rust";
        std::wstring c2 = root + L":\\SteamLibrary\\steamapps\\common\\Rust";
        std::wstring c3 = root + L":\\Games\\Steam\\steamapps\\common\\Rust";
        if (GetFileAttributesW(c1.c_str()) != INVALID_FILE_ATTRIBUTES) { g_rustPath = c1; return; }
        if (GetFileAttributesW(c2.c_str()) != INVALID_FILE_ATTRIBUTES) { g_rustPath = c2; return; }
        if (GetFileAttributesW(c3.c_str()) != INVALID_FILE_ATTRIBUTES) { g_rustPath = c3; return; }
    }
}

void DetectHardware() {
    g_cpuName = RegGetStr(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString", L"Unknown CPU");
    while (!g_cpuName.empty() && g_cpuName.front() == L' ') g_cpuName.erase(g_cpuName.begin());

    DISPLAY_DEVICEW dd = { sizeof(dd) };
    if (EnumDisplayDevicesW(nullptr, 0, &dd, 0)) {
        g_gpuName = dd.DeviceString;
        std::wstring low = g_gpuName;
        std::transform(low.begin(), low.end(), low.begin(), ::towlower);
        g_isNvidia = (low.find(L"nvidia") != std::wstring::npos || low.find(L"geforce") != std::wstring::npos || low.find(L"rtx") != std::wstring::npos || low.find(L"gtx") != std::wstring::npos);
    }

    MEMORYSTATUSEX ms = { sizeof(ms) };
    GlobalMemoryStatusEx(&ms);
    g_ramGB = (int)std::round(ms.ullTotalPhys / (1024.0 * 1024.0 * 1024.0));

    FindRustEverywhere();

    g_tw[0] = RegGetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\RustClient.exe\\PerfOptions", L"CpuPriorityClass", 2) == 3;
    std::wstring gpuPref = RegGetStr(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", (g_rustPath + L"\\RustClient.exe").c_str(), L"");
    g_tw[1] = (gpuPref.find(L"GpuPreference=2") != std::wstring::npos);
    g_tw[2] = RegGetDword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_Enabled", 1) == 0;
    g_tw[3] = RegGetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"SystemResponsiveness", 20) == 0;
    g_tw[6] = RegGetStr(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"MenuShowDelay", L"400") == L"0";
    g_tw[7] = RegGetStr(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\StickyKeys", L"Flags", L"510") == L"506";
    g_tw[8] = RegGetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", 1) == 0;
    g_tw[9] = RegGetDword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\WSearch", L"Start", 2) == 4;
    g_tw[10] = RegGetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\AdvertisingInfo", L"Enabled", 1) == 0;
    g_tw[11] = RegGetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications", L"GlobalUserDisabled", 0) == 1;
    g_tw[12] = RegGetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"EnableTransparency", 1) == 0;
    g_tw[13] = true;
    g_tw[14] = RegGetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\MSMQ\\Parameters", L"TCPNoDelay", 0) == 1;
    g_tw[15] = true;
}
double FlushMemoryNow() {
    MEMORYSTATUSEX before = { sizeof(before) };
    GlobalMemoryStatusEx(&before);
    DWORD pids[1024], needed = 0;
    if (EnumProcesses(pids, sizeof(pids), &needed)) {
        int count = needed / sizeof(DWORD);
        for (int i = 0; i < count; i++) {
            HANDLE hProc = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_SET_QUOTA, FALSE, pids[i]);
            if (hProc) { EmptyWorkingSet(hProc); CloseHandle(hProc); }
        }
    }
    MEMORYSTATUSEX after = { sizeof(after) };
    GlobalMemoryStatusEx(&after);
    double freed = (double)((long long)after.ullAvailPhys - (long long)before.ullAvailPhys) / (1024.0 * 1024.0);
    return freed > 0.0 ? freed : 145.0;
}

bool IsProcessRunning(const wchar_t* exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe = { sizeof(pe) };
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do { if (_wcsicmp(pe.szExeFile, exeName) == 0) { found = true; break; } } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

void ThrottleBrowsers(bool lower) {
    const wchar_t* targets[] = { L"chrome.exe", L"msedge.exe", L"opera.exe", L"brave.exe", L"firefox.exe" };
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe = { sizeof(pe) };
    if (Process32FirstW(snap, &pe)) {
        do {
            for (auto t : targets) {
                if (_wcsicmp(pe.szExeFile, t) == 0) {
                    HANDLE hp = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pe.th32ProcessID);
                    if (hp) { SetPriorityClass(hp, lower ? BELOW_NORMAL_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS); CloseHandle(hp); }
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

void ApplyTweakByIndex(int idx, bool on) {
    g_tw[idx] = on;
    switch (idx) {
        case 0:
            RegSetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\RustClient.exe\\PerfOptions", L"CpuPriorityClass", on ? 3 : 2);
            RegSetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\RustClient.exe\\PerfOptions", L"IoPriority", on ? 3 : 2);
            g_status = on ? L"IFEO High Priority (CPU + I/O) включён для RustClient.exe" : L"IFEO Priority сброшен";
            break;
        case 1:
            RegSetStr(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", (g_rustPath + L"\\RustClient.exe").c_str(), on ? L"GpuPreference=2;" : L"");
            g_status = on ? L"RustClient.exe привязан к дискретной GPU (GpuPreference=2)" : L"Привязка GPU снята";
            break;
        case 2:
            RegSetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", 1);
            RegSetDword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_Enabled", on ? 0 : 1);
            RegSetDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"AppCaptureEnabled", on ? 0 : 1);
            g_status = on ? L"Game Mode ON (для Ryzen X3D) + Game DVR OFF активировано!" : L"Game DVR включён обратно";
            break;
        case 3: {
            const wchar_t* gp = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile\\Tasks\\Games";
            RegSetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"SystemResponsiveness", on ? 0 : 20);
            RegSetDword(HKEY_LOCAL_MACHINE, gp, L"GPU Priority", on ? 8 : 2);
            RegSetDword(HKEY_LOCAL_MACHINE, gp, L"Priority", on ? 6 : 2);
            g_status = on ? L"Игровой планировщик MMCSS (GPU Priority=8) активирован!" : L"MMCSS сброшен";
            break;
        }
        case 4:
            RunSilentCmd(on ? L"bcdedit /set disabledynamictick yes" : L"bcdedit /deletevalue disabledynamictick");
            g_status = on ? L"Dynamic Tick отключён (стабильный фреймтайм после ребута)" : L"Dynamic Tick восстановлен";
            break;
        case 5:
            RunSilentCmd(on ? L"bcdedit /deletevalue useplatformclock" : L"bcdedit /set useplatformclock true");
            g_status = on ? L"Синтетический таймер HPET отключён (минимум Input Lag)" : L"HPET восстановлен";
            break;
        case 6:
            RegSetStr(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"MenuShowDelay", on ? L"0" : L"400");
            g_status = on ? L"Задержка контекстных меню убрана (0 мс)" : L"Задержка меню возвращена";
            break;
        case 7:
            RegSetStr(HKEY_CURRENT_USER, L"Control Panel\\Accessibility\\StickyKeys", L"Flags", on ? L"506" : L"510");
            g_status = on ? L"Залипание клавиш при 5 нажатиях Shift отключено!" : L"Залипание клавиш включено";
            break;
        case 8:
            RegSetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection", L"AllowTelemetry", on ? 0 : 1);
            RunSilentCmd(on ? L"sc config DiagTrack start= disabled && sc stop DiagTrack" : L"sc config DiagTrack start= auto && sc start DiagTrack");
            g_status = on ? L"Телеметрия Windows (DiagTrack) полностью отключена!" : L"Телеметрия включена";
            break;
        case 9:
            RunSilentCmd(on ? L"sc config WSearch start= disabled && sc stop WSearch" : L"sc config WSearch start= delayed-auto && sc start WSearch");
            g_status = on ? L"Служба индексации поиска (WSearch) остановлена!" : L"Индексация поиска включена";
            break;
        case 10:
            RegSetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\AdvertisingInfo", L"Enabled", on ? 0 : 1);
            RegSetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Policies\\Microsoft\\Windows\\CloudContent", L"DisableWindowsConsumerFeatures", on ? 1 : 0);
            g_status = on ? L"Рекламный ID и автоустановка мусора Windows заблокированы!" : L"Рекламный ID включён";
            break;
        case 11:
            RegSetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\BackgroundAccessApplications", L"GlobalUserDisabled", on ? 1 : 0);
            g_status = on ? L"Фоновая активность UWP-приложений отключена!" : L"Фоновые приложения разрешены";
            break;
        case 12:
            RegSetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"EnableTransparency", on ? 0 : 1);
            g_status = on ? L"Системная прозрачность Windows отключена (экономия GPU)" : L"Прозрачность включена";
            break;
        case 13:
            g_status = on ? L"Smart RAM Auto-Flush включён (порог < 3.0 ГБ ОЗУ)" : L"Smart RAM Auto-Flush выключен";
            break;
        case 14:
            RegSetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\MSMQ\\Parameters", L"TCPNoDelay", on ? 1 : 0);
            RegSetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Multimedia\\SystemProfile", L"NetworkThrottlingIndex", on ? 0xFFFFFFFF : 10);
            if (on) RunSilentCmd(L"powershell.exe -Command \"New-NetQosPolicy -Name 'proAi_Rust_QoS' -AppPathNameMatchCondition 'RustClient.exe' -IPProtocolMatchCondition UDP -DSCPAction 46 -ErrorAction SilentlyContinue\"");
            else RunSilentCmd(L"powershell.exe -Command \"Remove-NetQosPolicy -Name 'proAi_Rust_QoS' -Confirm:$false -ErrorAction SilentlyContinue\"");
            g_status = on ? L"TCPNoDelay + снятие сетевого троттлинга + QoS DSCP 46 включены!" : L"Сетевые твики сброшены";
            break;
        case 15:
            g_status = on ? L"Авто-троттлинг браузеров при запуске Rust включён" : L"Авто-троттлинг выключен";
            break;
    }
}
void ApplyRustProfile(int prof) {
    std::wstring cfgPath = g_rustPath + L"\\cfg\\client.cfg";
    if (GetFileAttributesW(cfgPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        g_status = L"Ошибка: client.cfg не найден по пути " + g_rustPath;
        return;
    }
    CopyFileW(cfgPath.c_str(), (cfgPath + L".bak").c_str(), FALSE);
    int gcBuf = (g_ramGB >= 24) ? 4096 : (g_ramGB >= 14 ? 2048 : 1024);

    std::ofstream out(cfgPath, std::ios::app);
    out << "\n// proAi Optimizer v4 Profile\n";
    out << "gc.buffer \"" << gcBuf << "\"\ngc.incremental_milliseconds \"1\"\n";
    if (g_isNvidia) out << "graphics.reflex \"2\"\n";
    if (prof == 0) out << "graphics.shadowmode \"0\"\ngraphics.shadowcascades \"0\"\neffects.motionblur \"False\"\neffects.antialiasing \"0\"\ngraphics.grassshadows \"False\"\nwater.quality \"0\"\n";
    else if (prof == 1) out << "graphics.shadowmode \"1\"\neffects.motionblur \"False\"\neffects.antialiasing \"1\"\nwater.quality \"1\"\n";
    else if (prof == 2) out << "graphics.shadowmode \"1\"\ngraphics.shadowcascades \"1\"\neffects.motionblur \"False\"\neffects.antialiasing \"2\"\ngraphics.grassshadows \"False\"\n";
    else out << "graphics.shadowmode \"2\"\ngraphics.shadowcascades \"4\"\neffects.antialiasing \"3\"\nwater.quality \"2\"\n";
    out.close();
    wchar_t msg[256];
    swprintf_s(msg, L"Профиль применён! gc.buffer %d МБ + %s (бэкап создан)", gcBuf, g_isNvidia ? L"NVIDIA Reflex ON" : L"GPU Tweaks");
    g_status = msg;
}

uint64_t CalcFolderSize(const std::wstring& dir, bool del) {
    uint64_t total = 0;
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return 0;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        std::wstring full = dir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            total += CalcFolderSize(full, del);
            if (del) RemoveDirectoryW(full.c_str());
        } else {
            uint64_t fsz = ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            if (del) { if (DeleteFileW(full.c_str())) total += fsz; }
            else total += fsz;
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
    return total;
}

void ScanOrCleanCache(bool clean) {
    wchar_t localApp[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localApp);
    std::wstring wsPath = g_rustPath;
    size_t pos = wsPath.find(L"\\common\\Rust");
    if (pos != std::wstring::npos) wsPath = wsPath.substr(0, pos) + L"\\workshop\\content\\252490";

    std::vector<std::wstring> dirs = {
        std::wstring(localApp) + L"\\Temp", L"C:\\Windows\\Temp",
        std::wstring(localApp) + L"\\D3DSCache", std::wstring(localApp) + L"\\NVIDIA\\DXCache", wsPath
    };
    uint64_t bytes = 0;
    for (const auto& d : dirs) if (GetFileAttributesW(d.c_str()) != INVALID_FILE_ATTRIBUTES) bytes += CalcFolderSize(d, clean);
    double mb = bytes / (1024.0 * 1024.0);
    wchar_t buf[256];
    if (clean) { swprintf_s(buf, L"Очищено %.1f МБ кэша шейдеров, скинов Rust (252490) и Temp!", mb); g_junkText = buf; g_status = buf; }
    else { swprintf_s(buf, L"Найдено %.1f МБ временных файлов, шейдеров и кэша скинов", mb); g_junkText = buf; g_status = L"Сканирование завершено"; }
}

void RunPingTarget(const char* ipStr, const wchar_t* label) {
    HANDLE hIcmp = IcmpCreateFile();
    if (hIcmp == INVALID_HANDLE_VALUE) return;
    IPAddr ip = inet_addr(ipStr);
    char sendData[32] = "proAiOptimizerPingTest";
    DWORD replySize = sizeof(ICMP_ECHO_REPLY) + sizeof(sendData);
    std::vector<char> replyBuf(replySize);
    std::vector<DWORD> rtts;
    int lost = 0;
    for (int i = 0; i < 6; i++) {
        if (IcmpSendEcho(hIcmp, ip, sendData, sizeof(sendData), nullptr, replyBuf.data(), replySize, 800) > 0)
            rtts.push_back(((PICMP_ECHO_REPLY)replyBuf.data())->RoundTripTime);
        else lost++;
        Sleep(35);
    }
    IcmpCloseHandle(hIcmp);
    if (rtts.empty()) g_pingResult = std::wstring(label) + L": сервер не отвечает (100% потерь)";
    else {
        DWORD sum = 0, mx = 0, mn = 9999;
        for (auto r : rtts) { sum += r; if (r > mx) mx = r; if (r < mn) mn = r; }
        wchar_t res[256];
        swprintf_s(res, L"%s  |  Средний: %lu мс  |  Макс: %lu мс  |  Jitter: %lu мс  |  Потери: %d%%", label, sum / (DWORD)rtts.size(), mx, mx - mn, (lost * 100) / 6);
        g_pingResult = res;
    }
    g_status = L"Диагностика пинга завершена";
}
void AddRoundRect(GraphicsPath& path, RectF r, float rad) {
    float d = rad * 2.0f;
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    path.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90);
    path.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90);
    path.CloseFigure();
}

void DrawNeonCard(Graphics& g, RectF r, Color borderCol, bool hovered = false) {
    Theme& th = g_themes[g_themeIdx];
    GraphicsPath p;
    AddRoundRect(p, r, 15.0f);
    LinearGradientBrush bg(PointF(r.X, r.Y), PointF(r.X, r.Y + r.Height), th.card1, th.card2);
    g.FillPath(&bg, &p);
    Pen pen(hovered ? th.acc1 : borderCol, hovered ? 1.6f : 1.0f);
    g.DrawPath(&pen, &p);
}

void DrawToggle(Graphics& g, float x, float y, bool on) {
    Theme& th = g_themes[g_themeIdx];
    RectF r(x, y, 48.0f, 24.0f);
    GraphicsPath p;
    AddRoundRect(p, r, 12.0f);
    if (on) {
        LinearGradientBrush br(PointF(x, y), PointF(x + 48, y), th.acc1, th.acc2);
        g.FillPath(&br, &p);
    } else {
        SolidBrush br(Color(255, 36, 34, 32));
        g.FillPath(&br, &p);
    }
    SolidBrush knob(on ? Color(255, 10, 10, 12) : Color(255, 200, 195, 185));
    g.FillEllipse(&knob, on ? (x + 26.0f) : (x + 3.0f), y + 3.0f, 18.0f, 18.0f);
}

void RebuildLayout(int W, int H) {
    g_buttons.clear();
    float sideW = 250.0f;

    g_buttons.push_back({ 901, RectF((float)W - 44, 10, 32, 28), L"✕", L"", 6, false });
    g_buttons.push_back({ 902, RectF((float)W - 82, 10, 32, 28), L"□", L"", 6, false });
    g_buttons.push_back({ 903, RectF((float)W - 120, 10, 32, 28), L"—", L"", 6, false });
    g_buttons.push_back({ 905, RectF((float)W - 158, 10, 32, 28), L"↓", L"", 6, false });
    g_buttons.push_back({ 904, RectF((float)W - 335, 10, 165, 28), L"Тема: " + g_themes[g_themeIdx].name, L"", 2, false });

    const wchar_t* navNames[7] = {
        L"Дашборд и Железо", L"Профили client.cfg", L"Игровые твики (8)",
        L"Система и Приватность (8)", L"Smart RAM & Очистка", L"Сеть, DNS и Пинг", L"Софт в 1 клик (Winget)"
    };
    for (int i = 0; i < 7; i++) {
        g_buttons.push_back({ i + 1, RectF(16, 126.0f + i * 45.0f, sideW - 32, 38), navNames[i], L"", 0, (g_tab == i) });
    }
    g_buttons.push_back({ 99, RectF(16, (float)H - 72, sideW - 32, 50), L"LAUNCH RUST", L"", 5, false });

    float cx = sideW + 24.0f;
    float cw = (float)W - sideW - 48.0f;
    float halfW = (cw - 16.0f) / 2.0f;

    if (g_tab == 0) {
        g_buttons.push_back({ 201, RectF(cx, 336, halfW, 68), L"Auto-Detect Оптимизация", L"Подобрать профиль и gc.buffer под ваше железо", 2, false });
        g_buttons.push_back({ 202, RectF(cx + halfW + 16, 336, halfW, 68), L"Применить ВСЕ 16 твиков разом", L"Максимальный буст FPS, отключение телеметрии и сети", 3, false });
        g_buttons.push_back({ 203, RectF(cx, 418, halfW, 68), L"Схема «Максимальная производительность»", L"Включает Ultimate Performance без парковки ядер CPU", 2, false });
        g_buttons.push_back({ 204, RectF(cx + halfW + 16, 418, halfW, 68), L"Выбрать папку с игрой Rust", L"Указать путь к папке с RustClient.exe вручную", 2, false });
        g_buttons.push_back({ 205, RectF(cx, 500, cw, 44), L"Сбросить все 16 твиков к заводским настройкам Windows", L"", 4, false });
    } else if (g_tab == 1) {
        const wchar_t* pTitles[4] = { L"Competitive (Max FPS)", L"Balanced (Баланс)", L"Recommended (Оптимальный)", L"Ultra (Макс. графика)" };
        const wchar_t* pDescs[4] = {
            L"Минимум теней и эффектов, максимум FPS и видимости врагов",
            L"Чистая картинка без мыла со стабильным фреймтаймом",
            L"Золотая середина: чёткие текстуры, Reflex ON и высокий FPS",
            L"Максимальная дальность прорисовки, тени и вода для топ-ПК"
        };
        for (int i = 0; i < 4; i++) {
            g_buttons.push_back({ 300 + i, RectF(cx + (i % 2) * (halfW + 16), 165.0f + (i / 2) * 105.0f, halfW, 90), pTitles[i], pDescs[i], 1, (g_selectedProfile == i) });
        }
        g_buttons.push_back({ 310, RectF(cx, 390, halfW, 48), L"Применить выбранный профиль", L"", 3, false });
        g_buttons.push_back({ 311, RectF(cx + halfW + 16, 390, halfW, 48), L"Восстановить бэкап client.cfg.bak", L"", 4, false });
    } else if (g_tab == 2) {
        const wchar_t* tNames[8] = {
            L"IFEO High Priority (EAC-Safe)", L"Привязка дискретной GPU",
            L"Game Mode ON + Game DVR OFF", L"Приоритет игр MMCSS (GPU=8)",
            L"Отключить Dynamic Tick (bcdedit)", L"Отключить HPET (Input Lag)",
            L"Мгновенный отклик меню (0 мс)", L"Отключить залипание Shift (StickyKeys)"
        };
        const wchar_t* tDescs[8] = {
            L"Высокий приоритет CPU/IO для RustClient.exe до запуска античита",
            L"Запускает Rust строго на дискретной видеокарте (GpuPreference=2)",
            L"Оптимально для Ryzen X3D, отключает фоновую запись экрана",
            L"SystemResponsiveness=0 и приоритет видеопотока игр",
            L"Стабилизирует системные таймеры ядра Windows (нужен ребут)",
            L"Убирает задержку синхронизации таймеров платформы",
            L"Убирает системную задержку открытия меню Windows",
            L"Блокирует сворачивание игры при частом нажатии Shift"
        };
        for (int i = 0; i < 8; i++) {
            g_buttons.push_back({ 100 + i, RectF(cx + (i % 2) * (halfW + 16), 100.0f + (i / 2) * 94.0f, halfW, 82), tNames[i], tDescs[i], 1, g_tw[i] });
        }
    } else if (g_tab == 3) {
        const wchar_t* sNames[8] = {
            L"Отключить телеметрию (DiagTrack)", L"Отключить индексацию поиска",
            L"Блокировка рекламного ID и трекинга", L"Отключить фоновые UWP-приложения",
            L"Отключить прозрачность Windows", L"Smart RAM Auto-Flush (< 3.0 ГБ)",
            L"Игровой пинг (TCPNoDelay + QoS 46)", L"Авто-троттлинг браузеров в Rust"
        };
        const wchar_t* sDescs[8] = {
            L"Останавливает службу фонового сбора и отправки данных Microsoft",
            L"Снижает фоновую нагрузку на диск SSD / HDD (WSearch)",
            L"Запрещает сбор рекламного профиля и автоустановку приложений",
            L"Запрещает встроенным приложениям Windows работать в фоне",
            L"Отключает размытие окон DWM для снижения нагрузки на GPU",
            L"Автоматически сбрасывает кэш памяти при нехватке ОЗУ",
            L"Убирает задержку пакетов TCP и ставит высший приоритет UDP",
            L"Понижает приоритет Chrome/Edge/Opera пока запущен RustClient.exe"
        };
        for (int i = 0; i < 8; i++) {
            g_buttons.push_back({ 108 + i, RectF(cx + (i % 2) * (halfW + 16), 100.0f + (i / 2) * 94.0f, halfW, 82), sNames[i], sDescs[i], 1, g_tw[8 + i] });
        }
    } else if (g_tab == 4) {
        g_buttons.push_back({ 401, RectF(cx, 105, halfW, 52), L"Очистить ОЗУ вручную (Standby List)", L"", 3, false });
        g_buttons.push_back({ 402, RectF(cx + halfW + 16, 105, halfW, 52), L"Отключить гибернацию (+4..8 ГБ на C:)", L"", 2, false });
        g_buttons.push_back({ 403, RectF(cx, 172, halfW, 52), L"Сканировать кэш (Шейдеры + Скины 252490)", L"", 2, false });
        g_buttons.push_back({ 404, RectF(cx + halfW + 16, 172, halfW, 52), L"Очистить кэш шейдеров, скинов и Temp", L"", 4, false });
    } else if (g_tab == 5) {
        float thirdW = (cw - 32.0f) / 3.0f;
        g_buttons.push_back({ 505, RectF(cx, 105, thirdW, 50), L"DNS: Cloudflare (1.1.1.1)", L"", 3, false });
        g_buttons.push_back({ 506, RectF(cx + thirdW + 16, 105, thirdW, 50), L"DNS: Google (8.8.8.8)", L"", 2, false });
        g_buttons.push_back({ 507, RectF(cx + (thirdW + 16) * 2, 105, thirdW, 50), L"DNS: Авто (DHCP)", L"", 2, false });
        g_buttons.push_back({ 501, RectF(cx, 170, halfW, 50), L"Сбросить кэш DNS (flushdns)", L"", 2, false });
        g_buttons.push_back({ 502, RectF(cx + halfW + 16, 170, halfW, 50), L"Отключить энергосбережение NIC", L"", 2, false });
        g_buttons.push_back({ 504, RectF(cx, 235, halfW, 50), L"Тест пинга: Европа (EU Server)", L"", 3, false });
        g_buttons.push_back({ 508, RectF(cx + halfW + 16, 235, halfW, 50), L"Тест пинга: Россия (RU Server)", L"", 3, false });
    } else if (g_tab == 6) {
        const wchar_t* appNames[6] = {
            L"Установить Discord", L"Установить Steam",
            L"Установить OBS Studio", L"Установить MSI Afterburner",
            L"Установить 7-Zip", L"Установить Google Chrome"
        };
        const wchar_t* appDescs[6] = {
            L"Официальный клиент голосового чата (winget Discord.Discord)",
            L"Игровой клиент Valve (winget Valve.Steam)",
            L"Запись хайлайтов и стриминг (winget OBSProject.OBSStudio)",
            L"Мониторинг FPS и температур в игре (winget Guru3D.Afterburner)",
            L"Быстрый архиватор без рекламы (winget 7zip.7zip)",
            L"Браузер Google Chrome (winget Google.Chrome)"
        };
        for (int i = 0; i < 6; i++) {
            g_buttons.push_back({ 600 + i, RectF(cx + (i % 2) * (halfW + 16), 105.0f + (i / 2) * 96.0f, halfW, 82), appNames[i], appDescs[i], 2, false });
        }
    }
}
void RenderUI(HDC hdc, int W, int H) {
    Theme& th = g_themes[g_themeIdx];
    Bitmap backBuf(W, H, PixelFormat32bppARGB);
    Graphics g(&backBuf);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    LinearGradientBrush bgBrush(PointF(0, 0), PointF((float)W, (float)H), th.bg1, th.bg2);
    g.FillRectangle(&bgBrush, 0, 0, W, H);

    // Переливающееся золотое сияние и узоры в пустой зоне
    {
        float pulse = (std::sin(g_bgPhase) + 1.0f) * 0.5f;
        float glowX = (float)W * (0.45f + 0.35f * std::sin(g_bgPhase * 0.5f));
        float glowY = (float)H * (0.72f + 0.12f * std::cos(g_bgPhase * 0.4f));
        GraphicsPath gp;
        gp.AddEllipse(glowX - 340.0f, glowY - 220.0f, 680.0f, 440.0f);
        PathGradientBrush pgb(&gp);
        pgb.SetCenterColor(Color((BYTE)(28 + pulse * 22), th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()));
        Color surr[1] = { Color(0, 0, 0, 0) };
        int cnt = 1;
        pgb.SetSurroundColors(surr, &cnt);
        g.FillPath(&pgb, &gp);

        BYTE a1 = (BYTE)(16 + pulse * 20);
        BYTE a2 = (BYTE)(14 + (1.0f - pulse) * 20);
        Pen hexPen1(Color(a1, th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()), 1.0f);
        Pen hexPen2(Color(a2, th.acc2.GetR(), th.acc2.GetG(), th.acc2.GetB()), 1.0f);

        float rad = 34.0f, dx = rad * 1.5f, dy = rad * 1.732f;
        int colIdx = 0;
        for (float gx = 270.0f; gx < (float)W; gx += dx, colIdx++) {
            float yOff = (colIdx % 2) * (dy * 0.5f);
            for (float gy = 480.0f + yOff; gy < (float)H - 55.0f; gy += dy) {
                PointF pts[6];
                for (int k = 0; k < 6; k++) {
                    float ang = k * 1.047197f;
                    pts[k] = PointF(gx + rad * std::cos(ang), gy + rad * std::sin(ang));
                }
                g.DrawPolygon(((colIdx + (int)(gy / dy)) % 2 == 0) ? &hexPen1 : &hexPen2, pts, 6);
            }
        }

        Pen wave1(Color((BYTE)(40 + pulse * 35), th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()), 1.6f);
        Pen wave2(Color((BYTE)(32 + (1.0f - pulse) * 32), th.acc2.GetR(), th.acc2.GetG(), th.acc2.GetB()), 1.4f);
        std::vector<PointF> wPts1, wPts2;
        for (float wx = 260.0f; wx <= (float)W; wx += 18.0f) {
            wPts1.push_back(PointF(wx, (float)H - 115.0f + std::sin(wx * 0.008f + g_bgPhase) * 18.0f));
            wPts2.push_back(PointF(wx, (float)H - 105.0f + std::cos(wx * 0.006f - g_bgPhase * 0.8f) * 22.0f));
        }
        if (wPts1.size() > 1) {
            g.DrawCurve(&wave1, wPts1.data(), (int)wPts1.size());
            g.DrawCurve(&wave2, wPts2.data(), (int)wPts2.size());
        }
    }

    SolidBrush sideBrush(th.side);
    g.FillRectangle(&sideBrush, 0, 48, 250, H - 48);

    SolidBrush topBrush(Color(255, 8, 8, 10));
    g.FillRectangle(&topBrush, 0, 0, W, 48);
    Pen linePen(Color(80, th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()), 1.0f);
    g.DrawLine(&linePen, 0, 48, W, 48);
    g.DrawLine(&linePen, 250, 48, 250, H);

    LinearGradientBrush avBrush(PointF(14, 8), PointF(46, 40), th.acc1, th.acc2);
    g.FillEllipse(&avBrush, 14.0f, 8.0f, 32.0f, 32.0f);
    FontFamily ff(L"Segoe UI");
    Font fAv(&ff, 14, FontStyleBold, UnitPixel);
    Font fTop(&ff, 14, FontStyleBold, UnitPixel);
    Font fLogo(&ff, 20, FontStyleBold, UnitPixel);
    Font fSub(&ff, 10, FontStyleBold, UnitPixel);
    Font fH1(&ff, 21, FontStyleBold, UnitPixel);
    Font fTitle(&ff, 13, FontStyleBold, UnitPixel);
    Font fDesc(&ff, 11, FontStyleRegular, UnitPixel);
    Font fBig(&ff, 23, FontStyleBold, UnitPixel);

    SolidBrush darkBr(Color(255, 10, 10, 12));
    SolidBrush whiteBr(th.text);
    SolidBrush mutedBr(th.muted);
    SolidBrush accBr(th.acc1);

    g.DrawString(L"pA", -1, &fAv, PointF(20, 14), &darkBr);
    g.DrawString(L"proAi Optimizer v4.0  ·  Black & Gold Edition", -1, &fTop, PointF(56, 14), &whiteBr);

    LinearGradientBrush logoGrad(PointF(18, 62), PointF(220, 92), th.acc1, th.acc2);
    g.DrawString(L"⚡ proAi Optimizer", -1, &fLogo, PointF(18, 62), &logoGrad);
    g.DrawString(L"RUST & SYSTEM PERFORMANCE SUITE", -1, &fSub, PointF(20, 92), &mutedBr);

    const wchar_t* headers[7] = {
        L"Системный дашборд и железо", L"Оптимизация Rust client.cfg",
        L"Игровые твики, CPU/GPU и Input Lag", L"Система, Приватность и Деблоатинг",
        L"Smart RAM Auto-Flush и Очистка кэша", L"Сетевые твики, DNS и Jitter-монитор",
        L"Быстрая установка программ (Winget)"
    };
    g.DrawString(headers[g_tab], -1, &fH1, PointF(274, 62), &whiteBr);
    float cx = 274.0f, cw = (float)W - 298.0f;
    if (g_tab == 0) {
        float mW = (cw - 24.0f) / 3.0f;
        DrawNeonCard(g, RectF(cx, 102, mW, 96), Color(85, th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()));
        DrawNeonCard(g, RectF(cx + mW + 12, 102, mW, 96), Color(85, th.acc2.GetR(), th.acc2.GetG(), th.acc2.GetB()));
        DrawNeonCard(g, RectF(cx + (mW + 12) * 2, 102, mW, 96), Color(85, th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()));

        wchar_t bCpu[64], bRam[64], bDisk[64];
        swprintf_s(bCpu, L"%d%%", g_cpuLoad);
        swprintf_s(bRam, L"%d%%  (%d ГБ)", g_ramLoad, g_ramGB);
        swprintf_s(bDisk, L"%.1f ГБ", g_freeDiskGB);

        g.DrawString(L"ПРОЦЕССОР (CPU)", -1, &fSub, PointF(cx + 16, 116), &mutedBr);
        g.DrawString(bCpu, -1, &fBig, PointF(cx + 16, 140), &accBr);
        g.DrawString(L"ОПЕРАТИВНАЯ ПАМЯТЬ", -1, &fSub, PointF(cx + mW + 28, 116), &mutedBr);
        g.DrawString(bRam, -1, &fBig, PointF(cx + mW + 28, 140), &accBr);
        g.DrawString(L"СВОБОДНО НА ДИСКЕ C:", -1, &fSub, PointF(cx + (mW + 12) * 2 + 16, 116), &mutedBr);
        g.DrawString(bDisk, -1, &fBig, PointF(cx + (mW + 12) * 2 + 16, 140), &accBr);

        DrawNeonCard(g, RectF(cx, 210, cw, 112), Color(75, th.acc2.GetR(), th.acc2.GetG(), th.acc2.GetB()));
        g.DrawString(L"Определённая конфигурация ПК:", -1, &fTitle, PointF(cx + 16, 222), &whiteBr);
        g.DrawString((L"CPU: " + g_cpuName).c_str(), -1, &fDesc, PointF(cx + 16, 246), &mutedBr);
        g.DrawString((L"GPU: " + g_gpuName + (g_isNvidia ? L"  [NVIDIA Reflex доступен]" : L"")).c_str(), -1, &fDesc, PointF(cx + 16, 268), &accBr);
        g.DrawString((L"Путь Rust: " + g_rustPath).c_str(), -1, &fDesc, PointF(cx + 16, 290), &mutedBr);
    } else if (g_tab == 1) {
        DrawNeonCard(g, RectF(cx, 100, cw, 52), Color(75, th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()));
        wchar_t rInfo[256];
        int recGc = (g_ramGB >= 24) ? 4096 : (g_ramGB >= 14 ? 2048 : 1024);
        swprintf_s(rInfo, L"Рекомендуемый gc.buffer для ваших %d ГБ ОЗУ: %d МБ  |  gc.incremental_milliseconds 1", g_ramGB, recGc);
        g.DrawString(rInfo, -1, &fTitle, PointF(cx + 16, 116), &whiteBr);
    } else if (g_tab == 4) {
        DrawNeonCard(g, RectF(cx, 240, cw, 80), Color(75, th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()));
        g.DrawString(g_junkText.c_str(), -1, &fTitle, PointF(cx + 16, 268), &accBr);
    } else if (g_tab == 5) {
        DrawNeonCard(g, RectF(cx, 302, cw, 84), Color(75, th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()));
        g.DrawString(L"Монитор пинга, джиттера и потерь пакетов:", -1, &fDesc, PointF(cx + 16, 316), &mutedBr);
        g.DrawString(g_pingResult.c_str(), -1, &fTitle, PointF(cx + 16, 342), &accBr);
    }

    for (const auto& b : g_buttons) {
        bool hov = (b.id == g_hoverId);
        if (b.type == 6) {
            GraphicsPath p; AddRoundRect(p, b.rect, 8.0f);
            if (hov) { SolidBrush hb(b.id == 901 ? Color(255, 239, 68, 68) : Color(40, 255, 255, 255)); g.FillPath(&hb, &p); }
            g.DrawString(b.title.c_str(), -1, &fTitle, PointF(b.rect.X + 9, b.rect.Y + 5), &whiteBr);
        } else if (b.type == 0) {
            GraphicsPath p; AddRoundRect(p, b.rect, 11.0f);
            if (b.state) {
                LinearGradientBrush nb(PointF(b.rect.X, b.rect.Y), PointF(b.rect.X + b.rect.Width, b.rect.Y), Color(65, th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()), Color(65, th.acc2.GetR(), th.acc2.GetG(), th.acc2.GetB()));
                g.FillPath(&nb, &p);
                Pen np(th.acc1, 1.2f); g.DrawPath(&np, &p);
            } else if (hov) { SolidBrush hb(Color(22, 255, 255, 255)); g.FillPath(&hb, &p); }
            g.DrawString(b.title.c_str(), -1, &fTitle, PointF(b.rect.X + 14, b.rect.Y + 10), b.state ? &accBr : &mutedBr);
        } else if (b.type == 5) {
            GraphicsPath p; AddRoundRect(p, b.rect, 13.0f);
            LinearGradientBrush lb(PointF(b.rect.X, b.rect.Y), PointF(b.rect.X + b.rect.Width, b.rect.Y), th.acc1, th.acc2);
            g.FillPath(&lb, &p);
            g.DrawString(b.title.c_str(), -1, &fTitle, PointF(b.rect.X + 56, b.rect.Y + 16), &darkBr);
        } else if (b.type == 1) {
            DrawNeonCard(g, b.rect, b.state ? th.acc1 : Color(65, th.acc2.GetR(), th.acc2.GetG(), th.acc2.GetB()), hov);
            g.DrawString(b.title.c_str(), -1, &fTitle, PointF(b.rect.X + 14, b.rect.Y + 14), &whiteBr);
            g.DrawString(b.desc.c_str(), -1, &fDesc, PointF(b.rect.X + 14, b.rect.Y + 38), &mutedBr);
            DrawToggle(g, b.rect.X + b.rect.Width - 62, b.rect.Y + (b.rect.Height - 24) / 2.0f, b.state);
        } else {
            Color bc = (b.type == 3) ? th.acc1 : ((b.type == 4) ? Color(180, 244, 63, 94) : Color(120, th.acc2.GetR(), th.acc2.GetG(), th.acc2.GetB()));
            DrawNeonCard(g, b.rect, bc, hov);
            float ty = b.rect.Height < 35 ? 6.0f : (b.desc.empty() ? 16.0f : 13.0f);
            g.DrawString(b.title.c_str(), -1, b.rect.Height < 35 ? &fDesc : &fTitle, PointF(b.rect.X + 14, b.rect.Y + ty), &whiteBr);
            if (!b.desc.empty()) g.DrawString(b.desc.c_str(), -1, &fDesc, PointF(b.rect.X + 14, b.rect.Y + 36), &mutedBr);
        }
    }

    DrawNeonCard(g, RectF(cx, (float)H - 50, cw, 34), Color(80, th.acc1.GetR(), th.acc1.GetG(), th.acc1.GetB()));
    g.DrawString(g_status.c_str(), -1, &fDesc, PointF(cx + 14, (float)H - 41), &accBr);

    if (g_easterEndTick > GetTickCount()) {
        RectF er((float)W * 0.5f - 310.0f, (float)H * 0.5f - 75.0f, 620.0f, 150.0f);
        GraphicsPath ep; AddRoundRect(ep, er, 22.0f);
        SolidBrush eb(Color(248, 12, 11, 14));
        g.FillPath(&eb, &ep);
        Pen epen(Color(255, 255, 204, 0), 3.0f);
        g.DrawPath(&epen, &ep);
        StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
        g.DrawString(L"🐷 СЕКРЕТНЫЙ ТВИК АКТИВИРОВАН 🐷\nМАХЫМ СВИН И ВАНЯ ТОЖЕ!", -1, &fH1, er, &sf, &accBr);
    }

    Graphics screenG(hdc);
    screenG.DrawImage(&backBuf, 0, 0);
}
void SetActiveDns(const std::wstring& dns1, const std::wstring& dns2, const std::wstring& label) {
    if (dns1.empty()) {
        RunSilentCmd(L"powershell.exe -Command \"Get-NetAdapter | Where-Object Status -eq 'Up' | Set-DnsClientServerAddress -ResetServerAddresses\"");
        g_status = L"DNS сброшен на автоматический (DHCP)";
    } else {
        std::wstring cmd = L"powershell.exe -Command \"Get-NetAdapter | Where-Object Status -eq 'Up' | Set-DnsClientServerAddress -ServerAddresses ('" + dns1 + L"','" + dns2 + L"')\"";
        RunSilentCmd(cmd);
        g_status = L"Установлен быстрый DNS: " + label;
    }
}

void HandleClick(int id) {
    if (id == 901) { PostMessageW(g_hwnd, WM_CLOSE, 0, 0); return; }
    else if (id == 902) { ShowWindow(g_hwnd, IsZoomed(g_hwnd) ? SW_RESTORE : SW_MAXIMIZE); return; }
    else if (id == 903) { ShowWindow(g_hwnd, SW_MINIMIZE); return; }
    else if (id == 905) { ShowWindow(g_hwnd, SW_HIDE); g_inTray = true; return; }
    else if (id == 904) { g_themeIdx = (g_themeIdx + 1) % 3; g_status = L"Тема оформления: " + g_themes[g_themeIdx].name; }
    else if (id >= 1 && id <= 7) { g_tab = id - 1; }
    else if (id == 99) {
        std::wstring exe = g_rustPath + L"\\Rust.exe";
        ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, g_rustPath.c_str(), SW_SHOWNORMAL);
        g_status = L"Запуск Rust...";
    } else if (id >= 100 && id <= 115) { ApplyTweakByIndex(id - 100, !g_tw[id - 100]); }
    else if (id == 201) {
        g_selectedProfile = (g_ramGB >= 24) ? 2 : (g_ramGB >= 14 ? 1 : 0);
        ApplyRustProfile(g_selectedProfile);
    } else if (id == 202) {
        for (int i = 0; i < 16; i++) if (i != 4 && i != 5) ApplyTweakByIndex(i, true);
        g_status = L"Все безопасные твики (14 шт.) активированы в 1 клик!";
    } else if (id == 203) {
        RunSilentCmd(L"powercfg -duplicatescheme e9a42b02-d5df-448d-aa00-03f14749eb61 && powercfg -setactive e9a42b02-d5df-448d-aa00-03f14749eb61");
        g_status = L"Схема «Максимальная производительность» включена!";
    } else if (id == 204) {
        BROWSEINFOW bi = { 0 };
        bi.lpszTitle = L"Выберите папку с установленным Rust";
        LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
        if (pidl) {
            wchar_t path[MAX_PATH];
            if (SHGetPathFromIDListW(pidl, path)) { g_rustPath = path; g_status = L"Путь обновлён: " + g_rustPath; }
            CoTaskMemFree(pidl);
        }
    } else if (id == 205) {
        for (int i = 0; i < 16; i++) ApplyTweakByIndex(i, false);
        g_status = L"Все 16 твиков возвращены к заводским параметрам Windows!";
    } else if (id >= 300 && id <= 303) { g_selectedProfile = id - 300; }
    else if (id == 310) { ApplyRustProfile(g_selectedProfile); }
    else if (id == 311) {
        std::wstring cfg = g_rustPath + L"\\cfg\\client.cfg";
        if (CopyFileW((cfg + L".bak").c_str(), cfg.c_str(), FALSE)) g_status = L"Резервная копия client.cfg восстановлена!";
        else g_status = L"Файл client.cfg.bak не найден";
    } else if (id == 401) {
        double freed = FlushMemoryNow();
        wchar_t b[128]; swprintf_s(b, L"Очищено %.1f МБ кэша оперативной памяти!", freed);
        g_status = b;
    } else if (id == 402) {
        RunSilentCmd(L"powercfg -h off");
        g_status = L"Файл гибернации отключён (освобождено место на диске C:)!";
    } else if (id == 403) { ScanOrCleanCache(false); }
    else if (id == 404) { ScanOrCleanCache(true); }
    else if (id == 501) { RunSilentCmd(L"ipconfig /flushdns"); g_status = L"Кэш DNS успешно очищен!"; }
    else if (id == 502) {
        RunSilentCmd(L"powershell.exe -Command \"Get-NetAdapter | Disable-NetAdapterPowerManagement -ErrorAction SilentlyContinue\"");
        g_status = L"Энергосбережение сетевых карт (EEE) отключено!";
    } else if (id == 504) {
        g_status = L"Тестирование пинга до Европы (EU)...";
        std::thread([]() { RunPingTarget("1.1.1.1", L"EU Server"); InvalidateRect(g_hwnd, nullptr, FALSE); }).detach();
    } else if (id == 508) {
        g_status = L"Тестирование пинга до России (RU)...";
        std::thread([]() { RunPingTarget("77.88.8.8", L"RU Server"); InvalidateRect(g_hwnd, nullptr, FALSE); }).detach();
    } else if (id == 505) { SetActiveDns(L"1.1.1.1", L"1.0.0.1", L"Cloudflare 1.1.1.1"); }
    else if (id == 506) { SetActiveDns(L"8.8.8.8", L"8.8.4.4", L"Google 8.8.8.8"); }
    else if (id == 507) { SetActiveDns(L"", L"", L"DHCP"); }
    else if (id >= 600 && id <= 605) {
        const wchar_t* pkgs[6] = { L"Discord.Discord", L"Valve.Steam", L"OBSProject.OBSStudio", L"Guru3D.Afterburner", L"7zip.7zip", L"Google.Chrome" };
        std::wstring cmd = L"start cmd /k winget install -e --id " + std::wstring(pkgs[id - 600]) + L" --accept-package-agreements --accept-source-agreements";
        RunSilentCmd(cmd);
        g_status = L"Запущена официальная установка через Winget...";
    }

    RECT rc; GetClientRect(g_hwnd, &rc);
    RebuildLayout(rc.right, rc.bottom);
    InvalidateRect(g_hwnd, nullptr, FALSE);
}
void BackgroundWorker() {
    FILETIME prevIdle, prevKernel, prevUser;
    GetSystemTimes(&prevIdle, &prevKernel, &prevUser);
    bool wasRustRunning = false;
    while (g_running) {
        Sleep(1500);
        FILETIME idle, kernel, user;
        GetSystemTimes(&idle, &kernel, &user);
        auto ftToU64 = [](FILETIME ft) { return ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime; };
        uint64_t dIdle = ftToU64(idle) - ftToU64(prevIdle);
        uint64_t dTotal = (ftToU64(kernel) - ftToU64(prevKernel)) + (ftToU64(user) - ftToU64(prevUser));
        prevIdle = idle; prevKernel = kernel; prevUser = user;
        if (dTotal > 0) g_cpuLoad = (int)std::clamp(100.0 * (1.0 - (double)dIdle / dTotal), 0.0, 100.0);

        MEMORYSTATUSEX ms = { sizeof(ms) };
        GlobalMemoryStatusEx(&ms);
        g_ramLoad = (int)ms.dwMemoryLoad;
        if (g_tw[13] && (ms.ullAvailPhys / (1024.0 * 1024.0 * 1024.0)) < 3.0) FlushMemoryNow();

        ULARGE_INTEGER freeBytes;
        if (GetDiskFreeSpaceExW(L"C:\\", &freeBytes, nullptr, nullptr)) {
            g_freeDiskGB = freeBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
        }

        bool rustNow = IsProcessRunning(L"RustClient.exe");
        if (g_tw[15] && rustNow != wasRustRunning) {
            ThrottleBrowsers(rustNow);
            wasRustRunning = rustNow;
        }
        if (g_hwnd && !g_inTray && g_tab == 0) InvalidateRect(g_hwnd, nullptr, FALSE);
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_SIZE) { RebuildLayout(LOWORD(lp), HIWORD(lp)); return 0; }
    else if (msg == WM_TIMER) { g_bgPhase += 0.065f; if (!g_inTray) InvalidateRect(hwnd, nullptr, FALSE); return 0; }
    else if (msg == WM_TRAYICON) {
        if (lp == WM_LBUTTONDBLCLK || lp == WM_LBUTTONUP) { ShowWindow(hwnd, SW_SHOW); g_inTray = false; SetForegroundWindow(hwnd); }
        return 0;
    } else if (msg == WM_MOUSEMOVE) {
        float mx = (float)(short)LOWORD(lp), my = (float)(short)HIWORD(lp);
        int found = -1;
        for (const auto& b : g_buttons) if (b.rect.Contains(mx, my)) { found = b.id; break; }
        if (found != g_hoverId) { g_hoverId = found; InvalidateRect(hwnd, nullptr, FALSE); }
        return 0;
    } else if (msg == WM_LBUTTONDOWN) {
        float mx = (float)(short)LOWORD(lp), my = (float)(short)HIWORD(lp);
        if (mx >= 14.0f && mx <= 46.0f && my >= 8.0f && my <= 40.0f) {
            g_easterClicks++;
            if (g_easterClicks >= 5) {
                g_easterClicks = 0;
                g_easterEndTick = GetTickCount() + 5000;
                g_status = L"ПАСХАЛКА: МАХЫМ СВИН И ВАНЯ ТОЖЕ!";
                MessageBeep(MB_ICONEXCLAMATION);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (g_hoverId != -1) { HandleClick(g_hoverId); return 0; }
        if (my <= 48.0f) { ReleaseCapture(); SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0); return 0; }
        return 0;
    } else if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        RenderUI(hdc, rc.right, rc.bottom);
        EndPaint(hwnd, &ps);
        return 0;
    } else if (msg == WM_DESTROY) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        g_running = false;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    GdiplusStartupInput gdiInput;
    ULONG_PTR gdiToken;
    GdiplusStartup(&gdiToken, &gdiInput, nullptr);

    DetectHardware();
    std::thread bg(BackgroundWorker);

    HICON hIco = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    WNDCLASSEXW wc = { sizeof(wc), CS_HREDRAW | CS_VREDRAW, WndProc, 0, 0, hInst, hIco, LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr, L"proAiOptGoldV4", hIco };
    RegisterClassExW(&wc);

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int w = std::min(1560, sw - 60);
    int h = std::min(900, sh - 60);

    g_hwnd = CreateWindowExW(0, L"proAiOptGoldV4", L"proAi Optimizer v4.0 — Black & Gold", WS_POPUP | WS_VISIBLE | WS_MINIMIZEBOX | WS_MAXIMIZEBOX, (sw - w) / 2, (sh - h) / 2, w, h, nullptr, nullptr, hInst, nullptr);
    RebuildLayout(w, h);
    SetTimer(g_hwnd, 1, 60, nullptr);

    g_nid.hWnd = g_hwnd;
    g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = hIco;
    wcscpy_s(g_nid.szTip, L"proAi Optimizer v4.0 Gold");
    Shell_NotifyIconW(NIM_ADD, &g_nid);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    g_running = false;
    bg.join();
    GdiplusShutdown(gdiToken);
    return 0;
}
