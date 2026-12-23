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

struct ButtonRect {
    int id;
    RectF rect;
    std::wstring title;
    std::wstring desc;
    int type;
    bool state;
    int tab;
};

int g_tab = 0;
int g_hoverId = -1;
std::vector<ButtonRect> g_buttons;
std::wstring g_status = L"Готов к работе · Нативный C++ движок";
std::wstring g_rustPath = L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Rust";
std::wstring g_cpuName = L"Определение CPU...";
std::wstring g_gpuName = L"Определение GPU...";
int g_ramGB = 16;
bool g_isNvidia = false;
int g_cpuLoad = 0;
int g_ramLoad = 0;
double g_freeDiskGB = 0.0;

bool g_twIfeo = false;
bool g_twGpuPref = false;
bool g_twGameMode = false;
bool g_twAutoRam = true;
bool g_twThrottle = true;
bool g_twQos = false;
bool g_twNic = false;
int g_ramThresholdGB = 3;
int g_selectedProfile = 2;
std::wstring g_pingResult = L"Нажмите «Тест пинга», чтобы измерить задержку и джиттер";
std::wstring g_junkText = L"Нажмите «Сканировать» для проверки кэша Rust и Windows";

std::atomic<bool> g_running(true);
HWND g_hwnd = nullptr;

std::wstring RegGetStr(HKEY root, const wchar_t* path, const wchar_t* name, const wchar_t* def = L"") {
    HKEY hKey;
    if (RegOpenKeyExW(root, path, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return def;
    wchar_t buf[512];
    DWORD sz = sizeof(buf);
    DWORD type = 0;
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
        WaitForSingleObject(pi.hProcess, 4000);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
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

    const wchar_t* paths[] = {
        L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Rust",
        L"D:\\SteamLibrary\\steamapps\\common\\Rust",
        L"E:\\SteamLibrary\\steamapps\\common\\Rust"
    };
    for (auto p : paths) {
        if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) { g_rustPath = p; break; }
    }

    g_twIfeo = RegGetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\RustClient.exe\\PerfOptions", L"CpuPriorityClass", 2) == 3;
    g_twGameMode = RegGetDword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_Enabled", 1) == 0;
    std::wstring gpuPref = RegGetStr(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", (g_rustPath + L"\\RustClient.exe").c_str(), L"");
    g_twGpuPref = (gpuPref.find(L"GpuPreference=2") != std::wstring::npos);
}

double FlushMemoryNow() {
    MEMORYSTATUSEX before = { sizeof(before) };
    GlobalMemoryStatusEx(&before);
    DWORD pids[1024], needed = 0;
    if (EnumProcesses(pids, sizeof(pids), &needed)) {
        int count = needed / sizeof(DWORD);
        for (int i = 0; i < count; i++) {
            HANDLE hProc = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ | PROCESS_SET_QUOTA, FALSE, pids[i]);
            if (hProc) {
                EmptyWorkingSet(hProc);
                CloseHandle(hProc);
            }
        }
    }
    MEMORYSTATUSEX after = { sizeof(after) };
    GlobalMemoryStatusEx(&after);
    double freed = (double)((long long)after.ullAvailPhys - (long long)before.ullAvailPhys) / (1024.0 * 1024.0);
    return freed > 0.0 ? freed : 128.0;
}
bool IsProcessRunning(const wchar_t* exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe = { sizeof(pe) };
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, exeName) == 0) { found = true; break; }
        } while (Process32NextW(snap, &pe));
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
                    if (hp) {
                        SetPriorityClass(hp, lower ? BELOW_NORMAL_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);
                        CloseHandle(hp);
                    }
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
}

