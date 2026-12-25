// ARM9 extension of Prism Ridge. The camera word is owned by this fixture.
// Each vblank offers RDY1 once. The optional host reply is WID1 for one frame.
#define CAMERA REG(unsigned, 0x02300004)
#define READY 0x52445931u
#define WIDE  0x57494431u
#define INK RGB(1,3,7)
#define FOAM RGB(29,30,31)
#define TEAL RGB(11,30,26)
#define GOLD RGB(31,23,8)

static int wide, menu, shot;

static void projection(int horizontal) {
    GX(0x10)=0; GX(0x15)=0;
    GX(0x1b)=horizontal; GX(0x1b)=4096; GX(0x1b)=4096;
    GX(0x10)=2;
}

static void landscape(void) {
    // World space, always submitted. DS clip planes reveal the beacons in wide mode.
    for (int i=0; i<2; i++) {
        int x=i?277:-21, edge=i?300:-44, shore=i?256:0;
        int lamp=i?TEAL:GOLD;
        tri(RGB(4,7,15),1100,edge,54,shore,68+6*i,shore,123-4*i);
        tri(RGB(4,7,15),1100,edge,54,edge,132,shore,123-4*i);
        strip(INK,700,x-4,49,8,54);
        strip(FOAM,680,x-2,50,3,45);
        strip(INK,650,x-7,40,14,12);
        strip(lamp,600,x-5,42,10,7);
        tri(lamp,590,x-10,40,x,29,x+10,40);
        for (int j=0; j<6; j++) {
            int width=8+(j*7)%13;
            strip(lamp,500,x-width/2,136+j*6,width,2);
        }
    }
}

static void overlay(void) {
    // The screen-space HUD stays inside the safe area. Its three lamps also
    // identify the projection on this exact texture, including buffered frames.
    projection(4096);
    GX(0x40)=0;
    strip(INK,-3300,5,5,22,11);
    strip(wide?RGB(31,0,31):TEAL,-3400,8,8,4,5);
    strip(FOAM,-3400,14,8,4,5);
    strip(wide?RGB(0,31,0):TEAL,-3400,20,8,4,5);
    if (menu) {
        strip(INK,-3500,86,71,84,50);
        for (int i=0;i<2;i++) strip(TEAL,-3600,113+i*20,82,10,28);
    }
    if (shot) {
        strip(INK,-3500,0,0,256,18);
        strip(INK,-3500,0,174,256,18);
    }
    GX(0x41)=0;
}

static void console(void) {
    rect(0,0,256,192,INK);
    text(12,11,"PRISM HORIZON",3,FOAM);
    text(12,142,"X SPIN   A RESET",2,FOAM);
    text(12,162,"START MENU   SELECT SHOT",2,TEAL);
    text(12,181,"DRAG THE MAP OR USE THE DPAD",1,FOAM);
    rect(10,36,236,96,TEAL);
    rect(11,37,234,94,INK);
    rect(12,38,232,92,RGB(3,7,13));
    for (int i=0; i<9; i++) rect(16+i*28,40,1,88,RGB(5,12,18));
    for (int j=0; j<5; j++) rect(16,40+j*21,225,1,RGB(5,12,18));
}

// The lower LCD is always a native 4:3 touchscreen. Map its chart to the
// visible world, including the extra third of the scene in the wide frustum.
static void map(int x, int y) {
    static int ox,oy,previous;
    int state=menu?4:shot?3:wide?2:1;
    int mx=128+((x-128)*(wide?21:28))/32, my=40+y*7/16;
    if (state==previous && mx==ox && my==oy) return;
    // Restore just the last reticle. Clearing the entire bitmap in vblank
    // can leave the grid partially erased during scanout.
    if (previous) {
        for (int j=oy-4;j<=oy+4;j++) for (int i=ox-4;i<=ox+4;i++)
            LCD[j*256+i]=((i-16)%28==0 || (j-40)%21==0)?RGB(5,12,18):RGB(3,7,13);
    }
    if (state!=previous) {
        rect(20,65,7,6,wide?GOLD:RGB(3,7,13));
        rect(229,65,7,6,wide?TEAL:RGB(3,7,13));
        rect(174,9,80,19,INK);
        text(177,14,menu?"PAUSED":shot?"SHOT":wide?"WIDE":"CLASSIC",2,GOLD);
    }
    rect(mx-4,my-4,9,9,FOAM);
    rect(mx-2,my-2,5,5,INK);
    ox=mx; oy=my; previous=state;
}

void start(void) {
    init();
    console();
    int x=128,y=86,spin=0;
    unsigned frame=8,last=0;
    CAMERA=READY;
    for (;;) {
        while (IO16(6)>=192) {}
        // Sample after the ARM7 vblank IRQ at scanline 192.
        while (IO16(6)<193) {}
        unsigned reply=CAMERA;
        CAMERA=READY;
        unsigned pen=PEN;
        unsigned keys=((~IO16(0x130))&1023)|(((pen>>20)&3)<<10);
        unsigned down=keys&~last;
        last=keys;
        if (down&8) { menu^=1; shot=0; }
        if (!menu && (down&4)) shot=180;
        if (keys&1) { frame=8; spin=menu=shot=0; x=128; y=86; }
        wide=reply==WIDE && !menu && !shot;
        if (!menu && !shot) {
            if (down&1024) spin^=1;
            if (spin) frame++;
            x+=!!(keys&16)-!!(keys&32);
            y+=!!(keys&128)-!!(keys&64);
            int px=pen&255, py=(pen>>8)&255;
            if ((pen&0x10000) && px>=12 && px<244 && py>=38 && py<130) {
                // Q12 reciprocals of the chart scales, rounded to the closest world pixel.
                x=128+(((px-128)*(wide?6242:4681)+2048)>>12);
                y=(py-40)*16/7;
            }
            int limit=wide?124:82;
            if (x<128-limit) x=128-limit;
            if (x>128+limit) x=128+limit;
            if (y<58) y=58;
            if (y>135) y=135;
        }
        map(menu||shot?128:x,menu||shot?86:y);
        // Expand the orthographic frustum before clipping, preserving Y and Z.
        projection(wide?3072:4096);
        if (shot) scene(128+sine[(shot>>2)&31]/2,86,shot>>1);
        else if (menu) scene(128,86,2);
        else scene(x,y,frame>>2);
        if (shot) shot--;
    }
}
