# Builds the Windows release from the repository: an MSIX bundle of the app with the engine
# service for every architecture, the App Installer file that installs it and keeps it
# updated, the public certificate that signed it, and a zip of the bloody CLI for each
# architecture. Run it on Windows, from any directory. The release publishes them as
# OpenBlood-Windows-package.msixbundle, OpenBlood-Windows-app.appinstaller,
# OpenBlood-Windows-certificate.cer, and bloody-Windows-cli-<x86-64|arm64>.zip.
#
# Usage: scripts\package-windows.ps1 -Certificate <pfx> [-CertificatePassword <password>]
#                                    [-Output <directory>] [-Architectures x64,arm64]
#                                    [-ReleaseUrl <url>]
#
# The App Installer file names the bundle in the release of this version and its own copy
# in the Update feeds release, tagged repodata, where Windows looks for updates. -ReleaseUrl
# replaces the GitHub releases address, for example with a local server that tests updates.
#
# Requires Visual Studio with the MSVC tools for each architecture, VCPKG_ROOT, the .NET 10
# SDK, and the WinApp CLI. The engine of each architecture builds in
# cmake-build-release-msvc-<arch> with generic CPU code. The Publisher of the certificate
# must match the one in src\interface\gui\windows\Package.appxmanifest.
param(
    [string]$Certificate = $env:OPEN_BLOOD_CERTIFICATE,
    [string]$CertificatePassword = $env:OPEN_BLOOD_CERTIFICATE_PASSWORD,
    [string]$Output = "",
    [string[]]$Architectures = @("x64", "arm64"),
    [string]$ReleaseUrl = "https://github.com/tirlarim/open-blood/releases"
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo
if (-not $Certificate) {
    throw "Pass -Certificate with the .pfx file that signs the package."
}
$Certificate = (Resolve-Path $Certificate).Path
if (-not $Output) {
    $Output = Join-Path $repo "cmake-build-package-windows"
}
New-Item -ItemType Directory -Force $Output | Out-Null
$Output = (Resolve-Path $Output).Path

$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -property installationPath
$vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvarsall.bat"
if (-not (Test-Path $vcvars)) {
    throw "Visual Studio with the MSVC tools was not found."
}
$hostArch = if ($env:PROCESSOR_ARCHITECTURE -eq "ARM64") { "arm64" } else { "x64" }
$vcvarsNames = @{ x64 = "amd64"; arm64 = "arm64" }

foreach ($arch in $Architectures) {
    if (-not $vcvarsNames.ContainsKey($arch)) {
        throw "Unsupported architecture: $arch"
    }
    $vcvarsArch = $vcvarsNames[$arch]
    if ($arch -ne $hostArch) {
        $vcvarsArch = "$($vcvarsNames[$hostArch])_$vcvarsArch"
    }
    $build = "cmake-build-release-msvc-$arch"
    # vcvarsall sets up the compiler environment only for a cmd session.
    $script = Join-Path $env:TEMP "open-blood-engine-$arch.cmd"
    Set-Content -Path $script -Encoding Ascii -Value @(
        "@echo off",
        "call `"$vcvars`" $vcvarsArch >nul || exit /b 1",
        "cmake --preset release-native-msvc -B $build -DCPU_MODE=none -DVCPKG_TARGET_TRIPLET=$arch-windows-msvc -DVCPKG_HOST_TRIPLET=$hostArch-windows-msvc -DBUILD_TESTING=OFF || exit /b 1",
        "cmake --build $build --target bloody open_blood_service || exit /b 1"
    )
    Write-Host "Building the $arch engine in $build"
    cmd /c $script
    if ($LASTEXITCODE -ne 0) {
        throw "The $arch engine build failed."
    }
}

$project = Join-Path $repo "src\interface\gui\windows\OpenBlood.csproj"
$projectVersion = (Get-Content (Join-Path $repo "VERSION") -TotalCount 1).Trim()
if (-not $projectVersion) {
    throw "The VERSION file is empty."
}
# MSIX versions have four parts. The commit count makes each release newer than the last, as
# the release number of the Linux packages does.
$release = (git rev-list --count HEAD).Trim()
$version = "$projectVersion.$release"

$manifest = Join-Path $repo "src\interface\gui\windows\Package.appxmanifest"
$bundle = Join-Path $Output "OpenBlood_${version}.msixbundle"
$packageArgs = @($project, "--self-contained", "--cert", $Certificate, "--output", $bundle,
    "-p", "OpenBloodEngineBuilds=$repo")
foreach ($arch in $Architectures) {
    $packageArgs += @("--arch", $arch)
}
if ($CertificatePassword) {
    $packageArgs += @("--cert-password", $CertificatePassword)
}
# The package takes its version from the manifest, so it is written there for the build and
# restored afterwards.
$original = [IO.File]::ReadAllBytes($manifest)
try {
    $text = [Text.Encoding]::UTF8.GetString($original)
    $stamped = [regex]::Replace($text, '(<Identity[^>]*?\sVersion=")[^"]*', "`${1}$version")
    [IO.File]::WriteAllText($manifest, $stamped)
    Write-Host "Packaging OpenBlood $version"
    winapp package @packageArgs
    if ($LASTEXITCODE -ne 0) {
        throw "Packaging the app failed."
    }
} finally {
    [IO.File]::WriteAllBytes($manifest, $original)
}

# Installing from the App Installer file, rather than from the bundle, makes Windows check
# its copy in the Update feeds release when the app starts, at most once a day.
$identity = ([xml](Get-Content $manifest)).Package.Identity
$bundleName = "OpenBlood-Windows-package.msixbundle"
$installerName = "OpenBlood-Windows-app.appinstaller"
$ReleaseUrl = $ReleaseUrl.TrimEnd("/")
$installer = @"
<?xml version="1.0" encoding="utf-8"?>
<AppInstaller xmlns="http://schemas.microsoft.com/appx/appinstaller/2021"
    Version="$version" Uri="$ReleaseUrl/download/repodata/$installerName">
  <MainBundle Name="$($identity.Name)" Publisher="$($identity.Publisher)" Version="$version"
      Uri="$ReleaseUrl/download/v$projectVersion/$bundleName" />
  <UpdateSettings>
    <OnLaunch HoursBetweenUpdateChecks="24" ShowPrompt="true" UpdateBlocksActivation="false" />
    <AutomaticBackgroundTask />
  </UpdateSettings>
</AppInstaller>
"@
[IO.File]::WriteAllText((Join-Path $Output "OpenBlood_${version}.appinstaller"), $installer)

# Users of a self-signed package trust this certificate before they install it.
$password = if ($CertificatePassword) { $CertificatePassword } else { "password" }
$signer = New-Object Security.Cryptography.X509Certificates.X509Certificate2($Certificate, $password)
[IO.File]::WriteAllBytes((Join-Path $Output "OpenBlood-Windows-certificate.cer"), $signer.Export("Cert"))

foreach ($arch in $Architectures) {
    $archive = Join-Path $Output "bloody_${version}_$arch.zip"
    Compress-Archive -Force -Path "cmake-build-release-msvc-$arch\bloody.exe" -DestinationPath $archive
}

Get-ChildItem $Output -File | Where-Object { $_.Name -like "*$version*" -or $_.Name -eq "OpenBlood-Windows-certificate.cer" } |
    ForEach-Object { "{0,12:N0}  {1}" -f $_.Length, $_.FullName }
