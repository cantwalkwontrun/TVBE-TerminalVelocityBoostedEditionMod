// Steam 12219262. The original menu renderer owns font, cursor, input and hit testing.
// Render at most seven items at the 320x200 menu resolution.
namespace menu {
enum Page {
    Native,
    Detail,
    Custom,
    Controller,
    Axes,
    Invert,
    Buttons,
    MoreButtons,
    Backups,
    ConfirmSlot,
    ConfirmReset
};
static Page page;
static int owner, slot, which;
static string status;
static vector<int> devices;
static string dims(Output o) { return to_string(o.width) + " x " + to_string(o.height); }
static string on(bool v) { return v ? "On" : "Off"; }
static int wrap(int n, int count) { return (n + count) % count; }
static void go(Page p, int row = 0) {
    page = p;
    game(0xc57248) = row;
    status.clear();
}
static void scan() {
    lock_guard<mutex> guard(deviceLock);
    reconnect();
    devices = {-1};
    DevicePoll poll;
    for (int i = 0; i < 20; i++) {
        Pad p;
        if (poll.read(i, p) || i == selectedDevice)
            devices.push_back(i);
    }
    loadSelected();
    if (analogue)
        pollControllers(true);
}
static void backups() {
    lock_guard<mutex> guard(backupLock);
    indexHistory();
    slots = history[slot];
    which = 0;
}
static string binding(int n, int backend) {
    static const char *b[] = {"Off", "A",  "B",  "X",    "Y",    "LB",    "RB", "Select", "Start",
                              "LS",  "RS", "Up", "Down", "Left", "Right", "LT", "RT"};
    if (!n || backend < 4)
        return b[n];
    return n >= 33 ? b[n - 22] : "Button " + to_string(n);
}
static void mouseChoice(int row, unsigned char *keys) {
    if (keys && (row == 0 || row == 3) && (keys[0x4b] || keys[0x4d])) {
        keys[0x4b] = keys[0x4d] = 0;
        keys[28] = 1;
        return;
    }
    if (!keys || (row != 4 && row != 5) || (!keys[28] && !keys[0x4b] && !keys[0x4d]))
        return;
    int &edited = game(row == 4 ? 0xc34104 : 0x7c7584);
    int &other = game(row == 4 ? 0x7c7584 : 0xc34104);
    int next = wrap(edited + (keys[0x4b] ? -1 : 1), 6);
    if (next == other)
        other = edited;
    edited = next;
    keys[28] = keys[0x39] = keys[0x4b] = keys[0x4d] = 0;
}
static void __cdecl renderMouse() {
#ifndef TVBE_TEST
    reinterpret_cast<void(__cdecl *)()>(0x42a3d0)();
#endif
    mouseChoice(game(0xc57248), reinterpret_cast<unsigned char *>(game(0xc34024)));
}
static void draw() {
    int id = game(0xc57240), &sel = game(0xc57248);
    auto key = (unsigned char *)game(0xc34024);
#ifdef TVBE_TEST
    auto native = []() {};
#else
    auto native = reinterpret_cast<void(__cdecl *)()>(0x42a3d0);
#endif
    if (!key || game(0xc57244) != 6 || id < 2 || id > 5) {
        native();
        return;
    }
    if (owner != id) {
        if (id == 4 && !exclusiveSession) {
            Primary updated;
            updated.detect();
            if (primaryAdapter(updated) >= 0)
                primary = move(updated);
        }
        owner = id;
        page = Native;
        status.clear();
    }
    bool online, usingBackup;
    Mapping m;
    int device, kind = -1;
    wstring identity;
    {
        lock_guard<mutex> guard(deviceLock);
        online = connectedLast;
        device = selectedDevice;
        usingBackup = analogue && device >= 4 && !online && current().connected;
        m = usingBackup ? backupMapping : padCfg;
        identity = usingBackup ? section(m.device) : activeSection;
    }
    Preferences cfg = ::cfg;
    if (id == 4)
        cfg.validateDisplay();
    bool switching = false;
    static string rows[7], title;
    title = (char *)game(0xc57200);
    for (int i = 0; i < 6; i++)
        rows[i] = (char *)game(0xc57204 + 4 * i);
    int count = 7;
    static const char *modes[] = {"Windowed", "Fullscreen", "Borderless"};
    static const char *labels[] = {"Turn", "Pitch", "Roll", "Throttle"};
    static const char *actions[] = {"Fire", "Weapon", "Next weapon", "Speed up", "Slow down",
                                    "View", "Radar",  "Pause",       "Confirm",  "Back"};
    static const char *sticks[] = {"Off", "Left X", "Left Y", "Right X", "Right Y", "LT", "RT"};
    static const char *joy[] = {"Off", "Axis 1", "Axis 2", "Axis 3", "Axis 4", "Axis 5", "Axis 6"};
    static const char *inv[] = {"Invert X", "Invert Y", "Invert roll", "Invert speed"};
    auto output = primary.size;

    if (page == Native) {
        switch (id) {
        case 2:
            rows[6] = "Saves and Backups";
            break;
        case 3:
            count = 6;
            rows[2] = "Music Freq : " + to_string(cfg.rate);
            rows[3] = string("Playback : ") + (cfg.playback == 0 ? "Mono" : cfg.playback == 1 ? "Stereo" : "Surround");
            break;
        case 4:
            rows[0] = string("Mode : ") + modes[cfg.mode];
            rows[1] = "Size : " + dims(cfg.resolution);
            rows[2] = "FPS limit : " + to_string(cfg.limit);
            rows[3] = game(0x7c7508) ? "Texture : High" : "Texture : Low";
            rows[4] = game(0xc340b0) ? "Render : SVGA" : "Render : VGA";
            rows[6] = "More Graphics";
            break;
        case 5:
            count = 6;
            if (cfg.pad) {
                rows[0] = device >= 4 ? "Control : Joystick" : "Control : Gamepad";
                rows[1] = "Invert Y : " + on(m.invert[1]);
            }
            rows[3] = device >= 4 && !usingBackup ? "Customize Joystick" : "Customize Gamepad";
            break;
        }
    } else if (page == Detail) {
        title = "Graphics Options";
        rows[3] = dims(output) + "  " + to_string(primary.hz) + " Hz";
        rows[4] = "Custom Window Size";
        rows[5] = "Display Defaults";
        rows[6] = "Back";
    } else if (page == Custom) {
        title = "Window Size";
        count = 4;
        rows[0] = "Width : " + to_string(cfg.resolution.width);
        rows[1] = "Height : " + to_string(cfg.resolution.height);
        rows[2] = "Desktop Size";
        rows[3] = "Back";
    } else if (page == Controller) {
        title = "Control Options";
        rows[0] = "Device : " + (device < 0   ? string(online && m.device >= 4 ? "Auto (Joy)" : "Auto")
                                 : device < 4 ? "XInput " + to_string(device + 1)
                                              : "Joy " + to_string(device - 3));
        rows[1] = online ? "Rescan : Online" : "Rescan : Offline";
        rows[2] = "Dead zone : " + to_string(m.dz) + "%";
        rows[3] = "Gain : " + to_string(m.gain) + "%";
        rows[4] = "Flight Axes";
        rows[5] = "Button Mapping";
        rows[6] = m.device >= 4 ? "Joy Defaults" : "Pad Defaults";
    } else if (page == Axes) {
        title = "Flight Axes";
        count = 6;
        for (int i = 0; i < 4; i++)
            rows[i] = string(labels[i]) + " : " + (m.device >= 4 ? joy : sticks)[m.axes[i]];
        rows[4] = "Invert Axes";
        rows[5] = "Back";
    } else if (page == Invert) {
        title = "Invert Axes";
        count = 5;
        for (int i = 0; i < 4; i++)
            rows[i] = string(inv[i]) + " : " + on(m.invert[i]);
        rows[4] = "Back";
    } else if (page == Buttons || page == MoreButtons) {
        title = "Button Mapping";
        count = 6;
        for (int i = 0; i < 5; i++) {
            int n = i + (page == Buttons ? 0 : 5);
            rows[i] = string(actions[n]) + " : " + binding(m.btn[n], m.device);
        }
        rows[5] = page == Buttons ? "More Buttons" : "Back";
    } else if (page == Backups) {
        title = (backupError || settingsError) ? "Backup error" : "Saves and Backups";
        count = 7;
        rows[0] = slot ? "Slot : " + to_string(slot) : "Slot 0 : Auto";
        rows[1] = slots.empty() ? "No backups"
                                : to_string(which + 1) + "  " +
                                      slots[which].parent_path().filename().string().substr(5, 14);
        rows[2] = "Restore Slot";
        rows[3] = "Back Up Now";
        rows[4] = restoreOnExit ? "Cancel restore" : "Restore Settings";
        rows[5] = rolling ? "New autos : Keep 30" : "New autos : Keep all";
        rows[6] = "Back";
    } else {
        title = page == ConfirmSlot ? (legacy(slots.at(which)) ? "Legacy save?" : "Replace Save?")
                                    : "Restore on exit?";
        count = 2;
        rows[0] = "Cancel";
        rows[1] = "Confirm";
    }
    if ((page == Native || page == Controller) && id == 5 && cfg.pad && device >= 4 && !online)
        title = usingBackup ? "Using gamepad" : "Joystick offline";
    if (id == 4 && displayNotice)
        title = displayNotice;
    if (!status.empty())
        title = status;
    game(0xc57200) = int(title.c_str());
    game(0xc57244) = count;
    for (int i = 0; i < count; i++)
        game(0xc57204 + 4 * i) = int(rows[i].c_str());
    if (sel < 0 || sel >= count)
        sel = 0;
    native();
    if (key[1]) {
        if (page == Native) {
            status.clear();
            return;
        }
        key[1] = 0;
        if (page == Invert)
            go(Axes, 4);
        else if (page == MoreButtons)
            go(Buttons, 5);
        else if (page == Axes || page == Buttons)
            go(Controller, page == Axes ? 4 : 5);
        else if (page == Custom)
            go(Detail, 4);
        else if (page == ConfirmSlot || page == ConfirmReset)
            go(Backups, page == ConfirmSlot ? 2 : 4);
        else
            go(Native, id == 5 ? 3 : 6);
        return;
    }
    bool enter = key[0x1c] != 0;
    int d = key[0x4b] ? -1 : key[0x4d] || enter ? 1 : 0;
    if (!d)
        return;
    if (page == Native && id == 4 && sel == 3) {
        key[28] = key[0x39] = key[0x4b] = key[0x4d] = 0;
        return;
    }
    if ((page == Native && id == 3 && sel != 2 && sel != 3) ||
        (page == Native && id == 4 && (sel == 4 || sel == 5)) ||
        (page == Native && id == 5 && (sel == 5 || (sel == 1 && !cfg.pad))) ||
        (page == Detail && sel < 3)) {
        // These rows are handled by the native code immediately after draw.
        if (!enter) {
            key[0x4b] = key[0x4d] = 0;
            if (d < 0 && id == 4 && sel == 5)
                game(0x7c7580) = wrap(game(0x7c7580) - 1, 3);
            else if (d < 0 && id == 3 && sel >= 4) {
                int &level = game(sel == 4 ? 0x7c74e8 : 0x7c74e4);
                level = (wrap(level / 0x4000 - 2, 4) + 1) * 0x4000;
            } else
                key[28] = 1;
        }
        return;
    }
    if (page == Native && ((id == 2 && sel < 6) ||
        (id == 5 && !(sel == 0 || sel == 3 || (sel == 1 && cfg.pad)))))
        return;
    key[0x1c] = key[0x39] = key[0x4b] = key[0x4d] = 0;
    status.clear();
    bool mapping = false, temporaryAuto = false;
    if (page == Native) {
        if (id == 2) {
            backups();
            go(Backups);
            return;
        }
        if (id == 3) {
            if (sel == 2)
                cfg.rate = mixRates[wrap(rateIndex(cfg.rate) + d, int(mixRates.size()))];
            else
                cfg.playback = wrap(cfg.playback + d, 3);
        }
        if (id == 4) {
            if (sel == 6) {
                go(Detail);
                return;
            }
            if (sel == 0) {
                cfg.mode = wrap(cfg.mode + d, 3);
                if (cfg.mode == 1 && primary.exclusive.empty())
                    cfg.mode = wrap(cfg.mode + d, 3);
                cfg.validateDisplay();
            } else if (sel == 1) {
                if (cfg.mode == 2)
                    cfg.mode = 0;
                const auto &sizes = cfg.mode == 1 ? primary.exclusive : primary.modes;
                int n = primary.index(cfg.resolution, cfg.mode == 1);
                int next = n ? n - 1 + d : (d > 0 ? 0 : -1);
                cfg.resolution = sizes[wrap(next, int(sizes.size()))];
            } else if (sel == 2) {
                cfg.limit += d * (enter ? 5 : 1);
                if (cfg.limit > 240)
                    cfg.limit = 30;
                if (cfg.limit < 30)
                    cfg.limit = 240;
            }
        }
        if (id == 5) {
            if (sel == 3) {
                scan();
                go(Controller);
                return;
            }
            if (sel == 1) {
                m.invert[1] ^= 1;
                mapping = true;
            } else {
                kind = cfg.pad ? (device >= 4 ? 2 : 3) : game(0xc340fc) ? 1 : 0;
                kind = wrap(kind + d, 4);
                cfg.pad = kind >= 2;
                if (kind == 2 && device < 4) {
                    device = clamp(pref(L"LastJoy", 4), 4, 19);
                    switching = true;
                } else if (kind == 3) {
                    if (device >= 4)
                        device = clamp(pref(L"LastPad", -1), -1, 3);
                    Pad remembered;
                    if (device >= 0 && !DevicePoll{}.read(device, remembered)) {
                        device = -1;
                        temporaryAuto = true;
                    }
                    switching = true;
                }
            }
        }
    } else if (page == Detail) {
        if (sel == 6) {
            go(Native, 6);
            return;
        }
        if (sel == 4) {
            go(Custom);
            return;
        }
        if (sel == 3) {
            cfg.limit = clamp(primary.hz, 30, 240);
            if (cfg.mode == 1 && !primary.index(output, true))
                cfg.mode = 2;
            cfg.resolution = output;
        }
        if (sel == 5) {
            cfg.mode = 2;
            cfg.limit = clamp(primary.hz, 30, 240);
            cfg.resolution = output;
        }
    } else if (page == Custom) {
        if (sel == 3) {
            go(Detail, 4);
            return;
        }
        cfg.mode = 0;
        if (sel == 2)
            cfg.resolution = output;
        else {
            // An exclusive mode can exceed the desktop in both dimensions.
            auto adjust = [&](int value, int low, int high, bool selected) {
                low = min(low, high);
                value = clamp(value, low, high);
                return selected ? clamp(value + d * (enter ? 10 : 1), low, high) : value;
            };
            cfg.resolution.width = adjust(cfg.resolution.width, 640, output.width, sel == 0);
            cfg.resolution.height = adjust(cfg.resolution.height, 360, output.height, sel == 1);
        }
    } else if (page == Controller) {
        if (sel == 1) {
            scan();
            status = "Scan complete";
            return;
        }
        if (sel == 4 || sel == 5) {
            go(sel == 4 ? Axes : Buttons);
            return;
        }
        if (sel == 0) {
            if (devices.empty())
                return;
            int i = int(find(devices.begin(), devices.end(), device) - devices.begin());
            device = devices[wrap(i + d, int(devices.size()))];
            cfg.pad = true;
            kind = device >= 4 ? 2 : 3;
            switching = true;
        }
        if (sel == 2)
            m.dz = wrap(m.dz + d, 46);
        if (sel == 3)
            m.gain = 25 + 5 * wrap((m.gain - 25) / 5 + d, 36);
        if (sel == 6) {
            lock_guard<mutex> guard(deviceLock);
            m = defaults(m.device);
        }
        mapping = !switching;
    } else if (page == Axes || page == Invert) {
        if (sel == 4 && page == Axes) {
            go(Invert);
            return;
        }
        if (sel >= 4) {
            if (page == Axes)
                go(Controller, 4);
            else
                go(Axes, 4);
            return;
        }
        if (page == Axes)
            m.cycleAxis(sel, d);
        else
            m.invert[sel] ^= 1;
        mapping = true;
    } else if (page == Buttons || page == MoreButtons) {
        if (sel == 5) {
            if (page == Buttons)
                go(MoreButtons);
            else
                go(Buttons, 5);
            return;
        }
        int n = sel + (page == Buttons ? 0 : 5);
        nextButton(m, n, d);
        mapping = true;
    } else if (page == Backups) {
        if (sel == 0) {
            slot = wrap(slot + d, 8);
            backups();
        }
        if (sel == 1 && !slots.empty())
            which = wrap(which + d, int(slots.size()));
        if (sel == 2 && !slots.empty())
            go(ConfirmSlot);
        if (sel == 3 && enter) {
            unsigned skipped = snapshot();
            backups();
            status = (skipped & settingsSkipped) ? "Skip config " : skipped ? "Skipped " : "Backup current";
            for (int j = 0; j < 8; j++)
                if (skipped & (1u << j))
                    status += to_string(j) + " ";
        }
        if (sel == 4 && enter) {
            if (restoreOnExit) {
                scheduleRestore(false);
                status = "Restore cancelled";
            } else
                go(ConfirmReset);
        }
        if (sel == 5 && enter) {
            bool next = !rolling;
            setpref(L"Rolling", next);
            rolling = next;
        }
        if (sel == 6)
            go(Native, 6);
        return;
    } else {
        if (!enter)
            return;
        if (!sel)
            go(Backups, page == ConfirmSlot ? 2 : 4);
        else if (page == ConfirmSlot) {
            auto src = slots.at(which);
            bool recovered = restoreSlot(src);
            backups();
            go(Backups);
            status = recovered ? "Old slot isolated" : "Slot restored";
        } else {
            scheduleRestore(true);
            go(Backups, 4);
            status = "Restore on exit";
        }
        return;
    }
    Update u;
    if (mapping) {
        lock_guard<mutex> guard(deviceLock);
        bool same = usingBackup ? !connectedLast && current().connected && backupMapping.device == m.device
                                : identity == activeSection && m.hardware == padCfg.hardware &&
                                  (m.device < 4 || (connectedLast && section(m.device) == identity));
        if (!same) {
            status = "Reconnect device";
            return;
        }
        profile(m, m.device, true, &u);
    }
    if (switching) {
        u.set(L"Device", device + 1);
        if (!temporaryAuto)
            u.set(device >= 4 ? L"LastJoy" : L"LastPad", device);
    }
    bool displayEdit = id == 4 && !(page == Native && sel == 2);
    cfg.persist(u, false);
    u.commit();
    ::cfg = cfg;
    if (displayEdit)
        queueDisplay(GetTickCount64());
    if (kind != -1) {
        game(0xc340fc) = kind == 1;
        game(0xc34048) = 0; // TVBE reads both controller modes.
    }
    {
        lock_guard<mutex> guard(deviceLock);
        if (switching) {
            selectedDevice = device;
            reconnect();
            loadSelected();
        } else if (mapping && usingBackup)
            backupMapping = m;
        else if (mapping && identity == activeSection)
            padCfg = m;
        activate(cfg);
    }
}
static void __cdecl render() {
    try {

        draw();
    } catch (...) {
        status = "File error";
    }
}
} // namespace menu
