[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Stage,
    [Parameter(Mandatory)][string]$Output
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.Drawing
$Stage = (Resolve-Path -LiteralPath $Stage).Path
$Output = (Resolve-Path -LiteralPath $Output).Path
$msi = Join-Path $Output 'ss3x-recomp-Setup-Windows-x64.msi'
$runtime = Join-Path $Stage 'runtime'
$expected = Get-Content -Raw -LiteralPath "$Stage/runtime.json" | ConvertFrom-Json -AsHashtable
$required = 'ss3x-recomp.exe','ss3x-setup.exe','ssx3_check.exe','ssx3_import.exe','avcodec-63.dll','avutil-61.dll','SDL2.dll'
$installed = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'ss3x-recomp'
$desktop = Join-Path ([Environment]::GetFolderPath('DesktopDirectory', 'DoNotVerify')) 'SS3X-Recomp.lnk'
$links = Join-Path ([Environment]::GetFolderPath('Programs', 'DoNotVerify')) 'SS3X-Recomp'
if ((Test-Path $installed) -or (Test-Path $desktop) -or (Test-Path $links)) {
    throw 'Use a disposable Windows account with no SS3X-Recomp installation or shortcuts'
}

function Assert-Runtime([string]$Root) {
    $files = @(Get-ChildItem -File -Recurse -Force -LiteralPath $Root)
    if ($files.Count -ne $expected.Count) { throw "Unexpected file count in $Root" }
    foreach ($name in $required) {
        if (!$expected.ContainsKey($name)) { throw "Missing $name" }
    }
    foreach ($exe in $required | Where-Object { $_ -like '*.exe' }) {
        $icon = [System.Drawing.Icon]::ExtractAssociatedIcon((Join-Path $Root $exe))
        if (!$icon) { throw "Missing application icon in $exe" }
        $icon.Dispose()
    }
    foreach ($file in $files) {
        $key = [IO.Path]::GetRelativePath($Root, $file.FullName).Replace('\','/')
        if ($key -match '^(data|mods|userdata|setup)/|\.(iso|xiso|xbe|pak|ttf|png|guides)$' -or
            ($file.Extension -in '.exe','.dll' -and $key -notin $required)) {
            throw "Unexpected Classic file $key"
        }
        if ((Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash -ne $expected[$key]) {
            throw "Payload mismatch for $key"
        }
    }
}

function Assert-Output {
    $actual = (Get-FileHash -LiteralPath $msi -Algorithm SHA256).Hash
    if ((Get-Content -Raw "$Output/SHA256SUMS").Trim() -ne "$actual  $([IO.Path]::GetFileName($msi))" -or
        @(Get-ChildItem -Force -LiteralPath $Output).Count -ne 2) {
        throw 'Unexpected Windows installer output'
    }
}

function Invoke-Installer([string]$Options, [string]$Label) {
    $log = Join-Path $Stage "$Label.log"
    $arguments = "$Options /qn /norestart /L*v `"$log`""
    $result = Start-Process -FilePath "$env:WINDIR\System32\msiexec.exe" -ArgumentList $arguments -Wait -PassThru
    if ($result.ExitCode -ne 0) {
        Get-Content -LiteralPath $log -Tail 60
        throw "Windows Installer failed during $Label ($($result.ExitCode))"
    }
}

Assert-Runtime $runtime
Assert-Output
if ((Get-Service WinDefend).Status -ne 'Running') { throw 'Microsoft Defender service unavailable' }
$mp = Get-ChildItem "$env:ProgramData\Microsoft\Windows Defender\Platform\*\MpCmdRun.exe" -ErrorAction SilentlyContinue |
    Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1 -ExpandProperty FullName
if (!$mp) { $mp = "$env:ProgramFiles\Windows Defender\MpCmdRun.exe" }
& $mp -SignatureUpdate
if ($LASTEXITCODE -ne 0) { throw "Defender signature update failed ($LASTEXITCODE)" }
$status = Get-MpComputerStatus
if (!$status.AMServiceEnabled -or !$status.AntivirusEnabled -or !$status.AMEngineVersion -or
    !$status.AntivirusSignatureVersion -or
    !$status.AntivirusSignatureLastUpdated -or $status.AntivirusSignatureLastUpdated -lt (Get-Date).AddDays(-2)) {
    throw 'Missing or stale Microsoft Defender engine or signatures'
}
Write-Host "Defender $($status.AMEngineVersion) signatures $($status.AntivirusSignatureVersion)"
foreach ($target in @($runtime, $msi)) {
    Write-Host "Scanning $target"
    & $mp -Scan -ScanType 3 -File $target -DisableRemediation
    if ($LASTEXITCODE -ne 0) { throw "Defender detection or scan failure ($LASTEXITCODE) on $target" }
}
Assert-Runtime $runtime
Assert-Output
Invoke-Installer "/i `"$msi`" ADDLOCAL=Game,Desktop" 'install'
try {
    Assert-Runtime $installed
    foreach ($link in @($desktop, "$links/SS3X-Recomp.lnk", "$links/Check for updates.lnk", "$links/Create portable copy.lnk", "$links/Update portable copy.lnk")) {
        if (!(Test-Path -LiteralPath $link -PathType Leaf)) { throw "Missing $link" }
    }
    $shell = New-Object -ComObject WScript.Shell
    $shortcut = $shell.CreateShortcut("$links/Check for updates.lnk")
    if ($shortcut.Arguments -ne '--check-for-updates' -or $shortcut.TargetPath -ne (Join-Path $installed 'ss3x-setup.exe')) {
        throw 'Invalid update shortcut'
    }
    $result = Start-Process -FilePath "$installed/ss3x-setup.exe" -ArgumentList '--verify' -PassThru -Wait
    if ($result.ExitCode -ne 0) { throw 'Installed file verification failed' }
    Move-Item -LiteralPath "$installed/README.txt" -Destination "$Stage/before-repair.txt"
    Invoke-Installer "/i `"$msi`" REINSTALL=ALL REINSTALLMODE=amus" 'repair'
    Assert-Runtime $installed
    New-Item -ItemType Directory -Path "$installed/data" | Out-Null
    Set-Content -LiteralPath "$installed/data/keep.txt" -Value 'Preserve user files'
} finally {
    Invoke-Installer "/x `"$msi`"" 'remove'
}
if ((Test-Path $links) -or (Test-Path $desktop) -or
    @(Get-ChildItem $installed -Recurse -File -Force).Count -ne 1 -or
    (Get-Content -LiteralPath "$installed/data/keep.txt") -ne 'Preserve user files') {
    throw 'Removal damaged user files or left installed files'
}
Assert-Output
