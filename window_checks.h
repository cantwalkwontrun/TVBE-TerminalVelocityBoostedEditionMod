// Included by checks.cpp within the shared test fixture.
    // Reproduce a correctly sized popup with a leftover non-client dialog frame.
    {
        RECT area{0, 0, 800, 600}, client{};
        HWND w = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_DLGMODALFRAME, L"STATIC", L"", WS_POPUP,
                                 0, 0, 800, 600, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        CHECK(w && GetClientRect(w, &client));
        const int oldMode = game(0x7cbbd4);
        const bool oldBorder = border;
        for (int scenario : {0, 1, 2, 3}) {
            border = scenario != 1;
            changingDisplay = scenario == 2;
            game(0x7cbbd4) = scenario != 3;
            deviceWindowStyle(w, GWL_STYLE, LONG(0x82cb0000));
            deviceWindowStyle(w, GWL_EXSTYLE, 0x40001);
            CHECK(SetWindowPos(w, nullptr, 0, 0, 800, 600, SWP_NOACTIVATE | SWP_NOZORDER | SWP_FRAMECHANGED));
            CHECK(GetClientRect(w, &client));
            CHECK(bool(EqualRect(&client, &area)) == (scenario == 0));
            CHECK(bool(GetWindowLongW(w, GWL_STYLE) & WS_CAPTION) == (scenario != 0));
        }
        changingDisplay = 0;
        border = oldBorder;
        game(0x7cbbd4) = oldMode;
        SetWindowLongW(w, GWL_STYLE, WS_POPUP);
        SetWindowLongW(w, GWL_EXSTYLE, WS_EX_APPWINDOW | WS_EX_DLGMODALFRAME);
        CHECK(SetWindowPos(w, nullptr, 0, 0, 800, 600, SWP_NOACTIVATE | SWP_NOZORDER | SWP_FRAMECHANGED));
        CHECK(GetClientRect(w, &client));
        puts("PASS device startup style replay, windowed, live change and exclusive bypass");
        printf("Before borderless correction: %ld x %ld client for 800 x 600 window\n",
               client.right, client.bottom);
        for (int i = 0; i < 3; ++i) {
            if (i == 1) {
                SetWindowLongW(w, GWL_STYLE, WS_OVERLAPPEDWINDOW);
                SetWindowLongW(w, GWL_EXSTYLE, WS_EX_APPWINDOW | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE |
                                               WS_EX_WINDOWEDGE | WS_EX_DLGMODALFRAME);
            }
            CHECK(ensureBorderless(w, area));
            CHECK(GetClientRect(w, &client) && EqualRect(&client, &area));
            CHECK(GetWindowLongW(w, GWL_EXSTYLE) == WS_EX_APPWINDOW);
            CHECK(!IsWindowVisible(w));
        }
        CHECK(DestroyWindow(w));
        puts("PASS borderless startup, frame recovery and unchanged 800 x 600 client");
    }
