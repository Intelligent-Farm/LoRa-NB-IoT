/**
 * @file    board_config.h
 * @brief   板级硬件配置路由头文件（按目标编译宏自动引入对应板卡引脚表）
 */
#ifndef SERVICES_BOARD_CONFIG_H
#define SERVICES_BOARD_CONFIG_H

#if defined(DEVICE_NODE)
#include "board_node.h"
#elif defined(DEVICE_GATEWAY)
#include "board_gateway.h"
#elif defined(DEVICE_ACTUATOR)
#include "board_actuator.h"
#else
#error "Undefined target macro: please define DEVICE_NODE, DEVICE_GATEWAY, or DEVICE_ACTUATOR"
#endif

#endif /* SERVICES_BOARD_CONFIG_H */
