# MicroOS - tools/parse_ipc.ps1: estado de filas/globais das tasks no dump
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $MyInvocation.MyCommand.Path)
$ram = [IO.File]::ReadAllBytes('build/ram_low.bin')   # PA 0x100000..0x700000

function R1([long]$pa) {
    if ($pa -ge 0x100000 -and $pa -lt 0x700000) { $ram[[int]($pa - 0x100000)] } else { 0 }
}
function R4([long]$pa) {
    if ($pa -ge 0x100000 -and $pa -lt 0x6FF000) { [BitConverter]::ToUInt32($ram, [int]($pa - 0x100000)) } else { 0 }
}

$tb = 0x11f314
for ($i = 1; $i -le 3; $i++) {
    $t = $tb + $i * 10348
    $name = ''
    for ($c = 0; $c -lt 16; $c++) { $ch = R1 ($t + $c); if ($ch -eq 0) { break }; $name += [char]$ch }
    ("{0} (slot {1}):" -f $name, $i)
    for ($p = 0; $p -lt 16; $p++) {
        $pt = $t + 40 + $p * 644
        $cnt = R1 ($pt + 642)
        if ($cnt -gt 0) {
            $mtype = R4 ($pt + 4)
            ("   porta {0}: count={1} | msg0 type=0x{2:x} a={3} src={4}" -f $p, $cnt, $mtype, (R4 ($pt + 8)), (R4 $pt))
        }
    }
}

# shell_pid global do kbd (slot 3): imagem em USER_BASE -> pde[256]->pte[0]
$kbd = $tb + 3 * 10348
$pd  = R4 ($kbd + 24)
if ((R4 ($pd + 1024)) -band 1) {
    $pt = (R4 ($pd + 1024)) -band 0xFFFFF000
    $pte = R4 $pt
    if ($pte -band 1) {
        $frame = $pte -band 0xFFFFF000
        # offsets dos globals dentro da imagem (do desassembly): shell_pid @ 0x6d4
        ("kbd shell_pid global = {0}" -f (R4 ($frame + 0x6d4)))
        ("kbd shift     global = {0}" -f (R1  ($frame + 0x6d8)))
    } else { "kbd sem pte[0]" }
}
