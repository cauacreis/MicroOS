# =============================================================================
# MicroOS - run.ps1
# Boota o kernel no QEMU com janela (interativo: digite no shell do guest).
# O serial e espelhado em build/serial.log para depuracao.
# =============================================================================
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $MyInvocation.MyCommand.Path)

if (-not (Test-Path build/kernel.elf)) { throw 'kernel nao compilado; rode build.ps1' }

$qemu = Get-Command qemu-system-i386 -ErrorAction SilentlyContinue
$qexe = if ($qemu) { $qemu.Source } else { "$env:ProgramFiles\qemu\qemu-system-i386.exe" }

Write-Host "Booting MicroOS... feche a janela do QEMU para sair."
& $qexe -m 128M -kernel build/kernel.elf -serial file:build/serial.log -no-reboot
