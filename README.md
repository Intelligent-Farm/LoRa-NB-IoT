# 智能农业监测与控制系统（STM32 LoRa / NB-IoT 下位机）

基于 **STM32F103C8T6** 的分布式智慧农业监测与控制下位机固件工程。系统采用 **采集节点 + 网关端 + 执行器节点（预留）** 的多角色架构，通过 LoRa 实现田间局域无线通信，通过 NB-IoT（MQTT）接入云端 EMQX 代理，完成环境数据自动采集上报与云端指令远程下行控制。

---

## 系统通信架构

```mermaid
flowchart LR
    subgraph Field["田间节点（STM32F103C8T6）"]
        N["采集节点<br/>DEVICE_NODE<br/>5路传感器 + OLED"]
        A["执行器节点（预留）<br/>DEVICE_ACTUATOR<br/>继电器/风机/水泵"]
    end

    G["网关端<br/>DEVICE_GATEWAY<br/>LoRa + NB-IoT + OLED"]
    C["云端 EMQX Broker<br/>+ 上位机 Web 仪表板"]

    N -- "LoRa 上行传感 JSON（5s）" --> G
    G -- "NB-IoT MQTT Publish<br/>farm/sensor/collect" --> C
    C -- "NB-IoT MQTT Subscribe<br/>farm/control/set" --> G
    G -- "LoRa 下行控制 JSON" --> N
    G -. "后续定向 LoRa 控制" .-> A
```

---

## 工程核心特性

- **标准嵌入式 5 层架构**：按 `third_party` → `bsp` → `drivers` → `services` → `apps` 严格分层，协议编解码（`lora_protocol` / `nbiot_protocol` / `sensor_protocol` / `control_protocol`）与硬件驱动完全解耦。
- **单工程多目标隔离编译**：基于 `flash.ps1` 单一真源自动同步 `.eide/eide.yml`，按 `DEVICE_NODE` / `DEVICE_GATEWAY` 目标精确裁剪外设库、传感器与通信模块源码，互不污染。
- **角色独立 OLED 人机界面**：共用底层显示基座（`services/ui/display`），各角色独立维护专属页面（采集端不显示 NB-IoT 信息，网关端实时刷新 `NB CSQ`），支持按键切页与异常提示自动恢复。
- **通信与中断可靠性加固**：
  - LoRa / NB-IoT / JW01 三路串口均启用 RX 内部上拉（`GPIO_Mode_IPU`）、硬件错误标志（`ORE`/`NE`/`FE`/`PE`）过滤、分离 `volatile` 状态与原子复位接收缓冲。
  - **独立看门狗（IWDG，12s）**：覆盖 `node`/`gateway`/`actuator` 全角色，记录看门狗复位源，仅在主循环与有界协议等待中喂狗，遇异常卡死自动复位恢复。
  - **硬件 I2C 死锁解锁与采集单路容错**：`bsp/hi2c` 全步骤带 20ms 超时与 9 脉冲总线自恢复；5 路传感器支持单路重试与故障隔离，单路故障不阻断其余健康通道上报。
  - **下行控制 ACK 回执闭环**：节点/执行器执行后通过 LoRa 回传 `{"ack":1,...}`，网关自动区分传感帧与 ACK 帧，并通过 NB-IoT 发布至 `farm/control/ack`（带 `BUSY` 缓存重试）。
  - NB-IoT 内置断线/连续 3 次发布失败后的 15 秒节流自动重连机制（快速重连失败 2 次自动升级为硬复位 + 重新附着）。
  - 主循环采用 `__WFI()` 中断唤醒休眠，SysTick 1ms 中断锁存按键事件。
- **双 ST-Link 同时在线自动烧录**：按 ST-Link 序列号自动匹配目标板卡，并校验 Cortex-M3 内核修订号防插反烧错。

---

## 目录结构（标准 5 层架构）

