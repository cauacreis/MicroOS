#!/bin/sh
# =============================================================================
# MicroOS - build.sh  (Linux/macOS)
# Mesmo pipeline do build.ps1. Requer clang + lld (llvm).
# =============================================================================
set -e
cd "$(dirname "$0")"

CLANG=${CLANG:-clang}
LLD=${LLD:-ld.lld}
OBJCOPY=${OBJCOPY:-llvm-objcopy}

KFLAGS="--target=i386-none-elf -ffreestanding -nostdlibinc -fno-builtin \
        -fno-pic -fno-pie -fno-stack-protector \
        -mno-mmx -mno-sse -mno-sse2 -msoft-float \
        -Wall -Wextra -O2 -g -Ikernel/include"
UFLAGS="--target=i386-none-elf -ffreestanding -nostdlibinc -fno-builtin \
        -fno-pic -fno-pie -fno-stack-protector \
        -mno-mmx -mno-sse -mno-sse2 -msoft-float \
        -Wall -Wextra -Os -Iuserspace/include"

mkdir -p build

echo "== [1/6] compilando kernel =="
OBJS=""
for src in kernel/boot/boot.S kernel/interrupts.S kernel/*.c; do
    obj="build/$(basename "${src%.*}").o"
    $CLANG $KFLAGS -c "$src" -o "$obj"
    OBJS="$OBJS $obj"
done

echo "== [2/6] compilando userland =="
$CLANG $UFLAGS -c userspace/crt0.S   -o build/crt0.o
$CLANG $UFLAGS -c userspace/header.S -o build/header.o

for p in init idle kbd_server fs_server shell; do
    $CLANG $UFLAGS -c "userspace/$p.c" -o "build/$p.o"
done
$CLANG $UFLAGS -c userspace/libmos.c -o build/libmos.o

BINS=""
for p in init idle kbd_server fs_server shell; do
    $LLD -T userspace/user.ld -o "build/$p.elf" build/header.o build/crt0.o "build/$p.o" build/libmos.o
    $OBJCOPY -O binary "build/$p.elf" "build/$p.bin"
    BINS="$BINS build/$p.bin"
done

echo "== [3/6] empacotando initrd =="
python3 tools/pack_initrd.py build/initrd.img $BINS disk/*

echo "== [4/6] embutindo initrd no kernel =="
cat > build/initrd_blob.S <<'EOF'
.section .initrd,"a"
.global _binary_initrd_start
_binary_initrd_start:
.incbin "build/initrd.img"
.global _binary_initrd_end
_binary_initrd_end:
EOF
$CLANG $KFLAGS -c build/initrd_blob.S -o build/initrd_blob.o

echo "== [5/6] linkando kernel.elf =="
$LLD -T kernel/linker.ld -o build/kernel.elf $OBJS build/initrd_blob.o

echo "== [6/6] ok =="
ls -l build/kernel.elf
echo "Rode com:  sh run.sh   |  Teste:  sh test.sh"
