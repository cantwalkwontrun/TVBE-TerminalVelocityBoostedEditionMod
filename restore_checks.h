// Included by checks.cpp within the shared test fixture.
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
    {
        auto prefix = first.substr(0, first.find("8,16,1,0,1"));
        CHECK(validOriginal(0, prefix + "-8,16,1,0,1\r\n"));
        for (const char *bad : {"8,16,1,0,", "8,,1,0,1", "8,16,1,0,-", "8,16,1,0,1-2"})
            CHECK(!validOriginal(0, prefix + bad));
        auto marker = root / L"originals.saved";
        auto digest = readBytes(marker);
        auto live = readBytes(paths[0]);
        writeBytes(marker, "1");
        writeBytes(original(0), prefix + "8,16,1,0,");
        sealOriginals();
        CHECK(readBytes(marker) == "1" && fails(restoreSettings));
        CHECK(fs::exists(ini) && readBytes(paths[0]) == live);
        writeBytes(marker, digest);
        puts("PASS malformed original settings cannot be sealed or restored");
    }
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
    CHECK(fs::remove(paths[1]) && fs::remove(paths[1].parent_path()));
    scheduleRestore(true);
    finishRestore();
    CHECK(!restoreOnExit);
    CHECK(readBytes(paths[0]) == first && readBytes(paths[1]) == readBytes(original(1)) &&
          !fs::exists(ini));
    printf("PASS missing originals, partial failure rollback, one-shot reset and successful recovery\n");
    auto journal = root / L"restore-pending";
    fs::create_directory(journal);
    writeBytes(journal / "vox.ini", "prior");
    CHECK(fs::remove(paths[1]) && fs::remove(paths[1].parent_path()));
    writeBytes(journal / "settings.ini", "prior system");
    writeBytes(journal / "profile.ini", "[TVBE]\nRestore=0\n");
    rollbackSettings();
    CHECK(readBytes(paths[1]) == "prior system");
    puts("PASS missing settings directory during restore and pending rollback");
    CHECK(readBytes(paths[0]) == "prior" && !fs::exists(journal));
