$ErrorActionPreference = "Stop"

Write-Host "Drive-Sight Windows build starting in $PWD"

# --- Qt ---------------------------------------------------------------------
$qtRoot = $env:QT_ROOT_DIR
if (-not $qtRoot) { $qtRoot = $env:QT_ACTION_ROOT }
if (-not $qtRoot -or -not (Test-Path (Join-Path $qtRoot "bin\windeployqt.exe"))) {
    $hit = Get-ChildItem "$env:USERPROFILE\Qt" -Recurse -Depth 4 -Filter "windeployqt.exe" -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($hit) { $qtRoot = $hit.Directory.Parent.FullName }
}
if (-not $qtRoot -or -not (Test-Path (Join-Path $qtRoot "bin\windeployqt.exe"))) {
    throw "Qt root with windeployqt.exe was not found"
}
$qtRootCmake = $qtRoot.Replace("\", "/")
Write-Host "Qt root: $qtRoot"

# --- OpenCV 4.12.0 official Windows package ---------------------------------
$download = Join-Path $env:RUNNER_TEMP "opencv-4.12.0-windows.exe"
Invoke-WebRequest -Uri "https://github.com/opencv/opencv/releases/download/4.12.0/opencv-4.12.0-windows.exe" -OutFile $download
Write-Host "OpenCV archive bytes: $((Get-Item $download).Length)"
$sevenZip = (Get-Command "7z.exe" -ErrorAction SilentlyContinue).Source
if (-not $sevenZip) {
    $sevenZip = (Get-ChildItem "${env:ProgramFiles}\7-Zip\7z.exe", "${env:ProgramFiles(x86)}\7-Zip\7z.exe" -ErrorAction SilentlyContinue |
        Select-Object -First 1).FullName
}
if (-not $sevenZip) { throw "7z.exe was not found" }
$opencvExtract = Join-Path $env:RUNNER_TEMP "opencv"
if (Test-Path $opencvExtract) { Remove-Item -Recurse -Force $opencvExtract }
New-Item -ItemType Directory -Force -Path $opencvExtract | Out-Null
& $sevenZip x -y "-o$opencvExtract" $download | Out-Null
if ($LASTEXITCODE -ne 0) { throw "OpenCV extraction failed with exit code $LASTEXITCODE" }
$opencvCfg = Get-ChildItem $opencvExtract -Recurse -Filter "OpenCVConfig.cmake" | Select-Object -First 1
if (-not $opencvCfg) { throw "OpenCVConfig.cmake was not found after extraction" }
$opencvDir = $opencvCfg.Directory.FullName
$opencvDirCmake = $opencvDir.Replace("\", "/")
Write-Host "OpenCV_DIR: $opencvDir"

# --- Configure and build -----------------------------------------------------
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
    -DCMAKE_BUILD_TYPE=Release `
    "-DCMAKE_PREFIX_PATH=$qtRootCmake" `
    "-DOpenCV_DIR=$opencvDirCmake" `
    -DDRIVESIGHT_BUILD_APPS=ON -DDRIVESIGHT_BUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed with exit code $LASTEXITCODE" }

cmake --build build --config Release --parallel 2
if ($LASTEXITCODE -ne 0) { throw "CMake build failed with exit code $LASTEXITCODE" }

$opencvWorld = Get-ChildItem "$opencvDir\x64\*\bin\opencv_world*.dll" | Select-Object -First 1
if (-not $opencvWorld) { throw "OpenCV runtime DLL directory was not found" }
$opencvBin = $opencvWorld.DirectoryName
Get-ChildItem "$opencvBin\opencv*.dll" | Copy-Item -Destination "build\Release" -Force
Write-Host "Build outputs:"
Get-ChildItem "build\Release" | Select-Object Name, Length | Format-Table -AutoSize

# --- Tests -------------------------------------------------------------------
ctest --test-dir build -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw "CTest failed with exit code $LASTEXITCODE" }

# --- Stage portable package --------------------------------------------------
$dist = Join-Path $PWD "dist\DriveSight-0.1.0-win64"
$release = Join-Path $PWD "release"
if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
New-Item -ItemType Directory -Force -Path $dist | Out-Null
New-Item -ItemType Directory -Force -Path $release | Out-Null

Copy-Item "build\Release\DriveSight.exe" $dist
Copy-Item "build\Release\drive_sight_udp_receiver.exe" $dist
Get-ChildItem "$opencvBin\opencv*.dll" | Copy-Item -Destination $dist -Force

& "$qtRoot\bin\windeployqt.exe" --release --qmldir "$PWD\src\app\qml" --no-translations "$dist\DriveSight.exe"
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed with exit code $LASTEXITCODE" }

# Bundle the MSVC C++ runtime so the portable ZIP works without a redistributable install.
$crt = Get-ChildItem "${env:ProgramFiles}\Microsoft Visual Studio" -Recurse -Directory `
    -Filter "Microsoft.VC143.CRT" -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match "\\x64\\" } | Sort-Object FullName -Descending | Select-Object -First 1
if (-not $crt) { throw "MSVC x64 runtime redistributable directory was not found" }
Copy-Item (Join-Path $crt.FullName "*.dll") $dist -Force
Write-Host "MSVC runtime from: $($crt.FullName)"

New-Item -ItemType Directory -Force -Path "$dist\assets" | Out-Null
Copy-Item -Recurse "assets\models" "$dist\assets\models"
Copy-Item -Recurse "assets\licenses" "$dist\assets\licenses"
Copy-Item README.md, CHANGELOG.md, THIRD_PARTY_NOTICES.md $dist
$offscreen = Join-Path $qtRoot "plugins\platforms\qoffscreen.dll"
if (Test-Path $offscreen) {
    New-Item -ItemType Directory -Force -Path "$dist\platforms" | Out-Null
    Copy-Item $offscreen "$dist\platforms" -Force
}

# Smoke-test the staged portable build before packaging.
$env:QT_QPA_PLATFORM = "offscreen"
$env:QT_QUICK_BACKEND = "software"
$env:DRIVESIGHT_SMOKE_SCREENSHOT = Join-Path $release "DriveSight-0.1.0-screenshot.png"
$p = Start-Process -FilePath "$dist\DriveSight.exe" -ArgumentList "--smoke-test" -PassThru -Wait
if ($p.ExitCode -ne 0) { throw "Staged DriveSight.exe smoke test failed with exit code $($p.ExitCode)" }
if (-not (Test-Path $env:DRIVESIGHT_SMOKE_SCREENSHOT)) { throw "Smoke test screenshot was not created" }
Remove-Item Env:QT_QPA_PLATFORM, Env:QT_QUICK_BACKEND, Env:DRIVESIGHT_SMOKE_SCREENSHOT

& "$dist\drive_sight_udp_receiver.exe" --help | Out-Null
if ($LASTEXITCODE -ne 0) { throw "UDP receiver help failed with exit code $LASTEXITCODE" }
Write-Host "Portable package staged:"
Get-ChildItem $dist | Select-Object Name | Format-Table -AutoSize

# --- Portable ZIP and ZIP verification ---------------------------------------
$zip = Join-Path $release "DriveSight-0.1.0-win64.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path $dist -DestinationPath $zip -Force
$check = Join-Path $env:RUNNER_TEMP "zipcheck"
if (Test-Path $check) { Remove-Item -Recurse -Force $check }
Expand-Archive -Path $zip -DestinationPath $check -Force
$zipExe = Join-Path $check "DriveSight-0.1.0-win64\DriveSight.exe"
if (-not (Test-Path $zipExe)) { throw "DriveSight.exe missing after ZIP extraction" }
$env:QT_QPA_PLATFORM = "offscreen"
$env:QT_QUICK_BACKEND = "software"
$p = Start-Process -FilePath $zipExe -ArgumentList "--smoke-test" -PassThru -Wait
if ($p.ExitCode -ne 0) { throw "ZIP smoke test failed with exit code $($p.ExitCode)" }
Remove-Item Env:QT_QPA_PLATFORM, Env:QT_QUICK_BACKEND
Write-Host "ZIP size: $((Get-Item $zip).Length) bytes"

# --- Inno Setup installer ----------------------------------------------------
choco install innosetup -y --no-progress
if ($LASTEXITCODE -ne 0 -and $LASTEXITCODE -ne 3010) { throw "Chocolatey Inno Setup install failed with exit code $LASTEXITCODE" }
$iscc = (Get-ChildItem "${env:ProgramFiles(x86)}\Inno Setup*\ISCC.exe", "${env:ProgramFiles}\Inno Setup*\ISCC.exe" -ErrorAction SilentlyContinue |
    Select-Object -First 1).FullName
if (-not $iscc) { throw "ISCC.exe was not found after installing Inno Setup" }
& $iscc "packaging\windows\Drive-Sight.iss"
if ($LASTEXITCODE -ne 0) { throw "Inno Setup compile failed with exit code $LASTEXITCODE" }
$setup = Join-Path $release "DriveSight-0.1.0-Setup.exe"
if (-not (Test-Path $setup)) { throw "Setup.exe was not produced" }
Write-Host "Setup size: $((Get-Item $setup).Length) bytes"

# --- Verify installer: silent install, launch, uninstall ---------------------
$install = Join-Path $env:RUNNER_TEMP "ds-install"
if (Test-Path $install) { Remove-Item -Recurse -Force $install }
$p = Start-Process -FilePath $setup -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/DIR=$install" -PassThru -Wait
if ($p.ExitCode -ne 0) { throw "Installer exited with code $($p.ExitCode)" }
$installedExe = Join-Path $install "DriveSight.exe"
if (-not (Test-Path $installedExe)) { throw "Installed DriveSight.exe was not found" }
if (-not (Test-Path (Join-Path $install "unins000.exe"))) { throw "Installed uninstaller was not found" }
$env:QT_QPA_PLATFORM = "offscreen"
$env:QT_QUICK_BACKEND = "software"
$p = Start-Process -FilePath $installedExe -ArgumentList "--smoke-test" -PassThru -Wait
if ($p.ExitCode -ne 0) { throw "Installed DriveSight.exe smoke test failed with exit code $($p.ExitCode)" }
Remove-Item Env:QT_QPA_PLATFORM, Env:QT_QUICK_BACKEND
$u = Start-Process -FilePath (Join-Path $install "unins000.exe") -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART" -PassThru -Wait
if ($u.ExitCode -ne 0) { throw "Uninstaller exited with code $($u.ExitCode)" }
if (Test-Path $installedExe) { throw "DriveSight.exe remained after uninstall" }
Write-Host "Installer install, launch, and uninstall checks passed"

# --- Checksums ---------------------------------------------------------------
Push-Location $release
try {
    Get-FileHash "DriveSight-0.1.0-win64.zip", "DriveSight-0.1.0-Setup.exe" -Algorithm SHA256 |
        ForEach-Object { "$($_.Hash.ToLower())  $(Split-Path $_.Path -Leaf)" } |
        Set-Content -Path "SHA256SUMS.txt" -Encoding ascii
} finally {
    Pop-Location
}
Get-Content (Join-Path $release "SHA256SUMS.txt")
Get-ChildItem $release | Select-Object Name, Length | Format-Table -AutoSize
Write-Host "Drive-Sight Windows build and packaging completed."
