// Included by checks.cpp within the shared test fixture.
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
    CHECK(fails([&] {
        changes.apply([](uintptr_t ptr, const char *value, size_t n) {
            memcpy((void *)ptr, value, n);
            return *value != 'B' && *value != 'b';
        });
    }));
    CHECK(string(buf) == "abc");
    buf[1] = 'x';
    CHECK(!changes.valid());
    printf("PASS patch preflight and rollback\n");
    const float expectedMix[24] = {0.5f, 0, 0.25f, 0.25f, 0, 0.5f, 0.25f, 0.25f};
    CHECK(!memcmp(stereoMix.data(), expectedMix, sizeof(expectedMix)));
    for (int mode : {0, 1, 2}) {
        auto patches = plan(mode);
        int startupStyles = 0;
        for (const auto &edit : patches.edits) {
            if (edit.addr == 0x4a046c || edit.addr == 0x4a0473) {
                CHECK(edit.after == PatchSet::word(edit.addr == 0x4a046c ? WS_POPUP | WS_CLIPCHILDREN : WS_EX_APPWINDOW));
                ++startupStyles;
            }
        }
        CHECK(startupStyles == (mode == 2 ? 2 : 0));
        CHECK(any_of(patches.edits.begin(), patches.edits.end(), [](const auto &edit) {
            return edit.addr == 0x569ca3 &&
                   edit.after == "\xbf" + PatchSet::word((uintptr_t)&deviceWindowStyle) + "\x90";
        }));
        auto light = find_if(patches.edits.begin(), patches.edits.end(),
                             [](const auto &edit) { return edit.addr == 0x4439f4; });
        CHECK(light != patches.edits.end());
        CHECK(light->after.size() == 5 && light->after[0] == 0x25); // AND EAX, imm32
        uint32_t mask;
        memcpy(&mask, light->after.data() + 1, sizeof(mask));
        for (uint32_t phase : {0u, 0xfffffu, 0x100000u, 0xffffffffu}) {
            CHECK((phase & mask) == (phase & ~0x100000u));
        }
        const auto &load = patches.edits.back(), &bound = patches.edits[patches.edits.size() - 2];
        CHECK(load.addr == 0x407eb1 && load.before == string("\xb9\xf8\x36\x7c\x00\xeb\x08", 7));
        CHECK(load.after == "\x8b\x0d" + PatchSet::word((uintptr_t)&playbackMix) + "\x90");
        CHECK(bound.addr == 0x408043 && bound.before == string("\x81\xf9\x58\x37\x7c\x00", 6));
        CHECK(bound.after == string("\x81\xfa\xe4\xc6\xb2\x00", 6));
        for (auto &edit : patches.edits)
            CHECK(edit.addr != 0x407992 && edit.addr != 0x4079d2 && edit.addr != 0x7c36f8);
    }
    printf("PASS six-channel playback bounds and unmodified mixer settings\n");
