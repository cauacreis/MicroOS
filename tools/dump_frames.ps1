# MicroOS - tools/dump_frames.ps1: despeja frames regs_t lado a lado
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $MyInvocation.MyCommand.Path)
$heap = [IO.File]::ReadAllBytes('build/ram_0x800000.bin')

function DumpFrame([string]$label, [long]$ctx) {
    ("{0} @0x{1:x}:" -f $label, $ctx)
    for ($row = 0; $row -lt 5; $row++) {
        $hex = ''
        for ($j = 0; $j -lt 20; $j++) {
            $hex += '{0:x2} ' -f $heap[[int]($ctx + $row * 20 + $j - 0x800000)]
        }
        ("  +{0:d3}: {1}" -f ($row * 20), $hex)
    }
}

DumpFrame 'INIT (zumbi)  ' 0x800fbc
DumpFrame 'FS   (rodando)' 0x801fc4
