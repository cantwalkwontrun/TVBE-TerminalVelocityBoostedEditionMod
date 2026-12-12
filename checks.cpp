#define TVBE_TEST
#include "tv.cpp"
#define CHECK(x)                                                                                        \
    do {                                                                                                \
        if (!(x)) {                                                                                     \
            fprintf(stderr, "Failed line %d: %s\n", __LINE__, #x);                                      \
            return 1;                                                                                   \
        }                                                                                               \
    } while (false)
int main() {
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    configured = 1;
    Mapping m;
    Pad p;
    XINPUT_GAMEPAD g{};
    g.sThumbLX = 16000;
    g.sThumbLY = -30000;
    g.sThumbRX = 32767;
    g.sThumbRY = -32768;
    g.bRightTrigger = 200;
    g.wButtons = 4096 | 32768;
    p = fromXbox(0, g);
    CHECK(p.down(16) && p.down(1) && p.down(4) && !p.down(0) && !p.down(17));
    CHECK(scaled(m, p, 0) > 24000 && scaled(m, p, 0) < 31000 && scaled(m, p, 1) < -58000);
    CHECK(scaled(m, p, 3) == -65535 && scaled(m, p, 2) == 65535);
    CHECK(menuKeys(p, m) & XINPUT_GAMEPAD_A);
    CHECK(menuKeys(p, m) & XINPUT_GAMEPAD_DPAD_DOWN);
    for (int axis : {2, 4}) {
        Mapping flight;
        flight.axes[1] = axis;
        Pad stick{};
        stick.connected = true;
        for (int y : {-30000, 0, 30000}) {
            stick.axis[1] = stick.axis[axis - 1] = y;
            flight.invert[1] = 0;
            int pitch = scaled(flight, stick, 1);
            WORD expected = y > 0 ? XINPUT_GAMEPAD_DPAD_UP : y < 0 ? XINPUT_GAMEPAD_DPAD_DOWN : 0;
            CHECK(menuKeys(stick, flight) == expected);
            flight.invert[1] = 1;
            CHECK(menuKeys(stick, flight) == expected);
            CHECK(scaled(flight, stick, 1) == -pitch);
        }
    }
    printf("PASS gameplay-only Y inversion on both sticks\n");
    Mapping remap;
    remap.axes[1] = 5;
    remap.btn[8] = 15;
    XINPUT_GAMEPAD lt{};
    lt.bLeftTrigger = 255;
    CHECK(menuKeys(fromXbox(0, lt), remap) == XINPUT_GAMEPAD_A);
    remap.axes[1] = 0;
    lt.bLeftTrigger = 0;
    lt.sThumbLY = 32767;
    CHECK(menuKeys(fromXbox(0, lt), remap) == XINPUT_GAMEPAD_DPAD_UP);
    for (int value : {3980, -3980}) {
        Pad low{};
        low.connected = true;
        low.axis[3] = value;
        for (int ticks : {64, 256}) {
            throttle = {};
            game(0xc3404c) = 32768;
            game(0xc202f0) = 65536 / ticks;
            for (int tick = 0; tick < ticks; tick++)
                applyAxes(low, m);
            printf("Throttle %d ticks %d delta %d\n", value, ticks, game(0xc3404c) - 32768);
            CHECK(game(0xc3404c) - 32768 == scaled(m, low, 3));
        }
    }
    throttle = {};
    game(0xc202f0) = 700;
    game(0xc3404c) = 32768;
    applyAxes(p, m);
    CHECK(game(0xc3404c) == 32068 && game(0xc6b488) > 24000 && game(0xc6b480) > 58000 &&
          game(0xc6b41c) == 65535);
    for (int i = 0; i < 7; i++)
        game(0x7c7550 + i * 4) = 1 << i;
    publish(p);
    buttons();
    CHECK(game(0xc20340) == (1 | 8 | 32));
    buttons();
    CHECK(game(0xc20340) == (1 | 8));
    publish(fromXbox(1, g));
    buttons();
    CHECK(game(0xc20340) == (1 | 8 | 32));
    buttons();
    CHECK(game(0xc20340) == (1 | 8));
    publish(Pad{});
    buttons();
    CHECK(!game(0xc20340));
    m.invert[0] = 1;
    CHECK(scaled(m, p, 0) < 0);
    m.axes[0] = 3;
    CHECK(scaled(m, p, 0) == -65535);
    m.axes[0] = 0;
    CHECK(!scaled(m, p, 0));
    m = Mapping{};
    p.axis[0] = 3400;
    CHECK(!scaled(m, p, 0));
    for (int ax = 0; ax < 4; ax++) {
        int last = -65536;
        for (int i = -32768; i <= 32767; i++) {
            p.axis[ax] = i;
            int a = scaled(m, p, ax);
            CHECK(a >= last && a <= 65535 && a >= -65535);
            last = a;
        }
    }
    printf("PASS axes, dead zone, inversion, remap, held/edge buttons, disconnect, menu and 262144 "
           "positions\n");
    Pad probe;
    printf("physical slot 1 %d, Windows joystick 1 %d\n", query(0, probe), query(4, probe));
    root = fs::temp_directory_path() / (L"TVBE-test-" + uniqueTag());
    CHECK(fs::create_directory(root));
    struct Cleanup {
        ~Cleanup() {
            error_code ec;
            fs::remove_all(root, ec);
        }
    } cleanup;
    ini = root / L"profile.ini";
    m.axes[2] = 5;
    m.invert[2] = 1;
    m.btn[6] = 11;
    m.gain = 184;
    m.dz = 5;
    profile(m, 1, true);
    Mapping r;
    profile(r, 1, false);
    CHECK(r.axes[2] == 5 && r.invert[2] && r.btn[6] == 11 && r.gain == 184 && r.dz == 5);
    profile(r, 2, false);
    CHECK(r.gain == 100);
    printf("PASS profile round trip and device separation\n");

    primary.detect();
    int adapter = primaryAdapter();
    printf("D3D9 primary adapter %d\n", adapter);
    CHECK(adapter >= 0);
    cfg = Preferences::load();
    loadSelected();
    printf("Primary display %d x %d at %d Hz with %zu modes\n", primary.size.width, primary.size.height,
           primary.hz, primary.modes.size());
    CHECK(primary.index(primary.size));
    unsigned char keys[520]{};
    game(0xc34024) = int(keys);
    auto pick = [&](int id, int sel, bool enter = true) {
        game(0xc57240) = id;
        game(0xc57248) = sel;
        game(0xc57244) = 6;
        for (int a = 0xc57200; a <= 0xc57218; a += 4)
            game(a) = int("Stock");
        keys[28] = enter;
        menu::render();
    };
    pick(5, 0, false);
    CHECK(string((char *)game(0xc57204)) == "Control : Gamepad");
    pick(5, 0);
    CHECK(!cfg.pad);
    pick(5, 0);
    pick(5, 0);
    pick(5, 0);
    CHECK(cfg.pad);
    pick(5, 3);
    pick(5, 4);
    pick(5, 4);
    pick(5, 0);
    pick(5, 1);
    Mapping saved;
    profile(saved, padCfg.device, false);
    CHECK(saved.invert[0] && saved.invert[1]);
    pick(4, 2);
    CHECK(cfg.limit == Preferences::load().limit);
    pick(4, 6);
    pick(4, 4);
    pick(4, 0);
    CHECK(cfg.mode == 0);
    pick(3, 6);
    CHECK(cfg.stereo);
    docs = root / L"documents";
    fs::create_directories(docs);

    auto fails = [](auto fn) {
        try {
            fn();
            return false;
        } catch (...) {
            return true;
        }
    };
    CHECK(snapshot() == 0 && !latestSettings.empty());
    auto profileOnly = latestSettings;
    CHECK(snapshot() == 0 && latestSettings == profileOnly);
    indexed = false;
    CHECK(snapshot() == 0 && latestSettings == profileOnly);
    string good(124517, 0);
    good[0] = 'A';
    good[60] = 's';
    string other = good;
    other[250] = 'a';
    auto file = docs / slotname(0);
    writeBytes(file, good.substr(0, 113));
    CHECK(snapshot() == 1 && history[0].empty());
    writeBytes(file, good);
    snapshot();
    snapshot(true);
    CHECK(history[0].size() == 1);
    writeBytes(file, other);
    pick(2, 6);
    pick(2, 2);
    pick(2, 1);
    CHECK(readBytes(file) == good && history[0].size() == 2);
    auto broken = history[0][0];
    writeBytes(broken, "!");
    CHECK(fails([&] { restoreSlot(broken); }) && readBytes(file) == good);
    writeBytes(broken, good);
    CHECK(fails([&] { restoreSlot(broken); }) && readBytes(file) == good);
    auto staged = root / "stage-test";
    fs::create_directory(staged);
    writeBytes(staged / slotname(1), good);
    indexed = false;
    indexHistory();
    CHECK(history[1].empty());
    rolling = true;
    for (int i = 0; i < 33; i++) {
        other[270] = char(i + 1);
        writeBytes(file, other);
        snapshot(true);
    }
    CHECK(rollingHistory.size() == 30 && history[0].size() == 32);
    auto prunable = history[0].front();
    auto pinned = readBytes(prunable);
    snapshot();
    auto safe = history[0].front();
    CHECK(safe != prunable && !fs::exists(safe.parent_path() / "TVBE-rolling"));
    for (int j = 0; j < 31; j++) {
        other[300] = char(j + 1);
        writeBytes(file, other);
        snapshot(true);
    }
    CHECK(!fs::exists(prunable) && verifiedSlot(safe) == pinned);
    writeBytes(file, "");
    pick(2, 3);
    CHECK(backupError && menu::status == "Skipped 0 ");
    bool isolated = restoreSlot(safe);
    CHECK(isolated && readBytes(file) == pinned && fs::exists(root / "Quarantine"));
    CHECK(fs::file_size(fs::directory_iterator(root / "Quarantine")->path() / slotname(0)) == 0);
    CHECK(!backupError);
    auto stamp = fs::last_write_time(file);
    other[888] = 'z';
    writeBytes(file, other);
    fs::last_write_time(file, stamp);
    snapshot(true);
    CHECK(verifiedSlot(history[0].front()) == other);
    auto second = docs / slotname(1);
    writeBytes(second, good);
    snapshot(true);
    auto protectedCopy = history[1].front();
    auto locked = CreateFileW(second.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(locked != INVALID_HANDLE_VALUE);
    other[777] = 'q';
    writeBytes(file, other);
    unsigned mask = snapshot(false, true);
    CloseHandle(locked);
    CHECK(mask == 2 && verifiedSlot(history[0].front()) == other);
    for (int j = 0; j < 32; j++) {
        other[301] = char(1 + j);
        writeBytes(file, other);
        snapshot(true);
    }
    CHECK(fs::exists(protectedCopy));
    writeBytes(second, other);
    snapshot(true);
    CHECK(!fs::exists(protectedCopy));
    CHECK(rollingHistory.size() == 30);
    CHECK(snapshot() == 0 && !backupError);
    printf("PASS identical timestamps, locked sibling, rolling expiry, fresh status\n");
    printf("PASS truncation, manual pinning, skipped slot warning and quarantine recovery\n");
    rolling = false;
    printf("PASS opt-in rolling limit preserves prior history\n");
    printf("PASS deduplication, valid restore, corruption and staging isolation\n");
    Pad nav{};
    nav.connected = true;
    nav.axis[0] = nav.axis[1] = 32767;
    for (int gain : {25, 45, 100, 200}) {
        Mapping test;
        test.gain = gain;
        test.invert[0] = test.invert[1] = 1;
        CHECK(menuKeys(nav, test) == (XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_RIGHT));
    }
    publish(nav);
    XINPUT_STATE a{}, b{};
    CHECK(!TVState(0, &a) && !TVState(0, &b) && a.dwPacketNumber == b.dwPacketNumber);
    nav.axis[1] = 0;
    publish(nav);
    TVState(0, &b);
    CHECK(a.dwPacketNumber != b.dwPacketNumber);
    pick(5, 3);
    pick(5, 5);
    pick(5, 5);
    pick(5, 3);
    CHECK(padCfg.btn[8] == 2 && padCfg.btn[9] == 1);
    keys[0x4b] = 1;
    pick(5, 4, false);
    CHECK(padCfg.btn[9] != 0 && padCfg.btn[8] != padCfg.btn[9]);
    printf("PASS mapping conflicts, navigation gain, both inversions, stable packets\n");
    pick(5, 5);
    CHECK(menu::page == menu::Buttons && game(0xc57248) == 5);
    pick(5, 5);
    keys[1] = 1;
    pick(5, 0, false);
    CHECK(menu::page == menu::Buttons && game(0xc57248) == 5);
    auto before = cfg.limit;
    auto speed = fps;
    auto held =
        CreateFileW(ini.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    pick(4, 2);
    CloseHandle(held);
    CHECK(menu::status == "File error" && cfg.limit == before && fps == speed &&
          Preferences::load().limit == before);
    printf("PASS locked preferences leave menu, file and live FPS consistent\n");
    pick(5, 3);
    pick(5, 5);
    pick(5, 5);
    using timer = chrono::steady_clock;
    vector<double> times;
    for (int i = 0; i < 40; i++) {
        auto start = timer::now();
        pick(5, 0);
        CHECK(menu::status.empty());
        times.push_back(chrono::duration<double, milli>(timer::now() - start).count());
    }
    sort(times.begin(), times.end());
    printf("40 edits median %.3f ms p95 %.3f ms\n", times[19], times[37]);
    selectedDevice = -1;
    connectedLast = false;
    caps[0].wNumAxes = 2;
    caps[0].wNumButtons = 10;
    auto two = defaults(4);
    CHECK(!two.axes[2] && !two.axes[3]);
    two.cycleAxis(1, 1);
    CHECK(!two.axes[1]);
    two.cycleAxis(1, -1);
    CHECK(two.axes[1] == 2);
    caps[0].wMid = 99;
    caps[0].wPid = 1;
    nav.id = 4;
    refreshMapping(nav);
    CHECK(padCfg.device == 4 && padCfg.btn[0] == 1);
    padCfg.gain = 155;
    profile(padCfg, 4, true);
    refreshMapping(Pad{});
    caps[0].wPid = 2;
    refreshMapping(nav);
    CHECK(padCfg.gain == 100);
    refreshMapping(Pad{});
    caps[0].wPid = 1;
    refreshMapping(nav);
    CHECK(padCfg.gain == 155);
    Mapping js = defaults(4);
    CHECK(js.buttonCount == 10);
    for (int j = 0; j < 50; j++) {
        nextButton(js, 8, 1);
        CHECK(js.btn[8] <= 10 && js.btn[8] != js.btn[7] && js.btn[8] != js.btn[9]);
    }
    Mapping xbox;
    xbox.btn[8] = 11;
    Pad dpad{};
    dpad.id = 0;
    dpad.connected = true;
    dpad.buttons = 1ULL << 10;
    CHECK(menuKeys(dpad, xbox) == XINPUT_GAMEPAD_DPAD_UP);
    dpad.id = 2;
    publish(dpad);
    CHECK(routedIndex(0) == 2);
    dpad.id = 4;
    publish(dpad);
    CHECK(routedIndex(0) == MAXDWORD);
    auto contents = readBytes(ini);
    writeBytes(ini, "[tvbe]\r\nfps=90\r\nFPS =100\r\nrestore=1\r\n");
    setpref(L"FPS", 120);
    setpref(L"Restore", 0);
    CHECK(pref(L"FPS", 0) == 120 && pref(L"Restore", 1) == 0 &&
          readBytes(ini).find("100") == string::npos);
    setpref(L"Mode", 1);
    primary.exclusive.clear();
    auto fallback = Preferences::load();
    CHECK(fallback.mode == 2);
    Update keep;
    fallback.persist(keep, false);
    keep.commit();
    CHECK(pref(L"Mode", 0) == 1);
    primary.exclusive = {{4000, 2200}};
    setpref(L"Width", 4000);
    setpref(L"Height", 2200);
    CHECK(Preferences::load().resolution.width == 4000);
    auto savedPrimary = primary;
    auto savedCfg = cfg;
    primary.size = {2560, 1440};
    primary.modes = {primary.size, {1280, 720}};
    cfg = Preferences::load();
    menu::owner = 4;
    menu::go(menu::Custom);
    keys[0x4b] = 1;
    pick(4, 0, false);
    CHECK(cfg.mode == 0 && (Preferences::load().resolution == Output{2559, 1440}));
    menu::go(menu::Native);
    pick(4, 1);
    CHECK(cfg.resolution == primary.size);
    cfg.resolution = {900, 600};
    keys[0x4b] = 1;
    pick(4, 1, false);
    CHECK(cfg.resolution == primary.modes.back());
    primary.size = {600, 1000};
    menu::go(menu::Custom);
    keys[0x4b] = 1;
    pick(4, 1, false);
    CHECK((Preferences::load().resolution == Output{600, 999}));
    primary = savedPrimary;
    cfg = savedCfg;
    writeBytes(ini, contents);
    printf("PASS device handoff, back navigation, custom display bounds and presets\n");
    printf("PASS control capabilities, vibration routing, mixed-case keys, exclusive fallback\n");
    printf("PASS Auto WinMM selection and profile changes across reconnection\n");
    auto paths = settingsFiles();
    fs::create_directories(paths[1].parent_path());
    writeBytes(paths[0], "musicFlag\n1\nsoundFlag\n1\nmixSpeed\n48000\nmouseSenseX,mouseSenseY,"
                         "mouseMotion,mouseLeftButton,mouseRightButton\n8,16,1,0,1\n");
    writeBytes(paths[1], "[MainWindow]\nsizeX=1280\nsizeY=720\n[Graphics]\ngamePIXX=1280\ngamePIXY="
                         "720\ncurrentBoard=0\nrunWindowed=1\n[Sound]\nmixer53=1\n");
    held = CreateFileW(paths[1].c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    other[800] = 'x';
    writeBytes(file, other);
    auto skippedConfig = snapshot(false, true);
    CloseHandle(held);
    CHECK(skippedConfig == settingsSkipped && settingsError && verifiedSlot(history[0].front()) == other);
    CHECK(snapshot(true) == 0 && settingsError);
    CHECK(snapshot(false, true) == 0 && !settingsError);
    printf("PASS profile-only deduplication and locked settings isolation\n");
    writeBytes(paths[0], "musicFlag\n0");
    writeBytes(paths[1], "[MainWindow]\nsizeX=800");
    setpref(L"Restore", 1);
    held =
        CreateFileW(paths[1].c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    CHECK(fails(restoreSettings));
    CloseHandle(held);
    CHECK(readBytes(paths[0]) == "musicFlag\n0" && readBytes(paths[1]) == "[MainWindow]\nsizeX=800" &&
          !pref(L"Restore", 0));
    auto first = readBytes(original(0));
    auto secondOriginal = readBytes(original(1));
    writeBytes(original(0), "musicFlag");
    writeBytes(original(1), "[MainWindow]");
    CHECK(fails(restoreSettings) && fs::exists(ini) && readBytes(paths[1]) == "[MainWindow]\nsizeX=800");
    writeBytes(original(1), secondOriginal);
    writeBytes(original(0), first + "extra\n1\n");
    CHECK(fails(restoreSettings));
    fs::remove(original(0));
    CHECK(fails(restoreSettings));
    CHECK(!fs::exists(original(0)));
    writeBytes(original(0), first);
    restoreSettings();
    CHECK(readBytes(paths[0]) == first && readBytes(paths[1]) == readBytes(original(1)) &&
          !fs::exists(ini));
    printf("PASS missing originals, partial failure rollback, one-shot reset and successful recovery\n");
    auto journal = root / L"restore-pending";
    fs::create_directory(journal);
    writeBytes(journal / "vox.ini", "prior");
    writeBytes(journal / "profile.ini", "[TVBE]\nRestore=0\n");
    rollbackSettings();
    CHECK(readBytes(paths[0]) == "prior" && !fs::exists(journal));
    char buf[] = "abc";
    PatchSet changes;
    changes.add((uintptr_t)buf, "a", "A");
    changes.add((uintptr_t)(buf + 1), "b", "B");
    auto writer = [&](uintptr_t ptr, const char *value, size_t n) {
        if (*value == 'B')
            return false;
        memcpy((void *)ptr, value, n);
        return true;
    };
    CHECK(!changes.apply(writer) && string(buf) == "abc");
    auto partial = [](uintptr_t ptr, const char *value, size_t n) {
        memcpy((void *)ptr, value, n);
        return *value != 'B';
    };
    CHECK(!changes.apply(partial) && string(buf) == "abc");
    buf[1] = 'x';
    CHECK(!changes.valid());
    printf("PASS patch preflight and rollback\n");
    for (int i = 0; i < 24; ++i)
        originalMixer[i] = float(i) / 24;
    auto baseline = originalMixer;
    auto stereo = plan(true, true);
    auto normal = plan(true, false);
    auto start = normal.edits.size();
    CHECK(stereo.edits.size() == start + 3);
    auto &begin = stereo.edits[start], &end = stereo.edits[start + 1], &live = stereo.edits[start + 2];
    CHECK(begin.addr == 0x407992 && end.addr == 0x4079d2 && live.addr == 0x7c36f8);
    CHECK(begin.after == PatchSet::word((uintptr_t)originalMixer.data()));
    CHECK(end.after == PatchSet::word((uintptr_t)(originalMixer.data() + 24)));
    CHECK(live.before == string((const char *)baseline.data(), 96));
    CHECK(live.after == string((const char *)stereoMix.data(), 96));
    CHECK(originalMixer == baseline);
    printf("PASS stereo serializer range and original mixer isolation\n");
}
