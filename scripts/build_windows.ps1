# Builds the Infinit Lab Windows app and a ready-to-install Setup.exe.
#
# The script installs what is missing instead of failing: Flutter, the Visual
# Studio C++ toolchain, CMake/Ninja and Inno Setup.  Run it from PowerShell:
#
#   powershell -ExecutionPolicy Bypass -File scripts\build_windows.ps1
#
# Options:
#   -SkipInstaller   build the app bundle only
#   -Clean           remove previous build folders first
#   -NoBootstrap     never download or install tools; build dependencies still download

[CmdletBinding()]
param(
    [switch]$SkipInstaller,
    [switch]$Clean,
    [switch]$NoBootstrap
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$Root = Split-Path -Parent $PSScriptRoot
$AppDir = Join-Path $Root 'app'
$CoreDir = Join-Path $Root 'core'
$CoreBuild = Join-Path $CoreDir 'build-windows'
$Toolchain = Join-Path $env:LOCALAPPDATA 'infinit-toolchain'
$ReleaseDir = Join-Path $Root 'release'
$VersionLine = Select-String -Path (Join-Path $AppDir 'pubspec.yaml') -Pattern '^version:' |
    Select-Object -First 1
if (-not $VersionLine) { throw 'Could not read the version from app\pubspec.yaml.' }
$Version = ($VersionLine.Line -replace '^version:\s*', '' -replace '\+.*$', '').Trim()
if (-not $Version) { throw 'The version in app\pubspec.yaml is empty.' }

function Write-Step([string]$Text) {
    Write-Host ""
    Write-Host "==> $Text" -ForegroundColor Cyan
}

function Test-Command([string]$Name) {
    return [bool](Get-Command $Name -ErrorAction SilentlyContinue)
}

function Add-ToPath([string]$Directory) {
    if ((Test-Path $Directory) -and ($env:PATH -notlike "*$Directory*")) {
        $env:PATH = "$Directory;$env:PATH"
    }
}

function Get-RemoteJson([string]$Url) {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    return Invoke-RestMethod -Uri $Url -UseBasicParsing
}

function Save-File([string]$Url, [string]$Destination) {
    Write-Host "    downloading $Url"
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    New-Item -ItemType Directory -Force -Path (Split-Path $Destination) | Out-Null
    Invoke-WebRequest -Uri $Url -OutFile $Destination -UseBasicParsing
}

function Ensure-WingetPackage([string]$Id, [string]$Override) {
    if ($NoBootstrap) {
        throw "Missing dependency $Id and -NoBootstrap was used."
    }
    if (-not (Test-Command 'winget')) {
        throw "winget is not available. Install '$Id' manually, then rerun."
    }
    Write-Host "    installing $Id with winget (this can take a while)"
    $wingetArgs = @(
        'install', '--id', $Id, '-e', '--silent',
        '--accept-package-agreements', '--accept-source-agreements'
    )
    if ($Override) { $wingetArgs += @('--override', $Override) }
    & winget @wingetArgs
    if ($LASTEXITCODE -ne 0) {
        throw "winget failed to install $Id (exit $LASTEXITCODE). If it mentions elevation, open PowerShell as administrator and rerun."
    }
}

function Ensure-Flutter {
    $flutter = Get-Command flutter -ErrorAction SilentlyContinue
    if ($flutter) { return $flutter.Source }

    $candidate = Join-Path $Toolchain 'flutter\bin\flutter.bat'
    if (Test-Path $candidate) { return $candidate }

    if ($NoBootstrap) { throw 'Flutter is not installed.' }

    Write-Step 'Installing Flutter SDK'
    $releases = Get-RemoteJson 'https://storage.googleapis.com/flutter_infra_release/releases/releases_windows.json'
    $hash = $releases.current_release.stable
    $entry = $releases.releases | Where-Object { $_.hash -eq $hash } | Select-Object -First 1
    if (-not $entry) { throw 'Could not resolve the current Flutter stable release.' }
    $zip = Join-Path $env:TEMP 'flutter-stable.zip'
    # base_url has no trailing slash and archive has no leading one, so a plain
    # concatenation asks for ".../releasesstable/windows/..." and Google answers
    # with NoSuchKey.
    $archive = $entry.archive.TrimStart('/')
    if (-not $archive.EndsWith('.zip')) {
        throw "The Flutter release metadata returned an unexpected archive: $archive"
    }
    $url = "$($releases.base_url.TrimEnd('/'))/$archive"
    Save-File $url $zip
    Write-Host '    extracting Flutter (several minutes)'
    Expand-Archive -Path $zip -DestinationPath $Toolchain -Force
    Remove-Item $zip -Force
    return (Join-Path $Toolchain 'flutter\bin\flutter.bat')
}

function Find-VisualStudio {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $vswhere)) { return $null }
    $path = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if ($LASTEXITCODE -eq 0 -and $path) { return $path.Trim() }
    return $null
}

