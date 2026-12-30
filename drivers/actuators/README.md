# Actuator Drivers (`drivers/actuators/`)

本目录为执行器节点（`DEVICE_ACTUATOR`）的物理外设驱动预留目录，属于 5 层架构中的 **L3 外设驱动层（`drivers/`）**。

## 目录规划与职责边界

遵循 `bsp/` 片上总线 → `drivers/actuators/<dev>/` 器件驱动 → `apps/actuator/src/control_actuator.c` 业务调度的分层约定，按器件独立分子目录维护：

| 规划子目录 | 对应外设与接口 | 拟提供统一接口 |
| :--- | :--- | :--- |
| `relay/` | 多路光耦隔离继电器 / MOSFET 开关驱动（水泵、补光灯、扩展继电器） | `relay_init()`、`relay_set(ch, on)`、`relay_all_off()`（先置安全关闭电平再使能输出） |
| `pwm_fan/` | `TB6612FNG` + 直流风机 PWM 驱动（可选槽型光电测速堵转检测） | `pwm_fan_init()`、`pwm_fan_set_duty(pct)`、`pwm_fan_is_stalled()` |
| `servo/` | `SG90` 50 Hz PWM 角度控制驱动（电磁阀 / 温室天窗） | `servo_init()`、`servo_set_angle(deg)` |
| `safety/`（可选） | 液位开关 / 干烧联锁输入检测 | `safety_water_level_ok()` |

## 统一接入约定

- 所有引脚号、定时器编号与有效电平极性（`ACTIVE_LOW` / `ACTIVE_HIGH`）统一收口到 `apps/actuator/inc/board_actuator.h`，驱动源码不写死裸端口宏。
- 所有驱动的初始化函数必须保证**复位/上电默认安全关闭（Fail-Safe）**，并在驱动失败或保护触发时返回错误码供 `control_actuator_apply()` 上报 `ok=0` 回执。

## 构建隔离说明

- 当前 `node`、`gateway` 与 `actuator` 目标在 `flash.ps1` 与 `.eide/eide.yml` 中暂统一排除 `drivers/actuators`；
- 接入首个执行器外设驱动时，仅需在 `flash.ps1` 的 `actuator` 目标放开本目录与对应头文件路径，再执行 `.\flash.ps1 -SyncEide` 同步即可（详细引脚与接线规划见 [`apps/actuator/README.md`](../../apps/actuator/README.md)）。