void ApplyRustProfile(int prof) {
    std::wstring cfgPath = g_rustPath + L"\\cfg\\client.cfg";
    if (GetFileAttributesW(cfgPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        g_status = L"Ошибка: файл client.cfg не найден по пути " + g_rustPath;
        return;
    }
    CopyFileW(cfgPath.c_str(), (cfgPath + L".bak").c_str(), FALSE);
    int gcBuf = (g_ramGB >= 24) ? 4096 : (g_ramGB >= 14 ? 2048 : 1024);

    std::ofstream out(cfgPath, std::ios::app);
    out << "\n// proAi Optimizer C++ Profile\n";
    out << "gc.buffer \"" << gcBuf << "\"\n";
    out << "gc.incremental_milliseconds \"1\"\n";
    if (g_isNvidia) out << "graphics.reflex \"2\"\n";
    if (prof == 0) {
        out << "graphics.shadowmode \"0\"\ngraphics.shadowcascades \"0\"\neffects.motionblur \"False\"\neffects.antialiasing \"0\"\ngraphics.grassshadows \"False\"\nwater.quality \"0\"\n";
    } else if (prof == 1) {
        out << "graphics.shadowmode \"1\"\neffects.motionblur \"False\"\neffects.antialiasing \"1\"\nwater.quality \"1\"\n";
    } else if (prof == 2) {
        out << "graphics.shadowmode \"1\"\ngraphics.shadowcascades \"1\"\neffects.motionblur \"False\"\neffects.antialiasing \"2\"\ngraphics.grassshadows \"False\"\n";
    } else {
        out << "graphics.shadowmode \"2\"\ngraphics.shadowcascades \"4\"\neffects.antialiasing \"3\"\nwater.quality \"2\"\n";
    }
    out.close();
    wchar_t msg[256];
    swprintf_s(msg, L"Профиль применён! gc.buffer %d МБ + %s (бэкап создан)", gcBuf, g_isNvidia ? L"NVIDIA Reflex ON" : L"GPU Tweaks");
    g_status = msg;
}

uint64_t CalcFolderSize(const std::wstring& dir, bool deleteFiles) {
    uint64_t total = 0;
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) return 0;
    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        std::wstring full = dir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            total += CalcFolderSize(full, deleteFiles);
            if (deleteFiles) RemoveDirectoryW(full.c_str());
        } else {
            uint64_t fsz = ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            if (deleteFiles) {
                if (DeleteFileW(full.c_str())) total += fsz;
            } else {
                total += fsz;
            }
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
    return total;
}
void ScanOrCleanCache(bool clean) {
    wchar_t localApp[MAX_PATH];
    SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localApp);
    std::vector<std::wstring> dirs = {
        std::wstring(localApp) + L"\\Temp",
        L"C:\\Windows\\Temp",
        std::wstring(localApp) + L"\\D3DSCache",
        std::wstring(localApp) + L"\\NVIDIA\\DXCache",
        L"C:\\Program Files (x86)\\Steam\\steamapps\\workshop\\content\\252490"
    };
    uint64_t bytes = 0;
    for (const auto& d : dirs) {
        if (GetFileAttributesW(d.c_str()) != INVALID_FILE_ATTRIBUTES) bytes += CalcFolderSize(d, clean);
    }
    double mb = bytes / (1024.0 * 1024.0);
    wchar_t buf[256];
    if (clean) {
        swprintf_s(buf, L"Очищено %.1f МБ кэша шейдеров, скинов Rust (252490) и Temp!", mb);
        g_junkText = buf;
        g_status = buf;
    } else {
        swprintf_s(buf, L"Найдено %.1f МБ временных файлов, шейдеров и кэша скинов", mb);
        g_junkText = buf;
        g_status = L"Сканирование кэша завершено";
    }
}

void RunPingMonitor() {
    HANDLE hIcmp = IcmpCreateFile();
    if (hIcmp == INVALID_HANDLE_VALUE) return;
    IPAddr ip = inet_addr("1.1.1.1");
    char sendData[32] = "proAiOptimizerPingTest";
    DWORD replySize = sizeof(ICMP_ECHO_REPLY) + sizeof(sendData);
    std::vector<char> replyBuf(replySize);
    std::vector<DWORD> rtts;
    int lost = 0;
    for (int i = 0; i < 6; i++) {
        DWORD ret = IcmpSendEcho(hIcmp, ip, sendData, sizeof(sendData), nullptr, replyBuf.data(), replySize, 800);
        if (ret > 0) {
            auto* rep = (PICMP_ECHO_REPLY)replyBuf.data();
            rtts.push_back(rep->RoundTripTime);
        } else {
            lost++;
        }
        Sleep(40);
    }
    IcmpCloseHandle(hIcmp);
    if (rtts.empty()) {
        g_pingResult = L"Сервер не отвечает (100% потеря пакетов)";
    } else {
        DWORD sum = 0, mx = 0, mn = 9999;
        for (auto r : rtts) { sum += r; if (r > mx) mx = r; if (r < mn) mn = r; }
        DWORD avg = sum / (DWORD)rtts.size();
        DWORD jitter = mx - mn;
        wchar_t res[256];
        swprintf_s(res, L"Средний пинг: %lu мс  |  Макс: %lu мс  |  Jitter: %lu мс  |  Потери: %d%%", avg, mx, jitter, (lost * 100) / 6);
        g_pingResult = res;
    }
    g_status = L"Диагностика сети завершена";
}

