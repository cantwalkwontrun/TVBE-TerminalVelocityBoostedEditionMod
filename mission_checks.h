{
    for (int value : {-1, 0, 1, 3000, 65535, 65536, 65537}) {
        game(mission::shield) = value;
        mission::coldRestore();
        CHECK(game(mission::shield) == (value <= 0 || value > 65536 ? 65535 : value));
    }
    for (int id : {1, 2, 3, 18, 19, 20, 21}) {
        game(mission::selectedWeapon) = id;
        mission::loadedWeapon();
        CHECK(game(mission::selectedWeapon) == id);
    }
    for (int id : {-1, 0, 4, 17, 22, 23, 1000}) {
        game(mission::selectedWeapon) = id;
        mission::loadedWeapon();
        CHECK(game(mission::selectedWeapon) == 1);
    }
    game(mission::returnWeapon) = 19;
    game(mission::selectedWeapon) = 22;
    game(0xc158f0) = 3;
    mission::coldRestore();
    CHECK(game(mission::selectedWeapon) == 22 && game(mission::returnWeapon) == 1);
    CHECK(game(0xc158f0) == 3);
    game(0xc3403c) = 2;
    game(gameaddr::deathClock) = 0x21000;
    game(0xc6b4a4) = 1;
    game(mission::shield) = 0;
    mission::coldRestore();
    CHECK(!game(gameaddr::deathClock) && !game(0xc6b4a4) && !game(0xc3403c));
    CHECK(game(mission::shield) == 0xffff);
    game(0xc3403c) = 2;
    game(mission::shield) = 43007;
    mission::coldRestore();
    CHECK(game(0xc3403c) == 2 && game(mission::shield) == 43007);
    for (bool cold : {false, true}) {
        game(gameaddr::deathClock) = 0x21000;
        game(0xc3403c) = 2;
        game(0xc3409c) = game(0xc340a0) = 123;
        mission::loadedState(cold);
        CHECK(!game(gameaddr::deathClock) && !game(0xc3403c) && !game(0xc340a0) && !game(0xc3409c));
        CHECK(game(mission::shield) == 43007);
    }
    game(0xc340a0) = 0;
    game(mission::shield) = 0;
    game(gameaddr::deathClock) = 100;
    mission::loadedState(false);
    CHECK(game(mission::shield) == 0 && game(gameaddr::deathClock) == 100);
    mission::coldRestore();
    CHECK(!game(gameaddr::deathClock) && game(mission::shield) == 65535);
    printf("PASS revived autosave recovery, no inherited immunity or quickload resurrection\n");
    game(0xc3403c) = game(0xc158f0) = game(mission::selectedWeapon) = game(mission::returnWeapon) = 0;
    printf("PASS legacy death state, valid weapon IDs and temporary weapon release fallback\n");
    unsigned char k[520]{};
    game(gameaddr::keys) = int(k);
    game(gameaddr::playerCount) = 1;
    k[0x3c] = k[0x3d] = k[0x40] = k[0x43] = 1;
    mission::guardSaveKeys();
    CHECK(k[0x3c] && k[0x40]);
    game(mission::shield) = 0;
    mission::guardSaveKeys();
    CHECK(!k[0x3c] && !k[0x40] && k[0x3d] && k[0x43]);
    game(gameaddr::tunnel) = 4;
    game(gameaddr::deathClock) = 0x34000;
    CHECK(mission::blockedEntry());
    mission::updateTunnel();
    CHECK(game(gameaddr::deathClock)==0x34000 && game(gameaddr::tunnel)==4);
    game(gameaddr::deathClock) = 0;
    game(mission::shield) = 1;
    CHECK(!mission::blockedEntry());
    game(mission::shield) = 0;
    for (auto flag : {0xc34080, 0xc340a8, 0xc20330}) {
        game(flag) = 1;
        CHECK(!mission::blockedEntry());
        game(flag) = 0;
    }
    CHECK(mission::beginGameOver()==0 && mission::showedGameOver);
    CHECK(!mission::canDismiss(999, []{return true;}));
    CHECK(mission::canDismiss(1000, []{return true;}));
    CHECK(!mission::canDismiss(1500, []{return false;}));
    CHECK(mission::gameOverTime(1999)<0x240000 && mission::gameOverTime(2000)==0x240000);
    CHECK(mission::gameOverTime(0xffffffffULL)==0x240000);
    printf("PASS lethal tunnel approach, live entry, normal exit and game-over timing\n");
    CHECK(!mission::suspended(0));
    CHECK(!mission::showedGameOver);
    game(0xc340d0) = 1;
    CHECK(mission::suspended(0) && !mission::suspended(1));
    game(gameaddr::playerCount) = 2;
    CHECK(!mission::suspended(0));
    game(gameaddr::playerCount) = game(0xc340d0) = game(gameaddr::keys) = 0;
    for (int index = -1; index <= 8; ++index) {
        game(mission::slot) = index;
        bool wroteAuto = false;
        mission::checkpoint(1, [&](int quick) { wroteAuto = quick == 1 && game(mission::slot) == 0; });
        CHECK(wroteAuto && game(mission::slot) == (index > 0 && index < 8 ? index : 0));
    }
    game(mission::slot) = 3;
    auto save = [](int) { if (game(mission::slot)) throw runtime_error("wrong autosave slot"); };
    mission::checkpoint(1, save);
    game(0xc340cc) = 1;
    mission::finishStart();
    mission::checkpoint(1, save);
    CHECK(game(mission::slot) == 3 && !game(0xc340cc));
    mission::finishStart();
    mission::checkpoint(1, save);
    CHECK(!game(mission::slot));
    printf("PASS named target after suspend/resume and new mission reset\n");
    printf("PASS cold shield restore, save eligibility, deferred totals and tunnel slot\n");
}
