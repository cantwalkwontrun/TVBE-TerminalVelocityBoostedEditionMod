struct ControllerCaps {
    int axes{}, buttons{};
    bool pov{};
    unsigned vendor{}, product{};
    bool operator==(const ControllerCaps &) const = default;
};
struct Mapping {
    ControllerCaps hardware{};
    int buttonCount = 16;
    bool pov = false;
    unsigned availableAxes = 0x7e;
    bool supports(int axis) const {
        return !axis || (axis >= 1 && axis <= 6 && (availableAxes & (1u << axis)));
    }
    bool menuTrigger(int axis) const {
        return device < 4 && axis >= 5 && axis <= 6 && btn[10] == axis + 10;
    }
    void cycleAxis(int action, int dir) {
        int &a = axes[action];
        do {
            a = (a + dir + 7) % 7;
        } while (!supports(a) || menuTrigger(a));
    }
    int device = -1, dz = 12, gain = 100;
    int axes[4] = {1, 2, 3, 4}, invert[4] = {};
    int btn[11] = {16, 3, 6, 1, 2, 4, 7, 8, 1, 2, 0};
};
struct Pad {
    ControllerCaps hardware{};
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
static ULONGLONG retry, checkXboxAt;
static int backupSlot = -1, lastXbox = -1;
static Mapping backupMapping;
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
// Use Windows.Gaming.Input for non-XInput devices. Legacy WinMM probing
// entered DirectInput HID enumeration on the Steam game thread and crashed.
namespace wgi = winrt::Windows::Gaming::Input;
using Switch = wgi::GameControllerSwitchPosition;
static ControllerCaps caps[16]{};
static Pad rawPad(int id, winrt::array_view<const bool> buttons, Switch hat,
                  winrt::array_view<const double> axes) {
    Pad p{};
    p.id = id;
    p.connected = true;
    for (unsigned i = 0; i < min(32u, buttons.size()); ++i)
        if (buttons[i])
            p.buttons |= 1ull << i;
    for (unsigned i = 0; i < min(6u, axes.size()); ++i) {
        double value = isfinite(axes[i]) ? clamp(axes[i], 0.0, 1.0) : 0.5;
        int signedValue = int(round((value * 2 - 1) * 32767));
        p.axis[i] = (i == 1 || i == 3) ? -signedValue : signedValue;
    }
    int h = int(hat);
    if (h >= 1 && h <= 8) {
        if (h == 8 || h <= 2) p.buttons |= 1ull << 32;
        if (h >= 4 && h <= 6) p.buttons |= 1ull << 33;
        if (h >= 6 && h <= 8) p.buttons |= 1ull << 34;
        if (h >= 2 && h <= 4) p.buttons |= 1ull << 35;
    }
    return p;
}
#ifdef TVBE_TEST
static bool (*mockPoll)(int, Pad &) = nullptr;
#endif
struct DevicePoll {
    // One device list per poll. Do not keep WinRT objects across game threads.
    winrt::Windows::Foundation::Collections::IVectorView<wgi::RawGameController> list{nullptr};
    bool attempted = false;
    unsigned indices[16]{}, count = 0;
    void enumerate() {
        attempted = true;
        list = wgi::RawGameController::RawGameControllers();
        unsigned pads[16]{}, padCount = 0;
        // Windows also exposes XInput pads in this list. Give flight sticks
        // stable priority and avoid taking over a pad with a raw axis map.
        const unsigned total = list.Size();
        for (unsigned i = 0; i < total && count < 16; ++i) {
            if (wgi::Gamepad::FromGameController(list.GetAt(i))) {
                if (padCount < 16)
                    pads[padCount++] = i;
            } else
                indices[count++] = i;
        }
        if (padCount && !hasXbox())
            for (unsigned i = 0; i < padCount && count < 16; ++i)
                indices[count++] = pads[i];
    }
    // Cache both missing and connected slots for this poll only. Raw-device
    // filtering must use the same snapshot as the menu's XInput list.
    array<optional<Pad>, 4> xbox{};
    bool hasXbox() {
        Pad p;
        for (int id = 0; id < 4; ++id)
            if (read(id, p))
                return true;
        return false;
    }
    bool read(int id, Pad &p) {
        if (id < 0 || id >= 20)
            return false;
        if (id < 4) {
            auto &entry = xbox[id];
            if (!entry) {
                entry.emplace();
                if (!readDevice(id, *entry))
                    *entry = {};
            }
            if (!entry->connected)
                return false;
            p = *entry;
            return true;
        }
        return readDevice(id, p);
    }
private:
    bool readDevice(int id, Pad &p) {
#ifdef TVBE_TEST
        if (mockPoll)
            return mockPoll(id, p);
#endif
        if (id < 4) {
            XINPUT_STATE s{};
            if (XInputGetState(id, &s))
                return false;
            p = fromXbox(id, s.Gamepad);
            return true;
        }
        unsigned n = unsigned(id - 4);
        caps[n] = {};
        try {
            if (!attempted)
                enumerate();
            if (!list || n >= count)
                return false;
            auto device = list.GetAt(indices[n]);
            int a = device.AxisCount(), b = device.ButtonCount(), h = device.SwitchCount();
            if (a < 0 || a > 128 || b < 0 || b > 512 || h < 0 || h > 64 || !(a || b || h))
                return false;
            bool buttons[512]{};
            Switch hats[64]{};
            double axes[128]{};
            device.GetCurrentReading(winrt::array_view<bool>(buttons, buttons + b), {hats, hats + h}, {axes, axes + a});
            caps[n] = {a, b, h > 0, device.HardwareVendorId(), device.HardwareProductId()};
            p = rawPad(id, winrt::array_view<bool>(buttons, buttons + b), hats[0], {axes, axes + a});
            p.hardware = caps[n];
            return true;
        } catch (const winrt::hresult_error &) {
            // Unavailable API, inaccessible device or unplug during enumeration.
            return false;
        }
    }
};
// A joystick can be selected while offline. Keep a separate gamepad route
// so the user can still navigate, and resume flight if the stick drops out.
static Pad backupGamepad() {
    DevicePoll poll;
    Pad pad;
    if (backupSlot >= 0 && poll.read(backupSlot, pad))
        return pad;
    backupSlot = -1;
    if (GetTickCount64() < checkXboxAt)
        return {};
    checkXboxAt = GetTickCount64() + 500;
    for (int n = -1; n < 4; ++n) {
        int id = n < 0 ? lastXbox : n;
        if (id < 0 || (n >= 0 && id == lastXbox))
            continue;
        if (poll.read(id, pad)) {
            backupSlot = id;
            return pad;
        }
    }
    return {};
}
static Pad sample(int selected) {
    DevicePoll poll;
    Pad p;
    if (selected >= 0) {
        if (GetTickCount64() < retry)
            return p;
        if (!poll.read(selected, p))
            retry = GetTickCount64() + 300;
        return p;
    }
    if (autoSlot >= 4 && GetTickCount64() >= checkXboxAt) {
        checkXboxAt = GetTickCount64() + 500;
        for (int id = 0; id < 4; ++id)
            if (poll.read(id, p)) {
                autoSlot = id;
                return p;
            }
    }
    if (autoSlot >= 0 && poll.read(autoSlot, p))
        return p;
    autoSlot = -1;
    if (GetTickCount64() < retry)
        return p;
    for (int id = 0; id < 20; id++)
        if (poll.read(id, p)) {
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
        return action < 8 || action == 10;
    bool direction = m.device >= 4 ? b >= 33 : b >= 11 && b <= 14;
    if (b < 1 || b > 36)
        return false;
    if (direction)
        return action < 7 && (m.device < 4 || m.pov);
    if (b > m.buttonCount)
        return false;
    if (action == 10) {
        // Escape can leave a mission. Never share it with a flight or menu button.
        if (m.device < 4 && (b == 15 || b == 16))
            for (int axis : m.axes)
                if (axis == b - 10)
                    return false;
        for (int i = 0; i < 10; ++i)
            if (m.btn[i] == b)
                return false;
        return true;
    }
    if (action >= 8)
        return b != m.btn[7];
    if (action == 7)
        return b != m.btn[8] && b != m.btn[9];
    return true;
}
static void normalizeMapping(Mapping &m) {
    if (m.device >= 4) {
        auto &c = caps[m.device - 4];
        m.hardware = c;
        m.availableAxes = 0;
        for (int i = 0; i < min(6, c.axes); i++)
            m.availableAxes |= 1u << (i + 1);
        for (auto &a : m.axes)
            if (!m.supports(a))
                a = 0;
        m.buttonCount = min(32, int(c.buttons));
        m.pov = c.pov;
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
    if (!allowedButton(m, 10, m.btn[10]))
        m.btn[10] = 0;
}
static void nextButton(Mapping &m, int action, int direction) {
    int old = m.btn[action], candidate = old;
    for (int count = 0; count < 37; count++) {
        candidate = (candidate + direction + 37) % 37;
        if (!allowedButton(m, action, candidate) || (action != 10 && candidate && candidate == m.btn[10]))
            continue;
        if ((action == 8 || action == 9) && m.btn[17 - action] == candidate) {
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
    wstring name = (id >= 4 ? L"Raw " : L"Gamepad ") + to_wstring(id);
    if (id >= 4 && id < 20) {
        auto &c = caps[id - 4];
        name += L"-" + to_wstring(c.vendor) + L"-" + to_wstring(c.product);
    }
    return name;
}
static void profile(Mapping &cfg, int id, bool write, Update *batch = nullptr) {
    Update local;
    auto &u = batch ? *batch : local;
    wstring sec = section(id);
    Mapping m = write ? cfg : defaults(id);
    m.device = id;
    optional<ProfileSection> stored;
    if (write)
        normalizeMapping(m);
    else
        stored.emplace(sec);
    auto field = [&](wstring key, int &v, int high, int low = 0) {
        if (write) {
            u.set(key, v, sec);
        } else
            v = clamp(stored->get(key, v), low, high);
    };
    field(L"DeadZone", m.dz, 45);
    field(L"Gain", m.gain, 200, 25);
    for (int i = 0; i < 4; i++) {
        field(L"Axis" + to_wstring(i), m.axes[i], 6);
        field(L"Invert" + to_wstring(i), m.invert[i], 1);
    }
    for (int i = 0; i < int(size(m.btn)); i++)
        field(L"Button" + to_wstring(i), m.btn[i], id >= 4 ? 36 : 16);
    if (!write)
        normalizeMapping(m);
    if (write && !batch) {
        u.set(L"Device", id + 1);
        u.commit();
    }
    cfg = m;
}

// Keep Auto as the saved selector, but resolve raw controller labels, limits and profile by hardware.
static int resolved(int selected, const Pad &p) {
    return selected < 0 && p.connected && p.id >= 4 ? p.id : selected;
}
static bool connectedLast;
static void refreshMapping(const Pad &p) {
    if (!p.connected) {
        connectedLast = false;
        return;
    }
    int id = resolved(selectedDevice, p);
    if (connectedLast && padCfg.device == id && (id < 4 || padCfg.hardware == caps[id - 4]))
        return;
    connectedLast = true;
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
    retry = checkXboxAt = 0;
    backupSlot = -1;
    connectedLast = false;
    for (auto &c : caps)
        c = {};
}
