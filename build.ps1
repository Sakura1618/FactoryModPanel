param(
    [string]$GameRoot,
    [string]$Profile = "$PSScriptRoot\profiles\steam-523335.json"
)

$ErrorActionPreference = 'Stop'
if (!$GameRoot) {
    throw "Specify the Satisfactory install directory with -GameRoot '<path>'."
}
$work = Join-Path $PSScriptRoot ".work\build-$([Guid]::NewGuid().ToString('N'))"
$dist = Join-Path $PSScriptRoot 'dist'
$vendor = Join-Path $PSScriptRoot 'vendor\minhook'
$bindings = Get-Content -LiteralPath $Profile -Raw | ConvertFrom-Json

$header = @('#pragma once', '#include <cstddef>', 'namespace Game {')
$header += "inline constexpr char SmlConfigMenuIdentity[] = `"$($bindings.smlConfigMenuIdentity)`";"
foreach ($component in $bindings.components.PSObject.Properties) {
    $file = Join-Path $GameRoot $component.Value.path
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $component.Value.sha256) {
        throw "Unsupported game binary $file"
    }
    $header += "inline constexpr char $($component.Name)Identity[] = `"$($component.Value.rsds)`";"
}
foreach ($field in @($bindings.fields.PSObject.Properties) + @($bindings.rvas.PSObject.Properties)) {
    $header += "inline constexpr std::size_t $($field.Name) = $($field.Value);"
}
$header += '}'
New-Item -ItemType Directory -Force -Path $work,$dist | Out-Null
$header | Set-Content -LiteralPath "$work\GameBindings.h" -Encoding Ascii

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio x64 C++ Build Tools are required.' }
$prefix = 'FactoryGameSteam'
$plugin = 'FactoryModPanel'
$sample = 'FactoryModPanelExample'
$pluginStage = Join-Path $work "package\$plugin"
$sampleStage = Join-Path $work "package\$sample"
$pluginBin = Join-Path $pluginStage 'Binaries\Win64'
$sampleBin = Join-Path $sampleStage 'Binaries\Win64'
New-Item -ItemType Directory -Force -Path $pluginBin,$sampleBin | Out-Null

$compile = @"
@echo off
call "%FMP_BUILD_VCVARS%" >nul || exit /b 1
set "MINHOOK=..\..\vendor\minhook"
cl /nologo /c /O2 /MT /I"%MINHOOK%\include" "%MINHOOK%\src\buffer.c" "%MINHOOK%\src\hook.c" "%MINHOOK%\src\trampoline.c" "%MINHOOK%\src\hde\hde64.c" || exit /b 1
cl /nologo /std:c++20 /EHsc /utf-8 /O2 /MT /W4 /WX /wd4191 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /LD /I. /I"..\..\include" /I"%MINHOOK%\include" "..\..\src\Panel.cpp" "..\..\src\SmlSettings.cpp" "..\..\src\Module.cpp" buffer.obj hook.obj trampoline.obj hde64.obj /link /OUT:"package\$plugin\Binaries\Win64\$prefix-$plugin-Win64-Shipping.dll" /IMPLIB:"$plugin.lib" shell32.lib user32.lib || exit /b 1
cl /nologo /std:c++20 /EHsc /utf-8 /O2 /MT /W4 /WX /wd4191 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /LD /I"..\..\include" /I"..\..\src" "..\..\example\Module.cpp" /link /OUT:"package\$sample\Binaries\Win64\$prefix-$sample-Win64-Shipping.dll" /IMPLIB:"$sample.lib" || exit /b 1
"@
$compileFile = Join-Path $work 'compile.cmd'
Set-Content -LiteralPath $compileFile -Value $compile -Encoding Ascii
$previousVcvars = $env:FMP_BUILD_VCVARS
Push-Location $work
try {
    $env:FMP_BUILD_VCVARS = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
    & cmd.exe /d /c compile.cmd
    if ($LASTEXITCODE -ne 0) { throw 'Factory Mod Panel build failed.' }
} finally {
    Pop-Location
    $env:FMP_BUILD_VCVARS = $previousVcvars
}

Copy-Item -LiteralPath "$PSScriptRoot\$plugin.uplugin","$PSScriptRoot\LICENSE" -Destination $pluginStage
Copy-Item -LiteralPath "$vendor\LICENSE.txt" -Destination "$pluginStage\LICENSE-MinHook.txt"
$localization = New-Item -ItemType Directory -Path "$pluginStage\Localization"
Get-ChildItem -LiteralPath "$PSScriptRoot\Localization" -File -Filter '*.ini' |
    Copy-Item -Destination $localization.FullName
Copy-Item -LiteralPath "$PSScriptRoot\example\$sample.uplugin" -Destination $sampleStage -Force
Copy-Item -LiteralPath "$PSScriptRoot\LICENSE" -Destination $sampleStage

function New-ModArchive([string]$Stage, [string]$EntryRoot, [string]$Destination) {
    $temp = "$Destination.$([Guid]::NewGuid().ToString('N')).tmp"
    try {
        $archive = [System.IO.Compression.ZipFile]::Open($temp, 'Create')
        try {
            foreach ($file in Get-ChildItem -LiteralPath $Stage -Recurse -File) {
                $relative = [IO.Path]::GetRelativePath($Stage, $file.FullName).Replace('\', '/')
                [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                    $archive, $file.FullName, "$EntryRoot/$relative", 'Optimal'
                ) | Out-Null
            }
        } finally { $archive.Dispose() }
        [IO.File]::Move($temp, $Destination, $true)
    } finally {
        if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp }
    }
    Get-Item -LiteralPath $Destination
}

foreach ($name in $plugin,$sample) {
    $stage = Join-Path $work "package\$name"
    @{ BuildId = 'SML'; Modules = @{ $name = "$prefix-$name-Win64-Shipping.dll" } } | ConvertTo-Json |
        Set-Content -LiteralPath "$stage\Binaries\Win64\$prefix-Win64-Shipping.modules" -Encoding Ascii
    $version = (Get-Content -LiteralPath "$stage\$name.uplugin" -Raw | ConvertFrom-Json).SemVersion
    New-ModArchive -Stage $stage -EntryRoot $name -Destination (Join-Path $dist "$name-$version-Steam.zip")
}

# SMR's multi-target layout places the plugin files directly inside Windows/.
New-ModArchive -Stage $pluginStage -EntryRoot 'Windows' -Destination (Join-Path $dist "$plugin.zip")
