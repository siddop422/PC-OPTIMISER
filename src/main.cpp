#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <powrprof.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <filesystem>
#include <vector>
#include <string>
#include <array>
#include <algorithm>
#include <iterator>
#include <chrono>
#include <cstdint>
#include <cwchar>
#include <system_error>
#include <objbase.h>

#pragma comment(lib, "Advapi32.lib")
#pragma comment(lib, "Ole32.lib")
#pragma comment(lib, "PowrProf.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Psapi.lib")

namespace fs = std::filesystem;
using Clock = std::chrono::system_clock;

namespace {
constexpr wchar_t kClassName[] = L"PCOptimiserMainWindow";
constexpr int ID_NAV_DASH = 100;
constexpr int ID_NAV_GAMING = 101;
constexpr int ID_NAV_CLEANUP = 102;
constexpr int ID_NAV_MONITOR = 103;
constexpr int ID_NAV_STORAGE = 104;
constexpr int ID_NAV_ADVANCED = 105;
constexpr int ID_NAV_STARTUP = 106;
constexpr int ID_NAV_RESTORE = 107;
constexpr int ID_REDUCE_ANIMATIONS = 200;
constexpr int ID_GAME_PROFILE = 201;
constexpr int ID_SCAN = 204;
constexpr int ID_CLEAN = 205;
constexpr int ID_HIGH_PERFORMANCE = 206;
constexpr int ID_BALANCED = 207;
constexpr int ID_RESTORE_ANIMATIONS = 208;
constexpr int ID_POWER_SAVER = 209;
constexpr int ID_EMPTY_RECYCLE = 210;
constexpr int ID_MOUSE_ACCEL_OFF = 211;
constexpr int ID_MOUSE_ACCEL_RESTORE = 212;
constexpr int ID_REFRESH_MONITOR = 213;
constexpr int ID_REFRESH_STORAGE = 214;
constexpr int ID_REFRESH_STARTUP = 215;
constexpr int ID_RESTORE_POWER = 216;
constexpr int ID_RESTORE_ORIGINAL_EFFECTS = 217;
constexpr UINT_PTR TIMER_STATS = 1;
constexpr UINT_PTR TIMER_MONITOR = 2;
constexpr UINT_PTR TIMER_STORAGE = 3;
constexpr auto kFileAge = std::chrono::hours(24 * 7);

enum class Page { Dashboard, Gaming, Cleanup, Monitor, Storage, Advanced, Startup, Restore };

struct TempFile {
    fs::path path;
    std::uintmax_t size = 0;
};

struct CleanupStats {
    std::size_t files = 0;
    std::uint64_t bytes = 0;
};

HINSTANCE g_instance = nullptr;
HWND g_window = nullptr;
Page g_page = Page::Dashboard;
HBRUSH g_backgroundBrush = nullptr;
HFONT g_titleFont = nullptr;
HFONT g_headingFont = nullptr;
HFONT g_bodyFont = nullptr;
HFONT g_smallFont = nullptr;
HFONT g_valueFont = nullptr;
std::array<std::vector<HWND>, 8> g_pageControls;
std::vector<HWND> g_mutedLabels;

HWND g_cpuValue = nullptr;
HWND g_memoryValue = nullptr;
HWND g_diskValue = nullptr;
HWND g_systemInfo = nullptr;
HWND g_cleanupInfo = nullptr;
HWND g_cleanupResult = nullptr;
HWND g_processSummary = nullptr;
std::array<HWND, 8> g_processRows{};
HWND g_storageSummary = nullptr;
std::array<HWND, 8> g_driveRows{};
HWND g_startupSummary = nullptr;
std::array<HWND, 8> g_startupRows{};
HWND g_restoreSummary = nullptr;
ULONGLONG g_lastProcessRefresh = 0;
ULONGLONG g_lastDriveRefresh = 0;
ULONGLONG g_lastDashboardDetailRefresh = 0;
std::array<int, 60> g_cpuSamples{};
std::array<int, 60> g_memorySamples{};
std::size_t g_sampleCount = 0;
std::size_t g_sampleIndex = 0;
int g_cpuCurrent = 0;
int g_memoryCurrent = 0;

const GUID kBalancedPlan =
    {0x381b4222, 0xf694, 0x41f0, {0x96, 0x85, 0xff, 0x5b, 0xb2, 0x60, 0xdf, 0x2e}};
const GUID kHighPerformancePlan =
    {0x8c5e7fda, 0xe8bf, 0x4a96, {0x9a, 0x85, 0xa6, 0xe2, 0x3a, 0x8c, 0x63, 0x5c}};
const GUID kPowerSaverPlan =
    {0xa1841308, 0x3541, 0x4fab, {0xbc, 0x81, 0xf7, 0x15, 0x56, 0xf2, 0x0b, 0x4a}};

int PageIndex(Page page) {
    return static_cast<int>(page);
}

void UpdateProcessMonitor();
void UpdateDriveOverview();
void UpdateStartupOverview();
void UpdateRestoreCenterSummary();
DWORD ActivatePowerPlan(const GUID& plan);

HFONT MakeFont(int height, int weight = FW_NORMAL) {
    return CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

HWND AddLabel(Page page, const wchar_t* text, int x, int y, int width, int height,
              HFONT font, bool muted = false) {
    HWND control = CreateWindowExW(0, L"STATIC", text,
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        x, y, width, height, g_window, nullptr, g_instance, nullptr);
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    g_pageControls[PageIndex(page)].push_back(control);
    if (muted) g_mutedLabels.push_back(control);
    return control;
}

HWND AddButton(Page page, int id, const wchar_t* text,
               int x, int y, int width, int height) {
    HWND control = CreateWindowExW(0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        x, y, width, height, g_window,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        g_instance, nullptr);
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_bodyFont), TRUE);
    g_pageControls[PageIndex(page)].push_back(control);
    return control;
}

void AddNavigationButtons() {
    const int x = 24;
    const std::array<std::pair<int, const wchar_t*>, 8> items{{
        {ID_NAV_DASH, L"Overview"},
        {ID_NAV_GAMING, L"Gaming"},
        {ID_NAV_CLEANUP, L"Cleanup"},
        {ID_NAV_MONITOR, L"Processes"},
        {ID_NAV_STORAGE, L"Storage"},
        {ID_NAV_ADVANCED, L"Advanced"},
        {ID_NAV_STARTUP, L"Startup"},
        {ID_NAV_RESTORE, L"Restore Center"}
    }};
    int y = 142;
    for (const auto& item : items) {
        HWND control = CreateWindowExW(0, L"BUTTON", item.second,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            x, y, 172, 42, g_window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(item.first)),
            g_instance, nullptr);
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_smallFont), TRUE);
        y += 52;
    }
}

void ShowPage(Page page) {
    g_page = page;
    for (std::size_t i = 0; i < g_pageControls.size(); ++i) {
        const bool visible = (i == static_cast<std::size_t>(PageIndex(page)));
        for (HWND control : g_pageControls[i]) {
            ShowWindow(control, visible ? SW_SHOW : SW_HIDE);
        }
    }
    if (page == Page::Monitor) UpdateProcessMonitor();
    if (page == Page::Storage) UpdateDriveOverview();
    if (page == Page::Startup) UpdateStartupOverview();
    if (page == Page::Restore) UpdateRestoreCenterSummary();
    InvalidateRect(g_window, nullptr, TRUE);
}

std::wstring FormatBytes(std::uint64_t bytes) {
    const wchar_t* units[] = {L"B", L"KB", L"MB", L"GB", L"TB"};
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    wchar_t buffer[64]{};
    swprintf_s(buffer, L"%.1f %s", value, units[unit]);
    return buffer;
}

std::uint64_t FileTimeValue(const FILETIME& value) {
    ULARGE_INTEGER number{};
    number.LowPart = value.dwLowDateTime;
    number.HighPart = value.dwHighDateTime;
    return number.QuadPart;
}

