# =============================================================================
# MicroOS - tools/qmp_dump.ps1
# Conecta no QMP do QEMU (tcp:4444), aguarda o boot atingir o estado de
# interesse e despeja regioes de memoria fisica via pmemsave para analise
# pos-mortem fora da VM.
#
# Uso: qmp_dump.ps1 <hex_addr:hex_size> [<hex_addr:hex_size> ...]
# Saida: build/ram_<addr>.bin
# =============================================================================
param(
    [Parameter(Mandatory = $true, ValueFromRemainingArguments = $true)]
    [string[]]$Ranges,
    [string]$QmpPort = "4444"
)
$ErrorActionPreference = 'Stop'

$client = New-Object Net.Sockets.TcpClient('127.0.0.1', $QmpPort)
$stream = $client.GetStream()
$buffer = New-Object byte[] 262144

function Read-Qmp {
    Start-Sleep -Milliseconds 400
    while ($stream.DataAvailable) {
        $n = $stream.Read($buffer, 0, $buffer.Length)
        Write-Host ("  qmp< " + [Text.Encoding]::ASCII.GetString($buffer, 0, $n).Trim())
    }
}

Read-Qmp | Out-Null                                    # greeting

$writer = New-Object IO.StreamWriter($stream)
$writer.AutoFlush = $true
$writer.NewLine = [char]10

$writer.WriteLine('{"execute":"qmp_capabilities"}')
Read-Qmp | Out-Null

Write-Host "aguardando 7s para o kernel alcancar o estado de interesse..."
Start-Sleep -Seconds 7

foreach ($range in $Ranges) {
    $parts = $range -split ':'
    $val  = [Convert]::ToInt64($parts[0], 16)
    $size = [Convert]::ToInt64($parts[1], 16)
    $file = "build/ram_$($parts[0]).bin"
    $cmd  = '{{"execute":"pmemsave","arguments":{{"val":{0},"size":{1},"filename":"{2}"}}}}' -f $val, $size, ($file -replace '\\', '/')
    Write-Host "pmemsave $($parts[0]) x$($parts[1]) -> $file"
    $writer.WriteLine($cmd)
    Start-Sleep -Milliseconds 1200
    Read-Qmp | Out-Null
}

$writer.WriteLine('{"execute":"quit"}')
Start-Sleep -Milliseconds 600
$client.Close()
Write-Host "dumps concluidos."
