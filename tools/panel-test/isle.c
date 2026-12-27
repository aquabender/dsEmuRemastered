// Prism Isle. The 3D world is on the touch LCD and is played with the pen, like in many adventure
// games. The program knows nothing about the emulator, and no number in it makes its view wider.
// It shows everything a wider view has to cope with. README.md lists the inputs.
#include "shapes.h"
#define HUD ((volatile u16 *)0x06000000)  // engine A, in front of the 3D layer
#define PAGE ((volatile u16 *)0x06020000) // engine A, behind it
#define ART ((volatile u16 *)0x06860000)  // bank D: textures, see paint
#define PICTURE 0x1ed00000 // 256x256, only the upper 192 rows are used
#define MASK 0x1dd03000    // 256x64, below the picture
#define HALF FIX(.41421) // tangent of half of a 45 degree view
#define MAPEND 100 // the map covers the lines above
#define SAND RGB(29,25,16)
#define GRASS RGB(9,22,10)

enum { ISLAND, SHORE, SKY, PACK, PAINTED, ROOM, VIEWS };
enum { ALL, BOX, OWN, LISTED, CULLS };
enum { CLEAR, VEIL, DIM, DARK, IRIS, TINT, SPRITES, FILM, NOTE, MAP, STORY, CIRCLE, POCKETS, SHUTTER, EFFECTS };
enum { TREE, GEM, BALL, POST };

typedef struct { int view, cull, effect, both, menu, x, turn, gem; } State;

static int mul(int a, int b) { return (a*b)>>12; }

static void matrix(int command, const int *values, int count) {
    for (int i=0; i<count; i++) GX(command)=values[i];
}

static void lens(void) {
    // Near .2, far 12. The 4:3 ratio is already multiplied into the first number.
    static const int frustum[16]={FIX(1.81066),0,0,0, 0,FIX(2.41421),0,0, 0,0,-FIX(1.0339),-4096, 0,0,-FIX(.40678),0};
    GX(0x10)=0; matrix(0x16,frustum,16);
}

// The camera is 6 units away. It looks down at the island, or straight ahead for things that face it.
static void look(int down, int x) {
    const int side[12]={4096,0,0, 0,4096,0, 0,0,4096, 0,0,-FIX(6)};
    const int above[12]={4096,0,0, 0,FIX(.6),FIX(.8), 0,-FIX(.8),FIX(.6), -x,0,-FIX(6)};
    GX(0x10)=2; matrix(0x17,down?above:side,12);
}

static void flat(void) {
    GX(0x10)=0; GX(0x15)=0; GX(0x10)=2; GX(0x15)=0;
}

// How far the game itself looks to each side, in twelfths of the view's height. Many games have such a
// number inside of an instruction, like this. The app knows it from wide3d.txt, see build.py.
static __attribute__((noinline)) int reach(void) {
    int value;
    asm volatile(".global isle_reach\n isle_reach: mov r0, #16\n mov %0, r0" : "=r"(value) : : "r0");
    return value;
}

// Leaves out what the camera cannot see: not at all, with the box test of the DS, with its own 4:3 numbers,
// or with the same numbers when the app knows them.
static int seen(int cull, int distance, int x, int y, int z, int r, int h) {
    if (cull==BOX) {
        GX(0x40)=0; GX(0x41)=0; // the test takes its attributes from the last list
        GX(0x70)=(u16)(x-r)|((unsigned)(u16)y<<16);
        GX(0x70)=(u16)(z-16)|((unsigned)(u16)(2*r)<<16);
        GX(0x70)=(u16)h|(32u<<16);
        while (IO32(0x600)&1) {}
        int inside=IO32(0x600)&2;
        GX(0x40)=0;
        return inside;
    }
    return cull==ALL || (x<0?-x:x)-r<=mul(distance-z,HALF)*(cull==LISTED?reach():16)/12;
}

