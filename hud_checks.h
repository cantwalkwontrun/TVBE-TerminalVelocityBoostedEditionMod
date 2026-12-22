{
    vector<unsigned char> mask(640*64);
    for (auto size : {Output{1365,640},Output{1280,640},Output{1024,640},Output{768,360},
                      Output{640,360},Output{2048,320},Output{320,200}}) {
        const int w = size.width, h = size.height;
        vector<unsigned char> pixels(w*h+16, 33);
        hud::Canvas screen{pixels.data()+8,w,h};
        hud::begin(screen);
        if (w > 640 && h >= 320) {
            const int x = (w-640)/2;
            *screen.at(x,0) = 11;
            *screen.at(x+639,63) = 17;
            mask[1] = 1;
            hud::finish(screen,mask.data());
            const int bar = min({1280,w,h*2});
            CHECK(*screen.at(0,0)==11);
            CHECK(*screen.at(w-1,bar/10-1)==17);
            CHECK(*screen.at(w/2,20)==33 && *screen.at(w/2,h/2)==33);
            if (bar==1280) {
                CHECK(*screen.at(1,1)==11 && *screen.at(2,0)==0);
                CHECK(*screen.at(x,0)==33);
            }
        } else {
            hud::finish(screen,mask.data());
            CHECK(all_of(pixels.begin(),pixels.end(),[](auto c){ return c==33; }));
        }
        for (int rows : {4,5}) {
            int y = h/4+26;
            hud::Box box{(w-52)/2,y,52,rows*9+2};
            *screen.at(box.x,y) = 42;
            *screen.at(box.x+51,y+box.h-1) = 77;
            hud::enlarge(screen,box);
            if (h>=320) {
                CHECK(*screen.at(w/2-52,y)==42 && *screen.at(w/2-51,y+1)==42);
                CHECK(*screen.at(w/2+51,y+box.h*2-1)==77);
            }
            CHECK(*screen.at(w/2,y-1)==33);
        }
        CHECK(count(pixels.begin(),pixels.begin()+8,33)==8 && count(pixels.end()-8,pixels.end(),33)==8);
    }
    int source[2048];
    for (int rows : {4,5}) {
        unsigned char keys[128]{};
        int selected = 0;
        keys[0x48] = keys[0x1c] = 1;
        hud::navigate(selected,keys,rows);
        CHECK(selected == rows-1 && !keys[0x48] && keys[0x1c]);
        keys[0x50] = 1;
        hud::navigate(selected,keys,rows);
        CHECK(selected == 0 && !keys[0x50] && keys[0x1c]);
    }
    puts("PASS pause navigation wraps on visible rows and preserves confirmation");
    for (int w=640; w<=2048; ++w) {
        for (int base : {640, min(w,720), min(w,1280)}) {
            hud::columns(source,w,base,true);
            CHECK(source[0]==0 && source[w-1]==639);
            auto gauge = [&](int length) {
                return int(count_if(source,source+w,[&](int x){return x>=175 && x<175+length;}));
            };
            int full = gauge(73);
            for (int length : {18,36,54})
                CHECK(abs(gauge(length)*73 - full*length) < 73);
            for (int x=1; x<w; ++x)
                CHECK(source[x]>=source[x-1] && source[x]<=source[x-1]+1);
            if (base==1280) {
                CHECK(count(source,source+w,282)==2);
                CHECK(count(source,source+w,400)==2);
                hud::columns(source,w,base,false);
                CHECK(count(source,source+w,235)==2);
            }
        }
    }
    for (Output size : {Output{1365,640}, Output{2048,640}, Output{2048,360}, Output{1365,640}}) {
        vector<unsigned char> pixels(size.width*size.height,33);
        hud::Canvas c{pixels.data(),size.width,size.height};
        hud::begin(c);
        const int x=(c.width-640)/2, base=min(c.height*2,1280);
        *c.at(x+235,14)=44;
        *c.at(x+235,15)=45;
        hud::finish(c,mask.data());
        for (int row : {14,15}) {
            const int y=(row*(base/10)+63)/64;
            hud::columns(source,c.width,base,row==14);
            for (int i=0;i<c.width;++i)
                CHECK((*c.at(i,y)==30+row)==(source[i]==235));
        }
    }
    puts("PASS cockpit cache invalidation on width and height changes");
    puts("PASS proportional shield and speed tracks at every supported canvas width");
    printf("PASS edge-to-edge cockpit, radar, transparency, four/five pause rows and bounds\n");
}
