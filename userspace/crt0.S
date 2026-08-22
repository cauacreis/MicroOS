# =============================================================================
# MicroOS - userspace/crt0.S
# Ponto de entrada comum a TODOS os processos userland.
#
# Chegamos aqui via iretd feito pelo kernel com:
#   ECX = tamanho do blob de "argv" | EDX = endereco virtual dele (ARG_BASE)
#
# Passos: guardar ecx/edx -> zerar .bss (nao vai no binario flat) ->
# publicar os globals arg_ptr/arg_size -> call main -> SYS_EXIT(eax).
# =============================================================================

.section .text.crt0, "ax"
.global _start
.type _start, @function
_start:
    pushl %edx                  # preserva antes de rep stosl destruir ecx
    pushl %ecx

    movl $__bss_start, %edi     # zero-fila da .bss (alinhada em 4)
    movl $__bss_end, %eax
    subl %edi, %eax
    shrl $2, %eax
    movl %eax, %ecx
    xorl %eax, %eax
    rep stosl

    popl  %ecx
    popl  %edx
    movl  %edx, arg_ptr         # globals vivem em libmos.c (.data/.bss)
    movl  %ecx, arg_size

    call  main                  # main() padrao C

    movl  %eax, %ebx            # codigo de retorno vira argumento do EXIT
    movl  $1, %eax              # SYS_EXIT
    int   $0x80
1:  jmp   1b                    # nunca deveriamos chegar aqui
.size _start, . - _start
