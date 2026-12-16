#if !defined(_M_IX86)
#error TVBE requires the x86 Native Tools Command Prompt.
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <xinput.h>
#include <bcrypt.h>
#include <filesystem>
#include <vector>
#include <string>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace fs = std::filesystem;
using namespace std;

static float fps = 60;
static bool analogue, border;
static HWND framed;
static fs::path docs, root, ini;
static vector<fs::path> slots;

static bool verified() {
    wchar_t file[MAX_PATH] = {};
    if (!GetModuleFileNameW(nullptr, file, MAX_PATH))
        return false;
    if (fs::file_size(file) != 4093952)
        return false;
    vector<unsigned char> b(4093952);
    if (!ifstream(fs::path(file), ios::binary).read((char *)b.data(), b.size()))
        return false;
    unsigned char hash[32];
    BCRYPT_ALG_HANDLE h{};
    if (BCryptOpenAlgorithmProvider(&h, BCRYPT_SHA256_ALGORITHM, nullptr, 0))
        return false;
    auto ret = BCryptHash(h, nullptr, 0, b.data(), (ULONG)b.size(), hash, 32);
    BCryptCloseAlgorithmProvider(h, 0);
    return ret == 0 && !memcmp(hash,
                               "\x33\xd9\xfc\xf6\x7b\x01\xef\x76\x73\xc7\xe8\x18\x69\x3d\xfc\x20\x7f\x30"
                               "\x16\x4b\x9e\xa0\x15\x6e\xf5\xff\xf9\xe0\xcb\x8d\x85\x85",
                               32);
}

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Gaming.Input.h>
#include <mutex>
#include "storage.h"
#include "gamepad.h"

