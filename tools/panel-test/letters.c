// Prism Letters. Text in three fonts, drawn the way DS games do it, for letters without stairs.
// prism.c has the basics. The fonts come from letters_art.py. They also lie in the files of the ROM, packed as in games,
// where the emulator can find them. The title is only a picture, so it always has to stay as it is.
#include "shapes.h"

#define HUD ((volatile u16 *)0x06000000)

__asm__(".section .rodata\n.balign 4\n.global art\nart: .incbin \"" ART "\"\n.balign 4\n.text\n");
extern const u8 art[];

// ---- fonts ----

typedef struct { const u8 *cells, *widths; int width, height, size, bits; } Font;
static Font thin, soft, shadowed;

static void load(Font *f, int index) {
    const u8 *file = art + ((const unsigned *)art)[index];
    const unsigned *facts = (const unsigned *)(file+16);
    const u8 *cells = file+facts[4];
    f->widths = file+facts[5]+8;
    f->cells = cells+8;
    f->width = cells[0]; f->height = cells[1];
    f->size = cells[2]|cells[3]<<8;
    f->bits = cells[6];
}

// One color for each shade of the font.
static int letter(volatile u16 *page, const Font *f, int x, int y, int code, const u16 *inks) {
    if (code==' ') return x+f->height/3+1;
    const u8 *data = f->cells+(code-32)*f->size;
    for (int j=0,bit=0; j<f->height; j++) for (int i=0; i<f->width; i++) {
        int shade = 0;
        for (int n=0; n<f->bits; n++,bit++) shade = shade*2|(data[bit>>3]>>(7-(bit&7))&1);
        if (shade) page[(y+j)*256+x+i] = inks[shade-1];
    }
    return x+f->widths[(code-32)*3+2];
}

static int print(volatile u16 *page, const Font *f, int x, int y, const char *s, const u16 *inks) {
    while (*s) x = letter(page,f,x,y,*s++,inks);
    return x;
}

static int length(const Font *f, const char *s) {
    int width = 0;
    for (; *s; s++) width += *s==' '?f->height/3+1:f->widths[(*s-32)*3+2];
    return width;
}

// The two soft edges between a paper and the ink.
static void soften(u16 *inks, int ink, int paper) {
    for (int step=1; step<4; step++) {
        int color = 0x8000;
        for (int shift=0; shift<15; shift+=5)
            color |= ((paper>>shift&31)*(3-step)+(ink>>shift&31)*step+1)/3<<shift;
        inks[step-1] = color;
    }
}

// ---- upper LCD: a text in a box that the landscape shines through ----

#define PAPER RGB(30,31,31)
static const char *const talk[] = {"These letters come from\nthe file of this game.",
    "A quick brown fox jumps\nover the lazy dog!", "Pack my box with a dozen\njugs: 0, 12, 345 or 6789?"};
#define TALKS 3
static int talked;

static void overlay(void) {
    GX(0x29) = 1u<<24|27<<16|3<<6;
    GX(0x40) = 0;
    strip(PAPER,-3500,10,122,236,62);
    strip(TEAL,-3600,10,120,236,2);
    strip(TEAL,-3600,10,184,236,2);
    GX(0x29) = 31<<16|3<<6;
    GX(0x40) = 0;
    strip(TEAL,-3700,18,108,70,15);
}

static void box(void) {
    static const u16 name[2] = {RGB(31,31,31),RGB(3,12,11)};
    fill(HUD,0,104,256,88,0);
    print(HUD,&shadowed,24,111,"Twinleaf",name);
    talked = 0;
}

// Letter after letter, as in most games.
static void type(int text) {
    static int x, y;
    static u16 inks[3];
    if (!talked) { x = 20; y = 130; soften(inks,RGB(2,3,6),PAPER); }
    int code = talk[text][talked];
    if (!code) return;
    talked++;
    if (code=='\n') { x = 20; y += 24; }
    else x = letter(HUD,&soft,x,y,code,inks);
}

// ---- lower LCD: a page with all fonts ----

