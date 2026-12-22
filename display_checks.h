// Included by checks.cpp within the shared test fixture.
    auto contents = readBytes(ini);
    writeBytes(ini,"\xef\xbb\xbf[tvbe]\r\nfps=90\r\nStick=0\r\n; comment\r\n");
    CHECK(Preferences::load().limit == 90 && !Preferences::load().pad);
    setpref(L"Mode",2);
    CHECK(pref(L"FPS",0)==90 && readBytes(ini).find("; comment")!=string::npos);
    writeBytes(ini,"\xef\xbb\xbf[Gamepad -1]\nGain=137\n");
    Mapping bom;
    profile(bom,-1,false);
    CHECK(bom.gain==137);
    for (const char *bad : {"1oops", "off", "2", "-1", "9999999999999", ""}) {
        writeBytes(ini, string("[TVBE]\nRestore=") + bad + "\nRESTORE=1\n");
        CHECK(!restoreRequested());
    }
    writeBytes(ini, "[TVBE]\nRestore = 1 \r\n");
    CHECK(restoreRequested());
    puts("PASS malformed or duplicate profile entries cannot trigger settings restore");
    {
        atomic<bool> consistent = true;
        setpref(L"FPS", 90);
        jthread reader([&] {
            try {
                for (int i = 0; i < 200; ++i) {
                    int value = pref(L"FPS", 0);
                    if (value != 90 && value != 120)
                        consistent = false;
                }
            } catch (...) {
                consistent = false;
            }
        });
        for (int i = 0; i < 30; ++i)
            setpref(L"FPS", i % 2 ? 90 : 120);
        reader.join();
        CHECK(consistent);
    }
    puts("PASS concurrent profile reads and atomic updates");
    puts("PASS BOM profile, controller section and comment preservation");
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
    fallback.persist(keep);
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
    menu::go(menu::Native);
    keys[0x4b] = 1;
    pick(4, 0, false);
    int resets = 0;
    auto accept = [&](DisplayMode) { ++resets; return true; };
    applyDisplay(displayDue - 1, accept);
    CHECK(!resets && pref(L"Width", 0) == 4000);
    applyDisplay(displayDue, accept);
    CHECK(resets == 1 && !displayDue);
    CHECK(cfg.mode == 0 && cfg.resolution == primary.size && pref(L"Width", 0) == 2560 && pref(L"Height", 0) == 1440);
    primary.exclusive.push_back(primary.size);
    cfg.resolution = {900, 600};
    pick(4, 0);
    CHECK(cfg.mode == 1 && cfg.resolution == primary.size);
    cfg.resolution = {4000, 2200};
    menu::go(menu::Custom);
    keys[0x4b] = 1;
    pick(4, 0, false);
    applyDisplay(displayDue, accept);
    CHECK(resets == 2);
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
    applyDisplay(displayDue, accept);
    CHECK((Preferences::load().resolution == Output{600, 999}));
    keys[0x4b] = 1;
    pick(4, 1, false);
    int tries = 0;
    applyDisplay(displayDue, [&](DisplayMode m) { ++tries; return m == activeDisplay; });
    CHECK(tries == 2 && displayNotice && cfg.resolution == activeDisplay.size);
    CHECK(Preferences::load().resolution == activeDisplay.size);
    keys[0x4b] = 1;
    pick(4, 1, false);
    held = CreateFileW(ini.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    applyDisplay(displayDue, accept);
    CloseHandle(held);
    CHECK(displayNotice && selectedDisplay() == activeDisplay && cfg.resolution == Preferences::load().resolution);
    keys[0x4b] = 1;
    pick(4, 1, false);
    int attempts = 0;
    applyDisplay(displayDue, [&](DisplayMode) { ++attempts; return false; });
    CHECK(attempts == 2 && outputUnknown && !border && selectedDisplay() == activeDisplay);
    queueDisplay(0);
    applyDisplay(displayDue, [&](DisplayMode) { ++attempts; return true; });
    CHECK(!outputUnknown && attempts == 3 && !displayNotice);
    printf("PASS deferred display updates, coalescing, failed switch and locked profile rollback\n");
    for (int outcome : {0, 1, 2}) {
        // A newer request can arrive during a successful reset, a rejected
        // reset, or a reset followed by a failed attempt to save the mode.
        recordDisplay({2, {2560, 1440}});
        cfg.mode = 0;
        cfg.resolution = {1280, 720};
        setpref(L"Width", 2560);
        if (outcome == 2) {
            held = CreateFileW(ini.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            CHECK(held != INVALID_HANDLE_VALUE);
        }
        queueDisplay(100);
        int changes = 0;
        applyDisplay(500, [&](DisplayMode) {
            if (++changes > 1)
                return true;
            lock_guard guard(displayLock);
            cfg.resolution = {1600, 900};
            queueDisplay(600);
            return outcome != 1;
        });
        if (outcome == 2)
            CloseHandle(held);
        CHECK(changes == (outcome == 0 ? 1 : 2));
        CHECK(displayDue == 1000 && cfg.resolution.width == 1600 && !displayNotice);
        CHECK(activeDisplay.size.width == (outcome == 0 ? 1280 : 2560));
        CHECK(pref(L"Width", 0) == activeDisplay.size.width);
        applyDisplay(1000, accept);
        CHECK(!displayDue && activeDisplay.size.width == 1600 && pref(L"Width", 0) == 1600);
    }
    puts("PASS overlapping display requests survive success and rollback without premature persistence");
    for (bool succeed : {true, false}) {
        recordDisplay({0, {800, 600}});
        cfg.resolution = {1280, 720};
        queueDisplay(100);
        int nestedCalls = 0;
        applyDisplay(500, [&](DisplayMode target) {
            if (target.size.width == 1280) {
                cfg.resolution = {1600, 900};
                queueDisplay(600);
            }
            applyDisplay(1000, [&](DisplayMode) { ++nestedCalls; return true; });
            return succeed || target.size.width == 800;
        });
        CHECK(!nestedCalls && displayDue == 1000 && activeDisplay.size.width == (succeed ? 1280 : 800));
        applyDisplay(1000, accept);
        CHECK(!displayDue && activeDisplay == selectedDisplay() && pref(L"Width", 0) == 1600);
    }
    puts("PASS reentrant display service preserves requests during reset and rollback");
    primary = savedPrimary;
    cfg = savedCfg;
    writeBytes(ini, contents);
    printf("PASS device handoff, back navigation, custom display bounds and presets\n");
    printf("PASS control capabilities, vibration routing, mixed-case keys, exclusive fallback\n");
    printf("PASS Auto raw controller selection and profile changes across reconnection\n");
    menu::owner = 2;
    menu::go(menu::ConfirmSlot);
    pick(2, 0);
    CHECK(menu::page == menu::Backups && game(0xc57248) == 2);
    menu::go(menu::ConfirmReset);
    keys[1] = 1;
    pick(2, 0, false);
    CHECK(menu::page == menu::Backups && game(0xc57248) == 4);
    pick(2, 4);
    CHECK(menu::page == menu::ConfirmReset);
    pick(2, 1);
    CHECK(restoreOnExit && pref(L"Restore", 0) == 1 && menu::page == menu::Backups);
    pick(2, 4);
    CHECK(!restoreOnExit && !pref(L"Restore", 0));
    finishRestore();
    CHECK(fs::exists(ini));
