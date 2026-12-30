# AGENTS.md

本文件为 `LoRa-NB-IoT`（STM32F103C8T6 三端嵌入式固件）工程架构与开发协作指南。

## 项目概览

基于 **STM32F103C8T6** 的三角色智慧农业物联网固件工程，采用严格 **5 层嵌入式架构**（`third_party` → `bsp` → `drivers` → `services` → `apps`），单工程支持三目标隔离编译：

- **`third_party/` (L1)**：CMSIS 启动文件与 STM32F10x 标准外设库。
- **`bsp/` (L2)**：片上外设 BSP（`adc`、`delay`、`hi2c` 带 20ms 超时与 9 脉冲总线恢复、`iwdg` 12s 独立看门狗、`si2c`、`spi`、`sys`、`uart`）。
- **`drivers/` (L3)**：外部器件与通信驱动：
  - `hmi/`：共用人机交互（`oled`、`key`、`buzzer`、`led`；执行端专属 `encoder` 硬件 TIM4 正交编码器）。
  - `sensors/`：采集端 5 路传感器（`bh1750`、`sht30`、`sh393`、`ph4052`、`jw01`，仅 `node` 编译）。
  - `storage/`：`w25q64` SPI NOR Flash 驱动（仅 `gateway` 编译）。
  - `actuators/`：执行端真实外设驱动预留层（见 [drivers/actuators/README.md](drivers/actuators/README.md)）。
  - `comm/`：`lora`（亿佰特 E22-400T22D，三端共用）与 `nbiot`（GA7，仅 `gateway` 编译）。
- **`services/` (L4)**：硬件无关协议与核心服务（可脱离 MCU 运行宿主机 GCC 单元测试）：
  - `protocol/`：`sensor_protocol`、`control_protocol`（JSON 编解码）。
  - `storage/`：`offline_queue`（64 KB / 1024 条掉电安全环形队列，仅 `gateway`）。
  - `automation/`：`edge_automation`（网关断网边缘回差联动引擎 + 4 KB Flash CRC-32 持久化，仅 `gateway`）。
  - `transport/`：`lora_transmission`、`nbiot_transmission`。
  - `ui/`：`display_pager`（表驱动多页调度引擎）+ `display`（公共 OLED 排版与错误驻留横幅）。
  - `system/`：`system_init`、`board_config`、`app_config`、`stm32f10x_it/conf`。
- **`apps/` (L5)**：三角色对称应用层（各含独立 `inc/board_<role>.h` 板级引脚与 NVIC 总表）：
  - `apps/node/` (`DEVICE_NODE`)：`main_node`、`acquisition`、`display_node`。
  - `apps/gateway/` (`DEVICE_GATEWAY`)：`main_gateway`、`transmission`、`storage`、`control_gateway`、`display_gateway`。
  - `apps/actuator/` (`DEVICE_ACTUATOR`)：`main_actuator`、`control_actuator`、`display_actuator`（详细规划见 [apps/actuator/README.md](apps/actuator/README.md)）。

## 构建、烧录与宿主机单测

工程基于 VS Code + EIDE（Keil AC5 编译器），`flash.ps1` 为三目标目录、宏与排除项的**单一真源**：

```powershell
# 1. 仅编译三端目标（支持 -Clean 全量重编）
.\flash.ps1 all -BuildOnly

# 2. 将 flash.ps1 配置同步写入 .eide/eide.yml
.\flash.ps1 -SyncEide

# 3. 按 ST-Link 序列号与 Cortex-M3 内核修订号校验并烧录
.\flash.ps1 node       # SN: 12002200130000315748534E (Cortex-M3 r2p0)
.\flash.ps1 gateway    # SN: 37FF71064E573436E6BE1943 (Cortex-M3 r1p1)
.\flash.ps1 actuator   # SN: 330042000600004C5251574E (Cortex-M3 r2p1, CPUTAPID 0x2ba01477)
.\flash.ps1 all

# 4. 运行宿主机 GCC 单元测试（8 个套件，1,088+ 断言，位于本地 tests/）
.\tests\run_tests.ps1

# 5. 清理构建产物与临时缓存（支持 -DryRun）
.\clean.ps1
```

