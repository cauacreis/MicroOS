# MicroOS

**Microkernel educacional escrito em C do zero**, rodando em x86 32 bits.
O objetivo nao e competir com Linux — e **entender, linha por linha, como um
sistema operacional funciona por dentro**: boot, memoria virtual, processos em
ring 3, troca de contexto, syscalls, IPC por mensagens e servidores em
espaco de usuario.

```
  ##     ##  #######   #####  ######## ####  #######
  ###   ### ##     ## ##   ##    ##     ##  ##     ##
  #### #### ##     ## ##   ##    ##     ##  ##     ##
  ## ### ## ##     ## ##   ##    ##     ##  ##     ##
  ##     ##  #######   #####     ##    ####  #######
```

---

## Arquitetura

Microkernel de verdade: o kernel mantem o minimo absoluto e **todo o resto
roda como processo comum em ring 3** conversando por passagem de mensagens.

```
        RING 3 (processos userland)
  +---------+  +------------+  +---------+  +-------+  +------+
  |  shell  |  | fs_server  |  | kbd_srv |  | idle  |  | ...  |
  +----+----+  +-----+------+  +----+----+  +---+---+  +------+
       |             |              |           |
       |   RPC/IPC   |   teclas     |  yields   |
  +----v-------------v--------------v-----------v----+
  |                 KERNEL  (ring 0)                 |
  |  tasks/scheduler | IPC portas+filas | syscalls  |
  |  PMM bitmap      | paginacao x86    | heap      |
  |  GDT/TSS/IDT/PIC | PIT 100Hz        | initrd    |
  +--------------------------------------------------+
                     hardware (QEMU i386)
```

**Fluxo de exemplo — uma tecla digitada:**

```
tecla 'a' -> IRQ1 -> shim no kernel le porta 0x60 -> mensagem na KEY_PORT(15)
          -> kbd_server (ring 3) traduz scancode -> 'a'
          -> envia MSG_KEY para SHELL_PORT(2)
          -> shell ecoa o caractere e monta o comando
          -> Enter: executa; se precisar de arquivos, RPC para fs_server
```

## Funcionalidades

| Subsistema | Detalhes |
|---|---|
| Boot | Multiboot 1, carregado direto pelo QEMU (`-kernel`), sem GRUB nem ISO |
| Memoria fisica | Bitmap de frames de 4 KiB alimentado pelo mmap do Multiboot |
| Memoria virtual | Paginacao x86 de 2 niveis; PD proprio por processo; isolamento ring3 |
| Kernel heap | kmalloc/kfree first-fit com coalescencia sobre pool reservado |
| Processos | Ate 8 tasks, ring 3, pilhas kernel proprias, imagem carregada do initrd |
| Scheduler | Round-robin preemptivo (PIT 100 Hz) + cedencia cooperativa (SYS_YIELD) |
| IPC | Portas numeradas por task, filas bounded, mensagens fixas copiadas pelo kernel |
| Syscalls | `int 0x80`: exit, putchar, send, recv, spawn, getpid, uptime, meminfo, yield |
| Drivers | Teclado PS/2 e sistema de arquivos **fora do kernel**, como servers |
| Initrd | Formato proprio ("IRD!") embutido no kernel via `.incbin` no build |
| Debug | Log serial COM1 espelhando tudo; excecoes com dump de registradores |

## Requisitos

* **LLVM/Clang** (cross-compila para ELF i386 nativamente — nada de gcc-cross)
* **QEMU** (i386)
* Linux/macOS: `make` nao e necessario; Windows: PowerShell

## Build

```powershell
# Windows
powershell -ExecutionPolicy Bypass -File build.ps1
```

```sh
# Linux / macOS (requer clang + lld)
sh build.sh
```

Pipeline (sem make, sem nasm, sem GRUB):

1. `clang --target=i386-none-elf` compila kernel C + assembly GAS -> objetos ELF
2. Cada programa userland e linkado flat em `0x40000000` -> `llvm-objcopy` -> `.bin`
3. `tools/pack_initrd` junta binarios + arquivos de texto -> `initrd.img`
4. O initrd e embutido no kernel (`initrd_blob.S` gerado com `.incbin`)
5. Link final: `build/kernel.elf` pronto para `qemu -kernel`

## Rodar

