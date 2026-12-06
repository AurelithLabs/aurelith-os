typedef unsigned char u8;
typedef unsigned int u32;

#define CANVAS 440

static u32 canvas[CANVAS * CANVAS];
static int canvas_mode = 0;

static u32 touched[2][CANVAS * CANVAS];
static u8 marked[CANVAS * CANVAS];
static u32 count[2];
static int frame_slot = 0;

static volatile u8* framebuffer;
static u32 width;
static u32 height;
static u32 pitch;
static u8 red_pos, green_pos, blue_pos;

static u32 rgb(u8 r, u8 g, u8 b)
{
    return ((u32)r << red_pos) |
           ((u32)g << green_pos) |
           ((u32)b << blue_pos);
}



#define HERO_X 280
#define HERO_Y 60
#define HERO_W 240
#define HERO_H 210
#define HERO_SIZE (HERO_W * HERO_H)

static u32 hero_background[HERO_SIZE];
static u32 hero_frame[HERO_SIZE];
static u32 hero_previous[HERO_SIZE];

static int hero_drawing = 0;
static int hero_angle = 25;

static void pixel(int x, int y, u32 color)
{
    if (hero_drawing) {
        x -= HERO_X;
        y -= HERO_Y;

        if (x >= 0 && x < HERO_W &&
            y >= 0 && y < HERO_H)
            hero_frame[y * HERO_W + x] = color;

        return;
    }

    if (canvas_mode) {
        if (x >= 0 && x < CANVAS &&
            y >= 0 && y < CANVAS) {
            u32 index = y * CANVAS + x;

            if (!marked[index]) {
                marked[index] = 1;
                touched[frame_slot][count[frame_slot]++] = index;
            }

            canvas[index] = color;
        }
        return;
    }

    if (x < 0 || y < 0 ||
        (u32)x >= width || (u32)y >= height)
        return;

    volatile u32* p = (volatile u32*)
        (framebuffer + y * pitch + x * 4);

    *p = color;
}

static void rectangle(int x, int y,
                      int w, int h, u32 color)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            pixel(x+i, y+j, color);
}

static int absval(int x)
{
    return x < 0 ? -x : x;
}

