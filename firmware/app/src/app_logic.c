/**
 * @file app_logic.c
 * @brief アプリケーション層実装
 * 
 * HALに依存しない純粋なアプリケーションロジック
 */

#include "app_interface.h"
#include <string.h>

/* ============================================================
 * 内部状態
 * ============================================================ */
static app_state_t s_current_state = APP_STATE_INIT;
static sensor_data_t s_last_sensor_data = {0};

/* ============================================================
 * 定数
 * ============================================================ */
#define TEMP_THRESHOLD_HIGH  40.0f
#define TEMP_THRESHOLD_LOW   -10.0f

/* ============================================================
 * API実装
 * ============================================================ */

int app_init(void)
{
    s_current_state = APP_STATE_IDLE;
    memset(&s_last_sensor_data, 0, sizeof(s_last_sensor_data));
    return 0;
}

int app_process(void)
{
    if (s_current_state == APP_STATE_ERROR) {
        return -1;
    }
    
    /* メイン処理（サンプル） */
    if (s_current_state == APP_STATE_IDLE) {
        s_current_state = APP_STATE_RUNNING;
    }
    
    return 0;
}

int app_process_sensor_data(const sensor_data_t* data)
{
    if (data == NULL) {
        return -1;
    }
    
    /* 範囲チェック */
    if (data->temperature > TEMP_THRESHOLD_HIGH ||
        data->temperature < TEMP_THRESHOLD_LOW) {
        s_current_state = APP_STATE_ERROR;
        return -2;
    }
    
    /* データ保存 */
    memcpy(&s_last_sensor_data, data, sizeof(sensor_data_t));
    
    return 0;
}

app_state_t app_get_state(void)
{
    return s_current_state;
}

void app_reset(void)
{
    s_current_state = APP_STATE_INIT;
    memset(&s_last_sensor_data, 0, sizeof(s_last_sensor_data));
}
