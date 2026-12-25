// Prism Gallery. A textured room and proportional text for checking HD packs.
// ARM7 is shared with Panel Test. All art comes from gallery_art.py. No SDK
// data, firmware or commercial assets.
typedef unsigned short u16;
typedef unsigned char u8;
typedef short s16;
#define REG(type, address) (*(volatile type *)(address))
#define IO16(offset) REG(u16, 0x04000000 + (offset))
#define IO32(offset) REG(unsigned, 0x04000000 + (offset))
#define GX(cmd) IO32(0x400 + 4 * (cmd))
#define PEN REG(unsigned, 0x02300000)
#define RGB(r,g,b) ((r) | ((g)<<5) | ((b)<<10))
#define FX(value) ((int)((value) * 4096))
#define ST(texels) ((texels) * 16)

__asm__(".section .rodata\n.balign 4\n.global art\nart: .incbin \"" ART "\"\n.balign 4\n.text\n");
extern const u8 art[];

enum { BRICK, PLANKS, CRATE, BANNER, FERN, GLASS, HALO, PAINTING, TAPESTRY, PLAQUE, COUNT };
enum { REPEAT = 3 << 16, MIRROR = 15 << 16 };
typedef struct { unsigned param, data; u16 size, aux; unsigned pal; u16 colors, unused; } Texture;
typedef struct { u16 width, row[9]; } Glyph;
#define TEXTURES ((const Texture *)(art + 4))
#define SINE ((const s16 *)(art + 4 + 20 * COUNT))
#define FONT ((const Glyph *)(art + 4 + 20 * COUNT + 512))

// ---- textures ----

static unsigned params[COUNT], palettes[COUNT];

static void copy(unsigned to, const u8 *from, int bytes) {
    volatile u16 *out = (volatile u16 *)to;
    const u16 *in = (const u16 *)from;
    for (int i=0; i<bytes/2; i++) out[i] = in[i];
}

// Select moves every texture and palette. A pack must follow the art, not the address.
static void upload(unsigned at, unsigned pal) {
    REG(u8,0x04000240) = REG(u8,0x04000241) = REG(u8,0x04000244) = 0x80;
    for (int i=0; i<COUNT; i++) {
        const Texture *t = TEXTURES + i;
        copy(0x06800000+at, art+t->data, t->size);
        // Compressed textures keep their palette words at half the address in the next slot.
        copy(0x06820000+at/2, art+t->data+t->size, t->aux);
        copy(0x06880000+pal, art+t->pal, t->colors*2);
        params[i] = t->param | at>>3;
        palettes[i] = pal >> (((t->param>>26)&7)==2 ? 3 : 4);
        at += (t->size+15) & ~15;
        pal += (t->colors*2+15) & ~15;
    }
    REG(u8,0x04000240) = 0x83;
    REG(u8,0x04000241) = 0x8b;
    REG(u8,0x04000244) = 0x83;
}

static void bind(int texture, unsigned wrap) {
    GX(0x2a) = params[texture] | wrap;
    GX(0x2b) = palettes[texture];
}

static void point(int x, int y, int z, int s, int t) {
    GX(0x22) = (u16)s | (unsigned)(u16)t<<16;
    GX(0x23) = (u16)x | (unsigned)(u16)y<<16;
    GX(0x23) = (u16)z;
}

static void shade(int level) { GX(0x20) = RGB(level,level,level); }

// The DS latches polygon attributes when a list begins.
static void quads(int id, int alpha) {
    GX(0x29) = id<<24 | alpha<<16 | 3<<6; // modulate, both sides
    GX(0x40) = 1;
}

// An upright picture, clamped at its edges.
static void picture(int x, int y, int z, int w, int h, int s, int t) {
    point(x-w/2, y+h/2, z, 0, 0);
    point(x-w/2, y-h/2, z, 0, ST(t));
    point(x+w/2, y-h/2, z, ST(s), ST(t));
    point(x+w/2, y+h/2, z, ST(s), 0);
}

// ---- the room ----

#define WALL  FX(3.2)
#define FLOOR FX(-1.5)
#define ROOF  FX(2.1)
#define BACK  FX(-5.2)
#define FRONT FX(0.4)

