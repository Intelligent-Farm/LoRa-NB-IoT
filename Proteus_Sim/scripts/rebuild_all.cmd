@echo off
chcp 65001 >nul
cd /d "%~dp0..\.."
echo [1/2] 正在编译采集节点、网关节点及虚拟外设仿真固件...
python Proteus_Sim\scripts\build_firmware.py
if errorlevel 1 (
    echo [错误] 固件编译失败，请检查 ARMCC 路径与源码。
    pause
    exit /b 1
)
echo [2/2] 编译完成！Proteus 仿真工程将自动加载最新 HEX 文件。
echo 如需重新生成 .pdsprj 原理图，请运行:
echo   python Proteus_Sim\scripts\generate_schematics.py
pause
