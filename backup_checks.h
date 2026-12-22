// Included by checks.cpp within the shared test fixture.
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
    CHECK(fs::remove(file) && fs::remove(docs));
    auto missingFolderSource = history[0].front();
    CHECK(!restoreSlot(missingFolderSource) && readBytes(file) == good);
    puts("PASS verified slot restore recreates an absent game data folder");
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
    {
        auto latest = history[0].front().parent_path();
        auto earlier = latest.parent_path() / (L"2000-01-01 00-00-00-000" + latest.filename().wstring().substr(23));
        fs::rename(latest, earlier);
        indexed = false;
        indexHistory();
        CHECK(history[0].front().parent_path() == earlier);
        other[270] = 34;
        writeBytes(file, other);
        snapshot(true);
        CHECK(rollingHistory.size() == 30 && fs::exists(earlier / slotname(0)));
        CHECK(sequenceOf(history[0].front().parent_path()) > sequenceOf(earlier));
        puts("PASS clock rollback across restart and rolling cleanup");
    }
    {
        auto imported = root / L"Backups" / L"2026-12-25 00-00-00-000-12345-42141-5";
        fs::create_directory(imported);
        auto unnumbered = imported / slotname(0);
        writeBytes(unnumbered, good);
        writeBytes(unnumbered.wstring()+L".sha256", signature(good));
        writeBytes(imported / L"TVBE-rolling", "TVBE-30");
        indexed = false;
        indexHistory();
        pruneManaged();
        CHECK(rollingHistory.size()==30);
        CHECK(verifiedSlot(unnumbered)==good && fs::exists(imported/L"TVBE-rolling"));
        puts("PASS mixed-version retention protects unnumbered rolling saves");
    }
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
    auto recoverable = history[1].front();
    writeBytes(second, good);
    snapshot(true);
    writeBytes(history[1].front().wstring() + L".sha256", "corrupt");
    fs::remove(second);
    for (int j = 0; j < 32; ++j) {
        other[302] = char(1 + j);
        writeBytes(file, other);
        snapshot(true);
    }
    CHECK(verifiedSlot(recoverable) != good);
    CHECK(legacy(fs::path(L"2025-12-15 12-23-01-210") / slotname(1)));
    CHECK(!legacy(fs::path(L"abcdefghijklmnopqrstuvw") / slotname(1)));
    rolling = false;
    printf("PASS opt-in rolling limit preserves prior history\n");
    printf("PASS deduplication, valid restore, corruption and staging isolation\n");
