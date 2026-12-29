// Prism Studio. A room with coarse textures, for sharper textures and for light.
// prism.c has the basics. All art comes from studio_art.py.
#include "shapes.h"

#define HUD ((volatile u16 *)0x06000000)
#define FX FIX
#define ST(texels) ((texels) * 16)
typedef short s16;

__asm__(".section .rodata\n.balign 4\n.global art\nart: .incbin \"" ART "\"\n.balign 4\n.text\n");
extern const u8 art[];

enum { EYE0, EYE1, EYE2, EYE3, SIGN, DOTS, TREE, SKY, SHEET, STONES, RUG, GLOW, GLASS, LABEL, FILM, LAMP, COUNT };
enum { REPEAT = 3 << 16, MIRROR = 15 << 16 };
typedef struct { unsigned param, data; u16 size, aux; unsigned pal; u16 colors, unused; } Texture;
#define TEXTURES ((const Texture *)(art + 4))

// ---- textures ----

static unsigned params[COUNT], palettes[COUNT], film_at;

static void copy(unsigned to, const u8 *from, int bytes) {
    volatile u16 *out = (volatile u16 *)to;
    const u16 *in = (const u16 *)from;
    for (int i=0; i<bytes/2; i++) out[i] = in[i];
}

// Select moves every texture and palette. The picture must not change.
static void upload(unsigned at, unsigned pal) {
    REG(u8,0x04000240) = REG(u8,0x04000241) = REG(u8,0x04000244) = 0x80;
    for (int i=0; i<COUNT; i++) {
        const Texture *t = TEXTURES + i;
        copy(0x06800000+at, art+t->data, t->size);
        // Compressed textures keep their palette words at half the address in the next slot.
        copy(0x06820000+at/2, art+t->data+t->size, t->aux);
        copy(0x06880000+pal, art+t->pal, t->colors*2);
        if (i==FILM) film_at = 0x06800000+at;
        params[i] = t->param | at>>3;
        palettes[i] = pal >> (((t->param>>26)&7)==2 ? 3 : 4);
        at += (t->size+15) & ~15;
        pal += (t->colors*2+15) & ~15;
    }
    REG(u8,0x04000240) = 0x83;
    REG(u8,0x04000241) = 0x8b;
    REG(u8,0x04000244) = 0x83;
}

// Rings that run outwards. Every step is a texture that was never there before, for a long time.
static void film(unsigned step) {
    static u16 line[8*32];
    for (int y=0; y<32; y++) for (int x=0; x<32; x+=4) {
        unsigned word = 0;
        for (int i=0; i<4; i++) {
            int dx = 2*(x+i)-31-sine[(step>>3)&31]/8, dy = 2*y-31;
            word |= (((dx*dx+dy*dy)/96 - step + ((x+i)*step>>7)) & 15) << 4*i;
        }
        line[y*8+x/4] = word;
    }
    while (IO16(6)<192) {}
    REG(u8,0x04000240) = 0x80;
    copy(film_at, (const u8 *)line, sizeof(line));
    REG(u8,0x04000240) = 0x83;
}

static void bind(int texture, unsigned wrap) {
    GX(0x2a) = params[texture] | wrap;
    GX(0x2b) = palettes[texture];
}

static void point(int x, int y, int z, int s, int t) {
    GX(0x22) = (u16)s | (unsigned)(u16)t<<16;
    at(x,y,z);
}

static void shade(int level) { GX(0x20) = (RGB(level,level,level))&32767; }

// The DS latches polygon attributes when a list begins.
static void quads(int id, int alpha) {
    GX(0x29) = id<<24 | alpha<<16 | 3<<6; // modulate, both sides
    GX(0x40) = 1;
}

// An upright picture, by its middle and half of its size.
static void picture(int x, int y, int z, int w, int h, int s, int t) {
    point(x-w,y+h,z, 0,0); point(x-w,y-h,z, 0,ST(t));
    point(x+w,y-h,z, ST(s),ST(t)); point(x+w,y+h,z, ST(s),0);
}

// All of it shows one single spot of the texture.
static void plate(int x, int y, int z, int s, int t) {
    const int half = FX(.1);
    point(x-half,y+half,z, ST(s),ST(t)); point(x-half,y-half,z, ST(s),ST(t));
    point(x+half,y-half,z, ST(s),ST(t)); point(x+half,y+half,z, ST(s),ST(t));
}

