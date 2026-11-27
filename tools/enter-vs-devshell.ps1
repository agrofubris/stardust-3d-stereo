#Requires -Version 7

# The CMake presets target x64 and link against the developer shell's SDK and CRT libraries.
if ($env:VSCMD_ARG_TGT_ARCH -eq 'x64' -and $env:VSCMD_VER -match '^(\d+)\.' -and [int]$Matches[1] -ge 17) {
    return
}

$versionRange = '[17.0,)'
$cppTools = 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vsInstance = $null

if (Test-Path -LiteralPath $vswhere -PathType Leaf) {
    $installed = & $vswhere -latest -version $versionRange -products '*' -requires $cppTools -format json -utf8
    if ($LASTEXITCODE -eq 0 -and $installed) {
        $vsInstance = $installed | ConvertFrom-Json
    }
}

if (-not $vsInstance -and (Get-Module -ListAvailable -Name VSSetup)) {
    Import-Module VSSetup
    $vsInstance = Get-VSSetupInstance | Select-VSSetupInstance -Version $versionRange -Product '*' -Require $cppTools -Latest
}

if (-not $vsInstance -or -not $vsInstance.InstallationPath -or -not $vsInstance.InstanceId) {
    throw 'Visual Studio 2022 or later with the x64 C++ tools was not found. Install the Desktop development with C++ workload and a Windows SDK.'
}

Import-Module (Join-Path $vsInstance.InstallationPath 'Common7/Tools/Microsoft.VisualStudio.DevShell.dll')
Enter-VsDevShell $vsInstance.InstanceId -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
