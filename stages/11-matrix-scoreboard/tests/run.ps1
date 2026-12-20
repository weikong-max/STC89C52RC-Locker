param([string]$Compiler='gcc.exe')
$ErrorActionPreference='Stop'
$oldPath=$env:Path
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    $cc=(Get-Command $Compiler -CommandType Application).Source
    $env:Path=(Split-Path $cc)+';'+$env:Path
    New-Item -ItemType Directory -Path logs -Force | Out-Null
    $work=New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ('score-'+[guid]::NewGuid()))
    $emulation=Join-Path $work.FullName 'hex.exe'
    & $cc -std=c99 -O2 -Itests/emu8051 tests/test_hex.c tests/emu8051/core.c tests/emu8051/opcodes.c tests/emu8051/disasm.c -o $emulation
    if ($LASTEXITCODE) {throw 'Emulator build failed'}
    & py -X utf8 tests/check_pins.py
    if ($LASTEXITCODE) {throw "Matrix check failed"}
    & py -X utf8 tests/check_pcb.py
    if ($LASTEXITCODE) {throw 'Pin check failed'}
    $native=Join-Path $work.FullName 'score.exe'
    & $cc -std=c99 -Wall -Wextra -Werror -O2 -DHOST_TEST -Isrc tests/test_logic.c src/score.c -o $native
    if ($LASTEXITCODE) {throw 'Host build failed'}
    & $native | Tee-Object logs/logic.txt
    if ($LASTEXITCODE) {throw 'Logic failed'}
    & $emulation Objects/ScoreMatrix_12T.hex | Tee-Object logs/hex_execution.txt
    if ($LASTEXITCODE) {throw 'HEX test failed'}
} finally {
    if ($native -and (Test-Path -LiteralPath $native)) { Remove-Item -LiteralPath $native }
    if ($emulation -and (Test-Path -LiteralPath $emulation)) { Remove-Item -LiteralPath $emulation }
    if ($work -and !(Get-ChildItem -Force -LiteralPath $work.FullName)) { [IO.Directory]::Delete($work.FullName) }
    $env:Path=$oldPath
    Pop-Location
}
