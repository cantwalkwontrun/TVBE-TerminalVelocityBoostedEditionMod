{
    for (Output screen : {Output{2560,364}, Output{641,1440}, Output{1365,767}}) {
        auto center = mouse::mapPoint({screen.width/2,screen.height/2}, {2048,320}, screen);
        CHECK(center.x == 1024 && center.y == 160);
    }
    CHECK(mouse::absolute(400, 801, 640) == 320);
    CHECK(mouse::absolute(-1, 800, 640) == 0);
    CHECK(mouse::absolute(840, 800, 640) == 639);
    CHECK(mouse::delta(0x7fffffff, 64, 640) == 320);
    CHECK(mouse::delta(-20000, 64, 480) == -240);
    CHECK(mouse::delta(-3, 8, 640) == -24);
    game(0xc34104) = -1;
    game(0x7c7584) = 6;
    mouse::validateBindings();
    CHECK(!game(0xc34104) && game(0x7c7584) == 1);
    game(0x7c7584) = 0;
    game(0xc34104) = 2;
    game(0x7c7584) = 3;
    for (int mask : {0, 1, 2, 3}) {
        int pressed = -1;
        mouse::flightStep([&] {
            mouse::throttleInput(mask);
            pressed = game(mouse::faster) + game(mouse::slower) * 2;
        });
        CHECK(pressed == mask && !game(mouse::faster) && !game(mouse::slower));
    }
    game(mouse::faster) = 1;
    mouse::flightStep([] { mouse::throttleInput(2); });
    CHECK(game(mouse::faster) == 1 && !game(mouse::slower));
    unsigned char keys[512]{};
    game(gameaddr::keys) = int(keys);
    game(0x7c7540) = 16;
    game(0x7c7544) = 18;
    for (int mask : {0,1,2,3}) {
        game(0xc34104) = 4;
        game(0x7c7584) = 5;
        keys[16] = 1;
        int during = 0;
        mouse::rollStep(mask, [&]{ during = keys[16] + 2 * keys[18]; });
        CHECK(during == (mask | 1) && keys[16] && !keys[18]);
        game(0xc34104) = 0;
        game(0x7c7584) = 1;
        game(0xc206e4) = 1;
        mouse::weaponStep(mask, [&]{ during = game(0xc206e4) + 2 * game(0xc20698); });
        CHECK(during == (mask | 1) && game(0xc206e4) && !game(0xc20698));
    }
    game(0xc206e4) = game(gameaddr::keys) = game(0x7c7540) = game(0x7c7544) = 0;
    printf("PASS simultaneous mouse, keyboard and controller weapon and roll input\n");
    game(mouse::faster) = game(0xc34104) = game(0x7c7584) = 0;
    printf("PASS independent mouse throttle actions and restored controller state\n");
    int out[3]{};
    game(gameaddr::deltaX) = game(gameaddr::deltaY) = game(gameaddr::wheel) = 12345;
    game(0x7c758c) = 8;
    game(0x7c7590) = 16;
    mouse::reset();
    auto sample = [&](bool ready, bool relative) {
        return mouse::sample(out, ready, relative, 640, 400, {600, 150}, {0, 0, 800, 600});
    };
    CHECK(sample(true, true) == out && !out[0] && !out[1] && !out[2]);
    CHECK(!game(gameaddr::deltaX) && !game(gameaddr::deltaY) && !game(gameaddr::wheel));
    game(gameaddr::deltaX) = 10;
    game(gameaddr::deltaY) = -3;
    game(gameaddr::wheel) = 1;
    sample(true, true);
    CHECK(out[0] == 80 && out[1] == -48 && out[2] == 1);
    sample(false, false);
    sample(true, false);
    CHECK(game(gameaddr::mouseX) == 320 && game(gameaddr::mouseY) == 200);
    for (int b : {0, 1, 2, 3}) {
        game(gameaddr::mouseButtons) = b;
        sample(true, false);
        CHECK(game(gameaddr::mouseX) == 480 && game(gameaddr::mouseY) == 100);
    }
    mouse::reset();
    sample(true, false);
    CHECK(game(gameaddr::mouseX) == 320 && game(gameaddr::mouseY) == 200);
    for (int x : {0,320,1280,2240,2559}) {
        mouse::sample(out,true,false,2048,320,{x,180},{0,0,2560,360});
        CHECK(game(gameaddr::mouseX) == (x <= 320 ? 0 : x >= 2240 ? 2047 : 1024));
        CHECK(game(gameaddr::mouseY) == 160);
    }
    puts("PASS Absolute X reaches both gameplay edges with side bars");
    mouse::reset();
    game(0x7c758c) = game(0x7c7590) = game(gameaddr::mouseX) = game(gameaddr::mouseY) = game(gameaddr::mouseButtons) = 0;
    printf("PASS mouse load, focus, absolute button independence and relative delta bounds\n");
}
