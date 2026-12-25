// Prism Road. Unlike Prism Horizon it knows nothing about the emulator. It works the way many
// DS games do: the camera's 4:3 ratio is an ordinary number that is stored in more than one place.
// The projection reads it from the middle of the program, the visibility test from the game's data.
#define INK RGB(1,3,7)
#define FOAM RGB(29,30,31)
#define TEAL RGB(11,30,26)
#define GOLD RGB(31,23,8)
#define ROSE RGB(31,12,14)
#define BLUE RGB(9,17,31)
#define HUD ((volatile u16 *)0x06000000)
#define MENU ((volatile u16 *)0x06020000)
#define FIX(x) ((int)((x)*4096))

// Not static, so build.py finds the address of both numbers in the symbol table.
volatile struct { int aspect; } camera = { 0x1555 };

static __attribute__((noinline)) int lens(void) {
    // Compilers put the constants of a function between its instructions, like this.
    int value;
    asm volatile("ldr %0, lens_ratio\n b 1f\n .global lens_ratio\n lens_ratio: .word 0x1555\n 1:" : "=r"(value));
    return value;
}

static int divide(int n, int d) {
    IO16(0x280)=0;
    IO32(0x290)=n; IO32(0x294)=n>>31;
    IO32(0x298)=d; IO32(0x29c)=d>>31;
    while (IO16(0x280)&0x8000) {}
    return IO32(0x2a0);
}

static void fill(volatile u16 *page, int x, int y, int w, int h, u16 color) {
    for (int j=y; j<y+h; j++) for (int i=x; i<x+w; i++) page[j*256+i]=color;
}

static void frame(volatile u16 *page, int x, int y, int w, int h, u16 color) {
    fill(page,x,y,w,2,color); fill(page,x,y+h-2,w,2,color);
    fill(page,x,y,2,h,color); fill(page,x+w-2,y,2,h,color);
}

static void say(volatile u16 *page, int x, int y, const char *s, int size, u16 color) {
    static const u16 letter[26]={025755,065656,034443,065556,074647,074644,034553,055755,
        072227,011152,055655,044447,057755,057775,025552,065644,025573,065655,034217,
        072222,055557,055552,055775,055255,055222,071247};
    // . / and the digits
    static const u16 sign[12]={000002,011244,075557,026227,071747,071717,055711,074717,074757,071122,075757,075717};
    for (; *s; s++,x+=size*4) {
        if (*s==' ') continue;
        unsigned bits=*s>='A'?letter[*s-'A']:sign[*s-'.'];
        for (int i=0; i<15; i++) if ((bits>>(14-i))&1)
            fill(page,x+i%3*size,y+i/3*size,size,size,color);
    }
}

static void disc(volatile u16 *page, int cx, int cy, int r, u16 color) {
    for (int y=-r; y<=r; y++) for (int x=-r; x<=r; x++)
        if (x*x+y*y<=r*r) page[(cy+y)*256+cx+x]=color;
}

// View space, 4.12 fixed point, looking down -z.
static void at(int x, int y, int z) {
    GX(0x23)=(u16)x|((unsigned)(u16)y<<16);
    GX(0x23)=(u16)z;
}
static void face(int color, int z, int x, int y, int u, int v, int a, int b) {
    GX(0x20)=color&32767;
    at(x,y,z); at(u,v,z); at(a,b,z);
}
static void board(int color, int z, int x, int y, int w, int h) {
    face(color,z,x-w,y,x+w,y,x-w,y+h);
    face(color,z,x+w,y,x+w,y+h,x-w,y+h);
}

#define HALF FIX(.41421) // tangent of half of a 45 degree view

static void project(int aspect) {
    // Near .2, far 8. Only the first number depends on the ratio.
    const int matrix[16]={divide(9889<<12,aspect),0,0,0, 0,9889,0,0, 0,0,-FIX(1.05128),-4096, 0,0,-FIX(.41026),0};
    GX(0x10)=0;
    for (int i=0; i<16; i++) GX(0x16)=matrix[i];
    GX(0x10)=2; GX(0x15)=0;
}

