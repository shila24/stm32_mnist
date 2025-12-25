/**
 * @file main_sils.c
 * @brief SILS (Software In the Loop Simulation) メイン
 */

#include <stdio.h>
#include <string.h>
#include "app_interface.h"

/* ============================================================
 * テストケース
 * ============================================================ */

static int test_init(void)
{
    printf("[TEST] app_init...");
    
    app_reset();
    int result = app_init();
    
    if (result != 0) {
        printf("FAILED (result=%d)\n", result);
        return -1;
    }
    
    if (app_get_state() != APP_STATE_IDLE) {
        printf("FAILED (wrong state)\n");
        return -1;
    }
    
    printf("OK\n");
    return 0;
}

static int test_process(void)
{
    printf("[TEST] app_process...");
    
    app_reset();
    app_init();
    
    int result = app_process();
    
    if (result != 0) {
        printf("FAILED (result=%d)\n", result);
        return -1;
    }
    
    if (app_get_state() != APP_STATE_RUNNING) {
        printf("FAILED (wrong state=%d)\n", app_get_state());
        return -1;
    }
    
    printf("OK\n");
    return 0;
}

static int test_sensor_normal(void)
{
    printf("[TEST] sensor data (normal)...");
    
    app_reset();
    app_init();
    
    sensor_data_t data = {
        .temperature = 25.0f,
        .humidity = 50.0f,
        .pressure = 1013.25f,
        .timestamp = 1000
    };
    
    int result = app_process_sensor_data(&data);
    
    if (result != 0) {
        printf("FAILED (result=%d)\n", result);
        return -1;
    }
    
    printf("OK\n");
    return 0;
}

static int test_sensor_error(void)
{
    printf("[TEST] sensor data (error case)...");
    
    app_reset();
    app_init();
    
    /* 異常な温度値 */
    sensor_data_t data = {
        .temperature = 100.0f,  /* 閾値超え */
        .humidity = 50.0f,
        .pressure = 1013.25f,
        .timestamp = 1000
    };
    
    int result = app_process_sensor_data(&data);
    
    if (result != -2) {
        printf("FAILED (expected -2, got %d)\n", result);
        return -1;
    }
    
    if (app_get_state() != APP_STATE_ERROR) {
        printf("FAILED (expected ERROR state)\n");
        return -1;
    }
    
    printf("OK\n");
    return 0;
}

static int test_sensor_null(void)
{
    printf("[TEST] sensor data (null)...");
    
    app_reset();
    app_init();
    
    int result = app_process_sensor_data(NULL);
    
    if (result != -1) {
        printf("FAILED (expected -1, got %d)\n", result);
        return -1;
    }
    
    printf("OK\n");
    return 0;
}

/* ============================================================
 * メイン
 * ============================================================ */

int main(int argc, char* argv[])
{
    int failures = 0;
    int sensor_only = 0;
    
    printf("=== STM32H753ZI SILS Test Suite ===\n\n");
    
    /* コマンドライン引数解析 */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--test-sensor") == 0) {
            sensor_only = 1;
        }
    }
    
    if (sensor_only) {
        /* センサーテストのみ */
        printf("[Mode] Sensor tests only\n\n");
        failures += (test_sensor_normal() != 0);
        failures += (test_sensor_error() != 0);
        failures += (test_sensor_null() != 0);
    } else {
        /* 全テスト */
        printf("[Mode] All tests\n\n");
        failures += (test_init() != 0);
        failures += (test_process() != 0);
        failures += (test_sensor_normal() != 0);
        failures += (test_sensor_error() != 0);
        failures += (test_sensor_null() != 0);
    }
    
    printf("\n=== Test Summary ===\n");
    if (failures == 0) {
        printf("All tests PASSED\n");
        return 0;
    } else {
        printf("%d test(s) FAILED\n", failures);
        return 1;
    }
}
