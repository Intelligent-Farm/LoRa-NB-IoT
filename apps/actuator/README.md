# Actuator App Skeleton (`apps/actuator/`)

本目录为第三块 STM32F103C8T6 + LoRa 执行器节点（`DEVICE_ACTUATOR`）预留的应用骨架。

## 当前状态（第一步）

- 当前仅保留编译隔离后的代码骨架，未加入 `.eide/eide.yml` 和 `flash.ps1` 的默认烧录目标。
- `node` 与 `gateway` 构建目标均已显式排除 `apps/actuator/`，互不干扰。
- 当前系统 LoRa 仍保持透明传输模式（`LORA_TMODE_TT`），采集节点的 `control_node_poll()` 暂保留 PC13 演示功能。

## 后续接入计划（第二步：第三块板卡到位后）

1. 在 `services/transport/lora_transmission.*`（以及 `drivers/comm/lora/`）中切换 LoRa 为定向传输模式（`LORA_TMODE_DT` 或 E22 定点模式），为 `gateway`、`node`、`actuator` 分配独立地址与信道策略。
2. 在 `drivers/actuators/` 中实现各外设（风扇、水泵、补光灯、电磁阀、继电器）的底层 GPIO/PWM 输出驱动，并在 `apps/actuator/src/control_actuator.c` 中完成命令调度。
3. 在 `flash.ps1` 中新增 `actuator` 目标及对应的 ST-Link 序列号绑定，执行 `.\flash.ps1 -SyncEide` 自动同步 `.eide/eide.yml`，并补充 `.eide/env.ini`、`.eide/files.options.yml`、`.eide/stlink-actuator.cfg` 与 `.vscode/launch.json`。
4. 将下行控制执行从 `apps/node` 迁移至 `apps/actuator`。
