# Actuator Drivers (`drivers/actuators/`)

本目录为执行器节点（`DEVICE_ACTUATOR`）的外设驱动预留目录，属于 5 层架构中的 **L3 外设驱动层（`drivers/`）**。

## 规划内容（待第三块板卡到位后接入）

按外设独立分子目录存放底层 GPIO / PWM / 继电器驱动，由 `apps/actuator/src/control_actuator.c` 统一调度：

- `relay/`：多路继电器驱动（水泵、电磁阀、补光灯、通风扇等开关量控制）
- `pwm_fan/`（可选）：PWM 调速风扇驱动
- `servo/`（可选）：遮阳帘 / 卷膜舵机驱动

## 构建隔离说明

- `node` 与 `gateway` 目标已在 `flash.ps1` 与 `.eide/eide.yml` 中显式排除 `drivers/actuators`，不会影响现有固件体积与编译速度。
- 后续新增 `actuator` 编译目标时，仅在 `actuator` 目标中放开本目录并加入对应头文件搜索路径。