```text
LoRa-NB-IoT/
├── third_party/                    # L1 厂商/第三方库
│   ├── cmsis/                      #   startup_stm32f10x_md.s、system_stm32f10x.c/h
│   └── stm32f10x_stdperiph/        #   STM32F10x 标准外设库（inc/、src/）
├── bsp/                            # L2 片上外设 BSP
│   ├── adc/                        #   ADC1 采样封装（仅 node 编译）
│   ├── delay/                      #   SysTick 毫秒/微秒延时与 get_ms() 时基
│   ├── hi2c/                       #   硬件 I2C 带超时读写与 9 脉冲总线解锁（仅 node 编译）
│   ├── iwdg/                       #   独立看门狗（IWDG）初始化、喂狗与复位源检测
│   ├── si2c/                       #   软件模拟 I2C（OLED 专用）
│   ├── sys/                        #   系统时钟配置（72MHz）与位带宏
│   └── uart/                       #   基础串口封装
├── drivers/                        # L3 外设与通信模块驱动
│   ├── hmi/                        #   共用人机交互：oled/、key/、buzzer/、led/
│   ├── sensors/                    #   采集端 5 路传感器（仅 node 编译）：bh1750/、sht30/、sh393/、ph4052/、jw01/
│   ├── actuators/                  #   执行器外设驱动预留目录（见目录内 README.md）
│   └── comm/
│       ├── lora/                   #   LoRa 协议编解码、状态机驱动与串口中断（lora_types/protocol/lora/usart）
│       └── nbiot/                  #   NB-IoT 协议编解码、状态机驱动与串口中断（仅 gateway 编译）
├── services/                       # L4 协议、传输与公共服务框架
│   ├── protocol/                   #   传感器与控制 JSON 协议（sensor_protocol、control_protocol）
│   ├── transport/                  #   传输适配层（lora_transmission、nbiot_transmission）
│   ├── ui/                         #   公共 OLED 显示基座与环境/土壤复用页面（display）
│   └── system/                     #   公共系统初始化、中断入口与集中配置（system_init、board_config、app_config、stm32f10x_it/conf）
├── apps/                           # L5 严格对称的角色应用层（仅 inc/ + src/，每端含独立 board_*.h 引脚总表）
│   ├── node/                       #   采集节点：board_node.h、main_node、acquisition、control_node、display_node
│   ├── gateway/                    #   网关端：board_gateway.h、main_gateway、transmission、storage、control_gateway、display_gateway
│   └── actuator/                   #   执行器节点骨架：board_actuator.h、main_actuator、control_actuator、display_actuator
├── .eide/                          # EIDE 工程配置与双 ST-Link OpenOCD 序列号配置
├── .vscode/                        # VS Code 调试配置（launch.json）与构建任务（tasks.json）
├── flash.ps1                       # 一键编译、同步 EIDE 配置与双 ST-Link 烧录脚本
├── 清理.cmd                         # 构建产物与 IDE/Keil 临时缓存清理脚本
└── 注释风格规范.md                  # Doxygen 中文注释与代码风格规范
```

---

## 硬件引脚分配（STM32F103C8T6）

### 1. 多角色共用外设

| 模块 | 外设接口 | 引脚分配 | 说明 |
| --- | --- | --- | --- |
| **OLED（0.96" SSD1306）** | 软件 I2C | `PB8` (SCL) / `PB9` (SDA) | 128×64 显示屏，全角色共用 |
| **LoRa（ATK-LORA-01）** | `USART1` + `TIM1` | `PA9` (TX) / `PA10` (RX 上拉) / `PA8` (AUX) / `PB15` (MD0) | 115200 bps，默认 CH20、19.2 kbps、20 dBm 透传 |
| **按键（KEY0 / KEY1）** | GPIO 输入 | `PB13` (KEY0) / `PB14` (KEY1) | 1ms SysTick 消抖锁存，`KEY1` 切换 OLED 页面 |
| **蜂鸣器（Buzzer）** | GPIO 输出 | `PB1` | 启动提示、收发反馈与告警节拍 |

### 2. 采集节点专属外设（`DEVICE_NODE`）

