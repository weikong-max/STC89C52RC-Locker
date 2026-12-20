param([string]$KeilPath='C:\Keil_v5\UV4\UV4.exe')
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    foreach ($d in 'Objects','Listings','logs') {
        New-Item -ItemType Directory -Path $d -Force | Out-Null
    }
    $proc=Start-Process -FilePath $KeilPath -ArgumentList '-r lcd_keypad_test.uvproj -t LCD_KEYPAD_12T -o logs\keil.txt' -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -PassThru
    if (!$proc.WaitForExit(45000)) {throw 'uVision build has not exited. Check the IDE.'}
    $log=Join-Path $PSScriptRoot 'Objects\lcd_keypad_test.build_log.htm'
    if(Test-Path -LiteralPath $log) {
        # Strip the local license line before sharing the generated HTML.
        $enc=[Text.Encoding]::GetEncoding(28591)
        $body=[IO.File]::ReadAllText($log,$enc)
        [IO.File]::WriteAllText($log,($body -replace '(?m)^License Information:.*','[local license details omitted]'),$enc)
    }
    Write-Output "uVision exit $($proc.ExitCode)"
    Get-Content -LiteralPath .\logs\keil.txt
    if ($proc.ExitCode -ne 0) {throw 'See logs\keil.txt'}
    Get-FileHash .\Objects\lcd_keypad_test.hex
} finally {
    Pop-Location
}
