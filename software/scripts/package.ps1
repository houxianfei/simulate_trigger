param([string]$Version='1.0.2')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
& (Join-Path $PSScriptRoot 'build.ps1') -Configuration Release -TargetKind Test -Run
& (Join-Path $PSScriptRoot 'build.ps1') -Configuration Release -TargetKind GUI
$publish=Join-Path $root 'publish'
New-Item -ItemType Directory -Force $publish | Out-Null
$stamp=Get-Date -Format 'yyyyMMdd_HHmmss'
$name="CameraTrigger_${Version}_win64_$stamp"
$folder=Join-Path $publish $name
New-Item -ItemType Directory $folder | Out-Null
$gui=Join-Path $root 'build/1.0.2/Release/GUI'
foreach($file in @('camera_trigger.exe','ftd2xx.dll','FTDriverLicenceTerms.htm','FTDriverLicenceTermsSummary.htm')) {
    Copy-Item -LiteralPath (Join-Path $gui $file) -Destination $folder
}
Copy-Item -LiteralPath (Join-Path $root 'README.md') -Destination (Join-Path $folder 'README.md')
Copy-Item -LiteralPath (Join-Path $root 'docs') -Destination (Join-Path $folder 'docs') -Recurse
New-Item -ItemType Directory (Join-Path $folder 'licenses') | Out-Null
Copy-Item -LiteralPath (Join-Path $root 'third_party/imgui/LICENSE.txt') -Destination (Join-Path $folder 'licenses/ImGui.txt')
Copy-Item -LiteralPath (Join-Path $root 'third_party/implot/LICENSE') -Destination (Join-Path $folder 'licenses/ImPlot.txt')
New-Item -ItemType Directory (Join-Path $folder 'cfg') | Out-Null
Compress-Archive -Path (Join-Path $folder '*') -DestinationPath (Join-Path $publish "$name.zip")
Get-FileHash -LiteralPath (Join-Path $publish "$name.zip") -Algorithm SHA256
Write-Output (Join-Path $publish "$name.zip")
