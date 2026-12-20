param([string]$Compiler='gcc.exe')
$ErrorActionPreference='Stop'
$oldPath=$env:Path
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    $cc=(Get-Command $Compiler -CommandType Application).Source
    $env:Path=(Split-Path $cc)+';'+$env:Path
    New-Item -ItemType Directory -Path logs -Force | Out-Null
    $work=New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ('locker4-'+[guid]::NewGuid()))
    $logic=Join-Path $work.FullName 'logic.exe'
    $emulation=Join-Path $work.FullName 'hex.exe'
    & $cc -std=c99 -O2 -Wall -Wextra -Werror -DHOST_TEST -Isrc src/locker.c src/display.c src/admin.c tests/test_logic.c -o $logic
    if ($LASTEXITCODE) {throw 'Native test build failed'}
    & $logic | Tee-Object logs/logic.txt
    if ($LASTEXITCODE) {throw 'Native tests failed'}
    & $cc -std=c99 -O2 -Itests/emu8051 tests/test_hex.c tests/emu8051/core.c tests/emu8051/opcodes.c tests/emu8051/disasm.c -o $emulation
    if ($LASTEXITCODE) {throw 'Emulator build failed'}
    & $emulation Objects/locker4_admin.hex SetupObj/enroll_only.hex rollback/locker4_full.hex | Tee-Object logs/hex_execution.txt
    if ($LASTEXITCODE) {throw 'HEX test failed'}
    Get-FileHash .\Objects\locker4_admin.hex
} finally {
    if ($logic -and (Test-Path -LiteralPath $logic)) { Remove-Item -LiteralPath $logic }
    if ($emulation -and (Test-Path -LiteralPath $emulation)) { Remove-Item -LiteralPath $emulation }
    if ($work -and !(Get-ChildItem -Force -LiteralPath $work.FullName)) { [IO.Directory]::Delete($work.FullName) }
    $env:Path=$oldPath
    Pop-Location
}