static void line(int x0, int y0,
                 int x1, int y1, u32 color)
{
    int dx = absval(x1-x0);
    int dy = -absval(y1-y0);
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    while (1) {
        pixel(x0, y0, color);

        if (x0 == x1 && y0 == y1)
            break;

        int e = 2 * err;

        if (e >= dy) {
            err += dy;
            x0 += sx;
        }

        if (e <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}


static const int sine[256] = {0, 25, 50, 75, 100, 125, 150, 175, 200, 224, 249, 273, 297, 321, 345, 369, 392, 415, 438, 460, 483, 505, 526, 548, 569, 590, 610, 630, 650, 669, 688, 706, 724, 742, 759, 775, 792, 807, 822, 837, 851, 865, 878, 891, 903, 915, 926, 936, 946, 955, 964, 972, 980, 987, 993, 999, 1004, 1009, 1013, 1016, 1019, 1021, 1023, 1024, 1024, 1024, 1023, 1021, 1019, 1016, 1013, 1009, 1004, 999, 993, 987, 980, 972, 964, 955, 946, 936, 926, 915, 903, 891, 878, 865, 851, 837, 822, 807, 792, 775, 759, 742, 724, 706, 688, 669, 650, 630, 610, 590, 569, 548, 526, 505, 483, 460, 438, 415, 392, 369, 345, 321, 297, 273, 249, 224, 200, 175, 150, 125, 100, 75, 50, 25, 0, -25, -50, -75, -100, -125, -150, -175, -200, -224, -249, -273, -297, -321, -345, -369, -392, -415, -438, -460, -483, -505, -526, -548, -569, -590, -610, -630, -650, -669, -688, -706, -724, -742, -759, -775, -792, -807, -822, -837, -851, -865, -878, -891, -903, -915, -926, -936, -946, -955, -964, -972, -980, -987, -993, -999, -1004, -1009, -1013, -1016, -1019, -1021, -1023, -1024, -1024, -1024, -1023, -1021, -1019, -1016, -1013, -1009, -1004, -999, -993, -987, -980, -972, -964, -955, -946, -936, -926, -915, -903, -891, -878, -865, -851, -837, -822, -807, -792, -775, -759, -742, -724, -706, -688, -669, -650, -630, -610, -590, -569, -548, -526, -505, -483, -460, -438, -415, -392, -369, -345, -321, -297, -273, -249, -224, -200, -175, -150, -125, -100, -75, -50, -25};

static void rotate(int* a, int* b, int angle)
{
    int sn = sine[angle & 255];
    int cs = sine[(angle + 64) & 255];

    int x = *a;
    int y = *b;

    *a = (x * cs - y * sn) / 1024;
    *b = (x * sn + y * cs) / 1024;
}

static void port_write(unsigned short port, u8 value)
{
    __asm__ volatile ("outb %0, %1"
        : : "a"(value), "Nd"(port));
}


typedef unsigned short u16;

struct graphics_gate {
    u16 low;
    u16 selector;
    u8 zero;
    u8 flags;
    u16 high;
} __attribute__((packed));

struct graphics_idtr {
    u16 limit;
    u32 base;
} __attribute__((packed));

static struct graphics_gate graphics_idt[256];

volatile u32 graphics_ticks = 0;
static u32 last_frame_tick = 0;

extern void graphics_timer_irq(void);
extern void graphics_fault(void);

static void set_gate(int n, u32 address)
{
    graphics_idt[n].low = address & 65535;
    graphics_idt[n].selector = 8;
    graphics_idt[n].zero = 0;
    graphics_idt[n].flags = 0x8E;
    graphics_idt[n].high = address >> 16;
}

static void pic_write(u16 port, u8 value)
{
    port_write(port, value);
    port_write(0x80, 0);
}

static void graphics_timer_init(void)
{
    for (int i = 0; i < 256; i++)
        set_gate(i, (u32)graphics_fault);

    set_gate(32, (u32)graphics_timer_irq);

    struct graphics_idtr idtr = {
        sizeof(graphics_idt)-1,
        (u32)graphics_idt
    };

    __asm__ volatile ("lidt %0"
                      : : "m"(idtr) : "memory");

    pic_write(0x21, 0xFF);
    pic_write(0xA1, 0xFF);

    pic_write(0x20, 0x11);
    pic_write(0xA0, 0x11);
    pic_write(0x21, 0x20);
    pic_write(0xA1, 0x28);
    pic_write(0x21, 0x04);
    pic_write(0xA1, 0x02);
    pic_write(0x21, 0x01);
    pic_write(0xA1, 0x01);

    pic_write(0x21, 0xFF);
    pic_write(0xA1, 0xFF);

    u16 divisor = 39773;

    port_write(0x43, 0x34);
    port_write(0x40, divisor & 255);
    port_write(0x40, divisor >> 8);

    port_write(0x21, 0xFE);

    __asm__ volatile ("sti" : : : "memory");
}

static void frame_delay(void)
{
    __asm__ volatile ("cli" : : : "memory");

    while (graphics_ticks == last_frame_tick)
        __asm__ volatile ("sti; hlt; cli"
                          : : : "memory");

    last_frame_tick = graphics_ticks;

    __asm__ volatile ("sti" : : : "memory");
}

static const u8 font[26][7] = {
    ['A'-'A']={14,17,17,31,17,17,17},
    ['C'-'A']={14,17,16,16,16,17,14},
    ['F'-'A']={31,16,16,30,16,16,16},
    ['G'-'A']={14,17,16,23,17,17,14},
    ['H'-'A']={17,17,17,31,17,17,17},
    ['J'-'A']={7,2,2,2,18,18,12},
    ['K'-'A']={17,18,20,24,20,18,17},
    ['L'-'A']={16,16,16,16,16,16,31},
    ['P'-'A']={30,17,17,30,16,16,16},
    ['Q'-'A']={14,17,17,17,21,18,13},
    ['U'-'A']={17,17,17,17,17,17,14},
    ['V'-'A']={17,17,17,17,17,10,4},
    ['W'-'A']={17,17,17,21,21,27,17},
    ['Z'-'A']={31,1,2,4,8,16,31},
    ['B'-'A']={30,17,17,30,17,17,30},
    ['D'-'A']={30,17,17,17,17,17,30},
    ['E'-'A']={31,16,16,30,16,16,31},
    ['I'-'A']={31,4,4,4,4,4,31},
    ['M'-'A']={17,27,21,21,17,17,17},
    ['N'-'A']={17,25,21,19,17,17,17},
    ['O'-'A']={14,17,17,17,17,17,14},
    ['R'-'A']={30,17,17,30,20,18,17},
    ['S'-'A']={15,16,16,14,1,1,30},
    ['T'-'A']={31,4,4,4,4,4,4},
    ['X'-'A']={17,17,10,4,10,17,17},
    ['Y'-'A']={17,17,10,4,4,4,4}
};

static void text_center(const char* text, int y,
                        int scale, u32 color)
{
    int len = 0;
    while (text[len]) len++;

    int x = ((int)width - (len*6-1)*scale)/2;

    for (int i = 0; i < len; i++) {
        char c = text[i];

        if (c >= 'A' && c <= 'Z') {
            for (int row = 0; row < 7; row++)
                for (int col = 0; col < 5; col++)
                    if (font[c-'A'][row] & (1u << (4-col)))
                        rectangle(x+col*scale,
                                  y+row*scale,
                                  scale,scale,color);
        }

        x += 6*scale;
    }
}

static void luminous_line(int x0, int y0,
                          int x1, int y1,
                          u32 color, int radius)
{
    line(x0-radius,y0,x1-radius,y1,color);
    line(x0+radius,y0,x1+radius,y1,color);
    line(x0,y0-radius,x1,y1-radius,color);
    line(x0,y0+radius,x1,y1+radius,color);
    line(x0,y0,x1,y1,color);
}

static void flush_pixel(u32 index, int ox, int oy)
{
    u32 x = index % CANVAS;
    u32 y = index / CANVAS;

    volatile u32* dst = (volatile u32*)
        (framebuffer + (oy+y)*pitch + (ox+x)*4);

    *dst = canvas[index];
}

static void animate_tesseract(void)
{
    int px[16], py[16];
    int angle = 0;

    u32 background = rgb(5,9,20);
    u32 cyan = rgb(66,210,255);
    u32 violet = rgb(174,112,255);
    u32 cyan_glow = rgb(12,65,90);
    u32 violet_glow = rgb(54,24,90);
    u32 white = rgb(215,245,255);

    if (width < CANVAS || height < 540)
        return;

    int ox = (width-CANVAS)/2;
    int oy = (height-CANVAS)/2-35;

    text_center("TESSERYX OS", height-96, 4,
                rgb(220,240,255));

    text_center("BEYOND DIMENSIONS", height-50, 2,
                cyan);

    canvas_mode = 1;

    u32 start_tick = graphics_ticks;

    while (graphics_ticks - start_tick < 90) {
        int previous = 1-frame_slot;

        count[frame_slot] = 0;

        for (u32 i = 0; i < count[previous]; i++)
            canvas[touched[previous][i]] = background;

        for (int i = 0; i < 16; i++) {
            int x = (i&1) ? 1024 : -1024;
            int y = (i&2) ? 1024 : -1024;
            int z = (i&4) ? 1024 : -1024;
            int w = (i&8) ? 1024 : -1024;

            rotate(&x,&w,angle);
            rotate(&y,&z,angle*2);
            rotate(&x,&z,24);

            int depth4 = 4096-w;

            x = x*4096/depth4;
            y = y*4096/depth4;
            z = z*4096/depth4;

            int depth3 = 4096-z;

            px[i] = CANVAS/2+x*280/depth3;
            py[i] = CANVAS/2+y*280/depth3;
        }

        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < 16; i++) {
                for (int axis = 0; axis < 4; axis++) {
                    int j = i^(1<<axis);

                    if (i < j) {
                        u32 c = pass ?
                            (axis==3?violet:cyan) :
                            (axis==3?violet_glow:cyan_glow);

                        luminous_line(
                            px[i],py[i],px[j],py[j],
                            c,pass?1:2
                        );
                    }
                }
            }
        }

        for (int i = 0; i < 16; i++) {
            rectangle(px[i]-3,py[i]-3,7,7,cyan_glow);
            rectangle(px[i]-2,py[i]-2,5,5,white);
        }

        for (u32 i = 0; i < count[previous]; i++) {
            u32 index = touched[previous][i];
            if (!marked[index])
                flush_pixel(index,ox,oy);
        }

        for (u32 i = 0; i < count[frame_slot]; i++) {
            u32 index = touched[frame_slot][i];
            flush_pixel(index,ox,oy);
            marked[index] = 0;
        }

        frame_slot = previous;
        angle = (angle+1)&255;

        frame_delay();
    }
    canvas_mode = 0;
}


