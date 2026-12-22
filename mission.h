#pragma once
namespace mission {
constexpr uintptr_t shield = 0xc202f4, slot = 0x7c748c;

// The seven entries consumed by 0x41d5d0 match the native cycle table
// at 0x7c746c. Weapon 22 is temporary. Its return slot isn't serialized.
constexpr uintptr_t selectedWeapon = 0xc1590c, returnWeapon = 0xc1583c;
static bool primaryWeapon(int id) {
    return (id >= 1 && id <= 3) || (id >= 18 && id <= 21);
}
static void loadedWeapon() {
    int &id = game(selectedWeapon);
    if (id == 22) {
        // Never return to a different campaign's weapon on button release.
        game(returnWeapon) = 1;
        if (game(0xc158f0) <= 0)
            id = 1;
    } else if (!primaryWeapon(id)) {
        id = 1;
    }
}
// A stock cold load can refill shields while leaving the serialized
// death clock running. The next autosave then contains both states.
// The two timed protections are not serialized, even in a named save.
static void loadedState(bool cold) {
    game(0xc3409c) = game(0xc340a0) = 0;
    int &health = game(shield);
    const bool destroyed = health <= 0;
    if (cold && (destroyed || health > 0x10000))
        health = 0xffff;
    if (health > 0 && (destroyed || game(gameaddr::deathClock) || game(0xc6b4a4))) {
        game(gameaddr::deathClock) = 0;
        game(0xc6b4a4) = 0;
        if (game(0xc3403c) == 2)
            game(0xc3403c) = 0;
    }
    loadedWeapon();
    mouse::reset();
}
static void coldRestore() { loadedState(true); }
static void restore(void *file) {
    reinterpret_cast<void(__cdecl *)(void *)>(0x4368e0)(file);
    loadedState(false);
}
static void guardSaveKeys() {
    if (game(gameaddr::playerCount) == 1 && game(shield) <= 0 && game(gameaddr::keys)) {
        auto keys = reinterpret_cast<unsigned char *>(game(gameaddr::keys));
        keys[0x3c] = keys[0x40] = 0; // F2 and F6 only. F3/F9 can recover.
    }
}
static void beforeHotkeys() {
    reinterpret_cast<void(__cdecl *)()>(0x43da90)();
    guardSaveKeys();
}
static void saveOnExit(int quick) {
    if (game(gameaddr::playerCount) != 1 || game(shield) > 0)
        reinterpret_cast<void(__cdecl *)(int)>(0x41ff00)(quick);
}
// A tunnel checkpoint belongs in slot zero. Keep F9 pointed at the user's
// named save instead of silently redirecting it to the tunnel entrance.
template <class Save> static void checkpoint(int quick, Save save) {
    const int previous = game(slot);
    game(slot) = 0;
    save(quick);
    if (previous > 0 && previous < 8)
        game(slot) = previous;
}
static void autoCheckpoint(int quick) {
    checkpoint(quick, &saveOnExit);
}
static void finishStart() {
    // The engine clears its resume flag just before the start autosave.
    // A fresh campaign or level must not inherit the previous named slot.
    if (!game(0xc340cc) && game(gameaddr::tunnel) != 1 && !game(0xc340a8))
        game(slot) = 0;
    game(0xc340cc) = 0;
}
// The movement step can kill the ship immediately before 0x421473.
// Both transition paths reset the death clock and replace the active world.
static bool blockedEntry() {
    // Leave the exit handler in place when already beyond the final segment.
    return game(gameaddr::tunnel) != 1 && game(gameaddr::playerCount) == 1 && !game(0xc340a8) &&
           !game(0xc20330) && game(shield) <= 0;
}
static void updateTunnel() {
    if (!blockedEntry())
        reinterpret_cast<void(__cdecl *)()>(0x434e80)();
}

// The stock countdown compares a signed absolute timer against now + 2s.
// Use relative time for this screen only. Keep the native input flushes.
static ULONGLONG gameOverStart;
static bool showedGameOver;
static int beginGameOver() {
    showedGameOver = true;
    gameOverStart = GetTickCount64();
    return 0;
}
static int gameOverTime(ULONGLONG elapsed) {
    return int(min<ULONGLONG>(elapsed, 2000) * 0x240000 / 2000);
}
static int gameOverClock() {
    Sleep(1);
    return gameOverTime(GetTickCount64() - gameOverStart);
}
template <class Pending> static int canDismiss(ULONGLONG elapsed, Pending pending) {
    return elapsed >= 1000 && pending();
}
static int gameOverInput() {
    return canDismiss(GetTickCount64() - gameOverStart, reinterpret_cast<int(__cdecl *)()>(0x404fe0));
}
static void recordResult(int finished) noexcept {
#ifndef TVBE_TEST
    try {
        if (game(gameaddr::playerCount) == 1 && !game(0xc340a8) && !game(0xc20330)) {
            ofstream file(root / L"last-mission.txt");
            file << "finished=" << finished << " suspended=" << game(0xc340d0)
                 << " levelIndex=" << game(0xc200ec) << " tunnel=" << (game(gameaddr::tunnel) == 1)
                 << " shield=" << game(shield) << " deathClock=" << game(gameaddr::deathClock)
                 << " gameOver=" << showedGameOver << " escape="
                 << (game(gameaddr::keys) && reinterpret_cast<unsigned char *>(game(gameaddr::keys))[1])
                 << " endGame=" << game(0xc340ac) << '\n';
        }
    } catch (...) {
        // A diagnostic write must never interrupt a mission transition.
    }
#endif
    showedGameOver = false;
}
static bool __stdcall suspended(int finished) {
    recordResult(finished);
    return !finished && game(0xc340d0) && game(gameaddr::playerCount) == 1;
}
// BL holds the mission result. The native totals/achievement pass also
// clears current counters. Defer both until the mission actually ends.
static __declspec(naked) void tally() {
    __asm {
        movzx eax, bl
        push eax
        call suspended
        test al, al
        jnz resumeLater
        mov eax, dword ptr ds:[0c20758h]
        mov edx, 04217c4h
        jmp edx
    resumeLater:
        xor esi, esi
        mov edx, 04218d8h
        jmp edx
    }
}
template <class Plan> static void install(Plan &p) {
    p.call(0x421473, 0x434e80, (uintptr_t)&updateTunnel);
    p.call(0x43f09a, 0x404fb0, (uintptr_t)&beginGameOver);
    p.call(0x43f0aa, 0x404fb0, (uintptr_t)&gameOverClock);
    p.call(0x43f0bc, 0x404fb0, (uintptr_t)&gameOverClock);
    p.call(0x43f0b3, 0x404fe0, (uintptr_t)&gameOverInput);
    p.call(0x409b17, 0x41ff00, (uintptr_t)&saveOnExit);
    p.call(0x420d42, 0x4368e0, (uintptr_t)&restore);
    p.add(0x420e44, "\xc7\x05" + p.word(shield) + p.word(0xffff),
          "\xe8" + p.word((uintptr_t)&coldRestore - 0x420e49) + string(5, '\x90'));
    p.add(0x4217bf, "\xa1" + p.word(0xc20758),
          "\xe9" + p.word((uintptr_t)&tally - 0x4217c4));
    p.add(0x434551, "\x89\x3d" + p.word(slot), string(6, '\x90'));
    p.call(0x434557, 0x41ff00, (uintptr_t)&autoCheckpoint);
    p.add(0x420eed, "\x89\x1d" + p.word(0xc340cc),
          "\xe8" + p.word((uintptr_t)&finishStart - 0x420ef2) + "\x90");
    for (uintptr_t site : {0x4215db, 0x420f58}) {
        p.add(site, "\x89\x1d" + p.word(slot), string(6, '\x90'));
        p.call(site + 6, 0x41ff00, (uintptr_t)&autoCheckpoint);
    }
}
} // namespace mission
