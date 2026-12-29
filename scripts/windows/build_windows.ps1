# Builds the infinit Windows app and a ready-to-install Setup.exe.
#
# The script installs what is missing instead of failing: Flutter, the Visual
# Studio C++ toolchain, CMake/Ninja and Inno Setup.  Run it from PowerShell:
#
#   powershell -ExecutionPolicy Bypass -File scripts\windows\build_windows.ps1
#
# Options:
#   -SkipInstaller   build the app bundle only
#   -Clean           remove previous build folders first
#   -NoBootstrap     never download or install tools; build dependencies still download
#
# The formula recognizer is opt-in on Windows:
#
#   $env:INFINIT_RECOGNIZER = '1'
#   powershell -ExecutionPolicy Bypass -File scripts\windows\build_windows.ps1
#
# That fetches ONNX Runtime and the INT8 weights, builds odecore.dll against
# the runtime and bundles onnxruntime.dll next to it.  INFINIT_NEURAL_REVIEW=1
# additionally turns on the beam alternatives in the review sheet.
#
# The classical template reader no longer exists, so a Windows build without
# this switch ships no scanner at all: the photo and handwriting entry points
# report that the recognizer is unavailable.  The release workflow still builds
# Windows this way until the Windows runtime staging is exercised on a runner.

[CmdletBinding()]
param(
    [switch]$SkipInstaller,
    [switch]$Clean,
    [switch]$NoBootstrap
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$AppDir = Join-Path $Root 'app'
$CoreDir = Join-Path $Root 'core'
$CoreBuild = Join-Path $CoreDir 'build-windows'
$AssistantBuild = Join-Path (Join-Path $Root 'assistant') 'build-windows'
$Toolchain = Join-Path $env:LOCALAPPDATA 'infinit-toolchain'
$ReleaseDir = Join-Path $Root 'release'
$VersionLine = Select-String -Path (Join-Path $AppDir 'pubspec.yaml') -Pattern '^version:' |
    Select-Object -First 1
if (-not $VersionLine) { throw 'Could not read the version from app\pubspec.yaml.' }
$Version = ($VersionLine.Line -replace '^version:\s*', '' -replace '\+.*$', '').Trim()
if (-not $Version) { throw 'The version in app\pubspec.yaml is empty.' }

# The recognizer is opt-in on Windows: the runtime and the weights add about
# 36 MB.  INFINIT_RECOGNIZER=1 stages both, builds odecore.dll against the
# runtime and passes the Dart defines that turn the neural reader on.  Leaving
# it off produces an app without any reader, because there is no fallback.
$Recognizer = ($env:INFINIT_RECOGNIZER -eq '1')
if (-not $Recognizer) {
    Write-Warning ('INFINIT_RECOGNIZER is not 1: this build has no formula ' +
        'reader. Set $env:INFINIT_RECOGNIZER = ''1'' to include it.')
}
$OnnxVersion = if ($env:ONNXRUNTIME_VERSION) { $env:ONNXRUNTIME_VERSION } else { '1.32.0' }
# Must match docs/compliance/third_party_manifest.json (ONNX Runtime win-x64-zip).
$ExpectedOnnxZipSha256 = 'aaa1d04fcf86bd31e84b90bc0cbde80e632bd0720dcc5d8ba05c4fe45c09d127'
$OrtRoot = Join-Path $Root 'scanner\third_party\onnxruntime'
$ModelSource = Join-Path $Root 'scanner\data\model_v2'
$ModelAssets = Join-Path $AppDir 'assets\scanner\model_v2'
$ModelFiles = @('encoder_model.onnx', 'decoder_model.onnx', 'vocab.txt')
$ModelHashes = @{
    'encoder_model.onnx' = 'bc981519ead2f17d9fac2b001cf525928f58fe86ba423dc607cfa068df9540d5'
    'decoder_model.onnx' = '5dabf5feb176279b68839ab21988cd9919aa3ea9281e2764765f494d2e8e1868'
    'vocab.txt'          = 'aa4f0f8d239b239f2f4119ac71c0d5974a569e44d412ac97fad247a1e08358e4'
}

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

function Get-Sha256([string]$Path) {
    return (Get-FileHash -Path $Path -Algorithm SHA256).Hash.ToLower()
}

function Ensure-OnnxRuntime {
    $include = Join-Path $OrtRoot 'include\onnxruntime_cxx_api.h'
    $dll = Join-Path $OrtRoot 'lib\onnxruntime.dll'
    $importLib = Join-Path $OrtRoot 'lib\onnxruntime.lib'
    if ((Test-Path $include) -and (Test-Path $dll) -and (Test-Path $importLib)) {
        Write-Host "    ONNX Runtime already staged in $OrtRoot"
        return
    }
    if ($NoBootstrap) {
        throw "ONNX Runtime is not staged in $OrtRoot and -NoBootstrap was used."
    }
    if ($OnnxVersion -ne '1.32.0') {
        throw ("No pinned ONNX Runtime win-x64 SHA-256 for $OnnxVersion; " +
            'update scripts\windows\build_windows.ps1 and docs\compliance\third_party_manifest.json.')
    }
    Write-Step "Staging ONNX Runtime $OnnxVersion (win-x64)"
    $tmp = Join-Path ([IO.Path]::GetTempPath()) ("infinit-ort-" + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Force -Path $tmp | Out-Null
    New-Item -ItemType Directory -Force -Path (Join-Path $OrtRoot 'include') | Out-Null
    New-Item -ItemType Directory -Force -Path (Join-Path $OrtRoot 'lib') | Out-Null
    try {
        $zip = Join-Path $tmp 'ort.zip'
        $url = "https://github.com/microsoft/onnxruntime/releases/download/v$OnnxVersion/onnxruntime-win-x64-$OnnxVersion.zip"
        Save-File $url $zip
        $actual = Get-Sha256 $zip
        if ($actual -ne $ExpectedOnnxZipSha256) {
            throw ("ONNX Runtime zip checksum mismatch; refusing to extract " +
                "(expected $ExpectedOnnxZipSha256, got $actual).")
        }
        Expand-Archive -Path $zip -DestinationPath $tmp -Force
        $extracted = Join-Path $tmp "onnxruntime-win-x64-$OnnxVersion"
        Copy-Item (Join-Path $extracted 'include\*.h') (Join-Path $OrtRoot 'include') -Force
        Copy-Item (Join-Path $extracted 'lib\onnxruntime.dll') (Join-Path $OrtRoot 'lib') -Force
        Copy-Item (Join-Path $extracted 'lib\onnxruntime.lib') (Join-Path $OrtRoot 'lib') -Force
    }
    finally {
        Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
    }
    if (-not (Test-Path $include) -or -not (Test-Path $dll) -or -not (Test-Path $importLib)) {
        throw "ONNX Runtime staging failed; $OrtRoot is incomplete."
    }
}

function Clear-ScannerModel {
    foreach ($name in $ModelFiles) {
        Remove-Item (Join-Path $ModelAssets $name) -Force -ErrorAction SilentlyContinue
    }
}

function Ensure-ScannerModel {
    $missing = @($ModelFiles | Where-Object {
        $path = Join-Path $ModelSource $_
        -not (Test-Path $path) -or (Get-Item $path).Length -eq 0
    })
    if ($missing.Count -gt 0) {
        if ($NoBootstrap) {
            throw "Formula weights are missing from $ModelSource and -NoBootstrap was used."
        }
        Write-Step 'Fetching the INT8 formula weights'
        $base = 'https://github.com/amirx011/infinit/releases/download/scanner-model-v2-int8'
        foreach ($name in $missing) {
            Save-File "$base/$name" (Join-Path $ModelSource $name)
        }
    }
    foreach ($name in $ModelFiles) {
        $actual = Get-Sha256 (Join-Path $ModelSource $name)
        if ($actual -ne $ModelHashes[$name]) {
            throw "$name does not match the measured weights (expected $($ModelHashes[$name]), got $actual)."
        }
    }
    New-Item -ItemType Directory -Force -Path $ModelAssets | Out-Null
    foreach ($name in $ModelFiles) {
        Copy-Item (Join-Path $ModelSource $name) (Join-Path $ModelAssets $name) -Force
    }
    Write-Host "    Formula weights staged in $ModelAssets"
}

if ($Clean) {
    Write-Step 'Cleaning previous builds'
    Remove-Item -Recurse -Force (Join-Path $AppDir 'build\windows') -ErrorAction SilentlyContinue
    Remove-Item -Recurse -Force $CoreBuild -ErrorAction SilentlyContinue
    Remove-Item -Recurse -Force $AssistantBuild -ErrorAction SilentlyContinue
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
    $onnxOption = '-DODE_SCANNER_ONNX=OFF'
    if ($Recognizer) {
        Ensure-OnnxRuntime
        Ensure-ScannerModel
        $env:ONNXRUNTIME_ROOT = $OrtRoot
        $onnxOption = '-DODE_SCANNER_ONNX=ON'
    }
    else {
        Clear-ScannerModel
    }
    & $cmake -S $CoreDir -B $CoreBuild -A x64 `
        -DODE_BUILD_TESTS=OFF -DODE_BUILD_STATIC=OFF $onnxOption
    if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed.' }
    if ($Recognizer) {
        $cache = Join-Path $CoreBuild 'CMakeCache.txt'
        $found = Select-String -Path $cache -Pattern '^ONNXRUNTIME_LIBRARY:FILEPATH=(.+)$'
        if (-not $found -or $found.Matches[0].Groups[1].Value -match 'NOTFOUND') {
            throw 'The recognizer was requested but CMake did not find ONNX Runtime.'
        }
    }
    & $cmake --build $CoreBuild --config Release --parallel
    if ($LASTEXITCODE -ne 0) { throw 'Native engine build failed.' }
    $dll = Join-Path $CoreBuild 'lib\Release\odecore.dll'
    if (-not (Test-Path $dll)) {
        $dll = Get-ChildItem -Path $CoreBuild -Filter odecore.dll -Recurse |
            Select-Object -First 1 -ExpandProperty FullName
    }
    if (-not $dll) { throw 'odecore.dll was not produced.' }

    # The math reasoning runtime is optional and independent of odecore.dll.
    # INFINIT_ASSISTANT=0 leaves it out; the app then reports it as unavailable.
    $assistantOn = -not ($env:INFINIT_ASSISTANT -in @('0', 'OFF', 'false'))
    $assistantDll = $null
    if ($assistantOn) {
        Write-Step 'Building the assistant runtime (infinit_llm.dll)'
        & $cmake -S (Join-Path $Root 'assistant') -B $AssistantBuild -A x64 `
            -DINFINIT_ASSISTANT=ON -DINFINIT_LLM_BUILD_TESTS=OFF `
            -DINFINIT_LLM_VULKAN=OFF
        if ($LASTEXITCODE -ne 0) { throw 'Assistant runtime configure failed.' }
        & $cmake --build $AssistantBuild --config Release --parallel
        if ($LASTEXITCODE -ne 0) { throw 'Assistant runtime build failed.' }
        $assistantDll = Join-Path $AssistantBuild 'Release\infinit_llm.dll'
        if (-not (Test-Path $assistantDll)) {
            $assistantDll = Get-ChildItem -Path $AssistantBuild -Filter infinit_llm.dll -Recurse |
                Select-Object -First 1 -ExpandProperty FullName
        }
        if (-not $assistantDll) { throw 'infinit_llm.dll was not produced.' }
    }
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
        $dartDefines = @()
        if ($Recognizer) {
            $dartDefines += '--dart-define=INFINIT_NEURAL_SCANNER=true'
            if ($env:INFINIT_NEURAL_REVIEW -eq '1') {
                $dartDefines += '--dart-define=INFINIT_NEURAL_REVIEW=true'
            }
        }
        & $flutter build windows --release --no-pub @dartDefines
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
    if ($assistantDll) {
        Copy-Item $assistantDll (Join-Path $bundle 'infinit_llm.dll') -Force
    }
    if ($Recognizer) {
        Write-Step 'Bundling ONNX Runtime'
        Copy-Item (Join-Path $OrtRoot 'lib\onnxruntime.dll') (Join-Path $bundle 'onnxruntime.dll') -Force
    }

    # libodecore.dll links OpenCV when it is present, so its runtime DLLs must
    # travel with the bundle. Without them the engine cannot load at all, which
    # would take the solver down with the scanner. A static OpenCV build needs
    # nothing here, so a missing match is a warning, not a failure.
    Write-Step 'Bundling OpenCV runtime DLLs'
    $opencvRoots = @()
    if ($env:OpenCV_DIR) { $opencvRoots += $env:OpenCV_DIR }
    if (Test-Path 'C:\tools\opencv') { $opencvRoots += 'C:\tools\opencv' }
    $seen = @{}
    foreach ($opencvRoot in $opencvRoots) {
        if (-not (Test-Path $opencvRoot)) { continue }
        $candidates = Get-ChildItem -Path $opencvRoot -Filter 'opencv*.dll' -Recurse -File `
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

    Write-Step 'Staging legal notices and canonical licenses'
    foreach ($legalFile in @('LICENSE', 'NOTICE', 'THIRD_PARTY_NOTICES.md')) {
        $src = Join-Path $Root $legalFile
        if (-not (Test-Path $src)) { throw "Required legal file is missing: $src" }
        Copy-Item $src (Join-Path $bundle $legalFile) -Force
    }
    $licensesSrc = Join-Path $Root 'docs\compliance\licenses'
    if (-not (Test-Path $licensesSrc)) { throw "Required licenses directory is missing: $licensesSrc" }
    $licensesDst = Join-Path $bundle 'licenses'
    if (Test-Path $licensesDst) { Remove-Item -Recurse -Force $licensesDst }
    Copy-Item $licensesSrc $licensesDst -Recurse -Force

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
        (Join-Path $PSScriptRoot 'installer.iss')
    if ($LASTEXITCODE -ne 0) { throw 'Inno Setup failed.' }

    $setup = Join-Path $ReleaseDir "infinit-$Version-Setup.exe"
    Write-Step "Installer ready: $setup"
}
finally {
    Pop-Location
}
