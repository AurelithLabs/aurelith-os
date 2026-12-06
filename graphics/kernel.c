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


static void pixel(int x, int y, u32 color)
{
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

    while (1) {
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

    while (1)
        __asm__ volatile ("hlt");
}