#include "input.h"
static DWORD routedIndex(DWORD i) {
    if (i || !InterlockedCompareExchange(&configured, 0, 0))
        return i;
    Pad p = current();
    return p.connected && p.id >= 0 && p.id < 4 ? DWORD(p.id) : MAXDWORD;
}
extern "C" DWORD WINAPI TVSet(DWORD i, XINPUT_VIBRATION *s) {
    i = routedIndex(i);
    return i == MAXDWORD ? ERROR_DEVICE_NOT_CONNECTED : XInputSetState(i, s);
}
// Required by the legacy XInput 1.3 export table.
#pragma warning(push)
#pragma warning(disable : 4995)
extern "C" void WINAPI TVEnable(BOOL v) { XInputEnable(v); }
#pragma warning(pop)
extern "C" DWORD WINAPI TVBattery(DWORD i, BYTE d, XINPUT_BATTERY_INFORMATION *b) {
    i = routedIndex(i);
    return i == MAXDWORD ? ERROR_DEVICE_NOT_CONNECTED : XInputGetBatteryInformation(i, d, b);
}
extern "C" DWORD WINAPI TVKey(DWORD i, DWORD d, XINPUT_KEYSTROKE *b) {
    i = routedIndex(i);
    return i == MAXDWORD ? ERROR_DEVICE_NOT_CONNECTED : XInputGetKeystroke(i, d, b);
}
#ifdef TVBE_TEST
static int dummy[0x2000000 / 4]{};
static int &game(uintptr_t va) { return dummy[va / 4]; }
#else
static int &game(uintptr_t va) { return *reinterpret_cast<int *>(va); }
#endif
#include "display.h"
#include "adapter.h"
#include "live_display.h"
static void loadSelected() {
    if (selectedDevice >= 4) {
        lastXbox = clamp(pref(L"LastPad", -1), -1, 3);
        profile(backupMapping, lastXbox, false);
    }
    Pad p = sample(selectedDevice);
    int id = resolved(selectedDevice, p);
    profile(padCfg, id, false);
    activeSection = section(id);
    connectedLast = p.connected;
}
// Playback snapshots this aligned pointer once per buffer. The game still
// reads and writes its own mixer settings at the original address.
static constexpr array<float, 24> stereoMix = {.5f, 0, .25f, .25f, 0, .5f, .25f, .25f};
static constexpr array<float, 24> monoMix = {.25f, .25f, .25f, .25f, .25f, .25f, .25f, .25f};
static constexpr LONG nativeMix = 0x7c36f8;
alignas(4) static volatile LONG playbackMix = nativeMix;
#include "audio.h"
static void activate(const Preferences &cfg) {
    InterlockedExchange(&requestedRate, cfg.rate);
    InterlockedExchange(&playbackMix, cfg.playback == 0 ? LONG(uintptr_t(monoMix.data())) :
                                      cfg.playback == 1 ? LONG(uintptr_t(stereoMix.data())) : nativeMix);
    fps = float(cfg.limit);
    analogue = cfg.pad;
    pollControllers(analogue);
    InterlockedExchange(&configured, analogue);
}
static void __fastcall frame(void *self, void *, float dt) {
    reinterpret_cast<void(__thiscall *)(void *, float)>(0x4084f0)(self, dt);
    HWND w = GetForegroundWindow();
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    {
        unique_lock<mutex> guard(deviceLock, try_to_lock);
        if (guard && analogue) {
            try {
                pollControllers(pid == GetCurrentProcessId());
            } catch (...) {
                publish(Pad{});
                connectedLast = false;
            }
        }
    }
    if (pid != GetCurrentProcessId())
        return;
#ifndef TVBE_TEST
    serviceDisplay(w);
#endif
    static ULONGLONG checkAt;
    if (border && !IsIconic(w) && (w != framed || GetTickCount64() >= checkAt)) {
        checkAt = GetTickCount64() + 750;
        wchar_t title[96] = {};
        GetWindowTextW(w, title, 96);
        if (!wcscmp(title, L"Terminal Velocity Boosted Edition")) {
            LONG style = GetWindowLongW(w, GWL_STYLE);
            RECT actual{};
            MONITORINFO info{sizeof(info)};
            if (!GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &info))
                return;
            auto r = info.rcMonitor;
            LONG desired = (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP;
            if (desired == style && GetWindowRect(w, &actual) && EqualRect(&actual, &r)) {
                framed = w;
                return;
            }
            if (style != desired)
                SetWindowLongW(w, GWL_STYLE, desired);
            if (SetWindowPos(w, 0, r.left, r.top, r.right - r.left, r.bottom - r.top,
                             SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE))
                framed = w;
        }
    }
}
#include "backups.h"
#include "menu.h"
// All supported edits lie within a single memory region.
static bool unsafeProtection = false;
static bool change(uintptr_t site, const void *bytes, size_t length) {
    BYTE before[96];
    auto dest = (void *)site;
    MEMORY_BASIC_INFORMATION region{};
    if (!length || length > sizeof before || !VirtualQuery(dest, &region, sizeof region) ||
        site + length > uintptr_t(region.BaseAddress) + region.RegionSize)
        return false;
    memcpy(before, dest, length);
    DWORD original = 0, ignored = 0;
    if (!VirtualProtect(dest, length, PAGE_EXECUTE_READWRITE, &original))
        return false;
    auto restore = [&]() {
        MEMORY_BASIC_INFORMATION check{};
        return VirtualProtect(dest, length, original, &ignored) &&
               VirtualQuery(dest, &check, sizeof check) && check.Protect == original;
    };
    memcpy(dest, bytes, length);
    bool flushed = FlushInstructionCache(GetCurrentProcess(), dest, length) != FALSE;
    if (restore() && flushed)
        return true;
    // Keep the original protection across the retry, including a failed flush.
    bool rewritable = VirtualProtect(dest, length, PAGE_EXECUTE_READWRITE, &ignored) != FALSE;
    if (rewritable)
        memcpy(dest, before, length);
    bool reverted = rewritable && FlushInstructionCache(GetCurrentProcess(), dest, length);
    if (!restore() || !reverted)
        unsafeProtection = true;
    return false;
}
#include "patches.h"
static int __cdecl options() {
    auto stock = reinterpret_cast<int(__cdecl *)()>(0x566060);
    try {
        if (!verified())
            return stock();
        wchar_t buf[MAX_PATH] = {};
        if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, buf)))
            return stock();
        docs = fs::path(buf) / L"Terminal_Velocity_Boosted_Edition";
        if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, buf)))
            return stock();
        root = fs::path(buf) / L"TVBE";
        ini = root / L"profile.ini";
        try {
            rollbackSettings();
        } catch (...) {
            MessageBoxW(nullptr,
                        L"Close programs using the settings files and restart to finish recovery.",
                        L"TVBE", MB_OK);
            return 0;
        }
        if (GetKeyState(VK_SHIFT) & 0x8000) {
            if (pref(L"Restore", 0)) {
                try {
                    setpref(L"Restore", 0);
                } catch (...) {
                    MessageBoxW(nullptr,
                                L"The profile is locked. Skipping the pending reset for this launch.",
                                L"TVBE", MB_OK);
                }
            }
            return stock();
        }
        try {
            if (pref(L"Restore", 0)) {
                restoreSettings();
                MessageBoxW(
                    nullptr,
                    L"Original settings restored. Remove the TVBE DLL to return to the original game.",
                    L"TVBE", MB_OK);
                return 0;
            }
        } catch (...) {
            if (!fs::exists(root / L"restore-pending")) {
                MessageBoxW(nullptr,
                            L"Could not restore settings. Starting with the original game options. Hold "
                            L"Shift at startup to bypass a pending reset.",
                            L"TVBE", MB_OK);
                return stock();
            }
            MessageBoxW(
                nullptr,
                L"Settings recovery is incomplete. Close programs using the settings files and restart.",
                L"TVBE", MB_OK);
            return 0;
        }
        rolling = pref(L"Rolling", 0) != 0;
        try {
            snapshot(false, true);
        } catch (...) {
            backupError = true;
        }
        primary.detect();
        int adapter = primaryAdapter();
        if (adapter < 0) {
            MessageBoxW(
                nullptr,
                L"Could not match the primary display. Starting with the game's display options.",
                L"TVBE", MB_OK);
            return stock();
        }
        cfg = Preferences::load();
        selectedDevice = clamp(pref(L"Device", 0), 0, 20) - 1;
        loadSelected();
        auto patches = plan(cfg.mode != 1);
        if (!patches.valid()) {
            MessageBoxW(nullptr, L"Game code differs from the expected build. TVBE disabled.", L"TVBE",
                        MB_OK);
            return stock();
        }

        int saved[] = {game(0x7d158c), game(0x7d1590), game(0xe984d4), game(0x142c630), game(0x7d150c)};
        game(0x7d158c) = cfg.resolution.width;
        game(0x7d1590) = cfg.resolution.height;
        game(0xe984d4) = cfg.mode != 1;
        game(0x142c630) = adapter;
        game(0x7d150c) = 0;
        recordDisplay(selectedDisplay());
        if (!stock())
            return 0;
        try {
            if (patches.apply(change)) {
                activate(cfg);
                return 1;
            }
            if (unsafeProtection)
                throw runtime_error("protection");
        } catch (...) {
            MessageBoxW(nullptr,
                        L"TVBE could not finish initialization safely. Please restart the game.",
                        L"TVBE", MB_OK);
            return 0;
        }
        game(0x7d158c) = saved[0];
        game(0x7d1590) = saved[1];
        game(0xe984d4) = saved[2];
        game(0x142c630) = saved[3];
        game(0x7d150c) = saved[4];
        MessageBoxW(nullptr,
                    L"TVBE could not install the game changes. Starting with the original options.",
                    L"TVBE", MB_OK);
        return stock();
    } catch (...) {
        MessageBoxW(nullptr, L"Could not prepare backups. Starting with original video options.",
                    L"TVBE", MB_OK);
        return stock();
    }
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {

        auto base = (BYTE *)GetModuleHandleW(nullptr);
        if ((uintptr_t)base != 0x400000)
            return TRUE;
        auto head = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
        if (head->FileHeader.TimeDateStamp != 0x65049e88 || head->OptionalHeader.SizeOfImage < 0x18a0000)
            return TRUE;
        wchar_t name[MAX_PATH]{};
        if (!GetModuleFileNameW(nullptr, name, MAX_PATH) || !wcsrchr(name, L'\\') ||
            _wcsicmp(wcsrchr(name, L'\\') + 1, L"terminal_velocity.exe"))
            return TRUE;
        if (memcmp((void *)0x45ffdc, "\xe8\x7f\x60\x10\x00", 5) ||
            memcmp((void *)0x40a62d, "\xe8\xbe\xde\xff\xff", 5) ||
            memcmp((void *)0x40a6e8, "\xd9\x05\xd0\xbf\x72\x00", 6) ||
            memcmp((void *)0x4ce9aa, "\x8b\x84\xd9\x88\x00\x00\x00\x8b\x8c\xd9\x8c\x00\x00\x00", 14))
            return TRUE;
        DWORD panel = DWORD((uintptr_t)&options - 0x45ffe1);
        if (!change(0x45ffdd, &panel, 4) && unsafeProtection)
            return FALSE;
    }
    return TRUE;
}
