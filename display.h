
struct Output {
    int width, height;
    bool operator==(const Output &b) const { return width == b.width && height == b.height; }
};
struct Primary {
    wstring device;
    int hz = 60;
    Output size{1280, 720};
    vector<Output> modes, exclusive, allModes;
    void detect() {
        DISPLAY_DEVICEW d{};
        d.cb = sizeof d;
        device.clear();
        modes.clear();
        exclusive.clear();
        allModes.clear();
        for (int i = 0; EnumDisplayDevicesW(nullptr, i, &d, 0); i++) {
            if ((d.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0) {
                device = d.DeviceName;
                break;
            }
        }
        DEVMODEW dm{};
        dm.dmSize = sizeof dm;
        const wchar_t *name = device.empty() ? nullptr : device.c_str();
        if (EnumDisplaySettingsW(name, ENUM_CURRENT_SETTINGS, &dm)) {
            size = {int(dm.dmPelsWidth), int(dm.dmPelsHeight)};
            hz = dm.dmDisplayFrequency > 1 ? dm.dmDisplayFrequency : 60;
        } else
            size = {GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        modes.push_back(size);
        for (int i = 0; EnumDisplaySettingsW(name, i, &dm); i++) {
            Output o{int(dm.dmPelsWidth), int(dm.dmPelsHeight)};
            if (o.width < 640 || o.height < 360 || dm.dmBitsPerPel != 32)
                continue;
            if (find(allModes.begin(), allModes.end(), o) == allModes.end())
                allModes.push_back(o);
            if (o.width > size.width || o.height > size.height)
                continue;
            if (find(modes.begin(), modes.end(), o) == modes.end())
                modes.push_back(o);
        }
        sort(modes.begin(), modes.end(), [](auto a, auto b) {
            return a.width > b.width || (a.width == b.width && a.height > b.height);
        });
    }
    int index(Output o, bool full = false) const {
        const auto &modes = full ? exclusive : this->modes;
        auto i = find(modes.begin(), modes.end(), o);
        return i == modes.end() ? 0 : 1 + int(i - modes.begin());
    }
} primary;
static constexpr array<int, 6> mixRates{8287, 11025, 16537, 22050, 44100, 48000};
static int rateIndex(int rate) {
    auto pos = find(mixRates.begin(), mixRates.end(), rate);
    return pos == mixRates.end() ? int(mixRates.size()) - 1 : int(pos - mixRates.begin());
}
struct Preferences {
    int mode, limit;
    Output resolution;
    bool pad;
    int playback, rate;
    static Preferences load() {
        Output desktop = primary.size;
        int limit = clamp(primary.hz, 30, 240);

        Preferences settings{clamp(pref(L"Mode", 2), 0, 2),
                             clamp(pref(L"FPS", limit), 30, 240),
                             {pref(L"Width", desktop.width), pref(L"Height", desktop.height)},
                             bool(pref(L"Stick", 1)),
                             clamp(pref(L"Playback", pref(L"Stereo", 0) ? 1 : 2), 0, 2),
                             mixRates[rateIndex(pref(L"MixRate", 48000))]};
        settings.validateDisplay();
        return settings;
    }
    void validateDisplay() {
        if (mode == 1 && primary.exclusive.empty())
            mode = 2;
        if (mode == 1) {
            if (!primary.index(resolution, true))
                resolution =
                    primary.index(primary.size, true) ? primary.size : primary.exclusive.front();
        } else if (mode == 2 || resolution.width > primary.size.width ||
                   resolution.height > primary.size.height || resolution.width < min(640, primary.size.width) ||
                   resolution.height < min(360, primary.size.height))
            resolution = primary.size;
    }
    void persist(Update &u, bool displayEdit) const {
        if (displayEdit) {
            u.set(L"Mode", mode);
            u.set(L"Width", resolution.width);
            u.set(L"Height", resolution.height);
        }
        u.set(L"FPS", limit);
        u.set(L"Stick", pad);
        u.set(L"Playback", playback);
        u.set(L"MixRate", rate);
        u.set(L"Stereo", playback == 1);
    }
};
static Preferences cfg;

static bool exclusiveSession;
