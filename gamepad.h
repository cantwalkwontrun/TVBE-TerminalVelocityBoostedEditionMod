struct Mapping {
    int buttonCount = 16;
    bool pov = false;
    unsigned availableAxes = 0x7e;
    bool supports(int axis) const {
        return !axis || (axis >= 1 && axis <= 6 && (availableAxes & (1u << axis)));
    }
    void cycleAxis(int action, int dir) {
        int &a = axes[action];
        do {
            a = (a + dir + 7) % 7;
        } while (!supports(a));
    }
    int device = -1, dz = 12, gain = 100;
    int axes[4] = {1, 2, 3, 4}, invert[4] = {};
    int btn[10] = {16, 3, 6, 1, 2, 4, 7, 8, 1, 2};
};
struct Pad {
    bool connected = false;
    int id = -1;
    int axis[6] = {};
    uint64_t buttons = 0;
    bool down(int code) const { return code > 0 && code <= 36 && (buttons & (1ull << (code - 1))); }
};
static const WORD masks[] = {0, 4096, 8192, 16384, 32768, 256, 512, 32, 16, 64, 128, 1, 2, 4, 8};
static mutex deviceLock;
static Mapping padCfg;
static int selectedDevice = -1;
static wstring activeSection;

static int autoSlot = -1;
static ULONGLONG retry;
static Pad fromXbox(int id, const XINPUT_GAMEPAD &g) {
    Pad p;
    p.connected = true;
    p.id = id;
    p.axis[0] = g.sThumbLX;
    p.axis[1] = g.sThumbLY;
    p.axis[2] = g.sThumbRX;
    p.axis[3] = g.sThumbRY;
    p.axis[4] = g.bLeftTrigger * 32767 / 255;
    p.axis[5] = g.bRightTrigger * 32767 / 255;
    for (int i = 1; i <= 14; i++)
        if (g.wButtons & masks[i])
            p.buttons |= 1ull << (i - 1);
    if (g.bLeftTrigger > 55)
        p.buttons |= 1ull << 14;
    if (g.bRightTrigger > 55)
        p.buttons |= 1ull << 15;
    return p;
}
static JOYCAPSW caps[16]{};
static bool query(int id, Pad &p) {
    if (id < 0 || id >= 20)
        return false;
    if (id < 4) {
        XINPUT_STATE s{};
        if (XInputGetState(id, &s))
            return false;
        p = fromXbox(id, s.Gamepad);
        return true;
    }
    int n = id - 4;
    JOYINFOEX j{};
    j.dwSize = sizeof(j);
    j.dwFlags = JOY_RETURNALL;
    if (joyGetPosEx(n, &j) != JOYERR_NOERROR) {
        caps[n] = {};
        return false;
    }
    auto &c = caps[n];
    if (!c.wNumAxes && joyGetDevCapsW(n, &c, sizeof(c)) != JOYERR_NOERROR)
        return false;
    p = Pad{};
    p.id = id;
    p.connected = true;
    p.buttons = j.dwButtons;
    DWORD pos[] = {j.dwXpos, j.dwYpos, j.dwZpos, j.dwRpos, j.dwUpos, j.dwVpos};
    UINT lo[] = {c.wXmin, c.wYmin, c.wZmin, c.wRmin, c.wUmin, c.wVmin};
    UINT hi[] = {c.wXmax, c.wYmax, c.wZmax, c.wRmax, c.wUmax, c.wVmax};
    const unsigned available[] = {0, 0, JOYCAPS_HASZ, JOYCAPS_HASR, JOYCAPS_HASU, JOYCAPS_HASV};
    for (int i = 0; i < 6; i++)
        if (hi[i] > lo[i] && (!available[i] || (c.wCaps & available[i]))) {
            int raw = int((int64_t(pos[i]) - lo[i]) * 65535 / (hi[i] - lo[i]) - 32768);
            p.axis[i] = clamp((i == 1 || i == 3) ? -raw : raw, -32767, 32767);
        }
    if ((c.wCaps & JOYCAPS_HASPOV) && j.dwPOV < 36000) {
        unsigned k = (j.dwPOV + 2250) / 4500 % 8;
        if (k == 7 || k <= 1)
            p.buttons |= 1ull << 32;
        if (k >= 3 && k <= 5)
            p.buttons |= 1ull << 33;
        if (k >= 5 && k <= 7)
            p.buttons |= 1ull << 34;
        if (k >= 1 && k <= 3)
            p.buttons |= 1ull << 35;
    }
    return true;
}
static Pad sample(int selected) {
    Pad p;
    if (selected >= 0) {
        if (GetTickCount64() < retry)
            return p;
        if (!query(selected, p))
            retry = GetTickCount64() + 300;
        return p;
    }
    if (autoSlot >= 0 && query(autoSlot, p))
        return p;
    autoSlot = -1;
    if (GetTickCount64() < retry)
        return p;
    for (int id = 0; id < 20; id++)
        if (query(id, p)) {
            autoSlot = id;
            return p;
        }
    retry = GetTickCount64() + 600;
    return p;
}
static int scaledAxis(const Mapping &m, const Pad &p, int action) {
    int a = m.axes[action];
    if (!p.connected || a < 1 || a > 6)
        return 0;
    int n = p.axis[a - 1], v = min(32767, abs(n)), d = 32767 * m.dz / 100;
    if (v <= d)
        return 0;
    int value = int(min<int64_t>(65535, 65535LL * (v - d) * m.gain / ((32767 - d) * 100LL)));
    return n < 0 ? -value : value;
}
static int scaled(const Mapping &m, const Pad &p, int action) {
    int value = scaledAxis(m, p, action);
    return m.invert[action] ? -value : value;
}
static bool allowedButton(const Mapping &m, int action, int b) {
    if (!b)
        return action < 8;
    bool direction = m.device >= 4 ? b >= 33 : b >= 11 && b <= 14;
    if (b < 1 || b > 36)
        return false;
    if (direction)
        return action < 7 && (m.device < 4 || m.pov);
    if (b > m.buttonCount)
        return false;
    if (action >= 8)
        return b != m.btn[7];
    if (action == 7)
        return b != m.btn[8] && b != m.btn[9];
    return true;
}
static void normalizeMapping(Mapping &m) {
    if (m.device >= 4) {
        auto &c = caps[m.device - 4];
        m.availableAxes = 0;
        const UINT flags[] = {0, 0, JOYCAPS_HASZ, JOYCAPS_HASR, JOYCAPS_HASU, JOYCAPS_HASV};
        for (int i = 0; i < 6; i++)
            if (i < 2 ? i < int(c.wNumAxes) : (c.wCaps & flags[i]) != 0)
                m.availableAxes |= 1u << (i + 1);
        for (auto &a : m.axes)
            if (!m.supports(a))
                a = 0;
        m.buttonCount = min(32, int(c.wNumButtons));
        m.pov = (c.wCaps & JOYCAPS_HASPOV) != 0;
    }
    for (int n = 0; n < 8; n++)
        if (!allowedButton(m, n, m.btn[n]))
            m.btn[n] = 0;
    if (!allowedButton(m, 8, m.btn[8]) || !allowedButton(m, 9, m.btn[9]) || m.btn[8] == m.btn[9]) {
        m.btn[8] = m.buttonCount >= 1 ? 1 : 0;
        m.btn[9] = m.buttonCount >= 2 ? 2 : 0;
        if (!allowedButton(m, 7, m.btn[7]))
            m.btn[7] = 0;
    }
}
static void nextButton(Mapping &m, int action, int direction) {
    int old = m.btn[action], candidate = old;
    for (int count = 0; count < 37; count++) {
        candidate = (candidate + direction + 37) % 37;
        if (!allowedButton(m, action, candidate))
            continue;
        if (action >= 8 && m.btn[17 - action] == candidate) {
            if (!old)
                continue;
            m.btn[17 - action] = old;
        }
        m.btn[action] = candidate;
        break;
    }
}
static Mapping defaults(int id) {
    Mapping m;
    m.device = id;
    if (id >= 4) {
        m.btn[0] = 1;
        m.btn[1] = 2;
        m.btn[2] = 3;
        m.btn[3] = 6;
        m.btn[4] = 5;
    }
    normalizeMapping(m);
    return m;
}
static wstring section(int id) {
    wstring name = L"Gamepad " + to_wstring(id);
    if (id >= 4 && id < 20) {
        auto &c = caps[id - 4];
        name += L"-" + to_wstring(c.wMid) + L"-" + to_wstring(c.wPid);
    }
    return name;
}
static void profile(Mapping &cfg, int id, bool write, Update *batch = nullptr) {
    Update local;
    auto &u = batch ? *batch : local;
    wstring sec = section(id);
    Mapping m = write ? cfg : defaults(id);
    m.device = id;
    if (write)
        normalizeMapping(m);
    auto field = [&](wstring key, int &v, int high, int low = 0) {
        if (write) {
            u.set(key, v, sec);
        } else
            v = clamp(int(GetPrivateProfileIntW(sec.c_str(), key.c_str(), v, ini.c_str())), low, high);
    };
    field(L"DeadZone", m.dz, 45);
    field(L"Gain", m.gain, 200, 25);
    for (int i = 0; i < 4; i++) {
        field(L"Axis" + to_wstring(i), m.axes[i], 6);
        field(L"Invert" + to_wstring(i), m.invert[i], 1);
    }
    for (int i = 0; i < 10; i++)
        field(L"Button" + to_wstring(i), m.btn[i], id >= 4 ? 36 : 16);
    if (!write)
        normalizeMapping(m);
    if (write && !batch) {
        u.set(L"Device", id + 1);
        u.commit();
    }
    cfg = m;
}

// Keep Auto as the saved selector, but resolve WinMM labels, limits and profile by hardware.
static int resolved(int selected, const Pad &p) {
    return selected < 0 && p.connected && p.id >= 4 ? p.id : selected;
}
static bool connectedLast;
static void refreshMapping(const Pad &p) {
    if (!p.connected) {
        connectedLast = false;
        return;
    }
    if (connectedLast && padCfg.device == resolved(selectedDevice, p))
        return;
    connectedLast = true;
    int id = resolved(selectedDevice, p);
    auto name = section(id);
    if (activeSection != name || id >= 4) {
        Mapping next;
        profile(next, id, false);
        padCfg = next;
        activeSection = name;
    }
}
static void reconnect() {
    autoSlot = -1;
    retry = 0;
    connectedLast = false;
    for (auto &c : caps)
        c = {};
}
