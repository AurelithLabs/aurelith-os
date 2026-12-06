typedef unsigned char u8;
typedef unsigned short u16;

static volatile u16* vga = (u16*)0xB8000;
static int row = 0;
static int col = 0;
static u8 color = 0x0F;

static u8 inb(u16 port)
{
    u8 value;
    __asm__ volatile ("inb %1, %0"
                      : "=a"(value) : "Nd"(port));
    return value;
}

static void outb(u16 port, u8 value)
{
    __asm__ volatile ("outb %0, %1"
                      : : "a"(value), "Nd"(port));
}

static void cursor_update(void)
{
    u16 pos = row * 80 + col;
    outb(0x3D4, 14);
    outb(0x3D5, pos >> 8);
    outb(0x3D4, 15);
    outb(0x3D5, pos & 0xFF);
}

static void scroll(void)
{
    if (row < 25) return;

    for (int i = 0; i < 24 * 80; i++)
        vga[i] = vga[i + 80];

    for (int i = 24 * 80; i < 25 * 80; i++)
        vga[i] = ((u16)color << 8) | ' ';

    row = 24;
}

static void clear(void)
{
    for (int i = 0; i < 80 * 25; i++)
        vga[i] = ((u16)color << 8) | ' ';

    row = 0;
    col = 0;
    cursor_update();
}

static void putchar(char c)
{
    if (c == '\n') {
        col = 0;
        row++;
    } else if (c == '\b') {
        if (col > 0) {
            col--;
            vga[row * 80 + col] =
                ((u16)color << 8) | ' ';
        }
    } else {
        vga[row * 80 + col] =
            ((u16)color << 8) | (u8)c;

        col++;
        if (col >= 80) {
            col = 0;
            row++;
        }
    }

    scroll();
    cursor_update();
}

static void print(const char* text)
{
    while (*text)
        putchar(*text++);
}

static int equals(const char* a, const char* b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}


static int french = 1;
static int left_shift = 0;
static int right_shift = 0;
static int caps = 0;
static int caps_down = 0;
static int altgr = 0;

static const char us[128] = {
    [2]='1',[3]='2',[4]='3',[5]='4',
    [6]='5',[7]='6',[8]='7',[9]='8',
    [10]='9',[11]='0',[12]='-',[13]='=',
    [14]='\b',[28]='\n',[57]=' ',
    [16]='q',[17]='w',[18]='e',[19]='r',
    [20]='t',[21]='y',[22]='u',[23]='i',
    [24]='o',[25]='p',[26]='[',[27]=']',
    [30]='a',[31]='s',[32]='d',[33]='f',
    [34]='g',[35]='h',[36]='j',[37]='k',
    [38]='l',[39]=';',[40]='\'',[41]='`',
    [43]='\\',[44]='z',[45]='x',[46]='c',
    [47]='v',[48]='b',[49]='n',[50]='m',
    [51]=',',[52]='.',[53]='/'
};

static const char fr[128] = {
    [2]='&',[3]='\202',[4]='"',[5]='\'',
    [6]='(',[7]='-',[8]='\212',[9]='_',
    [10]='\207',[11]='\205',[12]=')',
    [13]='=',[14]='\b',[28]='\n',[57]=' ',
    [16]='a',[17]='z',[18]='e',[19]='r',
    [20]='t',[21]='y',[22]='u',[23]='i',
    [24]='o',[25]='p',[26]='^',[27]='$',
    [30]='q',[31]='s',[32]='d',[33]='f',
    [34]='g',[35]='h',[36]='j',[37]='k',
    [38]='l',[39]='m',[40]='\227',
    [43]='*',[44]='w',[45]='x',[46]='c',
    [47]='v',[48]='b',[49]='n',[50]=',',
    [51]=';',[52]=':',[53]='!',[86]='<'
};

