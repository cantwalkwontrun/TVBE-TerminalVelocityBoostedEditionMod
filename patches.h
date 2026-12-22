// Each change has a known original byte sequence. Validate the complete set before writing.
struct PatchSet {
    struct Edit {
        uintptr_t addr;
        string before, after;
    };
    vector<Edit> edits;
    void add(uintptr_t addr, string before, string after) {
        if (before.size() != after.size())
            throw runtime_error("size");
        edits.push_back({addr, move(before), move(after)});
    }
    static string word(uintptr_t n) { return string((const char *)&n, 4); }
    void call(uintptr_t site, uintptr_t original, uintptr_t next) {
        add(site, "\xe8" + word(original - site - 5), "\xe8" + word(next - site - 5));
    }
    bool valid() const {
        for (auto &e : edits)
            if (memcmp((void *)e.addr, e.before.data(), e.before.size()))
                return false;
        return true;
    }
    template <class Writer> bool apply(Writer write) {
        if (!valid())
            return false;
        size_t i = 0;
        for (auto &e : edits) {
            if (!write(e.addr, e.after.data(), e.after.size())) {
                bool ok = true;
                if (memcmp((void *)e.addr, e.before.data(), e.before.size()))
                    ++i;
                while (i) {
                    auto &prev = edits[--i];
                    if (!write(prev.addr, prev.before.data(), prev.before.size()))
                        ok = false;
                }
                if (!ok)
                    throw runtime_error("rollback");
                return false;
            }
            i++;
        }
        return true;
    }
};
static PatchSet plan(int mode) {
    PatchSet p;
    p.add(0x40a6ea, p.word(0x72bfd0), p.word((uintptr_t)&fps));
    p.call(0x40a62d, 0x4084f0, (uintptr_t)&frame);
    p.call(0x5147a5, 0x50a850, (uintptr_t)&resetDimensions);
    // The main window is created before the first frame callback. Remove
    // the caption and dialog edge before the engine sizes its client area.
    if (mode == 2) {
        p.add(0x4a046c, p.word(0x82cf0000), p.word(borderlessStyle(LONG(0x82cf0000))));
        p.add(0x4a0473, p.word(0x40001), p.word(borderlessExStyle(0x40001)));
    }
    // Later resets must honour the current mode, even after a live switch.
    p.add(0x569ca3, "\x8b\x3d" + p.word(0x7274c4),
          "\xbf" + p.word((uintptr_t)&deviceWindowStyle) + "\x90");
    if (mode != 1)
        p.add(0x4ce9aa, string("\x8b\x84\xd9\x88\x00\x00\x00\x8b\x8c\xd9\x8c\x00\x00\x00", 14),
              string("\xa1\x8c\x15\x7d\x00\x90\x90\x8b\x0d\x90\x15\x7d\x00\x90", 14));
    for (uintptr_t address : {0x42ade4, 0x42b0c1, 0x42b445, 0x42b715})
        p.call(address, 0x42a3d0, (uintptr_t)&menu::render);
    p.call(0x42bc6b, 0x42a3d0, (uintptr_t)&menu::renderMouse);
    p.call(0x438bb7, 0x438070, (uintptr_t)&mouse::flight);
    // Skip native mouse writes to the six shared keyboard bindings.
    p.add(0x4382d7, "\xa1" + p.word(0xc34024), "\xe9" + p.word(0x43838d - 0x4382dc));
    p.call(0x420fc3, 0x41ddc0, (uintptr_t)&mouse::weapons);
    p.call(0x426544, 0x438980, (uintptr_t)&mouse::movement);
    p.add(0x40a036, string("\xa3\xfc\x74\x7c\x00", 5),
          "\xe8" + p.word((uintptr_t)&raster::setWidth - 0x40a03b));
    p.add(0x40a4fb, string("\xa3\x9c\x75\x7c\x00", 5),
          "\xe8" + p.word((uintptr_t)&raster::setMenuWidth - 0x40a500));
    // 0x409fe0 already computes a centred, height-fitted quad. Skip the
    // TVI-only width override which crops the top and bottom on wide screens.
    p.add(0x40a246, "\x74\x62", "\xeb\x62");
    p.call(0x40a494, 0x4d74e0, (uintptr_t)&raster::drawQuad);
    // Tunnel light mode 4 flips the texture selector on every draw, even
    // while paused. Clear just that bit to keep the illuminated half.
    p.add(0x4439f4, "\x35" + p.word(0x100000), "\x25" + p.word(0xffefffff));
    picker::install(p);
    mission::install(p);
    p.call(0x421068, 0x427dd0, (uintptr_t)&hud::radar);
    p.call(0x421072, 0x43da90, (uintptr_t)&hud::objectives);
    p.call(0x41eb4f, 0x40aae0, (uintptr_t)&hud::bottom);
    p.call(0x4213e1, 0x41e9f0, (uintptr_t)&hud::pauseMenu);
    p.call(0x438227, 0x4052b0, (uintptr_t)&mouse::motion);
    p.call(0x40a616, 0x409700, (uintptr_t)&mouse::update);
    p.call(0x420fb9, 0x424cf0, (uintptr_t)&buttons);
    for (uintptr_t prompt : {0x4211ba, 0x42120d})
        p.call(prompt, 0x404fc0, (uintptr_t)&readConfirmation);
    p.call(0x41fd04, 0x409e20, (uintptr_t)&saveClosed);
    p.call(0x4a0a5e, 0x4737c0, (uintptr_t)&shutdownFree);
    p.call(0x407c70, 0x42e4f0, (uintptr_t)&renderAudio);
    p.add(0x42e4f9, "\x8b\x3d" + p.word(0x7c786c), "\x8b\x3d" + p.word((uintptr_t)&renderRate));
    // Six 0x6000-byte output planes. Stop on the output cursor so that
    // a concurrent menu toggle cannot change the loop bound mid-buffer.
    p.add(0x408043, "\x81\xf9" + p.word(nativeMix + sizeof(stereoMix)),
          "\x81\xfa" + p.word(0xb086e4 + 6 * 0x6000));
    p.add(0x407eb1, "\xb9" + p.word(nativeMix) + "\xeb\x08",
          "\x8b\x0d" + p.word((uintptr_t)&playbackMix) + "\x90");
    return p;
}