static void ball(int color, int x, int y, int z, int r) {
    for (int i=0; i<32; i++)
        face(color,z,x,y,x+((sine[i]*r)>>7),y+((sine[(i+8)&31]*r)>>7),
            x+((sine[(i+1)&31]*r)>>7),y+((sine[(i+9)&31]*r)>>7));
}

static void tree(int x, int y, int z) {
    board(RGB(12,7,5),z,x,y,FIX(.05),FIX(.3));
    face(RGB(4,17,14),z+FIX(.03),x-FIX(.34),y+FIX(.22),x+FIX(.34),y+FIX(.22),x,y+FIX(1.1));
    face(RGB(8,25,17),z+FIX(.06),x-FIX(.34),y+FIX(.22),x-FIX(.02),y+FIX(.22),x,y+FIX(1.1));
}

static void prism(int x, int y, int z, int r, int turn) {
    static const u16 shade[4]={RGB(27,31,31),RGB(6,24,28),RGB(17,17,31),RGB(6,12,24)};
    for (int i=0; i<4; i++) for (int half=0; half<2; half++) {
        int a=(turn+i*8)&31, b=(a+8)&31;
        GX(0x20)=shade[(i+half)&3]&32767;
        at(x+((sine[a]*r)>>7),y,z+((sine[(a+8)&31]*r)>>7));
        at(x+((sine[b]*r)>>7),y,z+((sine[(b+8)&31]*r)>>7));
        at(x,half?y-r*4/3:y+r*4/3,z);
    }
}

// A sprite that always faces the camera. The matrix makes it flat, so the matrix has no perspective.
static void sprite(int color, int x, int y, int z, int r) {
    const int paper[12]={4096,0,0, 0,4096,0, 0,0,0, x,y,z};
    GX(0x10)=2; matrix(0x17,paper,12);
    GX(0x40)=0; ball(color,0,0,0,r);
}

// A flat rectangle with a texture, or without one.
static void sheet(int texture, int left, int top, int right, int bottom, int z) {
    const int s=256*16, t=(texture==MASK?64:192)*16;
    GX(0x2a)=texture;
    GX(0x20)=texture?32767:0;
    GX(0x40)=1;
    GX(0x22)=0; at(left,top,z);
    GX(0x22)=s; at(right,top,z);
    GX(0x22)=s|(t<<16); at(right,bottom,z);
    GX(0x22)=t<<16; at(left,bottom,z);
    GX(0x2a)=0;
}

static const signed char thing[][3]={ // kind, x and z in tenths
    {TREE,-26,-16},{TREE,24,-19},{TREE,8,-34},{TREE,-12,-31},{BALL,0,-26},
    {GEM,-20,0},{GEM,0,-12},{GEM,20,0},{GEM,-12,14},{GEM,12,14},{GEM,-30,-28},{GEM,30,-28},
    // From here on outside of a 4:3 view.
    {GEM,-39,0},{GEM,39,0},{TREE,-46,-14},{TREE,45,-14},{TREE,-34,12},{TREE,32,10},
    {BALL,-49,-28},{BALL,49,-28},{POST,-31,20},{POST,31,20}};
#define THINGS ((int)(sizeof(thing)/sizeof(*thing)))
#define GEM1 5

// Where a thing on the ground is for the camera.
static void place(const State *s, int i, int *x, int *y, int *z) {
    int deep=thing[i][2]*410;
    *x=thing[i][1]*410-s->x; *y=-mul(FIX(.8),deep); *z=mul(FIX(.6),deep);
}

