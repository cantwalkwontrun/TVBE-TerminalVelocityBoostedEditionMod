#pragma once
namespace mouse {
// Steam 12219262. 0x438227 passes a 3-int output buffer and uses the returned
// pointer. The flight code treats the first two values as signed 16-bit deltas.
static bool pending = true;
static void reset() { pending = true; }

static int delta(int movement, int sensitivity, int extent) {
    const int limit = clamp(extent / 2, 0, 32767);
    return int(clamp<int64_t>(int64_t(movement) * sensitivity, -limit, limit));
}
static int absolute(int point, int client, int logical) {
    // Map the exact client centre to neutral even for odd window sizes.
    const int half = logical / 2;
    if (client < 2 || logical < 2)
        return half;
    auto offset = (int64_t(point) - client / 2) * logical / client;
    return int(clamp<int64_t>(half + offset, 0, logical - 1));
}

static POINT mapPoint(POINT p, Output canvas, Output client) {
    const auto [w,h] = raster::viewport(canvas,client);
    if (canvas.height == 200 && w > 0 && h > 0) {
        // Hit-test pixel centres from the menu's top left. Flight uses a
        // signed offset instead, which rounds toward neutral on both axes.
        auto pixel = [](int point, int extent, int view, int logical) {
            int64_t offset = 2LL * point + 1 - (extent - view);
            return int(clamp<int64_t>(offset * logical / (2LL * view), 0, logical - 1));
        };
        return {canvas.width / 2 - 160 + pixel(p.x, client.width, w, 320),
                pixel(p.y, client.height, h, 200)};
    }
    return {absolute(p.x - client.width / 2 + w / 2, w, canvas.width),
            absolute(p.y - client.height / 2 + h / 2, h, canvas.height)};
}

static bool active() {
    return game(gameaddr::flightActive) && game(gameaddr::mouseEnabled) && !game(gameaddr::paused) && !game(gameaddr::playback) &&
           game(0x7cbc18) && game(0x1bcda24) &&
           GetForegroundWindow() == reinterpret_cast<HWND>(game(0x1bcda24));
}

static void validateBindings() {
    auto &left = game(0xc34104), &right = game(0x7c7584);
    if (unsigned(left) >= 6)
        left = right == 0 ? 1 : 0;
    if (unsigned(right) >= 6)
        right = left == 1 ? 0 : 1;
}
// Native relative mode consumes the click used to acquire the cursor.
static void __cdecl update() {
    validateBindings();
    int before = game(0xf63ee8);
    reinterpret_cast<void(__cdecl *)()>(0x409700)();
    if (game(gameaddr::canvasHeight) == 200) {
        POINT p = mapPoint({game(0xf63ee0), game(0xf63ee4)}, {game(gameaddr::canvasWidth),200},
                           {game(gameaddr::outputWidth), game(gameaddr::outputHeight)});
        game(gameaddr::mouseX) = p.x;
        game(gameaddr::mouseY) = p.y;
    }
    if (!active()) {
        reset();
        return;
    }
    if (game(0x7c7588) && (before & 3) && !game(0xf63ee8)) {
        game(0xf63ee8) = game(gameaddr::mouseButtons) = before & 3;
    }
}

static int *sample(int *out, bool ready, bool relative, int width, int height, POINT pos, RECT client) {
    const bool neutral = pending || !ready;
    pending = !ready;
    out[0] = neutral || !relative ? 0 : delta(game(gameaddr::deltaX), game(0x7c758c), width);
    out[1] = neutral || !relative ? 0 : delta(game(gameaddr::deltaY), game(0x7c7590), height);
    out[2] = neutral ? 0 : game(gameaddr::wheel);
    game(gameaddr::deltaX) = game(gameaddr::deltaY) = game(gameaddr::wheel) = 0;
    if (!relative) {
        POINT p = neutral ? POINT{width/2, height/2} :
            mapPoint(pos, {width,height}, {client.right,client.bottom});
        game(gameaddr::mouseX) = p.x;
        game(gameaddr::mouseY) = p.y;
    }
    return out;
}

// The engine normally writes both pressed and released mouse states into
// the keyboard array. Merge at the consumers instead, once per step.
static bool pressed(int mask, int action) {
    return ((mask & 1) && game(0xc34104) == action) ||
           ((mask & 2) && game(0x7c7584) == action);
}
static int liveButtons() {
    return active() && !game(0xc340b8) ? game(gameaddr::mouseButtons) : 0;
}
template<class Step> static void weaponStep(int mask, Step step) {
    int &fire = game(0xc206e4), &special = game(0xc20698);
    const int previousFire = fire, previousSpecial = special;
    if (pressed(mask, 0)) fire = 1;
    if (pressed(mask, 1)) special = 1;
    step();
    if (pressed(mask, 0)) fire = previousFire;
    if (pressed(mask, 1)) special = previousSpecial;
}
static void weapons() {
    weaponStep(liveButtons(), reinterpret_cast<void(__cdecl *)()>(0x41ddc0));
}
template<class Step> static void rollStep(int mask, Step step) {
    auto keys = reinterpret_cast<unsigned char *>(game(gameaddr::keys));
    int injected[2]{}, count = 0;
    for (int side = 0; side < 2; ++side) {
        const int scan = game(0x7c7540 + side * 4);
        if (keys && pressed(mask, 4 + side) && scan > 0 && scan < 512 && !keys[scan]) {
            keys[scan] = 1;
            injected[count++] = scan;
        }
    }
    step();
    while (count)
        keys[injected[--count]] = 0;
}
static void movement() {
    rollStep(liveButtons(), reinterpret_cast<void(__cdecl *)()>(0x438980));
}
static constexpr uintptr_t faster = 0xc20764, slower = 0xc2035c;
static void throttleInput(int mask) {
    if (pressed(mask, 2)) game(faster) = 1;
    if (pressed(mask, 3)) game(slower) = 1;
}
template <class Step> static void flightStep(Step step) {
    const int up = game(faster), down = game(slower);
    step();
    game(faster) = up;
    game(slower) = down;
}
static void flight() { flightStep(&fly); }

static int *__cdecl motion(int *out) {
    const int width = game(0xc604bc), height = game(0xc604b8);
    const bool relative = game(0x7c7588) != 0;
    HWND window = reinterpret_cast<HWND>(game(0x1bcda24));
    POINT pos{};
    RECT client{};
    bool ready = active() && width > 1 && height > 1;
    if (ready && !relative) {
        ready = GetClientRect(window, &client) && client.right > 1 && client.bottom > 1;
        if (ready && pending) {
            pos = {client.right / 2, client.bottom / 2};
            ready = ClientToScreen(window, &pos) && GetForegroundWindow() == window &&
                    SetCursorPos(pos.x, pos.y);
        } else if (ready)
            ready = GetCursorPos(&pos) && ScreenToClient(window, &pos);
    }
    throttleInput(ready ? game(gameaddr::mouseButtons) : 0);
    return sample(out, ready, relative, width, height, pos, client);
}
} // namespace mouse
