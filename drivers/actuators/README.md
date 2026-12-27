# Actuator Drivers (`drivers/actuators/`)

本目录为执行器节点（`DEVICE_ACTUATOR`）的外设驱动预留目录，属于 5 层架构中的 **L3 外设驱动层（`drivers/`）**。

## 规划内容

按外设独立分子目录存放底层驱动（遵循 `bsp/` 总线层 → `drivers/actuators/<dev>/` 板级绑定与器件驱动 → `apps/actuator/src/control_actuator.c` 业务调度的解耦规范）：

- `pwm_fan/`：`TB6612FNG` + 直流风机 PWM 调速驱动（可选配合槽型光电测速闭环）
- `servo/`：`SG90` 舵机 50 Hz PWM 角度控制驱动（电磁阀/温室天窗）
- `relay/`：多路继电器 / MOSFET 开关量驱动（水泵、补光灯、扩展继电器）

## 构建隔离说明

- `node`、`gateway` 与当前 `actuator` 目标在 `flash.ps1` 与 `.eide/eide.yml` 中暂统一排除 `drivers/actuators`；待首个执行器外设驱动落地后，仅在 `actuator` 目标中放开本目录并补充对应头文件搜索路径。
