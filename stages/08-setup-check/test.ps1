param([string]$Compiler='gcc.exe')
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
$oldPath=$env:Path
try {
 $Compiler=(Get-Command $Compiler -CommandType Application).Source
 $env:Path=(Split-Path $Compiler)+';'+$oldPath
 $exe=Join-Path ([IO.Path]::GetTempPath()) ('setupcheck-'+[guid]::NewGuid()+'.exe')
 & $Compiler -std=c99 -O2 -Itests/emu8051 tests/check.c tests/emu8051/core.c tests/emu8051/opcodes.c tests/emu8051/disasm.c -o $exe
 if($LASTEXITCODE){throw 'Build failed'}
 & $exe | Tee-Object logs/check.txt
 if($LASTEXITCODE){throw 'Test failed'}
} finally { $env:Path=$oldPath; Pop-Location; if(Test-Path -LiteralPath $exe){Remove-Item -LiteralPath $exe} }
