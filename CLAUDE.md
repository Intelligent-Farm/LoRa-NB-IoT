# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is an STM32F103C8T6-based agricultural monitoring system using LoRa for inter-node communication and NB-IoT for cloud data transmission. The codebase uses a **standard 5-layer embedded architecture** (`third_party` -> `bsp` -> `drivers` -> `services` -> `apps`):

- **`third_party/` (L1)**: Vendor libraries (`cmsis` startup/system clock + `stm32f10x_stdperiph`).
- **`bsp/` (L2)**: On-chip STM32 peripheral drivers (`adc`, `delay`, `hi2c` with timeouts & 9-clock recovery, `iwdg`, `si2c`, `spi`, `sys`, `uart`).
- **`drivers/` (L3)**: External device & communication drivers:
  - `hmi/`: Shared human-machine interface (`buzzer`, `key`, `led`, `oled`).
  - `sensors/`: Node-only 5 sensor drivers (`bh1750`, `jw01`, `ph4052`, `sh393`, `sht30`).
  - `storage/`: Gateway-only SPI NOR Flash driver (`w25q64`).
  - `actuators/`: Reserved placeholder for upcoming actuator peripheral drivers (`TB6612FNG`, `SG90`, relays).
  - `comm/`: Communication modules (`lora` shared, `nbiot` gateway-only).
- **`services/` (L4)**: Shared middleware/services (`protocol`, `storage/offline_queue`, `transport`, `ui/display`, `system`).
- **`apps/` (L5)**: Strictly symmetric per-role applications (`inc/` + `src/` only):
  - `apps/node/` (`DEVICE_NODE`): Sensor collection node (`main_node`, `acquisition`, `display_node`).
  - `apps/gateway/` (`DEVICE_GATEWAY`): Gateway (`main_gateway`, `transmission`, `storage`, `control_gateway`, `display_gateway`).
  - `apps/actuator/` (`DEVICE_ACTUATOR`): Independent command actuator board (`main_actuator`, `control_actuator`, `display_actuator`; Fail-Safe when LoRa is absent, ready for 3rd LoRa & `drivers/actuators/` integration).

## Build and Flash

The project uses Embedded IDE (EIDE) with Keil AC5 toolchain and supports simultaneous triple ST-Link flashing via `flash.ps1`:

- **Build only (all 3 targets)**: `.\flash.ps1 all -BuildOnly` (add `-Clean` for a clean rebuild)
- **Sync `.eide/eide.yml` from `flash.ps1`**: `.\flash.ps1 -SyncEide`
- **Build & flash node**: `.\flash.ps1 node` (uses `.eide/stlink-node.cfg`, expects `Cortex-M3 r2p0`)
- **Build & flash gateway**: `.\flash.ps1 gateway` (uses `.eide/stlink-gateway.cfg`, expects `Cortex-M3 r1p1`)
- **Build & flash actuator**: `.\flash.ps1 actuator` (uses `.eide/stlink-actuator.cfg`, `CPUTAPID 0x2ba01477`, expects `Cortex-M3 r2p1`)
- **Build & flash all**: `.\flash.ps1 all`
- **Host unit tests (GCC)**: `.\tests\run_tests.ps1` (tests `lora_protocol`, `nbiot_protocol`, `sensor_protocol`, `control_protocol`, `offline_queue`, mock-UART `lora.c`/`nbiot.c`, and mock sensors)
- **EIDE targets**: Switch between `node`, `gateway`, and `actuator` targets in VSCode EIDE (`.eide/eide.yml`); outputs `build/<target>/IntelligentFarm.hex` and `build/<target>/IntelligentFarm.axf`.
- **Clean Keil/build artifacts**: Run `.\clean.ps1` (supports `-DryRun`)

Each target scans the 5 top-level source layers (`third_party`, `bsp`, `drivers`, `services`, `apps`) and excludes the other roles' apps/drivers/transport/BSP/StdPeriph modules (as well as `drivers/actuators/` and unused StdPeriph modules).

## Directory Structure

