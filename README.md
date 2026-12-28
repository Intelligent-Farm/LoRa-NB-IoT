# 智能农业监测与控制系统（STM32 LoRa / NB-IoT 下位机）

基于 **STM32F103C8T6** 的分布式智慧农业监测与控制下位机固件工程。系统采用 **采集节点 + 网关端 + 执行器节点** 的三角色架构，通过 LoRa 实现田间局域无线通信，通过 NB-IoT（MQTT）接入云端 EMQX 代理，并支持网关侧 W25Q64 断网离线缓存与自动补传，完成环境数据自动采集上报与云端指令远程下行控制。

---

## 系统通信架构

```mermaid
flowchart LR
    subgraph Field["田间节点（STM32F103C8T6）"]
        N["采集节点<br/>DEVICE_NODE<br/>5路传感器 + OLED"]
        A["执行器节点<br/>DEVICE_ACTUATOR<br/>LoRa + 5路执行通道"]
    end

    G["网关端<br/>DEVICE_GATEWAY<br/>LoRa + NB-IoT + W25Q64 + OLED"]
    C["云端 EMQX Broker<br/>+ 上位机 Web 仪表板"]

    N -- "LoRa 上行传感 JSON（3s）" --> G
    G -- "NB-IoT MQTT Publish<br/>farm/sensor/collect" --> C
    C -- "NB-IoT MQTT Subscribe<br/>farm/control/set" --> G
    G -- "LoRa 下行控制 JSON" --> A
    A -- "LoRa 执行回执 ACK" --> G
```

---

## 工程核心特性

- **标准嵌入式 5 层架构**：按 `third_party` → `bsp` → `drivers` → `services` → `apps` 严格分层，协议编解码（`lora_protocol` / `nbiot_protocol` / `sensor_protocol` / `control_protocol`）与硬件驱动完全解耦。
- **单工程多目标隔离编译**：基于 `flash.ps1` 单一真源自动同步 `.eide/eide.yml`，按 `DEVICE_NODE` / `DEVICE_GATEWAY` / `DEVICE_ACTUATOR` 目标精确裁剪外设库、传感器、存储与通信模块源码，互不污染。
- **角色独立 OLED 人机界面**：共用底层显示基座（`services/ui/display`），各角色独立维护专属页面（采集端不显示 NB-IoT 信息，网关端实时刷新 `NB CSQ`），支持按键切页与异常提示自动恢复。
- **通信与中断可靠性加固**：
  - LoRa / NB-IoT / JW01 三路串口均启用 RX 内部上拉（`GPIO_Mode_IPU`）、硬件错误标志（`ORE`/`NE`/`FE`/`PE`）过滤、分离 `volatile` 状态与原子复位接收缓冲。
  - **独立看门狗（IWDG，12s）**：覆盖 `node`/`gateway`/`actuator` 全角色，记录看门狗复位源，仅在主循环与有界协议等待中喂狗，遇异常卡死自动复位恢复。
  - **硬件 I2C 死锁解锁与采集单路容错**：`bsp/hi2c` 全步骤带 20ms 超时与 9 脉冲总线自恢复；5 路传感器支持单路重试与故障隔离，单路故障不阻断其余健康通道上报。
  - **下行控制 ACK 回执闭环**：执行器执行后通过 LoRa 回传 `{"ack":1,...}`，网关自动区分传感帧与 ACK 帧，并通过 NB-IoT 发布至 `farm/control/ack`（带 `BUSY` 缓存重试与 LoRa 重传）。
  - **W25Q64 断网离线缓存与补传**：网关端集成硬件 SPI1 + W25Q64（64KB / 1024 条掉电安全环形队列），NB-IoT 断网期间自动落盘缓存，复网后按真实历史时间戳节流补传。
  - NB-IoT 内置断线/连续 3 次发布失败后的 15 秒节流自动重连机制（快速重连失败 2 次自动升级为硬复位 + 重新附着）。
  - 主循环采用 `__WFI()` 中断唤醒休眠，SysTick 1ms 中断锁存按键事件。