static void isle(const State *s) {
    lens(); look(1,s->x);
    // Every strip crosses both borders of the picture.
    for (int j=0; j<6; j++) {
        GX(0x40)=3;
        for (int i=0; i<9; i++) for (int k=0; k<2; k++) {
            GX(0x20)=((i+j+k)&1?RGB(4,14,25):RGB(5,17,27))&32767;
            at((i-4)*FIX(1.97),FIX(-.1),FIX(3)-(j+k)*FIX(1.6));
        }
    }
    GX(0x40)=0;
    // Sand, plain grass and shaded grass. A DS leaves gaps between thin triangles, so plain grass fills them.
    for (int ring=0; ring<3; ring++) for (int i=0; i<32; i++) {
        int rx=ring?129:143, rz=ring?84:96, y=(ring-2)*FIX(.015), n=(i+1)&31;
        GX(0x20)=(ring==2?RGB(13,26,12):ring?GRASS:SAND)&32767; at(0,y,FIX(-1));
        GX(0x20)=(ring?GRASS:SAND)&32767;
        at(sine[i]*rx,y,FIX(-1)+sine[(i+8)&31]*rz); at(sine[n]*rx,y,FIX(-1)+sine[(n+8)&31]*rz);
    }
    // A pier made of planks and a log in one piece. Each crosses a border.
    GX(0x40)=3;
    for (int i=0; i<17; i++) for (int k=0; k<2; k++) {
        GX(0x20)=(i&1?RGB(20,13,8):RGB(25,17,10))&32767;
        at(FIX(2.2)+i*FIX(.2),FIX(.06),k?FIX(.62):FIX(.98));
    }
    GX(0x40)=1;
    GX(0x20)=RGB(23,14,9)&32767; at(FIX(-6.5),FIX(.05),FIX(.55)); at(FIX(-1.8),FIX(.05),FIX(.55));
    GX(0x20)=RGB(12,7,5)&32767; at(FIX(-1.8),FIX(.05),FIX(.75)); at(FIX(-6.5),FIX(.05),FIX(.75));

    look(0,0);
    GX(0x40)=0;
    for (int i=0; i<THINGS; i++) {
        static const int radius[4]={FIX(.34),FIX(.17),FIX(.36),FIX(.12)}, height[4]={FIX(1.1),FIX(.52),FIX(.72),FIX(1)};
        int x,y,z,kind=thing[i][0];
        place(s,i,&x,&y,&z);
        if (!seen(s->cull,FIX(6),x,y,z,radius[kind],height[kind])) continue;
        if (kind==TREE) tree(x,y,z);
        if (kind==GEM) {
            int color=s->gem==i-GEM1+1?FOAM:i&1?ROSE:RGB(20,12,30), w=radius[GEM];
            face(color,z,x-w,y+FIX(.3),x+w,y+FIX(.3),x,y+FIX(.52));
            face(color&~0x4210,z,x-w,y+FIX(.3),x+w,y+FIX(.3),x,y);
        }
        if (kind==BALL) { ball(INK,x,y+FIX(.36),z,FIX(.36)); ball(FOAM,x,y+FIX(.36),z+8,FIX(.3)); }
        if (kind==POST) {
            board(INK,z,x,y,FIX(.05),FIX(.8));
            board(x<0?GOLD:TEAL,z+8,x,y+FIX(.7),FIX(.12),FIX(.3));
        }
    }
    prism(0,-mul(FIX(.8),FIX(.4))+FIX(.4),mul(FIX(.6),FIX(.4)),FIX(.26),s->turn);
    if (s->effect==SPRITES) for (int i=0; i<4; i++) {
        // The first two stand on the borders of a 4:3 view, the others outside of it.
        static const signed char spot[4][3]={{-27,-12,-49},{27,-12,-49},{-40,3,-60},{40,3,-60}};
        const int x=spot[i][0]*410-s->x, y=spot[i][1]*410, z=spot[i][2]*410;
        sprite(INK,x,y,z,FIX(.36)); sprite(i&1?ROSE:GOLD,x,y,z+FIX(.02),FIX(.3));
    }
}

