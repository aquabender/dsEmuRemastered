// Prism Ridge. ARM9 draws a static reference frame until X starts the turntable.
// ARM7 is shared with Panel Test. No SDK data, firmware or commercial assets.
typedef unsigned short u16;
typedef unsigned char u8;
#define REG(type, address) (*(volatile type *)(address))
#define IO16(offset) REG(u16, 0x04000000 + (offset))
#define IO32(offset) REG(unsigned, 0x04000000 + (offset))
#define GX(cmd) IO32(0x400 + 4 * (cmd))
#define PEN REG(unsigned, 0x02300000)
#define LCD ((volatile u16 *)0x06200000)
#define RGB(r,g,b) (0x8000 | (r) | ((g)<<5) | ((b)<<10))

static void vertex(int x, int y, int z) {
    GX(0x23) = (u16)((x-128)*32) | ((unsigned)(u16)(((96-y)*43691)>>10)<<16);
    GX(0x23) = (u16)z;
}

static void tri(int color, int z, int x, int y, int u, int v, int a, int b) {
    GX(0x20) = color & 32767;
    vertex(x,y,z); vertex(u,v,z); vertex(a,b,z);
}

static void strip(int color, int z, int x, int y, int w, int h) {
    tri(color,z,x,y,x+w,y,x,y+h);
    tri(color,z,x+w,y,x+w,y+h,x,y+h);
}

static const int sine[32] = {0,25,49,71,91,106,118,126,128,126,118,106,91,71,49,25,
    0,-25,-49,-71,-91,-106,-118,-126,-128,-126,-118,-106,-91,-71,-49,-25};

static void crystal(int x, int y, unsigned angle) {
    static const int faces[8] = {RGB(27,31,31),RGB(13,31,29),RGB(6,26,29),RGB(2,18,26),
        RGB(6,12,24),RGB(17,17,31),RGB(21,25,31),RGB(31,31,31)};
    for (unsigned i=0; i<8; i++) {
        int a=(angle+i*4)&31, b=(a+4)&31;
        int x1=x+sine[a]*45/128, x2=x+sine[b]*45/128;
        int d1=sine[(a+8)&31], d2=sine[(b+8)&31];
        int y1=y+d1/11, y2=y+d2/11;
        for (int half=0; half<2; half++) {
            GX(0x20) = faces[(i+half*3)&7] & 32767;
            vertex(x1,y1,-1750-d1*9);
            vertex(x2,y2,-1750-d2*9);
            vertex(x,y+(half?55:-57),-1750);
        }
    }
}

#if defined HORIZON || defined LETTERS
static void overlay(void);
#endif
#ifdef HORIZON
static void landscape(void);
#define WEST (-44)
#define EAST 300
#else
#define WEST 0
#define EAST 256
#endif

static void scene(int x, int y, unsigned phase) {
    GX(0x29) = (31<<16) | (3<<6); // opaque, two-sided
    GX(0x40) = 0;
    // Gouraud sky and lake. A sun disk and sloped ridges reveal non-square scaling.
    for (int h=0; h<2; h++) {
        int top=h?111:0, bottom=h?192:111;
        unsigned a=h?0x6f19:0x5d67, b=h?0x38a2:0x373f;
        GX(0x20)=a; vertex(WEST,top,3600); vertex(EAST,top,3600);
        GX(0x20)=b; vertex(WEST,bottom,3600);
        GX(0x20)=a; vertex(EAST,top,3600);
        GX(0x20)=b; vertex(EAST,bottom,3600); vertex(WEST,bottom,3600);
    }
    for (int i=0; i<32; i++)
        tri(RGB(31,29,20),3200,193,57,193+sine[i]*27/128,57+sine[(i+8)&31]*27/128,
            193+sine[(i+1)&31]*27/128,57+sine[(i+9)&31]*27/128);
    for (int i=0; i<6; i++) {
        int x0 = i*49, peak=61+((i*23)%39), depth=2700-i*180;
        tri(RGB(13,13,23),depth,x0-50,111,x0,peak,x0+55,111);
        tri(RGB(22,16,24),depth-30,x0+8,111,x0,peak,x0+55,111);
        tri(RGB(31,26,26),depth-60,x0-10,peak+(111-peak)/5,x0,peak,x0+12,peak+(111-peak)/4);
    }
    tri(RGB(4,7,15),1100,0,68,83,115,0,123);
    tri(RGB(5,8,16),1000,256,74,177,113,256,119);
    for (int i=0; i<14; i++) {
        int u=(i*29)%69;
        int pos=(i&1)?256-u:u;
        int v=81+u*2/5;
        tri(RGB(3,6,13),800,pos-5,v+5,pos,v-15+i,pos+5,v+5);
        strip(RGB(24,24,27),600,10+((i*47)%214),119+(i*17)%69,7+(i&7)*2,1);
    }
    tri(RGB(5,8,17),400,77,153,130,146,177,153);
    tri(RGB(5,8,17),400,77,153,130,160,177,153);
#ifdef HORIZON
    landscape();
#endif
    crystal(x,y,phase);
    GX(0x41)=0;
#if defined HORIZON || defined LETTERS
    overlay();
#endif
    GX(0x50)=0;
}

