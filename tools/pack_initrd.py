#!/usr/bin/env python3
# =============================================================================
# MicroOS - tools/pack_initrd.py
# Versao python do pack_initrd.ps1: mesmo formato de initrd (ver initrd.h).
# Uso: pack_initrd.py <saida.img> <arquivo> [<arquivo>...]   (*.bin = EXEC)
# =============================================================================
import os
import struct
import sys

MAGIC = 0x21445249  # "IRD!"

def main() -> int:
    if len(sys.argv) < 3:
        print(f"uso: {sys.argv[0]} <saida.img> <arquivo> [<arquivo>...]",
              file=sys.stderr)
        return 2

    out_path = sys.argv[1]
    files = sys.argv[2:]

    entries = []
    for f in files:
        with open(f, "rb") as fh:
            data = fh.read()
        name = os.path.basename(f)
        flags = 2
        if name.lower().endswith(".bin"):
            # Convencão: executáveis são gravados SEM a extensão
            name = name[:-len(".bin")]
            flags = 1
        if len(name) > 15:
            raise SystemExit(f"nome muito longo para initrd: {name}")
        print(f"  + {name:<16} {len(data):>6} bytes  flags={flags}")
        entries.append((name, flags, data))

    header_bytes, entry_bytes = 8, 28
    offset = header_bytes + entry_bytes * len(entries)

    blob = bytearray()
    blob += struct.pack("<II", MAGIC, len(entries))
    for name, flags, data in entries:
        nb = name.encode("ascii")
        blob += nb + b"\0" * (16 - len(nb))
        blob += struct.pack("<III", flags, len(data), offset)
        offset += len(data)
    for _, _, data in entries:
        blob += data

    with open(out_path, "wb") as fh:
        fh.write(blob)

    print(f"initrd gerado: {out_path} ({len(blob)} bytes, {len(entries)} entradas)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
