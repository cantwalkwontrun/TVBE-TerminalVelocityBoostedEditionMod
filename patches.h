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
static array<float, 24> originalMixer;
static constexpr array<float, 24> stereoMix = {.5f, 0, .25f, .25f, 0, .5f, .25f, .25f};
static PatchSet plan(bool windowed, bool stereo) {
    PatchSet p;
    p.add(0x40a6ea, p.word(0x72bfd0), p.word((uintptr_t)&fps));
    p.call(0x40a62d, 0x4084f0, (uintptr_t)&frame);
    if (windowed)
        p.add(0x4ce9aa, string("\x8b\x84\xd9\x88\x00\x00\x00\x8b\x8c\xd9\x8c\x00\x00\x00", 14),
              string("\xa1\x8c\x15\x7d\x00\x90\x90\x8b\x0d\x90\x15\x7d\x00\x90", 14));
    for (uintptr_t address : {0x42ade4, 0x42b0c1, 0x42b445, 0x42b715})
        p.call(address, 0x42a3d0, (uintptr_t)&menu::render);
    p.call(0x438bb7, 0x438070, (uintptr_t)&fly);
    p.call(0x420fb9, 0x424cf0, (uintptr_t)&buttons);
    p.call(0x41fd04, 0x409e20, (uintptr_t)&saveClosed);
    if (stereo) {
        // Redirect only the serializer's iteration range. Playback uses the live matrix.
        p.add(0x407992, p.word(0x7c36f8), p.word((uintptr_t)originalMixer.data()));
        p.add(0x4079d2, p.word(0x7c3758), p.word((uintptr_t)(originalMixer.data() + 24)));
        p.add(0x7c36f8, string((char *)originalMixer.data(), 96),
              string((const char *)stereoMix.data(), 96));
    }
    return p;
}