> 在 PowerShell 自动化调用 `flash.ps1` 时，应通过子进程 `powershell -NoProfile -ExecutionPolicy Bypass -File ".\flash.ps1" ...` 执行（脚本内部包含 `exit 0`）。

## 核心通信与控制链路

1. **LoRa E22-400T22D 定点通信（`services/system/app_config.h`）**：
   - 模式：定点传输（`LORA_TMODE_DT`）、信道 `CH23`（`433.125 MHz`）、空速 `19.2 kbps`、低功率档 `LORA_TPOWER_LOW`（`10 dBm` / ~30 mA，避免近距接收饱和与供电拉低）、`LBT` 关闭；配置模式自动切 `9600 8N1`，返回传输模式切 `115200 8N1`。
   - 三节点地址：`gateway = 0x0001`、`node = 0x0002`、`actuator = 0x0003`。
2. **NB-IoT GA7（`122.51.36.76:1883`）**：
   - 上电禁用 PSM/eDRX/深休眠（`AT+CPSMS=0`、`AT+CEDRXS=0,5`、`AT+ECPMUCFG=0`），MQTT `keepalive = 30s`，保障云端下行指令与规则同步实时到达；
   - 支持连续发送失败/断线后的 15 秒节流自动重连及连续 AT 探活失败后的硬复位自愈。
   - MQTT 主题：上行传感 `farm/sensor/collect`（含 5 位 `health` 掩码）、下行控制 `farm/control/set`、上行回执 `farm/control/ack`、下行边缘规则 `farm/control/rules`（Retained）。
3. **网关边缘联动与双向队列**：
   - W25Q64 `0x000000~0x00FFFF`（64 KB）存放离线传感环形队列，`0x010000`（4 KB）存放带 CRC-32 的断网边缘规则（最多 8 条）；
   - 仅在 NB-IoT 离线且云端模式为 `auto` 时接管控制，执行端本地手动翻转会触发 60 秒人工优先退避；
   - 控制下行指令与 ACK 回执均采用 6 槽按设备去重环形队列（支持 `TRANS_BUSY` 重试与 1.2s LoRa 重传），失败或超时自动回滚边缘乐观状态。
4. **表驱动多页 OLED 显示**：
   - 统一经 `services/ui/display_pager.c` 调度，各端在 `display_<role>.c` 注册静态页面表，自动渲染 `[x/N]` 页码；
   - 网关端支持 4 页（`Ambient` / `Subsurface` / `Gateway` / `Rules`），`KEY1`（`PB14`）短按翻主页面，`KEY0`（`PB13`）短按快捷进入 `Rules` 页并循环切换规则条目；
   - 执行端支持 `EC11` 旋钮（`TIM4` `PB6/PB7`）移动 5 路通道光标、`KEY1` 短按翻页、`KEY1` 长按（800ms）翻转选中通道并回传 ACK。

## 硬件硬约束与编码规范

- **引脚与供电**：
  - `PC13` 在 `node`/`actuator` 为板载 LED，在 `gateway` 为 NB-IoT 电源使能（网关主循环严禁调用 `led_set()`）。
  - E22-400T22D `M0` 必须可靠接地（不可悬空），`M1 = PB15`，`AUX = PA8`。
  - 5V 外设（`E22-400T22D`、`JW01`、`PH4052`、`GA7`）与 3.3V 逻辑轨（`STM32`、`OLED`、`SHT30`、`BH1750`、`SH393`、`W25Q64`）必须独立分轨并共地，严禁将 5V 与 3.3V 短接。
- **中断与临界区**：
  - `lora_usart` / `nbiot_usart` / `jw01_usart` 在定时器清零后须清除 `TIM_IT_Update` 并使用 PRIMASK 保护接收态切换；主循环采用 `__WFI()` 休眠，1ms SysTick 锁存按键事件。
- **注释与格式**：遵循 [COMMENT_STYLE.md](COMMENT_STYLE.md)（中文 Doxygen 注释 + `.clang-format` 4 空格缩进）。
