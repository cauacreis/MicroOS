# =============================================================================
# MicroOS - tools/pack_initrd.ps1
# Empacota arquivos no formato initrd que o kernel le (ver initrd.h):
#
#   u32 magic='IRD!' | u32 count
#   count x { char name[16]; u32 flags; u32 size; u32 offset }
#   blobs em sequencia
#
# Uso: powershell -File pack_initrd.ps1 <saida.img> <arquivo> [<arquivo>...]
# Arquivos com extensao .bin viram EXEC (flag 1); todo o resto, DATA (flag 2).
# O nome gravado e apenas o basename (sem diretorios), ate 15 chars.
# =============================================================================
param(
    [Parameter(Mandatory = $true, Position = 0)] [string]$OutFile,
    [Parameter(Mandatory = $true, ValueFromRemainingArguments = $true)] [string[]]$Files
)
$ErrorActionPreference = 'Stop'

$entries = @()
foreach ($f in $Files) {
    $full  = Resolve-Path $f
    $bytes = [IO.File]::ReadAllBytes($full)
    $name  = [IO.Path]::GetFileName($full)
    # Convencao: executaveis (.bin) sao gravados SEM a extensao
    $flags = 2
    if ([IO.Path]::GetExtension($name) -ieq '.bin') {
        $name  = [IO.Path]::GetFileNameWithoutExtension($full)
        $flags = 1
    }
    if ($name.Length -gt 15) { throw "nome muito longo para initrd: $name" }
    Write-Host ("  + {0,-16} {1,6} bytes  flags={2}" -f $name, $bytes.Length, $flags)
    $entries += ,@($name, $flags, $bytes)
}

$headerBytes  = 8
$entryBytes   = 28                      # char[16] + u32 flags + u32 size + u32 off
$offset       = $headerBytes + $entryBytes * $entries.Count

$ms = New-Object IO.MemoryStream
$bw = New-Object IO.BinaryWriter($ms)

$bw.Write([uint32]0x21445249)           # INITRD_MAGIC 'IRD!'
$bw.Write([uint32]$entries.Count)

foreach ($e in $entries) {
    $nb = [Text.Encoding]::ASCII.GetBytes($e[0])
    $buf = New-Object byte[] 16
    [Array]::Copy($nb, $buf, $nb.Length)          # resto ja vem zerado
    $bw.Write($buf)
    $bw.Write([uint32]$e[1])                       # flags
    $bw.Write([uint32]$e[2].Length)                # size
    $bw.Write([uint32]$offset)                     # offset do blob
    $offset += $e[2].Length
}
foreach ($e in $entries) { $bw.Write($e[2]) }

[IO.File]::WriteAllBytes((Join-Path (Get-Location).Path $OutFile), $ms.ToArray())
Write-Host ("initrd gerado: {0} ({1} bytes, {2} entradas)" -f $OutFile, $ms.Length, $entries.Count)