| 传感器 / 外设 | 采集量 | 外设接口 | 引脚分配 |
| --- | --- | --- | --- |
| **SHT30** | 空气温度、空气湿度 | 硬件 `I2C2` | `PB10` (SCL) / `PB11` (SDA) |
| **BH1750** | 光照强度（Lux） | 硬件 `I2C1` | `PB6` (SCL) / `PB7` (SDA) / `PB5` (ADDR) |
| **JW01** | 二氧化碳浓度（ppm） | `USART2` + `TIM2` | `PA2` (TX) / `PA3` (RX) |
| **PH4052** | 土壤/溶液 pH 值 | `ADC1_CH0` | `PA0` |
| **SH393** | 土壤湿度（%） | `ADC1_CH1` | `PA1` |
| **板载 LED** | 下行控制演示指示 | GPIO 输出 | `PC13`（低电平点亮） |

### 3. 网关端专属外设（`DEVICE_GATEWAY`）

| 模块 | 外设接口 | 引脚分配 | 说明 |
| --- | --- | --- | --- |
| **NB-IoT（GA7）** | `USART3` + `TIM3` | `PB10` (TX) / `PB11` (RX 上拉) / `PC13` (PWR) / `PC14` (RESET) | 115200 bps，内置 MQTT AT 协议栈 |

> **引脚复用注意**：`PC13` 在采集端用于 LED 演示，在网关端用于 NB-IoT 供电控制（网关主循环严禁调用 `led_set()`）；`PB10`/`PB11` 在采集端接 SHT30（`I2C2`），在网关端接 NB-IoT（`USART3`）。请确保烧录与硬件板卡角色一一对应。

---

## 运行逻辑与 OLED 页面说明

| 角色 | 运行周期与核心流程 | OLED 页面（短按 `KEY1` 循环切换，可立即退出异常横幅） |
| --- | --- | --- |
| **采集节点 (`node`)** | 每 `1s` 采集 5 路传感器（单路重试 + 故障隔离）；每 `3s` 通过 LoRa 打包发送 JSON；接收控制指令执行并回传 LoRa ACK | 1. **Ambient [1/3]**（默认）：温湿度、光照、CO₂<br>2. **Subsurface [2/3]**：土壤湿度、pH<br>3. **Node LoRa [3/3]**：`LoRa` 状态、健康路数 `Sens: X/5 OK/!`、累计发送计数 `TX OK` |
| **网关端 (`gateway`)** | 统一监听 LoRa 上行帧（自动区分传感帧与控制 ACK 帧）：传感帧打标时间戳后发 `farm/sensor/collect`，ACK 帧发 `farm/control/ack`；订阅 `farm/control/set` 下行转发 LoRa；每 `10s` 节流刷新 CSQ | 1. **Gateway [3/3]**（默认）：`LoRa` 状态、`NB-IoT` 连接状态、`NB CSQ` 信号质量<br>2. **Ambient [1/3]**：最近收到的空气环境数据<br>3. **Subsurface [2/3]**：最近收到的土壤数据 |
| **执行器 (`actuator`)** | 预留骨架，待第三块板卡到位后接入定向 LoRa 控制与继电器/PWM 驱动 | 1. **Actuator [1/2]**（默认）：执行器状态<br>2. **Actu LoRa [2/2]**：LoRa 链路与接收统计 |

---

## 通信协议

MQTT 服务器地址、端口、鉴权参数、LoRa 射频参数与采集发送周期统一集中定义于 [`services/system/app_config.h`](services/system/app_config.h)，各板卡的硬件引脚与 NVIC 中断优先级统一集中定义于 `apps/<role>/inc/board_<role>.h`。

- **传感数据上行**（MQTT Topic：`farm/sensor/collect`，QoS 1）：
  ```json
  {"temp":25.5,"air_humi":60.2,"soil_humi":45.3,"light":500.0,"ph":6.8,"co2":400,"time":1735135200}
  ```
- **控制指令下行**（MQTT Topic：`farm/control/set`，QoS 1）：
  ```json
  {"device":"fan","state":1}
  ```
  - 支持的 `device` 类型：`fan`、`pump`、`light`、`valve`、`relay`
  - `state` 取值：`0`（关闭）/ `1`（开启）
