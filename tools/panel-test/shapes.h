// Drawing helpers that Prism Road and Prism Isle share. prism.c has the basics.
#define INK RGB(1,3,7)
#define FOAM RGB(29,30,31)
#define TEAL RGB(11,30,26)
#define GOLD RGB(31,23,8)
#define ROSE RGB(31,12,14)
#define BLUE RGB(9,17,31)
#define FIX(x) ((int)((x)*4096))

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

// Shades from a at (y0,z0) to b at (y1,z1).
static void quad(int a, int b, int left, int right, int y0, int z0, int y1, int z1) {
    GX(0x20)=a&32767; at(left,y0,z0); at(right,y0,z0);
    GX(0x20)=b&32767; at(left,y1,z1);
    GX(0x20)=a&32767; at(right,y0,z0);
    GX(0x20)=b&32767; at(right,y1,z1); at(left,y1,z1);
}