std::wstring DashboardSystemDetails() {
    std::wstring cpuName = L"CPU information unavailable";
    wchar_t cpuBuffer[256]{};
    DWORD cpuBytes = sizeof(cpuBuffer);
    if (RegGetValueW(HKEY_LOCAL_MACHINE,
        L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
        L"ProcessorNameString", RRF_RT_REG_SZ, nullptr, cpuBuffer, &cpuBytes) == ERROR_SUCCESS) {
        cpuName = cpuBuffer;
    }

    wchar_t build[32]{};
    DWORD buildBytes = sizeof(build);
    wchar_t version[32]{};
    DWORD versionBytes = sizeof(version);
    RegGetValueW(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
        L"CurrentBuildNumber", RRF_RT_REG_SZ, nullptr, build, &buildBytes);
    RegGetValueW(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
        L"DisplayVersion", RRF_RT_REG_SZ, nullptr, version, &versionBytes);

    SYSTEM_INFO systemInfo{};
    GetNativeSystemInfo(&systemInfo);
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    std::wstring memoryText = L"RAM details unavailable";
    if (GlobalMemoryStatusEx(&memory)) {
        memoryText = L"RAM: " + FormatBytes(memory.ullAvailPhys) +
            L" available / " + FormatBytes(memory.ullTotalPhys) + L" total";
    }

    const ULONGLONG uptimeMinutes = GetTickCount64() / 60000ULL;
    const ULONGLONG days = uptimeMinutes / (24ULL * 60ULL);
    const ULONGLONG hours = (uptimeMinutes / 60ULL) % 24ULL;
    const ULONGLONG minutes = uptimeMinutes % 60ULL;
    std::wstring uptime = L"Uptime: ";
    if (days) uptime += std::to_wstring(days) + L"d ";
    uptime += std::to_wstring(hours) + L"h " + std::to_wstring(minutes) + L"m";

    std::wstring powerName = L"Unknown power plan";
    GUID* activePlan = nullptr;
    if (PowerGetActiveScheme(nullptr, &activePlan) == ERROR_SUCCESS && activePlan) {
        if (IsEqualGUID(*activePlan, kBalancedPlan)) powerName = L"Balanced";
        else if (IsEqualGUID(*activePlan, kHighPerformancePlan)) powerName = L"High Performance";
        else if (IsEqualGUID(*activePlan, kPowerSaverPlan)) powerName = L"Power Saver";
        else powerName = L"Custom";
        LocalFree(activePlan);
    }

    std::wstring batteryText = L"Battery: not detected";
    SYSTEM_POWER_STATUS powerStatus{};
    if (GetSystemPowerStatus(&powerStatus)) {
        if (powerStatus.ACLineStatus == 1) batteryText = L"Power: plugged in";
        else if (powerStatus.BatteryFlag != 128 && powerStatus.BatteryLifePercent != 255)
            batteryText = L"Battery: " + std::to_wstring(powerStatus.BatteryLifePercent) + L"%";
        else if (powerStatus.BatteryFlag != 128) batteryText = L"Battery: status unavailable";
    }

    std::wstring windowsText = L"Windows build ";
    windowsText += build[0] ? build : L"unknown";
    if (version[0]) windowsText += L" (" + std::wstring(version) + L")";

    return cpuName + L"  |  " +
        std::to_wstring(systemInfo.dwNumberOfProcessors) + L" logical processors\n" +
        windowsText + L"  |  " + uptime + L"\n" +
        memoryText + L"  |  " + batteryText + L"  |  Power plan: " + powerName;
}

void UpdateSystemStats() {
    static std::uint64_t previousIdle = 0;
    static std::uint64_t previousKernel = 0;
    static std::uint64_t previousUser = 0;

    FILETIME idleTime{}, kernelTime{}, userTime{};
    if (GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
        const auto idle = FileTimeValue(idleTime);
        const auto kernel = FileTimeValue(kernelTime);
        const auto user = FileTimeValue(userTime);
        if (previousKernel != 0 && kernel >= previousKernel && user >= previousUser &&
            idle >= previousIdle) {
            const auto totalDelta = (kernel - previousKernel) + (user - previousUser);
            const auto idleDelta = idle - previousIdle;
            if (totalDelta > 0) {
                const auto usage = 100.0 * static_cast<double>(totalDelta - idleDelta) /
                                   static_cast<double>(totalDelta);
                g_cpuCurrent = std::clamp(static_cast<int>(usage + 0.5), 0, 100);
                wchar_t value[32]{};
                swprintf_s(value, L"%d%%", g_cpuCurrent);
                if (g_cpuValue) SetWindowTextW(g_cpuValue, value);
            }
        }
        previousIdle = idle;
        previousKernel = kernel;
        previousUser = user;
    }

    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        g_memoryCurrent = static_cast<int>(memory.dwMemoryLoad);
        if (g_memoryValue) {
            wchar_t value[96]{};
            swprintf_s(value, L"%lu%% used", memory.dwMemoryLoad);
            SetWindowTextW(g_memoryValue, value);
        }
    }

    if (g_diskValue) {
        ULARGE_INTEGER available{}, total{}, freeTotal{};
        if (GetDiskFreeSpaceExW(L"C:\\", &available, &total, &freeTotal)) {
            std::wstring value = FormatBytes(available.QuadPart) + L" free";
            SetWindowTextW(g_diskValue, value.c_str());
        } else {
            SetWindowTextW(g_diskValue, L"Unavailable");
        }
    }

    g_cpuSamples[g_sampleIndex] = g_cpuCurrent;
    g_memorySamples[g_sampleIndex] = g_memoryCurrent;
    g_sampleIndex = (g_sampleIndex + 1) % g_cpuSamples.size();
    g_sampleCount = (std::min)(g_sampleCount + 1, g_cpuSamples.size());

    if (g_page == Page::Dashboard &&
        GetTickCount64() - g_lastDashboardDetailRefresh >= 10000) {
        if (g_systemInfo) {
            const std::wstring details = DashboardSystemDetails();
            SetWindowTextW(g_systemInfo, details.c_str());
        }
        g_lastDashboardDetailRefresh = GetTickCount64();
    }
    if (g_page == Page::Dashboard) InvalidateRect(g_window, nullptr, FALSE);
}

struct ProcessUsage {
    std::wstring name;
    DWORD pid = 0;
    std::uint64_t workingSet = 0;
};

void UpdateProcessMonitor() {
    std::vector<ProcessUsage> processes;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        if (g_processSummary) SetWindowTextW(g_processSummary, L"Windows could not create a process snapshot.");
        return;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ,
                                         FALSE, entry.th32ProcessID);
            if (process) {
                PROCESS_MEMORY_COUNTERS counters{};
                counters.cb = sizeof(counters);
                if (GetProcessMemoryInfo(process, &counters, sizeof(counters))) {
                    processes.push_back({entry.szExeFile, entry.th32ProcessID,
                                         static_cast<std::uint64_t>(counters.WorkingSetSize)});
                }
                CloseHandle(process);
            }
            entry.dwSize = sizeof(entry);
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);

    std::sort(processes.begin(), processes.end(),
        [](const ProcessUsage& a, const ProcessUsage& b) {
            return a.workingSet > b.workingSet;
        });

    if (g_processSummary) {
        std::wstring summary = L"Processes found: " + std::to_wstring(processes.size()) +
            L" readable entries  |  Refreshes every 5 seconds";
        SetWindowTextW(g_processSummary, summary.c_str());
    }

    for (std::size_t i = 0; i < g_processRows.size(); ++i) {
        if (!g_processRows[i]) continue;
        std::wstring line;
        if (i < processes.size()) {
            line = std::to_wstring(i + 1) + L".  " + processes[i].name +
                L"   (PID " + std::to_wstring(processes[i].pid) + L")   " +
                FormatBytes(processes[i].workingSet);
        } else if (processes.empty() && i == 0) {
            line = L"No readable process information. Protected processes may be hidden.";
        }
        SetWindowTextW(g_processRows[i], line.c_str());
    }
    g_lastProcessRefresh = GetTickCount64();
}