static const char fr_shift[128] = {
    [2]='1',[3]='2',[4]='3',[5]='4',
    [6]='5',[7]='6',[8]='7',[9]='8',
    [10]='9',[11]='0',[12]='\370',
    [13]='+',[27]='\234',[43]='%',
    [50]='?',[51]='.',[52]='/',
    [53]='\247',[86]='>'
};

static const char us_shift[128] = {
    [2]='!',[3]='@',[4]='#',[5]='$',
    [6]='%',[7]='^',[8]='&',[9]='*',
    [10]='(',[11]=')',[12]='_',[13]='+',
    [26]='{',[27]='}',[39]=':',
    [40]='"',[41]='~',[43]='|',
    [51]='<',[52]='>',[53]='?'
};

static const char fr_altgr[128] = {
    [3]='~',[4]='#',[5]='{',[6]='[',
    [7]='|',[8]='`',[9]='\\',[10]='^',
    [11]='@',[12]=']',[13]='}'
};


static void serial_init(void)
{
    outb(0x3F9, 0x00);
    outb(0x3FB, 0x80);
    outb(0x3F8, 0x01);
    outb(0x3F9, 0x00);
    outb(0x3FB, 0x03);
    outb(0x3FA, 0xC7);
    outb(0x3FC, 0x03);
}

static char keyboard_read(void)
{
    static int extended = 0;

    while (1) {

        if (inb(0x3FD) & 1) {
            u8 received = inb(0x3F8);
            if (received >= 32 && received <= 126)
                return (char)received;
        }


        u8 status = inb(0x64);
        if (!(status & 1))
            continue;

        u8 code = inb(0x60);
        if (status & 0x20)
            continue;

        if (code == 0xE0) {
            extended = 1;
            continue;
        }

        if (extended) {
            extended = 0;
            if (code == 0x38) altgr = 1;
            if (code == 0xB8) altgr = 0;
            continue;
        }

        if (code == 0x2A) {
            left_shift = 1;
            continue;
        }
        if (code == 0xAA) {
            left_shift = 0;
            continue;
        }
        if (code == 0x36) {
            right_shift = 1;
            continue;
        }
        if (code == 0xB6) {
            right_shift = 0;
            continue;
        }
        if (code == 0x3A) {
            if (!caps_down) caps = !caps;
            caps_down = 1;
            continue;
        }
        if (code == 0xBA) {
            caps_down = 0;
            continue;
        }

        if (code & 0x80)
            continue;

        int shift = left_shift || right_shift;
        char c = french ? fr[code] : us[code];

        if (french && altgr && fr_altgr[code])
            return fr_altgr[code];

        if (c >= 'a' && c <= 'z') {
            if (shift ^ caps)
                c -= 32;
        } else if (shift) {
            char shifted = french ?
                fr_shift[code] : us_shift[code];
            if (shifted)
                c = shifted;
        }

        if (c)
            return c;
    }
}

static void banner(void)
{
    color = 0x0B;
    print("========================================\n");
    print("       TESSERYX OS - FOUNDATION\n");
    print("========================================\n");

    color = 0x0A;
    print("[ OK ] Kernel initialized\n");
    print("[ OK ] VGA terminal ready\n");
    print("[ OK ] Keyboard polling ready\n");

    color = 0x07;
    print("\nType help to list commands.\n\n");
}


typedef unsigned int u32;

static u32 memory_lower = 0;
static u32 memory_upper = 0;
static int memory_valid = 0;


struct memory_region {
    u32 base_low;
    u32 base_high;
    u32 length_low;
    u32 length_high;
    u32 type;
};

static struct memory_region regions[64];
static u32 region_count = 0;
static int map_valid = 0;

static void memmap_init(const u32* info)
{
    if (!(info[0] & (1u << 6)))
        return;

    u32 length = info[11];
    u32 address = info[12];

    if (!address || !length ||
        length > 0xFFFFFFFFu - address)
        return;

    u32 offset = 0;

    while (offset < length) {
        if (length - offset < 24 ||
            region_count >= 64)
            return;

        const u32* entry =
            (const u32*)(address + offset);

        u32 size = entry[0];

        if (size < 20 ||
            size > length - offset - 4)
            return;

        struct memory_region* r =
            &regions[region_count++];

        r->base_low = entry[1];
        r->base_high = entry[2];
        r->length_low = entry[3];
        r->length_high = entry[4];
        r->type = entry[5];

        offset += size + 4;
    }

    map_valid = 1;
}

