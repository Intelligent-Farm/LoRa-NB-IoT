/**
 * @file    sensor_protocol.c
 * @brief   传感器数据 JSON 序列化与反序列化实现
 */
#include "sensor_protocol.h"

int pack_json(const sensor_data_t *data, char *buf, uint16_t size)
{
    if (data == NULL || buf == NULL || size == 0U || !data->data_valid)
    {
        return -1;
    }

    int len = snprintf(buf, size,
                       "{\"temp\":%.1f,\"air_humi\":%.1f,\"soil_humi\":%.1f,"
                       "\"light\":%.1f,\"ph\":%.1f,\"co2\":%hu,\"time\":%lu}",
                       data->air_temp,
                       data->air_humi,
                       data->soil_humi,
                       data->light,
                       data->ph,
                       data->co2,
                       (unsigned long)data->timestamp);
    if (len < 0 || len >= size)
        return -1;

    return len;
}
int unpack_json(const char *json, sensor_data_t *out_data)
{
    int fields;
    unsigned long ts = 0UL;
    char close_brace = '\0';
    sensor_data_t sensor_temp;

    if (json == NULL || out_data == NULL)
    {
        return 0;
    }

    memset(&sensor_temp, 0, sizeof(sensor_temp));
    fields = sscanf(json, "{\"temp\":%f,\"air_humi\":%f,\"soil_humi\":%f,"
                          "\"light\":%f,\"ph\":%f,\"co2\":%hu,\"time\":%lu%c",
                    &sensor_temp.air_temp, &sensor_temp.air_humi, &sensor_temp.soil_humi,
                    &sensor_temp.light, &sensor_temp.ph, &sensor_temp.co2, &ts, &close_brace);
    if (fields == 8 && close_brace == '}')
    {
        sensor_temp.timestamp = (uint32_t)ts;
        sensor_temp.data_valid = 1;
        *out_data = sensor_temp;
        return 1;
    }
    else
    {
        return 0;
    }
}