void UpdateDriveOverview() {
    DWORD mask = GetLogicalDrives();
    std::size_t row = 0;
    std::size_t found = 0;
    for (int index = 0; index < 26 && row < g_driveRows.size(); ++index) {
        if ((mask & (1u << index)) == 0) continue;

        wchar_t root[] = {static_cast<wchar_t>(L'A' + index), L':', L'\\', L'\0'};
        if (GetDriveTypeW(root) != DRIVE_FIXED) continue;

        ULARGE_INTEGER available{}, total{}, freeTotal{};
        if (!GetDiskFreeSpaceExW(root, &available, &total, &freeTotal)) continue;

        const auto used = total.QuadPart > freeTotal.QuadPart
            ? total.QuadPart - freeTotal.QuadPart : 0;
        std::wstring line = std::wstring(1, root[0]) + L":   " +
            FormatBytes(used) + L" used   |   " +
            FormatBytes(available.QuadPart) + L" available   |   " +
            FormatBytes(total.QuadPart) + L" total";
        if (g_driveRows[row]) SetWindowTextW(g_driveRows[row], line.c_str());
        ++row;
        ++found;
    }

    for (; row < g_driveRows.size(); ++row) {
        if (g_driveRows[row]) SetWindowTextW(g_driveRows[row], L"");
    }

    if (g_storageSummary) {
        std::wstring summary = L"Fixed local drives detected: " + std::to_wstring(found) +
            L"  |  Refreshes every 10 seconds";
        SetWindowTextW(g_storageSummary, summary.c_str());
    }
    g_lastDriveRefresh = GetTickCount64();
}


struct StartupEntry {
    std::wstring name;
    std::wstring source;
    std::wstring command;
};

void ReadStartupRegistryKey(HKEY root, const wchar_t* subkey,
                            const wchar_t* source, std::vector<StartupEntry>& entries) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(root, subkey, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return;

    DWORD valueCount = 0;
    DWORD maxName = 0;
    DWORD maxDataBytes = 0;
    if (RegQueryInfoKeyW(key, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
        &valueCount, &maxName, &maxDataBytes, nullptr, nullptr) != ERROR_SUCCESS) {
        RegCloseKey(key);
        return;
    }

    std::vector<wchar_t> name(static_cast<std::size_t>(maxName) + 2);
    std::vector<wchar_t> data(static_cast<std::size_t>(maxDataBytes / sizeof(wchar_t)) + 2);
    for (DWORD index = 0; index < valueCount; ++index) {
        DWORD nameLength = static_cast<DWORD>(name.size() - 1);
        DWORD dataBytes = static_cast<DWORD>(data.size() * sizeof(wchar_t));
        DWORD type = 0;
        const LSTATUS result = RegEnumValueW(key, index, name.data(), &nameLength,
            nullptr, &type, reinterpret_cast<LPBYTE>(data.data()), &dataBytes);
        if (result != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) ||
            dataBytes < sizeof(wchar_t)) continue;

        const std::size_t chars = (std::min)(static_cast<std::size_t>(dataBytes / sizeof(wchar_t)),
                                             data.size() - 1);
        data[chars] = L'\0';
        std::wstring command(data.data());
        if (type == REG_EXPAND_SZ && !command.empty()) {
            const DWORD needed = ExpandEnvironmentStringsW(command.c_str(), nullptr, 0);
            if (needed > 0 && needed < 32768) {
                std::vector<wchar_t> expanded(needed);
                if (ExpandEnvironmentStringsW(command.c_str(), expanded.data(), needed) > 0)
                    command = expanded.data();
            }
        }
        if (nameLength > 0 && !command.empty())
            entries.push_back({std::wstring(name.data(), nameLength), source, command});
    }
    RegCloseKey(key);
}

void ReadStartupFolder(REFKNOWNFOLDERID folderId, const wchar_t* source,
                       std::vector<StartupEntry>& entries) {
    PWSTR rawPath = nullptr;
    if (FAILED(SHGetKnownFolderPath(folderId, KF_FLAG_DEFAULT, nullptr, &rawPath)) || !rawPath)
        return;

    const fs::path folder(rawPath);
    CoTaskMemFree(rawPath);
    std::error_code error;
    fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, error);
    const fs::directory_iterator end;
    for (; !error && it != end; it.increment(error)) {
        std::error_code itemError;
        if (!it->is_regular_file(itemError) || itemError) continue;
        const std::wstring extension = it->path().extension().wstring();
        if (_wcsicmp(extension.c_str(), L".lnk") != 0 &&
            _wcsicmp(extension.c_str(), L".url") != 0 &&
            _wcsicmp(extension.c_str(), L".exe") != 0 &&
            _wcsicmp(extension.c_str(), L".bat") != 0 &&
            _wcsicmp(extension.c_str(), L".cmd") != 0) continue;
        entries.push_back({it->path().stem().wstring(), source, it->path().wstring()});
    }
}

