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
    array<Pad,20> found{};
    for (int i = 0; i < int(found.size()); i++) {
        bool online = poll.read(i, found[i]);
        if (online || i == selectedDevice)
            devices.push_back(i);
        if (online && selectedDevice < 0 && autoSlot < 0)
            autoSlot = i;
    }
    int id = selectedDevice < 0 ? autoSlot : selectedDevice;
    const Pad chosen = id >= 0 ? found[id] : Pad{};
    loadSelected(chosen);
    if (analogue) {
        if (selectedDevice >= 4) {
            for (int i = 0; i < 4; ++i)
                if (found[i].connected && (backupSlot < 0 || i == lastXbox))
                    backupSlot = i;
        }
        routeControllers(chosen, backupSlot >= 0 ? found[backupSlot] : Pad{});
    }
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
    mouseChoice(game(0xc57248), reinterpret_cast<unsigned char *>(game(gameaddr::keys)));
}
static void draw() {
    int id = game(0xc57240), &sel = game(0xc57248);
    auto key = (unsigned char *)game(gameaddr::keys);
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
    // A pending edit belongs to the profile shown on the previous frame.
    // Discard it on handoff, but allow rescan, device selection and navigation.
    static wstring editing;
    const bool nested = page == Axes || page == Invert || page == Buttons || page == MoreButtons;
    const bool handoff = id == 5 && !editing.empty() && editing != identity;
    if (handoff && nested)
        go(Controller);
    if (handoff)
        status = usingBackup ? "Using gamepad" : "Device changed";
    if (id == 5)
        editing = identity;
    else
        editing.clear();
    Preferences draft;
    const char *notice;
    {
        lock_guard guard(displayLock);
        draft = cfg;
        notice = displayNotice;
    }
    if (id == 4)
        draft.validateDisplay();
    bool switching = false;
    static string rows[7], title;
    title = (char *)game(0xc57200);
    for (int i = 0; i < 6; i++)
        rows[i] = (char *)game(0xc57204 + 4 * i);
    int count = 7;
    static const char *modes[] = {"Windowed", "Fullscreen", "Borderless"};
    static const char *labels[] = {"Turn", "Pitch", "Roll", "Throttle"};
    static const char *actions[] = {"Fire", "Weapon", "Next weapon", "Speed up", "Slow down",
                                    "View", "Radar",  "Pause",       "Confirm",  "Back", "Menu (Esc)"};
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
            rows[2] = "Music Freq : " + to_string(draft.rate);
            rows[3] = string("Playback : ") + (draft.playback == 0 ? "Mono" : draft.playback == 1 ? "Stereo" : "Surround");
            break;
        case 4:
            rows[0] = string("Mode : ") + modes[draft.mode];
            rows[1] = "Size : " + dims(draft.resolution);
            rows[2] = "FPS limit : " + to_string(draft.limit);
            rows[3] = game(0x7c7508) ? "Texture : High" : "Texture : Low";
            rows[4] = game(0xc340b0) ? "Render : SVGA" : "Render : VGA";
            rows[6] = "More Graphics";
            break;
        case 5:
            count = 6;
            if (draft.pad) {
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
        rows[0] = "Width : " + to_string(draft.resolution.width);
        rows[1] = "Height : " + to_string(draft.resolution.height);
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
        count = page == Buttons ? 6 : 7;
        for (int i = 0; i < count - 1; i++) {
            int n = i + (page == Buttons ? 0 : 5);
            rows[i] = string(actions[n]) + " : " + binding(m.btn[n], m.device);
        }
        rows[count - 1] = page == Buttons ? "More Buttons" : "Back";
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
    if (id == 5 && page != Backups && draft.pad && device >= 4 && !online) {
        title = usingBackup ? "Using gamepad" : "Joystick offline";
        if (status == "Scan complete")
            status.clear();
    }
    if (id == 4 && notice)
        title = notice;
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
    const bool editsProfile = nested || (page == Native && draft.pad && sel == 1) ||
                              (page == Controller && (sel == 2 || sel == 3 || sel == 6));
    if (handoff && editsProfile) {
        key[0x1c] = key[0x39] = key[0x4b] = key[0x4d] = 0;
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
        (page == Native && id == 5 && (sel == 5 || (sel == 1 && !draft.pad))) ||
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
        (id == 5 && !(sel == 0 || sel == 3 || (sel == 1 && draft.pad)))))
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
                draft.rate = mixRates[wrap(rateIndex(draft.rate) + d, int(mixRates.size()))];
            else
                draft.playback = wrap(draft.playback + d, 3);
        }
        if (id == 4) {
            if (sel == 6) {
                go(Detail);
                return;
            }
            if (sel == 0) {
                draft.mode = wrap(draft.mode + d, 3);
                if (draft.mode == 1 && primary.exclusive.empty())
                    draft.mode = wrap(draft.mode + d, 3);
                draft.validateDisplay();
            } else if (sel == 1) {
                if (draft.mode == 2)
                    draft.mode = 0;
                const auto &sizes = draft.mode == 1 ? primary.exclusive : primary.modes;
                int n = primary.index(draft.resolution, draft.mode == 1);
                int next = n ? n - 1 + d : (d > 0 ? 0 : -1);
                draft.resolution = sizes[wrap(next, int(sizes.size()))];
            } else if (sel == 2) {
                draft.limit += d * (enter ? 5 : 1);
                if (draft.limit > 240)
                    draft.limit = 30;
                if (draft.limit < 30)
                    draft.limit = 240;
            }
        }
        if (id == 5) {
            if (sel == 3) {
                scan();
                editing.clear(); // Opening the editor accepts the newly scanned profile.
                go(Controller);
                return;
            }
            if (sel == 1) {
                m.invert[1] ^= 1;
                mapping = true;
            } else {
                kind = draft.pad ? (device >= 4 ? 2 : 3) : game(gameaddr::mouseEnabled) ? 1 : 0;
                kind = wrap(kind + d, 4);
                draft.pad = kind >= 2;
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
            draft.limit = clamp(primary.hz, 30, 240);
            if (draft.mode == 1 && !primary.index(output, true))
                draft.mode = 2;
            draft.resolution = output;
        }
        if (sel == 5) {
            draft.mode = 2;
            draft.limit = clamp(primary.hz, 30, 240);
            draft.resolution = output;
        }
    } else if (page == Custom) {
        if (sel == 3) {
            go(Detail, 4);
            return;
        }
        draft.mode = 0;
        if (sel == 2)
            draft.resolution = output;
        else {
            // An exclusive mode can exceed the desktop in both dimensions.
            auto adjust = [&](int value, int low, int high, bool selected) {
                low = min(low, high);
                value = clamp(value, low, high);
                return selected ? clamp(value + d * (enter ? 10 : 1), low, high) : value;
            };
            draft.resolution.width = adjust(draft.resolution.width, 640, output.width, sel == 0);
            draft.resolution.height = adjust(draft.resolution.height, 360, output.height, sel == 1);
        }
    } else if (page == Controller) {
        if (sel == 1) {
            scan();
            editing.clear();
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
            draft.pad = true;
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
        if (sel == (page == Buttons ? 5 : 6)) {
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
        if (!analogue && m.device >= 4 && connectedLast) {
            // The frame loop doesn't poll while keyboard or mouse is selected.
            // Reject a stale edit if the stick vanished or was replaced.
            Pad observed;
            if (!DevicePoll{}.read(m.device, observed) || observed.hardware != padCfg.hardware)
                connectedLast = false;
        }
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
    {
        lock_guard guard(displayLock);
        draft.persist(u);
        u.commit();
        if (!displayEdit) {
            draft.mode = cfg.mode;
            draft.resolution = cfg.resolution;
        }
        cfg = draft;
        if (displayEdit)
            queueDisplay(GetTickCount64());
    }
    if (kind != -1) {
        game(gameaddr::mouseEnabled) = kind == 1;
        game(0xc34048) = 0; // TVBE reads both controller modes.
    }
    {
        lock_guard<mutex> guard(deviceLock);
        if (switching) {
            editing.clear(); // Explicit device changes are intentional.
            selectedDevice = device;
            reconnect();
            loadSelected();
        } else if (mapping && usingBackup)
            backupMapping = m;
        else if (mapping && identity == activeSection)
            padCfg = m;
        activate(draft);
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
