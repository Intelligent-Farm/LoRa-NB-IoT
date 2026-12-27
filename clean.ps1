<#
.SYNOPSIS
    清理 LoRa-NB-IoT 工程临时构建产物与 IDE/Keil 缓存文件（保留源码与工程配置）。
.EXAMPLE
    .\clean.ps1
    .\clean.ps1 -DryRun
#>
[CmdletBinding()]
param(
    [switch]$DryRun
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path

Write-Host '==================================================' -ForegroundColor Cyan
Write-Host '  LoRa-NB-IoT 工程临时文件清理脚本 (PowerShell)' -ForegroundColor Cyan
Write-Host '  仅清理构建产物与 IDE/Keil 缓存，不删除源码/配置' -ForegroundColor Cyan
Write-Host '==================================================' -ForegroundColor Cyan
if ($DryRun) {
    Write-Host '[预演模式] 仅列出待清理项，不执行实际删除。' -ForegroundColor Yellow
}
Write-Host ''

$DirsToClean = @(
    'build',
    'DebugConfig',
    'Listings',
    'Objects',
    'RTE',
    '.cache',
    '.eide\log'
)

$FilePatternsToClean = @(
    '*.scvd',
    '*.uvguix.*',
    '*.uvoptx',
    '*.bak',
    '*.dep',
    'JLinkLog.txt',
    '.vscode\*.log',
    '.vscode\*.lock',
    'tests\*.exe'
)

$removedCount = 0

Push-Location $ProjectRoot
try {
    foreach ($relDir in $DirsToClean) {
        $fullDir = Join-Path $ProjectRoot $relDir
        if (Test-Path -LiteralPath $fullDir) {
            Write-Host "[删除目录] $relDir" -ForegroundColor Yellow
            if (-not $DryRun) {
                Remove-Item -LiteralPath $fullDir -Recurse -Force
            }
            $removedCount++
        }
    }

    Write-Host '[清理文件] 扫描 Keil / 调试临时文件与残留日志...' -ForegroundColor DarkCyan
    foreach ($pattern in $FilePatternsToClean) {
        $matches = Get-ChildItem -Path $pattern -File -Force -ErrorAction SilentlyContinue
        foreach ($item in $matches) {
            $relPath = $item.FullName.Substring($ProjectRoot.Length + 1)
            Write-Host "[删除文件] $relPath" -ForegroundColor Yellow
            if (-not $DryRun) {
                Remove-Item -LiteralPath $item.FullName -Force -ErrorAction SilentlyContinue
            }
            $removedCount++
        }
    }

    Write-Host ''
    if ($removedCount -eq 0) {
        Write-Host '工作区已很干净，无需清理。' -ForegroundColor Green
    } elseif ($DryRun) {
        Write-Host "预演完成：共发现 $removedCount 项可清理目标。" -ForegroundColor Green
    } else {
        Write-Host "清理完成！共清理 $removedCount 项（已保留 third_party/、bsp/、drivers/、services/、apps/、.eide/ 配置、.cmsis/、.pack/、docs/ 与 tests/ 源码）。" -ForegroundColor Green
    }
} finally {
    Pop-Location
}
