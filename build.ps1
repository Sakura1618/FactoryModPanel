#requires -Version 7.2
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Project,
    [string]$EngineRoot,
    [switch]$WithExample
)
$ErrorActionPreference = 'Stop'
# When building inside this lab, never compile against a stale game or overwrite a past release.
$labGuard = Join-Path $PSScriptRoot '../LabRuntime/latest.py'
$labDev = Test-Path -LiteralPath $labGuard -PathType Leaf
if ($labDev) {
    $check = & python -B -X utf8 $labGuard --online --projects
    if ($LASTEXITCODE -or !$check) { throw 'Current public game build could not be confirmed.' }
    $activeCL = ($check | ConvertFrom-Json).cl
    $labOutput = Join-Path $PSScriptRoot ".work/current/$activeCL"
}
$projectFile = (Resolve-Path -LiteralPath $Project).Path
$projectDir = Split-Path -Parent $projectFile
$association = (Get-Content -LiteralPath $projectFile -Raw | ConvertFrom-Json).EngineAssociation
if ($association -ne '5.6.1-CSS') { throw "Expected the SML 3.12 starter project, found engine association $association." }
if (!$EngineRoot) {
    $EngineRoot = (Get-ItemProperty 'HKCU:/SOFTWARE/Epic Games/Unreal Engine/Builds' -ErrorAction SilentlyContinue).$association
}
if (!$EngineRoot) { throw 'Pass -EngineRoot with the path to the Coffee Stain Unreal Engine build.' }
$engine = (Resolve-Path -LiteralPath $EngineRoot).Path
$version = Get-Content -LiteralPath (Join-Path $engine 'Engine/Build/Build.version') -Raw | ConvertFrom-Json
if ("$($version.MajorVersion).$($version.MinorVersion).$($version.PatchVersion)" -ne '5.6.1' -or
    $version.BranchName -notlike '*5.6.1-CSS*' -or $version.Changelist -lt 87) {
    throw 'The SML 3.12.1 starter project requires Unreal Engine 5.6.1-CSS build 87 or newer.'
}
$sml = Get-Content -LiteralPath (Join-Path $projectDir 'Mods/SML/SML.uplugin') -Raw | ConvertFrom-Json
if (!(Test-Path -LiteralPath (Join-Path $projectDir 'Plugins/Wwise/Wwise.uplugin'))) { throw 'Integrate Wwise 2025.1.6.9117 into the starter project first.' }
$batch = Join-Path $engine 'Engine/Build/BatchFiles'
$plugins = [ordered]@{ FactoryModPanel = $PSScriptRoot }
if ($WithExample) { $plugins.FactoryModPanelExample = Join-Path $PSScriptRoot 'example' }

$versionName = (Get-Content -LiteralPath (Join-Path $PSScriptRoot 'FactoryModPanel.uplugin') -Raw | ConvertFrom-Json).SemVersion
$work = (New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot ('.work/' + [guid]::NewGuid().ToString('N')))).FullName
$zipPath = Join-Path $work "FactoryModPanel-$versionName-source.zip"

function Get-BuildInputs {
    $rootFiles = '.gitignore','build.ps1','CHANGELOG.md','FactoryModPanel.uplugin','LICENSE','README.md','README.zh-CN.md',
        'example/FactoryModPanelExample.uplugin','docs/UI设计参考.md','docs/ficsit-app.md','tools/Verify-Release.ps1','tools/preview/build.cmd','tools/preview/preview.cpp','tools/preview/PreviewPlatform.h'
    foreach ($file in $rootFiles) { Get-Item -LiteralPath (Join-Path $PSScriptRoot $file) }
    foreach ($dir in 'Config','Source','Localization','include','example/Config','example/Source','docs/screenshots') {
        Get-ChildItem -Recurse -File -LiteralPath (Join-Path $PSScriptRoot $dir)
    }
}

# Compile the plugin sources through UBT. Share only their input directories with the starter project.
# The marker identifies a mirror created by this script. A developer's existing plugin is used in place.
function Mount-Plugin([string]$Name, [string]$SourceRoot) {
    $destination = Join-Path $projectDir "Mods/$Name"
    if ([IO.Path]::GetFullPath($destination) -eq [IO.Path]::GetFullPath($SourceRoot)) { return }
    $marker = Join-Path $destination '.factorymodpanel-source'
    if (Test-Path -LiteralPath $destination) {
        if (!(Test-Path -LiteralPath $marker) -or (Get-Content -LiteralPath $marker -Raw).Trim() -ne $SourceRoot) {
            throw "$destination already exists. Use the checkout in the starter project's Mods directory or build in a separate starter project."
        }
    } else {
        New-Item -ItemType Directory -Path $destination | Out-Null
        Set-Content -LiteralPath $marker -Value $SourceRoot
    }
    foreach ($nameOfDir in 'Source','Config','Localization') {
        $target = Join-Path $SourceRoot $nameOfDir
        if (!(Test-Path -LiteralPath $target)) { continue }
        $link = Join-Path $destination $nameOfDir
        if (!(Test-Path -LiteralPath $link)) {
            New-Item -ItemType Junction -Path $link -Target $target | Out-Null
        } elseif ((Get-Item -LiteralPath $link).LinkTarget -ne $target) {
            throw "Plugin directory does not point to this checkout: $link"
        }
    }
    Copy-Item -LiteralPath (Join-Path $SourceRoot "$Name.uplugin"),(Join-Path $PSScriptRoot 'LICENSE') -Destination $destination -Force
}

