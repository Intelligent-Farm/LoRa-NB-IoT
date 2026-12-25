@echo off
setlocal

rem 设置控制台代码页为 UTF-8，并切换到脚本所在项目根目录
chcp 65001 >nul
pushd "%~dp0"

echo ==================================================
echo   LoRa-NB-IoT 工程临时文件清理脚本
echo   （仅清理构建产物与 IDE/Keil 缓存，不删除源码/配置）
echo ==================================================
echo.

call :clean_dir "build"
call :clean_dir "DebugConfig"
call :clean_dir "Listings"
call :clean_dir "Objects"
call :clean_dir "RTE"
call :clean_dir ".cache"
call :clean_dir ".eide\log"

echo [清理文件] Keil / 调试临时文件与残留日志...
call :clean_file "*.scvd"
call :clean_file "*.uvguix.*"
call :clean_file "*.uvoptx"
call :clean_file "*.bak"
call :clean_file "*.dep"
call :clean_file "JLinkLog.txt"
call :clean_file ".vscode\*.log"
call :clean_file ".vscode\*.lock"
call :clean_file "tests\*.exe"

echo.
echo 清理完成！（保留 third_party/、bsp/、drivers/、services/、apps/、.eide/ 配置、.cmsis/、.pack/、docs/ 与 tests/ 源码）
popd
exit /b 0

:clean_dir
if exist "%~1" (
    echo [删除目录] %~1
    rd /s /q "%~1"
)
exit /b 0

:clean_file
if exist "%~1" (
    echo [删除文件] %~1
    del /q "%~1" >nul 2>&1
)
exit /b 0
