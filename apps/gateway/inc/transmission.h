/**
 * @file    transmission.h
 * @brief   网关端通信与离线存储状态聚合接口头文件
 */
#ifndef APP_TRANSMISSION_H
#define APP_TRANSMISSION_H

#include "transmission_types.h"

/**
 * @brief  聚合查询网关当前 LoRa 就绪状态、NB-IoT 联网/信号质量及离线存储状态
 * @return 聚合后的综合状态结构体 comm_status_t
 */
comm_status_t get_comm_status(void);

#endif /* APP_TRANSMISSION_H */
