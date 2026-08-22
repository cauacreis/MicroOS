/* =============================================================================
 * MicroOS - linker.ld
 *
 * O kernel Multiboot deve ser carregado acima de 1 MiB fisico. QEMU -kernel
 * le os program headers deste ELF e carrega as secoes LOAD no lugar certo.
 * Tudo identidade-mapeado (virt == fisico): mais simples de raciocinar.
 * ============================================================================ */

ENTRY(_start)

SECTIONS
{
    . = 1M;                     /* inicio fisico padrao Multiboot */

    kernel_phys_base = .;

    /* Cabecalho multiboot primeiro: precisa estar nos primeiros 8 KiB */
    .multiboot : { KEEP(*(.multiboot)) }

    .text : ALIGN(4K) {
        *(.text .text.*)
    }

    .rodata : ALIGN(4K) {
        *(.rodata .rodata.*)
    }

    .data : ALIGN(4K) {
        *(.data .data.*)
    }

    /* Imagem do initrd (gerada pelo build: initrd.S com .incbin) */
    .initrd : ALIGN(4K) {
        *(.initrd .initrd.*)
    }
    initrd_vma = ADDR(.initrd);

    .bss : ALIGN(4K) {
        __bss_start = .;
        *(COMMON)
        *(.bss .bss.*)
        __bss_end = .;
    }

    kernel_end = .;             /* fim do kernel usado pelo PMM/VMM */

    /* O VMM identidade-mapeia [0, 16MiB). O kernel inteiro tem que caber ai.
       Se este assert disparar, aumente KERNEL_MAP_MB em vmm.c ou reduza o
       tamanho do initrd embutido. */
    ASSERT(kernel_end < 16M, "kernel+initrd excederam a regiao identidade-mapeada")

    /DISCARD/ : { *(.eh_frame .note .note.*) }
}
