# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is an STM32F103C8T6-based agricultural monitoring system using LoRa for inter-node communication and NB-IoT for cloud data transmission. The codebase uses a **shared-core + per-role application** layout:

- **`common/`**: Shared HAL/Driver, UI/HMI components (`oled`, `key`, `led`, `buzzer`), LoRa middleware (`common/Middleware/lora`), shared JSON protocols (`sensor_protocol`, `control_protocol`), `lora_transmission`, `display`, and `system_common_init`.
- **`apps/node/`** (`DEVICE_NODE`): Sensor collection node (`main_node.c`, `acquisition`, 5 sensor drivers, `control_node`).
- **`apps/gateway/`** (`DEVICE_GATEWAY`): Gateway (`main_gateway.c`, NB-IoT middleware, `nbiot_transmission`, `transmission`, `control_gateway`).
- **`apps/actuator/`** (`DEVICE_ACTUATOR`, reserved skeleton): Placeholder for the upcoming third STM32 + LoRa command actuator board (excluded from `node` and `gateway` builds; LoRa directed mode `LORA_TMODE_DT` is deferred to Step 2).

## Build and Flash

The project uses Embedded IDE (EIDE) with Keil AC5 toolchain and supports simultaneous dual ST-Link flashing via `flash.ps1`:

- **Build only (both targets)**: `.\flash.ps1 all -BuildOnly` (add `-Clean` for a clean rebuild)
- **Build & flash node**: `.\flash.ps1 node` (uses `.eide/stlink-node.cfg`, expects `Cortex-M3 r2p0`)
- **Build & flash gateway**: `.\flash.ps1 gateway` (uses `.eide/stlink-gateway.cfg`, expects `Cortex-M3 r1p1`)
- **Build & flash both**: `.\flash.ps1 all`
- **Host unit tests (GCC)**: `.\tests\run_tests.ps1` (tests `lora_protocol`, `nbiot_protocol`, `sensor_protocol`, `control_protocol`, and mock-UART `lora.c` / `nbiot.c` drivers)
- **EIDE targets**: Switch between `node` and `gateway` targets in VSCode EIDE (`.eide/eide.yml`); outputs `build/<target>/IntelligentFarm.hex` and `build/<target>/IntelligentFarm.axf`.
- **Clean Keil artifacts**: Run `清理.cmd`

Each target compiles only `common/` plus its own `apps/<role>/` directory and the STM32 StdPeriph modules it uses (excluding the other role, `apps/actuator/`, `Examples/`, unused BSP `spi/`, and unused StdPeriph modules).

## Directory Structure

```
LoRa-NB-IoT/
├── common/
│   ├── app/              # display.c/h, system_init.c/h, stm32f10x_it.c/h, stm32f10x_conf.h
│   ├── Components/       # Shared HMI: buzzer, key, led, oled
│   ├── Driver/           # CMSIS, std_periph_driver, BSP (adc, delay, hi2c, si2c, spi[excluded], sys, uart)
│   ├── Middleware/       # lora (lora_types.h, lora_protocol.c/h, lora.c/h, hardened lora_usart.c/h)
│   ├── protocol/         # sensor_data.h, sensor_protocol.c/h, control_data.h, control_protocol.c/h
│   └── transmission/     # transmission_types.h, lora_transmission.c/h
├── apps/
│   ├── node/
│   │   ├── inc/          # acquisition.h, control_node.h
│   │   ├── sensors/      # bh1750, jw01, ph4052, sh393, sht30
│   │   └── src/          # main_node.c, acquisition.c, control_node.c
│   ├── gateway/
│   │   ├── inc/          # control_gateway.h, transmission.h
│   │   ├── Middleware/   # nbiot (nbiot_types.h, nbiot_protocol.c/h, nbiot.c/h, nbiot_usart.c/h)
│   │   ├── src/          # main_gateway.c, control_gateway.c, transmission.c
│   │   └── transmission/ # nbiot_transmission.c/h
│   └── actuator/         # Reserved skeleton for future actuator board (DEVICE_ACTUATOR)
├── Examples/             # Standalone reference demos (excluded from firmware builds)
├── .eide/                # EIDE project config & ST-Link serial configs
├── flash.ps1             # One-click build & dual ST-Link flash script
└── 清理.cmd               # Local build/IDE cache cleanup script
```

## Key Data Flow

1. **Acquisition (`apps/node/src/acquisition.c`)**:
   - Polls all 5 sensors via `acquisition_poll()`, caches into `sensor_data_t`, exposes `acquisition_read()`.
2. **LoRa Transmission (`common/transmission/lora_transmission.c`)**:
   - Currently runs in transparent transmission mode (`LORA_TMODE_TT`).
   - `transmission_lora_send()` / `transmission_lora_receive()` for sensor JSON; `transmission_lora_send_control()` / `transmission_lora_receive_control()` for control JSON (with leading/trailing whitespace trimming and non-`{` noise filtering).
3. **NB-IoT Transmission (`apps/gateway/transmission/nbiot_transmission.c`)**:
   - Publishes sensor JSON to `farm/sensor/collect`, subscribes to `farm/control/set`, supports `transmission_nbiot_maintain()` auto-reconnect and throttled CSQ queries.
4. **Control Flow**:
   - Gateway (`apps/gateway/src/control_gateway.c`): `control_gateway_poll()` receives MQTT control commands and forwards them over LoRa.
   - Node (`apps/node/src/control_node.c`): `control_node_poll()` receives LoRa control commands and toggles PC13 LED (to be migrated to `apps/actuator/` in Step 2).
5. **Display (`common/app/display.c`)**:
   - Multi-page OLED UI (`PAGE_ENV`, `PAGE_SOIL`, `PAGE_COMM`) with change thresholds and timed error banner auto-recovery.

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

- LoRa AUX: PA8, LoRa MD0: PB15
- PC13 is onboard LED on `node`, but powers NB-IoT module on `gateway` (never call `led_set()` in gateway loop).
- Main loops use `__WFI()` for power savings; SysTick 1ms ISR latches key events via `key_tick_1ms()`.

## Code Style

Follow `注释风格规范.md`:

- **Doxygen comments** for functions: `@brief`, `@param`, `@retval`
- **Chinese language** for comments
- **File headers** with `@file`, `@brief`
- **4-space indentation**
- Use `.clang-format` for automatic formatting
