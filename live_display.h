// The menu edits the target while the renderer keeps the last working output.
// Only change the device between frames, after repeated arrow presses settle.
struct DisplayMode {
    int mode;
    Output size;
    bool operator==(const DisplayMode &) const = default;
};
static DisplayMode selectedDisplay() { return {cfg.mode, cfg.resolution}; }
static DisplayMode activeDisplay{};
static bool outputUnknown;
// Menu edits and renderer acknowledgements share this lock. Never hold
// it across a device reset, which may pump messages or block for a frame.
static mutex displayLock;
static atomic<bool> applyingDisplay;
static uint64_t displayGeneration;
static ULONGLONG displayDue;
static const char *displayNotice;
static void queueDisplay(ULONGLONG now) {
    displayNotice = nullptr;
    ++displayGeneration;
    displayDue = now + 400;
}
static void recordDisplay(DisplayMode target) {
    activeDisplay = target;
    outputUnknown = false;
    border = target.mode == 2;
    exclusiveSession = target.mode == 1;
    framed = nullptr;
}
template<class Switch>
static void applyDisplay(ULONGLONG now, Switch changeMode) {
    unique_lock guard(displayLock);
    if (applyingDisplay || !displayDue || now < displayDue)
        return;
    // Reset can pump messages. Keep requests queued during reset and rollback,
    // even if the renderer re-enters before the outer call saves its result.
    struct ResetScope {
        ResetScope() { applyingDisplay = true; }
        ~ResetScope() { applyingDisplay = false; }
    } scope;
    displayDue = 0;
    const auto generation = displayGeneration;
    const auto target = selectedDisplay();
    const auto previous = activeDisplay;
    const bool changed = outputUnknown || target != previous;
    guard.unlock();
    const bool success = !changed || changeMode(target);
    guard.lock();
    if (success) {
        try {
            // Persist only the validated output. A later request may already
            // be queued, and audio or controls may have changed meanwhile.
            Update u;
            u.set(L"Mode", target.mode);
            u.set(L"Width", target.size.width);
            u.set(L"Height", target.size.height);
            u.commit();
            recordDisplay(target);
            return;
        } catch (...) {
            // Restore the last known output below.
        }
    }
    guard.unlock();
    const bool restored = !changed || changeMode(previous);
    guard.lock();
    if (generation == displayGeneration) {
        cfg.mode = previous.mode;
        cfg.resolution = previous.size;
        displayNotice = !restored ? "Retry display mode" : success ? "File error" : "Mode unavailable";
    }
    if (restored)
        recordDisplay(previous);
    else {
        outputUnknown = true;
        border = false;
        framed = nullptr;
    }
}
// The stock reset overwrites the requested size with the monitor bounds.
// Its helper receives the width and height pointers in EDI and EBX.
// Preserve the original calling convention for normal game-initiated resets.
static volatile int changingDisplay;
__declspec(naked) static void resetDimensions() {
    __asm {
        cmp changingDisplay, 0
        jne requested
        mov eax, 050a850h
        jmp eax
    requested:
        mov eax, 1
        ret
    }
}
// The game sets WS_EX_DLGMODALFRAME on its windowed path, including borderless startup.
static LONG borderlessStyle(LONG style) {
    return (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP;
}
static LONG borderlessExStyle(LONG ex) {
    return ex & ~(WS_EX_CLIENTEDGE | WS_EX_WINDOWEDGE | WS_EX_DLGMODALFRAME | WS_EX_STATICEDGE);
}
// The main device reset writes both styles again before measuring the
// non-client area. An explicit live mode change manages its own final frame.
static LONG WINAPI deviceWindowStyle(HWND w, int index, LONG value) {
    if (border && !changingDisplay && game(0x7cbbd4) == 1) {
        if (index == GWL_STYLE)
            value = borderlessStyle(value);
        else if (index == GWL_EXSTYLE)
            value = borderlessExStyle(value);
    }
    return SetWindowLongA(w, index, value);
}
static bool ensureBorderless(HWND w, const RECT &rect) {
    const LONG style = GetWindowLongW(w, GWL_STYLE);
    const LONG ex = GetWindowLongW(w, GWL_EXSTYLE);
    const LONG desired = borderlessStyle(style);
    const LONG desiredEx = borderlessExStyle(ex);
    RECT actual{};
    if (style == desired && ex == desiredEx && GetWindowRect(w, &actual) && EqualRect(&actual, &rect))
        return true;
    if (style != desired)
        SetWindowLongW(w, GWL_STYLE, desired);
    if (ex != desiredEx)
        SetWindowLongW(w, GWL_EXSTYLE, desiredEx);
    return SetWindowPos(w, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                        SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE) != FALSE;
}
#ifndef TVBE_TEST
static bool resizeGame(HWND w, DisplayMode target) {
    // Build 12219262: same main-window method as the game's Alt+Enter
    // handler. It manages the swap chain and releases/reloads device resources.
    auto window = reinterpret_cast<int *>(game(0x142c690));
    const int windowed = target.mode != 1;
    const auto [width, height] = target.size;
    game(0x7d158c) = game(0x142c68c) = width;
    game(0x7d1590) = game(0x142c688) = height;
    game(0xe984d4) = game(0x7cbbd4) = windowed;
    // The exclusive reset path takes dimensions from the primary D3D
    // output record, unlike the in-place windowed resize.
    game(0x1332f58) = width;
    game(0x1332f5c) = height;
    int error = game(0x74a800);
    changingDisplay = 1;
    bool ok = reinterpret_cast<bool(__thiscall *)(void *, int *)>(0x569b90)(window, &error);
    changingDisplay = 0;
    reinterpret_cast<void(__thiscall *)(int *)>(0x4db430)(&error);
    if (!ok || window[5] != width || window[6] != height || game(0x1332ed0) != windowed ||
        game(0x1332f58) != width || game(0x1332f5c) != height)
        return false;
    if (!windowed)
        return game(0x123fa9c) == width && game(0x123faa0) == height;
    MONITORINFO info{sizeof(info)};
    if (!GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &info))
        return false;
    LONG style = GetWindowLongW(w, GWL_STYLE);
    LONG ex = GetWindowLongW(w, GWL_EXSTYLE);
    RECT rect{0, 0, width, height};
    if (target.mode == 2) {
        style = borderlessStyle(style);
        ex = borderlessExStyle(ex);
        rect = info.rcMonitor;
    } else {
        style = (style & ~WS_POPUP) | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        if (!AdjustWindowRectEx(&rect, style, FALSE, ex))
            return false;
        const auto area = info.rcWork;
        LONG x = max(area.left, (area.right + area.left - (rect.right - rect.left)) / 2);
        LONG y = max(area.top, (area.bottom + area.top - (rect.bottom - rect.top)) / 2);
        OffsetRect(&rect, x - rect.left, y - rect.top);
    }
    SetWindowLongW(w, GWL_STYLE, style);
    SetWindowLongW(w, GWL_EXSTYLE, ex);
    RECT client{};
    return SetWindowPos(w, HWND_NOTOPMOST, rect.left, rect.top, rect.right - rect.left,
                        rect.bottom - rect.top, SWP_FRAMECHANGED | SWP_NOACTIVATE) &&
           GetClientRect(w, &client) && client.right == width && client.bottom == height;
}
static void serviceDisplay(HWND w) {
    if (IsIconic(w))
        return;
    unique_lock guard(displayLock, try_to_lock);
    if (!guard || applyingDisplay || !displayDue || GetTickCount64() < displayDue)
        return;
    auto window = reinterpret_cast<int *>(game(0x142c690));
    if (!window || reinterpret_cast<HWND>(window[1]) != w || window[2] <= 0 || window[3] <= 0 ||
        game(0x1406bac) != 0x5146c0 || game(0x1332f60) != window[1] ||
        game(0x7ce070) > 0 || !game(0x1332d58) || !game(0xf3dc44) ||
        *reinterpret_cast<unsigned char *>(0x1332ea0) || *reinterpret_cast<unsigned char *>(0xf63f36)) {
        if (GetTickCount64() - displayDue > 5000) {
            displayDue = 0;
            cfg.mode = activeDisplay.mode;
            cfg.resolution = activeDisplay.size;
            displayNotice = "Display busy";
        }
        return;
    }
    guard.unlock();
    applyDisplay(GetTickCount64(), [w](DisplayMode mode) { return resizeGame(w, mode); });
}
#endif
