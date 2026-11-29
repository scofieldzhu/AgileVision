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
    [switch]$Clean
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

if($Clean -and (Test-Path $BuildDir)){
    Remove-Item -Recurse -Force $BuildDir
}

$configureArgs = @(
    '-S', '.',
    '-B', $BuildDir,
    '-G', 'Visual Studio 17 2022',
    '-A', 'x64',
    '-DAGV_BUILD_TESTS=ON'
)
if($VcpkgRoot){
    $configureArgs += "-DCMAKE_TOOLCHAIN_FILE=$VcpkgRoot/scripts/buildsystems/vcpkg.cmake"
    $configureArgs += '-DVCPKG_TARGET_TRIPLET=x64-windows'
}

Invoke-Step 'Configure' { cmake @configureArgs }

foreach($config in $Configs){
    Invoke-Step "Build $config" { cmake --build $BuildDir --config $config --parallel }
    Invoke-Step "Test $config" { ctest --test-dir $BuildDir -C $config --output-on-failure }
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
