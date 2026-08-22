# =============================================================================
# MicroOS - test.ps1
# Teste automatizado headless: boota o kernel sem janela, captura o serial,
# mata o QEMU apos alguns segundos e valida marcos do boot.
# =============================================================================
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $MyInvocation.MyCommand.Path)

if (-not (Test-Path build/kernel.elf)) { throw 'kernel nao compilado; rode build.ps1' }

$qemu = Get-Command qemu-system-i386 -ErrorAction SilentlyContinue
$qexe = if ($qemu) { $qemu.Source } else { "$env:ProgramFiles\qemu\qemu-system-i386.exe" }

# IMPORTANTE: caminho RELATIVO — o parser de `-serial file:` do QEMU quebra
# com os dois-pontos de um caminho absoluto do Windows (C:\...).
$log = 'build/test_serial.log'
Remove-Item $log -ErrorAction SilentlyContinue

$p = Start-Process -FilePath $qexe `
     -ArgumentList '-m','128M','-kernel','build/kernel.elf',
                   '-display','none',"-serial","file:$log",'-no-reboot' `
     -PassThru -WindowStyle Hidden
Start-Sleep -Seconds 12
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; $killed = $true }

$txt = Get-Content $log -Raw -ErrorAction SilentlyContinue
$fail = 0
foreach ($marco in @(
    '[boot] GDT/IDT/PIC ok',
    '[pmm]',
    '[vmm] paginacao ativa',
    '[boot] selftests: PASS',
    '[boot] init lancado como PID',
    '[boot] MicroOS pronto',
    '[fs] servidor de arquivos pronto'
)) {
    # ATENCAO: usar .Contains() — os colchetes dos marcadores sao curingas
    # para o operador -like e nunca casariam com o texto literal!
    if ($txt -and $txt.Contains($marco)) {
        Write-Host ("  PASS  {0}" -f $marco) -ForegroundColor Green
    } else {
        Write-Host ("  FAIL  {0}" -f $marco) -ForegroundColor Red
        $fail++
    }
}

if ($txt -match 'EXCECAO DE CPU|PANIC') {
    Write-Host '  FAIL  kernel entrou em panic/excecao' -ForegroundColor Red
    $fail++
}

if ($fail -eq 0) {
    Write-Host "`nTESTE COMPLETO: TODOS OS MARCOS OK" -ForegroundColor Green
    exit 0
} else {
    Write-Host "`nTESTE FALHOU ($fail marcoss ausentes). Serial completo:" -ForegroundColor Red
    Write-Host $txt
    exit 1
}