static void shore(const State *s) {
    if (s->view!=SKY) {
        // Games like to paint the sky as one flat picture that is exactly as wide as the LCD.
        // Depth goes by W, so this one needs a large W to be behind the world.
        static const int behind[16]={FIX(11.9),0,0,0, 0,FIX(11.9),0,0, 0,0,FIX(11.9),0, 0,0,0,FIX(11.9)};
        flat(); GX(0x10)=0; matrix(0x16,behind,16); GX(0x10)=2;
        if (s->view==PAINTED && !s->both) sheet(PICTURE,-4096,4096,4096,-4096,4090);
        else {
            GX(0x40)=1;
            GX(0x20)=RGB(8,15,28)&32767; at(-4096,4096,4090); at(4096,4096,4090);
            GX(0x20)=RGB(30,24,20)&32767; at(4096,-1024,4090); at(-4096,-1024,4090);
        }
    }
    lens(); GX(0x10)=2; GX(0x15)=0;
    GX(0x40)=0;
    quad(RGB(4,14,22),RGB(12,24,28),FIX(-7.9),FIX(7.9),FIX(-.6),FIX(-.3),FIX(-.6),FIX(-7.9));
    ball(RGB(31,29,20),0,FIX(1.75),FIX(-7.5),FIX(.8));
    for (int i=0; i<9; i++) for (int j=0; j<6; j++) {
        static const int row[3]={FIX(1.05),FIX(2.15),FIX(3.35)};
        int x=(j&1?row[j>>1]:-row[j>>1])-s->x/2, z=FIX(-7.8)+i*FIX(.8);
        if (seen(s->cull,0,x,FIX(-.6),z,FIX(.34),FIX(1.1))) tree(x,FIX(-.6),z);
    }
    prism(0,FIX(-.12),FIX(-3),FIX(.3),s->turn);
}

static void pack(const State *s) {
    // A model on a flat page, and a second one with a small viewport of its own.
    lens(); GX(0x10)=2; GX(0x15)=0;
    GX(0x40)=0; prism(0,0,FIX(-4),FIX(.8),s->turn); GX(0x41)=0;
    GX(0x60)=176|(8<<8)|(247u<<16)|(61u<<24);
    lens(); GX(0x10)=2;
    GX(0x40)=0; prism(0,0,FIX(-4),FIX(1),s->turn+4);
}

// Both walls of a room, in 24 triangles each. The second coat has the corners in another order.
static void walls(int color, int order) {
    GX(0x40)=0; GX(0x20)=color&32767;
    for (int i=0; i<48; i++) {
        const int side=i<24?-1:1, k=i%24, near=FIX(-3.4)-(k>>1)*887, far=near-887;
        const int corner[3][2]={{k&1?FIX(2.1):FIX(-1),k&1?far:near},{FIX(-1),far},{FIX(2.1),near}};
        for (int j=0; j<3; j++) {
            const int *c=corner[(j+order)%3];
            at(side*(FIX(1.5)+(c[1]>>5)),c[0],c[1]);
        }
    }
}

// A small room with nothing but black around it. Only the shelf reaches beyond the LCD.
static void room(const State *s) {
    lens(); GX(0x10)=2; GX(0x15)=0;
    GX(0x40)=0;
    quad(RGB(9,6,4),RGB(20,14,9),FIX(-1.5),FIX(1.5),FIX(-1),FIX(-6),FIX(-1),FIX(-3.4));
    board(RGB(16,14,18),FIX(-6),0,FIX(-1),FIX(1.5),FIX(2.4));
    board(RGB(18,11,6),FIX(-4),FIX(2.2),FIX(.4),FIX(.4),FIX(.9));
    board(GOLD,FIX(-3.99),FIX(2.2),FIX(.8),FIX(.36),FIX(.06));
    prism(0,FIX(-.4),FIX(-4.4),FIX(.3),s->turn);
    walls(GOLD,0);
    GX(0x41)=0; GX(0x29)=(31<<16)|(1<<14)|(3<<6); // where the depth is equal
    walls(RGB(8,7,11),1);
    GX(0x41)=0; GX(0x29)=(31<<16)|(3<<6);
}