```
LoRa-NB-IoT/
├── third_party/              # L1: Vendor libs
│   ├── cmsis/                # startup_stm32f10x_md.s, system_stm32f10x.c/h
│   └── stm32f10x_stdperiph/  # inc/, src/
├── bsp/                      # L2: On-chip STM32 BSP (adc, delay, hi2c, iwdg, si2c, spi, sys, uart)
├── drivers/                  # L3: External device & comm drivers
│   ├── hmi/                  # buzzer, key, led, oled
│   ├── sensors/              # bh1750, jw01, ph4052, sh393, sht30 (node only)
│   ├── storage/              # w25q64 (gateway only)
│   ├── actuators/            # Reserved for future actuator drivers
│   └── comm/
│       ├── lora/             # lora_types.h, lora_protocol.c/h, lora.c/h, lora_usart.c/h
│       └── nbiot/            # nbiot_types.h, nbiot_protocol.c/h, nbiot.c/h, nbiot_usart.c/h (gateway only)
├── services/                 # L4: Protocols, storage, transport & shared framework
│   ├── protocol/             # sensor_data.h, sensor_protocol.c/h, control_data.h, control_protocol.c/h
│   ├── storage/              # offline_queue.c/h (gateway only)
│   ├── transport/            # transmission_types.h, lora_transmission.c/h, nbiot_transmission.c/h
│   ├── ui/                   # display.c/h (shared OLED base & env/soil pages)
│   └── system/               # system_init.c/h, board_config.h, app_config.h, stm32f10x_it.c/h, stm32f10x_conf.h
├── apps/                     # L5: Symmetric per-role applications (inc/ + src/ only, each with board_<role>.h)
│   ├── node/                 # board_node.h, main_node, acquisition, display_node
│   ├── gateway/              # board_gateway.h, main_gateway, transmission, storage, control_gateway, display_gateway
│   └── actuator/             # board_actuator.h, main_actuator, control_actuator, display_actuator
├── .eide/                    # EIDE project config & triple ST-Link serial configs
├── flash.ps1                 # Single source of truth for build, -SyncEide & triple ST-Link flash
└── clean.ps1                 # Local build/IDE cache cleanup script (PowerShell)
```

## Key Data Flow

1. **Acquisition (`apps/node/src/acquisition.c`)**:
   - Polls all 5 sensors in `drivers/sensors/` with per-channel retries (`APP_SENSOR_RETRY_COUNT`), automatic I2C bus recovery on BH1750/SHT30 faults, and single-channel fault isolation (`ACQ_OK` / `ACQ_PARTIAL` / `ACQ_ERROR`), exposing health mask/count.
2. **LoRa Transmission (`services/transport/lora_transmission.c`)**:
   - Uses EBYTE E22-T (`E22-400T22D`) in directed transmission mode (`LORA_TMODE_DT`, CH23 / 433.125 MHz, 19.2 kbps; config mode auto-switches UART to 9600 8N1 and returns to 115200 8N1).
   - 3-node addresses: `gateway = 0x0001`, `node = 0x0002`, `actuator = 0x0003`.
   - `transmission_lora_send()` (node→gateway) / `transmission_lora_receive_uplink()` (distinguishes sensor JSON vs control ACK JSON); `transmission_lora_send_control()` (gateway→actuator) / `transmission_lora_receive_control()` / `transmission_lora_send_control_ack()` (actuator→gateway).
3. **NB-IoT Transmission (`services/transport/nbiot_transmission.c`)**:
   - Gateway-only; publishes sensor JSON to `farm/sensor/collect` and control ACK JSON to `farm/control/ack`, subscribes to `farm/control/set`, supports `transmission_nbiot_maintain()` auto-reconnect and throttled CSQ queries.
4. **Control & ACK Closed Loop**:
   - Gateway (`apps/gateway/src/control_gateway.c`): forwards MQTT control commands over LoRa and flushes queued LoRa ACKs to `farm/control/ack` with `TRANS_BUSY` retry.
   - Actuator (`apps/actuator/src/control_actuator.c`): executes LoRa control commands and replies with `{"ack":1,"device":"...","state":0|1,"ok":0|1}` over LoRa (with `TRANS_BUSY` retry).
5. **Watchdog (`bsp/iwdg/iwdg.c`)**:
   - 12s IWDG initialized in `system_common_init()`, fed in all main loops and bounded protocol wait loops (never inside infinite hangs).
5. **Display (`services/ui/display.c` + per-role `display_<role>.c`)**:
   - `services/ui/display.c` provides shared OLED primitives, error banner hold timer, and reusable env/soil page renderers.
   - `display_node.c`, `display_gateway.c`, and `display_actuator.c` each manage their own role-specific pages and status fields without cross-role leakage.

## Communication Protocol

Sensor JSON:
```json
{"temp":25.5,"air_humi":60.2,"soil_humi":45.3,"light":500.0,"ph":6.8,"co2":400,"time":1234567890}
```

Control JSON:
```json
{"device":"fan","state":1}
```

## Hardware Constraints

- LoRa (E22-T): AUX = PA8 (active-low busy / high idle), M1 = PB15 (0=normal, 1=config), M0 = GND (must NOT float).
- PC13 is onboard LED on `node`/`actuator`, but powers NB-IoT module on `gateway` (never call `led_set()` in gateway loop).
- Main loops use `__WFI()` for power savings; SysTick 1ms ISR latches key events via `key_tick_1ms()`.

## Code Style

Follow `COMMENT_STYLE.md`:

- **Doxygen comments** for functions: `@brief`, `@param`, `@retval`
- **Chinese language** for comments
- **File headers** with `@file`, `@brief`
- **4-space indentation**
- Use `.clang-format` for automatic formatting