static int visible(int x, int z, int size) {
    int edge=(((-z*HALF)>>12)*camera.aspect)>>12;
    return (x<0?-x:x)-size<=edge;
}

// Shades from a at (y0,z0) to b at (y1,z1).
static void quad(int a, int b, int left, int right, int y0, int z0, int y1, int z1) {
    GX(0x20)=a&32767; at(left,y0,z0); at(right,y0,z0);
    GX(0x20)=b&32767; at(left,y1,z1);
    GX(0x20)=a&32767; at(right,y0,z0);
    GX(0x20)=b&32767; at(right,y1,z1); at(left,y1,z1);
}

static void beacon(int x, int color) {
    const int z=FIX(-5);
    if (!visible(x,z,FIX(.13))) return;
    board(INK,z,x,FIX(-.6),FIX(.05),FIX(1.7));
    board(color,z+FIX(.02),x,FIX(1.1),FIX(.12),FIX(.24));
}

static void world(unsigned step) {
    GX(0x29)=(31<<16)|(3<<6); // opaque, two-sided
    GX(0x40)=0;
    quad(RGB(7,13,25),RGB(30,22,19),FIX(-7.9),FIX(7.9),FIX(7),FIX(-7.8),FIX(-.7),FIX(-7.8));
    for (int i=0; i<3; i++) {
        static const int edge[4]={FIX(-7.9),FIX(-.55),FIX(.55),FIX(7.9)};
        quad(i&1?RGB(7,8,12):RGB(4,12,12),i&1?RGB(15,14,17):RGB(13,19,17),edge[i],edge[i+1],FIX(-.6),FIX(-.3),FIX(-.6),FIX(-7.7));
    }
    // A flat disk facing the camera stays a circle under every correct ratio.
    for (int i=0; i<32; i++)
        face(RGB(31,29,20),FIX(-7.5),0,FIX(1.75),sine[i]*26,FIX(1.75)+sine[(i+8)&31]*26,
            sine[(i+1)&31]*26,FIX(1.75)+sine[(i+9)&31]*26);
    int roll=(int)(step&31)*FIX(.9)/32;
    for (int i=0; i<9; i++) {
        int z=FIX(-.6)-i*FIX(.9)+roll;
        if (z>FIX(-.35)) continue;
        GX(0x20)=GOLD&32767;
        at(FIX(-.03),FIX(-.57),z); at(FIX(.03),FIX(-.57),z); at(FIX(-.03),FIX(-.57),z-FIX(.35));
        at(FIX(.03),FIX(-.57),z); at(FIX(.03),FIX(-.57),z-FIX(.35)); at(FIX(-.03),FIX(-.57),z-FIX(.35));
        // Three rows of trees on each side. The outer ones only show in a wide view.
        for (int j=0; j<6; j++) {
            static const int row[3]={FIX(1.05),FIX(2.15),FIX(3.35)};
            int x=j&1?row[j>>1]:-row[j>>1];
            if (!visible(x,z,FIX(.32))) continue;
            board(RGB(9,6,7),z,x,FIX(-.6),FIX(.04),FIX(.3));
            face(RGB(4,17,14),z+8,x-FIX(.32),FIX(-.36),x+FIX(.32),FIX(-.36),x,FIX(.55));
            face(RGB(7,23,17),z+16,x-FIX(.32),FIX(-.36),x-FIX(.02),FIX(-.36),x,FIX(.55));
        }
    }
    // Outside a 4:3 view. The first pair shows at 16:10, the second only at 16:9.
    beacon(FIX(-3.03),GOLD); beacon(FIX(3.03),TEAL);
    beacon(FIX(-3.5),ROSE); beacon(FIX(3.5),BLUE);
    int turn=(step>>1)&31;
    for (int i=0; i<4; i++) for (int half=0; half<2; half++) {
        int a=(turn+i*8)&31, b=(a+8)&31;
        static const u16 shade[4]={RGB(27,31,31),RGB(6,24,28),RGB(17,17,31),RGB(6,12,24)};
        GX(0x20)=shade[(i+half)&3]&32767;
        at(sine[a]*9,FIX(-.12),FIX(-3)+sine[(a+8)&31]*9);
        at(sine[b]*9,FIX(-.12),FIX(-3)+sine[(b+8)&31]*9);
        at(0,half?FIX(-.52):FIX(.4),FIX(-3));
    }
    GX(0x41)=0;
    GX(0x50)=0;
}

