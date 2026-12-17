#!/bin/bash
set -e
# 1. Компилируем внешние приложения в плоские бинарники (.bin)
for app in snake chrome piano oracle; do
    gcc -O2 -ffreestanding -fno-stack-protector -fPIE -mno-sse -mno-sse2 -mno-mmx -c apps/${app}.c -o apps/${app}.o
    ld -m elf_x86_64 -nostdlib -T app_linker.ld --oformat binary apps/${app}.o -o apps/${app}.bin
    objcopy -I binary -O elf64-x86-64 -B i386:x86-64 apps/${app}.bin apps/${app}_blob.o
done

# 2. Компилируем ядро и линкуем вместе с образами приложений
g++ -O2 -ffreestanding -fno-pic -fno-pie -fno-exceptions -fno-rtti -fno-stack-protector -fpermissive -mno-red-zone -mno-sse -mno-sse2 -mno-mmx -mcmodel=kernel -c kernel.cpp -o kernel.o
ld -m elf_x86_64 -nostdlib -static -z max-page-size=0x1000 -T linker.ld kernel.o  -o kernel.elf

cp kernel.elf iso_root/boot/
xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin \
    -no-emul-boot -boot-load-size 4 -boot-info-table \
    --efi-boot boot/limine/limine-uefi-cd.bin \
    -efi-boot-part --efi-boot-image --protective-msdos-label \
    iso_root -o stopos64.iso 2>/dev/null
./limine/limine bios-install stopos64.iso 2>/dev/null
qemu-system-x86_64 -enable-kvm -cdrom stopos64.iso -hda novafs.img -netdev user,id=net0 -device rtl8139,netdev=net0 -audiodev pa,id=snd0 -machine pcspk-audiodev=snd0