```powershell
powershell -ExecutionPolicy Bypass -File run.ps1     # janela QEMU interativa
powershell -ExecutionPolicy Bypass -File test.ps1    # teste automatizado headless
```

```sh
qemu-system-i386 -m 128M -kernel build/kernel.elf -serial stdio
```

Digite `ajuda` no shell para ver os comandos (`ls`, `cat`, `eco`, `mem`,
`tempo`, `pid`, `limpar`). O log serial tambem vai para `build/serial.log`.

## Estrutura do projeto

```
kernel/
  boot/boot.S         entrada Multiboot + ctx_resume (troca de contexto)
  interrupts.S        stubs de interrupcao + caminho comum save/restore
  linker.ld           layout: 1MiB+, secoes, ASSERT de tamanho
  main.c              kmain: ordem de inicializacao + selftests
  console.c serial.c  VGA texto + UART COM1 (+ kprintf espelhado no serial)
  gdt.c idt.c         segmentos ring0/ring3/TSS + IDT + PIC + despacho
  pmm.c vmm.c heap.c  frames, paginação, kmalloc
  task.c ipc.c syscall.c  processos ring3, scheduler, portas/mensagens, int 0x80
  clock.c kbd.c       PIT 100Hz + shim do teclado (IRQ1 -> mensagem)
  initrd.c            acesso ao "disco" embutido
userspace/
  crt0.S header.S     entrada + cabecalho USEX (filesz vs memsz)
  libmos.c            wrappers de syscall + mini-libc (ring 3!)
  init.c              PID 1: sobe os servidores e distribui pids
  idle.c              daemon ocioso (yield eterno)
  fs_server.c         ramfs read-only sobre o blob de args (RPC por mensagens)
  kbd_server.c        scancode -> ASCII (set 1, shift) -> publica pro shell
  shell.c             leitor de linhas + comandos
tools/
  pack_initrd.ps1/.py empacotador do initrd
  qmp_dump.ps1        pos-mortem: pmemsave da RAM da VM
  e2e_keys.ps1        injeta teclas via monitor QEMU (teste ponta-a-ponta)
disk/                 arquivos que aparecem no `ls`
```

## Pontos que valem estudar

* **Troca de contexto por frame unico** (`interrupts.S` + `task.c`): toda
  interrupcao/syscall salva um `regs_t` na pilha kernel da task; o scheduler
  so devolve o ponteiro do frame da proxima task e o epilogo desempilha.
  Task nova nunca precisa de codigo especial: o primeiro frame e construido
  a mao em `task_spawn()` com o mesmo formato.
* **A ordem do `pusha`**: o bug mais sutil do projeto esta comentado em
  `idt.h` — o bloco de registradores gerais fica invertido na memoria
  (DI primeiro!) em relacao a intuicao.
* **Cabecalho USEX** (`userspace/header.S`): a mesma ideia dos program
  headers de um ELF — separar bytes-de-arquivo de memoria-a-zerar.
* **Modelo IPC**: tentativa unica no kernel (`EEMPTY`/`EFULL`), laco de
  espera em userland alternando com SYS_YIELD. Nada dorme escondido.

## Problemas conhecidos

Este e um projeto educacional em evolucao — e parte do valor esta nos bugs
documentados:

1. **Corrupcao intermitente de contexto em modo preemptivo**: apos alguns
   segundos de rotacao, uma task pode ser retomada com frame zerado
   (`EIP=0`) ou opcode invalido (#UD em endereco valido). Forense completa
   em `tools/diff_all.ps1` + dumps QMP mostra as imagens de todos os
   processos integrais no momento do crash — a corrupcao esta no caminho
   de salvar/restaurar contexto sob preempcao, nao nas imagens.
2. **`ls`/`cat` instaveis** pelo mesmo motivo (o fs_server responde, mas a
   resposta pode se perder quando o crash acima acontece).
3. **Escalonamento cooperativo** (SYS_YIELD apenas) funciona e e mais
   estavel; o interruptor esta em `kernel/idt.c`
   (`microos_preempt_enabled`).

Exercicios sugeridos para quem continuar o projeto: diagnosticar o bug 1 com
watchpoints no gdbstub do QEMU; implementar bloqueio real no kernel (estado
BLOCKED + wake); adicionar escrita ao ramfs (overlay em RAM); ABNT2 no
kbd_server; higher-half kernel.

## Licenca

MIT — veja [LICENSE](LICENSE).
