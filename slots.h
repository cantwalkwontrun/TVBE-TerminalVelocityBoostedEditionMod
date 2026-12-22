// Steam 12219262. Keep the native eligibility checks, picker and save format.
namespace picker {
static bool retainTap(int scan) {
    return (scan == 0x3c || scan == 0x3d) && game(gameaddr::flightActive) && game(gameaddr::playerCount) == 1 &&
           !game(0xc340a8) && !game(gameaddr::paused) && !game(gameaddr::playback);
}

// 0x40a518 disables deferred key releases. Down and up can arrive in the
// same message pump. Leave only the pending F2/F3 bit for the native
// single-player handlers to consume. Never create another keypress.
static void __stdcall releaseKey(int scan) {
    if (!retainTap(scan))
        reinterpret_cast<unsigned char *>(0xf60980)[scan] = 0;
}
static __declspec(naked) void releaseThunk() {
    __asm {
        pushfd
        pushad
        push eax
        call releaseKey
        popad
        popfd
        ret
    }
}

struct Pointer {
    int x, y;
    void update(int nx, int ny, int width, int height, int minimum, int &selected,
                unsigned char &click) {
        if (x == nx && y == ny && !click)
            return;
        x = nx;
        y = ny;
        int top = (height - 64) / 2 - 8;
        if (x < width / 8 || x > width * 7 / 8 || y < top + minimum * 8 || y >= top + 64) {
            click = 0;
            return;
        }
        selected = (y - top) / 8;
    }
};
static Pointer pointer;
static void beginPicker() {
    reinterpret_cast<void(__cdecl *)()>(0x413520)();
    // Native flush stops at scan 127. A held fire click would accept immediately.
    reinterpret_cast<unsigned char *>(game(gameaddr::keys))[0x200] = 0;
    pointer = {game(gameaddr::mouseX), game(gameaddr::mouseY)};
}
static void selectRow(int minimum, int &selected, unsigned char *keys) {
    pointer.update(game(gameaddr::mouseX), game(gameaddr::mouseY), game(gameaddr::canvasWidth), game(gameaddr::canvasHeight),
                   minimum, selected, keys[0x200]);
    // Native navigation runs after this callback but before accepting the click.
    if (keys[0x200])
        keys[0x48] = keys[0x50] = 0;
}
static void __stdcall present(int *frame) {
    reinterpret_cast<void(__cdecl *)()>(0x405000)();
    // Native EBP-relative locals in 0x41eef0. Save starts at 1, load at 0.
    selectRow(frame[-0x4e4 / 4], frame[-0x4d8 / 4],
              reinterpret_cast<unsigned char *>(game(gameaddr::keys)));
}
static __declspec(naked) void presentThunk() {
    __asm {
        push ebp
        call present
        ret
    }
}

template <class Plan> static void install(Plan &p) {
    p.add(0x49e3e5, string("\xc6\x80\x80\x09\xf6\x00\x00", 7),
          "\xe8" + p.word((uintptr_t)&releaseThunk - 0x49e3ea) + "\x90\x90");
    p.call(0x41ef26, 0x413520, (uintptr_t)&beginPicker);
    // Replace unconditional hover writes with one movement-aware hit test per draw.
    p.add(0x41f2a5, string("\x8b\x95\x24\xfb\xff\xff\x89\x95\x28\xfb\xff\xff", 12),
          string(12, '\x90'));
    p.call(0x41f2d6, 0x405000, (uintptr_t)&presentThunk);
}
} // namespace picker
