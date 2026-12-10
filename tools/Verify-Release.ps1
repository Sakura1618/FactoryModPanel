[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Archive,
    [Parameter(Mandatory)][string]$PluginRoot
)
$ErrorActionPreference = 'Stop'
$descriptor = @(Get-ChildItem -LiteralPath $PluginRoot -File -Filter '*.uplugin')
if ($descriptor.Count -ne 1) { throw "Expected one plugin descriptor in $PluginRoot." }
$name = $descriptor[0].BaseName
$source = Get-Content -LiteralPath $descriptor[0].FullName -Raw | ConvertFrom-Json
$zip = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Archive).Path)
try {
    $files = @{}
    foreach ($entry in $zip.Entries) {
        $path = $entry.FullName.Replace('\', '/')
        if ($path -notmatch '^Windows/' -or $path -match '(^|/)\.\.(/|$)|:|//') { throw "Unexpected archive path $path" }
        if ($files.ContainsKey($path)) { throw "Duplicate archive entry $path" }
        $files[$path] = $entry
    }
    function Read-JsonEntry([string]$Path) {
        if (!$files.ContainsKey($Path)) { throw "Missing $Path in $Archive" }
        $reader = [IO.StreamReader]::new($files[$Path].Open())
        try { $reader.ReadToEnd() | ConvertFrom-Json } finally { $reader.Dispose() }
    }
    function Get-EntryHash($Entry) {
        $stream = $Entry.Open()
        try { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream)) }
        finally { $stream.Dispose() }
    }
    function Read-Locale([IO.Stream]$Stream) {
        # Staging writes Unreal INI files as UTF-8 with a BOM and platform line endings.
        $reader = [IO.StreamReader]::new($Stream, [Text.UTF8Encoding]::new($false, $true), $false)
        try { $reader.ReadToEnd().TrimStart([char]0xFEFF).Replace("`r`n","`n") }
        finally { $reader.Dispose() }
    }
    $packaged = Read-JsonEntry "Windows/$name.uplugin"
    if ($packaged.SemVersion -ne $source.SemVersion -or $packaged.GameVersion -ne $source.GameVersion) {
        throw "The staged descriptor does not match the source version."
    }
    if ($packaged.Description -cne $source.Description) {
        throw "The staged description does not match $name.uplugin."
    }
    if ($packaged.Version -ne [int]($packaged.SemVersion.Split('.')[0])) {
        throw 'SMR requires Version to equal the SemVersion major number.'
    }
    $binaries = [ordered]@{}
    foreach ($target in 'FactoryGameSteam','FactoryGameEGS') {
        $base = 'Windows/Binaries/Win64'
        $manifest = Read-JsonEntry "$base/$target-Win64-Shipping.modules"
        $dll = "$target-$name-Win64-Shipping.dll"
        if ($manifest.BuildId -cne 'SML' -or $manifest.Modules.$name -cne $dll -or !$files.ContainsKey("$base/$dll")) {
            throw "Invalid $target module manifest or missing $dll"
        }
        $binaries[$dll] = Get-EntryHash $files["$base/$dll"]
    }
    if (($binaries.Values | Select-Object -Unique).Count -ne 2) { throw 'Steam and Epic payloads are identical.' }
    foreach ($path in $files.Keys) {
        if ($path -match '\.(dll|exe|sys)$' -and !($binaries.Keys -ccontains ($path -replace '^Windows/Binaries/Win64/',''))) {
            throw "Unexpected executable in the mod package: $path"
        }
    }
    $locales = Join-Path $PluginRoot 'Localization'
    if (Test-Path -LiteralPath $locales) {
        foreach ($file in Get-ChildItem -LiteralPath $locales -File -Filter '*.ini') {
            $path = "Windows/Localization/$($file.Name)"
            if (!$files.ContainsKey($path) -or (Read-Locale $files[$path].Open()) -cne (Read-Locale $file.OpenRead())) {
                throw "Missing or changed translation $path"
            }
        }
    }
    [pscustomobject]@{ Mod = $name; Version = $source.SemVersion; GameVersion = $source.GameVersion
        Archive = [IO.Path]::GetFileName($Archive); SHA256 = (Get-FileHash -LiteralPath $Archive).Hash; Binaries = $binaries }
} finally { $zip.Dispose() }