// ---- the room ----

#define LEFT  FX(-3.6)
#define RIGHT FX(3.6)
#define FLOOR FX(-1.5)
#define ROOF  FX(2.4)
#define BACK  FX(-6)
#define FRONT FX(0.4)

static void plain(int color) { GX(0x2a) = 0; GX(0x20) = color&32767; }

static void room(void) {
    // Plain walls, darker towards the floor. The right side is open.
    plain(RGB(27,25,21)); at(LEFT,ROOF,BACK);
    plain(RGB(21,18,16)); at(LEFT,FLOOR,BACK); at(RIGHT,FLOOR,BACK);
    plain(RGB(28,26,22)); at(RIGHT,ROOF,BACK);
    plain(RGB(19,20,23)); at(LEFT,ROOF,FRONT);
    plain(RGB(13,14,17)); at(LEFT,FLOOR,FRONT);
    plain(RGB(18,18,20)); at(LEFT,FLOOR,BACK);
    plain(RGB(24,24,26)); at(LEFT,ROOF,BACK);
    bind(STONES, REPEAT);
    shade(30); point(LEFT,FLOOR,BACK, 0,0); point(RIGHT,FLOOR,BACK, ST(288),0);
    shade(24); point(RIGHT,FLOOR,FRONT, ST(288),ST(256)); point(LEFT,FLOOR,FRONT, 0,ST(256));
    bind(RUG, MIRROR);
    shade(31);
    int y = FLOOR+FX(.015);
    point(FX(-1.1),y,FX(-5.2), 0,0); point(FX(1.1),y,FX(-5.2), ST(64),0);
    point(FX(1.1),y,FX(-3.4), ST(64),ST(64)); point(FX(-1.1),y,FX(-3.4), 0,ST(64));
}

// Every side of the crate shows one quarter of the sheet, up to its very edge.
static void crate(int cx, int cz, int half, int turn) {
    int s = sine[turn&31]*32, c = sine[(turn+8)&31]*32, x[4], z[4];
    for (int i=0; i<4; i++) {
        int a = (i==1||i==2)?half:-half, b = i<2?half:-half;
        x[i] = cx + ((a*c + b*s)>>12); z[i] = cz + ((b*c - a*s)>>12);
    }
    bind(SHEET, 0);
    for (int i=0; i<4; i++) {
        int j = (i+1)&3, u = (i&1)*32, v = (i>>1)*32;
        shade(i==0?30:i==1?22:i==2?14:18);
        point(x[i],FLOOR+2*half,z[i], ST(u),ST(v)); point(x[i],FLOOR,z[i], ST(u),ST(v+32));
        point(x[j],FLOOR,z[j], ST(u+32),ST(v+32)); point(x[j],FLOOR+2*half,z[j], ST(u+32),ST(v));
    }
    shade(31);
    for (int i=0; i<4; i++) point(x[i],FLOOR+2*half,z[i], ST(32+((i==1||i==2)?32:0)),ST(32+(i>1?0:32)));
}

static int light(int level, int color) {
    int out = 0;
    for (int i=0; i<15; i+=5) { int v = (((color>>i)&31)*level)>>5; out |= (v>31?31:v)<<i; }
    return out;
}

// A ball and a column without any texture, for the light.
static void solids(void) {
    const int bx = FX(.35), by = FLOOR+FX(.42), bz = FX(-3.1);
    for (int ring=0; ring<8; ring++) for (int i=0; i<16; i++) for (int k=0; k<4; k++) {
        int a = (i+(k==2||k==3))*2, b = ring+(k==1||k==2);
        int r = sine[b*2], h = sine[(b*2+8)&31];
        if (b==8) r = 0, h = -128;
        int nx = sine[a&31]*r/128, nz = sine[(a+8)&31]*r/128;
        plain(light(20 + (h*10 - nx*6 + nz*6)/128, TEAL));
        at(bx+nx*14, by+h*14, bz+nz*14);
    }
    const int cx = FX(3), cz = FX(-5.3);
    for (int i=0; i<8; i++) {
        int a = i*4, b = a+4;
        plain(light(19 + (sine[(a+18)&31]*8 + sine[(a+10)&31]*6)/128, RGB(28,29,31)));
        at(cx+sine[a&31]*12,ROOF,cz+sine[(a+8)&31]*12); at(cx+sine[a&31]*12,FLOOR,cz+sine[(a+8)&31]*12);
        at(cx+sine[b&31]*12,FLOOR,cz+sine[(b+8)&31]*12); at(cx+sine[b&31]*12,ROOF,cz+sine[(b+8)&31]*12);
    }
}

