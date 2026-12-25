# LoRa + NB-IoT 智慧农业监测系统 — Proteus 8 仿真工程

本目录基于本仓库 STM32F103C8T6 原工程源码（**直接编译运行原始 `DEVICE_NODE` 与 `DEVICE_GATEWAY` 固件，未修改主业务逻辑**）构建，配套 **Proteus 8 Professional（已于 8.17 SP2 实测）** 的全链路仿真环境。

---

## 一、目录结构

```text
Proteus_Sim/
├── 01_Sender_Node/
│   └── sender_node.pdsprj          # 【工程1】采集节点独立仿真（推荐单机调传感器与 OLED）
├── 02_Receiver_Gateway/
│   └── receiver_gateway.pdsprj     # 【工程2】网关节点独立仿真（推荐单机调 NB-IoT/MQTT 与控制下发）
├── 03_Full_System/
│   └── full_system.pdsprj          # 【工程3】采集节点 + 网关双机全链路闭环联调仿真
├── firmware/
│   ├── sender.hex / sender.axf     # 原工程采集节点固件 (-DDEVICE_NODE)
│   ├── receiver.hex / receiver.axf # 原工程网关节点固件 (-DDEVICE_GATEWAY)
│   ├── sensor_emu.hex              # 虚拟传感器协议仿真固件 (BH1750 + SHT30 + JW01)
│   ├── lora_node_emu.hex           # 采集节点侧虚拟 ATK-LORA-01 固件
│   ├── gateway_comm_emu.hex        # 网关侧虚拟 LoRa + GA7 NB-IoT/MQTT 固件
│   └── full_bridge_emu.hex         # 双机联调虚拟 LoRa 透明无线桥 + GA7 NB-IoT/MQTT 固件
├── sim_models/
│   ├── sensor_emu.c                # 虚拟 BH1750(I2C1) + SHT30(I2C2,含CRC-8) + JW01(UART) 源码
│   ├── comm_emu.c                  # 虚拟 ATK-LORA-01 + GA7 NB-IoT(ECMT* MQTT AT) 源码
│   └── proteus_stdio_fix.c         # 仅链接于仿真固件的 32位 snprintf/sprintf 兼容补丁（修复 Proteus 中 MicroLIB 64位格式化异常，不改动原工程源码）
├── scripts/
│   ├── build_firmware.py           # Keil AC5 (ARMCC) 命令行一键编译全部固件
│   ├── generate_schematics.py      # 基于 proteus-mcp 自动生成全部 3 个 .pdsprj 工程
│   └── rebuild_all.cmd             # Windows 双击一键重编译脚本
└── README.md
```

---

## 二、实物硬件清单与 Proteus 仿真映射表

由于 Proteus 8 原生元件库不包含 SHT30、BH1750、JW01、ATK-LORA-01 及 GA7 NB-IoT 的 VSM 模型，本仿真方案采用 **原生器件 + 轻量级 32MHz HSI PLL 协议仿真芯片（完整实现 I²C 从机、UART 校验帧及 AT/MQTT 指令状态机）** 的方式，保证主控 STM32 运行 **100% 原始驱动代码**。

