#!/usr/bin/env bash
set -e

cd "$(dirname "$0")"

echo "[1/5] Preparing build..."
mkdir -p build/iso/boot/grub

echo "[2/5] Compiling kernel..."
nasm -f elf32 src/boot.asm -o build/boot.o

gcc -m32 -ffreestanding -fno-pie -fno-pic \
-fno-stack-protector -fno-asynchronous-unwind-tables \
-Wall -Wextra \
-c src/kernel.c -o build/kernel.o

echo "[3/5] Linking kernel..."
ld -m elf_i386 --build-id=none -T linker.ld \
-o build/kernel.bin build/boot.o build/kernel.o

echo "[4/5] Validating kernel..."
grub-file --is-x86-multiboot build/kernel.bin

cp build/kernel.bin build/iso/boot/kernel.bin

cat > build/iso/boot/grub/grub.cfg <<'GRUB'
set timeout=0
set default=0

menuentry "Tesseryx OS" {
    multiboot /boot/kernel.bin
    boot
}
GRUB

echo "[5/5] Generating ISO..."
grub-mkrescue -o build/aurelith-os.iso build/iso

echo "================================"
echo " BUILD SUCCESS"
echo "================================"

ls -lh build/aurelith-os.iso
