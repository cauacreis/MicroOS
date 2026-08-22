#!/bin/sh
# MicroOS - test.sh: teste headless com marcacoes de boot via serial
cd "$(dirname "$0")"
LOG=build/test_serial.log
rm -f "$LOG"
qemu-system-i386 -m 128M -kernel build/kernel.elf -display none \
    -serial "file:$LOG" -no-reboot &
QPID=$!
sleep 12
kill "$QPID" 2>/dev/null

FAIL=0
for MARCO in \
    "[boot] GDT/IDT/PIC ok" \
    "[pmm]" \
    "[vmm] paginacao ativa" \
    "[boot] selftests: PASS" \
    "[boot] MicroOS pronto"; do
    if grep -qF "$MARCO" "$LOG"; then
        echo "  PASS  $MARCO"
    else
        echo "  FAIL  $MARCO"
        FAIL=$((FAIL + 1))
    fi
done
exit $FAIL
