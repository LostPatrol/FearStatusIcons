# Author and verify the Blueprint-only Fear Status Icons release ZIP.
#Requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games/UE_4.27'),
    [string]$BuildRoot = 'D:/DRGModBuild/FearStatusIcons',
    [string]$Version = '1.0.0'
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
$root = Split-Path $PSScriptRoot -Parent
$source = Join-Path $root 'engine/FSD'
$evidence = Join-Path $BuildRoot ('evidence-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
$project = Join-Path $BuildRoot 'FSD.uproject'
$engine = Join-Path $EngineRoot 'Engine'
$editor = Join-Path $engine 'Binaries/Win64/UE4Editor-Cmd.exe'
$unrealPak = Join-Path $engine 'Binaries/Win64/UnrealPak.exe'
$dist = Join-Path $root 'dist'
$null = New-Item -ItemType Directory -Path $BuildRoot,$evidence,$dist -Force
Copy-Item -LiteralPath (Join-Path $source 'FSD.uproject'),(Join-Path $source 'Source') -Destination $BuildRoot -Recurse -Force
Write-Host "Build evidence $evidence"

# Preserve the useful failure output for each tool invocation.
function Invoke-Stage([string]$Tool, [string]$Stage, [string[]]$Arguments) {
    $log = Join-Path $evidence "$Stage.log"
    & $Tool @Arguments *> $log
    if ($LASTEXITCODE -ne 0) {
        Get-Content -LiteralPath $log -Tail 55 | Write-Host
        throw "$Stage failed. See $log"
    }
}

$common = @($project, '-unattended', '-nullrhi', '-nosplash', '-nosound', '-nocrashreports')
Invoke-Stage (Join-Path $engine 'Build/BatchFiles/Build.bat') 'compile' @(
    'FSDEditor','Win64','Development',"-Project=$project",'-WaitMutex','-NoHotReloadFromIDE')
Invoke-Stage $editor 'author' ($common + @('-run=FearAuthor', "-abslog=$evidence/author-editor.log"))
$cooked = Join-Path $evidence 'Cooked'
Invoke-Stage $editor 'cook' ($common + @('-run=Cook','-TargetPlatform=WindowsNoEditor','-NoDefaultMaps',
    '-NoGameAlwaysCook','-unversioned',"-CookDir=$BuildRoot/Content/FearStatusIcons",
    "-OutputDir=$cooked","-abslog=$evidence/cook-editor.log"))
$registry = Join-Path $evidence 'AssetRegistry.bin'
Invoke-Stage $editor 'registry' ($common + @('-run=FearAuthor', "-RegistryInput=$cooked/FSD/AssetRegistry.bin",
    "-RegistryOutput=$registry","-abslog=$evidence/registry-editor.log"))

# Publish only the owned mission loader and the shared status asset.
$files = [ordered]@{ 'AssetRegistry.bin' = $registry }
foreach ($name in 'InitCave','PAF_FearStatusIcons') {
    foreach ($extension in 'uasset','uexp') {
        $relative = "Content/FearStatusIcons/$name.$extension"
        $files[$relative] = Join-Path $cooked "FSD/$relative"
    }
}
$response = Join-Path $evidence 'pak-response.txt'
$files.GetEnumerator() | ForEach-Object {
    if (!(Test-Path -LiteralPath $_.Value -PathType Leaf)) { throw "Missing $($_.Value)" }
    '"{0}" "../../../FSD/{1}"' -f $_.Value, $_.Key
} | Set-Content -LiteralPath $response -Encoding utf8NoBOM
$pak = Join-Path $evidence 'FearStatusIcons_P.pak'
Invoke-Stage $unrealPak 'pack' @($pak,"-Create=$response",'-abslog=NUL')
Invoke-Stage $unrealPak 'verify' @($pak,'-Verify','-abslog=NUL')
Invoke-Stage $unrealPak 'list' @($pak,'-List','-abslog=NUL')
$list = Get-Content -LiteralPath "$evidence/list.log" -Raw
$entries = @([regex]::Matches($list, '"([^"\r\n]+)" offset: \d+, size: \d+ bytes') |
    ForEach-Object { $_.Groups[1].Value })
if ($list -notmatch '(?m)Mount point \.\./\.\./\.\./FSD/\r?$' -or
    (Compare-Object @($files.Keys) $entries -CaseSensitive) -or
    !(Select-String -LiteralPath "$evidence/verify.log" -SimpleMatch "healthy, $($files.Count) files checked." -Quiet)) {
    throw "The Pak contains an unexpected payload. See $evidence."
}

$archive = Join-Path $dist "FearStatusIcons-$Version.zip"
$shipPak = Join-Path $dist (Split-Path $pak -Leaf)
Copy-Item -LiteralPath $pak -Destination $shipPak -Force
Compress-Archive -LiteralPath $shipPak,(Join-Path $root 'LICENSES.txt') -DestinationPath $archive -Force
Get-FileHash -LiteralPath $shipPak,$archive
