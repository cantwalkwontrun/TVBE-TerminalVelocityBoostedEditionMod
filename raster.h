// The game converts palette indices into a 2048 x 1024 texture at 0x40a0b0.
// Its row advance is fixed at 0x2000 bytes even when the display is wider.
namespace raster {
static constexpr int pitchPixels = 2048;
static Output fit(Output requested, Output screen) {
    // The cockpit and objective text require all 640 source columns. Raise
    // the internal line count to preserve the game's 6:5 pixel correction.
    if (requested.width < 640 && requested.height >= 320 && screen.width > 0 && screen.height > 0) {
        const int64_t x = 6LL * screen.width;
        return {640, int(clamp<int64_t>((3200LL * screen.height + x / 2) / x, 320, 1024))};
    }
    if (requested.width <= pitchPixels)
        return requested;
    // Keep the 6:5 pixel correction and avoid the 200-line menu sentinel.
    // Beyond 48:9, let the native centred quad leave bars at the sides.
    if (screen.width <= 0 || screen.height <= 0 || requested.height < 320)
        return {pitchPixels, requested.height};
    int64_t x = 6LL * screen.width, y = 5LL * screen.height;
    int h = int(clamp<int64_t>(pitchPixels * y / x, 320, requested.height));
    return {int(min<int64_t>(pitchPixels, h * x / y)), h};
}
// The menu retains its startup canvas across live switches. Its centred
// 320 columns contain the actual menu. Everything outside them is padding.
static Output viewport(Output canvas, Output screen) {
    if (screen.width <= 0 || screen.height <= 0 || canvas.height <= 0 || canvas.width <= 0)
        return screen;
    int logical = canvas.height == 200 ? 320 : canvas.width;
    int64_t w = 5LL * logical * screen.height / (6LL * canvas.height);
    int64_t h = 6LL * screen.width * canvas.height / (5LL * logical);
    if (canvas.height != 200 && abs(w - screen.width) <= 1)
        return screen;
    return {int(clamp<int64_t>(w, 1, screen.width)), int(clamp<int64_t>(h, 1, screen.height))};
}
struct Vertex {
    float x, y;
    uint32_t attributes[6];
};
static_assert(sizeof(Vertex) == 32);
static void fitQuad(Vertex *v, Output canvas, Output screen) {
    const auto [width,height] = viewport(canvas,screen);
    if (height == screen.height)
        return;
    const float top = v[0].y + (screen.height - height) * 0.5f;
    const float padding = canvas.height == 200 ? (canvas.width - 320) * float(width) / 640 : 0;
    v[0].x = v[3].x = -padding;
    v[1].x = v[2].x = width + padding;
    v[0].y = v[1].y = top;
    v[2].y = v[3].y = top + height;
}
static void __cdecl drawQuad(Vertex *v, int count, void *indices, int triangles) {
    if (count == 4)
        fitQuad(v, {game(gameaddr::canvasWidth),game(gameaddr::canvasHeight)}, {game(gameaddr::outputWidth),game(gameaddr::outputHeight)});
    reinterpret_cast<void(__cdecl *)(Vertex *,int,void *,int)>(0x4d74e0)(v,count,indices,triangles);
}
static void __fastcall storeWidth(int width) {
    auto size = fit({width, game(0x7c7500)}, {game(gameaddr::outputWidth), game(gameaddr::outputHeight)});
    game(0x7c74fc) = size.width;
    game(0x7c7500) = size.height;
}
// Both original stores follow the game's float-to-integer conversion in EAX.
// Each is immediately followed by another native call with no register inputs.
__declspec(naked) static void setWidth() {
    __asm {
        mov ecx, eax
        jmp storeWidth
    }
}
static void __fastcall storeMenuWidth(int width) {
    // 0x445b70 decodes 320 columns centred in this canvas.
    game(0x7c759c) = clamp(width, 320, pitchPixels);
}
__declspec(naked) static void setMenuWidth() {
    __asm {
        mov ecx, eax
        jmp storeMenuWidth
    }
}
}
