// Native HUD art is 640 x 64 indexed pixels. Enlarge only the finished
// overlay, keeping the world's raster, camera, reticle and input unchanged.
namespace hud {
constexpr int barWidth = 640, barHeight = 64;
struct Canvas {
    unsigned char *pixels;
    int width, height;
    bool fits(int x, int y, int w, int h) const {
        return pixels && width > 0 && width <= 2048 && height > 0 && height <= 1024 &&
               x >= 0 && y >= 0 && w > 0 && h > 0 && x <= width - w && y <= height - h;
    }
    unsigned char *at(int x, int y) const { return pixels + y * width + x; }
};
static Canvas canvas() {
    return {reinterpret_cast<unsigned char *>(game(0xc34020)), game(gameaddr::canvasWidth), game(gameaddr::canvasHeight)};
}
static unsigned char saved[barWidth * barHeight], layer[barWidth * barHeight];
static Canvas pending{};
static void begin(Canvas s) {
    pending = {};
    if (!s.fits(0, 0, barWidth + 1, barHeight) || s.height < 320)
        return;
    int x = (s.width - barWidth) / 2;
    for (int y = 0; y < barHeight; ++y) {
        memcpy(saved + y * barWidth, s.at(x, y), barWidth);
        memset(s.at(x, y), 0, barWidth);
    }
    pending = s;
}
// Keep both instrument panels and the radar at the same scale. Extend only
// the straight gauge tracks and the horizontal rails beside the radar.
static void columns(int *src, int width, int base, bool gauges) {
    const int extra = width - base;
    const int left = min(extra, extra / 2 + (320 - 282) * base / barWidth);
    int start = 0;
    auto span = [&](int first, int last, int offset) {
        const int end = last * base / barWidth + offset;
        for (int x = start; x < end; ++x)
            src[x] = first + (x - start) * (last - first) / (end - start);
        start = end;
    };
    // Both gauges span 73 pixels. Below the tracks, stop before the
    // sloping edge of the radar instead of stretching its lower rim.
    const int end = gauges ? 248 : 228;
    span(0, 175, 0);
    span(175, end, left);
    span(end, 338, left);
    span(338, 358, extra);
    span(358, barWidth, extra);
}
static void finish(Canvas s, const unsigned char *art) {
    Canvas old = pending;
    pending = {};
    if (!old.pixels || s.pixels != old.pixels || s.width != old.width || s.height != old.height)
        return;
    const int x = (s.width - barWidth) / 2;
    for (int y = 0; y < barHeight; ++y) {
        memcpy(layer + y * barWidth, s.at(x, y), barWidth);
        memcpy(s.at(x, y), saved + y * barWidth, barWidth);
    }
    const int base = min({1280, s.width, s.height * 2});
    const int h = base / 10;
    // The game thread owns this cache, like the saved cockpit layer.
    static int upper[2048], lower[2048], cachedWidth, cachedBase;
    if (s.width != cachedWidth || base != cachedBase) {
        columns(upper, s.width, base, true);
        if (s.width != base)
            columns(lower, s.width, base, false);
        cachedWidth = s.width;
        cachedBase = base;
    }
    for (int y = 0; y < h; ++y) {
        auto dst = s.at(0, y);
        const int row = y * barHeight / h * barWidth;
        const int *source = s.width == base || row < 15 * barWidth ? upper : lower;
        for (int col = 0; col < s.width; ++col) {
            int src = row + source[col];
            if (layer[src] || art[src])
                dst[col] = layer[src];
        }
    }
}
static void radar() {
    const bool fullBar = !game(0xc34074) && !game(0xc34114);
    const bool map = game(0xc34054) != 0;
    if (fullBar && !map) {
        // Centre the embedded radar even on the first frame after a resize.
        game(0xc34110) = max(0, (game(gameaddr::canvasWidth) - barWidth) / 2);
        begin(canvas());
    }
    reinterpret_cast<void(__cdecl *)()>(0x427dd0)();
    // Draw the expanded map at its native scale, behind the enlarged bar.
    if (fullBar && map)
        begin(canvas());
}
static void objectives() {
    mission::beforeHotkeys();
    finish(canvas(), reinterpret_cast<const unsigned char *>(0xc73260));
}

// Capture the native box coordinates so localised labels, optional fifth
// row and the selected highlight all grow together. Keep the title above it.
struct Box { int x, y, w, h; };
static Box box{};
static int pauseRows() {
    return *reinterpret_cast<const unsigned char *>(0xe984dd) ? 5 : 4;
}
static void bottom(int left, int y, int right, int bottomY) {
    reinterpret_cast<void(__cdecl *)(int,int,int,int)>(0x40aae0)(left, y, right, bottomY);
    const int rows = pauseRows();
    box = {left, y - rows * 9 - 1, right - left + 1, rows * 9 + 2};
}
static void enlarge(Canvas s, Box b) {
    if (s.height < 320 || b.w > barWidth || b.h > barHeight || !s.fits(b.x,b.y,b.w,b.h))
        return;
    int x = (s.width - b.w * 2) / 2;
    if (!s.fits(x,b.y,b.w * 2,b.h * 2))
        return;
    for (int y = 0; y < b.h; ++y)
        memcpy(layer + y * b.w, s.at(b.x,b.y + y), b.w);
    for (int y = 0; y < b.h * 2; ++y) {
        auto dst = s.at(x,b.y + y);
        for (int col = 0; col < b.w; ++col)
            dst[col * 2] = dst[col * 2 + 1] = layer[y / 2 * b.w + col];
    }
}
static void navigate(int &selection, unsigned char *keys, int rows) {
    // Consume the arrows before native confirmation. Stock wraps at five
    // even when Enter Cheat is hidden and only four rows are drawn.
    if (selection < 0 || selection >= rows)
        selection = 0;
    selection = (selection + rows + int(keys[0x50] != 0) - int(keys[0x48] != 0)) % rows;
    keys[0x48] = keys[0x50] = 0;
}
static void pauseMenu() {
    box = {};
    if (game(0x7c749c) < 0 && game(gameaddr::keys))
        navigate(game(0xc20250), reinterpret_cast<unsigned char *>(game(gameaddr::keys)), pauseRows());
    reinterpret_cast<void(__cdecl *)()>(0x41e9f0)();
    enlarge(canvas(), box);
}
} // namespace hud
