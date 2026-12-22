#define TVBE_TEST
#include "tv.cpp"
#include <thread>
#define CHECK(x)                                                                                        \
    do {                                                                                                \
        if (!(x)) {                                                                                     \
            fprintf(stderr, "Failed %s:%d: %s\n", __FILE__, __LINE__, #x);                              \
            return 1;                                                                                   \
        }                                                                                               \
    } while (false)
int main(int argc, char **argv) {
    // Optional read-only preflight against Steam 12219262 on disk.
    if (argc == 2) {
        CHECK(supportedExecutable(argv[1]));
        ifstream exe(argv[1], ios::binary);
        CHECK(exe.is_open());
        for (int mode : {0, 1, 2}) {
            auto patches = plan(mode);
            uintptr_t end = 0;
            sort(patches.edits.begin(), patches.edits.end(),
                 [](const auto &a, const auto &b) { return a.addr < b.addr; });
            for (const auto &edit : patches.edits) {
                CHECK(edit.addr >= end && edit.addr >= 0x401000 && edit.addr < 0x726988);
                end = edit.addr + edit.before.size();
                exe.seekg(edit.addr - 0x401000 + 0x400);
                string bytes(edit.before.size(), 0);
                CHECK(exe.read(bytes.data(), bytes.size()));
                if (bytes != edit.before)
                    fprintf(stderr, "Unexpected instruction at %08x\n", unsigned(edit.addr));
                CHECK(bytes == edit.before);
            }
            printf("PASS %u non-overlapping native sites, mode=%d\n", unsigned(patches.edits.size()), mode);
        }
    }
#include "slots_checks.h"
#include "raster_checks.h"
#include "mouse_checks.h"
#include "mission_checks.h"
#include "hud_checks.h"
#include "trigger_checks.h"
#include "window_checks.h"
#include "flight_checks.h"
    root = fs::temp_directory_path() / (L"TVBE-test-" + uniqueTag());
    CHECK(fs::create_directory(root));
    struct Cleanup {
        ~Cleanup() {
            error_code ec;
            fs::remove_all(root, ec);
        }
    } cleanup;
    ini = root / L"profile.ini";
    m.axes[2] = 5;
    m.invert[2] = 1;
    m.btn[6] = 11;
    m.btn[10] = 10;
    m.gain = 184;
    m.dz = 5;
    profile(m, 1, true);
    Mapping r;
    profile(r, 1, false);
    CHECK(r.axes[2] == 5 && r.invert[2] && r.btn[6] == 11 && r.btn[10] == 10 && r.gain == 184 && r.dz == 5);
    profile(r, 2, false);
    CHECK(r.gain == 100);
    printf("PASS profile round trip and device separation\n");

    primary.detect();
    int adapter = primaryAdapter();
    printf("D3D9 primary adapter %d\n", adapter);
    CHECK(adapter >= 0);
    cfg = Preferences::load();
    loadSelected();
    printf("Primary display %d x %d at %d Hz with %zu modes\n", primary.size.width, primary.size.height,
           primary.hz, primary.modes.size());
    CHECK(primary.index(primary.size));
    unsigned char keys[520]{};
    game(gameaddr::keys) = int(keys);
    game(0xc34104) = 0;
    game(0x7c7584) = 1;
    game(0xc57248) = 4;
    keys[28] = 1;
    menu::renderMouse();
    CHECK(game(0xc34104) == 1 && game(0x7c7584) == 0 && !keys[28]);
    keys[0x4b] = 1;
    menu::renderMouse();
    CHECK(game(0xc34104) == 0 && game(0x7c7584) == 1 && !keys[0x4b]);
    keys[0x4d] = 1;
    menu::mouseChoice(3, keys);
    CHECK(!keys[0x4d] && keys[28]);
    keys[28] = 0;
    auto pick = [&](int id, int sel, bool enter = true) {
        game(0xc57240) = id;
        game(0xc57248) = sel;
        game(0xc57244) = 6;
        for (int a = 0xc57200; a <= 0xc57218; a += 4)
            game(a) = int("Stock");
        keys[28] = enter;
        menu::render();
    };
    keys[0x4d] = 1;
    pick(5, 5, false);
    CHECK(!keys[0x4d] && keys[28]);
    pick(5, 0, false);
    CHECK(string((char *)game(0xc57204)) == "Control : Gamepad");
    pick(5, 0);
    CHECK(!cfg.pad);
    pick(5, 0);
    pick(5, 0);
    pick(5, 0);
    CHECK(cfg.pad);
    pick(5, 3);
    pick(5, 4);
    pick(5, 4);
    pick(5, 0);
    pick(5, 1);
    Mapping saved;
    profile(saved, padCfg.device, false);
    CHECK(saved.invert[0] && saved.invert[1]);
    pick(4, 2);
    CHECK(cfg.limit == Preferences::load().limit);
    pick(4, 6);
    pick(4, 4);
    pick(4, 0);
    CHECK(cfg.mode == 0);
    pick(3, 3);
    CHECK(cfg.playback == 0 && playbackMix == LONG(uintptr_t(monoMix.data())));
    pick(3, 3);
    CHECK(cfg.playback == 1 && Preferences::load().playback == 1);
    const auto captured = playbackMix;
    CHECK(uintptr_t(captured) == uintptr_t(stereoMix.data()));
    pick(3, 3);
    CHECK(cfg.playback == 2 && playbackMix == nativeMix && Preferences::load().playback == 2);
    CHECK(reinterpret_cast<const float *>(captured)[0] == 0.5f);
    auto audioLock = CreateFileW(ini.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    CHECK(audioLock != INVALID_HANDLE_VALUE);
    pick(3, 3);
    CloseHandle(audioLock);
    CHECK(cfg.playback == 2 && playbackMix == nativeMix && menu::status == "File error");
    keys[0x4b] = 1;
    pick(3, 3, false);
    CHECK(cfg.playback == 1 && playbackMix == captured);
    game(0x7c7868) = 500;
    game(0x7c7870) = 6;
    for (auto rate : mixRates) {
        pick(3, 2);
        CHECK(cfg.rate == rate && Preferences::load().rate == rate && !keys[28]);
        short planes[4][961]{};
        auto fill = [](short *a, short *b, short *c, short *d) {
            int n = renderRate * 60 / 500 / 6;
            for (int i = 0; i < n; ++i) {
                a[i] = short(i);
                b[i] = short(-i);
                c[i] = 32767;
                d[i] = -32768;
            }
            return n;
        };
        CHECK(mixTick(fill, planes[0], planes[1], planes[2], planes[3]) == 960);
        CHECK(renderRate == rate && planes[0][959] == rate / 50 - 1);
        for (int i = 0; i < 960; i++)
            CHECK(planes[0][i] == -planes[1][i] && planes[2][i] == 32767 && planes[3][i] == -32768);
        CHECK(!planes[3][960]);
    }
    keys[0x4d] = 1;
    pick(3, 1, false);
    CHECK(keys[28] && !keys[0x4d]);
    keys[0x4b] = 1;
    game(0x7c74e4) = 65536;
    pick(3, 5, false);
    CHECK(game(0x7c74e4) == 49152);
    pick(4, 3);
    CHECK(!keys[28]);
    keys[0x4b] = 1;
    pick(4, 4, false);
    CHECK(keys[28] && !keys[0x4b]);
    keys[28] = 0;
    printf("PASS live audio on/off, buffer consistency, persistence and locked profile\n");
#include "backup_checks.h"
#include "device_checks.h"
#include "display_checks.h"
#include "restore_checks.h"
#include "patch_checks.h"
}
