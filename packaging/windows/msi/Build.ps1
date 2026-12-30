[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Stage,
    [Parameter(Mandatory)][string]$Output,
    [Parameter(Mandatory)][string]$Tools
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$Stage = (Resolve-Path -LiteralPath $Stage).Path
$Tools = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Tools)
$Output = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output)
$version = (Get-Content -Raw -LiteralPath "$Stage/version.txt").Trim()
if ($version -notmatch '^[0-9]+\.[0-9]+\.[0-9]+$') { throw 'Invalid MSI version' }
if (Test-Path -LiteralPath $Output) { throw 'Choose a new MSI output folder' }

function Get-WixTool([string]$Name, [string]$Digest) {
    $archive = "$Tools/$Name.nupkg"
    $url = "https://api.nuget.org/v3-flatcontainer/$Name/6.0.2/$Name.6.0.2.nupkg"
    Invoke-WebRequest -Uri $url -OutFile $archive -MaximumRetryCount 2
    if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $Digest) {
        throw "WiX download mismatch for $Name"
    }
    [IO.Compression.ZipFile]::ExtractToDirectory($archive, "$Tools/$Name")
}

New-Item -ItemType Directory -Path $Tools | Out-Null
Get-WixTool 'wix' '13caed0aa86898c9952eb8ba82c6ac6b43d1575bb731ac848e5edf5490a10428'
Get-WixTool 'wixtoolset.ui.wixext' '5a9b12517290ca6fe8ba4280845291e31964dd2a2dd671aacebd2faa10c04a95'
$wix = "$Tools/wix/tools/net6.0/any/wix.dll"
$ui = "$Tools/wixtoolset.ui.wixext/wixext6/WixToolset.UI.wixext.dll"
New-Item -ItemType Directory -Path $Output | Out-Null
$name = 'ss3x-recomp-Setup-Windows-x64.msi'
Push-Location -LiteralPath $Stage
try {
    dotnet $wix build -arch x64 -culture en-US -loc "$PSScriptRoot/Setup.en-us.wxl" -ext $ui -d "Version=$version" -pdbtype none `
        "$PSScriptRoot/Package.wxs" Runtime.wxs -o "$Output/$name"
    if ($LASTEXITCODE -ne 0) { throw "WiX build failed ($LASTEXITCODE)" }
    $hash = (Get-FileHash -LiteralPath "$Output/$name" -Algorithm SHA256).Hash.ToLowerInvariant()
    [IO.File]::WriteAllText("$Output/SHA256SUMS", "$hash  $name`n")
} finally {
    Pop-Location
}