static void room(void) {
    bind(BRICK, REPEAT);
    shade(31);
    point(-WALL,ROOF,BACK, 0,0);
    point(-WALL,FLOOR,BACK, 0,ST(72));
    point(WALL,FLOOR,BACK, ST(128),ST(72));
    point(WALL,ROOF,BACK, ST(128),0);
    for (int side=-1; side<2; side+=2) {
        shade(20); point(side*WALL,ROOF,BACK, 0,0); point(side*WALL,FLOOR,BACK, 0,ST(72));
        shade(9);  point(side*WALL,FLOOR,FRONT, ST(112),ST(72)); point(side*WALL,ROOF,FRONT, ST(112),0);
    }
    bind(PLANKS, MIRROR);
    for (int top=0; top<2; top++) {
        int y = top ? ROOF : FLOOR;
        shade(top?8:28);
        point(-WALL,y,BACK, 0,0); point(WALL,y,BACK, ST(128),0);
        shade(top?4:18);
        point(WALL,y,FRONT, ST(128),ST(112)); point(-WALL,y,FRONT, 0,ST(112));
    }
}

static void box(unsigned angle) {
    static const s16 corner[4][2] = {{-1,1},{1,1},{1,-1},{-1,-1}};
    int half = FX(0.6), cx = FX(1.75), cz = FX(-3.7), cy = FLOOR+half;
    int s = SINE[angle&255], c = SINE[(angle+64)&255];
    int x[4], z[4];
    for (int i=0; i<4; i++) {
        x[i] = cx + (((corner[i][0]*c + corner[i][1]*s) * half) >> 12);
        z[i] = cz + (((corner[i][1]*c - corner[i][0]*s) * half) >> 12);
    }
    bind(CRATE, 0);
    for (int i=0; i<4; i++) {
        int j = (i+1)&3;
        // Face i points along the turned axis. Light arrives from the upper left.
        int nx = SINE[(angle+64*i+128)&255], nz = SINE[(angle+64*i+64)&255];
        shade(20 + ((nx*5 + nz*6) >> 12));
        point(x[i],cy+half,z[i], 0,0);
        point(x[i],cy-half,z[i], 0,ST(64));
        point(x[j],cy-half,z[j], ST(64),ST(64));
        point(x[j],cy+half,z[j], ST(64),0);
    }
    shade(31);
    for (int i=0; i<4; i++) point(x[i],cy+half,z[i], (i==1||i==2)?ST(64):0, i>1?ST(64):0);
}

static void scene(int cx, int cy, int cz, unsigned angle, int colors) {
    GX(0x15) = 0;
    GX(0x1c) = -cx; GX(0x1c) = -cy; GX(0x1c) = -cz;
    quads(0,31);
    room();
    shade(31);
    int wall = BACK+FX(0.05);
    bind(PAINTING, 0);
    picture(0,FX(0.55),wall, FX(2.3),FX(2.3), 64,64);
    // The three palettes sit side by side. Only the base address changes.
    GX(0x2a) = params[BANNER];
    GX(0x2b) = palettes[BANNER]+colors;
    picture(FX(-2.25),FX(0.5),wall, FX(1.05),FX(2.1), 32,64);
    bind(TAPESTRY, 0);
    picture(FX(2.2),FX(0.5),wall, FX(1.7),FX(1.7), 64,64);
    bind(PLAQUE, 0);
    picture(0,FX(-0.94),wall, FX(2.1),FX(0.525), 64,16);
    box(angle);
    shade(30);
    bind(FERN, 0);
    picture(FX(-2.3),FX(-0.7),FX(-4.0), FX(1.6),FX(1.6), 64,64);

    // Translucent art last. The untextured shadow checks the plain polygon path.
    quads(3,11);
    GX(0x2a) = 0;
    GX(0x20) = 0;
    int y = FLOOR+FX(0.02);
    point(FX(0.8),y,FX(-4.6),0,0); point(FX(0.8),y,FX(-2.8),0,0);
    point(FX(2.6),y,FX(-2.8),0,0); point(FX(2.6),y,FX(-4.6),0,0);
    quads(1,31);
    shade(31);
    bind(GLASS, 0);
    picture(FX(-1.02),FX(-1.06),FX(-3.4), FX(0.88),FX(0.88), 32,32);
    quads(2,31);
    bind(HALO, 0);
    picture(FX(1.2),FX(1.5),FX(-4.8), FX(2.2),FX(2.2), 32,32);
    GX(0x41) = 0;
    GX(0x50) = 0;
}

