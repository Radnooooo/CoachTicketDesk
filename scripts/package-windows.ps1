param([Parameter(Mandatory=$true)][string]$QtRoot)
$ErrorActionPreference = "Stop"
$stage = Join-Path ([System.IO.Path]::GetTempPath()) ("coach-" + [Guid]::NewGuid())
New-Item -ItemType Directory -Path $stage | Out-Null
New-Item -ItemType Directory -Force -Path out | Out-Null
Copy-Item build/Release/CoachTicketDesk.exe $stage
$exe = Join-Path $stage "CoachTicketDesk.exe"
& "$QtRoot/bin/windeployqt.exe" --release --no-translations --no-opengl-sw $exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$zip = "out/CoachTicketDesk-Windows.zip"
Compress-Archive -Path "$stage/*" -DestinationPath $zip -Force
Expand-Archive -Path $zip -DestinationPath "$stage/check"
$result = Start-Process -FilePath "$stage/check/CoachTicketDesk.exe" -ArgumentList '--smoke' -Wait -PassThru
if ($result.ExitCode -ne 0) { exit $result.ExitCode }
Write-Output "Verified $zip"
