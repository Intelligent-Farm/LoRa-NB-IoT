# Actuator App (`apps/actuator/`)

本目录为第三块 STM32F103C8T6 执行器节点（`DEVICE_ACTUATOR`）的应用层实现，负责接收网关下行控制指令、驱动农业执行外设并回传硬件执行回执（ACK）。

## 当前已完成

- **独立构建与烧录目标**：已纳入 `flash.ps1` 与 `.eide/eide.yml`，绑定专用 ST-Link 配置文件 `.eide/stlink-actuator.cfg`（`SN: 330042000600004C5251574E`，`Cortex-M3 r2p1`，`CPUTAPID 0x2ba01477`），可执行 `.\flash.ps1 actuator` 单独编译烧录。
- **职责清晰独立**：采集节点（`apps/node`）专注环境数据采集上报；执行器节点具备 5 路状态管理（`fan` / `pump` / `light` / `valve` / `relay`）、LoRa 控制帧解析与 ACK 回执链路。
- **离线安全默认（Fail-Safe）**：开机自动探测 LoRa；未接入 LoRa 模块时不死锁、不触发看门狗复位，且所有执行通道保持安全关闭。

## 后续待办（硬件到齐后按序推进）

### 1. 第 3 块 E22-T LoRa 模块联调
- 按 `apps/actuator/inc/board_actuator.h` 接线接入 `E22-400T22D`（`USART1`: `PA9 TX → RXD`、`PA10 RX → TXD`，`PA8 AUX`，`PB15 M1`，`M0 → GND`，`VCC 5V/3.3V`）。
- 本节点定点地址为 `0x0003`（网关 `0x0001`、采集 `0x0002`，公共信道 `CH23 = 433.125 MHz`），联调 `上位机 → 网关 → E22 定点下行 → 执行器 → ACK 回执 → 上位机` 全链路控制与自动阈值联动。

### 2. 真实物理执行外设接入（`drivers/actuators/`）
遵循项目三层驱动解耦规范（`bsp/` 总线层 → `drivers/actuators/<dev>/` 板级绑定与芯片驱动 → `control_actuator.c` 业务调度），并在 `board_actuator.h` 统一分配引脚：
- **通风风机（`CONTROL_DEVICE_FAN`）**：接入 `TB6612FNG` + 直流电机小扇叶，使用定时器 PWM（如 `TIM3`）实现开关与多档/无级调速；可选配槽型光电对射模块实现风机转速（RPM）闭环与堵转故障检测。
- **电磁阀 / 温室天窗（`CONTROL_DEVICE_VALVE`）**：接入 `SG90` 9g 舵机，输出 `50 Hz` PWM 控制开合角度（0° / 90°）。
- **灌溉水泵 / 补光灯 / 扩展继电器（`PUMP` / `LIGHT` / `RELAY`）**：分配独立 GPIO 驱动继电器模块或 MOSFET 开关回路。
- **供电隔离规范**：电机、舵机等感性/大电流负载由可调降压模块输出独立 `5.0V` 供电并与 STM32 共地，严禁直接从 STM32 板载 3.3V 取电。

### 3. 本地人机交互与安全增强
- 可选接入 `0.96" OLED`（`PB8/PB9`）与按键 / `EC11` 旋转编码器，支持现场查看各通道开关状态、LoRa 链路状态及断网应急手动启停。
- 增加指令心跳超时保护与异常掉线自动停机策略，并在 `tests/` 中补充执行器控制状态机宿主端单元测试。