- **控制执行回执 ACK 上行**（MQTT Topic：`farm/control/ack`，QoS 1）：
  ```json
  {"ack":1,"device":"fan","state":1,"ok":1}
  ```
  - `ok` 取值：`1`（执行成功）/ `0`（设备不支持或执行失败）

---

## 构建与双 ST-Link 一键烧录

### 环境依赖

- **IDE / 构建**：VS Code + [Embedded IDE (EIDE)](https://marketplace.visualstudio.com/items?itemName=CL.eide)
- **编译器**：Keil ARMCC v5（AC5，需在 VS Code EIDE 设置中配置 `EIDE.ARM.ARMCC5.InstallDirectory`）
- **烧录工具**：OpenOCD（随 EIDE 自动安装）

### 常用命令（在 `LoRa-NB-IoT/` 目录执行 PowerShell）

```powershell
# 1. 仅编译 node 与 gateway（支持追加 -Clean 执行全量清理重编）
.\flash.ps1 all -BuildOnly
.\flash.ps1 all -BuildOnly -Clean

# 2. 将 flash.ps1 中的目录/包含路径/排除项同步写入 .eide/eide.yml
.\flash.ps1 -SyncEide

# 3. 编译并按 ST-Link 序列号自动烧录对应板卡（支持双 ST-Link 同时插在 USB 上）
.\flash.ps1 node             # 仅编译并烧录采集节点（自动校验 Cortex-M3 内核防插反）
.\flash.ps1 gateway          # 仅编译并烧录网关端
.\flash.ps1 all              # 依次编译并烧录双板

# 4. 跳过编译直接烧录已有 hex / 更换新板卡时跳过内核修订号校验
.\flash.ps1 node -NoBuild
.\flash.ps1 node -SkipBoardCheck
```

- 也可直接在 VS Code 中打开 `IntelligentFarm.code-workspace`，通过 `Ctrl+Shift+B` 运行预置任务或使用 F5 启动 `node: OpenOCD` / `gateway: OpenOCD` 在线调试。
- 若需调整双 ST-Link 序列号绑定，请修改 `.eide/stlink-node.cfg` 与 `.eide/stlink-gateway.cfg`。

### 典型固件资源占用（Keil AC5, `-O0`, MicroLIB）

| 目标 | 参与编译源文件 | Flash (ROM) | SRAM (RAM) | 输出产物 |
| --- | --- | --- | --- | --- |
| **`node`** | 47 个 | ~31.9 KB / 64 KB (49.9%) | ~9.5 KB / 20 KB (47.3%) | `build/node/IntelligentFarm.hex` |
| **`gateway`** | 36 个 | ~36.1 KB / 64 KB (56.4%) | ~12.0 KB / 20 KB (60.0%) | `build/gateway/IntelligentFarm.hex` |

### 临时产物清理

双击或命令行运行 `清理.cmd`，一键删除 `build/`、`.cache/`、`.eide/log/` 及 Keil 临时文件（完整保留 5 层源码、`.eide/` 配置、`.cmsis/`、`.pack/` 等重要目录）。

---

## 后续演进计划

- [ ] **LoRa 硬件升级（EBYTE E22-400T22D）**：在 `drivers/comm/` 接入 E22 定点传输驱动，为 `gateway`、`node`、`actuator` 分配独立节点地址与信道。
- [ ] **独立执行器节点上线**：完善 `drivers/actuators/` 外设驱动与 `apps/actuator/` 控制逻辑，在 `flash.ps1` 与 `.eide/eide.yml` 中新增 `actuator` 编译/烧录目标，并将控制功能从采集端 `control_node` 完全迁移至执行器端。

---

## 代码规范与许可证

- 代码注释与排版规范请参考 [`注释风格规范.md`](注释风格规范.md) 及 `.clang-format`。
- 本项目基于 [`LICENSE`](LICENSE) 协议开源。