static void print_hex(u32 value)
{
    const char* digits = "0123456789ABCDEF";

    for (int i = 28; i >= 0; i -= 4)
        putchar(digits[(value >> i) & 15]);
}

static void memmap_report(void)
{
    if (!map_valid) {
        print("Memory map unavailable or incomplete.\n");
        return;
    }

    print("=== TESSERYX MEMORY MAP ===\n");
    print("ADDRESS          SIZE             TYPE\n");

    for (u32 i = 0; i < region_count; i++) {
        struct memory_region* r = &regions[i];

        color = r->type == 1 ? 0x0A : 0x0E;

        print_hex(r->base_high);
        print_hex(r->base_low);
        print(" ");

        print_hex(r->length_high);
        print_hex(r->length_low);
        print(" ");

        switch (r->type) {
            case 1: print("AVAILABLE"); break;
            case 2: print("RESERVED"); break;
            case 3: print("ACPI"); break;
            case 4: print("ACPI NVS"); break;
            case 5: print("BAD MEMORY"); break;
            default: print("UNKNOWN"); break;
        }

        print("\n");
    }

    color = 0x07;
    print("\nFirmware memory map loaded.\n");
}

static void memory_init(u32 magic, u32 address)
{
    if (magic != 0x2BADB002 || address == 0)
        return;

    const u32* info = (const u32*)address;
    memmap_init(info);

    if (!(info[0] & 1))
        return;

    memory_lower = info[1];
    memory_upper = info[2];
    memory_valid = 1;
}

static void print_uint(u32 value)
{
    char buffer[10];
    int i = 0;

    do {
        buffer[i++] = '0' + value % 10;
        value /= 10;
    } while (value);

    while (i > 0)
        putchar(buffer[--i]);
}

static void memory_report(void)
{
    if (!memory_valid) {
        print("Memory information unavailable.\n");
        return;
    }

    print("=== TESSERYX MEMORY REPORT ===\n");

    print("Lower memory: ");
    print_uint(memory_lower);
    print(" KiB\n");

    print("Upper memory: ");
    print_uint(memory_upper);
    print(" KiB\n");

    print("Reported memory: ");
    print_uint(memory_lower + memory_upper);
    print(" KiB\n");

    print("Approximate total: ");
    print_uint((memory_lower + memory_upper) / 1024);
    print(" MiB\n");

    print("Source: GRUB Multiboot\n");
}


#define PAGE_SIZE 4096
#define PAGE_COUNT 16

static u8 heap_area[PAGE_SIZE * PAGE_COUNT]
    __attribute__((aligned(PAGE_SIZE)));

static u32 heap_bitmap = 0;

static void* page_alloc(void)
{
    for (u32 i = 0; i < PAGE_COUNT; i++) {
        if (!(heap_bitmap & (1u << i))) {
            heap_bitmap |= (1u << i);

            u8* page = heap_area + i * PAGE_SIZE;

            for (u32 j = 0; j < PAGE_SIZE; j++)
                page[j] = 0;

            return page;
        }
    }

    return (void*)0;
}

static int page_free(void* ptr)
{
    u32 base = (u32)heap_area;
    u32 address = (u32)ptr;

    if (address < base ||
        address - base >= sizeof(heap_area))
        return 0;

    u32 offset = address - base;

    if (offset % PAGE_SIZE)
        return 0;

    u32 index = offset / PAGE_SIZE;

    if (!(heap_bitmap & (1u << index)))
        return 0;

    heap_bitmap &= ~(1u << index);
    return 1;
}

