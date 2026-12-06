#!/usr/bin/env bash
set -e
cd "$(dirname "$0")"

mkdir -p build/graphics/iso/boot/grub

nasm -f elf32 graphics/boot.asm \
-o build/graphics/boot.o

gcc -O2 -fno-tree-loop-distribute-patterns -m32 -ffreestanding -fno-pie -fno-pic \
-fno-stack-protector -fno-asynchronous-unwind-tables \
-Wall -Wextra \
-c graphics/kernel.c \
-o build/graphics/kernel.o

ld -m elf_i386 --build-id=none -T linker.ld \
-o build/graphics/kernel.bin \
build/graphics/boot.o build/graphics/kernel.o

grub-file --is-x86-multiboot build/graphics/kernel.bin

cp build/graphics/kernel.bin \
build/graphics/iso/boot/kernel.bin

cat > build/graphics/iso/boot/grub/grub.cfg <<'GRUB'
set timeout=0
set default=0

menuentry "Tesseryx OS - Dimension" {
    set gfxpayload=800x600x32
    multiboot /boot/kernel.bin
    boot
}
GRUB

grub-mkrescue -o build/tesseryx-graphics.iso \
build/graphics/iso

echo "TESSERYX GRAPHICS - BUILD SUCCESS"
