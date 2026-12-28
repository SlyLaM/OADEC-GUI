$ErrorActionPreference = "Stop"
$env:QT_QPA_PLATFORM = "offscreen"
$exe = Resolve-Path "build/Release/OADEC-GUI.exe"
New-Item -ItemType Directory -Force dist | Out-Null
Copy-Item $exe dist/
windeployqt --release --no-translations --no-compiler-runtime dist/OADEC-GUI.exe
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed: $LASTEXITCODE" }
New-Item -ItemType Directory -Force dist/tools | Out-Null
Copy-Item bundled-tools/*.exe dist/tools/
# App-local MSVC CRT for both the Qt GUI and the Rust helper in dist/tools.
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio/Installer/vswhere.exe"
$vs = & $vswhere -latest -products '*' -property installationPath | Select-Object -First 1
if (-not $vs) { throw "Cannot locate Visual Studio redistributable directories" }
$crt = Get-ChildItem (Join-Path $vs "VC/Redist/MSVC") -Directory |
    Sort-Object { [version] $_.Name } -Descending |
    ForEach-Object { Join-Path $_.FullName "x64/Microsoft.VC143.CRT" } |
    Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $crt) { throw "Cannot locate the x64 MSVC CRT for app-local deployment" }
Copy-Item (Join-Path $crt "*.dll") dist/
Copy-Item (Join-Path $crt "*.dll") dist/tools/

foreach ($flag in @("--verify-bundled-tools", "--smoke-test")) {
    $app = Start-Process -FilePath (Resolve-Path "dist/OADEC-GUI.exe") -ArgumentList $flag -Wait -PassThru
    if ($app.ExitCode -ne 0) { throw "GUI check $flag failed: $($app.ExitCode)" }
}
Copy-Item README.md,LICENSE dist/
Copy-Item third-party/* dist/
Copy-Item bundled-sources dist/sources -Recurse
New-Item -ItemType Directory -Force dist/sources/build-scripts | Out-Null
Copy-Item scripts/build-oadec.sh,scripts/build-ffmpeg.sh,scripts/test-bundled-tools.py,scripts/package-windows.ps1,.github/actions/bundle-tools/action.yml dist/sources/build-scripts/
Compress-Archive -Path dist/* -DestinationPath OADEC-GUI-Windows-x64.zip
