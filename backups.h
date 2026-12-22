static fs::path slotname(int i) { return L"save" + to_wstring(i) + L".dat"; }
static mutex backupLock;
static array<vector<fs::path>, 8> history;
static bool indexed;
static fs::path latestSettings;
static atomic<bool> backupError{false};
static auto settingsFiles() {
    return array<fs::path, 2>{docs / L"vox.ini", docs / L"system" / L"settings.ini"};
}
static fs::path original(int i) { return root / (i ? L"original.ini" : L"original.vox"); }
static bool validHeader(const string &data) {
    // 112-byte record followed by the serialized game state in this Steam build.
    return data.size() == 124517 && data[0] != 0 && data[60] != 0 && memchr(data.data(), 0, 20) &&
           memchr(data.data() + 20, 0, 40) && memchr(data.data() + 60, 0, 40);
}
static string signature(const string &data) { return to_string(data.size()) + " " + hashBytes(data); }
static bool legacy(const fs::path &f) {
    const auto name = f.parent_path().filename().wstring();
    constexpr wchar_t pattern[] = L"####-##-## ##-##-##-###";
    if (name.size() != size(pattern) - 1)
        return false;
    for (size_t i = 0; i < name.size(); ++i)
        if (pattern[i] == L'#' ? (name[i] < L'0' || name[i] > L'9') : name[i] != pattern[i])
            return false;
    return true;
}
static string verifiedSlot(const fs::path &f) {
    auto data = readBytes(f);
    if (!validHeader(data))
        throw runtime_error("header");
    auto check = f;
    check += L".sha256";
    if (fs::exists(check)) {
        if (readBytes(check) != signature(data))
            throw runtime_error("digest");
    } else if (!legacy(f) || data.size() != 124517)
        throw runtime_error("legacy size");
    return data;
}
// Bits 0..7 identify skipped slots. Configuration failures are independent.
static constexpr unsigned settingsSkipped = 1u << 8;
static atomic<bool> settingsError{false};
static bool hasSettings(const fs::path &folder) {
    return fs::is_regular_file(folder / L"settings.ini") ||
           fs::is_regular_file(folder / L"vox.ini") || fs::is_regular_file(folder / L"profile.ini");
}
// The date remains a display label. Recover the publication order from
// the sequence even after a clock correction and a process restart.
static uint64_t lastSequence;
static uint64_t sequenceOf(const fs::path &dir) {
    const auto name = dir.filename().wstring();
    if (name.size() < 43 || name.compare(23, 2, L"-s") || name[41] != L'-')
        return 0;
    uint64_t n = 0;
    for (size_t i = 25; i < 41; ++i) {
        if (name[i] < L'0' || name[i] > L'9')
            return 0;
        n = n * 10 + (name[i] - L'0');
    }
    return n;
}
static bool olderSnapshot(const fs::path &a, const fs::path &b) {
    auto x = sequenceOf(a), y = sequenceOf(b);
    return x == y ? a < b : x < y;
}
static vector<fs::path> rollingHistory;
static void indexHistory() {
    if (indexed)
        return;
    for (auto &v : history)
        v.clear();
    latestSettings.clear();
    rollingHistory.clear();
    lastSequence = 0;
    auto folder = root / L"Backups";
    fs::create_directories(folder);
    for (auto &e : fs::directory_iterator(folder)) {
        if (!e.is_directory() || e.path().filename().wstring().size() < 23)
            continue;
        lastSequence = max(lastSequence, sequenceOf(e.path()));
        if (olderSnapshot(latestSettings, e.path()) && hasSettings(e.path()))
            latestSettings = e.path();
        for (int i = 0; i < 8; i++) {
            auto file = e.path() / slotname(i);
            if (fs::is_regular_file(file))
                history[i].push_back(file);
        }
    }
    for (auto &v : history)
        sort(v.rbegin(), v.rend(), [](const auto &a, const auto &b) {
            return olderSnapshot(a.parent_path(), b.parent_path());
        });
    indexed = true;
}
// Opt-in rolling retention covers only snapshots created with that option on.
static atomic<bool> rolling{false};
static void pruneManaged() {
    if (!rolling)
        return;
    // Never expire unnumbered copies. Imports and downgrades can make
    // them newer than the entire numbered history.
    if (rollingHistory.empty()) {
        for (auto &e : fs::directory_iterator(root / L"Backups"))
            if (e.is_directory() && !fs::is_symlink(e.symlink_status()) &&
                sequenceOf(e.path()) && fs::is_regular_file(e.path() / L"TVBE-rolling"))
                rollingHistory.push_back(e.path());
        sort(rollingHistory.begin(), rollingHistory.end(), olderSnapshot);
    }
    for (size_t n = 0; n + 30 < rollingHistory.size();) {
        auto dir = rollingHistory[n];
        bool keep = false;
        for (const auto &v : history) {
            auto candidate = find_if(v.begin(), v.end(), [&](const auto &p) { return p.parent_path() == dir; });
            if (candidate == v.end())
                continue;
            // Never expire a slot without a readable, verified newer copy.
            if (none_of(v.begin(), candidate, [&](const auto &path) {
                    // Wall-clock labels alone cannot prove a newer copy exists.
                    if (sequenceOf(path.parent_path()) <= sequenceOf(dir))
                        return false;
                    try {
                        verifiedSlot(path);
                        return true;
                    } catch (...) {
                        return false;
                    }
                })) {
                keep = true;
                break;
            }
        }
        if (keep) {
            ++n;
            continue;
        }
        if (fs::is_regular_file(dir / L"TVBE-rolling") &&
            readBytes(dir / L"TVBE-rolling") == "TVBE-30") {
            for (auto &v : history) {
                for (auto it = v.begin(); it != v.end();) {
                    if (it->parent_path() != dir) {
                        ++it;
                        continue;
                    }
                    fs::remove(*it);
                    fs::remove(it->wstring() + L".sha256");
                    it = v.erase(it);
                }
            }
            fs::remove(dir / L"TVBE-rolling");
            if (fs::is_empty(dir))
                fs::remove(dir);
        }
        rollingHistory.erase(rollingHistory.begin() + n);
    }
}
// Legacy installations may have no digest. Check the structure before sealing them.
static bool validOriginal(int index, const string &bytes) {
    if (bytes.empty() || bytes.find('\0') != string::npos)
        return false;
    istringstream in(bytes);
    string line, section;
    map<string, string> fields;
    auto clean = [](string &s) {
        if (!s.empty() && s.back() == '\r')
            s.pop_back();
    };
    while (getline(in, line)) {
        clean(line);
        if (line.empty())
            continue;
        if (!index) {
            string value;
            if (!getline(in, value))
                return false;
            clean(value);
            if (count(line.begin(), line.end(), ',') != count(value.begin(), value.end(), ','))
                return false;
            // Check every signed decimal field, including the one after a final comma.
            size_t pos = 0;
            for (;;) {
                if (pos < value.size() && value[pos] == '-')
                    ++pos;
                const auto end = value.find_first_not_of("0123456789", pos);
                if (pos == value.size() || end == pos)
                    return false;
                if (end == string::npos)
                    break;
                if (value[end] != ',')
                    return false;
                pos = end + 1;
            }
            fields[line] = value;
        } else if (line.front() == '[' && line.back() == ']')
            section = line;
        else if (auto eq = line.find('='); eq != string::npos)
            fields[section + line.substr(0, eq)] = line.substr(eq + 1);
    }
    auto numeric = [&](string k) {
        auto &v = fields[k];
        return !v.empty() && v.find_first_not_of("0123456789") == string::npos;
    };
    if (index == 0)
        return numeric("musicFlag") && numeric("soundFlag") && numeric("mixSpeed") &&
               fields.count("mouseSenseX,mouseSenseY,mouseMotion,mouseLeftButton,mouseRightButton");
    return numeric("[MainWindow]sizeX") && numeric("[MainWindow]sizeY") &&
           numeric("[Graphics]gamePIXX") && numeric("[Graphics]gamePIXY") &&
           numeric("[Graphics]currentBoard") && numeric("[Graphics]runWindowed") &&
           !fields["[Sound]mixer53"].empty();
}
static void sealOriginals() {
    auto marker = root / L"originals.saved";
    if (fs::exists(marker) && readBytes(marker) != "1")
        return;
    if (!fs::exists(original(0)) || !fs::exists(original(1)))
        return;
    auto a = readBytes(original(0)), b = readBytes(original(1));
    if (validOriginal(0, a) && validOriginal(1, b))
        atomicWrite(marker, signature(a) + "\n" + signature(b));
}
static unsigned snapshot(bool saveOnly = false, bool captureOriginals = false) {
    unsigned skipped = 0;
    lock_guard<mutex> lock(backupLock);
    indexHistory();

    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t tag[70];
    swprintf_s(tag, L"%04u-%02u-%02u %02u-%02u-%02u-%03u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
               t.wSecond, t.wMilliseconds);
    auto suffix = uniqueTag();
    auto dir = root / (L"stage-" + suffix);
    if (lastSequence >= 9999999999999999ULL)
        throw runtime_error("backup sequence exhausted");
    wchar_t order[24];
    swprintf_s(order, L"-s%016llu-", ++lastSequence);
    auto dest = root / L"Backups" / (wstring(tag) + order + suffix);
    if (!fs::create_directory(dir))
        throw runtime_error("stage");
    try {
        bool any = false;
        auto add = [&](const fs::path &name, const string &data) {
            auto file = dir / name;
            writeBytes(file, data);
            if (readBytes(file) != data)
                throw runtime_error("copy");
            writeBytes(file.wstring() + L".sha256", signature(data));
            any = true;
        };
        if (!saveOnly) {
            auto paths = settingsFiles();
            // Source files can be locked independently. Never publish a partial staged write.
            for (int i = 0; i < 3; ++i) {
                const auto &source = i == 2 ? ini : paths[i];
                string data;
                try {
                    if (!fs::is_regular_file(source))
                        continue;
                    data = readBytes(source);
                } catch (const exception &) {
                    skipped |= settingsSkipped;
                    continue;
                }
                add(source.filename(), data);
                if (captureOriginals && i < 2) {
                    try {
                        if (!fs::exists(root / L"originals.saved") && validOriginal(i, data) &&
                            !fs::exists(original(i)))
                            atomicWrite(original(i), data);
                    } catch (const exception &) {
                        skipped |= settingsSkipped;
                    }
                }
            }
            if (captureOriginals) {
                try {
                    sealOriginals();
                } catch (const exception &) {
                    skipped |= settingsSkipped;
                }
            }
            settingsError = (skipped & settingsSkipped) != 0;
        }
        array<bool, 8> added{};
        for (int i = 0; i < 8; i++) {
            auto file = docs / slotname(i);
            string data;
            try {
                if (!fs::is_regular_file(file))
                    continue;
                data = readBytes(file);
                if (!validHeader(data)) {
                    skipped |= 1u << i;
                    continue;
                }
            } catch (const exception &) {
                skipped |= 1u << i;
                continue;
            }
            if (!history[i].empty() && !legacy(history[i].front()) &&
                (saveOnly && rolling ||
                 !fs::exists(history[i].front().parent_path() / L"TVBE-rolling"))) {
                bool identical = false;
                try {
                    identical = verifiedSlot(history[i].front()) == data;
                } catch (...) {
                }
                if (identical)
                    continue;
            }
            add(file.filename(), data);
            added[i] = true;
        }
        if (!saveOnly && !latestSettings.empty()) {
            bool same = true;
            for (auto name : {L"settings.ini", L"vox.ini", L"profile.ini"}) {
                auto a = dir / name, b = latestSettings / name;
                try {
                    if (fs::exists(a) != fs::exists(b) || (fs::exists(a) && readBytes(a) != readBytes(b)))
                        same = false;
                } catch (const exception &) {
                    // An unreadable older snapshot cannot establish equivalence.
                    same = false;
                }
                if (!same)
                    break;
            }
            if (same) {
                for (auto name : {L"settings.ini", L"vox.ini", L"profile.ini"}) {
                    fs::remove(dir / name);
                    fs::remove((dir / name).wstring() + L".sha256");
                }
                any = any_of(added.begin(), added.end(), [](bool a) { return a; });
            }
        }
        if (!any) {
            fs::remove(dir);

            backupError = skipped != 0;
            return skipped;
        }
        if (saveOnly && rolling)
            writeBytes(dir / L"TVBE-rolling", "TVBE-30");
        fs::rename(dir, dest);
        if (!saveOnly && hasSettings(dest))
            latestSettings = dest;
        for (int i = 0; i < 8; i++)
            if (added[i])
                history[i].insert(history[i].begin(), dest / slotname(i));
        if (saveOnly && rolling) {
            if (!rollingHistory.empty())
                rollingHistory.push_back(dest);
            pruneManaged();
        }

        backupError = skipped != 0;
        return skipped;
    } catch (...) {
        error_code ec;
        fs::remove_all(dir, ec);
        throw;
    }
}
static bool restoreSlot(const fs::path &src) {
    auto data = verifiedSlot(src);
    auto path = docs / src.filename();
    bool exists = fs::exists(path);
    string prior = exists ? readBytes(path) : string();
    bool damaged = exists && !validHeader(prior);
    if (damaged) {
        auto quarantine = root / L"Quarantine" / uniqueTag();
        fs::create_directories(quarantine);
        auto copy = quarantine / src.filename();
        atomicWrite(copy, prior);
        if (readBytes(copy) != prior)
            throw runtime_error("quarantine");
    }
    unsigned skipped = snapshot();
    unsigned target = 0;
    for (int i = 0; i < 8; i++)
        if (src.filename() == slotname(i))
            target = 1u << i;
    if (!target || (!damaged && (skipped & target)))
        throw runtime_error("pre-restore snapshot failed");
    fs::create_directories(docs);
    if (fs::exists(path) != exists || (exists && readBytes(path) != prior))
        throw runtime_error("slot changed");
    atomicWrite(path, data);
    backupError = (skipped & ~target) != 0;
    return damaged;
}
static void __cdecl saveClosed(void *file) {
    reinterpret_cast<void(__cdecl *)(void *)>(0x409e20)(file);
    try {
        snapshot(true);
    } catch (...) {
        backupError = true;
    }
}
// Keep a journal until both settings files and the TVBE profile have committed.
// Replaying a pending journal only restores the previous state.
static void rollbackSettings() {
    auto dir = root / L"restore-pending";
    if (!fs::exists(dir))
        return;
    for (auto &f : settingsFiles()) {
        auto prior = dir / f.filename();
        if (fs::exists(prior)) {
            auto data = readBytes(prior);
            if (!fs::exists(f) || readBytes(f) != data) {
                fs::create_directories(f.parent_path());
                atomicWrite(f, data);
            }
        } else if (fs::exists(dir / (f.filename().wstring() + L".absent")) && fs::exists(f))
            fs::remove(f);
    }
    auto old = dir / L"profile.ini";
    if (!fs::exists(ini))
        atomicWrite(ini, readBytes(old));
    fs::rename(dir, root / (L"rolled-back-" + uniqueTag()));
}
static void restoreSettings() {
    setpref(L"Restore", 0);
    auto paths = settingsFiles();
    array<string, 2> data;
    for (int i = 0; i < 2; i++) {
        data[i] = readBytes(original(i));
        if (!validOriginal(i, data[i]))
            throw runtime_error("missing original");
    }
    sealOriginals();
    if (readBytes(root / L"originals.saved") != signature(data[0]) + "\n" + signature(data[1]))
        throw runtime_error("original digest");
    if (snapshot() & settingsSkipped)
        throw runtime_error("pre-restore settings backup failed");
    auto dir = root / (L"restore-" + uniqueTag());
    fs::create_directory(dir);
    for (auto &f : paths) {
        if (fs::exists(f))
            fs::copy_file(f, dir / f.filename());
        else
            writeBytes(dir / (f.filename().wstring() + L".absent"), "");
    }
    fs::copy_file(ini, dir / L"profile.ini");
    auto pending = root / L"restore-pending";
    fs::rename(dir, pending);
    try {
        for (int i = 0; i < 2; i++) {
            fs::create_directories(paths[i].parent_path());
            atomicWrite(paths[i], data[i]);
        }
        fs::rename(ini, pending / L"retired.ini");
        fs::rename(pending, root / (L"restored-" + uniqueTag()));
    } catch (...) {
        rollbackSettings();
        throw;
    }
}

// WinMain's final argument cleanup follows the game's configuration writes.
// Keep the persisted request for startup recovery if normal exit is skipped.
static bool restoreOnExit;
static void scheduleRestore(bool requested) {
    setpref(L"Restore", requested);
    restoreOnExit = requested;
}
static void finishRestore() {
    if (!restoreOnExit)
        return;
    restoreOnExit = false;
    if (restoreRequested())
        restoreSettings();
}
static void __cdecl shutdownFree(void *args) {
    reinterpret_cast<void(__cdecl *)(void *)>(0x4737c0)(args);
    try {
        finishRestore();
    } catch (...) {
        MessageBoxW(nullptr, L"Settings restore failed. Check the TVBE backups before removing the DLL.",
                    L"TVBE", MB_OK | MB_ICONWARNING);
    }
}
