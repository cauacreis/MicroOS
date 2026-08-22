# =============================================================================
# MicroOS - tools/analyze_ram.ps1
# Pos-mortem: caminha pelas estruturas do kernel nos dumps de RAM e compara
# a imagem carregada de cada task com o .bin original.
# =============================================================================
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $MyInvocation.MyCommand.Path)

$low  = [IO.File]::ReadAllBytes('build/ram_0x100000.bin')   # PA 0x100000..
$heap = [IO.File]::ReadAllBytes('build/ram_0x800000.bin')   # PA 0x800000..

function R4([long]$pa) {
    if     ($pa -ge 0x100000 -and $pa -lt 0x800000) { [BitConverter]::ToUInt32($low,  [int]($pa - 0x100000)) }
    elseif ($pa -ge 0x800000 -and $pa -lt 0x900000) { [BitConverter]::ToUInt32($heap, [int]($pa - 0x800000)) }
    else { 0 }
}
function R1([long]$pa) {
    if     ($pa -ge 0x100000 -and $pa -lt 0x800000) { $low[[int]($pa - 0x100000)] }
    elseif ($pa -ge 0x800000 -and $pa -lt 0x900000) { $heap[[int]($pa - 0x800000)] }
    else { 0 }
}
function HexAt([long]$pa, [int]$n) {
    $s = ''
    for ($i = 0; $i -lt $n; $i++) { $s += '{0:x2}' -f (R1 ($pa + $i)) }
    $s
}

"current_task = 0x{0:x}" -f (R4 0x11f310)
$tb = 0x11f314
for ($i = 0; $i -lt 5; $i++) {
    $t = $tb + $i * 10348
    $name = ''
    for ($c = 0; $c -lt 16; $c++) { $ch = R1 ($t + $c); if ($ch -eq 0) { break }; $name += [char]$ch }
    $st = R4 ($t + 20)
    if ($st -eq 0) { continue }
    $ctx = R4 ($t + 32)
    ("task[{0}] {1} pid={2} state={3} ctx=0x{4:x}" -f $i, $name, (R4 ($t+16)), $st, $ctx)
    if ($ctx) {
        ("   frame: eip=0x{0:x} eax={1} ebx={2} uesp=0x{3:x}" -f (R4 ($ctx+56)), (R4 ($ctx+44)), (R4 ($ctx+32)), (R4 ($ctx+68)))
    }

    # compara imagem carregada vs .bin
    $pd = R4 ($t + 24)
    if ($pd -and (R4 ($pd + 1024))) {
        $pt = (R4 ($pd + 1024)) -band 0xFFFFF000
        $binFile = "build/$name.bin"
        if (Test-Path $binFile) {
            $bin = [IO.File]::ReadAllBytes($binFile)
            $mismatch = 0
            for ($p = 0; $p -lt 17; $p++) {
                $pte = R4 ($pt + $p * 4)
                if (-not ($pte -band 1)) { continue }
                $fr = $pte -band 0xFFFFF000
                for ($k = 0; $k -lt 4096; $k++) {
                    $off = $p * 4096 + $k
                    if ($off -ge $bin.Length) { break }
                    if ((R1 ($fr + $k)) -ne $bin[$off]) { $mismatch++ }
                }
            }
            ("   imagem vs {0}: {1} bytes divergentes" -f $binFile, $mismatch)
        }
    }
}
