# 智能农业监测与控制系统（STM32 LoRa / NB-IoT 下位机）

基于 **STM32F103C8T6** 的分布式智慧农业监测与控制下位机固件工程。系统采用 **采集节点 + 网关端 + 执行器节点** 三角色架构，通过 **亿佰特 E22-400T22D LoRa** 实现田间定点无线通信，通过 **GA7 NB-IoT（MQTT）** 接入云端 EMQX 代理，并集成 **W25Q64 断网离线缓存 + 断网边缘自动联动 + 表驱动 OLED 人机交互**，实现感知、存储、自治与远程控制的完整闭环。

---

## 系统通信架构

```mermaid
flowchart LR
    subgraph Field["田间终端（STM32F103C8T6）"]
        N["采集节点<br/>DEVICE_NODE (0x0002)<br/>5路传感器 + OLED"]
        A["执行器节点<br/>DEVICE_ACTUATOR (0x0003)<br/>EC11旋钮 + OLED + 5路通道"]
    end

    G["网关端<br/>DEVICE_GATEWAY (0x0001)<br/>LoRa + NB-IoT + W25Q64 + 边缘联动"]
    C["云端 EMQX Broker<br/>+ 上位机 Web 平台"]

    N -- "LoRa 定点上行 JSON（3s，含 health 掩码）" --> G
    G -- "NB-IoT MQTT Publish<br/>farm/sensor/collect" --> C
    C -- "NB-IoT MQTT Subscribe<br/>farm/control/set & rules" --> G
    G -- "LoRa 定点下行控制 JSON" --> A
    A -- "LoRa 执行回执 ACK" --> G
    G -- "NB-IoT MQTT Publish<br/>farm/control/ack" --> C
```

---

## 工程核心特性

- **标准嵌入式 5 层架构**：按 `third_party` → `bsp` → `drivers` → `services` → `apps` 严格分层，核心协议编解码、离线队列、边缘联动与分页调度完全脱离硬件，支持宿主机 GCC 全模拟单元测试（8 套套件、1,088+ 断言）。
- **单工程三目标隔离编译与三 ST-Link 自动烧录**：基于 `flash.ps1` 单一真源同步 `.eide/eide.yml`，按 `DEVICE_NODE` / `DEVICE_GATEWAY` / `DEVICE_ACTUATOR` 精确裁剪源码，并按 ST-Link 序列号 + Cortex-M3 内核修订号防烧错。
- **表驱动多页 OLED 人机交互**：`services/ui/display_pager` 统一管理页码 `[x/N]`、脏检测与错误驻留横幅，三端各自注册静态页面表；网关端支持 `Rules [4/4]` 规则详情页（`KEY0` 短按切条），执行端集成 `TIM4` 硬件正交 `EC11` 旋钮选通道 + `KEY1` 长按本地翻转同步云端。
- **高可靠通信与容错机制**：
  - **E22-400T22D 定点通信**：CH23（433.125 MHz）、19.2 kbps、`LORA_TPOWER_LOW`（10 dBm 近距稳态功率，避免接收饱和）、配置模式自动切 9600/115200 波特率。
  - **GA7 NB-IoT 稳定在线**：开机关闭 PSM/eDRX/深休眠、30s MQTT Keepalive 保活下行链路，支持 15s 节流重连与连续 AT 探活失败后的硬件复位自愈。
  - **全链路双向队列与回执闭环**：网关与执行端均采用 6 槽按设备去重环形 ACK 队列，配合 1.2s LoRa 自动重传与乐观状态失败回滚。
  - **W25Q64 断网缓存与边缘自治**：64 KB（1024 条）掉电安全离线传感队列 + 独立 4 KB CRC-32 扇区持久化最多 8 条回差联动规则；NB-IoT 断网且处于自动模式时网关自动接管，现场手动翻转触发 60 秒人工优先退避。
  - **看门狗与总线容错**：全角色 12s 独立看门狗（IWDG）、硬件 I2C 20ms 超时与 9 脉冲总线自恢复、5 路传感器独立重试与健康掩码上报、三路串口 PRIMASK 临界区保护与帧间隔定时器防误触发。

---

## 目录结构（标准 5 层架构）