// Black with a round hole, like at the end of a film. The mask covers the area around the hole and
// four areas the rest. It is not quite in the middle, so it leaves the LCD at one border first.
static void circle(int radius) {
    const int x=4*32, y=2*4096/96, w=radius*32, h=radius*128/3, z=-4000;
    sheet(MASK,x-w,y+h,x+w,y-h,z);
    if (x-w>-4096) sheet(0,-4096,4096,x-w,-4096,z);
    if (x+w<4096) sheet(0,x+w,4096,4096,-4096,z);
    if (y+h<4096) sheet(0,-4096,4096,4096,y+h,z);
    if (y-h>-4096) sheet(0,-4096,y-h,4096,-4096,z);
}

static void submit(const State *s, int view) {
    State now=*s;
    now.view=view;
    IO32(0x350)=view==ISLAND||view==SHORE||view==PAINTED?(31<<16)|(RGB(2,9,18)&32767):0;
    GX(0x60)=0xbfff0000;
    GX(0x29)=(31<<16)|(3<<6); // opaque, two-sided
    if (view==ISLAND) isle(&now);
    else if (view==PACK) pack(&now);
    else if (view==ROOM) room(&now);
    else shore(&now);
    GX(0x41)=0;
    if (s->effect==VEIL) {
        flat();
        GX(0x60)=0xbfff0000;
        GX(0x29)=(16<<16)|(3<<6)|(63u<<24);
        GX(0x40)=1; GX(0x20)=0;
        at(-4096,4096,-4000); at(4096,4096,-4000); at(4096,-4096,-4000); at(-4096,-4096,-4000);
        GX(0x41)=0;
    }
    if (!s->both && (s->effect==STORY || s->effect==CIRCLE)) {
        flat();
        GX(0x60)=0xbfff0000;
        GX(0x29)=(31<<16)|(3<<6);
        if (s->effect==STORY) sheet(PICTURE,-4096,4096,4096,-4096,-4000);
        else circle(130+(s->x>>7));
        GX(0x41)=0;
    }
    GX(0x50)=2; // depth by W, for the next picture
}

static void page(int kind) {
    static int shown;
    if (kind==shown) return;
    shown=kind;
    if (kind==1) {
        for (int y=0; y<192; y++) fill(PAGE,0,y,256,1,RGB(8+y/9,15+y/14,28-y/24));
        for (int i=0; i<9; i++) disc(PAGE,14+i*28,26+(i*37)%52,9+(i*5)%5,RGB(28,29,31));
    } else if (kind==2) {
        fill(PAGE,0,0,256,192,RGB(18,14,10));
        frame(PAGE,8,8,160,176,GOLD); frame(PAGE,174,6,76,58,GOLD);
        say(PAGE,16,16,"BACKPACK",3,FOAM);
        for (int i=0; i<3; i++) frame(PAGE,182,76+i*36,28,28,FOAM);
    } else if (kind==4) {
        fill(PAGE,0,0,256,192,RGB(0,0,0));
    } else {
        fill(PAGE,0,0,256,192,RGB(4,8,15));
        say(PAGE,56,24,"MENU",9,FOAM);
        disc(PAGE,72,124,34,TEAL); fill(PAGE,150,90,68,68,GOLD);
    }
}

// A picture that is different at its two borders, and a mask with a round hole.
static void paint(void) {
    REG(u8,0x04000243)=0x80;
    for (int y=0; y<192; y++) fill(ART,0,y,256,1,RGB(6+y/8,12+y/12,27-y/16));
    disc(ART,176,58,24,RGB(31,29,20));
    for (int i=0; i<5; i++) disc(ART,56+i*18,40+(i*5)%9,9,RGB(28,29,31));
    for (int i=0; i<12; i++) fill(ART,0,24+i*14,22-i/3,14,i&1?ROSE:FOAM);
    for (int i=0; i<9; i++) fill(ART,249-i*7,192-(9-i)*9,7,(9-i)*9,GRASS);
    for (int y=0; y<64; y++) for (int x=0; x<256; x++) {
        const int down=(y-32)*4+2;
        ART[(192+y)*256+x]=(x-128)*(x-128)+down*down<112*112?0:0x8000;
    }
    REG(u8,0x04000243)=0x83;
}