| 序号 | 实物硬件模块 | STM32 引脚（原源码定义） | Proteus 仿真器件 / 实现方式 | 交互方式 |
|---|---|---|---|---|
| 1 | **STM32F103C8T6 主控** | 72MHz（HSE 8MHz × PLL9），3.3V | 原生 `STM32F103C8`（`OSC=72M`，3.3V 电源轨） | 加载原工程 `sender.hex` / `receiver.hex` |
| 2 | **0.96" OLED (SSD1306)** | 软件 I²C：`PB8`(SCL)、`PB9`(SDA)，地址 `0x3C` | 原生 `OLED12864I2C` + 4.7kΩ 上拉电阻 | 实时显示启动自检与 3 页监测画面 |
| 3 | **SH393 土壤湿度传感器** | `PA1` (`ADC1_IN1`)，0~3.3V 反向映射 | 原生 `POT-HG` (`RV2` / `SH393_SOIL_PA1`) | 仿真中点 `+`/`-` 实时调节湿度（0~100%） |
| 4 | **PH4052 酸碱度传感器** | `PA0` (`ADC1_IN0`)，0~3.3V 线性公式 | 原生 `POT-HG` (`RV1` / `PH4052_PA0`) | 仿真中点 `+`/`-` 实时调节 pH（0~14） |
| 5 | **SHT30 空气温湿度传感器** | 硬件 I²C2：`PB10`(SCL)、`PB11`(SDA)，地址 `0x44` | 虚拟协议芯片 `U2` (`sensor_emu.hex`) I²C2 从机（含 CRC-8）+ 电位器 `RV3`(温度)、`RV4`(湿度) | 调节 `RV3`(-10~60℃) 与 `RV4`(0~100%RH) |
| 6 | **BH1750 光照强度传感器** | 硬件 I²C1：`PB6`(SCL)、`PB7`(SDA)，`PB5`(ADDR=0)，地址 `0x23` | 虚拟协议芯片 `U2` (`sensor_emu.hex`) I²C1 从机 + 电位器 `RV5`(光照) | 调节 `RV5`（0~2000 lux） |
| 7 | **JW01 CO₂ 传感器** | `USART2` (`PA2`/`PA3`, 9600 8N1)，6字节 `0x2C` 帧 | 虚拟协议芯片 `U2` (`sensor_emu.hex`) USART2 TX + 电位器 `RV6`(CO₂) | 调节 `RV6`（400~2400 ppm） |
| 8 | **KEY0 / KEY1 按键** | `PB13` (KEY0)、`PB14` (KEY1)，下拉输入高有效 | 原生 `BUTTON` + 10kΩ 下拉电阻 | 点击 `SW1` (`KEY1_PAGE`) 循环切换 OLED 3 个页面 |
| 9 | **无源蜂鸣器** | `PB1` GPIO 软件翻转 | 原生 `SOUNDER` | 自检通过与发送成功时鸣响提示 |
| 10 | **板载风扇演示 LED** | `PC13`（低电平点亮，仅采集节点） | 原生 `LED-GREEN` (`D1`) + 330Ω 限流电阻 | 收到云端 `{"device":"fan","state":1}` 时点亮 |
| 11 | **ATK-LORA-01 无线模块** | `USART1` (`PA9`/`PA10`, 115200)、`PA8`(AUX)、`PB15`(MD0) | 虚拟协议芯片 (`lora_node_emu` / `full_bridge_emu`) + `VIRTUAL TERMINAL` | 自动应答全部 AT 配置，透明转发 JSON 并实时打印 |
| 12 | **GA7 NB-IoT 模块** | `USART3` (`PB10`/`PB11`, 115200)、`PC13`(PWR)、`PC14`(RESET) | 虚拟协议芯片 (`gateway_comm_emu` / `full_bridge_emu`) + `VIRTUAL TERMINAL` | 完整应答 `AT`/`CGATT`/`CSQ`/`ECMT*`/`CCLK?`，支持按钮注入 `+ECMTRECV` 下行控制 |

---

## 三、三个仿真工程的使用方法

### 1. 采集节点独立仿真：`01_Sender_Node/sender_node.pdsprj`
- **适合场景**：验证五类传感器采集、OLED 三页面切换、LoRa JSON 打包发送与节点 PC13 风扇控制。
- **运行步骤**：
  1. 用 Proteus 8 打开 `Proteus_Sim\01_Sender_Node\sender_node.pdsprj`，点击左下角 **运行仿真 (Play)**。
  2. 观察 `LCD1` 依次显示启动自检：`LoRa ok!` → `BH1750 OK!` → `SHT30 OK!` → `SH393 OK!` → `JW01 OK!` → `PH4052 OK!`。
  3. 点击按键 `SW1`（`KEY1_PAGE`）切换 OLED 页面：`[3] Connectivity` → `[1] Ambient`（温度/光照/空气湿度）→ `[2] Subsurface`（pH/CO₂/土壤湿度）。
  4. 调节左侧 6 个电位器 `RV1`~`RV6`，观察 OLED 数值和 `Virtual Terminal (VT1)` 中每 5 秒输出的 JSON 数据实时变化。
  5. 点击 `SW3` (`SIM_FAN_ON`) / `SW4` (`SIM_FAN_OFF`)（或在 `VT1` 窗口中直接按键盘 `1` / `0`），观察节点 `D1`（`PC13` 绿灯）亮灭。

