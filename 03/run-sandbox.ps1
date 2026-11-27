# 啟動 Sandbox 視窗（在 Windows PowerShell 執行）
#
# 用法:
#   .\run-sandbox.ps1            # 正常開窗，ESC 或關閉視窗結束
#   .\run-sandbox.ps1 -Frames 15 # 跑 15 幀後自動關閉（驗證用）
#
# 說明: 工具鏈是 WSL 內的 Linux 執行檔，所以實際上是呼叫 wsl.exe 執行。
param(
    [int]$Frames = 0
)

$ErrorActionPreference = 'Stop'

$engineDir = Join-Path $PSScriptRoot 'engine'
$exe = Join-Path $engineDir 'build/bin/Sandbox'

if (-not (Test-Path $exe)) {
    Write-Error "找不到 $exe，請先在 WSL 內建置：cd engine; source ../_toolchain/env.sh; cmake --build build"
    exit 1
}

$bashCommand = 'source ../_toolchain/env.sh && exec ./build/bin/Sandbox'
if ($Frames -gt 0) {
    $bashCommand = "source ../_toolchain/env.sh && ENGINE_TEST_FRAMES=$Frames exec ./build/bin/Sandbox"
}

Write-Host "啟動 Sandbox（視窗標題: Sandbox - M2）..."
wsl.exe --cd $engineDir bash -lc $bashCommand
exit $LASTEXITCODE