// Beside the room. Some games let a floor end in the dark, and nobody should see where that is.
static void dark(void) {
    plain(RGB(28,26,22)); at(FX(5.6),FLOOR,FX(-6)); at(FX(7.6),FLOOR,FX(-6));
    plain(0); at(FX(7.6),FLOOR,FX(-4)); at(FX(5.6),FLOOR,FX(-4));
}

static void lens(int flat) {
    static const int matrix[16] = {5120,0,0,0, 0,6827,0,0, 0,0,-4360,-4096, 0,0,-4228,0};
    GX(0x10) = 0;
    if (flat) GX(0x15) = 0;
    else for (int i=0; i<16; i++) GX(0x16) = matrix[i];
    GX(0x10) = 2; GX(0x15) = 0;
}

// In pixels of the LCD. A game would draw the numbers of a score like this.
static void label(int x, int y, int w, int h) {
    static const u8 corner[4] = {0,2,3,1};
    for (int i=0; i<4; i++) {
        int right = corner[i]&1, low = corner[i]>>1;
        GX(0x22) = (right?ST(64):0) | (unsigned)(low?ST(16):0)<<16;
        vertex(x+(right?w:0), y+(low?h:0), -3000);
    }
}

static void studio(int cx, int cy, int cz, unsigned step, int alive, int labels) {
    const int wall = BACK+FX(.04);
    int blink = alive ? (step>>2)%24 : 0, glows = alive ? (step>>2)&7 : 0;
    lens(0);
    GX(0x1c) = -cx; GX(0x1c) = -cy; GX(0x1c) = -cz;
    quads(0,31);
    room();
    solids();
    dark();
    shade(31);
    bind(blink<4 ? blink : blink<8 ? 7-blink : EYE0, 0);
    picture(FX(-2.6),FX(1.2),wall, FX(.65),FX(.65), 32,32);
    bind(SIGN, 0);
    picture(FX(-.85),FX(1.2),wall, FX(.9),FX(.45), 64,32);
    bind(DOTS, 0);
    picture(FX(.9),FX(1.2),wall, FX(.65),FX(.65), 32,32);
    bind(SKY, 0);
    picture(FX(2.05),FX(-.1),wall, FX(.8),FX(.4), 64,32);
    bind(FILM, 0);
    picture(FX(.7),FX(-.3),wall, FX(.5),FX(.5), 32,32);
    GX(0x2a) = params[LAMP];
    GX(0x2b) = palettes[LAMP]+glows;
    picture(FX(2.4),FX(1.4),wall, FX(.3),FX(.3), 16,16);
    crate(FX(1.9),FX(-3.9),FX(.45),3);
    // Many games leave repeat on although the picture is only there once.
    shade(30);
    bind(TREE, REPEAT);
    picture(FX(-1.9),FLOOR+FX(.95),FX(-4.3), FX(.95),FX(.95), 64,64);
    // Figures in games often take plain colors from the corner of a texel. Around this green one there is nothing
    // but holes, and left of the blue one the sheet is red.
    shade(31);
    plate(FX(3.15),FX(-.1),FX(-4.4), 39,3);
    bind(SHEET, 0);
    plate(FX(3.15),FX(-.5),FX(-4.4), 32,8);

    quads(1,31);
    shade(31);
    bind(GLASS, 0);
    picture(FX(-.6),FX(-.2),FX(-5.5), FX(.5),FX(.5), 32,32);
    quads(2,31);
    bind(GLOW, 0);
    picture(FX(2.4),FX(1.4),wall+FX(.03), FX(1),FX(1), 32,32);

    if (labels) {
        // The same flat picture twice, in its own size and enlarged.
        lens(1);
        quads(4,31);
        bind(LABEL, 0);
        label(8,8,64,16);
        label(8,152,128,32);
    }
    GX(0x41) = 0;
    GX(0x50) = 0;
}