static const u8 digits[10][7] = {
    {14,17,19,21,25,17,14},
    {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2},
    {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},
    {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}
};

static void text_at(const char* text,
                    int x, int y,
                    int scale, u32 color)
{
    while (*text) {
        char c = *text++;
        const u8* glyph = 0;

        if (c >= 'A' && c <= 'Z')
            glyph = font[c-'A'];
        else if (c >= '0' && c <= '9')
            glyph = digits[c-'0'];

        if (glyph) {
            for (int r = 0; r < 7; r++)
                for (int k = 0; k < 5; k++)
                    if (glyph[r] & (1u << (4-k)))
                        rectangle(x+k*scale,
                                  y+r*scale,
                                  scale,scale,color);
        }

        x += 6*scale;
    }
}

static void panel(int x, int y, int w, int h,
                  u32 fill, u32 border)
{
    rectangle(x,y,w,h,border);
    rectangle(x+1,y+1,w-2,h-2,fill);
}

static void desktop_draw_basic(int page)
{
    u32 bg = rgb(8,13,25);
    u32 bar = rgb(17,28,48);
    u32 card = rgb(16,25,41);
    u32 border = rgb(38,53,77);
    u32 cyan = rgb(56,189,248);
    u32 violet = rgb(174,112,255);
    u32 white = rgb(220,240,255);
    u32 muted = rgb(125,149,175);
    u32 green = rgb(74,222,128);

    rectangle(0,0,width,height,bg);
    rectangle(0,0,width,52,bar);
    rectangle(0,51,width,1,cyan);

    panel(18,12,28,28,bar,cyan);
    panel(25,19,14,14,bar,cyan);

    line(18,12,25,19,cyan);
    line(45,12,38,19,cyan);
    line(18,39,25,32,cyan);
    line(45,39,38,32,cyan);

    text_at("TESSERYX OS",60,16,3,white);
    text_at("V05 HORIZON",width-155,20,2,cyan);

    text_at("DIMENSION WORKSPACE",
            36,78,3,white);

    text_at("INDEPENDENT COMPUTING",
            36,109,2,muted);

    const char* names[] = {
        "HOME","SYSTEM","ABOUT"
    };

    const char* keys[] = {
        "F1","F2","F3"
    };

    int cw = (width-92)/3;

    for (int i = 0; i < 3; i++) {
        int x = 36+i*(cw+10);
        u32 accent = i==page ? cyan : border;

        panel(x,142,cw,82,card,accent);

        rectangle(x+12,156,4,24,
                  i==page ? cyan : violet);

        text_at(names[i],x+27,158,3,white);
        text_at(keys[i],x+14,196,2,muted);
    }

    panel(36,246,width-72,height-306,
          card,border);

    rectangle(37,247,width-74,34,bar);

    if (page == 0) {
        text_at("WELCOME",52,258,2,cyan);

        text_at("WELCOME TO TESSERYX OS",
                52,304,3,white);

        text_at("BEYOND DIMENSIONS",
                52,343,2,muted);

        text_at("GRAPHICS ENGINE ONLINE",
                52,390,2,green);
    }
    else if (page == 1) {
        text_at("SYSTEM INFORMATION",
                52,258,2,cyan);

        text_at("ARCHITECTURE X86",
                52,304,2,white);

        text_at("NATIVE RGB FRAMEBUFFER",
                52,332,2,white);

        text_at("HARDWARE TIMER ACTIVE",
                52,360,2,green);

        text_at("GRAPHICS PROTOTYPE",
                52,390,2,muted);
    }
    else {
        text_at("ABOUT TESSERYX",
                52,258,2,cyan);

        text_at("DEVELOPED BY AURELITHLABS",
                52,304,2,white);

        text_at("INSPIRED BY THE TESSERACT",
                52,332,2,white);

        text_at("FOUR DIMENSIONS",
                52,360,2,violet);

        text_at("EXPERIMENTAL SYSTEM",
                52,390,2,muted);
    }

    rectangle(0,height-36,width,36,bar);
    text_at("AURELITHLABS",
            18,height-25,2,muted);

    text_at("F1 HOME  F2 SYSTEM  F3 ABOUT",
            width-340,height-25,2,cyan);
}