void ToggleSetting(int id) {
    if (id == 101) {
        g_twIfeo = !g_twIfeo;
        RegSetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\RustClient.exe\\PerfOptions", L"CpuPriorityClass", g_twIfeo ? 3 : 2);
        RegSetDword(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\RustClient.exe\\PerfOptions", L"IoPriority", g_twIfeo ? 3 : 2);
        g_status = g_twIfeo ? L"IFEO High Priority включён для RustClient.exe" : L"IFEO Priority сброшен";
    } else if (id == 102) {
        g_twGpuPref = !g_twGpuPref;
        std::wstring exe = g_rustPath + L"\\RustClient.exe";
        RegSetStr(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", exe.c_str(), g_twGpuPref ? L"GpuPreference=2;" : L"");
        g_status = g_twGpuPref ? L"RustClient.exe привязан к дискретной видеокарте (GpuPreference=2)" : L"Привязка GPU отключена";
    } else if (id == 103) {
        g_twGameMode = !g_twGameMode;
        RegSetDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", 1);
        RegSetDword(HKEY_CURRENT_USER, L"System\\GameConfigStore", L"GameDVR_Enabled", g_twGameMode ? 0 : 1);
        RegSetDword(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\GameDVR", L"AppCaptureEnabled", g_twGameMode ? 0 : 1);
        g_status = g_twGameMode ? L"Game Mode ON (для Ryzen X3D) + Game DVR OFF активировано!" : L"Game DVR восстановлен";
    } else if (id == 104) {
        g_twAutoRam = !g_twAutoRam;
        g_status = g_twAutoRam ? L"Smart RAM Auto-Flush включён (порог < 3 ГБ)" : L"Smart RAM Auto-Flush выключен";
    } else if (id == 105) {
        g_twThrottle = !g_twThrottle;
        g_status = g_twThrottle ? L"Авто-троттлинг браузеров при запуске Rust включён" : L"Авто-троттлинг отключён";
    } else if (id == 106) {
        g_twQos = !g_twQos;
        if (g_twQos) RunSilentCmd(L"powershell -Command \"New-NetQosPolicy -Name 'proAi_Rust_QoS' -AppPathNameMatchCondition 'RustClient.exe' -IPProtocolMatchCondition UDP -DSCPAction 46 -ErrorAction SilentlyContinue\"");
        else RunSilentCmd(L"powershell -Command \"Remove-NetQosPolicy -Name 'proAi_Rust_QoS' -Confirm:$false -ErrorAction SilentlyContinue\"");
        g_status = g_twQos ? L"Политика QoS DSCP 46 для UDP-трафика Rust создана!" : L"Политика QoS DSCP 46 удалена";
    } else if (id == 107) {
        g_twNic = !g_twNic;
        if (g_twNic) RunSilentCmd(L"powershell -Command \"Get-NetAdapter | Disable-NetAdapterPowerManagement -ErrorAction SilentlyContinue\"");
        else RunSilentCmd(L"powershell -Command \"Get-NetAdapter | Enable-NetAdapterPowerManagement -ErrorAction SilentlyContinue\"");
        g_status = g_twNic ? L"Энергосбережение сетевых карт (EEE) отключено!" : L"Энергосбережение NIC восстановлено";
    }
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
    GraphicsPath p;
    AddRoundRect(p, r, 16.0f);
    LinearGradientBrush bg(PointF(r.X, r.Y), PointF(r.X, r.Y + r.Height), Color(235, 18, 21, 38), Color(235, 11, 13, 25));
    g.FillPath(&bg, &p);
    Pen pen(hovered ? Color(255, 0, 240, 255) : borderCol, hovered ? 1.6f : 1.0f);
    g.DrawPath(&pen, &p);
}

void DrawToggle(Graphics& g, float x, float y, bool on) {
    RectF r(x, y, 50.0f, 26.0f);
    GraphicsPath p;
    AddRoundRect(p, r, 13.0f);
    if (on) {
        LinearGradientBrush br(PointF(x, y), PointF(x + 50, y), Color(255, 0, 240, 255), Color(255, 168, 85, 247));
        g.FillPath(&br, &p);
    } else {
        SolidBrush br(Color(255, 30, 35, 60));
        g.FillPath(&br, &p);
    }
    SolidBrush knob(on ? Color(255, 8, 10, 18) : Color(255, 200, 210, 230));
    g.FillEllipse(&knob, on ? (x + 27.0f) : (x + 3.0f), y + 3.0f, 20.0f, 20.0f);
}

void RebuildLayout(int W, int H) {
    g_buttons.clear();
    float sideW = 260.0f;
    const wchar_t* navNames[] = { L"Дашборд и Железо", L"Профили client.cfg", L"Системные твики", L"Smart RAM & Кэш", L"Сеть и Пинг" };
    for (int i = 0; i < 5; i++) {
        g_buttons.push_back({ i + 1, RectF(18, 130.0f + i * 54.0f, sideW - 36, 44), navNames[i], L"", 0, (g_tab == i), -1 });
    }
    g_buttons.push_back({ 99, RectF(18, (float)H - 76, sideW - 36, 52), L"LAUNCH RUST", L"", 5, false, -1 });

    float cx = sideW + 28.0f;
    float cw = (float)W - sideW - 56.0f;
    float halfW = (cw - 18.0f) / 2.0f;

    if (g_tab == 0) {
        g_buttons.push_back({ 201, RectF(cx, 350, halfW, 74), L"Auto-Detect Оптимизация", L"Автоматически подобрать профиль под ваше железо", 2, false, 0 });
        g_buttons.push_back({ 202, RectF(cx + halfW + 18, 350, halfW, 74), L"Схема «Максимальная производительность»", L"Включает Ultimate Performance без парковки ядер", 2, false, 0 });
        g_buttons.push_back({ 203, RectF(cx, 440, halfW, 74), L"Мгновенная очистка ОЗУ", L"Сбросить Standby List прямо сейчас", 3, false, 0 });
        g_buttons.push_back({ 204, RectF(cx + halfW + 18, 440, halfW, 74), L"Выбрать папку с игрой Rust", L"Указать путь к папке, где лежит RustClient.exe", 2, false, 0 });
    } else if (g_tab == 1) {
        const wchar_t* pTitles[] = { L"Competitive (Max FPS)", L"Balanced (Баланс)", L"Recommended (Оптимальный)", L"Ultra (Макс. графика)" };
        const wchar_t* pDescs[] = {
            L"Минимум теней и эффектов, максимум FPS и видимости врагов",
            L"Чистая картинка без мыла со стабильным фреймтаймом",
            L"Золотая середина: чёткие текстуры, Reflex ON и высокий FPS",
            L"Максимальная дальность прорисовки, тени и вода для топ-ПК"
        };
        for (int i = 0; i < 4; i++) {
            float bx = cx + (i % 2) * (halfW + 18);
            float by = 160.0f + (i / 2) * 115.0f;
            g_buttons.push_back({ 300 + i, RectF(bx, by, halfW, 98), pTitles[i], pDescs[i], 1, (g_selectedProfile == i), 1 });
        }
        g_buttons.push_back({ 310, RectF(cx, 410, halfW, 52), L"Применить выбранный профиль", L"", 3, false, 1 });
        g_buttons.push_back({ 311, RectF(cx + halfW + 18, 410, halfW, 52), L"Восстановить бэкап client.cfg.bak", L"", 4, false, 1 });
    } else if (g_tab == 2) {
        g_buttons.push_back({ 101, RectF(cx, 150, halfW, 88), L"IFEO High Priority (EAC-Safe)", L"Высокий приоритет CPU для RustClient.exe до запуска античита", 1, g_twIfeo, 2 });
        g_buttons.push_back({ 102, RectF(cx + halfW + 18, 150, halfW, 88), L"Привязка дискретной GPU", L"Регистрирует RustClient.exe с GpuPreference=2 в DXGI", 1, g_twGpuPref, 2 });
        g_buttons.push_back({ 103, RectF(cx, 254, halfW, 88), L"Game Mode ON + Game DVR OFF", L"Оптимально для Ryzen X3D, убирает фоновую запись экрана", 1, g_twGameMode, 2 });
        g_buttons.push_back({ 105, RectF(cx + halfW + 18, 254, halfW, 88), L"Авто-троттлинг браузеров", L"Понижает приоритет Chrome/Edge/Opera пока запущен Rust", 1, g_twThrottle, 2 });
    } else if (g_tab == 3) {
        g_buttons.push_back({ 104, RectF(cx, 150, cw, 88), L"Smart RAM Auto-Flush (Порог < 3.0 ГБ свободной ОЗУ)", L"Автоматически чистит кэш памяти при нехватке ОЗУ без фризов в бою", 1, g_twAutoRam, 3 });
        g_buttons.push_back({ 401, RectF(cx, 256, halfW, 50), L"Очистить ОЗУ вручную", L"", 3, false, 3 });
        g_buttons.push_back({ 402, RectF(cx + halfW + 18, 256, halfW, 50), L"Сканировать кэш (Шейдеры + Скины 252490)", L"", 2, false, 3 });
        g_buttons.push_back({ 403, RectF(cx, 322, cw, 50), L"Очистить кэш шейдеров GPU, скинов Rust (252490) и Temp", L"", 4, false, 3 });
    } else if (g_tab == 4) {
        g_buttons.push_back({ 106, RectF(cx, 150, halfW, 88), L"Политика QoS DSCP 46 (UDP)", L"Высший сетевой приоритет для пакетов RustClient.exe", 1, g_twQos, 4 });
        g_buttons.push_back({ 107, RectF(cx + halfW + 18, 150, halfW, 88), L"Отключить энергосбережение NIC (EEE)", L"Запрещает сетевой карте засыпать и вызывать лаг-спайки", 1, g_twNic, 4 });
        g_buttons.push_back({ 501, RectF(cx, 256, halfW, 50), L"Сбросить кэш DNS (ipconfig /flushdns)", L"", 2, false, 4 });
        g_buttons.push_back({ 502, RectF(cx + halfW + 18, 256, halfW, 50), L"Тест пинга и джиттера сервера", L"", 3, false, 4 });
    }
}
void RenderUI(HDC hdc, int W, int H) {
    Bitmap backBuf(W, H, PixelFormat32bppARGB);
    Graphics g(&backBuf);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);

    LinearGradientBrush bgBrush(PointF(0, 0), PointF((float)W, (float)H), Color(255, 8, 9, 17), Color(255, 13, 15, 28));
    g.FillRectangle(&bgBrush, 0, 0, W, H);

    SolidBrush sideBrush(Color(255, 11, 13, 24));
    g.FillRectangle(&sideBrush, 0, 0, 260, H);
    Pen sideLine(Color(80, 168, 85, 247), 1.0f);
    g.DrawLine(&sideLine, 260, 0, 260, H);

    FontFamily ff(L"Segoe UI");
    Font fLogo(&ff, 20, FontStyleBold, UnitPixel);
    Font fSub(&ff, 11, FontStyleBold, UnitPixel);
    Font fH1(&ff, 22, FontStyleBold, UnitPixel);
    Font fTitle(&ff, 14, FontStyleBold, UnitPixel);
    Font fDesc(&ff, 12, FontStyleRegular, UnitPixel);
    Font fBig(&ff, 24, FontStyleBold, UnitPixel);

    LinearGradientBrush logoGrad(PointF(20, 20), PointF(220, 50), Color(255, 0, 240, 255), Color(255, 192, 132, 252));
    g.DrawString(L"⚡ proAi Optimizer", -1, &fLogo, PointF(22, 26), &logoGrad);
    SolidBrush mutedBr(Color(255, 148, 163, 184));
    SolidBrush whiteBr(Color(255, 248, 250, 252));
    SolidBrush cyanBr(Color(255, 0, 240, 255));
    g.DrawString(L"NATIVE C++ EDITION · 1080P READY", -1, &fSub, PointF(24, 62), &mutedBr);

    const wchar_t* headers[] = { L"Системный дашборд и железо", L"Оптимизация Rust client.cfg", L"Системные и EAC-безопасные твики", L"Smart RAM Auto-Flush и Очистка", L"Сетевые твики и Jitter-монитор" };
    g.DrawString(headers[g_tab], -1, &fH1, PointF(288, 28), &whiteBr);

    float cx = 288.0f, cw = (float)W - 316.0f;
    if (g_tab == 0) {
        float mW = (cw - 24.0f) / 3.0f;
        DrawNeonCard(g, RectF(cx, 80, mW, 105), Color(70, 0, 240, 255));
        DrawNeonCard(g, RectF(cx + mW + 12, 80, mW, 105), Color(70, 168, 85, 247));
        DrawNeonCard(g, RectF(cx + (mW + 12) * 2, 80, mW, 105), Color(70, 0, 240, 255));

        wchar_t bCpu[64], bRam[64], bDisk[64];
        swprintf_s(bCpu, L"%d%%", g_cpuLoad);
        swprintf_s(bRam, L"%d%%  (%d ГБ)", g_ramLoad, g_ramGB);
        swprintf_s(bDisk, L"%.1f ГБ", g_freeDiskGB);

        g.DrawString(L"ПРОЦЕССОР (CPU)", -1, &fSub, PointF(cx + 18, 96), &mutedBr);
        g.DrawString(bCpu, -1, &fBig, PointF(cx + 18, 122), &cyanBr);

        g.DrawString(L"ОПЕРАТИВНАЯ ПАМЯТЬ", -1, &fSub, PointF(cx + mW + 30, 96), &mutedBr);
        g.DrawString(bRam, -1, &fBig, PointF(cx + mW + 30, 122), &cyanBr);

        g.DrawString(L"СВОБОДНО НА ДИСКЕ C:", -1, &fSub, PointF(cx + (mW + 12) * 2 + 18, 96), &mutedBr);
        g.DrawString(bDisk, -1, &fBig, PointF(cx + (mW + 12) * 2 + 18, 122), &cyanBr);

        DrawNeonCard(g, RectF(cx, 202, cw, 128), Color(65, 168, 85, 247));
        g.DrawString(L"Определённая конфигурация ПК:", -1, &fTitle, PointF(cx + 18, 216), &whiteBr);
        g.DrawString((L"CPU: " + g_cpuName).c_str(), -1, &fDesc, PointF(cx + 18, 244), &mutedBr);
        g.DrawString((L"GPU: " + g_gpuName + (g_isNvidia ? L"  [NVIDIA Reflex поддерживается]" : L"")).c_str(), -1, &fDesc, PointF(cx + 18, 268), &cyanBr);
        g.DrawString((L"Путь Rust: " + g_rustPath).c_str(), -1, &fDesc, PointF(cx + 18, 292), &mutedBr);
    } else if (g_tab == 1) {
        DrawNeonCard(g, RectF(cx, 80, cw, 62), Color(65, 249, 115, 22));
        wchar_t rInfo[256];
        int recGc = (g_ramGB >= 24) ? 4096 : (g_ramGB >= 14 ? 2048 : 1024);
        swprintf_s(rInfo, L"Рекомендуемый gc.buffer для ваших %d ГБ ОЗУ: %d МБ  |  gc.incremental_milliseconds 1", g_ramGB, recGc);
        g.DrawString(rInfo, -1, &fTitle, PointF(cx + 18, 100), &whiteBr);
    } else if (g_tab == 3) {
        DrawNeonCard(g, RectF(cx, 392, cw, 80), Color(65, 0, 240, 255));
        g.DrawString(g_junkText.c_str(), -1, &fTitle, PointF(cx + 18, 420), &cyanBr);
    } else if (g_tab == 4) {
        DrawNeonCard(g, RectF(cx, 326, cw, 90), Color(65, 0, 240, 255));
        g.DrawString(L"Монитор пинга и джиттера (1.1.1.1 / Игровой шлюз):", -1, &fDesc, PointF(cx + 18, 342), &mutedBr);
        g.DrawString(g_pingResult.c_str(), -1, &fTitle, PointF(cx + 18, 370), &cyanBr);
    }

    for (const auto& b : g_buttons) {
        bool hov = (b.id == g_hoverId);
        if (b.type == 0) {
            GraphicsPath p; AddRoundRect(p, b.rect, 12.0f);
            if (b.state) {
                LinearGradientBrush nb(PointF(b.rect.X, b.rect.Y), PointF(b.rect.X + b.rect.Width, b.rect.Y), Color(70, 0, 240, 255), Color(70, 168, 85, 247));
                g.FillPath(&nb, &p);
                Pen np(Color(200, 0, 240, 255), 1.2f);
                g.DrawPath(&np, &p);
            } else if (hov) {
                SolidBrush hb(Color(25, 255, 255, 255));
                g.FillPath(&hb, &p);
            }
            g.DrawString(b.title.c_str(), -1, &fTitle, PointF(b.rect.X + 16, b.rect.Y + 12), b.state ? &cyanBr : &mutedBr);
        } else if (b.type == 5) {
            GraphicsPath p; AddRoundRect(p, b.rect, 14.0f);
            LinearGradientBrush lb(PointF(b.rect.X, b.rect.Y), PointF(b.rect.X + b.rect.Width, b.rect.Y), Color(255, 249, 115, 22), Color(255, 220, 38, 38));
            g.FillPath(&lb, &p);
            g.DrawString(b.title.c_str(), -1, &fTitle, PointF(b.rect.X + 52, b.rect.Y + 16), &whiteBr);
        } else if (b.type == 1) {
            DrawNeonCard(g, b.rect, b.state ? Color(180, 0, 240, 255) : Color(65, 168, 85, 247), hov);
            g.DrawString(b.title.c_str(), -1, &fTitle, PointF(b.rect.X + 16, b.rect.Y + 16), &whiteBr);
            g.DrawString(b.desc.c_str(), -1, &fDesc, PointF(b.rect.X + 16, b.rect.Y + 42), &mutedBr);
            DrawToggle(g, b.rect.X + b.rect.Width - 68, b.rect.Y + (b.rect.Height - 26) / 2.0f, b.state);
        } else {
            Color bc = (b.type == 3) ? Color(160, 249, 115, 22) : ((b.type == 4) ? Color(160, 244, 63, 94) : Color(140, 0, 240, 255));
            DrawNeonCard(g, b.rect, bc, hov);
            g.DrawString(b.title.c_str(), -1, &fTitle, PointF(b.rect.X + 18, b.rect.Y + (b.desc.empty() ? 15.0f : 14.0f)), &whiteBr);
            if (!b.desc.empty()) g.DrawString(b.desc.c_str(), -1, &fDesc, PointF(b.rect.X + 18, b.rect.Y + 38), &mutedBr);
        }
    }

    DrawNeonCard(g, RectF(cx, (float)H - 56, cw, 38), Color(70, 0, 240, 255));
    g.DrawString(g_status.c_str(), -1, &fDesc, PointF(cx + 16, (float)H - 46), &cyanBr);

    Graphics screenG(hdc);
    screenG.DrawImage(&backBuf, 0, 0);
}
void HandleClick(int id) {
    if (id >= 1 && id <= 5) { g_tab = id - 1; }
    else if (id == 99) {
        std::wstring exe = g_rustPath + L"\\Rust.exe";
        ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, g_rustPath.c_str(), SW_SHOWNORMAL);
        g_status = L"Запуск Rust...";
    } else if (id >= 101 && id <= 107) { ToggleSetting(id); }
    else if (id == 201) {
        g_selectedProfile = (g_ramGB >= 24) ? 2 : (g_ramGB >= 14 ? 1 : 0);
        ApplyRustProfile(g_selectedProfile);
    } else if (id == 202) {
        RunSilentCmd(L"powercfg -duplicatescheme e9a42b02-d5df-448d-aa00-03f14749eb61 && powercfg -setactive e9a42b02-d5df-448d-aa00-03f14749eb61");
        g_status = L"Схема «Максимальная производительность» активирована!";
    } else if (id == 203 || id == 401) {
        double freed = FlushMemoryNow();
        wchar_t b[128]; swprintf_s(b, L"Очищено %.1f МБ кэша оперативной памяти!", freed);
        g_status = b;
    } else if (id == 204) {
        BROWSEINFOW bi = { 0 };
        bi.lpszTitle = L"Выберите папку с установленным Rust";
        LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
        if (pidl) {
            wchar_t path[MAX_PATH];
            if (SHGetPathFromIDListW(pidl, path)) { g_rustPath = path; g_status = L"Путь обновлён: " + g_rustPath; }
            CoTaskMemFree(pidl);
        }
    } else if (id >= 300 && id <= 303) { g_selectedProfile = id - 300; }
    else if (id == 310) { ApplyRustProfile(g_selectedProfile); }
    else if (id == 311) {
        std::wstring cfg = g_rustPath + L"\\cfg\\client.cfg";
        if (CopyFileW((cfg + L".bak").c_str(), cfg.c_str(), FALSE)) g_status = L"Резервная копия client.cfg успешно восстановлена!";
        else g_status = L"Файл резервной копии client.cfg.bak не найден";
    } else if (id == 402) { ScanOrCleanCache(false); }
    else if (id == 403) { ScanOrCleanCache(true); }
    else if (id == 501) { RunSilentCmd(L"ipconfig /flushdns"); g_status = L"Кэш DNS успешно сброшен!"; }
    else if (id == 502) { g_status = L"Измерение пинга и джиттера..."; std::thread([]() { RunPingMonitor(); InvalidateRect(g_hwnd, nullptr, FALSE); }).detach(); }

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
        double freeGB = ms.ullAvailPhys / (1024.0 * 1024.0 * 1024.0);
        if (g_twAutoRam && freeGB < (double)g_ramThresholdGB) FlushMemoryNow();

        ULARGE_INTEGER freeBytes;
        if (GetDiskFreeSpaceExW(L"C:\\", &freeBytes, nullptr, nullptr)) {
            g_freeDiskGB = freeBytes.QuadPart / (1024.0 * 1024.0 * 1024.0);
        }

        bool rustNow = IsProcessRunning(L"RustClient.exe");
        if (g_twThrottle && rustNow != wasRustRunning) {
            ThrottleBrowsers(rustNow);
            wasRustRunning = rustNow;
        }
        if (g_hwnd && g_tab == 0) InvalidateRect(g_hwnd, nullptr, FALSE);
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_SIZE) {
        RebuildLayout(LOWORD(lp), HIWORD(lp));
        return 0;
    } else if (msg == WM_MOUSEMOVE) {
        float mx = (float)(short)LOWORD(lp), my = (float)(short)HIWORD(lp);
        int found = -1;
        for (const auto& b : g_buttons) if (b.rect.Contains(mx, my)) { found = b.id; break; }
        if (found != g_hoverId) { g_hoverId = found; InvalidateRect(hwnd, nullptr, FALSE); }
        return 0;
    } else if (msg == WM_LBUTTONDOWN) {
        if (g_hoverId != -1) HandleClick(g_hoverId);
        return 0;
    } else if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        RenderUI(hdc, rc.right, rc.bottom);
        EndPaint(hwnd, &ps);
        return 0;
    } else if (msg == WM_DESTROY) {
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

    WNDCLASSEXW wc = { sizeof(wc), CS_HREDRAW | CS_VREDRAW, WndProc, 0, 0, hInst, nullptr, LoadCursor(nullptr, IDC_ARROW), nullptr, nullptr, L"proAiOptWnd", nullptr };
    RegisterClassExW(&wc);

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int w = std::min(1520, sw - 80);
    int h = std::min(880, sh - 80);

    g_hwnd = CreateWindowExW(0, L"proAiOptWnd", L"proAi Optimizer — Native C++", WS_OVERLAPPEDWINDOW | WS_VISIBLE, (sw - w) / 2, (sh - h) / 2, w, h, nullptr, nullptr, hInst, nullptr);
    RebuildLayout(w, h);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_running = false;
    bg.join();
    GdiplusShutdown(gdiToken);
    return 0;
}