static const char *const buttons[4] = {"Next text","Play","Light","Reset"};

static void number(unsigned value) {
    static const u16 gold[1] = {GOLD};
    char digits[6];
    digits[5] = 0;
    for (int i=4; i>=0; i--) { digits[i] = '0'+value%10; value /= 10; }
    fill(LCD,208,133,42,9,INK);
    print(LCD,&thin,208,133,digits,gold);
}

static void lines(void) {
    static const u16 white[1] = {FOAM}, gold[1] = {GOLD}, shaded[2] = {RGB(31,30,24),RGB(9,3,4)};
    u16 inks[3];
    fill(LCD,0,0,256,192,INK);
    say(LCD,12,8,"PRISM LETTERS",4,TEAL);
    fill(LCD,8,34,240,22,RGB(31,30,25));
    soften(inks,RGB(5,8,20),RGB(31,30,25));
    print(LCD,&soft,14,37,"Soft edges on paper",inks);
    soften(inks,RGB(31,25,12),INK);
    print(LCD,&soft,14,58,"The same on dark",inks);
    // Every line of the paper has another color.
    for (int y=0; y<50; y++) fill(LCD,8,79+y,240,1,RGB(4+y/4,9+y/6,14+y/5));
    print(LCD,&thin,14,84,"Thin letters have one color and no edges.",white);
    print(LCD,&thin,14,96,"ABCDEFGHIJKLMNOPQRSTUVWXYZ",white);
    print(LCD,&thin,14,108,"Is it l, I or 1? O or 0? Yes & no - maybe!",white);
    print(LCD,&shadowed,14,118,"A shadow lies to the lower right",shaded);
    print(LCD,&thin,14,133,"This number runs while you play:",white);
    for (int i=0; i<4; i++) {
        fill(LCD,8+61*i,150,57,32,TEAL);
        fill(LCD,9+61*i,151,55,30,RGB(3,9,14));
        print(LCD,&thin,8+61*i+(58-length(&thin,buttons[i]))/2,162,buttons[i],gold);
    }
    number(0);
}

// ---- program ----

void start(void) {
    init();
    load(&thin,0); load(&soft,1); load(&shadowed,2);
    REG(u8,0x04000243) = 0x81; // bank D: the text
    IO32(0) = 0x1090d;         // 3D under a direct color bitmap
    IO16(0x08) = 1;
    IO16(0x0e) = 0x4084;
    IO16(0x30) = IO16(0x36) = 256; IO16(0x32) = IO16(0x34) = 0;
    IO32(0x38) = IO32(0x3c) = 0;
    IO16(0x60) = 8;            // blending
    fill(HUD,0,0,256,192,0);
    lines();
    box();
    static const u16 lights[3] = {0,2<<14|7,1<<14|7};
    unsigned phase=8, count=0, frame=0, last=0, touched=0;
    int text=0, playing=0, light=0;
    for (;;) {
        while (IO16(6)>=192) {}
        while (IO16(6)<192) {}
        unsigned pen = PEN, keys = ((~IO16(0x130))&1023)|((pen>>20)&3)<<10, down = keys&~last;
        last = keys;
        // The four buttons repeat Y, X, B and A for the stylus.
        int px=pen&255, py=(pen>>8)&255;
        if ((pen&0x10000) && !touched && py>=150 && py<182)
            for (int i=0; i<4; i++) if (px>=8+61*i && px<65+61*i) down |= i==0?2048:i==1?1024:i==2?2:1;
        touched = pen&0x10000;
        if (down&1024) playing ^= 1;
        if (down&2) light = light==2?0:light+1;
        if (down&1) { playing = light = text = 0; phase = 8; count = 0; number(0); }
        if (down&2048) text = text+1==TALKS?0:text+1;
        if (down&(1|2048)) box();
        IO16(0x6c) = IO16(0x106c) = lights[light];
        if (playing) { phase++; number(++count); }
        if (++frame&1) type(text);
        scene(128,76,phase>>2);
    }
}