// ---- text ----

#define UPPER ((volatile u16 *)0x06000000)
#define LOWER ((volatile u16 *)0x06200000)
enum { PLAIN = 1, TINTED, PANEL, EDGE, BUTTON };

static void dot(volatile u16 *canvas, int x, int y, int color) {
    volatile u16 *p = canvas + ((y>>3)*32 + (x>>3))*16 + (y&7)*2 + ((x&7)>>2);
    int shift = (x&3)*4;
    *p = (*p & ~(15<<shift)) | color<<shift;
}

static void fill(volatile u16 *canvas, int x, int y, int w, int h, int color) {
    for (int j=y; j<y+h; j++) for (int i=x; i<x+w; i++) dot(canvas,i,j,color);
}

static int letter(volatile u16 *canvas, int x, int y, int code, int color) {
    const Glyph *g = FONT + code - 32;
    for (int j=0; j<9; j++) for (int i=0; i<g->width; i++)
        if ((g->row[j]>>i) & 1) dot(canvas,x+i,y+j,color);
    return x + g->width + 1;
}

static int print(volatile u16 *canvas, int x, int y, const char *s, int color) {
    while (*s) x = letter(canvas,x,y,*s++,color);
    return x;
}

// Proportional spacing with word wrap, the way DS dialogue boxes usually work.
static void paragraph(int left, int y, int right, const char *s, int color) {
    int x = left;
    while (*s) {
        const char *end = s;
        int width = 0;
        while (*end && *end!=' ') width += FONT[*end++-32].width+1;
        if (x>left && x+width-1>right) { x=left; y+=12; }
        while (s<end) x = letter(LOWER,x,y,*s++,color);
        if (*s==' ') { x+=4; s++; }
    }
}

static const char *const buttons[4] = {"Spin","Palette","Move","Reset"};

static void caption(int colors, int moved) {
    static const char *const names[3] = {"Banner: teal","Banner: crimson","Banner: gold"};
    fill(UPPER,8,6,100,24,0);
    print(UPPER,8,6,"Prism Gallery",PLAIN);
    print(UPPER,8,18,names[colors],PLAIN);
    fill(UPPER,196,6,56,9,0);
    print(UPPER,196,6,moved?"VRAM two":"VRAM one",PLAIN);
}

static void inks(int colors) {
    static const u16 tint[3] = {RGB(6,28,26),RGB(31,17,18),RGB(31,25,9)};
    REG(u16,0x05000400+2*TINTED) = tint[colors];
}

static void page(void) {
    print(LOWER,12,8,"Gallery Sans",TINTED);
    fill(LOWER,8,22,240,46,EDGE);
    fill(LOWER,9,23,238,44,PANEL);
    paragraph(16,28,240,"The quick brown fox jumps over the lazy dog, then "
        "judges five boxing wizards. Pack my box with a dozen jugs!",PLAIN);
    print(LOWER,12,76,"ABCDEFGHIJKLMNOPQRSTUVWXYZ",PLAIN);
    print(LOWER,12,90,"0123456789  don't: stop, go - why?",PLAIN);
    print(LOWER,12,108,"This ink follows the palette",TINTED);
    print(LOWER,12,122,"Salt & pepper, pens & paper",PLAIN);
    for (int i=0; i<4; i++) {
        fill(LOWER,8+61*i,146,57,28,EDGE);
        fill(LOWER,9+61*i,147,55,26,BUTTON);
        int width=0;
        for (const char *s=buttons[i]; *s; s++) width += FONT[*s-32].width+1;
        print(LOWER,8+61*i+(58-width)/2,156,buttons[i],PLAIN);
    }
}

