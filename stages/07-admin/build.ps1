param([string]$KeilPath='C:\Keil_v5\UV4\UV4.exe')
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    foreach($folder in 'SetupObj','SetupList','Objects','Listings','logs'){
        New-Item -ItemType Directory -Path $folder -Force | Out-Null
    }
    foreach($job in 'enroll_only','locker4_admin'){
        $target=$job.ToUpperInvariant()+'_12T'
        $dir=if($job -eq 'enroll_only'){'SetupObj'}else{'Objects'}
        $proc=Start-Process -FilePath $KeilPath -ArgumentList "-r locker4_admin.uvproj -t $target -o logs\$job.txt" -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -PassThru
        if (!$proc.WaitForExit(45000)){throw "Timeout $target"}
        $html=Join-Path $PSScriptRoot "$dir\$job.build_log.htm"
        if(Test-Path -LiteralPath $html) {
            $enc=[Text.Encoding]::GetEncoding(28591)
            $body=[IO.File]::ReadAllText($html,$enc)
            [IO.File]::WriteAllText($html,($body -replace '(?m)^License Information:.*','[local license details omitted]'),$enc)
        }
        Get-Content -LiteralPath ".\logs\$job.txt"
        if ($proc.ExitCode -ne 0){throw "See logs\$job.txt"}
        Get-FileHash -LiteralPath ".\$dir\$job.hex"
    }
} finally { Pop-Location }
