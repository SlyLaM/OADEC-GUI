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
$redistRoot = Join-Path $vs "VC/Redist/MSVC"
# VS 2022 may have numeric version directories AND a v143 alias/junction.
# Only parse numeric names as System.Version, then try the alias as fallback.
$versionDirs = Get-ChildItem $redistRoot -Directory |
    Where-Object { $_.Name -match '^\d+(\.\d+){1,3}
Copy-Item (Join-Path $crt "*.dll") dist/
Copy-Item (Join-Path $crt "*.dll") dist/tools/

# windeployqt normally only copies qwindows.dll. Package the offscreen plugin
# used by the non-interactive CI smoke checks as well.
$offscreen = Join-Path $env:QT_ROOT_DIR "plugins/platforms/qoffscreen.dll"
if (-not (Test-Path $offscreen)) { throw "Qt offscreen platform plugin not found: $offscreen" }
Copy-Item $offscreen dist/platforms/
$env:QT_PLUGIN_PATH = (Resolve-Path dist).Path
$env:QT_QPA_PLATFORM_PLUGIN_PATH = (Resolve-Path dist/platforms).Path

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
 } |
    Sort-Object { [version] $_.Name } -Descending
$crtCandidates = @($versionDirs | ForEach-Object {
    Join-Path $_.FullName "x64/Microsoft.VC143.CRT"
})
$crtCandidates += Join-Path $redistRoot "v143/x64/Microsoft.VC143.CRT"
$crt = $crtCandidates | Where-Object {
    (Test-Path (Join-Path $_ "vcruntime140.dll") -PathType Leaf) -and
    (Test-Path (Join-Path $_ "msvcp140.dll") -PathType Leaf)
} | Select-Object -First 1
if (-not $crt) { throw "Cannot locate the x64 MSVC CRT for app-local deployment under $redistRoot" }
Write-Host "Using app-local CRT: $crt"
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