function Ensure-VisualStudio {
    $vs = Find-VisualStudio
    if ($vs) { return $vs }
    Write-Step 'Installing Visual Studio Build Tools (C++)'
    Ensure-WingetPackage 'Microsoft.VisualStudio.2022.BuildTools' `
        '--wait --quiet --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended'
    $vs = Find-VisualStudio
    if (-not $vs) { throw 'Visual Studio C++ tools are still missing after installation.' }
    return $vs
}

function Find-CMake([string]$VisualStudio) {
    $onPath = Get-Command cmake -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }
    $bundled = Join-Path $VisualStudio 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if (Test-Path $bundled) { return $bundled }
    return $null
}

function Find-VcTool([string]$VisualStudio, [string]$Name) {
    $root = Join-Path $VisualStudio 'VC\Tools\MSVC'
    if (-not (Test-Path $root)) { return $null }
    foreach ($version in (Get-ChildItem -Path $root -Directory | Sort-Object Name -Descending)) {
        $candidate = Join-Path $version.FullName "bin\Hostx64\x64\$Name"
        if (Test-Path $candidate) { return $candidate }
    }
    return $null
}

function Find-InnoSetup {
    # The installer ships as "Inno Setup 6", "Inno Setup 7" and so on, and the
    # chocolatey package follows the newest one.
    $roots = @(
        ${env:ProgramFiles(x86)},
        $env:ProgramFiles,
        (Join-Path $env:LOCALAPPDATA 'Programs')
    )
    $found = @()
    foreach ($root in $roots) {
        if (-not $root -or -not (Test-Path $root)) { continue }
        $found += Get-ChildItem -Path $root -Filter 'Inno Setup *' -Directory -ErrorAction SilentlyContinue |
            ForEach-Object { Join-Path $_.FullName 'ISCC.exe' } |
            Where-Object { Test-Path $_ }
    }
    if ($found.Count -eq 0) { return $null }
    return $found | Sort-Object -Descending | Select-Object -First 1
}

if ($Clean) {
    Write-Step 'Cleaning previous builds'
    Remove-Item -Recurse -Force (Join-Path $AppDir 'build\windows') -ErrorAction SilentlyContinue
    Remove-Item -Recurse -Force $CoreBuild -ErrorAction SilentlyContinue
}

Push-Location $Root
try {
    Write-Step 'Checking the C++ toolchain'
    $visualStudio = Ensure-VisualStudio
    $cmake = Find-CMake $visualStudio
    if (-not $cmake) {
        if ($NoBootstrap) { throw 'CMake was not found.' }
        Ensure-WingetPackage 'Kitware.CMake'
        $cmakeCommand = Get-Command cmake -ErrorAction SilentlyContinue
        if (-not $cmakeCommand) { throw 'CMake is still missing after installation.' }
        $cmake = $cmakeCommand.Source
    }

    Write-Step 'Checking Flutter'
    $flutter = Ensure-Flutter
    $flutterBin = Split-Path $flutter
    Add-ToPath $flutterBin
    Add-ToPath (Join-Path (Split-Path (Split-Path $flutter)) 'bin')
    & $flutter --version
    if ($LASTEXITCODE -ne 0) { throw 'flutter --version failed.' }
    & $flutter config --enable-windows-desktop | Out-Null

    Write-Step 'Building the native engine (odecore.dll)'
    & $cmake -S $CoreDir -B $CoreBuild -A x64 `
        -DODE_BUILD_TESTS=OFF -DODE_BUILD_STATIC=OFF
    if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed.' }
    & $cmake --build $CoreBuild --config Release --parallel
    if ($LASTEXITCODE -ne 0) { throw 'Native engine build failed.' }
    $dll = Join-Path $CoreBuild 'lib\Release\odecore.dll'
    if (-not (Test-Path $dll)) {
        $dll = Get-ChildItem -Path $CoreBuild -Filter odecore.dll -Recurse |
            Select-Object -First 1 -ExpandProperty FullName
    }
    if (-not $dll) { throw 'odecore.dll was not produced.' }
    # MSVC links against the import library, not the DLL itself.
    $odecoreLib = Join-Path $CoreBuild 'lib\Release\odecore.lib'
    if (-not (Test-Path $odecoreLib)) {
        $odecoreLib = Get-ChildItem -Path $CoreBuild -Filter odecore.lib -Recurse |
            Select-Object -First 1 -ExpandProperty FullName
    }
    if (-not $odecoreLib) { throw 'odecore.lib (the import library) was not produced.' }

    Write-Step 'Preparing the neural recognizer (ONNX Runtime)'
    $OrtRoot = Join-Path $Root 'recognizer\third_party\onnxruntime'
    $OrtWin = Join-Path $OrtRoot 'windows'
    $OrtDll = Join-Path $OrtWin 'onnxruntime.dll'
    $OrtImport = Join-Path $OrtWin 'onnxruntime.lib'
    $OrtInclude = Join-Path $OrtRoot 'include'
    if (-not (Test-Path $OrtDll) -or -not (Test-Path $OrtImport)) {
        # ONNX Runtime is a build dependency, not a tool, so it is fetched even
        # with -NoBootstrap. CI has the Visual Studio toolchain but no runtime.
        New-Item -ItemType Directory -Force -Path $OrtWin | Out-Null
        New-Item -ItemType Directory -Force -Path $OrtInclude | Out-Null
        # The GitHub release assets are not reachable from every network, so the
        # DLL comes from the official Python wheel (same build, same version).
        $wheel = Join-Path $env:TEMP 'onnxruntime-win64.whl'
        $wheelZip = Join-Path $env:TEMP 'onnxruntime-win64.zip'
        Save-File 'https://files.pythonhosted.org/packages/a9/3e/27039badc39a1b01628b6b40b1ff1bf4a886e6dfb2f311c483606b7c86f7/onnxruntime-1.32.0-cp312-cp312-win_amd64.whl' $wheel
        Copy-Item $wheel $wheelZip -Force
        $expanded = Join-Path $env:TEMP 'onnxruntime-win64'
        if (Test-Path $expanded) { Remove-Item -Recurse -Force $expanded }
        Expand-Archive -Path $wheelZip -DestinationPath $expanded -Force
        Copy-Item (Join-Path $expanded 'onnxruntime\capi\onnxruntime.dll') $OrtDll -Force
        Remove-Item $wheel, $wheelZip -Force -ErrorAction SilentlyContinue

        # Headers are platform independent and come from the pinned tag.
        foreach ($header in @(
            'onnxruntime_c_api.h', 'onnxruntime_cxx_api.h', 'onnxruntime_cxx_inline.h',
            'onnxruntime_float16.h', 'onnxruntime_error_code.h', 'onnxruntime_ep_c_api.h'
        )) {
            Save-File "https://cdn.jsdelivr.net/gh/microsoft/onnxruntime@v1.32.0/include/onnxruntime/core/session/$header" (Join-Path $OrtInclude $header)
        }

        # Only OrtGetApiBase crosses the DLL boundary; a one-symbol import
        # library is enough and avoids a 180 MB NuGet download.
        $def = Join-Path $env:TEMP 'onnxruntime.def'
        Set-Content -Path $def -Value "LIBRARY onnxruntime.dll`nEXPORTS`n    OrtGetApiBase" -Encoding Ascii
        $libExe = Find-VcTool $visualStudio 'lib.exe'
        if (-not $libExe) { throw 'lib.exe was not found in the Visual Studio toolchain.' }
        & $libExe "/def:$def" '/machine:x64' "/out:$OrtImport"
        if ($LASTEXITCODE -ne 0) { throw 'Could not create the ONNX Runtime import library.' }
        Remove-Item $def -Force -ErrorAction SilentlyContinue
    }

    Write-Step 'Building the neural recognizer (mathrecog.dll)'
    $RecognizerDir = Join-Path $Root 'recognizer'
    $RecognizerBuild = Join-Path $RecognizerDir 'build-windows'
    & $cmake -S $RecognizerDir -B $RecognizerBuild -A x64 `
        "-DONNXRUNTIME_INCLUDE_DIR=$OrtInclude" `
        "-DONNXRUNTIME_LIBRARY=$OrtImport" `
        "-DODECORE_LIBRARY=$odecoreLib" `
        -DMATHRECOG_TESTS=OFF
    if ($LASTEXITCODE -ne 0) { throw 'The recognizer configure step failed.' }
    & $cmake --build $RecognizerBuild --config Release --parallel
    if ($LASTEXITCODE -ne 0) { throw 'The recognizer build failed.' }
    $mathrecog = Join-Path $RecognizerBuild 'Release\mathrecog.dll'
    if (-not (Test-Path $mathrecog)) {
        $mathrecog = Get-ChildItem -Path $RecognizerBuild -Filter mathrecog.dll -Recurse |
            Select-Object -First 1 -ExpandProperty FullName
    }
    if (-not $mathrecog) { throw 'mathrecog.dll was not produced.' }

    Write-Step 'Preparing the Windows runner'
    if (-not (Test-Path (Join-Path $AppDir 'windows\runner\main.cpp'))) {
        throw 'app\windows is missing. Restore it from version control and rerun.'
    }
    Push-Location $AppDir
    try {
        if (-not (Test-Path '.dart_tool')) {
            & $flutter pub get
        }
        Write-Step 'Building the Flutter app'
        & $flutter build windows --release
        if ($LASTEXITCODE -ne 0) { throw 'flutter build windows failed.' }
    }
    finally {
        Pop-Location
    }

    $bundle = Join-Path $AppDir 'build\windows\x64\runner\Release'
    if (-not (Test-Path $bundle)) { throw "Bundle not found: $bundle" }
    if (-not (Test-Path (Join-Path $bundle 'infinit.exe'))) {
        throw 'infinit.exe was not produced.'
    }
    Copy-Item $dll (Join-Path $bundle 'odecore.dll') -Force
    Copy-Item $mathrecog (Join-Path $bundle 'mathrecog.dll') -Force
    Copy-Item $OrtDll (Join-Path $bundle 'onnxruntime.dll') -Force

    # libodecore.dll links OpenCV when it is present, so its runtime DLLs must
    # travel with the bundle. Without them the engine cannot load at all, which
    # would take the solver down with the scanner. A static OpenCV build needs
    # nothing here, so a missing match is a warning, not a failure.
    Write-Step 'Bundling OpenCV runtime DLLs'
    $opencvRoots = @()
    if ($env:OpenCV_DIR) { $opencvRoots += $env:OpenCV_DIR }
    if (Test-Path 'C:\tools\opencv') { $opencvRoots += 'C:\tools\opencv' }
    $seen = @{}
    foreach ($root in $opencvRoots) {
        if (-not (Test-Path $root)) { continue }
        $candidates = Get-ChildItem -Path $root -Filter 'opencv*.dll' -Recurse -File `
            -ErrorAction SilentlyContinue |
            Where-Object {
                # Only the 64-bit runtime. The debug world DLL ends in "d.dll"
                # and the Java bindings are never loaded by the app, yet each
                # one would add tens of megabytes to the installer.
                $_.FullName -notmatch '\\x86\\' -and
                $_.Name -notmatch 'd\.dll$' -and
                $_.Name -notmatch '^opencv_java'
            } |
            Sort-Object FullName -Descending
        foreach ($runtimeDll in $candidates) {
            if ($seen.ContainsKey($runtimeDll.Name)) { continue }
            $seen[$runtimeDll.Name] = $true
            Copy-Item $runtimeDll.FullName (Join-Path $bundle $runtimeDll.Name) -Force
            Write-Host "    $($runtimeDll.Name)"
        }
        if ($seen.Count -gt 0) { break }
    }
    if ($seen.Count -eq 0) {
        Write-Warning ('No OpenCV runtime DLLs were found. The app still runs, ' +
            'but the in-app camera will report that it is unavailable.')
    }

    $juliaSource = Join-Path $Root 'julia'
    if (Test-Path $juliaSource) {
        $juliaTarget = Join-Path $bundle 'julia'
        New-Item -ItemType Directory -Force -Path (Join-Path $juliaTarget 'src') | Out-Null
        Copy-Item (Join-Path $juliaSource 'Project.toml') $juliaTarget -Force
        Copy-Item (Join-Path $juliaSource 'src\*.jl') (Join-Path $juliaTarget 'src') -Force
    }

    Write-Step "App bundle ready: $bundle"
    if ($SkipInstaller) { return }

    Write-Step 'Building the installer'
    $iscc = Find-InnoSetup
    if (-not $iscc) {
        Ensure-WingetPackage 'JRSoftware.InnoSetup'
        $iscc = Find-InnoSetup
    }
    if (-not $iscc) { throw 'ISCC.exe (Inno Setup) was not found.' }
    New-Item -ItemType Directory -Force -Path $ReleaseDir | Out-Null
    & $iscc `
        "/DAppVersion=$Version" `
        "/DSourceDir=$bundle" `
        "/DOutputDir=$ReleaseDir" `
        (Join-Path $PSScriptRoot 'windows\installer.iss')
    if ($LASTEXITCODE -ne 0) { throw 'Inno Setup failed.' }

    $setup = Join-Path $ReleaseDir "InfinitLab-$Version-Setup.exe"
    Write-Step "Installer ready: $setup"
}
finally {
    Pop-Location
}