void UpdateStartupOverview() {
    std::vector<StartupEntry> entries;
    ReadStartupRegistryKey(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"Current user · Run", entries);
    ReadStartupRegistryKey(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", L"Current user · RunOnce", entries);
    ReadStartupRegistryKey(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run", L"All users · Run", entries);
    ReadStartupRegistryKey(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\RunOnce", L"All users · RunOnce", entries);
    ReadStartupFolder(FOLDERID_Startup, L"Current user · Startup folder", entries);
    ReadStartupFolder(FOLDERID_CommonStartup, L"All users · Startup folder", entries);

    std::sort(entries.begin(), entries.end(), [](const StartupEntry& a, const StartupEntry& b) {
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });

    if (g_startupSummary) {
        std::wstring summary = L"Found " + std::to_wstring(entries.size()) +
            L" startup entries in common Windows locations. This page is read-only.";
        SetWindowTextW(g_startupSummary, summary.c_str());
    }

    for (std::size_t i = 0; i < g_startupRows.size(); ++i) {
        if (!g_startupRows[i]) continue;
        std::wstring line;
        if (i < entries.size()) {
            std::wstring command = entries[i].command;
            if (command.size() > 92) command = command.substr(0, 89) + L"...";
            line = entries[i].name + L"  |  " + entries[i].source + L"  |  " + command;
        } else if (entries.empty() && i == 0) {
            line = L"No entries were found in the inspected locations.";
        }
        SetWindowTextW(g_startupRows[i], line.c_str());
    }
}

bool GetTempRoot(fs::path& root) {
    wchar_t buffer[MAX_PATH + 2]{};
    const DWORD length = GetTempPathW(static_cast<DWORD>(std::size(buffer)), buffer);
    if (length == 0 || length >= std::size(buffer)) return false;

    std::error_code error;
    root = fs::weakly_canonical(fs::path(buffer), error);
    if (error || root.empty() || !fs::is_directory(root, error) || error) return false;
    return true;
}

bool IsWithinTempRoot(const fs::path& root, const fs::path& file) {
    std::error_code error;
    const auto rootCanonical = fs::weakly_canonical(root, error);
    if (error) return false;
    const auto parentCanonical = fs::weakly_canonical(file.parent_path(), error);
    if (error) return false;

    auto rootText = rootCanonical.native();
    const auto parentText = parentCanonical.native();
    if (!rootText.empty() && rootText.back() != L'\\' && rootText.back() != L'/')
        rootText.push_back(L'\\');

    if (parentText.size() < rootText.size()) return false;
    return _wcsnicmp(parentText.c_str(), rootText.c_str(), rootText.size()) == 0 ||
           _wcsicmp(parentText.c_str(), rootCanonical.c_str()) == 0;
}

std::vector<TempFile> FindOldTempFiles(CleanupStats& stats) {
    std::vector<TempFile> files;
    stats = {};

    fs::path root;
    if (!GetTempRoot(root)) return files;

    const auto cutoff = Clock::now() - kFileAge;
    std::error_code error;
    fs::recursive_directory_iterator iterator(
        root, fs::directory_options::skip_permission_denied, error);
    const fs::recursive_directory_iterator end;

    while (iterator != end) {
        if (error) {
            error.clear();
            iterator.increment(error);
            continue;
        }

        const auto path = iterator->path();
        const auto status = iterator->symlink_status(error);
        if (error) {
            error.clear();
            iterator.increment(error);
            continue;
        }

        if (fs::is_symlink(status)) {
            iterator.disable_recursion_pending();
            iterator.increment(error);
            continue;
        }

        if (fs::is_regular_file(status) && IsWithinTempRoot(root, path)) {
            const auto modified = fs::last_write_time(path, error);
            if (!error) {
                const auto systemModified =
                    std::chrono::time_point_cast<Clock::duration>(
                        modified - fs::file_time_type::clock::now() + Clock::now());
                if (systemModified < cutoff) {
                    const auto size = fs::file_size(path, error);
                    if (!error) {
                        files.push_back({path, size});
                        ++stats.files;
                        stats.bytes += size;
                    }
                }
            }
            error.clear();
        }

        iterator.increment(error);
    }

    return files;
}

void ScanTempFolder() {
    CleanupStats stats{};
    (void)FindOldTempFiles(stats);
    if (g_cleanupInfo) {
        std::wstring message = L"Files older than 7 days: " +
            std::to_wstring(stats.files) + L"\nPotential space to reclaim: " +
            FormatBytes(stats.bytes);
        SetWindowTextW(g_cleanupInfo, message.c_str());
    }
    if (g_cleanupResult) {
        SetWindowTextW(g_cleanupResult, L"Scan complete. Nothing is deleted until you confirm.");
    }
}

void CleanTempFolder() {
    CleanupStats stats{};
    const auto files = FindOldTempFiles(stats);

    if (files.empty()) {
        MessageBoxW(g_window,
            L"No eligible files were found in your user TEMP folder.\n\n"
            L"Only files older than 7 days are considered.",
            L"Safe cleanup", MB_OK | MB_ICONINFORMATION);
        ScanTempFolder();
        return;
    }

    std::wstring prompt =
        L"PC Optimiser found " + std::to_wstring(stats.files) +
        L" file(s), totalling about " + FormatBytes(stats.bytes) + L".\n\n"
        L"Delete only these files from your user TEMP folder?\n"
        L"Files in use, newer files, folders and symbolic links are skipped.\n\n"
        L"This cannot be undone.";
    if (MessageBoxW(g_window, prompt.c_str(), L"Confirm safe cleanup",
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
        return;
    }

    fs::path root;
    if (!GetTempRoot(root)) {
        MessageBoxW(g_window, L"Could not safely resolve your TEMP folder.",
                    L"Cleanup cancelled", MB_OK | MB_ICONERROR);
        return;
    }

    std::size_t removed = 0;
    std::uint64_t reclaimed = 0;
    const auto cutoff = Clock::now() - kFileAge;

    for (const auto& item : files) {
        std::error_code error;
        const auto status = fs::symlink_status(item.path, error);
        if (error || !fs::is_regular_file(status) || fs::is_symlink(status) ||
            !IsWithinTempRoot(root, item.path)) {
            continue;
        }

        const auto modified = fs::last_write_time(item.path, error);
        if (error) continue;
        const auto systemModified =
            std::chrono::time_point_cast<Clock::duration>(
                modified - fs::file_time_type::clock::now() + Clock::now());
        if (systemModified >= cutoff) continue;

        const auto currentSize = fs::file_size(item.path, error);
        if (error) continue;
        if (fs::remove(item.path, error) && !error) {
            ++removed;
            reclaimed += currentSize;
        }
    }

    std::wstring result = L"Removed " + std::to_wstring(removed) +
        L" file(s). Reclaimed approximately " + FormatBytes(reclaimed) +
        L". Locked or inaccessible files were skipped.";
    ScanTempFolder();
    if (g_cleanupResult) SetWindowTextW(g_cleanupResult, result.c_str());

    MessageBoxW(g_window, result.c_str(), L"Cleanup finished",
                MB_OK | MB_ICONINFORMATION);
}

bool ConfirmChange(const wchar_t* title, const wchar_t* message) {
    return MessageBoxW(g_window, message, title,
        MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
}

std::wstring SettingsBackupPath() {
    std::vector<wchar_t> buffer(32768);
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer.data(),
                                                   static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size()) return {};
    const fs::path folder = fs::path(buffer.data()) / L"PCOptimiser";
    std::error_code error;
    fs::create_directories(folder, error);
    if (error) return {};
    return (folder / L"settings.ini").wstring();
}

bool SavePowerPlanBackup() {
    const std::wstring path = SettingsBackupPath();
    if (path.empty()) return false;
    if (GetPrivateProfileIntW(L"Restore", L"PowerPlanValid", 0, path.c_str()) == 1)
        return true;

    GUID* active = nullptr;
    if (PowerGetActiveScheme(nullptr, &active) != ERROR_SUCCESS || !active) return false;
    wchar_t guidText[64]{};
    const int written = StringFromGUID2(*active, guidText, static_cast<int>(std::size(guidText)));
    PowerFreeMemory(active);
    if (written == 0) return false;
    if (!WritePrivateProfileStringW(L"Restore", L"PowerPlanGuid", guidText, path.c_str()))
        return false;
    return WritePrivateProfileStringW(L"Restore", L"PowerPlanValid", L"1", path.c_str()) != FALSE;
}

bool SaveAnimationBackup() {
    const std::wstring path = SettingsBackupPath();
    if (path.empty()) return false;
    if (GetPrivateProfileIntW(L"Restore", L"AnimationsValid", 0, path.c_str()) == 1)
        return true;

    const std::array<UINT, 5> getActions{{
        SPI_GETUIEFFECTS, SPI_GETCLIENTAREAANIMATION, SPI_GETMENUANIMATION,
        SPI_GETCOMBOBOXANIMATION, SPI_GETTOOLTIPANIMATION
    }};
    for (std::size_t i = 0; i < getActions.size(); ++i) {
        BOOL value = FALSE;
        if (!SystemParametersInfoW(getActions[i], 0, &value, 0)) return false;
        const std::wstring key = L"Animation" + std::to_wstring(i);
        const std::wstring text = value ? L"1" : L"0";
        if (!WritePrivateProfileStringW(L"Restore", key.c_str(), text.c_str(), path.c_str()))
            return false;
    }
    return WritePrivateProfileStringW(L"Restore", L"AnimationsValid", L"1", path.c_str()) != FALSE;
}

DWORD ActivatePowerPlan(const GUID& plan) {
    if (!SavePowerPlanBackup()) return ERROR_WRITE_FAULT;
    return PowerSetActiveScheme(nullptr, &plan);
}

bool RestoreOriginalPowerPlan() {
    const std::wstring path = SettingsBackupPath();
    if (path.empty() ||
        GetPrivateProfileIntW(L"Restore", L"PowerPlanValid", 0, path.c_str()) != 1)
        return false;
    wchar_t guidText[64]{};
    GetPrivateProfileStringW(L"Restore", L"PowerPlanGuid", L"", guidText,
                             static_cast<DWORD>(std::size(guidText)), path.c_str());
    GUID original{};
    if (guidText[0] == L'\0' || FAILED(CLSIDFromString(guidText, &original))) return false;
    if (PowerSetActiveScheme(nullptr, &original) != ERROR_SUCCESS) return false;
    WritePrivateProfileStringW(L"Restore", L"PowerPlanValid", L"0", path.c_str());
    return true;
}

bool RestoreOriginalAnimations() {
    const std::wstring path = SettingsBackupPath();
    if (path.empty() ||
        GetPrivateProfileIntW(L"Restore", L"AnimationsValid", 0, path.c_str()) != 1)
        return false;

    const std::array<UINT, 5> setActions{{
        SPI_SETUIEFFECTS, SPI_SETCLIENTAREAANIMATION, SPI_SETMENUANIMATION,
        SPI_SETCOMBOBOXANIMATION, SPI_SETTOOLTIPANIMATION
    }};
    bool success = true;
    for (std::size_t i = 0; i < setActions.size(); ++i) {
        const std::wstring key = L"Animation" + std::to_wstring(i);
        const int saved = GetPrivateProfileIntW(L"Restore", key.c_str(), -1, path.c_str());
        if (saved != 0 && saved != 1) {
            success = false;
            continue;
        }
        BOOL value = saved ? TRUE : FALSE;
        if (!SystemParametersInfoW(setActions[i], 0, &value,
            SPIF_UPDATEINIFILE | SPIF_SENDCHANGE)) success = false;
    }
    if (success)
        WritePrivateProfileStringW(L"Restore", L"AnimationsValid", L"0", path.c_str());
    return success;
}

bool SetUiAnimations(bool enabled) {
    if (!SaveAnimationBackup()) return false;
    BOOL state = enabled ? TRUE : FALSE;
    constexpr UINT flags = SPIF_UPDATEINIFILE | SPIF_SENDCHANGE;
    const std::array<UINT, 5> actions{{
        SPI_SETUIEFFECTS,
        SPI_SETCLIENTAREAANIMATION,
        SPI_SETMENUANIMATION,
        SPI_SETCOMBOBOXANIMATION,
        SPI_SETTOOLTIPANIMATION
    }};
    bool success = true;
    for (const UINT action : actions) {
        if (!SystemParametersInfoW(action, 0, &state, flags)) success = false;
    }
    return success;
}

void ApplyAnimations(bool enabled) {
    const wchar_t* action = enabled ? L"Restore Windows animations?" : L"Reduce Windows animations?";
    const wchar_t* detail = enabled
        ? L"This turns Windows UI effects and animations back on for your user account.\n\nContinue?"
        : L"This turns off selected Windows UI animations and visual effects for your user account.\n\n"
          L"It may make the desktop feel more responsive, but it does not guarantee higher game FPS.\n\nContinue?";
    if (!ConfirmChange(action, detail)) return;

    if (SetUiAnimations(enabled)) {
        MessageBoxW(g_window,
            enabled ? L"Windows UI animations and effects were enabled." :
                      L"Selected Windows UI animations and effects were disabled.",
            L"PC Optimiser", MB_OK | MB_ICONINFORMATION);
    } else {
        MessageBoxW(g_window,
            L"Windows accepted some animation settings but rejected at least one.\n"
            L"Open Windows Settings to review your visual-effects preferences.",
            L"Some settings could not be changed", MB_OK | MB_ICONWARNING);
    }
}

void ApplyGamingProfile() {
    if (!ConfirmChange(L"Apply Gaming Profile?",
        L"This profile will:\n"
        L"  • Switch to the built-in High Performance power plan, if available.\n"
        L"  • Turn off selected Windows interface animations.\n\n"
        L"It will NOT kill apps, disable services, change drivers, edit the registry, or modify networking.\n"
        L"High Performance can increase heat, fan noise and battery drain.\n\nContinue?")) return;

    const DWORD powerResult = ActivatePowerPlan(kHighPerformancePlan);
    const bool uiResult = SetUiAnimations(false);
    std::wstring message;
    if (powerResult == ERROR_SUCCESS) {
        message += L"High Performance power plan: applied.\n";
    } else {
        message += L"High Performance power plan: unavailable or rejected by Windows (error ";
        message += std::to_wstring(powerResult) + L").\n";
    }
    message += uiResult ? L"Windows UI animation reduction: applied." :
                          L"Windows UI animation reduction: partly applied or unavailable.";
    MessageBoxW(g_window, message.c_str(), L"Gaming Profile result",
                MB_OK | (powerResult == ERROR_SUCCESS && uiResult ? MB_ICONINFORMATION : MB_ICONWARNING));
}

void EmptyRecycleBin() {
    if (!ConfirmChange(L"Permanent deletion warning",
        L"This permanently deletes every item currently in the Recycle Bin on all drives.\n\n"
        L"Deleted files cannot be restored from the Recycle Bin.\n\n"
        L"Make sure you do not need anything inside it. Continue?")) return;

    const HRESULT result = SHEmptyRecycleBinW(g_window, nullptr,
        SHERB_NOCONFIRMATION | SHERB_NOPROGRESSUI | SHERB_NOSOUND);
    if (SUCCEEDED(result)) {
        MessageBoxW(g_window, L"The Recycle Bin was emptied.", L"Cleanup complete",
                    MB_OK | MB_ICONINFORMATION);
    } else {
        wchar_t details[160]{};
        swprintf_s(details, L"Windows could not empty the Recycle Bin (error 0x%08lX).",
                   static_cast<unsigned long>(result));
        MessageBoxW(g_window, details, L"Recycle Bin unchanged", MB_OK | MB_ICONWARNING);
    }
}


std::wstring MouseBackupPath() {
    std::vector<wchar_t> buffer(32768);
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer.data(),
                                                  static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size()) return {};
    fs::path folder = fs::path(buffer.data()) / L"PCOptimiser";
    std::error_code error;
    fs::create_directories(folder, error);
    if (error) return {};
    return (folder / L"mouse-settings.ini").wstring();
}

bool LoadMouseBackup(int values[3], std::wstring& path) {
    path = MouseBackupPath();
    if (path.empty()) return false;
    if (GetPrivateProfileIntW(L"Mouse", L"BackupValid", 0, path.c_str()) != 1) return false;
    values[0] = GetPrivateProfileIntW(L"Mouse", L"Original0", -1, path.c_str());
    values[1] = GetPrivateProfileIntW(L"Mouse", L"Original1", -1, path.c_str());
    values[2] = GetPrivateProfileIntW(L"Mouse", L"Original2", -1, path.c_str());
    return values[0] >= 0 && values[0] <= 100 &&
           values[1] >= 0 && values[1] <= 100 &&
           values[2] >= 0 && values[2] <= 2;
}

bool SaveMouseBackup(const int values[3], const std::wstring& path) {
    for (int i = 0; i < 3; ++i) {
        const std::wstring key = L"Original" + std::to_wstring(i);
        const std::wstring value = std::to_wstring(values[i]);
        if (!WritePrivateProfileStringW(L"Mouse", key.c_str(), value.c_str(), path.c_str()))
            return false;
    }
    return WritePrivateProfileStringW(L"Mouse", L"BackupValid", L"1", path.c_str()) != FALSE;
}

void DisableMouseAcceleration() {
    if (!ConfirmChange(L"Experimental mouse setting",
        L"This disables Windows mouse pointer acceleration (Enhance pointer precision) for your user account.\n\n"
        L"Mouse movement may feel different, and aim sensitivity may change. This does not change mouse DPI.\n"
        L"PC Optimiser saves your current Windows pointer settings so you can restore them.\n\nApply this setting?")) return;

    int current[3]{};
    if (!SystemParametersInfoW(SPI_GETMOUSE, 0, current, 0)) {
        MessageBoxW(g_window, L"Windows did not return the current mouse settings.",
                    L"Mouse settings unchanged", MB_OK | MB_ICONWARNING);
        return;
    }

    std::wstring path = MouseBackupPath();
    if (path.empty()) {
        MessageBoxW(g_window, L"Could not create a local backup file. No mouse changes were made.",
                    L"Backup unavailable", MB_OK | MB_ICONERROR);
        return;
    }

    int existing[3]{};
    std::wstring existingPath;
    if (!LoadMouseBackup(existing, existingPath)) {
        if (current[2] != 0 && !SaveMouseBackup(current, path)) {
            MessageBoxW(g_window, L"Could not save your original pointer settings. No changes were made.",
                        L"Backup failed", MB_OK | MB_ICONERROR);
            return;
        }
    }

    int disabled[3] = {0, 0, 0};
    if (SystemParametersInfoW(SPI_SETMOUSE, 0, disabled,
                              SPIF_UPDATEINIFILE | SPIF_SENDCHANGE)) {
        MessageBoxW(g_window, L"Mouse acceleration is now disabled. Use Restore original mouse settings to revert.",
                    L"Mouse setting applied", MB_OK | MB_ICONINFORMATION);
        UpdateRestoreCenterSummary();
    } else {
        MessageBoxW(g_window, L"Windows could not change the mouse acceleration setting.",
                    L"Mouse setting unchanged", MB_OK | MB_ICONWARNING);
    }
}

void RestoreMouseSettings() {
    if (!ConfirmChange(L"Restore mouse settings",
        L"This restores the pointer thresholds and acceleration values PC Optimiser saved before disabling acceleration.\n\nContinue?")) return;

    int original[3]{};
    std::wstring path;
    if (!LoadMouseBackup(original, path)) {
        MessageBoxW(g_window, L"No saved mouse settings were found. Disable acceleration first to create a restore point.",
                    L"No backup found", MB_OK | MB_ICONINFORMATION);
        return;
    }

    if (SystemParametersInfoW(SPI_SETMOUSE, 0, original,
                              SPIF_UPDATEINIFILE | SPIF_SENDCHANGE)) {
        WritePrivateProfileStringW(L"Mouse", L"BackupValid", nullptr, path.c_str());
        MessageBoxW(g_window, L"Your saved mouse pointer settings have been restored.",
                    L"Mouse settings restored", MB_OK | MB_ICONINFORMATION);
        UpdateRestoreCenterSummary();
    } else {
        MessageBoxW(g_window, L"Windows could not restore the saved pointer settings.",
                    L"Restore failed", MB_OK | MB_ICONWARNING);
    }
}


void UpdateRestoreCenterSummary() {
    const std::wstring settingsPath = SettingsBackupPath();
    const bool powerAvailable = !settingsPath.empty() &&
        GetPrivateProfileIntW(L"Restore", L"PowerPlanValid", 0, settingsPath.c_str()) == 1;
    const bool animationsAvailable = !settingsPath.empty() &&
        GetPrivateProfileIntW(L"Restore", L"AnimationsValid", 0, settingsPath.c_str()) == 1;
    const std::wstring mousePath = MouseBackupPath();
    const bool mouseAvailable = !mousePath.empty() &&
        GetPrivateProfileIntW(L"Mouse", L"BackupValid", 0, mousePath.c_str()) == 1;

    if (g_restoreSummary) {
        std::wstring message =
            L"Original power plan backup: " + std::wstring(powerAvailable ? L"Available" : L"Not created") + L"\n" +
            L"Original Windows visual effects backup: " +
                std::wstring(animationsAvailable ? L"Available" : L"Not created") + L"\n" +
            L"Original mouse settings backup: " +
                std::wstring(mouseAvailable ? L"Available" : L"Not created") + L"\n\n" +
            L"Backups are stored locally under %LOCALAPPDATA%\\PCOptimiser. "
            L"Restore actions are enabled only when a saved original value exists.";
        SetWindowTextW(g_restoreSummary, message.c_str());
    }
}

void SetPowerPlan(const GUID& plan, const wchar_t* name) {
    const DWORD result = ActivatePowerPlan(plan);
    if (result == ERROR_SUCCESS) {
        std::wstring message = L"Windows switched to the " + std::wstring(name) +
            L" power plan.";
        MessageBoxW(g_window, message.c_str(), L"Power plan updated",
                    MB_OK | MB_ICONINFORMATION);
    } else {
        wchar_t details[160]{};
        swprintf_s(details, L"Windows could not activate this plan (error %lu).\n"
                             L"The plan may not be available on this device.",
                   result);
        MessageBoxW(g_window, details, L"Power plan unchanged",
                    MB_OK | MB_ICONWARNING);
    }
}

void CreateInterface() {
    // Dashboard
    AddLabel(Page::Dashboard, L"Overview", 250, 96, 600, 42, g_titleFont);
    AddLabel(Page::Dashboard, L"Live system readings. Values are informational, not benchmark scores.",
             250, 139, 650, 28, g_smallFont, true);
    AddLabel(Page::Dashboard, L"CPU activity", 270, 194, 180, 26, g_bodyFont, true);
    g_cpuValue = AddLabel(Page::Dashboard, L"—", 270, 228, 185, 48, g_valueFont);
    AddLabel(Page::Dashboard, L"Memory", 495, 194, 180, 26, g_bodyFont, true);
    g_memoryValue = AddLabel(Page::Dashboard, L"—", 495, 228, 205, 48, g_valueFont);
    AddLabel(Page::Dashboard, L"System drive (C:)", 720, 194, 190, 26, g_bodyFont, true);
    g_diskValue = AddLabel(Page::Dashboard, L"—", 720, 228, 200, 48, g_valueFont);
    AddLabel(Page::Dashboard, L"Quick actions", 250, 330, 400, 34, g_headingFont);
    AddButton(Page::Dashboard, ID_REDUCE_ANIMATIONS, L"Reduce animations", 250, 386, 190, 48);
    AddButton(Page::Dashboard, ID_GAME_PROFILE, L"Gaming profile", 458, 386, 190, 48);
    AddButton(Page::Dashboard, ID_CLEAN, L"Safe cleanup", 666, 386, 190, 48);
    AddLabel(Page::Dashboard,
        L"Safety first: no network adapter tweaks, registry cleaners, service disabling or forced process kills.",
        250, 472, 680, 46, g_smallFont, true);
    g_systemInfo = AddLabel(Page::Dashboard, L"Loading hardware and Windows details...",
        250, 548, 700, 92, g_smallFont, true);

    // Gaming
    AddLabel(Page::Gaming, L"Gaming", 250, 96, 600, 42, g_titleFont);
    AddLabel(Page::Gaming, L"Applyable gaming tweaks", 250, 195, 360, 32, g_headingFont);
    AddLabel(Page::Gaming,
        L"Gaming Profile combines the High Performance plan (when available) with fewer Windows UI animations.\n"
        L"These are reversible Windows settings; they do not alter games, GPU drivers or network adapters.",
        250, 235, 690, 60, g_bodyFont, true);
    AddButton(Page::Gaming, ID_GAME_PROFILE, L"Apply Gaming Profile", 250, 320, 250, 48);
    AddLabel(Page::Gaming, L"Desktop visual effects", 250, 410, 300, 30, g_headingFont);
    AddButton(Page::Gaming, ID_REDUCE_ANIMATIONS, L"Reduce animations", 250, 454, 220, 48);
    AddButton(Page::Gaming, ID_RESTORE_ANIMATIONS, L"Restore animations", 490, 454, 220, 48);
    AddLabel(Page::Gaming,
        L"Note: UI animation changes mainly affect desktop responsiveness, not 3D rendering FPS.",
        250, 525, 680, 42, g_smallFont, true);

    // Cleanup
    AddLabel(Page::Cleanup, L"Safe cleanup", 250, 96, 600, 42, g_titleFont);
    AddLabel(Page::Cleanup, L"Scans only your Windows user TEMP folder. It does not touch browser profiles or system folders.",
             250, 139, 680, 44, g_smallFont, true);
    g_cleanupInfo = AddLabel(Page::Cleanup,
        L"Run a scan to estimate how much old temporary data can be removed.",
        250, 227, 680, 58, g_headingFont);
    AddButton(Page::Cleanup, ID_SCAN, L"Scan temporary files", 250, 322, 220, 48);
    AddButton(Page::Cleanup, ID_CLEAN, L"Review and clean", 490, 322, 220, 48);
    AddButton(Page::Cleanup, ID_EMPTY_RECYCLE, L"Empty Recycle Bin", 250, 397, 220, 48);
    g_cleanupResult = AddLabel(Page::Cleanup,
        L"Only files older than 7 days are eligible. You must confirm before deletion.",
        250, 466, 680, 60, g_bodyFont, true);
    AddLabel(Page::Cleanup,
        L"Recycle Bin emptying is permanent and has a separate warning. TEMP cleanup skips locked files.",
        250, 535, 680, 42, g_smallFont, true);

    // Processes
    AddLabel(Page::Monitor, L"Process monitor", 250, 96, 600, 42, g_titleFont);
    AddLabel(Page::Monitor,
        L"Read-only view of the largest readable process memory footprints. PC Optimiser never closes processes.",
        250, 139, 680, 44, g_smallFont, true);
    g_processSummary = AddLabel(Page::Monitor, L"Collecting process information...",
        250, 195, 680, 30, g_bodyFont, true);
    for (std::size_t i = 0; i < g_processRows.size(); ++i) {
        g_processRows[i] = AddLabel(Page::Monitor, L"", 260, 238 + static_cast<int>(i) * 38,
                                    670, 32, g_bodyFont);
    }
    AddButton(Page::Monitor, ID_REFRESH_MONITOR, L"Refresh process list", 250, 560, 230, 46);
    AddLabel(Page::Monitor,
        L"Some protected or elevated processes cannot be inspected without permissions and are skipped.",
        250, 620, 680, 38, g_smallFont, true);

    // Storage
    AddLabel(Page::Storage, L"Storage overview", 250, 96, 600, 42, g_titleFont);
    AddLabel(Page::Storage,
        L"Read-only storage information for fixed local drives. No files are changed on this page.",
        250, 139, 680, 42, g_smallFont, true);
    g_storageSummary = AddLabel(Page::Storage, L"Detecting drives...",
        250, 195, 680, 30, g_bodyFont, true);
    for (std::size_t i = 0; i < g_driveRows.size(); ++i) {
        g_driveRows[i] = AddLabel(Page::Storage, L"", 260, 238 + static_cast<int>(i) * 42,
                                  670, 34, g_bodyFont);
    }
    AddButton(Page::Storage, ID_REFRESH_STORAGE, L"Refresh drive information", 250, 585, 260, 46);

    // Advanced
    AddLabel(Page::Advanced, L"Advanced", 250, 96, 600, 42, g_titleFont);
    AddLabel(Page::Advanced, L"Power plan controls", 250, 169, 400, 34, g_headingFont);
    AddLabel(Page::Advanced,
        L"WARNING: High Performance may increase heat, fan noise and battery drain. "
        L"Use it only when appropriate; availability depends on your PC.",
        250, 211, 680, 62, g_bodyFont, true);
    AddButton(Page::Advanced, ID_HIGH_PERFORMANCE, L"Enable High Performance", 250, 300, 250, 48);
    AddButton(Page::Advanced, ID_BALANCED, L"Restore Balanced", 520, 300, 220, 48);
    AddButton(Page::Advanced, ID_POWER_SAVER, L"Enable Power Saver", 250, 374, 250, 48);
    AddLabel(Page::Advanced,
        L"These controls use built-in Windows power plans. No registry values, services, "
        L"network settings, startup entries or security settings are modified.",
        250, 432, 680, 42, g_smallFont, true);
    AddLabel(Page::Advanced, L"Experimental: mouse acceleration", 250, 492, 520, 28, g_headingFont);
    AddLabel(Page::Advanced,
        L"Changes pointer feel. Original pointer thresholds are backed up in your LocalAppData folder before applying.",
        250, 524, 680, 38, g_smallFont, true);
    AddButton(Page::Advanced, ID_MOUSE_ACCEL_OFF, L"Disable acceleration", 250, 573, 220, 46);
    AddButton(Page::Advanced, ID_MOUSE_ACCEL_RESTORE, L"Restore saved mouse settings", 490, 573, 270, 46);

    // Startup Analyzer — read-only inspection of common Windows locations.
    AddLabel(Page::Startup, L"Startup analyzer", 250, 96, 600, 42, g_titleFont);
    AddLabel(Page::Startup,
        L"Inspects common per-user and all-user Run keys plus Startup folders. Nothing is disabled or changed.",
        250, 139, 700, 44, g_smallFont, true);
    g_startupSummary = AddLabel(Page::Startup, L"Scanning startup locations...",
        250, 195, 700, 30, g_bodyFont, true);
    for (std::size_t i = 0; i < g_startupRows.size(); ++i) {
        g_startupRows[i] = AddLabel(Page::Startup, L"", 255,
            236 + static_cast<int>(i) * 42, 700, 38, g_smallFont);
    }
    AddButton(Page::Startup, ID_REFRESH_STARTUP, L"Rescan startup locations", 250, 585, 270, 46);
    AddLabel(Page::Startup,
        L"Recommendations are informational only. This build does not disable startup items or edit the registry.",
        250, 642, 700, 34, g_smallFont, true);

    // Restore Center.
    AddLabel(Page::Restore, L"Restore center", 250, 96, 600, 42, g_titleFont);
    AddLabel(Page::Restore,
        L"Original settings are backed up before supported tweaks are applied.",
        250, 139, 700, 34, g_smallFont, true);
    g_restoreSummary = AddLabel(Page::Restore, L"Checking local backups...",
        250, 205, 700, 120, g_bodyFont);
    AddButton(Page::Restore, ID_RESTORE_POWER, L"Restore previous power plan", 250, 360, 280, 48);
    AddButton(Page::Restore, ID_RESTORE_ORIGINAL_EFFECTS, L"Restore previous visual effects", 550, 360, 300, 48);
    AddButton(Page::Restore, ID_MOUSE_ACCEL_RESTORE, L"Restore saved mouse settings", 250, 430, 280, 48);
    AddLabel(Page::Restore,
        L"Each restore action asks for confirmation. A backup is marked restored only after Windows accepts the operation.",
        250, 510, 700, 54, g_smallFont, true);
}

void DrawOwnerButton(const DRAWITEMSTRUCT* item) {
    if (!item || item->CtlType != ODT_BUTTON) return;

    const int id = static_cast<int>(item->CtlID);
    const bool nav = id >= ID_NAV_DASH && id <= ID_NAV_RESTORE;
    const bool activeNav =
        (id == ID_NAV_DASH && g_page == Page::Dashboard) ||
        (id == ID_NAV_GAMING && g_page == Page::Gaming) ||
        (id == ID_NAV_CLEANUP && g_page == Page::Cleanup) ||
        (id == ID_NAV_MONITOR && g_page == Page::Monitor) ||
        (id == ID_NAV_STORAGE && g_page == Page::Storage) ||
        (id == ID_NAV_ADVANCED && g_page == Page::Advanced) ||
        (id == ID_NAV_STARTUP && g_page == Page::Startup) ||
        (id == ID_NAV_RESTORE && g_page == Page::Restore);
    const bool primary = id == ID_CLEAN || id == ID_SCAN ||
                         id == ID_HIGH_PERFORMANCE || id == ID_GAME_PROFILE ||
                         id == ID_REDUCE_ANIMATIONS || id == ID_EMPTY_RECYCLE;
    const bool pressed = (item->itemState & ODS_SELECTED) != 0;

    COLORREF fill = RGB(37, 43, 54);
    if (nav) fill = activeNav ? RGB(45, 91, 145) : RGB(27, 32, 42);
    else if (primary) fill = RGB(42, 105, 165);
    if (pressed) fill = RGB(31, 77, 121);
    else if ((item->itemState & ODS_HOTLIGHT) != 0) fill = RGB(51, 63, 82);

    HBRUSH brush = CreateSolidBrush(fill);
    HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(item->hDC, brush));
    HPEN pen = CreatePen(PS_SOLID, 1, fill);
    HPEN oldPen = static_cast<HPEN>(SelectObject(item->hDC, pen));
    const RECT rect = item->rcItem;
    RoundRect(item->hDC, rect.left, rect.top, rect.right, rect.bottom, 12, 12);
    SelectObject(item->hDC, oldBrush);
    SelectObject(item->hDC, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);

    wchar_t text[128]{};
    GetWindowTextW(item->hwndItem, text, static_cast<int>(std::size(text)));
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, RGB(241, 244, 249));
    HGDIOBJ oldFont = SelectObject(item->hDC, nav ? g_smallFont : g_bodyFont);
    RECT textRect = rect;
    DrawTextW(item->hDC, text, -1, &textRect,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(item->hDC, oldFont);

    if ((item->itemState & ODS_FOCUS) != 0) {
        RECT focus = rect;
        InflateRect(&focus, -5, -5);
        DrawFocusRect(item->hDC, &focus);
    }
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        g_window = window;
        g_backgroundBrush = CreateSolidBrush(RGB(19, 23, 31));
        g_titleFont = MakeFont(30, FW_SEMIBOLD);
        g_headingFont = MakeFont(21, FW_SEMIBOLD);
        g_bodyFont = MakeFont(16, FW_NORMAL);
        g_smallFont = MakeFont(14, FW_NORMAL);
        g_valueFont = MakeFont(28, FW_SEMIBOLD);
        AddNavigationButtons();
        CreateInterface();
        ShowPage(Page::Dashboard);
        SetTimer(window, TIMER_STATS, 1000, nullptr);
        SetTimer(window, TIMER_MONITOR, 8000, nullptr);
        SetTimer(window, TIMER_STORAGE, 10000, nullptr);
        UpdateSystemStats();
        UpdateProcessMonitor();
        UpdateDriveOverview();
        return 0;

    case WM_GETMINMAXINFO: {
        auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
        info->ptMinTrackSize.x = 950;
        info->ptMinTrackSize.y = 680;
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window, &paint);
        RECT client{};
        GetClientRect(window, &client);
        HBRUSH background = CreateSolidBrush(RGB(19, 23, 31));
        FillRect(dc, &client, background);
        DeleteObject(background);

        RECT sidebar{0, 0, 218, client.bottom};
        HBRUSH sideBrush = CreateSolidBrush(RGB(15, 19, 26));
        FillRect(dc, &sidebar, sideBrush);
        DeleteObject(sideBrush);

        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(239, 243, 249));
        HGDIOBJ oldFont = SelectObject(dc, g_titleFont);
        RECT brand{24, 32, 198, 76};
        DrawTextW(dc, L"PC OPTIMISER", -1, &brand, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, oldFont);
        SetTextColor(dc, RGB(130, 154, 181));
        RECT subBrand{25, 78, 200, 104};
        DrawTextW(dc, L"SAFE WINDOWS TOOLS", -1, &subBrand, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        RECT separator{217, 0, 219, client.bottom};
        HBRUSH lineBrush = CreateSolidBrush(RGB(39, 46, 58));
        FillRect(dc, &separator, lineBrush);

        RECT content{232, 78, client.right - 20, client.bottom - 20};
        HBRUSH panelBrush = CreateSolidBrush(RGB(24, 29, 39));
        HPEN panelPen = CreatePen(PS_SOLID, 1, RGB(39, 46, 58));
        HGDIOBJ oldBrush = SelectObject(dc, panelBrush);
        HGDIOBJ oldPen = SelectObject(dc, panelPen);
        RoundRect(dc, content.left, content.top, content.right, content.bottom, 18, 18);
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(panelBrush);
        DeleteObject(panelPen);

        if (g_page == Page::Dashboard) {
            const int top = 178;
            for (int x : {250, 475, 700}) {
                RECT card{x, top, x + 205, top + 125};
                HBRUSH cardBrush = CreateSolidBrush(RGB(31, 37, 49));
                FillRect(dc, &card, cardBrush);
                DeleteObject(cardBrush);
                FrameRect(dc, &card, lineBrush);
            }
            auto drawGraph = [dc](RECT area, const std::array<int, 60>& samples, COLORREF color) {
                HPEN gridPen = CreatePen(PS_SOLID, 1, RGB(49, 57, 71));
                HGDIOBJ oldGrid = SelectObject(dc, gridPen);
                MoveToEx(dc, area.left, area.top + (area.bottom - area.top) / 2, nullptr);
                LineTo(dc, area.right, area.top + (area.bottom - area.top) / 2);
                SelectObject(dc, oldGrid);
                DeleteObject(gridPen);
                if (g_sampleCount < 2) return;

                POINT points[60]{};
                const std::size_t first = (g_sampleIndex + samples.size() - g_sampleCount) % samples.size();
                for (std::size_t i = 0; i < g_sampleCount; ++i) {
                    const int value = (std::clamp)(samples[(first + i) % samples.size()], 0, 100);
                    points[i].x = area.left + static_cast<LONG>(
                        i * static_cast<std::size_t>(area.right - area.left - 1) / (g_sampleCount - 1));
                    points[i].y = area.bottom - 1 - static_cast<LONG>(
                        value * (area.bottom - area.top - 2) / 100);
                }
                HPEN graphPen = CreatePen(PS_SOLID, 2, color);
                HGDIOBJ oldGraph = SelectObject(dc, graphPen);
                Polyline(dc, points, static_cast<int>(g_sampleCount));
                SelectObject(dc, oldGraph);
                DeleteObject(graphPen);
            };
            drawGraph(RECT{270, 278, 445, 296}, g_cpuSamples, RGB(77, 166, 235));
            drawGraph(RECT{495, 278, 670, 296}, g_memorySamples, RGB(92, 195, 157));
        }
        DeleteObject(lineBrush);
        EndPaint(window, &paint);
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        HWND control = reinterpret_cast<HWND>(lParam);
        SetBkMode(dc, TRANSPARENT);
        const bool muted = std::find(g_mutedLabels.begin(), g_mutedLabels.end(), control)
                           != g_mutedLabels.end();
        SetTextColor(dc, muted ? RGB(157, 168, 185) : RGB(235, 239, 246));
        return reinterpret_cast<LRESULT>(g_backgroundBrush);
    }

    case WM_DRAWITEM:
        DrawOwnerButton(reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
        return TRUE;

    case WM_TIMER:
        if (wParam == TIMER_STATS) UpdateSystemStats();
        else if (wParam == TIMER_MONITOR && g_page == Page::Monitor) UpdateProcessMonitor();
        else if (wParam == TIMER_STORAGE && g_page == Page::Storage) UpdateDriveOverview();
        return 0;

    case WM_COMMAND: {
        const int id = LOWORD(wParam);
        switch (id) {
        case ID_NAV_DASH: ShowPage(Page::Dashboard); break;
        case ID_NAV_GAMING: ShowPage(Page::Gaming); break;
        case ID_NAV_CLEANUP: ShowPage(Page::Cleanup); break;
        case ID_NAV_MONITOR: ShowPage(Page::Monitor); break;
        case ID_NAV_STORAGE: ShowPage(Page::Storage); break;
        case ID_NAV_ADVANCED: ShowPage(Page::Advanced); break;
        case ID_NAV_STARTUP: ShowPage(Page::Startup); break;
        case ID_NAV_RESTORE: ShowPage(Page::Restore); break;
        case ID_REDUCE_ANIMATIONS:
            ApplyAnimations(false);
            break;
        case ID_RESTORE_ANIMATIONS:
            ApplyAnimations(true);
            break;
        case ID_GAME_PROFILE:
            ApplyGamingProfile();
            break;
        case ID_SCAN:
            ScanTempFolder();
            break;
        case ID_CLEAN:
            CleanTempFolder();
            break;
        case ID_EMPTY_RECYCLE:
            EmptyRecycleBin();
            break;
        case ID_HIGH_PERFORMANCE:
            if (ConfirmChange(L"Advanced power setting",
                L"High Performance can increase heat, fan noise and battery drain.\n\n"
                L"Use this only when appropriate, preferably while plugged in.\n\nApply it?")) {
                SetPowerPlan(kHighPerformancePlan, L"High Performance");
            }
            break;
        case ID_BALANCED:
            if (ConfirmChange(L"Restore Balanced power plan",
                L"This switches Windows to its built-in Balanced power plan.\n\nContinue?")) {
                SetPowerPlan(kBalancedPlan, L"Balanced");
            }
            break;
        case ID_POWER_SAVER:
            if (ConfirmChange(L"Enable Power Saver",
                L"Power Saver can reduce performance to extend battery life.\n\n"
                L"Do not use this profile when you want maximum gaming performance.\n\nContinue?")) {
                SetPowerPlan(kPowerSaverPlan, L"Power Saver");
            }
            break;
        case ID_MOUSE_ACCEL_OFF:
            DisableMouseAcceleration();
            break;
        case ID_MOUSE_ACCEL_RESTORE:
            RestoreMouseSettings();
            break;
        case ID_REFRESH_MONITOR:
            UpdateProcessMonitor();
            break;
        case ID_REFRESH_STORAGE:
            UpdateDriveOverview();
            break;
        case ID_REFRESH_STARTUP:
            UpdateStartupOverview();
            break;
        case ID_RESTORE_POWER:
            if (ConfirmChange(L"Restore previous power plan",
                L"This restores the power plan that was active before PC Optimiser first changed it.\n\nContinue?")) {
                if (RestoreOriginalPowerPlan()) {
                    MessageBoxW(g_window, L"The previous power plan was restored.", L"Restore complete",
                        MB_OK | MB_ICONINFORMATION);
                } else {
                    MessageBoxW(g_window, L"No valid saved power-plan backup was found or Windows rejected the restore.",
                        L"Restore unavailable", MB_OK | MB_ICONWARNING);
                }
                UpdateRestoreCenterSummary();
            }
            break;
        case ID_RESTORE_ORIGINAL_EFFECTS:
            if (ConfirmChange(L"Restore previous Windows visual effects",
                L"This restores the five Windows animation and interface-effect values backed up before PC Optimiser changed them.\n\nContinue?")) {
                if (RestoreOriginalAnimations()) {
                    MessageBoxW(g_window, L"The saved Windows visual-effect settings were restored.",
                        L"Restore complete", MB_OK | MB_ICONINFORMATION);
                } else {
                    MessageBoxW(g_window, L"No valid visual-effect backup was found or Windows rejected at least one setting.",
                        L"Restore unavailable", MB_OK | MB_ICONWARNING);
                }
                UpdateRestoreCenterSummary();
            }
            break;
        }
        return 0;
    }

    case WM_DESTROY:
        KillTimer(window, TIMER_STATS);
        KillTimer(window, TIMER_MONITOR);
        KillTimer(window, TIMER_STORAGE);
        for (HFONT font : {g_titleFont, g_headingFont, g_bodyFont, g_smallFont, g_valueFont})
            if (font) DeleteObject(font);
        if (g_backgroundBrush) DeleteObject(g_backgroundBrush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    g_instance = instance;

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    windowClass.lpszClassName = kClassName;

    if (!RegisterClassExW(&windowClass)) {
        MessageBoxW(nullptr, L"Could not register the application window.",
                    L"PC Optimiser", MB_OK | MB_ICONERROR);
        return 1;
    }

    HWND window = CreateWindowExW(0, kClassName, L"PC Optimiser",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1080, 760,
        nullptr, nullptr, instance, nullptr);
    if (!window) {
        MessageBoxW(nullptr, L"Could not create the application window.",
                    L"PC Optimiser", MB_OK | MB_ICONERROR);
        return 1;
    }

    ShowWindow(window, showCommand);
    UpdateWindow(window);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}
