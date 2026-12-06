void kernel_main(void)
{
    volatile unsigned short* vga =
        (unsigned short*)0xB8000;

    for (int i = 0; i < 80 * 25; i++)
        vga[i] = 0x1F20;

    const char* lines[] = {
        "========================================",
        "             AURELITH OS",
        "========================================",
        "",
        "Version 0.1 - Genesis",
        "Kernel initialization: OK",
        "VGA display: OK",
        "",
        "Welcome to Aurelith OS.",
        "Built from scratch by AurelithLabs."
    };

    for (int y = 0; y < 10; y++) {
        for (int x = 0; lines[y][x]; x++) {
            vga[(y + 3) * 80 + x + 5] =
                0x1F00 | lines[y][x];
        }
    }

    while (1)
        __asm__ volatile ("hlt");
}
