static SRWLOCK padLock = SRWLOCK_INIT;
static Pad latest;
static volatile LONG configured = 0;
static SRWLOCK packetLock = SRWLOCK_INIT;
static DWORD packet;
static WORD previousKeys;
static bool packetConnected;
static Mapping flightMap;
static WORD extraMenuKeys;
static Pad current(Mapping *cfg = nullptr, WORD *extra = nullptr) {
    AcquireSRWLockShared(&padLock);
    Pad result = latest;
    if (extra)
        *extra = extraMenuKeys;
    if (cfg)
        *cfg = flightMap;
    ReleaseSRWLockShared(&padLock);
    return result;
}
static void publish(Pad p, WORD extra = 0, const Mapping *mapping = nullptr) {
    AcquireSRWLockExclusive(&padLock);
    latest = p;
    flightMap = mapping ? *mapping : padCfg;
    extraMenuKeys = extra;
    ReleaseSRWLockExclusive(&padLock);
}
static int &game(uintptr_t va);
static WORD menuKeys(const Pad &p, const Mapping &m) {
    WORD k = 0;
    if (allowedButton(m, 8, m.btn[8]) && p.down(m.btn[8]))
        k |= XINPUT_GAMEPAD_A;
    if (allowedButton(m, 9, m.btn[9]) && p.down(m.btn[9]))
        k |= XINPUT_GAMEPAD_B;
    if (allowedButton(m, 7, m.btn[7]) && p.down(m.btn[7]))
        k |= XINPUT_GAMEPAD_START;
    int d = p.id < 4 ? 11 : 33;
    // Menu navigation stays on the primary signed stick, even with flight axes disabled.
    Mapping navigation;
    navigation.dz = m.dz;
    navigation.gain = 100;
    const int menuY = scaledAxis(navigation, p, 1), menuX = scaledAxis(navigation, p, 0);
    if (p.down(d) || menuY > 32000)
        k |= XINPUT_GAMEPAD_DPAD_UP;
    if (p.down(d + 1) || menuY < -32000)
        k |= XINPUT_GAMEPAD_DPAD_DOWN;
    if (p.down(d + 2) || menuX < -32000)
        k |= XINPUT_GAMEPAD_DPAD_LEFT;
    if (p.down(d + 3) || menuX > 32000)
        k |= XINPUT_GAMEPAD_DPAD_RIGHT;
    return k;
}
static void routeControllers(const Pad &primaryInput, const Pad &pad) {
    refreshMapping(primaryInput);
    if (selectedDevice < 4) {
        publish(primaryInput);
        return;
    }
    int fallback = pad.id == lastXbox ? lastXbox : -1;
    if (pad.connected && backupMapping.device != fallback)
        profile(backupMapping, fallback, false);
    if (!primaryInput.connected && pad.connected) {
        publish(pad, 0, &backupMapping);
        return;
    }
    publish(primaryInput, pad.connected ? menuKeys(pad, backupMapping) : 0);
}
static void pollControllers(bool active) {
    if (!active) {
        connectedLast = false;
        publish({});
        return;
    }
    auto primaryInput = sample(selectedDevice);
    routeControllers(primaryInput, selectedDevice >= 4 ? backupGamepad() : Pad{});
}
extern "C" DWORD WINAPI TVState(DWORD i, XINPUT_STATE *s) {
    if (i || !s || !InterlockedCompareExchange(&configured, 0, 0))
        return XInputGetState(i, s);
    Mapping m;
    WORD extra = 0;
    Pad p = current(&m, &extra);
    if (!p.connected) {
        AcquireSRWLockExclusive(&packetLock);
        packetConnected = false;
        ReleaseSRWLockExclusive(&packetLock);
        return ERROR_DEVICE_NOT_CONNECTED;
    }
    XINPUT_STATE out{};

    // Only menu navigation uses the engine's translated controller state.
    if (!game(gameaddr::flightActive) || game(gameaddr::paused) || game(gameaddr::playback) || game(gameaddr::canvasHeight) == 200)
        out.Gamepad.wButtons = extra ? extra : menuKeys(p, m);
    AcquireSRWLockExclusive(&packetLock);
    if (!packetConnected || out.Gamepad.wButtons != previousKeys) {
        ++packet;
        previousKeys = out.Gamepad.wButtons;
        packetConnected = true;
    }
    out.dwPacketNumber = packet;
    ReleaseSRWLockExclusive(&packetLock);
    *s = out;
    return ERROR_SUCCESS;
}
extern "C" DWORD WINAPI TVCaps(DWORD i, DWORD f, XINPUT_CAPABILITIES *s) {
    if (i || !s || !InterlockedCompareExchange(&configured, 0, 0))
        return XInputGetCapabilities(i, f, s);
    Pad p = current();
    if (!p.connected)
        return ERROR_DEVICE_NOT_CONNECTED;
    if (p.id < 4)
        return XInputGetCapabilities(p.id, f, s);
    *s = {};
    s->Type = XINPUT_DEVTYPE_GAMEPAD;
    s->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
    s->Gamepad.wButtons = 0xf3ff;
    return ERROR_SUCCESS;
}
static void originalButtons() {
#ifndef TVBE_TEST
    reinterpret_cast<void(__cdecl *)()>(0x424cf0)();
#endif
}
// The two native yes/no prompts normally dismiss on the first queued character.
// Keep the game's own message pump and honour its zero (shutdown) return.
template <class Read> static char confirmation(Read read) {
    for (;;) {
        char c = read();
        if (c == 'Y' || c == 'y')
            return 'Y';
        if (!c || c == 'N' || c == 'n' || c == 27 || c == 13)
            return 'N';
    }
}
static char readConfirmation() {
    return confirmation(reinterpret_cast<char(__cdecl *)()>(0x404fc0));
}
static void buttons() {
    static int armedMenu;
    static uint64_t previous;
    static int previousDevice = -1;
    static ControllerCaps previousHardware;
    if (!InterlockedCompareExchange(&configured, 0, 0)) {
        previous = 0;
        armedMenu = 0;
        originalButtons();
        return;
    }
    Mapping m;
    Pad p = current(&m);
    if (p.id != previousDevice || p.hardware != previousHardware) {
        previousHardware = p.hardware;
        previous = 0;
        armedMenu = 0;
        previousDevice = p.id;
    }
    if (!p.connected || game(gameaddr::paused) || game(gameaddr::playback)) {
        previous = p.connected ? p.buttons : 0;
        armedMenu = 0;
        game(0xc20340) = 0;
    } else {
        // Native order is fire, weapon, accelerate, decelerate, cycle, view, radar.
        static constexpr int nativeAction[] = {0, 1, 4, 2, 3, 5, 6};
        int held = 0;
        for (int i = 0; i < 7; i++) {
            int b = m.btn[i];
            if (p.down(b) && ((i != 2 && i != 5 && i != 6) || !(previous & (1ull << (b - 1)))))
                held |= game(0x7c7550 + nativeAction[i] * 4);
        }
        game(0xc20340) = held;
        int pause = m.btn[7];
        if (p.down(pause) && !(previous & (1ull << (pause - 1))) && game(gameaddr::keys))
            reinterpret_cast<unsigned char *>(game(gameaddr::keys))[0x19] = 1;
        int menuButton = m.btn[10];
        if (!game(gameaddr::flightActive) || !menuButton || !game(gameaddr::keys))
            armedMenu = 0;
        else if (!p.down(menuButton))
            armedMenu = menuButton;
        else {
            if (armedMenu == menuButton)
                reinterpret_cast<unsigned char *>(game(gameaddr::keys))[1] = 1;
            armedMenu = 0;
        }
        previous = p.buttons;
    }
    originalButtons();
}
struct Throttle {
    ControllerCaps hardware{};
    int64_t remainder = 0;
    int device = -2, axis = -1;
    int integrate(int speed, int dt, int id, int source) {
        if (!speed || id != device || source != axis || dt <= 0)
            remainder = 0;
        device = id;
        axis = source;
        if (dt <= 0)
            return 0;
        auto total = int64_t(speed) * dt + remainder;
        remainder = total % 65535;
        return int(total / 65535);
    }
};
static Throttle throttle;
static void applyAxes(const Pad &p, const Mapping &m) {
    int turn = scaled(m, p, 0), pitch = scaled(m, p, 1), roll = scaled(m, p, 2), speed = scaled(m, p, 3);
    // Use continuous flight inputs, before the original game integrates each tick.
    // This keeps the keyboard and mouse available without applying a second stick curve.
    if (turn) {
        game(0xc6b418) = max(0, -turn);
        game(0xc6b488) = max(0, turn);
    }
    if (pitch) {
        // The game flips the combined pitch again for its mouse/keyboard setting.
        if (game(0xc34100))
            pitch = -pitch;
        game(0xc6b4d4) = max(0, pitch);
        game(0xc6b480) = max(0, -pitch);
    }
    if (roll) {
        game(0xc6b4a8) = max(0, -roll);
        game(0xc6b41c) = max(0, roll);
    }
    game(0xc6b470) = 0;
    game(0xc34048) = 0;
    if (speed && !game(0xc62690) && !game(0xc340b8)) {
        if (throttle.hardware != p.hardware) {
            throttle = {};
            throttle.hardware = p.hardware;
        }
        int change = throttle.integrate(speed, game(0xc202f0), p.id, m.axes[3]);
        auto next = int64_t(game(0xc3404c)) + change;
        game(0xc3404c) = int(clamp<int64_t>(next, 0x4000, 0xffff));
        if ((next >= 0xffff && speed > 0) || (next <= 0x4000 && speed < 0))
            throttle.remainder = 0;
    } else
        throttle = {};
}
static void fly() {
    if (!InterlockedCompareExchange(&configured, 0, 0)) {
        throttle = {};
        reinterpret_cast<void(__cdecl *)()>(0x438070)();
        return;
    }
    Mapping m;
    Pad p = current(&m);
    if (!p.connected || game(gameaddr::paused) || game(gameaddr::playback)) {
        throttle = {};
        reinterpret_cast<void(__cdecl *)()>(0x438070)();
        return;
    }
    static constexpr uintptr_t saved[] = {0xc6b418, 0xc6b488, 0xc6b4d4, 0xc6b480,
                                          0xc6b4a8, 0xc6b41c, 0xc6b470, 0xc34048};
    int before[8];
    for (int i = 0; i < 8; i++)
        before[i] = game(saved[i]);
    applyAxes(p, m);
    reinterpret_cast<void(__cdecl *)()>(0x438070)();
    for (int i = 0; i < 8; i++)
        game(saved[i]) = before[i];
}