```text
LoRa-NB-IoT/
├── third_party/                    # L1 厂商库（CMSIS、STM32F10x StdPeriph）
├── bsp/                            # L2 片上外设 BSP（adc/delay/hi2c/iwdg/si2c/spi/sys/uart）
├── drivers/                        # L3 外设与通信模块驱动
│   ├── hmi/                        #   oled/、key/、buzzer/、led/、encoder/（执行端 TIM4 EC11）
│   ├── sensors/                    #   采集端 5 路传感器：bh1750/、sht30/、sh393/、ph4052/、jw01/
│   ├── storage/                    #   外部 Flash 驱动（仅 gateway）：w25q64/
│   ├── actuators/                  #   执行端物理外设驱动预留目录（见目录内 README.md）
│   └── comm/                       #   lora/（E22-400T22D）、nbiot/（GA7，仅 gateway）
├── services/                       # L4 硬件无关协议、存储、联动与 UI 服务
│   ├── protocol/                   #   sensor_protocol、control_protocol
│   ├── storage/                    #   offline_queue（仅 gateway）
│   ├── automation/                 #   edge_automation（仅 gateway）
│   ├── transport/                  #   lora_transmission、nbiot_transmission
│   ├── ui/                         #   display_pager、display
│   └── system/                     #   system_init、board_config、app_config、stm32f10x_it/conf
├── apps/                           # L5 三角色对称应用层（各含 inc/board_<role>.h）
│   ├── node/                       #   采集节点：main_node、acquisition、display_node
│   ├── gateway/                    #   网关端：main_gateway、transmission、storage、control_gateway、display_gateway
│   └── actuator/                   #   执行器节点：main_actuator、control_actuator、display_actuator
├── .eide/                          # EIDE 工程与三 ST-Link 序列号配置
├── .vscode/                        # VS Code 调试与任务配置
├── flash.ps1                       # 编译、EIDE 同步与三 ST-Link 一键烧录脚本
├── clean.ps1                       # 构建与临时缓存清理脚本
├── AGENTS.md                       # AI 与工程协作指南
└── COMMENT_STYLE.md                # Doxygen 中文注释与排版规范
```

---

## 硬件引脚分配（STM32F103C8T6）

### 1. 多角色共用外设

| 模块 | 外设接口 | 引脚分配 | 说明 |
| :--- | :--- | :--- | :--- |
| **OLED（0.96" SSD1306）** | 软件 I2C | `PB8` (SCL) / `PB9` (SDA) | 128×64 显示屏，3.3V 供电 |
| **LoRa（E22-400T22D）** | `USART1` + `TIM1` | `PA9` (TX→RXD) / `PA10` (RX→TXD) / `PA8` (AUX) / `PB15` (M1) / `M0` 接地 | 传输 115200 / 配置 9600，CH23、19.2 kbps、10 dBm 定点直达 |
| **按键（KEY0 / KEY1）** | GPIO 下拉输入 | `PB13` (KEY0) / `PB14` (KEY1) | 按键另一端接 `3.3V`，1ms SysTick 消抖锁存 |
| **蜂鸣器（Buzzer）** | GPIO 输出 | `PB1` | 启动、收发与操作反馈提示音 |

### 2. 采集节点专属外设（`DEVICE_NODE`）

| 传感器 / 外设 | 采集量 | 外设接口 | 引脚分配 | 供电 |
| :--- | :--- | :--- | :--- | :--- |
| **SHT30** | 空气温度、空气湿度 | 硬件 `I2C2` | `PB10` (SCL) / `PB11` (SDA) | 3.3V |
| **BH1750** | 光照强度（Lux） | 硬件 `I2C1` | `PB6` (SCL) / `PB7` (SDA) / `PB5` (ADDR) | 3.3V |
| **JW01** | CO₂ 浓度（ppm） | `USART2` + `TIM2` | `PA2` (TX) / `PA3` (RX) | 5V |
| **PH4052** | 土壤 pH 值 | `ADC1_CH0` | `PA0` | 5V |
| **SH393** | 土壤湿度（%） | `ADC1_CH1` | `PA1` | 3.3V |
| **板载 LED** | 状态指示 | GPIO 输出 | `PC13`（低电平点亮） | 3.3V |

### 3. 网关端专属外设（`DEVICE_GATEWAY`）

| 模块 | 外设接口 | 引脚分配 | 说明 |
| :--- | :--- | :--- | :--- |
| **NB-IoT（GA7）** | `USART3` + `TIM3` | `PB10` (TX) / `PB11` (RX) / `PC13` (PWR) / `PC14` (RESET) | 115200 bps，5V 供电，禁用休眠 + 30s Keepalive |
| **W25Q64 Flash** | 硬件 `SPI1` | `PA4` (CS) / `PA5` (SCK) / `PA6` (MISO) / `PA7` (MOSI) | 3.3V 供电；`0x000000` 离线队列（64 KB），`0x010000` 边缘规则（4 KB） |

### 4. 执行器节点专属外设（`DEVICE_ACTUATOR`）

| 模块 | 外设接口 | 引脚分配 | 说明 |
| :--- | :--- | :--- | :--- |
| **EC11 旋转编码器** | `TIM4` 硬件正交解码 | `PB6` (A 相) / `PB7` (B 相) | 4 倍频每格 4 计数，顺/逆时针切换 5 路执行器光标 |
| **物理执行外设（预留）** | GPIO / PWM | 见 [`apps/actuator/README.md`](apps/actuator/README.md) | 规划接入风扇、水泵、补光灯、电磁阀与继电器物理驱动 |

> **安全提醒**：`5V` 电源轨与 `3.3V` 电源轨须严格分轨共地，严禁短接；`PC13` 在网关端用于 NB-IoT 供电使能，严禁调用 `led_set()`。