static void angular_panel(int x, int y, int w, int h,
                          int cut, u32 fill, u32 edge)
{
    for (int j = 0; j < h; j++) {
        int left = j < cut ? cut-j : 0;
        int right = j >= h-cut ? j-(h-cut)+1 : 0;

        rectangle(x+left,y+j,w-left-right,1,fill);
    }

    line(x+cut,y,x+w-1,y,edge);
    line(x+w-1,y,x+w-1,y+h-cut-1,edge);
    line(x+w-1,y+h-cut-1,x+w-cut-1,y+h-1,edge);
    line(x+w-cut-1,y+h-1,x,y+h-1,edge);
    line(x,y+h-1,x,y+cut,edge);
    line(x,y+cut,x+cut,y,edge);
}

static void desktop_hypercube(int cx, int cy, int angle)
{
    int px[16], py[16];

    u32 cyan = rgb(66,210,255);
    u32 purple = rgb(174,112,255);
    u32 white = rgb(220,250,255);

    for (int i = 0; i < 16; i++) {
        int x = (i&1) ? 1024 : -1024;
        int y = (i&2) ? 1024 : -1024;
        int z = (i&4) ? 1024 : -1024;
        int w = (i&8) ? 1024 : -1024;

        rotate(&x,&w,angle);
        rotate(&y,&z,angle*2);
        rotate(&x,&z,24);

        int d4 = 4096-w;

        x = x*4096/d4;
        y = y*4096/d4;
        z = z*4096/d4;

        int d3 = 4096-z;

        px[i] = cx+x*140/d3;
        py[i] = cy+y*140/d3;
    }

    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < 16; i++) {
            for (int axis = 0; axis < 4; axis++) {
                int j = i^(1<<axis);

                if (i < j) {
                    u32 c = pass ?
                        (axis==3 ? purple : cyan) :
                        (axis==3 ? rgb(45,22,80) :
                                   rgb(12,65,90));

                    luminous_line(
                        px[i],py[i],
                        px[j],py[j],
                        c,pass ? 1 : 3
                    );
                }
            }
        }
    }

    for (int i = 0; i < 16; i++)
        rectangle(px[i]-2,py[i]-2,5,5,white);
}


