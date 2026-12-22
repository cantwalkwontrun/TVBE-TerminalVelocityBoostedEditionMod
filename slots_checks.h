{
    game(gameaddr::flightActive) = game(gameaddr::playerCount) = 1;
    CHECK(picker::retainTap(0x3c) && picker::retainTap(0x3d) && !picker::retainTap(0x40));
    game(gameaddr::paused) = 1;
    CHECK(!picker::retainTap(0x3d));
    game(gameaddr::paused) = game(gameaddr::flightActive) = game(gameaddr::playerCount) = 0;
    CHECK(!picker::retainTap(0x3c));
    picker::Pointer pointer{160, 80};
    int selected = 6;
    unsigned char click = 0;
    pointer.update(160, 80, 320, 200, 1, selected, click);
    CHECK(selected == 6);
    click = 1;
    pointer.update(160, 60, 320, 200, 1, selected, click);
    CHECK(selected == 6 && !click);
    click = 1;
    pointer.update(160, 60, 320, 200, 0, selected, click);
    CHECK(selected == 0 && click);
    pointer.update(160, 123, 320, 200, 1, selected, click);
    CHECK(selected == 7 && click);
    pointer.update(160, 124, 320, 200, 1, selected, click);
    CHECK(selected == 7 && !click);
    for (Output screen : {Output{640,1440}, Output{3840,2160}}) {
        int top = screen.height == 1440 ? 480 : 0;
        int h = screen.height - 2 * top;
        for (int y = top; y < top + h; ++y) {
            POINT p = mouse::mapPoint({screen.width / 2, y}, {320,200}, screen);
            CHECK(p.y == (2 * (y - top) + 1) * 100 / h);
        }
    }
    auto middle = mouse::mapPoint({320,182}, {426,200}, {640,364});
    CHECK(middle.x == 213 && middle.y == 100);
    auto lastLine = mouse::mapPoint({320,642}, {320,200}, {640,1440});
    click = 1;
    pointer.update(lastLine.x, lastLine.y, 320, 200, 1, selected, click);
    CHECK(!click);
    click = 1;
    pointer.update(lastLine.x, lastLine.y, 320, 200, 0, selected, click);
    CHECK(click && selected == 0);
    puts("PASS scaled save picker follows visible rows and protects the autosave");
    unsigned char input[513]{};
    game(gameaddr::canvasWidth)=320; game(gameaddr::canvasHeight)=200;
    game(gameaddr::mouseX)=160; game(gameaddr::mouseY)=85;
    input[0x200]=input[0x48]=input[0x50]=1;
    picker::selectRow(1,selected,input);
    CHECK(selected==3 && input[0x200] && !input[0x48] && !input[0x50]);
    game(gameaddr::mouseY)=60;
    input[0x50]=1;
    picker::selectRow(1,selected,input);
    CHECK(selected==3 && !input[0x200] && input[0x50]);
    game(gameaddr::canvasWidth)=game(gameaddr::canvasHeight)=game(gameaddr::mouseX)=game(gameaddr::mouseY)=0;
    puts("PASS valid slot click takes priority over arrows");
    printf("PASS F2/F3 tap retention, slot keyboard navigation and autosave protection\n");
}
