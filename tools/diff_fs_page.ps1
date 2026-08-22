# MicroOS - tools/diff_fs_page.ps1
# Compara a imagem carregada do fs_server contra o .bin e mostra os bytes
# ao redor do ponto do #UD.
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $MyInvocation.MyCommand.Path)
$low = [IO.File]::ReadAllBytes('build/ram_0x100000.bin')   # PA 0x100000..

function R1([long]$pa) { if ($pa -lt 0x700000) { $low[[int]($pa - 0x100000)] } else { 0 } }
function R4([long]$pa) {
    if ($pa -lt 0x6FF000) { [BitConverter]::ToUInt32($low, [int]($pa - 0x100000)) } else { 0 }
}

# fs = slot 2 (init@0, idle@1, fs@2)
$t = 0x11f314 + 2 * 10348
$name = ''
for ($c = 0; $c -lt 16; $c++) { $ch = R1 ($t + $c); if ($ch -eq 0) { break }; $name += [char]$ch }
("PCB: name={0} state={1}" -f $name, (R4 ($t + 20)))

$pd = R4 ($t + 24)
$pt = (R4 ($pd + 1024)) -band 0xFFFFF000
$bin = [IO.File]::ReadAllBytes('build/fs_server.bin')

$mismatchTotal = 0
for ($p = 0; $p -lt 17; $p++) {
    $pte = R4 ($pt + $p * 4)
    if (-not ($pte -band 1)) { continue }
    $fr = $pte -band 0xFFFFF000
    $mis = 0
    for ($k = 0; $k -lt 4096; $k++) {
        $off = $p * 4096 + $k
        if ($off -ge $bin.Length) { break }
        if ((R1 ($fr + $k)) -ne $bin[$off]) { $mis++ }
    }
    ("pte[{0}] frame=0x{1:x}: {2} divergentes" -f $p, $fr, $mis)
    $mismatchTotal += $mis
}
("TOTAL: {0} bytes divergentes" -f $mismatchTotal)

# hex em volta de 0x3BD na pagina 0
$pte0 = R4 $pt
$fr0 = $pte0 -band 0xFFFFF000
$s1 = ''; $s2 = ''
for ($i = 0x3a8; $i -lt 0x3d8; $i++) {
    $s1 += '{0:x2} ' -f (R1 ($fr0 + $i))
    $s2 += '{0:x2} ' -f $bin[$i]
}
("RAM : " + $s1)
("BIN : " + $s2)
