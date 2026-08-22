#!/bin/sh
# MicroOS - run.sh: boota o kernel no QEMU (janela interativa)
cd "$(dirname "$0")"
[ -f build/kernel.elf ] || { echo "compile antes: sh build.sh"; exit 1; }
qemu-system-i386 -m 128M -kernel build/kernel.elf -serial stdio -no-reboot
