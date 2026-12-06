$ErrorActionPreference = 'Stop'
$archive = Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid().ToString() + '.zip')
try {
    Invoke-WebRequest -Uri 'https://github.com/Kelw1n/TweakGrid/releases/download/v0.12.2/TweakGrid-v0.12.2-Assets.zip' -OutFile $archive
    if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne '8221f77eb585bc412c3b12ec08625ba8435d55a41efb84916c2ef7700eb47413') { throw 'Asset archive SHA-256 mismatch.' }
    Expand-Archive -LiteralPath $archive -DestinationPath $PSScriptRoot -Force
} finally {
    if (Test-Path -LiteralPath $archive) { Remove-Item -LiteralPath $archive }
}