static void rect(int x, int y, int w, int h, u16 color) {
    for (int j=y; j<y+h; j++) for (int i=x; i<x+w; i++) LCD[j*256+i]=color;
}

// Original 3 by 5 bitmap lettering, one row per three bits.
static void text(int x, int y, const char *s, int size, u16 color) {
    static const u16 glyph[26]={025755,065656,034443,065556,074647,074644,034553,055755,
        072227,011152,055655,044447,057755,057775,025552,065644,025573,065655,034217,
        072222,055557,055552,055775,055255,055222,071247};
    for (; *s; s++,x+=size*4) {
        if (*s==' ') continue;
        unsigned bits=glyph[*s-'A'];
        for (int i=0; i<15; i++) if ((bits>>(14-i))&1)
            rect(x+i%3*size,y+i/3*size,size,size,color);
    }
}

static inline void init(void) {
    IO16(0x304)=0x820f;
    REG(u8,0x04000242)=0x84;
    IO32(0x000)=0x10108; // engine A, 3D BG0
    IO32(0x1000)=0x10405; // engine B, direct color bitmap
    IO16(0x100c)=0x4084;
    IO16(0x1020)=IO16(0x1026)=256;
    IO16(0x1022)=IO16(0x1024)=0;
    IO32(0x1028)=IO32(0x102c)=0;
    IO32(0x600)=1u<<29;
    IO16(0x60)=0;
    IO32(0x350)=31<<16;
    IO16(0x354)=0x7fff;
    GX(0x60)=0xbfff0000;
    GX(0x10)=0; GX(0x15)=0;
    GX(0x10)=2; GX(0x15)=0;
}

#ifdef HORIZON
#include "horizon.c"
#elif defined ROAD
#include "road.c"
#elif defined ISLE
#include "isle.c"
#elif defined STUDIO
#include "studio.c"
#elif defined LETTERS
#include "letters.c"
#else
static void chart(void) {
    u16 bg=RGB(1,3,7), white=RGB(29,30,31), teal=RGB(11,30,26);
    rect(0,0,256,192,bg);
    text(14,13,"PRISM RIDGE",4,white);
    text(14,45,"TWINLEAF DS",2,teal);
    for (int i=0; i<3; i++) {
        int x=14+78*i;
        for (int j=0; j<70; j++) {
            if (i==0) rect(x+j,70,1,42,(j&1)?white:bg);
            if (i==1) for (int k=0;k<42;k++) LCD[(70+k)*256+x+j]=((j^k)&1)?white:bg;
            if (i==2) rect(x+j,70,1,42,RGB(j*31/69,j*31/69,j*31/69));
        }
    }
    text(14,126,"PIXELS",1,white);
    text(92,126,"CHECKER",1,white);
    text(170,126,"LUMA",1,white);
    text(14,151,"X SPIN    A RESET",2,white);
    text(14,172,"DPAD MOVE",2,teal);
}

void start(void) {
    init();
    chart();
    int x=128,y=86,spin=0;
    unsigned frame=8, last=0;
    for (;;) {
        while (IO16(6)>=192) {}
        while (IO16(6)<192) {}
        unsigned keys=((~IO16(0x130))&1023)|((PEN>>20)<<10);
        if ((keys & ~last) & 1024) spin^=1;
        x+=!!(keys&16)-!!(keys&32);
        y+=!!(keys&128)-!!(keys&64);
        if (x<46) x=46;
        if (x>210) x=210;
        if (y<58) y=58;
        if (y>135) y=135;
        if (keys&1) { frame=8; spin=0; x=128; y=86; }
        if (spin) frame++;
        rect(221,14,20,20,keys?RGB(31,23,8):RGB(4,9,15));
        scene(x,y,frame>>2);
        last=keys;
    }
}
#endif
