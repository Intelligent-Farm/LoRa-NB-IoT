/**
 * @file    transmission.c
 * @brief   网关端 LoRa 与 NB-IoT 通信状态聚合实现
 */
#include "transmission.h"
#include "lora_transmission.h"
#include "nbiot_transmission.h"
#include "offline_queue.h"
#include "w25q64.h"

/* ========== 模块内部状态 ========== */
comm_status_t get_comm_status(void)
{
    comm_status_t comm_status;
    nbiot_status_t nbiot_status = transmission_nbiot_get_status();

    comm_status.lora_ready = transmission_lora_is_ready();
    comm_status.nbiot_connected = nbiot_status.connected;
    comm_status.nbiot_rssi = nbiot_status.csq;
    comm_status.flash_ready = offline_queue_is_ready();
    comm_status.cached_count = offline_queue_count();
    comm_status.flash_jedec_id = w25q64_get_last_jedec_id();

    return comm_status;
}
