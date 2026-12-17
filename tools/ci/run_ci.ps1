<#
.SYNOPSIS
    AgileVision 一键 CI：配置 -> 构建 -> 冒烟测试 -> 编码规范门禁。

.DESCRIPTION
    本地与 GitHub Actions 共用同一入口，避免两套命令漂移。
    默认使用 Visual Studio 2022 多配置生成器（x64）；vcpkg 需已安装 spdlog:x64-windows，
    可用 -VcpkgRoot 指定 vcpkg 根目录（默认读环境变量 VCPKG_ROOT）。

.PARAMETER Configs
    要构建/测试的配置，默认 Release 与 Debug 各跑一遍。

.PARAMETER BuildDir
    构建目录，默认 build/ci。

.PARAMETER VcpkgRoot
    vcpkg 根目录；提供时注入 toolchain 与 x64-windows triplet。

.PARAMETER Python
    Python 可执行文件；缺省按 python -> py 顺序探测。

.EXAMPLE
    pwsh tools/ci/run_ci.ps1
    pwsh tools/ci/run_ci.ps1 -Configs Release -VcpkgRoot E:/Code/vcpkg
#>
[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release')]
    [string[]]$Configs = @('Release', 'Debug'),
    [string]$BuildDir = 'build/ci',
    [string]$VcpkgRoot = $env:VCPKG_ROOT,
    [string]$Python = '',
    [switch]$SkipStyle,
    [switch]$SkipInstall,
    [switch]$Clean,
    [switch]$EnableAsan,
    [string[]]$Targets = @(),
    [string]$TestFilter = ''
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Set-Location $repoRoot

function Invoke-Step {
    param([string]$Name, [scriptblock]$Action)
    Write-Host "==> $Name" -ForegroundColor Cyan
    & $Action
    if($LASTEXITCODE -ne 0){
        throw "Step failed: $Name (exit $LASTEXITCODE)"
    }
}

# 选择本机已安装的 Visual Studio 生成器：GitHub Actions 的 windows-2025 镜像已切到
# VS 2026（v18），写死 VS 2022 会导致 "could not find any instance of Visual Studio"。
function Get-VisualStudioGenerator {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if(-not (Test-Path $vswhere)){ return $null }
    $version = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion 2>$null
    if(-not $version){ return $null }
    $major = [int]([string]$version).Split('.')[0]
    if($major -ge 18){ return 'Visual Studio 18 2026' }
    if($major -eq 17){ return 'Visual Studio 17 2022' }
    return $null
}

if($Clean -and (Test-Path $BuildDir)){
    Remove-Item -Recurse -Force $BuildDir
}

$baseConfigureArgs = @(
    '-S', '.',
    '-B', $BuildDir,
    '-DAGV_BUILD_TESTS=ON'
)
if($EnableAsan){
    $baseConfigureArgs += '-DAGV_ENABLE_ASAN=ON'
}
if($VcpkgRoot){
    $baseConfigureArgs += "-DCMAKE_TOOLCHAIN_FILE=$VcpkgRoot/scripts/buildsystems/vcpkg.cmake"
    $baseConfigureArgs += '-DVCPKG_TARGET_TRIPLET=x64-windows'
}

# 依次尝试：本机检测到的 VS 生成器 -> CMake 默认生成器；任一成功即继续。
$generatorCandidates = @()
$vsGenerator = Get-VisualStudioGenerator
if($vsGenerator){ $generatorCandidates += $vsGenerator }
$generatorCandidates += $null

$configured = $false
foreach($generator in $generatorCandidates){
    $configureArgs = $baseConfigureArgs
    if($generator){
        $configureArgs += @('-G', $generator, '-A', 'x64')
        $label = $generator
    } else {
        $label = 'CMake default generator'
    }
    Write-Host "==> Configure ($label)" -ForegroundColor Cyan
    cmake @configureArgs
    if($LASTEXITCODE -eq 0){
        $configured = $true
        break
    }
    Write-Host "Configure failed with: $label; retrying" -ForegroundColor Yellow
    if(Test-Path $BuildDir){
        Remove-Item -Recurse -Force $BuildDir -ErrorAction SilentlyContinue
    }
}
if(-not $configured){
    throw 'Configure failed for all generator candidates'
}

foreach($config in $Configs){
    if($Targets.Count -gt 0){
        $buildArgs = @('--build', $BuildDir, '--config', $config, '--parallel', '--target') + $Targets
        Invoke-Step "Build $config ($($Targets -join ', '))" { cmake @buildArgs }
    }else{
        Invoke-Step "Build $config" { cmake --build $BuildDir --config $config --parallel }
    }
    $testArgs = @('--test-dir', $BuildDir, '-C', $config, '--output-on-failure')
    if($TestFilter){
        $testArgs += @('-R', $TestFilter)
    }
    Invoke-Step "Test $config" { ctest @testArgs }
}

if(-not $SkipStyle){
    $pythonExe = $Python
    if(-not $pythonExe){
        # 仅看 Get-Command 不够：Windows 的 python 可能是 Store 占位别名，执行时返回 9009。
        foreach($candidateName in @('python', 'py')){
            $candidate = Get-Command $candidateName -ErrorAction SilentlyContinue
            if(-not $candidate){ continue }
            & $candidate.Source --version *> $null
            if($LASTEXITCODE -eq 0){
                $pythonExe = $candidate.Source
                break
            }
        }
    }
    if(-not $pythonExe){
        throw 'Python not found; pass -Python <path> or install Python 3.'
    }
    Invoke-Step 'Style check' { & $pythonExe 'tools/style_check.py' 'source/agile_vision' }
}

if(-not $SkipInstall){
    $installConfig = if($Configs -contains 'Release'){ 'Release' } else { $Configs[0] }
    Invoke-Step "Install $installConfig" { cmake --install $BuildDir --config $installConfig }
}

Write-Host "CI passed: $($Configs -join ', ')" -ForegroundColor Green