// The torn edge of a map. The few pixels beside it are empty.
static int torn(int y) {
    static const u8 gap[16]={0,1,2,1,0,0,3,4,3,1,0,2,4,2,1,0};
    return gap[(y>>1)&15];
}

static void hud(const State *s) {
    static const char cull[CULLS][4]={"ALL","BOX","OWN","SET"};
    if (s->effect==TINT) { fill(HUD,0,0,256,192,ROSE); return; }
    if (s->effect==POCKETS) {
        fill(HUD,0,0,256,192,GOLD);
        for (int i=0; i<48; i++) disc(HUD,16+(i&7)*32,16+(i>>3)*32,8,FOAM);
        return;
    }
    fill(HUD,0,0,256,192,0);
    if (s->effect==MAP) {
        for (int y=0; y<MAPEND; y++) {
            fill(HUD,torn(y),y,256-torn(y)-torn(y+13),1,INK);
            if (y<MAPEND-2) fill(HUD,torn(y)+2,y,252-torn(y)-torn(y+13),1,RGB(25,22,14));
        }
        disc(HUD,128,50,34,GRASS); disc(HUD,104,60,20,GRASS); disc(HUD,150,42,9,SAND);
        say(HUD,18,12,"MAP",3,INK);
        return;
    }
    if (s->effect==NOTE) {
        fill(HUD,6,118,244,66,INK); say(HUD,18,130,"A TEXT BOX THAT ONE",2,FOAM); say(HUD,18,150,"CAN SEE THROUGH",2,FOAM);
        return;
    }
    // This bar starts at the very first pixel, so the border has 2D on some lines and 3D on others.
    fill(HUD,0,6,62,16,INK);
    for (int i=0; i<3; i++) {
        disc(HUD,11+i*18,12,4,ROSE); disc(HUD,17+i*18,12,4,ROSE);
        for (int j=0; j<7; j++) fill(HUD,8+i*18+j,14+j,13-2*j,1,ROSE);
    }
    frame(HUD,222,158,28,28,INK); frame(HUD,223,159,26,26,GOLD); say(HUD,232,165,"A",3,FOAM);
    say(HUD,7,175,cull[s->cull],2,INK); say(HUD,6,174,cull[s->cull],2,FOAM);
    if (s->gem) {
        char text[2]={'0'+s->gem,0};
        say(HUD,201,9,"GEM",2,INK); say(HUD,200,8,"GEM",2,FOAM); say(HUD,232,8,text,2,GOLD);
    }
}

static void number(int x, int y, int value) {
    char s[4]={0,0,0,0};
    int tens=divide(value,10), hundreds=divide(value,100);
    s[0]='0'+hundreds; s[1]='0'+tens-hundreds*10; s[2]='0'+value-tens*10;
    fill(LCD,x,y,22,10,INK); say(LCD,x,y,s,2,GOLD);
}

