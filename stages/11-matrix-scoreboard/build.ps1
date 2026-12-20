param([string]$KeilPath='C:\Keil_v5\UV4\UV4.exe')
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    foreach ($d in 'Objects','Listings','logs') {
        New-Item -ItemType Directory -Path $d -Force | Out-Null
    }
    $folder='Objects'
    $name='ScoreMatrix_12T'
    $target='MATRIX_12T'
    $proc=Start-Process -FilePath $KeilPath -ArgumentList "-r ScoreMatrix51.uvproj -t $target -o logs\$name.txt" -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -PassThru
    if (!$proc.WaitForExit(45000)) {throw 'uVision build has not exited. Check the IDE.'}
    $log=Join-Path $PSScriptRoot "$folder\$name.build_log.htm"
    if(Test-Path -LiteralPath $log) {
        # Strip the local license line before sharing the generated HTML.
        $enc=[Text.Encoding]::GetEncoding(28591)
        $body=[IO.File]::ReadAllText($log,$enc)
        [IO.File]::WriteAllText($log,($body -replace '(?m)^License Information:.*','[local license details omitted]'),$enc)
    }
    Write-Output "uVision exit $($proc.ExitCode)"
    Get-Content -LiteralPath ".\logs\$name.txt"
    if ($proc.ExitCode -ne 0) {throw "See logs\$name.txt"}
    Get-FileHash ".\$folder\$name.hex"
} finally {
    Pop-Location
}
