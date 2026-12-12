#include <d3d9.h>
#pragma comment(lib, "d3d9.lib")
static int primaryAdapter(Primary &screen = primary) {
    auto release = [](IDirect3D9 *p) { p->Release(); };
    unique_ptr<IDirect3D9, decltype(release)> d(Direct3DCreate9(D3D_SDK_VERSION), release);
    if (!d)
        return -1;
    HMONITOR primaryMonitor = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    for (UINT n = 0; n < d->GetAdapterCount(); n++) {
        if (d->GetAdapterMonitor(n) != primaryMonitor)
            continue;
        D3DDISPLAYMODE mode{};
        screen.exclusive.clear();
        if (SUCCEEDED(d->GetAdapterDisplayMode(n, &mode))) {
            vector<Output> modes;
            for (UINT i = 0, count = d->GetAdapterModeCount(n, mode.Format); i < count; i++) {
                D3DDISPLAYMODE m{};
                if (SUCCEEDED(d->EnumAdapterModes(n, mode.Format, i, &m)))
                    modes.push_back({int(m.Width), int(m.Height)});
            }
            for (auto o : screen.allModes)
                if (find(modes.begin(), modes.end(), o) != modes.end())
                    screen.exclusive.push_back(o);
        }
        sort(screen.exclusive.begin(), screen.exclusive.end(), [](Output a, Output b) {
            return a.width > b.width || (a.width == b.width && a.height > b.height);
        });
        return int(n);
    }
    return -1;
}