static void desktop_capture(void)
{
    for (int y = 0; y < HERO_H; y++) {
        volatile u32* src = (volatile u32*)
            (framebuffer +
             (HERO_Y+y)*pitch + HERO_X*4);

        for (int x = 0; x < HERO_W; x++) {
            u32 index = y*HERO_W+x;

            hero_background[index] = src[x];
            hero_previous[index] = src[x];
        }
    }
}

static void desktop_frame_draw(void)
{
    for (int i = 0; i < HERO_SIZE; i++)
        hero_frame[i] = hero_background[i];

    hero_drawing = 1;

    desktop_hypercube(400,165,hero_angle);

    hero_drawing = 0;

    for (int y = 0; y < HERO_H; y++) {
        volatile u32* dst = (volatile u32*)
            (framebuffer +
             (HERO_Y+y)*pitch + HERO_X*4);

        for (int x = 0; x < HERO_W; x++) {
            u32 index = y*HERO_W+x;
            u32 value = hero_frame[index];

            if (value != hero_previous[index]) {
                dst[x] = value;
                hero_previous[index] = value;
            }
        }
    }
}

static void dimension_background(void)
{
    for (int y = 0; y < 600; y++) {
        int shade = 18-y*12/600;

        rectangle(0,y,800,1,
                  rgb(4,8,shade+8));
    }

    u32 grid = rgb(17,35,63);
    u32 deep = rgb(18,65,91);
    u32 violet = rgb(65,35,105);

    for (int i = 0; i < 5; i++) {
        int x = 25+i*65;
        int y = 56+i*16;
        int w = 750-i*130;
        int h = 228-i*32;

        u32 c = i%2 ? violet : deep;

        line(x,y,x+w,y,c);
        line(x+w,y,x+w,y+h,c);
        line(x+w,y+h,x,y+h,c);
        line(x,y+h,x,y,c);
    }

    for (int i = 0; i < 11; i++)
        line(i*80,285,400,165,grid);

    for (int i = 0; i < 6; i++)
        line(25,240+i*9,775,240+i*9,grid);

    line(25,56,400,165,grid);
    line(775,56,400,165,grid);
    line(25,284,400,165,grid);
    line(775,284,400,165,grid);

    u32 seed = 2026;

    for (int i = 0; i < 65; i++) {
        seed = seed*1664525u+1013904223u;
        int x = 25+(seed%750);

        seed = seed*1664525u+1013904223u;
        int y = 60+(seed%215);

        if (x < 260 || x > 540) {
            pixel(x,y,rgb(70,125,170));

            if (i%9 == 0) {
                line(x-2,y,x+2,y,deep);
                line(x,y-2,x,y+2,deep);
                pixel(x,y,rgb(170,220,255));
            }
        }
    }
}

