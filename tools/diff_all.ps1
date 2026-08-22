# MicroOS - tools/diff_all.ps1
# Compara a imagem carregada de TODAS as tasks contra seus .bin.
$ErrorActionPreference = 'Stop'
$root = Split-Path (Split-Path $MyInvocation.MyCommand.Path)
Set-Location $root
$low = [IO.File]::ReadAllBytes('build/ram_0x100000.bin')

function R1([long]$pa) { if ($pa -lt 0x700000) { $low[[int]($pa - 0x100000)] } else { 0 } }
function R4([long]$pa) {
    if ($pa -lt 0x6FF000) { [BitConverter]::ToUInt32($low, [int]($pa - 0x100000)) } else { 0 }
}

$tb = 0x11f314
for ($i = 0; $i -lt 5; $i++) {
    $t = $tb + $i * 10348
    $name = ''
    for ($c = 0; $c -lt 16; $c++) { $ch = R1 ($t + $c); if ($ch -eq 0) { break }; $name += [char]$ch }
    $st = R4 ($t + 20)
    if ($st -eq 0) { continue }

    $pd = R4 ($t + 24)
    $pt = if ($pd) { (R4 ($pd + 1024)) -band 0xFFFFF000 } else { 0 }
    $binFile = "build/$name.bin"

    ("{0} (slot {1}, state {2}):" -f $name, $i, $st)

    if (-not (Test-Path $binFile)) { "   sem .bin"; continue }
    $bin = [IO.File]::ReadAllBytes($binFile)
    $total = 0
    for ($p = 0; $p -lt 18; $p++) {
        $pte = R4 ($pt + $p * 4)
        if (-not ($pte -band 1)) { continue }
        $fr = $pte -band 0xFFFFF000
        $mis = 0; $firstOff = -1; $firstGot = 0; $firstWant = 0
        for ($k = 0; $k -lt 4096; $k++) {
            $off = $p * 4096 + $k
            if ($off -ge $bin.Length) { break }
            $got = R1 ($fr + $k)
            if ($got -ne $bin[$off]) {
                $mis++
                if ($firstOff -lt 0) {
                    $firstOff = $off; $firstGot = $got; $firstWant = $bin[$off]
                }
            }
        }
        if ($mis -gt 0) {
            ("   pte[{0}] frame=0x{1:x}: {2} divergentes | primeiro @bin+{3}: got={4:x2} want={5:x2}" -f `
                $p, $fr, $mis, $firstOff, $firstGot, $firstWant)
        }
        $total += $mis
    }
    ("   TOTAL divergentes: {0}" -f $total)
}