static void ratio(int value) {
    // What the game itself reads from its memory, as x.xxx.
    char s[6]; int left=((value&4095)*1000+2048)>>12;
    s[0]='0'+(value>>12); s[1]='.'; s[5]=0;
    for (int i=4; i>1; i--) { int next=divide(left,10); s[i]='0'+left-next*10; left=next; }
    fill(LCD,112,70,130,22,INK);
    say(LCD,114,72,s,4,GOLD);
}

void start(void) {
    init();
    REG(u8,0x04000240)=0x81; // bank A: HUD bitmap
    REG(u8,0x04000241)=0x89; // bank B: menu bitmap
    IO16(0x08)=1; IO16(0x0c)=0x4884; IO16(0x0e)=0x4084;
    for (int i=0x20; i<=0x30; i+=16) {
        IO16(i)=IO16(i+6)=256; IO16(i+2)=IO16(i+4)=0;
        IO32(i+8)=IO32(i+12)=0;
    }
    fill(HUD,0,0,256,192,0);
    say(HUD,9,9,"LAP 1/3",2,INK); say(HUD,8,8,"LAP 1/3",2,FOAM);
    frame(HUD,222,8,26,26,INK); frame(HUD,223,9,24,24,GOLD);
    fill(MENU,0,0,256,192,RGB(4,8,15));
    say(MENU,56,24,"MENU",9,FOAM);
    disc(MENU,72,124,34,TEAL); fill(MENU,150,90,68,68,GOLD);

    fill(LCD,0,0,256,192,INK);
    say(LCD,12,12,"PRISM ROAD",4,FOAM);
    say(LCD,12,42,"THIS GAME IS MADE FOR 4 BY 3",2,TEAL);
    say(LCD,12,76,"VIEW RATIO",2,FOAM);
    say(LCD,12,118,"X DRIVE    A RESET",2,FOAM);
    say(LCD,12,136,"START MENU   SELECT FILM",2,FOAM);
    say(LCD,12,154,"TOUCH TO DRAW",2,FOAM);

    unsigned step=8, last=0;
    int drive=0, menu=0, film=0, shown=0;
    for (;;) {
        while (IO16(6)>=192) {}
        while (IO16(6)<192) {}
        unsigned pen=PEN, keys=((~IO16(0x130))&1023)|(((pen>>20)&3)<<10), down=keys&~last;
        last=keys;
        if (keys&1) { step=8; drive=menu=0; if (film) film=1; }
        if (down&8) menu^=1;
        if (down&1024) drive^=1;
        // A film scene picks its own ratio, like some games do, and puts the old one back.
        if ((down&4) && !menu && !film) { film=180; camera.aspect=0x2666; }
        if (film && !--film) camera.aspect=0x1555;
        if (drive && !menu) step++;
        if (pen&0x10000) {
            int x=pen&255, y=(pen>>8)&255;
            if (x>1 && x<254 && y>1 && y<190) fill(LCD,x-1,y-1,3,3,ROSE);
        }
        int aspect=film?camera.aspect:lens();
        if (aspect!=shown) ratio(shown=aspect);
        IO32(0)=menu?0x10405:0x1090d; // a flat menu, or 3D under the HUD
        GX(0x60)=film?0x94ff2a00:0xbfff0000;
        project(aspect);
        world(step);
    }
}