static void desktop_draw(int page)
{
    if (width != 800 || height != 600) {
        desktop_draw_basic(page);
        return;
    }

    canvas_mode = 0;

    u32 cyan = rgb(56,210,255);
    u32 purple = rgb(174,112,255);
    u32 white = rgb(220,240,255);
    u32 muted = rgb(125,149,175);
    u32 green = rgb(74,222,128);
    u32 panel_bg = rgb(12,21,39);
    u32 border = rgb(42,65,98);

    dimension_background();

    angular_panel(8,8,784,40,12,
                  panel_bg,cyan);

    panel(23,16,24,24,panel_bg,cyan);
    panel(29,22,12,12,panel_bg,cyan);

    line(23,16,29,22,cyan);
    line(46,16,40,22,cyan);
    line(23,39,29,33,cyan);
    line(46,39,40,33,cyan);

    text_at("TESSERYX OS",60,18,3,white);
    text_at("V052 LIVING DIMENSION",
            552,22,2,cyan);

    for (int i = 0; i < 3; i++)
        rectangle(382+i*12,15,5,5,
                  i==1 ? purple : cyan);

    /* Holographic platform */
    line(310,265,490,265,cyan);
    line(490,265,535,282,purple);
    line(535,282,265,282,purple);
    line(265,282,310,265,cyan);

    desktop_capture();
    desktop_frame_draw();

    text_center("DIMENSION WORKSPACE",
                297,3,white);

    text_center("BEYOND DIMENSIONS",
                328,2,muted);

    const char* names[] = {
        "HOME","SYSTEM","ABOUT"
    };

    const char* keys[] = {
        "F1","F2","F3"
    };

    for (int i = 0; i < 3; i++) {
        int x = 30+i*250;
        u32 accent = i==page ? cyan : border;

        angular_panel(x,354,240,55,12,
                      panel_bg,accent);

        if (i==page)
            angular_panel(x+3,357,234,49,9,
                          rgb(14,32,49),
                          rgb(20,105,135));

        rectangle(x+14,369,4,24,
                  i==page ? cyan : purple);

        text_at(names[i],x+30,370,3,white);
        text_at(keys[i],x+202,382,2,muted);
    }

    angular_panel(30,425,740,125,12,
                  panel_bg,cyan);

    line(44,452,756,452,border);

    for (int i = 0; i < 3; i++)
        rectangle(720+i*12,437,5,5,
                  i==1 ? purple : cyan);

    if (page == 0) {
        text_at("WELCOME",48,436,2,cyan);

        text_at("WELCOME TO TESSERYX OS",
                48,468,3,white);

        rectangle(48,510,4,15,green);

        text_at("GRAPHICS ENGINE ONLINE",
                62,511,2,green);
    }
    else if (page == 1) {
        text_at("SYSTEM INFORMATION",
                48,436,2,cyan);

        text_at("ARCHITECTURE X86",
                48,469,2,white);

        text_at("NATIVE RGB FRAMEBUFFER",
                48,493,2,white);

        text_at("HARDWARE TIMER ACTIVE",
                48,518,2,green);
    }
    else {
        text_at("ABOUT TESSERYX",
                48,436,2,cyan);

        text_at("DEVELOPED BY AURELITHLABS",
                48,469,2,white);

        text_at("INSPIRED BY THE TESSERACT",
                48,493,2,white);

        text_at("FOUR DIMENSIONS",
                48,518,2,purple);
    }

    angular_panel(8,566,784,26,8,
                  panel_bg,border);

    text_at("AURELITHLABS",20,572,2,muted);

    text_at("F1 HOME  F2 SYSTEM  F3 ABOUT",
            452,572,2,cyan);
}