static void heap_report(void)
{
    u32 used = 0;

    for (u32 i = 0; i < PAGE_COUNT; i++)
        if (heap_bitmap & (1u << i))
            used++;

    print("=== TESSERYX HEAP ===\n");

    print("Total: 64 KiB\n");

    print("Used: ");
    print_uint(used * 4);
    print(" KiB\n");

    print("Free: ");
    print_uint((PAGE_COUNT - used) * 4);
    print(" KiB\n");

    print("Pages: [");

    for (u32 i = 0; i < PAGE_COUNT; i++)
        putchar(heap_bitmap & (1u << i) ? '#' : '.');

    print("]\n");
}

static void heap_test(void)
{
    u8* a = page_alloc();
    u8* b = page_alloc();

    if (!a || !b || a == b) {
        if (a) page_free(a);
        if (b && b != a) page_free(b);
        print("Allocation failed.\n");
        return;
    }

    print("[ OK ] Two pages allocated\n");

    for (u32 i = 0; i < PAGE_SIZE; i++) {
        a[i] = 0xAA;
        b[i] = 0x55;
    }

    int valid = 1;

    for (u32 i = 0; i < PAGE_SIZE; i++) {
        if (a[i] != 0xAA || b[i] != 0x55)
            valid = 0;
    }

    print(valid ?
        "[ OK ] Memory read/write test\n" :
        "[ FAIL ] Memory corruption\n");

    int released = page_free(a);
    u8* c = page_alloc();

    print(released && c == a ?
        "[ OK ] Freed page reused\n" :
        "[ FAIL ] Page reuse\n");

    page_free(b);
    if (c) page_free(c);

    heap_report();
}


struct idt_entry {
    u16 offset_low;
    u16 selector;
    u8 zero;
    u8 flags;
    u16 offset_high;
} __attribute__((packed));

struct idt_pointer {
    u16 limit;
    u32 base;
} __attribute__((packed));

static struct idt_entry idt[256];
static struct idt_pointer idtr;

extern void (*exception_stubs[32])(void);

volatile u32 breakpoint_count = 0;

static void idt_init(void)
{
    for (u32 i = 0; i < 32; i++) {
        u32 address = (u32)exception_stubs[i];

        idt[i].offset_low = address & 0xFFFF;
        idt[i].selector = 0x08;
        idt[i].zero = 0;
        idt[i].flags = 0x8E;
        idt[i].offset_high = address >> 16;
    }

    idtr.limit = sizeof(idt) - 1;
    idtr.base = (u32)idt;

    __asm__ volatile ("lidt %0"
                      : : "m"(idtr) : "memory");
}

void exception_fatal(u32 vector)
{
    color = 0x0C;

    print("\n=== TESSERYX KERNEL PANIC ===\n");
    print("CPU exception: ");
    print_uint(vector);
    print("\nSystem halted safely.\n");

    while (1)
        __asm__ volatile ("cli; hlt");
}

static void exception_test(void)
{
    u32 before = breakpoint_count;

    print("Testing CPU breakpoint...\n");

    __asm__ volatile ("int3" : : : "memory");

    if (breakpoint_count == before + 1) {
        color = 0x0A;
        print("[ OK ] CPU exception received\n");
        print("[ OK ] Handler executed\n");
        print("[ OK ] Returned to kernel\n");
    } else {
        color = 0x0C;
        print("[ FAIL ] Exception test\n");
    }

    color = 0x07;
}


volatile u32 timer_ticks = 0;

extern void timer_irq(void);

static void io_wait(void)
{
    outb(0x80, 0);
}

