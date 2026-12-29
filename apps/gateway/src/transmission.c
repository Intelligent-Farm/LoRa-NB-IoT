/**
 * @file    transmission.c
 * @brief   网关端 LoRa、NB-IoT 与离线存储综合状态聚合实现
 */
#include "transmission.h"
#include "edge_automation.h"
#include "lora_transmission.h"
#include "nbiot_transmission.h"
#include "storage.h"

/* ==================== 对外接口实现 ==================== */

comm_status_t get_comm_status(void)
{
    comm_status_t comm_status = {0};
    nbiot_status_t nbiot_status = transmission_nbiot_get_status();
    storage_status_t storage_status = storage_get_status();

    comm_status.lora_ready = transmission_lora_is_ready();
    comm_status.nbiot_connected = nbiot_status.connected;
    comm_status.nbiot_rssi = nbiot_status.csq;
    comm_status.flash_ready = storage_status.ready;
    comm_status.cached_count = storage_status.count;
    comm_status.flash_jedec_id = storage_status.jedec_id;
    comm_status.edge_active = edge_automation_is_active(nbiot_status.connected);
    comm_status.edge_rule_count = edge_automation_get_rule_count();

    return comm_status;
}