---

## 运行逻辑与 OLED 页面说明

| 角色 | 核心流程 | 按键 / 旋钮交互与页面 |
| :--- | :--- | :--- |
| **采集节点 (`node`)** | 每 `1s` 采集 5 路传感器（独立重试 + 故障隔离）；每 `3s` 定点上报 JSON（含 `health` 掩码） | 短按 `KEY1` 循环切换：`Ambient [1/3]` → `Subsurface [2/3]` → `Node LoRa [3/3]`（显示 `LoRa`、`Sens: X/5`、`TX OK`） |
| **网关端 (`gateway`)** | 监听 LoRa 上行传感与 ACK 帧、MQTT 双向收发、断网落盘 W25Q64 与复网补传、断网自动执行边缘回差联动 | 短按 `KEY1` 切换 4 页：`Ambient [1/4]` → `Subsurface [2/4]` → `Gateway [3/4]`（默认，显示 LoRa / NB CSQ / Flash 缓存 / 边缘状态）→ `Rules [4/4]`；<br>短按 `KEY0` 快捷进入 `Rules [4/4]` 并在规则页内逐条翻阅已同步的联动规则 |
| **执行器 (`actuator`)** | 接收 LoRa 控制帧、更新 5 路状态并经 6 槽 ACK 队列回传网关；支持现场手动接管 | 旋转 `EC11` 移动通道光标；短按 `KEY1` 切换 `Actuator [1/2]` / `Actu LoRa [2/2]`；长按 `KEY1`（800ms）翻转当前选中通道并同步上报云端 |

---

## 通信协议

所有地址、信道与 MQTT 参数集中定义于 [`services/system/app_config.h`](services/system/app_config.h)：

- **传感数据上行**（`farm/sensor/collect`，QoS 1）：
  ```json
  {"temp":25.5,"air_humi":60.2,"soil_humi":45.3,"light":500.0,"ph":6.8,"co2":400,"time":1798588200,"health":31}
  ```
- **控制指令下行**（`farm/control/set`，QoS 1）：
  ```json
  {"device":"fan","state":1}
  ```
- **控制回执 ACK 上行**（`farm/control/ack`，QoS 1）：
  ```json
  {"ack":1,"device":"fan","state":1,"ok":1}
  ```
- **边缘联动规则同步**（`farm/control/rules`，Retained）：
  ```json
  {"m":1,"r":[[0,1,1,300,270,60],[2,2,0,300,450,60]]}
  ```

---

## 构建、测试与烧录

```powershell
# 编译全部三端目标（支持 -Clean 全量清理重编）
.\flash.ps1 all -BuildOnly

# 同步 flash.ps1 目录/宏配置至 .eide/eide.yml
.\flash.ps1 -SyncEide

# 编译并按 ST-Link 序列号自动烧录对应板卡
.\flash.ps1 node
.\flash.ps1 gateway
.\flash.ps1 actuator
.\flash.ps1 all

# 运行宿主机 GCC 单元测试（8 个套件）
.\tests\run_tests.ps1

# 清理本地构建产物与 IDE 缓存（支持 -DryRun）
.\clean.ps1
```

### 典型固件资源占用（Keil AC5, `-O0`, MicroLIB）

| 目标 | Flash (ROM) | SRAM (RAM) | 输出产物 |
| :--- | :--- | :--- | :--- |
| **`node`** | ~32.5 KB / 64 KB (50.8%) | ~9.7 KB / 20 KB (48.6%) | `build/node/IntelligentFarm.hex` |
| **`gateway`** | ~48.0 KB / 64 KB (74.9%) | ~12.9 KB / 20 KB (64.3%) | `build/gateway/IntelligentFarm.hex` |
| **`actuator`** | ~27.5 KB / 64 KB (43.0%) | ~9.5 KB / 20 KB (47.3%) | `build/actuator/IntelligentFarm.hex` |

---

## 演进路线

- [x] 亿佰特 E22-400T22D 三节点定点无线通信与 GA7 抗休眠保活加固
- [x] W25Q64 断网离线缓存队列 + 断网边缘联动引擎 + 网关 OLED 规则详情页（`KEY0` 切条）
- [x] 执行端 EC11 硬件正交编码器、长短按现场操控与 6 槽 ACK 队列闭环
- [ ] **执行端物理外设驱动与安全保护落地**（详见 [`apps/actuator/README.md`](apps/actuator/README.md) 与 [`drivers/actuators/README.md`](drivers/actuators/README.md)）
- [ ] **网关显示与供电升级**：`2.0" ST7789 SPI` 彩屏 + `EC11` 旋钮、双节 `18650`（5V/2A+）独立电池供电

---

## 代码规范与许可证

- 代码注释与格式化规范见 [`COMMENT_STYLE.md`](COMMENT_STYLE.md) 及 `.clang-format`。
- 本项目基于 [`LICENSE`](LICENSE) 协议开源。
