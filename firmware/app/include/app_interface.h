/**
 * @file app_interface.h
 * @brief アプリケーション層インターフェース
 * 
 * このヘッダはHALに依存しない純粋なアプリケーションロジックを定義します。
 * SILS環境でもそのままテスト可能です。
 */

#ifndef APP_INTERFACE_H
#define APP_INTERFACE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/* ============================================================
 * アプリケーション状態
 * ============================================================ */
typedef enum {
    APP_STATE_INIT = 0,
    APP_STATE_IDLE,
    APP_STATE_RUNNING,
    APP_STATE_ERROR
} app_state_t;

/* ============================================================
 * センサーデータ構造体
 * ============================================================ */
typedef struct {
    float temperature;    /* 温度 [°C] */
    float humidity;       /* 湿度 [%] */
    float pressure;       /* 気圧 [hPa] */
    uint32_t timestamp;   /* タイムスタンプ [ms] */
} sensor_data_t;

/* ============================================================
 * アプリケーションAPI
 * ============================================================ */

/**
 * @brief アプリケーション初期化
 * @return 0: 成功, 負数: エラー
 */
int app_init(void);

/**
 * @brief メインループ処理（1サイクル）
 * @return 0: 成功, 負数: エラー
 */
int app_process(void);

/**
 * @brief センサーデータ処理
 * @param[in] data センサーデータ
 * @return 処理結果（0: 正常, 負数: エラー）
 */
int app_process_sensor_data(const sensor_data_t* data);

/**
 * @brief 現在のアプリケーション状態取得
 * @return 現在の状態
 */
app_state_t app_get_state(void);

/**
 * @brief アプリケーションリセット
 */
void app_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_INTERFACE_H */