### 2. 网关节点独立仿真：`02_Receiver_Gateway/receiver_gateway.pdsprj`
- **适合场景**：验证网关 LoRa 接收解析、GA7 NB-IoT 附着与 MQTT 上报、时间戳 `AT+CCLK?` 打标以及云端控制指令下发。
- **运行步骤**：
  1. 打开 `Proteus_Sim\02_Receiver_Gateway\receiver_gateway.pdsprj`，启动仿真。
  2. 观察网关 `LCD1` 依次完成 `LoRa ok!` → `NB OK!` → `Attached` → `CSQ:24,0` → `MQTT open OK` → `MQTT conn OK` → `Subscribed`。
  3. 订阅完成后，虚拟节点每 6 秒通过 LoRa 发送传感器 JSON；`Virtual Terminal (VT1)` 中将打印 `[MQTT PUB] AT+ECMTPUB=0,1,1,0,"farm/sensor/collect","{...}"`（时间戳已替换为网关通过 `AT+CCLK?` 获取的 Unix 时间戳）。
  4. 点击 `SW3` (`CLOUD_FAN_ON`) / `SW4` (`CLOUD_FAN_OFF`)（或在 `VT1` 按 `1`/`0`），模拟云端推送 `+ECMTRECV: 0,1,"farm/control/set",{"device":"fan","state":1}`，网关校验后经 LoRa 转发并点亮远端演示灯 `D1`。

### 3. 发送端 + 网关双机全链路联调：`03_Full_System/full_system.pdsprj`
- **适合场景**：完整答辩演示——左侧采集节点实时采集 6 项指标 → LoRa 透明传输 → 右侧网关接收打标并 MQTT 上报；云端按钮下发控制 → NB-IoT → 网关 → LoRa → 采集节点 `PC13` LED 亮灭。
- **运行提示**：该工程同时运行 4 颗 STM32（2 颗 72MHz 主控 + 2 颗 32MHz 协议仿真芯片），视宿主机 CPU 性能，仿真时间约慢于真实时间 3~4 倍，启动后等待约 40~90 秒即可在 `VT1`（采集节点 LoRa）与 `VT2`（网关 NB-IoT）同时看到完整闭环：`{"temp":25.0,"air_humi":60.0,...}` → `AT+CCLK?` → `AT+ECMTPUB=0,1,1,0,"farm/sensor/collect","{...}"`。

---

## 四、修改原工程代码后如何更新仿真

只需在仓库根目录执行（或直接双击 `Proteus_Sim\scripts\rebuild_all.cmd`）：

```powershell
python Proteus_Sim/scripts/build_firmware.py
```

该脚本会自动调用本地 Keil AC5 (`F:\Software\Keil_v5\C51_STM32\ARM\ARMCC`) 重新编译 `sender.hex`、`receiver.hex` 及全部虚拟外设固件；无需重新画图，直接重启 Proteus 仿真即可生效。

---

## 五、仿真边界说明（答辩时请如实表述）

1. 本仿真完整验证了 **STM32 固件控制流、传感器 I²C/ADC/UART 协议解析、OLED 显示、按键状态机、LoRa 透明传输 JSON 编解码、NB-IoT `ECMT*` MQTT AT 状态机与下行控制闭环**。
2. SHT30、BH1750、JW01、ATK-LORA-01、GA7 NB-IoT 为协议级软件仿真模型，不代表真实射频传播距离、蜂窝基站弱网重连、或传感器真实物理校准精度。
3. 本环境已安装并配置 **`proteus-mcp`**（`C:\Users\bighj\.gemini\antigravity\mcp_config.json`），后续可直接通过 MCP 对 `.pdsprj` 原理图进行增删元件、连线和检查。
