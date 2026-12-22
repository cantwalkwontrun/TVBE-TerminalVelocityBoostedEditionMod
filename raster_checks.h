    {
        CHECK((raster::fit({576,360},{1024,768}) == Output{640,400}));
        CHECK((raster::fit({540,360},{1280,1024}) == Output{640,427}));
        CHECK((raster::fit({432,640},{1080,1920}) == Output{640,948}));
        CHECK((raster::fit({320,200},{640,480}) == Output{320,200}));
        auto narrow = raster::fit({192,360},{640,1440});
        CHECK((narrow == Output{640,1024}));
        raster::Vertex v[4]{};
        v[0].x = -55;
        v[2].attributes[5] = 42;
        raster::fitQuad(v,narrow,{640,1440});
        CHECK(v[0].x == 0 && v[2].x == 640 && v[0].y == 106 && v[2].y == 1334);
        CHECK(v[2].attributes[5] == 42);
        CHECK(raster::viewport({320,200},{640,1440}).height == 480);
        CHECK(raster::viewport({1365,640},{2560,1440}).height == 1440);
        for (int w : {320,426,640,2048}) {
            raster::Vertex menuQuad[4]{};
            raster::fitQuad(menuQuad,{w,200},{640,1440});
            CHECK(menuQuad[0].y==480 && menuQuad[2].y==960);
            CHECK(menuQuad[0].x==320-w && menuQuad[2].x==320+w);
            auto centre = mouse::mapPoint({320,720},{w,200},{640,1440});
            auto edge = mouse::mapPoint({0,480},{w,200},{640,1440});
            CHECK(centre.x == w/2 && centre.y == 100 && edge.x == w/2-160 && edge.y == 0);
        }
        puts("PASS retained widescreen menu after live portrait switch and pointer mapping");
        puts("PASS extreme portrait viewport, menu and intact vertex attributes");
        puts("PASS narrow cockpit at 4:3, 5:4 and portrait, menu unchanged");
        CHECK((raster::fit({1365, 640}, {1920, 1080}) == Output{1365, 640}));
        CHECK((raster::fit({1834, 640}, {3440, 1440}) == Output{1834, 640}));
        CHECK((raster::fit({2048, 640}, {3840, 1440}) == Output{2048, 640}));
        CHECK((raster::fit({4096, 640}, {5760, 1080}) == Output{2048, 320}));
        CHECK((raster::fit({2304, 360}, {5760, 1080}) == Output{2048, 320}));
        CHECK((raster::fit({8192, 640}, {11520, 1080}) == Output{2048, 320}));
        CHECK((raster::fit({4096, 640}, {0, 0}) == Output{2048, 640}));
        int oldMenu = game(0x7c759c);
        raster::storeMenuWidth(300);
        CHECK(game(0x7c759c) == 320);
        for (int w : {1440, 1920, 2560, 3440, 5760}) {
            int h = w == 3440 ? 1440 : 1080;
            raster::storeMenuWidth(240 * w / h);
            int canvas = game(0x7c759c);
            CHECK(canvas >= 320 && canvas <= 2048);
            CHECK(canvas / 2 - 160 >= 0 && canvas / 2 + 160 <= canvas);
            CHECK(320 * h <= 240 * w);
        }
        auto movie = plan(1);
        CHECK(any_of(movie.edits.begin(), movie.edits.end(), [](const auto &e) {
            return e.addr == 0x40a246 && e.after == "\xeb\x62";
        }));
        printf("PASS TVI canvas bounds and height-fit branch\n");
        raster::storeMenuWidth(1280);
        CHECK(game(0x7c759c) == 1280);
        raster::storeMenuWidth(2560);
        CHECK(game(0x7c759c) == 2048);
        game(0x7c759c) = oldMenu;
        for (int h : {360, 640})
            for (int w = 640; w <= 16384; ++w) {
                int requested = int(6LL * w * h / (5 * 1080));
                Output result = raster::fit({requested, h}, {w, 1080});
                CHECK(result.width >= 640 && result.width <= 2048 && result.height >= 320 && result.height <= 1024);
                if (requested >= 640 && requested <= 2048)
                    CHECK((result == Output{requested, h}));
            }
        printf("PASS standard and ultrawide raster pitch limits in both render modes\n");
    }
