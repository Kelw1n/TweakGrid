param([string] $Executable = (Join-Path $PSScriptRoot 'TweakGrid.exe'))
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $Executable).Path
$failed = @()
foreach ($check in '--self-test','--self-test-ui','--verify-bundle','--verify-extraction','--verify-apps','--verify-nvidia-v4','--verify-winget') {
    $process = Start-Process -FilePath $exe -ArgumentList $check -WindowStyle Hidden -Wait -PassThru
    Write-Output "$check : $($process.ExitCode)"
    if ($process.ExitCode -ne 0) { $failed += $check }
}
if ($failed.Count) { throw "Failed: $($failed -join ', ')" }
