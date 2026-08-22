# =============================================================================
# MicroOS - tools/e2e_keys.ps1
# Teste ponta-a-ponta do caminho de teclado SEM interacao humana:
#
#   QEMU (serial em arquivo) + QMP (tcp:4445)
#   -> aguarda o shell subir
#   -> injeta teclas PS/2 via `sendkey` do monitor humano
#   -> o caminho completo e exercitado:
#        IRQ1 -> shim kernel -> KEY_PORT(15) -> kbd_server (ring3)
#        -> traducao scancode->ASCII -> SHELL_PORT(2) -> shell
#        -> comando executado -> saida via SYS_PUTCHAR -> serial
#
# Uso: e2e_keys.ps1 <teclas separadas por espaco>  (padrao: a j u d a ret)
# =============================================================================
param(
    [string]$Keys = "",
    [string]$QmpPort = "4445",
    [switch]$NoQuit
)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $MyInvocation.MyCommand.Path)
$keyList = if ($Keys.Trim()) { $Keys -split '\s+' } else { @('a', 'j', 'u', 'd', 'a', 'ret') }

function Read-Qmp($stream, $buffer) {
    Start-Sleep -Milliseconds 250
    while ($stream.DataAvailable) {
        $n = $stream.Read($buffer, 0, $buffer.Length)
        Write-Host ("  qmp< " + [Text.Encoding]::ASCII.GetString($buffer, 0, $n).Trim())
    }
}

$client = New-Object Net.Sockets.TcpClient('127.0.0.1', $QmpPort)
$stream = $client.GetStream()
$buffer = New-Object byte[] 65536
Read-Qmp $stream $buffer | Out-Null

$writer = New-Object IO.StreamWriter($stream)
$writer.AutoFlush = $true
$writer.NewLine = [char]10

$writer.WriteLine('{"execute":"qmp_capabilities"}')
Read-Qmp $stream $buffer | Out-Null

foreach ($k in $keyList) {
    $cmd = '{"execute":"human-monitor-command","arguments":{"command-line":"sendkey ' + $k + '"}}'
    $writer.WriteLine($cmd)
    Start-Sleep -Milliseconds 150
    Read-Qmp $stream $buffer | Out-Null
}

Start-Sleep -Seconds 3
if (-not $NoQuit) {
    $writer.WriteLine('{"execute":"quit"}')
    Start-Sleep -Milliseconds 500
}
$client.Close()
Write-Host "teclas enviadas: $($Keys -join ' ')"
