# Builds the setup and packs the release .7z: OneeChanZSetup.exe with recomplauncher.json beside it
# (RecompLauncher reads it from the top of the archive). Upload it to the setup-v<version> release:
# the setup builds the source at that tag when RecompLauncher runs it.
$ErrorActionPreference = 'Stop'
& cmd /c "`"$PSScriptRoot\build.bat`""
if ($LASTEXITCODE) { exit $LASTEXITCODE }
$version = [regex]::Match((Get-Content "$PSScriptRoot\OneeChanZSetup.cs" -Raw), 'Version = "([0-9.]+)"').Groups[1].Value
$archive = "$PSScriptRoot\OneeChanZSetup_v$version.7z"
if (Test-Path $archive) { Remove-Item $archive }  # 7-Zip adds to one that exists
& "$env:ProgramFiles\7-Zip\7z.exe" a -mx=9 $archive "$PSScriptRoot\OneeChanZSetup.exe" "$PSScriptRoot\..\recomplauncher.json" | Out-Null
if ($LASTEXITCODE) { exit $LASTEXITCODE }
Write-Host "Packed $archive"
