[CmdletBinding()]
param(
    [string]$BuildDirectory,

    [Parameter(Mandatory = $true)]
    [string]$Destination
)

$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($BuildDirectory)) {
    $BuildDirectory = Join-Path $RepoRoot "build-windows"
}
$BuildPath = [System.IO.Path]::GetFullPath($BuildDirectory)
$DestinationPath = [System.IO.Path]::GetFullPath($Destination)

if (-not (Test-Path -LiteralPath $BuildPath -PathType Container)) {
    throw "TapeSister build directory not found: $BuildPath"
}

New-Item -ItemType Directory -Path $DestinationPath -Force | Out-Null

function Copy-PortableFile {
    param(
        [Parameter(Mandatory = $true)] [string]$Source,
        [Parameter(Mandatory = $true)] [string]$Name
    )

    $SourcePath = [System.IO.Path]::GetFullPath($Source)
    if (-not (Test-Path -LiteralPath $SourcePath -PathType Leaf)) {
        throw "Missing required TapeSister portable file: $SourcePath"
    }
    Copy-Item -LiteralPath $SourcePath `
        -Destination (Join-Path $DestinationPath $Name) -Force
}

function Copy-PortableDirectory {
    param(
        [Parameter(Mandatory = $true)] [string]$Source,
        [Parameter(Mandatory = $true)] [string]$Name
    )

    $SourcePath = [System.IO.Path]::GetFullPath($Source)
    if (-not (Test-Path -LiteralPath $SourcePath -PathType Container)) {
        throw "Missing required TapeSister portable directory: $SourcePath"
    }
    Copy-Item -LiteralPath $SourcePath `
        -Destination (Join-Path $DestinationPath $Name) -Recurse -Force
}

$Executable = Join-Path $BuildPath "TapeSister.exe"
if (-not (Test-Path -LiteralPath $Executable -PathType Leaf)) {
    $Executable = Join-Path $BuildPath "tapesister.exe"
}
Copy-PortableFile -Source $Executable -Name "TapeSister.exe"

# The controlled Windows build records source revision, toolchain and DLL hash.
# Older/manual build trees remain packageable; CI generates this file first.
$BuildEnvironment = Join-Path $BuildPath "BUILD-ENVIRONMENT.txt"
if (Test-Path -LiteralPath $BuildEnvironment -PathType Leaf) {
    Copy-PortableFile -Source $BuildEnvironment -Name "BUILD-ENVIRONMENT.txt"
}

# FFmpeg's minimal decoder has four replaceable DLLs and no external codecs.
foreach ($Pattern in @("avcodec-*.dll", "avformat-*.dll", "avutil-*.dll", "swscale-*.dll")) {
    $VideoDll = @(Get-ChildItem -LiteralPath $BuildPath -Filter $Pattern -File)
    if ($VideoDll.Count -ne 1) { throw "Missing or ambiguous video runtime: $Pattern" }
    Copy-PortableFile -Source $VideoDll[0].FullName -Name $VideoDll[0].Name
}
$RequiredDlls = @("SDL2.dll", "libstdc++-6.dll", "libwinpthread-1.dll")
foreach ($Dll in $RequiredDlls) {
    Copy-PortableFile -Source (Join-Path $BuildPath $Dll) -Name $Dll
}

$GccRuntime = Get-ChildItem -LiteralPath $BuildPath -Filter "libgcc_s_*.dll" `
    -File | Select-Object -First 1
if ($null -eq $GccRuntime) {
    throw "No MinGW libgcc runtime DLL was found in $BuildPath"
}
Copy-PortableFile -Source $GccRuntime.FullName -Name $GccRuntime.Name

# A local build may also have an older standalone pack inside assets.
# Keep private files out of the portable archive without touching the originals.
foreach ($Name in @("sestra-i.dat", "creamery.reel", "creamery.pcm", "quay.png", "quay.pcm", "Sestra-Media")) {
    if (Test-Path -LiteralPath (Join-Path $BuildPath "assets/$Name")) {
        throw "Private Sestra content in assets/$Name. Move the pack to Sestra-Media beside TapeSister.exe before packaging."
    }
}
Copy-PortableDirectory -Source (Join-Path $BuildPath "assets") -Name "assets"
Copy-PortableDirectory -Source (Join-Path $BuildPath "cdp") -Name "cdp"
Copy-PortableDirectory -Source (Join-Path $BuildPath "licenses") -Name "licenses"
Copy-PortableFile -Source (Join-Path $BuildPath "tapesister.ini.example") `
    -Name "tapesister.ini.example"
Copy-PortableFile -Source (Join-Path $RepoRoot "release/PORTABLE_README.txt") `
    -Name "README.txt"
Copy-PortableFile -Source (Join-Path $RepoRoot "THIRD_PARTY_NOTICES.md") `
    -Name "THIRD_PARTY_NOTICES.md"

$Documentation = Join-Path $DestinationPath "docs"
New-Item -ItemType Directory -Path $Documentation -Force | Out-Null
# Preserve relative links to guides and screenshots in the offline manual.
Get-ChildItem -LiteralPath (Join-Path $RepoRoot "docs") | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $Documentation -Recurse -Force
}

$RequiredLayout = @(
    "TapeSister.exe",
    "SDL2.dll",
    "assets/tapesister_splash.png",
    "assets/tapesister_credits.png",
    "assets/palette.pal",
    "assets/tracksister.pal",
    "cdp/bin",
    "licenses/THIRD_PARTY_NOTICES.md",
    "tapesister.ini.example",
    "README.txt",
    "docs/USER_MANUAL.md",
    "docs/QUICK_REFERENCE.md",
    "docs/SKYDIVE.txt",
    "docs/ROUTING_MATRIX.md",
    "docs/ASIO_AUDIO.md",
    "docs/LEGACY_ROUTING.md",
    "docs/screenshots/routing-matrix/matrix-signal-activity.png",
    "docs/MOSAIC.md",
    "docs/images/mosaic.png",
    "docs/images/mosaic-edit-choice.png",
    "docs/images/mosaic-palette.png"
)
foreach ($RelativePath in $RequiredLayout) {
    if (-not (Test-Path -LiteralPath (Join-Path $DestinationPath $RelativePath))) {
        throw "Portable package validation failed; missing $RelativePath"
    }
}

Write-Host "TapeSister portable runtime staged in '$DestinationPath'."