static void console(const State *s) {
    static const char view[VIEWS][12]={"ISLE","SHORE","2D SKY","BACKPACK","3D PICTURE","DARK ROOM"};
    static const char effect[EFFECTS][12]={"NONE","3D FADE","2D FADE","BRIGHTNESS","WINDOW","TINT",
        "SPRITES","FILM","TEXT BOX","MAP","STORY","CIRCLE","POCKETS","SHUTTER"};
    fill(LCD,0,0,256,192,INK);
    say(LCD,12,12,"PRISM ISLE",4,FOAM);
    say(LCD,12,42,"PLAY ON THE TOUCH SCREEN",2,TEAL);
    say(LCD,12,66,"PEN",2,FOAM);
    say(LCD,12,84,"X VIEW",2,FOAM); say(LCD,108,84,view[s->view],2,GOLD);
    say(LCD,12,102,"B EFFECT",2,FOAM); say(LCD,108,102,effect[s->effect],2,GOLD);
    say(LCD,12,120,"Y LEAVES OUT",2,FOAM);
    say(LCD,120,120,s->cull==ALL?"NOTHING":s->cull==BOX?"BY BOX TEST":s->cull==OWN?"ALL BUT 4 BY 3":"4 BY 3 LISTED",2,GOLD);
    say(LCD,12,144,"SELECT BOTH SCREENS",2,FOAM);
    say(LCD,12,162,"START MENU   A RESET",2,FOAM);
}

static void objects(void) {
    // Twelve bitmap objects show bank D as a picture on engine B.
    volatile u16 *oam=(volatile u16 *)0x07000400;
    for (int i=0; i<128; i++) {
        int x=(i&3)*64, y=(i>>2)*64;
        oam[i*4]=i<12?y|0xc00:0x200; oam[i*4+1]=x|0xc000; oam[i*4+2]=((y>>3)*32+(x>>3))|0xf000;
    }
}

// The borders of a round window for every line, a little larger than the LCD is wide.
static u16 edge[193];
static void shutter(void) {
    for (int y=0; y<192; y++) {
        int half=0;
        while ((half+1)*(half+1)<=140*140-(y-96)*(y-96)) half++;
        edge[y]=((half<128?128-half:0)<<8)|(half<127?128+half:255);
    }
}

// Registers for the frame that begins now. It shows what was submitted before.
static void display(const State *s, int upper) {
    // A window cannot include the last column. The pockets leave the first one free as well.
    const int full=s->effect==FILM||s->effect==POCKETS, round=s->effect==SHUTTER, window=s->effect==IRIS||full||round;
    const int layers=s->menu?0x400:(s->effect==MAP?0x808:0x908)|(s->view==SKY||s->view==PACK||round?0x400:0)|(window?0x2000:0);
    IO32(0)=0x10005|layers;
    IO16(0x304)=0x20f|(upper?0x8000:0);
    IO16(0x40)=round?edge[0]:full?(1<<8)|255:(48<<8)|208;
    IO16(0x44)=full||round?192:(24<<8)|168;
    IO16(0x48)=round?0x3b:0x3f;
    IO16(0x4a)=round?0x24:s->effect==POCKETS; // outside of it a black page, or only 3D, or nothing
    IO16(0x50)=round?0x209f:s->effect==DIM?0xff:s->effect==TINT||s->effect==NOTE?0x148:0;
    IO16(0x52)=8|(12<<8);
    IO16(0x54)=round?0:8;
    IO32(0xb8)=0;
    if (round) { // every line sets the borders of the next one
        IO32(0xb0)=(unsigned)(edge+1); IO32(0xb4)=0x04000040;
        IO32(0xb8)=0x92400001;
    }
    IO16(0x6c)=s->effect==DARK?0x8008:0;
    if (!s->both) {
        IO32(0x1000)=0x10405;
        REG(u8,0x04000242)=0x84;
        return;
    }
    // Engine A draws one LCD and keeps a copy of it. Engine B shows the copy of the other one.
    REG(u8,0x04000242)=upper?0x80:0x84;
    REG(u8,0x04000243)=upper?0x84:0x80;
    IO32(0x1000)=upper?0x11025:0x10405;
    IO32(0x64)=0x80300000|(upper?2u<<16:3u<<16);
}

