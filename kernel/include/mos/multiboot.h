/* =============================================================================
 * MicroOS - multiboot.h
 * Fatia da especificacao Multiboot 0.6.96 que o kernel consome.
 * ============================================================================ */
#ifndef MOS_MULTIBOOT_H
#define MOS_MULTIBOOT_H

#include <mos/types.h>

#define MB_BOOT_MAGIC 0x2BADB002 /* valor que chega em EAX quando somos bootados */

struct multiboot_mmap_entry {
    u32 size;     /* tamanho desta entrada (sem contar o proprio campo)      */
    u64 addr;     /* inicio fisico da regiao                                  */
    u64 len;      /* comprimento                                              */
    u32 type;     /* 1 = disponivel, outros = reservado                       */
} __attribute__((packed));

struct multiboot_info {
    u32 flags;
    u32 mem_lower;  /* KB abaixo de 1MiB                                       */
    u32 mem_upper;  /* KB acima de 1MiB                                        */
    u32 boot_device;
    u32 cmdline;
    u32 mods_count;
    u32 mods_addr;
    u32 syms[4];
    u32 mmap_length;
    u32 mmap_addr;  /* endereco fisico do arranjo de multiboot_mmap_entry      */
    u32 drives_length;
    u32 drives_addr;
    u32 config_table;
    u32 boot_loader_name;
};

#define MB_FLAG_MEM      (1u << 0)
#define MB_FLAG_MMAP     (1u << 6)

#endif /* MOS_MULTIBOOT_H */
