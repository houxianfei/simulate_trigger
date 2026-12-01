param(
    [ValidateSet('Debug','Release')][string]$Configuration='Release',
    [ValidateSet('GUI','Test','Render')][string]$TargetKind='GUI',
    [switch]$Run
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$vswhere='C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe'
$vs=& $vswhere -version '[16.0,17.0)' -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio 2019 C++ build tools are required.' }
$msbuild=Join-Path $vs 'MSBuild/Current/Bin/MSBuild.exe'
& $msbuild (Join-Path $root 'camera_trigger.vcxproj') /m /nologo /verbosity:minimal "/p:Configuration=$Configuration" /p:Platform=x64 "/p:TargetKind=$TargetKind"
if ($LASTEXITCODE -ne 0) { throw 'C++ build failed.' }
$name=if($TargetKind -eq 'GUI'){'camera_trigger.exe'}else{"camera_trigger_$TargetKind.exe"}
$executable=Join-Path $root "build/1.0.2/$Configuration/$TargetKind/$name"
if ($Run) {
    if ($TargetKind -eq 'GUI') { throw 'Launch the GUI executable directly; automated Run is only for hardware-free tests.' }
    & $executable
    if ($LASTEXITCODE -ne 0) { throw 'Validation failed.' }
}
Write-Output $executable
