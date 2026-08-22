# =============================================================================
# MicroOS - tools/e2e_full.ps1
# Teste ponta-a-ponta em uma unica sessao QMP:
#   boot -> aguarda shell -> injeta teclas -> pmemsave da RAM baixa -> quit
# =============================================================================
param(
    [string]$QmpPort = "4445",
    [string[]]$Keys = @('a', 'j', 'u', 'd', 'a', 'ret')
)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $MyInvocation.MyCommand.Path)

$client = New-Object Net.Sockets.TcpClient('127.0.0.1', $QmpPort)
$stream = $client.GetStream()
$buffer = New-Object byte[] 262144

function Read-Qmp {
    Start-Sleep -Milliseconds 250
    while ($stream.DataAvailable) {
        $n = $stream.Read($buffer, 0, $buffer.Length)
        Write-Host ("  qmp< " + [Text.Encoding]::ASCII.GetString($buffer, 0, $n).Trim())
    }
}

Read-Qmp | Out-Null
$writer = New-Object IO.StreamWriter($stream)
$writer.AutoFlush = $true
$writer.NewLine = [char]10

$writer.WriteLine('{"execute":"qmp_capabilities"}')
Read-Qmp | Out-Null

Write-Host "enviando teclas..."
foreach ($k in $Keys) {
    $writer.WriteLine(('{{"execute":"human-monitor-command","arguments":{{"command-line":"sendkey {0}"}}}}' -f $k))
    Start-Sleep -Milliseconds 150
}
Read-Qmp | Out-Null

Start-Sleep -Seconds 3

Write-Host "pmemsave..."
$writer.WriteLine('{"execute":"pmemsave","arguments":{"val":1048576,"size":6291456,"filename":"build/ram_low.bin"}}')
Start-Sleep -Seconds 2
Read-Qmp | Out-Null

$writer.WriteLine('{"execute":"quit"}')
Start-Sleep -Milliseconds 500
$client.Close()
Write-Host "ok."