- **三 ST-Link 同时在线自动烧录**：按 ST-Link 序列号自动匹配目标板卡，并校验 Cortex-M3 内核修订号（`r2p0` / `r1p1` / `r2p1`）防插反烧错。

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
│   ├── spi/                        #   硬件 SPI 主机封装（仅 gateway 编译）
│   ├── sys/                        #   系统时钟配置（72MHz）与位带宏
│   └── uart/                       #   基础串口封装
├── drivers/                        # L3 外设与通信模块驱动
│   ├── hmi/                        #   共用人机交互：oled/、key/、buzzer/、led/
│   ├── sensors/                    #   采集端 5 路传感器（仅 node 编译）：bh1750/、sht30/、sh393/、ph4052/、jw01/
│   ├── storage/                    #   外部 Flash 驱动（仅 gateway 编译）：w25q64/
│   ├── actuators/                  #   执行器外设驱动预留目录（见目录内 README.md）
│   └── comm/
│       ├── lora/                   #   LoRa 协议编解码、状态机驱动与串口中断（lora_types/protocol/lora/usart）
│       └── nbiot/                  #   NB-IoT 协议编解码、状态机驱动与串口中断（仅 gateway 编译）
├── services/                       # L4 协议、传输与公共服务框架
│   ├── protocol/                   #   传感器与控制 JSON 协议（sensor_protocol、control_protocol）
│   ├── storage/                    #   掉电安全离线缓存环形队列（offline_queue，仅 gateway 编译）
│   ├── transport/                  #   传输适配层（lora_transmission、nbiot_transmission）
│   ├── ui/                         #   公共 OLED 显示基座与环境/土壤复用页面（display）
│   └── system/                     #   公共系统初始化、中断入口与集中配置（system_init、board_config、app_config、stm32f10x_it/conf）
├── apps/                           # L5 严格对称的角色应用层（仅 inc/ + src/，每端含独立 board_*.h 引脚总表）
│   ├── node/                       #   采集节点：board_node.h、main_node、acquisition、display_node
│   ├── gateway/                    #   网关端：board_gateway.h、main_gateway、transmission、storage、control_gateway、display_gateway
│   └── actuator/                   #   执行器节点：board_actuator.h、main_actuator、control_actuator、display_actuator
├── .eide/                          # EIDE 工程配置与三 ST-Link OpenOCD 序列号配置
├── .vscode/                        # VS Code 调试配置（launch.json）与构建任务（tasks.json）
├── flash.ps1                       # 一键编译、同步 EIDE 配置与三 ST-Link 烧录脚本
├── clean.ps1                       # 构建产物与 IDE/Keil 临时缓存清理脚本（PowerShell）
└── COMMENT_STYLE.md                # Doxygen 中文注释与代码风格规范
```

---

## 硬件引脚分配（STM32F103C8T6）

### 1. 多角色共用外设

| 模块 | 外设接口 | 引脚分配 | 说明 |
| --- | --- | --- | --- |
| **OLED（0.96" SSD1306）** | 软件 I2C | `PB8` (SCL) / `PB9` (SDA) | 128×64 显示屏，全角色共用 |
| **LoRa（E22-400T22D）** | `USART1` + `TIM1` | `PA9` (TX→RXD) / `PA10` (RX 上拉→TXD) / `PA8` (AUX 上拉) / `PB15` (M1) / `M0` 接地 | 传输 115200 / 配置 9600，CH23 (433.125 MHz)、19.2 kbps、定点直达 |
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
| **板载 LED** | 状态指示 | GPIO 输出 | `PC13`（低电平点亮） |

### 3. 网关端专属外设（`DEVICE_GATEWAY`）

| 模块 | 外设接口 | 引脚分配 | 说明 |
| --- | --- | --- | --- |
| **NB-IoT（GA7）** | `USART3` + `TIM3` | `PB10` (TX) / `PB11` (RX 上拉) / `PC13` (PWR) / `PC14` (RESET) | 115200 bps，内置 MQTT AT 协议栈 |
| **W25Q64 Flash** | 硬件 `SPI1` | `PA4` (CS) / `PA5` (SCK) / `PA6` (MISO) / `PA7` (MOSI) | 8 MB SPI NOR Flash（3.3V 供电，64 KB 离线缓存队列） |

> **引脚复用注意**：`PC13` 在采集端/执行端为板载 LED，在网关端用于 NB-IoT 供电控制（网关主循环严禁调用 `led_set()`）；`PB10`/`PB11` 在采集端接 SHT30（`I2C2`），在网关端接 NB-IoT（`USART3`）。请确保烧录与硬件板卡角色一一对应。

---

## 运行逻辑与 OLED 页面说明

| 角色 | 运行周期与核心流程 | OLED 页面（短按 `KEY1` 循环切换，可立即退出异常横幅） |
| --- | --- | --- |
| **采集节点 (`node`)** | 每 `1s` 采集 5 路传感器（单路重试 + 故障隔离）；每 `3s` 通过 LoRa 打包发送 JSON | 1. **Ambient [1/3]**（默认）：温湿度、光照、CO₂<br>2. **Subsurface [2/3]**：土壤湿度、pH<br>3. **Node LoRa [3/3]**：`LoRa` 状态、健康路数 `Sens: X/5 OK/!`、累计发送计数 `TX OK` |
| **网关端 (`gateway`)** | 统一监听 LoRa 上行帧（自动区分传感帧与控制 ACK 帧）：传感帧打标时间戳后发 `farm/sensor/collect`（断网自动落盘 W25Q64，复网节流补传），ACK 帧发 `farm/control/ack`；订阅 `farm/control/set` 下行转发 LoRa；每 `10s` 节流刷新 CSQ | 1. **Gateway [3/3]**（默认）：`LoRa` 状态、`NB-IoT` 连接状态与 CSQ、`FL:OK Buf:<N>` 离线缓存状态<br>2. **Ambient [1/3]**：最近收到的空气环境数据<br>3. **Subsurface [2/3]**：最近收到的土壤数据 |
| **执行器 (`actuator`)** | 监听 LoRa 下行控制帧、维护 5 路执行器状态并回传 ACK；未接入 LoRa 时保持安全关闭（Fail-Safe） | 1. **Actuator [1/2]**（默认）：5 路执行器开关状态<br>2. **Actu LoRa [2/2]**：LoRa 链路与接收统计 |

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

## 构建与三 ST-Link 一键烧录

### 环境依赖

- **IDE / 构建**：VS Code + [Embedded IDE (EIDE)](https://marketplace.visualstudio.com/items?itemName=CL.eide)
- **编译器**：Keil ARMCC v5（AC5，需在 VS Code EIDE 设置中配置 `EIDE.ARM.ARMCC5.InstallDirectory`）
- **烧录工具**：OpenOCD（随 EIDE 自动安装）

### 常用命令（在 `LoRa-NB-IoT/` 目录执行 PowerShell）

```powershell
# 1. 仅编译 node、gateway 与 actuator（支持追加 -Clean 执行全量清理重编）
.\flash.ps1 all -BuildOnly
.\flash.ps1 all -BuildOnly -Clean

