# MicroOS - tools/parse_keys.ps1: le a fila de teclado do kernel no dump
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $MyInvocation.MyCommand.Path)
$ram = [IO.File]::ReadAllBytes('build/ram_low.bin')   # base PA 0x100000

function R1([long]$pa) { $ram[[int]($pa - 0x100000)] }

$count = R1 0x10e8fc
$tail  = R1 0x10e8fd
$head  = R1 0x10e8fe
("key_count={0} tail={1} head={2}" -f $count, $tail, $head)

if ($count -gt 0) {
    $s = ''
    for ($i = 0; $i -lt [Math]::Min($count, 24); $i++) {
        $slot = (($head + $i) % 64) * 40
        $s += '{0:x2} ' -f (R1 (0x10e900 + $slot + 12))
    }
    ("scancodos: " + $s)
} else {
    "FILA VAZIA - IRQ1/shim nao entregou as teclas"
}