static void timer_init(void)
{
    u32 address = (u32)timer_irq;

    idt[32].offset_low = address & 0xFFFF;
    idt[32].selector = 0x08;
    idt[32].zero = 0;
    idt[32].flags = 0x8E;
    idt[32].offset_high = address >> 16;

    outb(0x21, 0xFF);
    outb(0xA1, 0xFF);

    outb(0x20, 0x11);
    io_wait();
    outb(0xA0, 0x11);
    io_wait();

    outb(0x21, 0x20);
    io_wait();
    outb(0xA1, 0x28);
    io_wait();

    outb(0x21, 0x04);
    io_wait();
    outb(0xA1, 0x02);
    io_wait();

    outb(0x21, 0x01);
    io_wait();
    outb(0xA1, 0x01);
    io_wait();

    outb(0x21, 0xFF);
    outb(0xA1, 0xFF);

    u16 divisor = 11932;

    outb(0x43, 0x34);
    outb(0x40, divisor & 0xFF);
    outb(0x40, divisor >> 8);

    outb(0x21, 0xFE);

    __asm__ volatile ("sti" : : : "memory");
}

static void uptime_report(void)
{
    u32 ticks = timer_ticks;
    u32 seconds = ticks / 100;

    print("=== TESSERYX SYSTEM CLOCK ===\n");

    print("Timer frequency: ~100 Hz\n");

    print("Interrupts received: ");
    print_uint(ticks);
    print("\n");

    print("Uptime: ");
    print_uint(seconds / 3600);
    print("h ");
    print_uint((seconds / 60) % 60);
    print("m ");
    print_uint(seconds % 60);
    print("s\n");

    print("Source: PIT hardware timer\n");
}

static void execute(const char* cmd)
{
    color = 0x07;

    if (equals(cmd, "uptime")) {
        uptime_report();
    }
    else if (equals(cmd, "exctest")) {
        exception_test();
    }
    else if (equals(cmd, "heapinfo")) {
        heap_report();
    }
    else if (equals(cmd, "heaptest")) {
        heap_test();
    }
    else if (equals(cmd, "memmap")) {
        memmap_report();
    }
    else if (equals(cmd, "meminfo")) {
        memory_report();
    }
    else if (equals(cmd, "help")) {
        print(" meminfo   Memory information\\n");
        print("Available commands:\n");
        print(" help      List commands\n");
        print(" clear     Clear screen\n");
        print(" version   System version\n");
        print(" info      System information\n");
        print(" echo      Print text\n");
        print(" keyboard  Change keyboard layout\n");
    }
    else if (equals(cmd, "keyboard fr")) {
        french = 1;
        print("Keyboard: AZERTY FR\\n");
    }
    else if (equals(cmd, "keyboard us")) {
        french = 0;
        print("Keyboard: QWERTY US\\n");
    }
    else if (equals(cmd, "keyboard info") ||
             equals(cmd, "keyboard")) {
        print(french ? "Keyboard: AZERTY FR\\n" :
                       "Keyboard: QWERTY US\\n");
    }
    else if (equals(cmd, "clear")) {
        clear();
    }
    else if (equals(cmd, "version")) {
        print("Tesseryx OS v0.3 - Foundation\n");
    }
    else if (equals(cmd, "info")) {
        print("Developer: AurelithLabs\n");
        print("Architecture: x86 32-bit\n");
        print("Kernel: Independent\n");
        print("Language: C and Assembly\n");
    }
    else if (equals(cmd, "echo")) {
        print("\n");
    }
    else if (cmd[0]=='e' && cmd[1]=='c' &&
             cmd[2]=='h' && cmd[3]=='o' &&
             cmd[4]==' ') {
        print(cmd + 5);
        print("\n");
    }
    else if (cmd[0]) {
        color = 0x0C;
        print("Unknown command.\n");
    }
}

void kernel_main(u32 magic, u32 address)
{
    memory_init(magic, address);
    char input[64];
    int length;

    idt_init();
    serial_init();
    clear();
    banner();
    timer_init();

    while (1) {
        color = 0x0B;
        print("tesseryx> ");
        color = 0x0F;
        length = 0;

        while (1) {
            char c = keyboard_read();

            if (c == '\n') {
                putchar('\n');
                input[length] = 0;
                execute(input);
                break;
            }

            if (c == '\b') {
                if (length > 0) {
                    length--;
                    putchar('\b');
                }
            }
            else if (length < 63) {
                input[length++] = c;
                putchar(c);
            }
        }
    }
}
