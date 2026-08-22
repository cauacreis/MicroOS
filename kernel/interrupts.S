# =============================================================================
# MicroOS - interrupts.S
# Stubs de interrupcao/excecao + caminho comum de salvamento/restauracao.
#
# Cada vetor empurra (err_code?) e (numero), cai no 'common', que salva os
# registradores num struct regs NA PILHA DO KERNEL DA TASK INTERROMPIDA e
# chama interrupt_handler(&regs) em C. O handler DEVOLVE em EAX o ponteiro
# do frame que deve ser restaurado - normalmente o mesmo, mas se houve
# troca de contexto devolve o frame da proxima task (que esta na pilha
# kernel DELA). O epilogo simplesmente faz mov %eax,%esp e desempilha tudo.
#
# Essa unica mecanica cobre: retorno normal, troca por preempcao do timer,
# bloqueio dentro de syscall e inicio de task nova (frame construido a mao).
# =============================================================================

.macro VEC n has_err
.global vec\n
.type vec\n, @function
vec\n:
    .if !\has_err
    pushl $0                  # normaliza: excecoes sem codigo ganham zero
    .endif
    pushl $\n                 # numero do vetor
    jmp  vec_common
.size vec\n, . - vec\n
.endm

.section .text

VEC 0  0                       # Divide Error
VEC 1  0                       # Debug
VEC 2  0                       # NMI
VEC 3  0                       # Breakpoint
VEC 4  0                       # Overflow
VEC 5  0                       # Bound Range
VEC 6  0                       # Invalid Opcode
VEC 7  0                       # Device Not Available
VEC 8  1                       # Double Fault
VEC 9  0                       # Coproc Segment (reservado)
VEC 10 1                       # Invalid TSS
VEC 11 1                       # Segment Not Present
VEC 12 1                       # Stack Fault
VEC 13 1                       # General Protection Fault
VEC 14 1                       # Page Fault
VEC 15 0
VEC 16 0                       # x87 FP Exception
VEC 17 1                       # Alignment Check
VEC 18 0                       # Machine Check
VEC 19 0
VEC 20 0
VEC 21 0
VEC 22 0
VEC 23 0
VEC 24 0
VEC 25 0
VEC 26 0
VEC 27 0
VEC 28 0
VEC 29 0
VEC 30 0
VEC 31 0

VEC 32 0                       # IRQ0  timer
VEC 33 0                       # IRQ1  teclado
VEC 34 0
VEC 35 0
VEC 36 0
VEC 37 0
VEC 38 0
VEC 39 0
VEC 40 0                       # IRQ8
VEC 41 0
VEC 42 0
VEC 43 0
VEC 44 0
VEC 45 0
VEC 46 0
VEC 47 0                       # IRQ15

.global vec_syscall            # int 0x80 - porta de entrada das syscalls
.type vec_syscall, @function
vec_syscall:
    pushl $0
    pushl $128
    jmp  vec_common
.size vec_syscall, . - vec_syscall

# -----------------------------------------------------------------------------
# Caminho comum
# -----------------------------------------------------------------------------
vec_common:
    pusha                     # memoria fica: EDI ESI EBP ESP(dummy) EBX EDX ECX EAX
                              # (DI primeiro! regs_t em idt.h espelha ISSO)
    pushl %ds
    pushl %es
    pushl %fs
    pushl %gs                 # agora ESP aponta para um struct regs valido

    movl %esp, %eax
    pushl %eax                # arg: regs_t*
    call  interrupt_handler   # retorna em EAX o frame a restaurar
    addl $4, %esp

    movl %eax, %esp           # pode ser OUTRA task apos troca de contexto!
    popl %gs                  # desempilha na ordem REVERSA do empilhamento:
    popl %fs                  #   segmentos -> pusha -> int_no/err -> CPU
    popl %es
    popl %ds
    popa                      # restaura EDI..EAX (bloco comeca AQUI!)
    addl $8, %esp             # SO AGORA descarta int_no e err_code
    iret

# -----------------------------------------------------------------------------
# Tabela de ponteiros consumida por idt.c:
#   indices 0..31  = excecoes        32..47 = IRQ0..IRQ15      48 = syscall
# -----------------------------------------------------------------------------
.section .rodata
.global vec_stub_table
vec_stub_table:
.long vec0,  vec1,  vec2,  vec3,  vec4,  vec5,  vec6,  vec7
.long vec8,  vec9,  vec10, vec11, vec12, vec13, vec14, vec15
.long vec16, vec17, vec18, vec19, vec20, vec21, vec22, vec23
.long vec24, vec25, vec26, vec27, vec28, vec29, vec30, vec31
.long vec32, vec33, vec34, vec35, vec36, vec37, vec38, vec39
.long vec40, vec41, vec42, vec43, vec44, vec45, vec46, vec47
.long vec_syscall