# 2. 将 flash.ps1 中的目录/包含路径/排除项同步写入 .eide/eide.yml
.\flash.ps1 -SyncEide

# 3. 编译并按 ST-Link 序列号自动烧录对应板卡（支持三 ST-Link 同时插在 USB 上）
.\flash.ps1 node             # 仅编译并烧录采集节点（校验 Cortex-M3 r2p0）
.\flash.ps1 gateway          # 仅编译并烧录网关端（校验 Cortex-M3 r1p1）
.\flash.ps1 actuator         # 仅编译并烧录执行器节点（校验 Cortex-M3 r2p1）
.\flash.ps1 all              # 依次编译并烧录三板

# 4. 跳过编译直接烧录已有 hex / 更换新板卡时跳过内核修订号校验
.\flash.ps1 node -NoBuild
.\flash.ps1 node -SkipBoardCheck
```

- 也可直接在 VS Code 中打开 `IntelligentFarm.code-workspace`，通过 `Ctrl+Shift+B` 运行预置任务或使用 F5 启动 `node: OpenOCD` / `gateway: OpenOCD` / `actuator: OpenOCD` 在线调试。
- 若需调整 ST-Link 序列号绑定，请修改 `.eide/stlink-node.cfg`、`.eide/stlink-gateway.cfg` 与 `.eide/stlink-actuator.cfg`。

### 典型固件资源占用（Keil AC5, `-O0`, MicroLIB）

| 目标 | Flash (ROM) | SRAM (RAM) | 输出产物 |
| --- | --- | --- | --- |
| **`node`** | ~31.0 KB / 64 KB (48.4%) | ~9.5 KB / 20 KB (47.3%) | `build/node/IntelligentFarm.hex` |
| **`gateway`** | ~41.5 KB / 64 KB (64.8%) | ~12.1 KB / 20 KB (60.4%) | `build/gateway/IntelligentFarm.hex` |
| **`actuator`** | ~23.5 KB / 64 KB (36.7%) | ~9.2 KB / 20 KB (45.8%) | `build/actuator/IntelligentFarm.hex` |

### 临时产物清理

在 `LoRa-NB-IoT/` 目录运行 PowerShell `.\clean.ps1`（支持 `-DryRun` 预演），一键删除 `build/`、`.cache/`、`.eide/log/` 及 Keil 临时文件（完整保留 5 层源码、`.eide/` 配置、`.cmsis/`、`.pack/` 等重要目录）。

---

## 后续演进计划

- [x] **LoRa 硬件升级（亿佰特 E22-400T22D）**：在 `drivers/comm/lora/` 适配 E22-T AT 指令、9600/115200 配置自动切频与三节点定点传输（网关 `0x0001`、采集 `0x0002`、执行 `0x0003`，CH23）。
- [ ] **执行器端物理外设联调**：在 `drivers/actuators/` 接入 `TB6612FNG` 风机 PWM 调速、`SG90` 舵机与多路继电器驱动（详见 `apps/actuator/README.md`）。

---

## 代码规范与许可证

- 代码注释与排版规范请参考 [`COMMENT_STYLE.md`](COMMENT_STYLE.md) 及 `.clang-format`。
- 本项目基于 [`LICENSE`](LICENSE) 协议开源。
