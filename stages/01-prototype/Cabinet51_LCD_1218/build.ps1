param([string]$UV = 'C:\Keil_v5\UV4\UV4.exe')
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
foreach ($dir in 'logs','Objects','Listings') {
    if (-not (Test-Path -LiteralPath $dir)) {
        New-Item -ItemType Directory -Path $dir | Out-Null
    }
}
$log = 'logs\keil.txt'
$start = (Get-Date).AddSeconds(-2)
$process = Start-Process -FilePath $UV -ArgumentList '-r Cabinet51.uvproj -t LCD_P2_12T -o logs\keil.txt' -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -Wait -PassThru
# Remove personal license information in the IDE-generated HTML log.
$html = 'Objects\Cabinet51_P2_12T.build_log.htm'
if (Test-Path -LiteralPath $html) {
    $encoding = [System.Text.Encoding]::GetEncoding(28591)
    $fullPath = (Get-Item -LiteralPath $html).FullName
    $raw = [System.IO.File]::ReadAllText($fullPath, $encoding)
    [System.IO.File]::WriteAllText($fullPath, ($raw -replace '(?im)^License Information:.*','[license details omitted]'), $encoding)
}
if (Test-Path -LiteralPath $log) {Get-Content -LiteralPath $log}
$hex = 'Objects\Cabinet51_P2_12T.hex'
if ($process.ExitCode -ne 0 -or !(Test-Path -LiteralPath $hex) -or (Get-Item -LiteralPath $hex).LastWriteTime -lt $start) {
    throw "Rebuild failed or HEX stale. uVision exit $($process.ExitCode)"
}
Get-FileHash -LiteralPath $hex
