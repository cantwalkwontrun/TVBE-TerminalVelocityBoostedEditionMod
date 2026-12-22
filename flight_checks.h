// Included by checks.cpp within the shared test fixture.
    configured = 1;
    Mapping m;
    Pad p;
    XINPUT_GAMEPAD g{};
    g.sThumbLX = 16000;
    g.sThumbLY = -30000;
    g.sThumbRX = 32767;
    g.sThumbRY = -32768;
    g.bRightTrigger = 200;
    g.wButtons = 4096 | 32768;
    p = fromXbox(0, g);
    CHECK(p.down(16) && p.down(1) && p.down(4) && !p.down(0) && !p.down(17));
    CHECK(scaled(m, p, 0) > 24000 && scaled(m, p, 0) < 31000 && scaled(m, p, 1) < -58000);
    CHECK(scaled(m, p, 3) == -65535 && scaled(m, p, 2) == 65535);
    CHECK(menuKeys(p, m) & XINPUT_GAMEPAD_A);
    CHECK(menuKeys(p, m) & XINPUT_GAMEPAD_DPAD_DOWN);
    for (int axis : {2, 4}) {
        Mapping flight;
        flight.axes[1] = axis;
        Pad stick{};
        stick.connected = true;
        for (int y : {-30000, 0, 30000}) {
            stick.axis[1] = stick.axis[axis - 1] = y;
            flight.invert[1] = 0;
            int pitch = scaled(flight, stick, 1);
            WORD expected = y > 0 ? XINPUT_GAMEPAD_DPAD_UP : y < 0 ? XINPUT_GAMEPAD_DPAD_DOWN : 0;
            CHECK(menuKeys(stick, flight) == expected);
            flight.invert[1] = 1;
            CHECK(menuKeys(stick, flight) == expected);
            CHECK(scaled(flight, stick, 1) == -pitch);
        }
    }
    for (int mouse : {0, 1}) {
        game(0xc34100) = mouse;
        for (int invert : {0, 1}) {
            Mapping mapping;
            mapping.invert[1] = invert;
            applyAxes(p, mapping);
            auto output = game(0xc6b4d4) - game(0xc6b480);
            CHECK((mouse ? output : -output) == -scaled(mapping, p, 1));
        }
        game(0xc6b4d4) = 123;
        applyAxes(Pad{}, m);
        CHECK(game(0xc6b4d4) == 123);
    }
    game(0xc34100) = 0;
    printf("PASS gameplay-only Y inversion on both sticks\n");
    Mapping remap;
    remap.axes[1] = 5;
    remap.btn[8] = 15;
    XINPUT_GAMEPAD lt{};
    lt.bLeftTrigger = 255;
    CHECK(menuKeys(fromXbox(0, lt), remap) == XINPUT_GAMEPAD_A);
    remap.axes[1] = 0;
    lt.bLeftTrigger = 0;
    lt.sThumbLY = 32767;
    CHECK(menuKeys(fromXbox(0, lt), remap) == XINPUT_GAMEPAD_DPAD_UP);
    for (int value : {3980, -3980}) {
        Pad low{};
        low.connected = true;
        low.axis[3] = value;
        for (int ticks : {64, 256}) {
            throttle = {};
            game(0xc3404c) = 32768;
            game(0xc202f0) = 65536 / ticks;
            for (int tick = 0; tick < ticks; tick++)
                applyAxes(low, m);
            printf("Throttle %d ticks %d delta %d\n", value, ticks, game(0xc3404c) - 32768);
            CHECK(game(0xc3404c) - 32768 == scaled(m, low, 3));
        }
    }
    throttle = {};
    game(0xc202f0) = 700;
    game(0xc3404c) = 32768;
    applyAxes(p, m);
    CHECK(game(0xc3404c) == 32068 && game(0xc6b488) > 24000 && game(0xc6b480) > 58000 &&
          game(0xc6b41c) == 65535);
    for (int i = 0; i < 7; i++)
        game(0x7c7550 + i * 4) = 1 << i;
    publish(p);
    buttons();
    CHECK(game(0xc20340) == (1 | 4 | 32));
    buttons();
    CHECK(game(0xc20340) == (1 | 4));
    publish(fromXbox(1, g));
    buttons();
    CHECK(game(0xc20340) == (1 | 4 | 32));
    buttons();
    CHECK(game(0xc20340) == (1 | 4));
    publish(Pad{});
    buttons();
    CHECK(!game(0xc20340));
    int nativeMasks[] = {4, 1, 32, 16, 2, 128, 64};
    int expectedMasks[] = {4, 1, 2, 32, 16, 128, 64};
    for (int i = 0; i < 7; ++i)
        game(0x7c7550 + 4 * i) = nativeMasks[i];
    for (int i = 0; i < 7; ++i) {
        auto single = p;
        single.buttons = 1ull << (m.btn[i] - 1);
        publish(single, 0, &m);
        buttons();
        CHECK(game(0xc20340) == expectedMasks[i]);
        buttons();
        CHECK(game(0xc20340) == ((i == 2 || i >= 5) ? 0 : expectedMasks[i]));
        publish({});
        buttons();
    }
    for (int i = 0; i < 7; ++i)
        game(0x7c7550 + 4 * i) = 1 << i;
    {
        auto answer = [](const char *s) { return confirmation([&] { return *s++; }); };
        CHECK(answer(" wwwy") == 'Y' && answer("aY") == 'Y');
        CHECK(answer("nY") == 'N' && answer("dN") == 'N' && answer(" \x1b") == 'N');
        CHECK(answer("") == 'N' && answer("\rY") == 'N');
        Mapping test = m;
        CHECK(!test.btn[10] && !allowedButton(test, 10, test.btn[0]));
        test.btn[10] = test.btn[7];
        normalizeMapping(test);
        CHECK(!test.btn[10]);
        test.btn[10] = 10;
        unsigned char state[520]{};
        game(gameaddr::keys) = int(state);
        game(gameaddr::flightActive) = 1;
        auto sample = [&](uint64_t mask) {
            Pad pad = p;
            pad.buttons = mask;
            publish(pad, 0, &test);
            buttons();
        };
        sample(512);
        CHECK(!state[1]);
        sample(0);
        sample(512);
        CHECK(state[1] && !state[0x19] && !game(0xc20340));
        state[1] = 0;
        sample(512);
        CHECK(!state[1]);
        sample(128);
        CHECK(state[0x19] && !state[1]);
        state[0x19] = 0;
        game(gameaddr::paused) = 1;
        sample(128);
        game(gameaddr::paused) = 0;
        sample(128);
        CHECK(!state[0x19]);
        game(gameaddr::flightActive) = 0;
        sample(512);
        CHECK(!state[1]);
        game(gameaddr::keys) = 0;
        publish({});
        buttons();
        printf("PASS prompt filtering, independent Escape and Pause, held-button protection\n");
    }
    m.invert[0] = 1;
    CHECK(scaled(m, p, 0) < 0);
    m.axes[0] = 3;
    CHECK(scaled(m, p, 0) == -65535);
    m.axes[0] = 0;
    CHECK(!scaled(m, p, 0));
    m = Mapping{};
    p.axis[0] = 3400;
    CHECK(!scaled(m, p, 0));
    for (int ax = 0; ax < 4; ax++) {
        int last = -65536;
        for (int i = -32768; i <= 32767; i++) {
            p.axis[ax] = i;
            int a = scaled(m, p, ax);
            CHECK(a >= last && a <= 65535 && a >= -65535);
            last = a;
        }
    }
    printf("PASS axes, dead zone, inversion, remap, held/edge buttons, disconnect, menu and 262144 "
           "positions\n");
    Pad probe;
    printf("physical slot 1 %d, Windows joystick 1 %d\n", DevicePoll{}.read(0, probe), DevicePoll{}.read(4, probe));
