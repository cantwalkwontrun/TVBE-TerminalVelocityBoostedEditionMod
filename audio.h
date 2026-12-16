// The engine consumes 48 kHz audio. Render the four source planes at the
// selected rate, then expand each tick to its original duration in-place.
static volatile LONG requestedRate = 48000;
static volatile LONG renderRate = 48000;
static void expandTick(short *plane, int count, int output) {
    if (count <= 0 || output <= count)
        return;
    for (int i = output - 1; i >= 0; --i) {
        int pos = i * count;
        int left = pos / output;
        int fraction = pos % output;
        int right = min(left + 1, count - 1);
        plane[i] = short((plane[left] * (output - fraction) + plane[right] * fraction) / output);
    }
}
template<class Mixer>
static int mixTick(Mixer mix, short *a, short *b, short *c, short *d) {
    const int rate = requestedRate;
    int tempo = game(0x7c7868), ticks = game(0x7c7870);
    // The original routine divides by both fields before writing any samples.
    if (tempo <= 0 || ticks <= 0 || 48000 * 60 / tempo / ticks < 1) {
        for (auto p : {a,b,c,d})
            *p = 0;
        return 1;
    }
    int output = 48000 * 60 / tempo / ticks;
    renderRate = (output <= 6144 && rate * 60 / tempo / ticks > 0) ? rate : 48000;
    int count = mix(a, b, c, d);
    if (renderRate == 48000 || count <= 0 || count >= output)
        return count;
    for (auto p : {a,b,c,d})
        expandTick(p, count, output);
    return output;
}
static int __cdecl renderAudio(short *a, short *b, short *c, short *d) {
    auto mix = reinterpret_cast<int(__cdecl *)(short *, short *, short *, short *)>(0x42e4f0);
    return mixTick(mix, a, b, c, d);
}
