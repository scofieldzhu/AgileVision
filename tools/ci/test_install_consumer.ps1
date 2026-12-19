<#
.SYNOPSIS
    验证安装后的 AgileVision CMake 包可以被独立消费者 find_package 并运行。
#>
[CmdletBinding()]
param(
    [string]$Prefix = 'install',
    [string]$BuildDir = 'build/install-consumer',
    [ValidateSet('Debug', 'Release')]
    [string]$Config = 'Release',
    [string]$VcpkgRoot = $env:VCPKG_ROOT
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Set-Location $repoRoot
if(-not (Test-Path $Prefix)){
    throw "Install prefix not found: $Prefix"
}
$prefixFull = (Resolve-Path $Prefix).Path
$prefixPathList = @($prefixFull)
if($VcpkgRoot){
    $vcpkgInstalled = Join-Path $VcpkgRoot 'installed/x64-windows'
    if(Test-Path $vcpkgInstalled){
        $prefixPathList += $vcpkgInstalled
    }
}
$prefixPaths = $prefixPathList -join ';'

$generator = $null
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if(Test-Path $vswhere){
    $version = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion 2>$null
    if($version){
        $major = [int]([string]$version).Split('.')[0]
        if($major -ge 18){ $generator = 'Visual Studio 18 2026' }
        elseif($major -eq 17){ $generator = 'Visual Studio 17 2022' }
    }
}
$configureArgs = @('-S', 'tools/ci/consumer', '-B', $BuildDir, "-DCMAKE_PREFIX_PATH=$prefixPaths")
if($generator){
    $configureArgs += @('-G', $generator, '-A', 'x64')
}
& cmake @configureArgs
if($LASTEXITCODE -ne 0){ throw 'Consumer configure failed' }
& cmake --build $BuildDir --config $Config --target agv_install_consumer
if($LASTEXITCODE -ne 0){ throw 'Consumer build failed' }

$runPath = @((Join-Path $prefixFull 'bin'))
if($VcpkgRoot){
    $vcpkgBin = Join-Path $VcpkgRoot 'installed/x64-windows/bin'
    if(Test-Path $vcpkgBin){ $runPath += $vcpkgBin }
}
$env:PATH = ($runPath -join [IO.Path]::PathSeparator) + [IO.Path]::PathSeparator + $env:PATH
$exe = Get-ChildItem $BuildDir -Recurse -Filter 'agv_install_consumer*.exe' | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if(-not $exe){ throw 'Consumer executable not found' }
& $exe.FullName
if($LASTEXITCODE -ne 0){ throw "Consumer execution failed (exit $LASTEXITCODE)" }
Write-Host 'Install consumer passed' -ForegroundColor Green
