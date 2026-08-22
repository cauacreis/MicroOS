# =============================================================================
# MicroOS - build.ps1  (Windows)
#
# Pipeline completo, sem make/nasm/grub:
#   1. clang --target=i386-none-elf compila kernel C + .S (GAS) em objetos ELF
#   2. idem para cada programa userland -> ld.lld flat @0x40000000 ->
#      llvm-objcopy -O binary -> *.bin
#   3. pack_initrd.ps1 junta bins + arquivos de texto -> initrd.img
#   4. initrd.S (.incbin) e montado e linkado DENTRO do kernel
#   5. ld.lld -T linker.ld produz build/kernel.elf pronto p/ `qemu -kernel`
#
# Requisitos: LLVM (clang, ld.lld, llvm-objcopy). QEMU so para rodar.
# =============================================================================
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $MyInvocation.MyCommand.Path)

function Find-Tool {
    param([string[]]$Names)
    foreach ($n in $Names) {
        $c = Get-Command $n -ErrorAction SilentlyContinue
        if ($c) { return $c.Source }
    }
    foreach ($base in @("$env:ProgramFiles\LLVM\bin", "${env:ProgramFiles(x86)}\LLVM\bin")) {
        foreach ($n in $Names) {
            $j = Join-Path $base "$n.exe"
            if (Test-Path $j) { return $j }
        }
    }
    throw "ferramenta nao encontrada: $($Names -join ', ')  (instale o LLVM)"
}

$clang   = Find-Tool @('clang')
$lld     = Find-Tool @('ld.lld')
$objcopy = Find-Tool @('llvm-objcopy')

New-Item -ItemType Directory -Force -Path build | Out-Null

$kFlags = @('--target=i386-none-elf',
            '-ffreestanding', '-nostdlibinc', '-fno-builtin',
            '-fno-pic', '-fno-pie', '-fno-stack-protector',
            '-mno-mmx', '-mno-sse', '-mno-sse2', '-msoft-float',
            '-Wall', '-Wextra', '-O2', '-g',
            '-Ikernel/include')

Write-Host "== [1/6] compilando kernel ==" -ForegroundColor Cyan
$kObjs = @()
$asmSources = @('kernel/boot/boot.S', 'kernel/interrupts.S')
$cSources   = Get-ChildItem kernel/*.c | ForEach-Object { $_.FullName.Replace('\','/') }
foreach ($src in ($asmSources + $cSources)) {
    $obj = 'build/' + ([IO.Path]::GetFileNameWithoutExtension($src)) + '.o'
    & $clang @kFlags -c $src -o $obj
    if ($LASTEXITCODE -ne 0) { throw "falhou: $src" }
    $kObjs += $obj
}

Write-Host "== [2/6] compilando userland ==" -ForegroundColor Cyan
& $clang @kFlags -Iuserspace/include -Os -c userspace/crt0.S   -o build/crt0.o
if ($LASTEXITCODE -ne 0) { throw 'crt0 falhou' }
& $clang @kFlags -Iuserspace/include -Os -c userspace/header.S -o build/header.o
if ($LASTEXITCODE -ne 0) { throw 'header.S falhou' }

$uFlags = @('--target=i386-none-elf',
            '-ffreestanding', '-nostdlibinc', '-fno-builtin',
            '-fno-pic', '-fno-pie', '-fno-stack-protector',
            '-mno-mmx', '-mno-sse', '-mno-sse2', '-msoft-float',
            '-Wall', '-Wextra', '-Os',
            '-Iuserspace/include')
$progs = @('init', 'idle', 'kbd_server', 'fs_server', 'shell')
$bins  = @()
foreach ($p in $progs) {
    & $clang @uFlags -c "userspace/$p.c"   -o "build/$p.o";    if ($LASTEXITCODE -ne 0) { throw "$p.c falhou" }
    & $clang @uFlags -c userspace/libmos.c -o build/libmos.o
    if ($LASTEXITCODE -ne 0) { throw 'libmos.c falhou' }
    & $lld -T userspace/user.ld -o "build/$p.elf" build/header.o build/crt0.o "build/$p.o" build/libmos.o
    if ($LASTEXITCODE -ne 0) { throw "link de $p falhou" }
    & $objcopy -O binary "build/$p.elf" "build/$p.bin"
    if ($LASTEXITCODE -ne 0) { throw "objcopy de $p falhou" }
    $bins += "build/$p.bin"
}

Write-Host "== [3/6] empacotando initrd ==" -ForegroundColor Cyan
$dataFiles = Get-ChildItem disk/* | ForEach-Object { $_.FullName }
powershell -NoProfile -ExecutionPolicy Bypass -File tools/pack_initrd.ps1 build/initrd.img (@($bins) + $dataFiles)
if ($LASTEXITCODE -ne 0) { throw 'pack_initrd falhou' }

Write-Host "== [4/6] embutindo initrd no kernel ==" -ForegroundColor Cyan
@"
.section .initrd,"a"
.global _binary_initrd_start
_binary_initrd_start:
.incbin "build/initrd.img"
.global _binary_initrd_end
_binary_initrd_end:
"@ | Set-Content -Encoding ASCII build/initrd_blob.S
& $clang @kFlags -c build/initrd_blob.S -o build/initrd_blob.o
if ($LASTEXITCODE -ne 0) { throw 'initrd_blob.S falhou' }
$kObjs += 'build/initrd_blob.o'

Write-Host "== [5/6] linkando kernel.elf ==" -ForegroundColor Cyan
& $lld -T kernel/linker.ld -o build/kernel.elf @kObjs
if ($LASTEXITCODE -ne 0) { throw 'link final falhou' }

Write-Host "== [6/6] ok ==" -ForegroundColor Green
$size = (Get-Item build/kernel.elf).Length
Write-Host ("build/kernel.elf gerado ({0:N0} bytes)." -f $size)
Write-Host "Rode com:  powershell -File run.ps1"
Write-Host "Ou teste:  powershell -File test.ps1"
