/* =============================================================================
 * MicroOS - userspace/user.ld
 *
 * Layout de todo processo userland (linkado FLAT em USER_BASE, mesma
 * constante do vmm.h do kernel):
 *
 *   0x40000000  header USEX (magic/entry/file_len/mem_len)
 *               .text.crt0 (_start precisa ser a primeira INSTRUCAO)
 *               .text .rodata .data          <- existe no ARQUIVO
 *   __image_end                               <- fim do que vai no binario
 *               .bss                          <- so existe na MEMORIA
 *   __mem_end                                 <- ate aqui o kernel mapeia
 *
 * O kernel copia file_len bytes, zera o resto ate mem_len e salta para
 * USER_BASE + entry_off. O rep stosl do crt0 continua seguro: as paginas
 * da .bss ja chegam mapeadas (e zeradas).
 * ============================================================================ */

ENTRY(_start)

SECTIONS
{
    . = 0x40000000;                 /* USER_BASE - mantenha sincronizado! */

    .header : { KEEP(*(.header)) }

    __image_start = .;

    .text : {
        *(.text.crt0)               /* _start precisa ser o primeiro byte */
        *(.text .text.*)
    }

    .rodata : { *(.rodata .rodata.*) }

    .data : { *(.data .data.*) }

    __image_end = .;

    __bss_start = .;
    .bss : {
        *(COMMON)
        *(.bss .bss.*)
    }
    __bss_end = .;

    __mem_end = ALIGN(., 16);

    /DISCARD/ : { *(.eh_frame .comment .note*) }
}
