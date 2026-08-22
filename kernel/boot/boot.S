# =============================================================================
# MicroOS - boot.S
# Ponto de entrada do kernel (32 bits, modo protegido).
#
# O GRUB/QEMU ja entra aqui em modo protegido 32-bit com paginacao DESLIGADA,
# A20 habilitado e interrupcoes mascaradas. Nossa tarefa:
#   1. Declarar o cabecalho Multiboot (magic + flags + checksum)
#   2. Montar uma pilha para o C
#   3. Chamar kmain(magic_eax, info_multiboot_ebx)
# =============================================================================

.set MB_MAGIC,    0x1BADB002          # assinatura obrigatoria do Multiboot
.set MB_FLAGS,    (1 << 1) | (1 << 6) # bit1: informar mem_lower/mem_upper
                                      # bit6: fornecer mapa de memoria (mmap)
.set MB_CHECKSUM, -(MB_MAGIC + MB_FLAGS)

# -----------------------------------------------------------------------------
# Cabecalho Multiboot: precisa estar nos primeiros 8192 bytes do arquivo
# alinhado em 4 bytes. Por isso vive numa secao propria no inicio da imagem.
# -----------------------------------------------------------------------------
.section .multiboot, "a"
.align 4
.long MB_MAGIC
.long MB_FLAGS
.long MB_CHECKSUM

# -----------------------------------------------------------------------------
# Pilha do kernel (16 KB) na .bss
# -----------------------------------------------------------------------------
.section .bss
.align 16
stack_bottom:
.skip 16384
stack_top:

# -----------------------------------------------------------------------------
# Entrada real
# -----------------------------------------------------------------------------
.section .text
.global _start
.type _start, @function
_start:
    movl $stack_top, %esp        # pilha valida antes de qualquer call

    pushl %ebx                   # 2o arg: ponteiro p/ struct multiboot_info
    pushl %eax                   # 1o arg: magic (deve ser MB_MAGIC)
    call  kmain                  # nao volta; se voltar, travamos com hlt
    addl  $8, %esp

cli
1:  hlt                          # nunca deveriamos chegar aqui
    jmp 1b
.size _start, . - _start

# -----------------------------------------------------------------------------
# ctx_resume(ksp) - troca de contexto "pura":
# recebe o endereco do topo salvo de uma task (onde mora um struct regs)
# e simplesmente restaura tudo ate o iretd. Como TODA task salva seu estado
# nesse mesmo formato (via stub de interrupcao), essa rotina serve tanto para
# retomar tasks interrompidas quanto para iniciar uma task nova do zero.
# -----------------------------------------------------------------------------
.global ctx_resume
.type ctx_resume, @function
ctx_resume:
    movl 4(%esp), %esp           # esp = frame salvo da proxima task
    popl %gs
    popl %fs
    popl %es
    popl %ds
    popa                         # restaura EDI..EAX (ordem reversa do push)
    addl $8, %esp                # descarta int_no/err DEPOIS do popa!
    iret                         # EIP/CS/EFLAGS/ESP/SS -> de volta a execucao
.size ctx_resume, . - ctx_resume