void start(void) {
    init();
    REG(u8,0x04000240)=0x81; // bank A: HUD
    REG(u8,0x04000241)=0x89; // bank B: page
    IO16(0x60)=9; // textures and translucent polygons
    IO16(0x08)=1; IO16(0x0c)=0x4886; IO16(0x0e)=0x4084;
    for (int i=0x20; i<=0x30; i+=16) {
        IO16(i)=IO16(i+6)=256; IO16(i+2)=IO16(i+4)=0;
        IO32(i+8)=IO32(i+12)=0;
    }
    shutter();
    objects();

    State now={ISLAND,ALL,CLEAR,0,0,0,2,0};
    hud(&now); console(&now);
    unsigned last=0, touched=0;
    int upper=0, px=-1, py=0, painted=0;
    for (;;) {
        while (IO16(6)>=192) {}
        // There is no 3D behind the map.
        while (IO16(6)<192) if (IO16(6)==MAPEND && now.effect==MAP && !now.menu) IO32(0)|=0x100;
        display(&now,upper);

        unsigned pen=PEN, keys=((~IO16(0x130))&1023)|(((pen>>20)&3)<<10), down=keys&~last;
        int both=now.both, changed=down&(1|2|4|1024|2048);
        last=keys;
        if (keys&1) { now.view=ISLAND; now.cull=ALL; now.effect=CLEAR; now.both=now.menu=now.x=now.gem=0; now.turn=2; }
        if (down&1024) now.view=(now.view+1)%VIEWS;
        if (down&2048) now.cull=(now.cull+1)%CULLS;
        if (down&2) now.effect=(now.effect+1)%EFFECTS;
        if (down&4) now.both^=1;
        if (down&8) now.menu^=1;
        if (keys&(16|512|32|256)) {
            now.x+=(!!(keys&(16|256))-!!(keys&(32|512)))*FIX(.04);
            now.turn=(now.x>>9)+2;
            if (now.x<-FIX(2.5)) now.x=-FIX(2.5);
            if (now.x>FIX(2.5)) now.x=FIX(2.5);
        }
        const int contact=!!(pen&0x10000), x=pen&255, y=(pen>>8)&255;
        int moved=0;
        if (contact && !now.menu && now.view==ISLAND) {
            // The game turns the pen position into an object with its own camera numbers.
            if (!touched) for (int i=GEM1; i<GEM1+9; i++) {
                int gx,gy,gz;
                if (thing[i][0]!=GEM) continue;
                place(&now,i,&gx,&gy,&gz);
                int distance=FIX(6)-gz;
                gx=128+divide(gx*232,distance); gy=96-divide((gy+FIX(.28))*232,distance);
                if ((gx-x)*(gx-x)+(gy-y)*(gy-y)<=100) { now.gem=i-GEM1+1; changed=1; }
            }
            if (x!=px || y!=py) {
                if (px>=0) { fill(HUD,px<4?0:px-4,py,9,1,0); fill(HUD,px,py<4?0:py-4,1,9,0); }
                fill(HUD,x<4?0:x>251?247:x-4,y,9,1,FOAM); fill(HUD,x,y<4?0:y>187?183:y-4,1,9,FOAM);
                px=x; py=y; moved=1;
            }
        }
        touched=contact;
        if (changed) { hud(&now); px=-1; }
        if (now.menu) page(3);
        else if (now.effect==SHUTTER) page(4);
        else if (now.view==SKY) page(1);
        else if (now.view==PACK) page(2);
        if (now.both) painted=0; // the capture needs the bank
        else if (!painted && (now.view==PAINTED || now.effect==STORY || now.effect==CIRCLE)) { paint(); painted=1; }
        if (both && !now.both) { REG(u8,0x04000242)=0x84; IO32(0x64)=0; }
        if ((changed || both) && !now.both) console(&now);
        if (moved && !now.both) { number(48,66,x); number(80,66,y); }

        // With 3D on both LCDs the upper one shows the shore, every other frame.
        upper=now.both?!upper:0;
        submit(&now,upper?SHORE:now.view);
    }
}
