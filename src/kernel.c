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
    print("       TESSERYX OS - ERGONOMICS\n");
    print("========================================\n");

    color = 0x0A;
    print("[ OK ] Kernel initialized\n");
    print("[ OK ] VGA terminal ready\n");
    print("[ OK ] Keyboard polling ready\n");

    color = 0x07;
    print("\nType help to list commands.\n\n");
}

static void execute(const char* cmd)
{
    color = 0x07;

    if (equals(cmd, "help")) {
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
        print("Tesseryx OS v0.2.1 - Ergonomics\n");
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

void kernel_main(void)
{
    char input[64];
    int length;

    serial_init();
    clear();
    banner();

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
