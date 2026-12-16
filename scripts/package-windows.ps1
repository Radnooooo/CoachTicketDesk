# Build the Windows preset before packaging. Only desktop, console, runtime
# dependencies and instructions go into this optional local demonstration ZIP.
param([Parameter(Mandatory=$true)][string]$QtRoot)
$ErrorActionPreference = "Stop"
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$tool = (Resolve-Path -LiteralPath (Join-Path $QtRoot 'bin/windeployqt.exe')).Path
$version = [regex]::Match((Get-Content -LiteralPath (Join-Path $root 'CMakeLists.txt') -Raw),
    'project\(CoachTicketDesk VERSION ([\d.]+)').Groups[1].Value
if (!$version) { throw 'Missing project version' }
Push-Location -LiteralPath $root
try {
    # Fresh staging makes the bundle independent of old build DLLs and user profiles.
    $job = Join-Path $root ("build/package-" + [guid]::NewGuid().ToString("N").Substring(0,8))
    $stage = Join-Path $job "CoachTicketDesk"
    $check = Join-Path $job "check"
    New-Item -ItemType Directory -Path $stage -Force | Out-Null
    New-Item -ItemType Directory -Path 'out' -Force | Out-Null
    foreach ($name in @("CoachTicketDesk.exe","coach_cli.exe")) {
        Copy-Item -LiteralPath (Join-Path "build/Release" $name) -Destination $stage
    }
    Copy-Item -LiteralPath 'docs/quickstart.zh-CN.md' -Destination $stage
    & $tool --release --no-compiler-runtime --no-translations --no-opengl-sw (Join-Path $stage 'CoachTicketDesk.exe')
    if ($LASTEXITCODE) { throw 'windeployqt failed' }
    cmake --install build --config Release --prefix $stage --component Runtime
    if ($LASTEXITCODE) { throw 'MSVC runtime installation failed' }
    foreach ($file in @("msvcp140.dll","vcruntime140.dll","vcruntime140_1.dll","Qt6Widgets.dll","Qt6Network.dll","platforms/qwindows.dll")) {
        if (!(Test-Path -LiteralPath (Join-Path $stage $file))) { throw "Missing runtime file $file" }
    }
    $zip = Join-Path $root "out/CoachTicketDesk-$version-Windows-x64.zip"
    Compress-Archive -LiteralPath $stage -DestinationPath $zip -Force
    Expand-Archive -LiteralPath $zip -DestinationPath $check
    $extracted = Join-Path $check 'CoachTicketDesk'
    $savedPath = $env:Path
    try {
        # Do not allow an installed Qt SDK or a developer console to mask missing files.
        $env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
        $smoke = Start-Process -FilePath (Join-Path $extracted 'CoachTicketDesk.exe') -WorkingDirectory $extracted -ArgumentList '--smoke' -WindowStyle Hidden -PassThru
        if (!$smoke.WaitForExit(30000)) { throw 'Extracted GUI did not finish the startup test' }
        if ($smoke.ExitCode -ne 0) { throw "Extracted GUI returned $($smoke.ExitCode)" }
        $result = @("2","D01","0") | & (Join-Path $extracted 'coach_cli.exe') --practice
        if ($LASTEXITCODE -ne 0 -or !($result -match 'D01')) { throw 'Extracted console failed' }
    } finally { $env:Path = $savedPath }
    Write-Output "Verified $zip"
} finally { Pop-Location }
