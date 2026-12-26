// Original direct-boot melonDS test. ARM7 reads the stylus and ARM9 drives the LCDs.
typedef unsigned short u16;
typedef unsigned char u8;
#define REG(type, addr) (*(volatile type *)(addr))
#define IO16(offset) REG(u16, 0x04000000 + (offset))
#define PEN REG(unsigned, 0x02300000)

#ifdef ARM7
static unsigned transfer(unsigned value) {
    IO16(0x1c2) = value;
    while (IO16(0x1c0) & 128) {}
    return IO16(0x1c2);
}

static unsigned sample(unsigned command) {
    IO16(0x1c0) = 0x8a01;
    transfer(command);
    unsigned high = transfer(0);
    IO16(0x1c0) = 0x8201;
    unsigned low = transfer(0);
    return ((high << 8) | low) >> 7;
}

#ifdef HORIZON
static void vblank(void);
#endif

void start(void) {
#ifdef HORIZON
    // The DS core services conditional codes at the ARM7 vblank interrupt.
    // Install a BIOS callback and unmask IRQs for this target only.
    REG(unsigned,0x0380fffc)=(unsigned)vblank;
    IO16(0x004)|=8;
    REG(unsigned,0x04000214)=1;
    REG(unsigned,0x04000210)=1;
    REG(unsigned,0x04000208)=1;
    __asm__ volatile("mrs r0, cpsr\n bic r0, r0, #128\n msr cpsr_c, r0" ::: "r0","memory");
#endif
    unsigned stroke = 0, pressed = 0;
    for (;;) {
        unsigned extra = ~IO16(0x136);
        unsigned contact = 0;
        if (extra & 64) {
            unsigned x = sample(0xd0);
            unsigned y = sample(0x90);
            if (!(IO16(0x136) & 64) && x < 256 && y < 192)
                contact = 0x10000 | (y << 8) | x;
        }
        // ARM9 samples once per frame. Preserve short pen-up intervals between samples.
        if (contact && !pressed) stroke++;
        pressed = contact;
        PEN = contact | ((extra & 3) << 20) | (stroke << 24);
#ifdef OFF
        // X switches the DS off: bit 6 in register 0 of the power chip.
        if (extra & 1) {
            IO16(0x1c0) = 0x8802;
            transfer(0);
            IO16(0x1c0) = 0x8002;
            transfer(0x40);
        }
#endif
    }
}
#ifdef HORIZON
static void vblank(void) {
    REG(unsigned,0x04000214)=1;
}
#endif
#else
#define TOP ((volatile u16 *)0x06000000)
#define LOWER ((volatile u16 *)0x06200000)

static void box(volatile u16 *screen, int x, int y, int radius, u16 color) {
    for (int j = y-radius; j <= y+radius; j++)
        for (int i = x-radius; i <= x+radius; i++)
            if ((unsigned)i < 256 && (unsigned)j < 192)
                screen[j*256+i] = color;
}

static void grid(void) {
    for (int i = 0; i < 256*192; i++) LOWER[i] = 0x9d04;
    for (int y=8; y<=184; y+=88)
        for (int x=8; x<=248; x+=120) {
            box(LOWER, x, y, 5, 0xbfe0);
            box(LOWER, x, y, 3, 0x9d04);
        }
}

void start(void) {
    IO16(0x304) = 0x8203;
    REG(u8, 0x04000240) = 0x81;
    REG(u8, 0x04000242) = 0x84;
    for (int offset = 0; offset <= 0x1000; offset += 0x1000) {
        REG(unsigned, 0x04000000 + offset) = 0x10405;
        IO16(offset+0x0c) = 0x4084;
        IO16(offset+0x20) = IO16(offset+0x26) = 256;
        IO16(offset+0x22) = IO16(offset+0x24) = 0;
        REG(unsigned, 0x04000028 + offset) = REG(unsigned, 0x0400002c + offset) = 0;
    }
    for (int i = 0; i < 256*192; i++) TOP[i] = 0xc484;
    grid();
    unsigned lastStroke = 0;
    int x=128, y=96, frame=0, px=-1, py=0;
    for (;;) {
        while (IO16(6) >= 192) {}
        while (IO16(6) < 192) {}
        unsigned pen = PEN;
        unsigned buttons = ((~IO16(0x130)) & 1023) | ((pen >> 20) << 10);
        box(TOP,x,y,6,0xc484);
        x += !!(buttons & 16) - !!(buttons & 32);
        y += !!(buttons & 128) - !!(buttons & 64);
        if (x<6) x=6;
        if (x>249) x=249;
        if (y<26) y=26;
        if (y>175) y=175;
        box(TOP,x,y,6,0x83ff);
        for (int i=0; i<12; i++)
            box(TOP,18+i*20,12,5,buttons & (1<<i) ? 0xffff : 0xa529);
        box(TOP,frame,186,2,0xc484);
        frame = (frame+2)&255;
        box(TOP,frame,186,2,0xffff);
        if (buttons & 2) grid();
        if (pen & 0x10000) {
            int tx=pen&255, ty=(pen>>8)&255;
            if (px<0 || (pen >> 24) != lastStroke) { px=tx; py=ty; }
            lastStroke = pen >> 24;
            while (px!=tx || py!=ty) {
                px += (tx>px)-(tx<px);
                py += (ty>py)-(ty<py);
                box(LOWER,px,py,1,0xffff);
            }
            box(LOWER,tx,ty,1,0xffff);
        } else px=-1;
    }
}
#endif