// ---- program ----

static const int views[][3] = {{0,FX(.35),0}, {FX(-2.6),FX(1.2),FX(-4.7)}, {FX(-.85),FX(1.2),FX(-4.7)},
    {FX(.9),FX(1.2),FX(-4.7)}, {FX(2.05),FX(-.1),FX(-4.8)}, {FX(.7),FX(-.3),FX(-4.95)}, {FX(-1.9),FX(-.5),FX(-2.5)},
    {FX(1.8),FX(-.95),FX(-2.4)}, {FX(-1.3),FX(-.9),FX(-2.2)}, {FX(-.6),FX(-.2),FX(-4.5)}, {FX(2.4),FX(1.2),FX(-4)}, {FX(6.6),FX(-.8),FX(-2.4)}};
static const char *const names[] = {"ROOM","EYE","SIGN","DOTS","SKY","FILM","TREE","SHEET","FLOOR","GLASS","LAMP","DARK"};
#define VIEWS (sizeof(names)/sizeof(*names))

static void caption(int view, int moved) {
    fill(HUD,160,176,96,10,0);
    say(HUD,160,176,names[view],2,INK);
    fill(LCD,170,96,76,10,INK);
    say(LCD,170,96,names[view],2,GOLD);
    fill(LCD,170,132,76,10,INK);
    say(LCD,170,132,moved?"PLACE 2":"PLACE 1",2,GOLD);
}

void start(void) {
    init();
    REG(u8,0x04000243) = 0x81; // bank D: caption
    IO32(0) = 0x1090d;         // 3D under a direct color bitmap
    IO16(0x08) = 1;
    IO16(0x0e) = 0x4084;
    IO16(0x30) = IO16(0x36) = 256; IO16(0x32) = IO16(0x34) = 0;
    IO32(0x38) = IO32(0x3c) = 0;
    IO16(0x60) = 9;            // textures and blending
    IO32(0x350) = 20 | 25<<5 | 30<<10 | 31<<16 | 63u<<24;
    fill(HUD,0,0,256,192,0);
    fill(LCD,0,0,256,192,INK);
    say(LCD,12,12,"PRISM STUDIO",4,FOAM);
    say(LCD,12,42,"COARSE PICTURES IN A ROOM",2,TEAL);
    say(LCD,12,78,"X FILM ON OFF",2,FOAM);
    say(LCD,12,96,"Y NEXT VIEW",2,FOAM);
    say(LCD,12,114,"B BLINK AND LAMP",2,FOAM);
    say(LCD,12,132,"SELECT MOVE",2,FOAM);
    say(LCD,12,150,"DPAD L R CAMERA",2,FOAM);
    say(LCD,12,168,"A RESET",2,FOAM);
    upload(0,0);
    film(0);
    unsigned step=0, reel=0, last=0;
    int playing=0, alive=0, moved=0, view=0, x=0, y=FX(.35), z=0;
    caption(view,moved);
    for (;;) {
        while (IO16(6)>=192) {}
        while (IO16(6)<192) {}
        unsigned keys = ((~IO16(0x130))&1023)|(((PEN>>20)&3)<<10), down = keys&~last;
        last = keys;
        if (down&1024) playing ^= 1;
        if (down&2) { alive ^= 1; step = 0; }
        if (down&2048) view = view+1==VIEWS ? 0 : view+1;
        if (down&4) { moved ^= 1; upload(moved?0x9000:0, moved?0x2000:0); film(reel); }
        if (down&1) {
            if (moved) upload(0,0);
            playing = alive = moved = view = 0; step = reel = 0; film(0);
        }
        if (down&(1|2048)) { x=views[view][0]; y=views[view][1]; z=views[view][2]; }
        if (down&(1|4|2048)) caption(view,moved);
        x += (!!(keys&16)-!!(keys&32))*40;
        y += (!!(keys&64)-!!(keys&128))*40;
        z += (!!(keys&512)-!!(keys&256))*48;
        if (alive) step++;
        if (playing) film(++reel);
        studio(x,y,z,step,alive,!view);
    }
}