function Invoke-Build([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments | Out-Host
    if ($LASTEXITCODE) { throw "Build tool returned exit code $LASTEXITCODE. See the preceding Unreal build log." }
}

$saved = New-Item -ItemType Directory -Force -Path (Join-Path $projectDir 'Saved')
$lock = [IO.File]::Open((Join-Path $saved '.factorymodpanel-build.lock'), 'OpenOrCreate', 'ReadWrite', 'None')
try {
    $inputs = @{}
    $sourceZip = [IO.Compression.ZipFile]::Open($zipPath, 'Create')
    try {
        foreach ($file in Get-BuildInputs | Sort-Object FullName) {
            $relative = [IO.Path]::GetRelativePath($PSScriptRoot, $file.FullName).Replace('\','/')
            $entry = $sourceZip.CreateEntry($relative, 'Optimal')
            $data = [IO.File]::ReadAllBytes($file.FullName)
            $inputs[$relative] = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($data))
            $output = $entry.Open()
            try { $output.Write($data) } finally { $output.Dispose() }
        }
    } finally { $sourceZip.Dispose() }

    foreach ($plugin in $plugins.GetEnumerator()) { Mount-Plugin $plugin.Key $plugin.Value }
    Invoke-Build (Join-Path $batch 'Build.bat') @('FactoryEditor','Win64','Development',"-Project=$projectFile",'-WaitMutex')
    $artifacts = foreach ($plugin in $plugins.GetEnumerator()) {
        $name = $plugin.Key
        Invoke-Build (Join-Path $batch 'RunUAT.bat') @("-ScriptsForProject=$projectFile",'PackagePlugin',"-Project=$projectFile",
            "-DLCName=$name",'-platform=Win64','-clientconfig=Shipping','-build','-merge','-nodebuginfo','-nocompileeditor','-installed','-utf8output')
        $package = Join-Path $projectDir "Saved/ArchivedPlugins/$name/$name.zip"
        $copy = Join-Path $work "$name.zip"
        Copy-Item -LiteralPath $package -Destination $copy
        & (Join-Path $PSScriptRoot 'tools/Verify-Release.ps1') -Archive $copy -PluginRoot $plugin.Value
    }
    $after = @(Get-BuildInputs)
    if ($after.Count -ne $inputs.Count) { throw 'The set of project inputs changed during the build.' }
    foreach ($file in $after) {
        $relative = [IO.Path]::GetRelativePath($PSScriptRoot, $file.FullName).Replace('\','/')
        if ((Get-FileHash -LiteralPath $file.FullName).Hash -ne $inputs[$relative]) {
            throw "Source changed during the build: $relative. Run the build again."
        }
    }
    $receipt = [ordered]@{
        Source = [IO.Path]::GetFileName($zipPath)
        SourceSHA256 = (Get-FileHash -LiteralPath $zipPath).Hash
        EngineAssociation = $association
        EngineBuild = $version
        SML = $sml.SemVersion
        Wwise = (Get-Content -LiteralPath (Join-Path $projectDir 'Plugins/Wwise/Wwise.uplugin') -Raw | ConvertFrom-Json).VersionName
        Packages = @($artifacts)
    }
    $receipt | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $work 'build-receipt.json')
    $dest = if ($labDev) { Join-Path $labOutput $versionName } else { Join-Path $PSScriptRoot "dist/$versionName" }
    $dist = New-Item -ItemType Directory -Force -Path $dest
    Get-ChildItem -LiteralPath $work -File | Copy-Item -Destination $dist.FullName -Force
    # Keep the original upload path current only after both the build and its checks succeeded.
    $latest = Join-Path $dist.Parent.FullName 'FactoryModPanel.zip'
    $temp = Join-Path $dist.Parent.FullName ("FactoryModPanel." + [guid]::NewGuid().ToString('N') + ".tmp")
    try {
        Copy-Item -LiteralPath (Join-Path $dist.FullName 'FactoryModPanel.zip') -Destination $temp
        [IO.File]::Move($temp, $latest, $true)
    } finally { if ([IO.File]::Exists($temp)) { [IO.File]::Delete($temp) } }
    Get-ChildItem -LiteralPath $dist -File | Select-Object Name,Length
} finally { $lock.Dispose() }
