$ErrorActionPreference = "Stop"

function Stop-Build([string]$Message) {
    $flat = ($Message -replace "`r?`n", " | ")
    if ($flat.Length -gt 1700) { $flat = "... " + $flat.Substring($flat.Length - 1700) }
    Write-Host "::error title=Drive-Sight Windows build::$flat"
    exit 1
}

function Invoke-Checked {
    param(
        [string]$Label,
        [string]$Exe,
        [string[]]$Arguments
    )
    $lines = @()
    & $Exe @Arguments 2>&1 | ForEach-Object {
        $line = "$_"
        Write-Host $line
        $lines += $line
    }
    $code = $LASTEXITCODE
    $script:LastInvokeOutput = $lines
    if ($code -ne 0) {
        $tail = ($lines | Select-Object -Last 30 | ForEach-Object {
            if ($_.Length -gt 400) { $_.Substring(0, 400) + "..." } else { $_ }
        }) -join " | "
        Stop-Build "$Label failed with exit code $code. Last output: $tail"
    }
}

try {
    Write-Host "Drive-Sight Windows build starting in $PWD"

    # --- Qt -----------------------------------------------------------------
    $qtRoot = $env:QT_ROOT_DIR
    if (-not $qtRoot) { $qtRoot = $env:QT_ACTION_ROOT }
    if (-not $qtRoot -or -not (Test-Path (Join-Path $qtRoot "bin\windeployqt.exe"))) {
        $hit = Get-ChildItem "$env:USERPROFILE\Qt" -Recurse -Depth 4 -Filter "windeployqt.exe" -ErrorAction SilentlyContinue |
            Select-Object -First 1
        if ($hit) { $qtRoot = $hit.Directory.Parent.FullName }
    }
    if (-not $qtRoot -or -not (Test-Path (Join-Path $qtRoot "bin\windeployqt.exe"))) {
        Stop-Build "Qt root with windeployqt.exe was not found (QT_ROOT_DIR='$env:QT_ROOT_DIR', QT_ACTION_ROOT='$env:QT_ACTION_ROOT')"
    }
    $qtRootCmake = $qtRoot.Replace("\", "/")
    Write-Host "Qt root: $qtRoot"
    if (-not (Test-Path (Join-Path $qtRoot "lib\cmake\Qt6\Qt6Config.cmake"))) {
        $top = (Get-ChildItem $qtRoot -Depth 2 -ErrorAction SilentlyContinue | Select-Object -First 30 -ExpandProperty FullName) -join " | "
        Stop-Build "Qt6Config.cmake was not found under $qtRoot. Contents: $top"
    }

    # --- Visual Studio developer environment and Ninja -----------------------
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { Stop-Build "vswhere.exe was not found at $vswhere" }
    $vsInstall = (& $vswhere -latest -version "[17.0,18.0)" -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath) -join ""
    if (-not $vsInstall) {
        $vsInstall = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath) -join ""
    }
    $vsInstall = $vsInstall.Trim()
    if (-not $vsInstall) { Stop-Build "No Visual Studio C++ toolchain installation was found by vswhere" }
    Write-Host "Visual Studio: $vsInstall"
    $devCmd = Join-Path $vsInstall "Common7\Tools\VsDevCmd.bat"
    if (-not (Test-Path $devCmd)) { Stop-Build "VsDevCmd.bat was not found at $devCmd" }
    $envDump = @(& cmd.exe /s /c "`"$devCmd`" -arch=x64 -host_arch=x64 >nul && set")
    if ($LASTEXITCODE -ne 0) { Stop-Build "VsDevCmd.bat failed with exit code $LASTEXITCODE" }
    foreach ($line in $envDump) {
        $idx = $line.IndexOf("=")
        if ($idx -gt 0) {
            [Environment]::SetEnvironmentVariable($line.Substring(0, $idx), $line.Substring($idx + 1), "Process")
        }
    }
    $cl = Get-Command cl.exe -ErrorAction SilentlyContinue
    if (-not $cl) { Stop-Build "cl.exe was not found after loading VsDevCmd.bat" }
    Write-Host "MSVC compiler: $($cl.Source)"

    $ninja = (Get-Command ninja.exe -ErrorAction SilentlyContinue).Source
    if (-not $ninja) {
        foreach ($candidate in @("C:\ProgramData\chocolatey\bin\ninja.exe", "$env:ProgramFiles\Ninja\ninja.exe")) {
            if (Test-Path $candidate) { $ninja = $candidate; break }
        }
    }
    if (-not $ninja) {
        Write-Host "Installing Ninja..."
        choco install ninja -y --no-progress
        foreach ($candidate in @("C:\ProgramData\chocolatey\bin\ninja.exe", "$env:ProgramFiles\Ninja\ninja.exe")) {
            if (Test-Path $candidate) { $ninja = $candidate; break }
        }
        if (-not $ninja) { $ninja = (Get-Command ninja.exe -ErrorAction SilentlyContinue).Source }
    }
    if (-not $ninja) { Stop-Build "ninja.exe was not found" }
    $ninjaCmake = $ninja.Replace("\", "/")
    Write-Host "Ninja: $ninja"

    # --- OpenCV 4.12.0 official Windows package ------------------------------
    $download = Join-Path $env:RUNNER_TEMP "opencv-4.12.0-windows.exe"
    Invoke-Checked -Label "OpenCV download" -Exe "curl.exe" -Arguments @(
        "-L", "--fail", "--retry", "3", "--retry-delay", "2",
        "-o", $download, "https://github.com/opencv/opencv/releases/download/4.12.0/opencv-4.12.0-windows.exe"
    )
    Write-Host "OpenCV archive bytes: $((Get-Item $download).Length)"

    $sevenZip = (Get-Command "7z.exe" -ErrorAction SilentlyContinue).Source
    if (-not $sevenZip) {
        foreach ($candidate in @("${env:ProgramFiles}\7-Zip\7z.exe", "${env:ProgramFiles(x86)}\7-Zip\7z.exe")) {
            if (Test-Path $candidate) { $sevenZip = $candidate; break }
        }
    }
    if (-not $sevenZip) {
        Write-Host "Installing 7-Zip..."
        choco install 7zip.install -y --no-progress
        foreach ($candidate in @("${env:ProgramFiles}\7-Zip\7z.exe", "${env:ProgramFiles(x86)}\7-Zip\7z.exe")) {
            if (Test-Path $candidate) { $sevenZip = $candidate; break }
        }
    }
    if (-not $sevenZip) { Stop-Build "7z.exe was not found" }

    $opencvExtract = Join-Path $env:RUNNER_TEMP "opencv"
    if (Test-Path $opencvExtract) { Remove-Item -Recurse -Force $opencvExtract }
    New-Item -ItemType Directory -Force -Path $opencvExtract | Out-Null
    $extractLog = Join-Path $env:RUNNER_TEMP "opencv-extract.log"
    & $sevenZip x -y "-o$opencvExtract" $download > $extractLog 2>&1
    if ($LASTEXITCODE -ne 0) {
        $tail = (Get-Content $extractLog -Tail 15 -ErrorAction SilentlyContinue) -join " | "
        Stop-Build "OpenCV extraction failed with exit code $LASTEXITCODE. $tail"
    }
    $allConfigs = @(Get-ChildItem $opencvExtract -Recurse -Filter "OpenCVConfig.cmake" -ErrorAction SilentlyContinue)
    $opencvCfg = $allConfigs |
        Where-Object { $_.FullName -match "\\build\\x64\\vc\d+\\lib\\OpenCVConfig\.cmake$" } |
        Sort-Object FullName -Descending | Select-Object -First 1
    if (-not $opencvCfg) {
        $opencvCfg = $allConfigs |
            Where-Object { $_.FullName -notmatch "\\sources\\" -and (Test-Path (Join-Path $_.DirectoryName "OpenCVModules-release.cmake")) } |
            Select-Object -First 1
    }
    if (-not $opencvCfg) {
        $found = ($allConfigs | Select-Object -ExpandProperty FullName) -join " | "
        Stop-Build "A usable OpenCVConfig.cmake was not found after extraction. Candidates: $found"
    }
    $opencvDir = $opencvCfg.Directory.FullName
    $opencvDirCmake = $opencvDir.Replace("\", "/")
    Write-Host "OpenCV_DIR: $opencvDir"

    # --- Configure and build -------------------------------------------------
    if (Test-Path "build") { Remove-Item -Recurse -Force "build" }
    Invoke-Checked -Label "CMake configure" -Exe "cmake" -Arguments @(
        "-S", ".", "-B", "build", "-G", "Ninja",
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_PREFIX_PATH=$qtRootCmake",
        "-DOpenCV_DIR=$opencvDirCmake",
        "-DCMAKE_MAKE_PROGRAM=$ninjaCmake",
        "-DDRIVESIGHT_BUILD_APPS=ON",
        "-DDRIVESIGHT_BUILD_TESTS=ON"
    )
    $configureText = ($script:LastInvokeOutput -join "`n")
    $relevant = ($script:LastInvokeOutput | Where-Object { $_ -match "Qt|OpenCV|Drive-Sight|warning|WARNING|not found" } | Select-Object -Last 30) -join " | "
    if ($configureText -notmatch "Drive-Sight OpenCV:") {
        Stop-Build "OpenCV was not enabled by CMake. Configure output: $relevant"
    }
    if ($configureText -notmatch "Drive-Sight Qt:") {
        Stop-Build "Qt desktop application was not enabled by CMake. Configure output: $relevant"
    }
    Invoke-Checked -Label "CMake build" -Exe "cmake" -Arguments @("--build", "build", "--parallel", "2")
    if (-not (Test-Path "build\DriveSight.exe")) {
        $exes = (Get-ChildItem "build" -Recurse -Filter "*.exe" -ErrorAction SilentlyContinue | Select-Object -ExpandProperty FullName) -join " | "
        Stop-Build "DriveSight.exe was not produced by the build. Built executables: $exes"
    }

    $opencvBinCandidate = Join-Path $opencvDir "..\bin"
    $opencvWorld = Get-ChildItem $opencvBinCandidate -Filter "opencv_world*.dll" -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $opencvWorld) { Stop-Build "OpenCV runtime DLLs were not found in $opencvBinCandidate" }
    $opencvBin = $opencvWorld.DirectoryName
    Get-ChildItem "$opencvBin\opencv_world4120.dll" | Copy-Item -Destination "build" -Force
    Write-Host "Build outputs:"
    Get-ChildItem "build" -File | Select-Object Name, Length | Format-Table -AutoSize

    # --- Tests ---------------------------------------------------------------
    Invoke-Checked -Label "CTest" -Exe "ctest" -Arguments @("--test-dir", "build", "--output-on-failure")

    # --- Stage portable package ----------------------------------------------
    $dist = Join-Path $PWD "dist\Drive-Sight-0.3.1-Windows-x64"
    $release = Join-Path $PWD "release"
    if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
    New-Item -ItemType Directory -Force -Path $dist | Out-Null
    New-Item -ItemType Directory -Force -Path $release | Out-Null

    Copy-Item "build\DriveSight.exe","build\NPClient64.dll" $dist
    Copy-Item -Recurse client "$dist\client"
    Copy-Item "build\drive_sight_udp_receiver.exe" $dist
    Get-ChildItem "$opencvBin\opencv_world4120.dll" | Copy-Item -Destination $dist -Force

    Invoke-Checked -Label "windeployqt" -Exe "$qtRoot\bin\windeployqt.exe" -Arguments @(
        "--release", "--no-compiler-runtime", "--skip-plugin-types", "qmltooling", "--qmldir", "$PWD\src\app\qml", "--no-translations", "$dist\DriveSight.exe"
    )

    # Bundle the MSVC C++ runtime so the portable ZIP works without a redistributable install.
    $redistRoot = Join-Path $vsInstall "VC\Redist\MSVC"
    $crt = Get-ChildItem $redistRoot -Recurse -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -like "Microsoft.VC*.CRT" -and $_.FullName -match "\\x64\\" } |
        Sort-Object FullName -Descending | Select-Object -First 1
    if ($crt) {
        Copy-Item (Join-Path $crt.FullName "*.dll") $dist -Force
        Write-Host "MSVC runtime from: $($crt.FullName)"
    } else {
        Write-Host "MSVC redistributable folder not found; copying CRT DLLs from System32"
        foreach ($name in @("msvcp140.dll", "msvcp140_1.dll", "msvcp140_2.dll", "msvcp140_atomic_wait.dll",
                            "msvcp140_codecvt_ids.dll", "vcruntime140.dll", "vcruntime140_1.dll",
                            "concrt140.dll")) {
            $src = Join-Path $env:SystemRoot "System32\$name"
            if (Test-Path $src) { Copy-Item $src $dist -Force }
        }
    }
    foreach ($required in @("DriveSight.exe", "NPClient64.dll", "Qt6Core.dll", "Qt6Quick.dll", "opencv_world4120.dll", "vcruntime140.dll")) {
        if (-not (Get-ChildItem $dist -Filter $required -ErrorAction SilentlyContinue)) {
            $have = (Get-ChildItem $dist -File | Select-Object -ExpandProperty Name) -join ", "
            Stop-Build "Staged package is missing $required. Staged files: $have"
        }
    }

    if (-not (Test-Path "$dist\platforms\qwindows.dll")) {
        Stop-Build "windeployqt did not deploy platforms\qwindows.dll"
    }

    New-Item -ItemType Directory -Force -Path "$dist\assets" | Out-Null
    Copy-Item -Recurse "assets\models" "$dist\assets\models"
    Copy-Item -Recurse "assets\licenses" "$dist\assets\licenses"
    Copy-Item README.md, CHANGELOG.md, THIRD_PARTY_NOTICES.md, COMPATIBILITY.md, DEVELOPMENT_STATUS.md, VALIDATION.md $dist
    if ((Get-FileHash "$dist\assets\models\face_detection_yunet_2023mar.onnx").Hash -ne "8f2383e4dd3cfbb4553ea8718107fc0423210dc964f9f4280604804ed2552fa4") {
        Stop-Build "Unexpected YuNet model hash"
    }
    # The offscreen plugin is used for the later ZIP and installer startup checks.
    $offscreen = Join-Path $qtRoot "plugins\platforms\qoffscreen.dll"
    if (Test-Path $offscreen) {
        New-Item -ItemType Directory -Force -Path "$dist\platforms" | Out-Null
        Copy-Item $offscreen "$dist\platforms" -Force
    }

    # Hide the build-tree model so the smoke tests prove the packaged assets resolve.
    if (Test-Path "build\assets") { Rename-Item "build\assets" "assets-unused" }

    # Smoke-test the staged portable build before packaging. Windows offscreen
    # uses FreeType and reads fonts from QT_QPA_FONTDIR, so point it at the
    # system fonts to render the screenshot with real text and full size.
    $env:QT_QPA_PLATFORM = "offscreen"
    $env:QT_QPA_FONTDIR = Join-Path $env:SystemRoot "Fonts"
    $env:QT_QUICK_BACKEND = "software"
    $env:DRIVESIGHT_SMOKE_SCREENSHOT = Join-Path $release "Drive-Sight-0.3.1-screenshot.png"
    $p = Start-Process -FilePath "$dist\DriveSight.exe" -ArgumentList "--smoke-test" -WorkingDirectory $dist -PassThru -Wait
    if ($p.ExitCode -ne 0) { Stop-Build "Staged DriveSight.exe smoke test failed with exit code $($p.ExitCode)" }
    if (-not (Test-Path $env:DRIVESIGHT_SMOKE_SCREENSHOT)) { Stop-Build "Smoke test screenshot was not created" }
    Remove-Item Env:QT_QPA_PLATFORM, Env:QT_QPA_FONTDIR, Env:QT_QUICK_BACKEND, Env:DRIVESIGHT_SMOKE_SCREENSHOT

    Invoke-Checked -Label "UDP receiver help" -Exe "$dist\drive_sight_udp_receiver.exe" -Arguments @("--help")
    Write-Host "Portable package staged:"
    Get-ChildItem $dist | Select-Object Name | Format-Table -AutoSize

    # --- Portable ZIP and ZIP verification -----------------------------------
    $zip = Join-Path $release "Drive-Sight-0.3.1-Windows-x64.zip"
    if (Test-Path $zip) { Remove-Item -Force $zip }
    Compress-Archive -Path $dist -DestinationPath $zip -Force
    $check = Join-Path $env:RUNNER_TEMP "zipcheck"
    if (Test-Path $check) { Remove-Item -Recurse -Force $check }
    Expand-Archive -Path $zip -DestinationPath $check -Force
    $zipExe = Join-Path $check "Drive-Sight-0.3.1-Windows-x64\DriveSight.exe"
    if (-not (Test-Path $zipExe)) { Stop-Build "DriveSight.exe missing after ZIP extraction" }
    $env:QT_QPA_PLATFORM = "offscreen"
    $env:QT_QUICK_BACKEND = "software"
    $p = Start-Process -FilePath $zipExe -ArgumentList "--smoke-test" -WorkingDirectory (Split-Path $zipExe) -PassThru -Wait
    if ($p.ExitCode -ne 0) { Stop-Build "ZIP smoke test failed with exit code $($p.ExitCode)" }
    Remove-Item Env:QT_QPA_PLATFORM, Env:QT_QUICK_BACKEND
    Write-Host "ZIP size: $((Get-Item $zip).Length) bytes"

    # --- Inno Setup installer -------------------------------------------------
    Invoke-Checked -Label "Chocolatey Inno Setup install" -Exe "choco" -Arguments @("install", "innosetup", "-y", "--no-progress")
    $iscc = $null
    foreach ($candidate in @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "${env:ProgramFiles}\Inno Setup 6\ISCC.exe")) {
        if (Test-Path $candidate) { $iscc = $candidate; break }
    }
    if (-not $iscc) {
        $hit = Get-ChildItem "${env:ProgramFiles(x86)}\Inno Setup*", "${env:ProgramFiles}\Inno Setup*" -Filter "ISCC.exe" -ErrorAction SilentlyContinue |
            Select-Object -First 1
        if ($hit) { $iscc = $hit.FullName }
    }
    if (-not $iscc) { Stop-Build "ISCC.exe was not found after installing Inno Setup" }
    Invoke-Checked -Label "Inno Setup compile" -Exe $iscc -Arguments @("packaging\windows\Drive-Sight.iss")
    $setup = Join-Path $release "Drive-Sight-0.3.1-Setup.exe"
    if (-not (Test-Path $setup)) { Stop-Build "Setup.exe was not produced" }
    Write-Host "Setup size: $((Get-Item $setup).Length) bytes"

    # --- Verify installer: silent install, launch, uninstall -----------------
    $install = Join-Path $env:RUNNER_TEMP "ds-install"
    if (Test-Path $install) { Remove-Item -Recurse -Force $install }
    $p = Start-Process -FilePath $setup -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/DIR=$install" -PassThru -Wait
    if ($p.ExitCode -ne 0) { Stop-Build "Installer exited with code $($p.ExitCode)" }
    $installedExe = Join-Path $install "DriveSight.exe"
    if (-not (Test-Path $installedExe)) { Stop-Build "Installed DriveSight.exe was not found" }
    if (-not (Test-Path (Join-Path $install "unins000.exe"))) { Stop-Build "Installed uninstaller was not found" }
    $env:QT_QPA_PLATFORM = "offscreen"
    $env:QT_QUICK_BACKEND = "software"
    $p = Start-Process -FilePath $installedExe -ArgumentList "--smoke-test" -WorkingDirectory $install -PassThru -Wait
    if ($p.ExitCode -ne 0) { Stop-Build "Installed DriveSight.exe smoke test failed with exit code $($p.ExitCode)" }
    Remove-Item Env:QT_QPA_PLATFORM, Env:QT_QUICK_BACKEND
    $u = Start-Process -FilePath (Join-Path $install "unins000.exe") -ArgumentList "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART" -PassThru -Wait
    if ($u.ExitCode -ne 0) { Stop-Build "Uninstaller exited with code $($u.ExitCode)" }
    if (Test-Path $installedExe) { Stop-Build "DriveSight.exe remained after uninstall" }
    Write-Host "Installer install, launch, and uninstall checks passed"

    # --- Checksums ------------------------------------------------------------
    Push-Location $release
    try {
        Get-FileHash "Drive-Sight-0.3.1-Windows-x64.zip", "Drive-Sight-0.3.1-Setup.exe" -Algorithm SHA256 |
            ForEach-Object { "$($_.Hash.ToLower())  $(Split-Path $_.Path -Leaf)" } |
            Set-Content -Path "SHA256SUMS.txt" -Encoding ascii
    } finally {
        Pop-Location
    }
    Get-Content (Join-Path $release "SHA256SUMS.txt")
    Get-ChildItem $release | Select-Object Name, Length | Format-Table -AutoSize
    Write-Host "Drive-Sight Windows build and packaging completed."
} catch {
    Stop-Build "Unexpected error at line $($_.InvocationInfo.ScriptLineNumber): $($_.Exception.Message)"
}