static u8 desktop_inb(u16 port)
{
    u8 value;
    __asm__ volatile ("inb %1, %0"
        : "=a"(value) : "Nd"(port));
    return value;
}

static void desktop_run(void)
{
    canvas_mode = 0;

    if (width < 640 || height < 480)
        return;

    int page = 0;
    int extended = 0;

    desktop_draw(page);


    u32 last_animation = graphics_ticks;

    while (1) {
        if (width == 800 && height == 600 &&
            graphics_ticks-last_animation >= 1) {

            last_animation = graphics_ticks;
            hero_angle = (hero_angle+1)&255;

            desktop_frame_draw();
        }

        u8 status = desktop_inb(0x64);

        if (!(status & 1)) {
            __asm__ volatile ("hlt");
            continue;
        }

        u8 key = desktop_inb(0x60);

        if (status & 0x20)
            continue;

        if (key == 0xE0) {
            extended = 1;
            continue;
        }

        if (extended) {
            extended = 0;
            continue;
        }

        int next = page;

        if (key == 0x3B || key == 0x01)
            next = 0;
        else if (key == 0x3C)
            next = 1;
        else if (key == 0x3D)
            next = 2;

        if (next != page) {
            page = next;
            desktop_draw(page);
        }
    }
}

static void debug(const char* s)
{
    while (*s) {
        __asm__ volatile ("outb %0, %1"
            : : "a"((u8)*s++), "Nd"((unsigned short)0xE9));
    }
}

void graphics_main(u32 magic, u32 address)
{
    if (magic != 0x2BADB002 || !address) {
        debug("Invalid Multiboot information\n");
        return;
    }

    const u32* info = (const u32*)address;
    const u8* bytes = (const u8*)address;

    if (!(info[0] & (1u << 12)) ||
        info[23] != 0 ||
        bytes[108] != 32 ||
        bytes[109] != 1) {
        debug("Unsupported framebuffer mode\n");
        return;
    }

    framebuffer = (volatile u8*)info[22];
    pitch = info[24];
    width = info[25];
    height = info[26];

    red_pos = bytes[112];
    green_pos = bytes[114];
    blue_pos = bytes[116];

    if (!framebuffer ||
        width < 400 || width > 4096 ||
        height < 300 || height > 2160 ||
        pitch < width * 4 ||
        pitch > 65536 ||
        pitch * height > 0xFFFFFFFFu - info[22] ||
        bytes[113] != 8 ||
        bytes[115] != 8 ||
        bytes[117] != 8 ||
        red_pos > 24 ||
        green_pos > 24 ||
        blue_pos > 24) {
        debug("Invalid framebuffer layout\n");
        return;
    }

    rectangle(0, 0, width, height, rgb(5,9,20));


    debug("TESSERYX 4D ENGINE OK\n");
    graphics_timer_init();
    animate_tesseract();
    debug("TESSERYX DESKTOP START\n");
    desktop_run();

    while (1)
        __asm__ volatile ("hlt");
}
