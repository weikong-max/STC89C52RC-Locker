param([string]$Compiler='gcc.exe')
$ErrorActionPreference='Stop'
$oldPath=$env:Path
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    $cc=(Get-Command $Compiler -CommandType Application).Source
    $env:Path=(Split-Path $cc)+';'+$env:Path
    New-Item -ItemType Directory -Path logs -Force | Out-Null
    $work=New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ('seg8-'+[guid]::NewGuid()))
    $emulation=Join-Path $work.FullName 'hex.exe'
    & $cc -std=c99 -O2 -Itests/emu8051 tests/test_hex.c tests/emu8051/core.c tests/emu8051/opcodes.c tests/emu8051/disasm.c -o $emulation
    if ($LASTEXITCODE) {throw 'Emulator build failed'}
    & $emulation Objects/Seg8_Diag_12T.hex | Tee-Object logs/hex_execution.txt
    if ($LASTEXITCODE) {throw 'HEX test failed'}
    Get-FileHash .\Objects\Seg8_Diag_12T.hex
} finally {
    if ($emulation -and (Test-Path -LiteralPath $emulation)) { Remove-Item -LiteralPath $emulation }
    if ($work -and !(Get-ChildItem -Force -LiteralPath $work.FullName)) { [IO.Directory]::Delete($work.FullName) }
    $env:Path=$oldPath
    Pop-Location
}
