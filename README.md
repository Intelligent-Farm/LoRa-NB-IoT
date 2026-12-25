# 基于 LoRa 和 NB-IoT 的一体化智慧农业监测系统（下位机固件）

基于 **STM32F103C8T6** 的分布式智慧农业监测与控制下位机工程。系统采用多节点协作架构：采集节点采集环境与土壤参数并通过 LoRa 无线上传，网关节点接收后经 NB-IoT（MQTT）转发至云端 EMQX 代理，同时将云端下行控制指令转发给本地节点执行。

## 硬件与角色划分

| 角色 | 编译宏 | 核心功能 | 主要外设 |
| --- | --- | --- | --- |
| **采集节点 (`node`)** | `DEVICE_NODE` | 周期采集 5 路传感器数据并经 LoRa 上报，支持独立 OLED 分页显示 | SHT30、BH1750、SH393、PH4052、JW01、LoRa、OLED、按键、蜂鸣器、LED |
| **网关端 (`gateway`)** | `DEVICE_GATEWAY` | 接收 LoRa 传感数据并经 NB-IoT 发布至云端，订阅云端控制主题并下行转发 | LoRa、NB-IoT（GA7）、OLED、按键、蜂鸣器 |
| **执行器节点 (`actuator`)** | `DEVICE_ACTUATOR` | 预留的第三块控制执行节点骨架，待硬件到位后接入独立外设驱动与定向 LoRa 控制 | LoRa、OLED、按键、蜂鸣器、外设执行驱动（预留） |

## 软件架构（标准嵌入式 5 层目录）

工程采用自底向上的 **5 层解耦架构**（`third_party` → `bsp` → `drivers` → `services` → `apps`），通过多目标构建隔离各角色源码：

```text
LoRa-NB-IoT/
├── third_party/                # L1 厂商/第三方库
│   ├── cmsis/                  #   startup_stm32f10x_md.s、system_stm32f10x.c/h
│   └── stm32f10x_stdperiph/    #   STM32F10x 标准外设库（inc/、src/）
├── bsp/                        # L2 片上外设 BSP
│   └── adc/ delay/ hi2c/ si2c/ sys/ uart/
├── drivers/                    # L3 外设与通信模块驱动
│   ├── hmi/                    #   buzzer/、key/、led/、oled/
│   ├── sensors/                #   bh1750/、jw01/、ph4052/、sh393/、sht30/（仅 node 编译）
│   ├── actuators/              #   执行器外设驱动预留目录
│   └── comm/
│       ├── lora/               #   lora_types.h、lora_protocol.c/h、lora.c/h、lora_usart.c/h
│       └── nbiot/              #   nbiot_types.h、nbiot_protocol.c/h、nbiot.c/h、nbiot_usart.c/h（仅 gateway 编译）
├── services/                   # L4 协议与公共服务层
│   ├── protocol/               #   传感器与控制指令 JSON 编解码（sensor_protocol、control_protocol）
│   ├── transport/              #   LoRa 与 NB-IoT 传输适配层（lora_transmission、nbiot_transmission）
│   ├── ui/                     #   公共 OLED 显示基座与异常提示恢复机制（display）
│   └── system/                 #   系统公共初始化与中断入口（system_init、stm32f10x_it、stm32f10x_conf）
├── apps/                       # L5 按角色对称拆分的应用层（仅 inc/ + src/）
│   ├── node/                   #   main_node、acquisition、control_node、display_node
│   ├── gateway/                #   main_gateway、transmission、control_gateway、display_gateway
│   └── actuator/               #   main_actuator、control_actuator、display_actuator（预留骨架）
├── .eide/                      # EIDE 工程配置与双 ST-Link 序列号绑定配置
├── flash.ps1                   # 单一真源：编译、同步 EIDE 配置与双 ST-Link 自动识别烧录
└── 清理.cmd                     # 构建产物与 IDE 缓存清理脚本
```

## 通信协议

- **传感数据上行**（MQTT Topic: `farm/sensor/collect`）：
  ```json
  {"temp":25.5,"air_humi":60.2,"soil_humi":45.3,"light":500.0,"ph":6.8,"co2":400,"time":1234567890}
  ```
- **控制指令下行**（MQTT Topic: `farm/control/set`）：
  ```json
  {"device":"fan","state":1}
  ```

## 构建与烧录

工程使用 **VS Code + Embedded IDE (EIDE)** + **Keil ARMCC (AC5)** 工具链，支持同时接入两个 ST-Link 并按序列号自动识别烧录对应板卡：

```powershell
# 仅编译 node 与 gateway（支持追加 -Clean 清理重建）
.\flash.ps1 all -BuildOnly

# 将 flash.ps1 配置同步写入 .eide/eide.yml
.\flash.ps1 -SyncEide

# 编译并烧录单个目标或同时烧录双板
.\flash.ps1 node
.\flash.ps1 gateway
.\flash.ps1 all
```

- 构建产物输出在 `build/<target>/IntelligentFarm.hex` 与 `build/<target>/IntelligentFarm.axf`。
- 运行 `清理.cmd` 可一键清理 `build/` 与 IDE/Keil 临时缓存（不删除源码与 `.eide/` 配置）。

## 代码规范

代码注释与格式化请参考 [注释风格规范.md](注释风格规范.md) 及 `.clang-format`。

## 许可证

本项目遵循 [LICENSE](LICENSE) 协议开源。
