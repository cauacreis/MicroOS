# =============================================================================
# MicroOS - userspace/header.S
#
# Todo binario userland comeca com este cabecalho de 16 bytes (a ideia e a
# mesma dos program headers de um ELF: separar quanto do programa vem de
# ARQUIVO - text/rodata/data - e quanto e apenas MEMORIA a zerar - bss):
#
#   offset 0:  magic "USEX"
#   offset 4:  deslocamento do ponto de entrada a partir de USER_BASE
#   offset 8:  bytes que existem no ARQUIVO (ate o fim de .data)
#   offset 12: bytes totais em MEMORIA (inclui a .bss que o kernel zera)
#
# O kernel le isso em task_spawn() para mapear paginas suficientes.
# =============================================================================

.section .header, "a"
.global usex_header
usex_header:
    .long 0x58455355                    # magic "USEX"
    .long _start - 0x40000000           # entry_off
    .long __image_end - 0x40000000      # file_len
    .long __mem_end - 0x40000000        # mem_len