static void init(void) {
    IO16(0x304) = 0x820f;
    REG(u8,0x04000242) = 0x84; // C, engine B background
    REG(u8,0x04000243) = 0x81; // D, engine A background
    for (int i=0; i<0x8000; i++) UPPER[i] = LOWER[i] = 0;
    for (int i=0; i<768; i++) {
        UPPER[0x7000+i] = LOWER[0x7000+i] = i;
        LOWER[0x7400+i] = 0x1000 | (i>>5);
    }
    // A dithered gradient behind the lower text. Solid and checkered rows alternate.
    for (int row=0; row<24; row++) for (int y=0; y<8; y++) {
        int a = 1+row/2, b = a+(row&1);
        unsigned line = (y&1) ? a|b<<4|a<<8|b<<12 : b|a<<4|b<<8|a<<12;
        LOWER[0x4000+row*16+y*2] = LOWER[0x4000+row*16+y*2+1] = line;
    }
    for (int i=0; i<13; i++) REG(u16,0x05000422+2*i) = RGB(2+i/3,4+i/2,9+i*3/4);
    REG(u16,0x05000000+2*PLAIN) = REG(u16,0x05000400+2*PLAIN) = RGB(30,31,31);
    REG(u16,0x05000400+2*PANEL) = RGB(4,8,16);
    REG(u16,0x05000400+2*EDGE) = RGB(13,22,27);
    REG(u16,0x05000400+2*BUTTON) = RGB(7,14,23);
    IO32(0x000) = 0x10308; // 3D on BG0, caption on BG1
    IO16(0x008) = 1;
    IO16(0x00a) = 28<<8;
    IO32(0x1000) = 0x10300; // text on BG0, gradient on BG1
    IO16(0x1008) = 28<<8;
    IO16(0x100a) = 1 | 2<<2 | 29<<8;
    IO32(0x600) = 1u<<29;
    IO16(0x60) = 9; // textures and blending
    IO32(0x350) = 31<<16 | 63u<<24;
    IO16(0x354) = 0x7fff;
    GX(0x60) = 0xbfff0000;
    static const int lens[16] = {5120,0,0,0, 0,6827,0,0, 0,0,-4360,-4096, 0,0,-4228,0};
    GX(0x10) = 0;
    for (int i=0; i<16; i++) GX(0x16) = lens[i];
    GX(0x10) = 2;
}

static int clamp(int value, int low, int high) {
    return value<low ? low : value>high ? high : value;
}

void start(void) {
    init();
    upload(0,0);
    page();
    inks(0);
    caption(0,0);
    int x=0, y=FX(0.35), z=0, spin=0, colors=0, moved=0;
    unsigned angle=20<<2, last=0, touched=0;
    for (;;) {
        while (IO16(6)>=192) {}
        while (IO16(6)<192) {}
        unsigned pen = PEN;
        unsigned keys = ((~IO16(0x130))&1023) | ((pen>>20)&3)<<10;
        unsigned down = keys & ~last;
        last = keys;
        // The four lower buttons repeat X, Y, Select and A for the stylus.
        int px=pen&255, py=(pen>>8)&255;
        if ((pen&0x10000) && !touched && py>=146 && py<174)
            for (int i=0; i<4; i++) if (px>=8+61*i && px<65+61*i) down |= i==0?1024:i==1?2048:i==2?4:1;
        touched = pen&0x10000;
        if (down&1024) spin ^= 1;
        if (down&2048) { colors = colors==2 ? 0 : colors+1; inks(colors); }
        if (down&4) { moved ^= 1; upload(moved?0x9000:0, moved?0x2000:0); }
        if (down&1) {
            if (moved) upload(0,0);
            x=z=spin=colors=moved=0; y=FX(0.35); angle=20<<2; inks(0);
        }
        if (down&(2048|4|1)) caption(colors,moved);
        x = clamp(x + (!!(keys&16)-!!(keys&32))*48, FX(-1.6), FX(1.6));
        y = clamp(y + (!!(keys&64)-!!(keys&128))*48, FX(-0.8), FX(1.4));
        z = clamp(z + (!!(keys&512)-!!(keys&256))*64, FX(-2.6), FX(0.2));
        if (spin) angle++;
        scene(x,y,z,angle>>2,colors);
    }
}
