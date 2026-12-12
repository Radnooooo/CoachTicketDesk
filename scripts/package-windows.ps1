param([Parameter(Mandatory=$true)][string]$QtRoot)
$ErrorActionPreference = "Stop"
$stage = Join-Path ([System.IO.Path]::GetTempPath()) ("coach-" + [Guid]::NewGuid())
New-Item -ItemType Directory -Path $stage | Out-Null
New-Item -ItemType Directory -Force -Path out | Out-Null
Copy-Item build/Release/CoachTicketDesk.exe $stage
$exe = Join-Path $stage "CoachTicketDesk.exe"
& "$QtRoot/bin/windeployqt.exe" --release --no-compiler-runtime --no-translations --no-opengl-sw $exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --install build --config Release --prefix $stage --component Runtime
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
foreach ($file in @("msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll", "Qt6Widgets.dll", "platforms/qwindows.dll")) {
    if (!(Test-Path (Join-Path $stage $file))) { throw "Missing runtime file $file" }
}
$zip = "out/CoachTicketDesk-Windows.zip"
Compress-Archive -Path "$stage/*" -DestinationPath $zip -Force
Expand-Archive -Path $zip -DestinationPath "$stage/check"
$result = Start-Process -FilePath "$stage/check/CoachTicketDesk.exe" -ArgumentList '--smoke' -Wait -PassThru
if ($result.ExitCode -ne 0) { exit $result.ExitCode }
Remove-Item -LiteralPath $stage -Recurse -Force
Write-Output "Verified $zip"
