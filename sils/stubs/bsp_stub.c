/**
 * @file bsp_stub.c
 * @brief BSP (Board Support Package) スタブ実装
 * 
 * SILS環境でHAL関数をエミュレートするためのスタブ
 */

#include <stdint.h>
#include <stdio.h>

/* ============================================================
 * 時間管理スタブ
 * ============================================================ */
static uint32_t s_tick_count = 0;

uint32_t HAL_GetTick(void)
{
    return s_tick_count;
}

void HAL_Delay(uint32_t Delay)
{
    s_tick_count += Delay;
}

void HAL_IncTick(void)
{
    s_tick_count++;
}

/* ============================================================
 * GPIO スタブ
 * ============================================================ */
typedef struct {
    uint32_t dummy;
} GPIO_TypeDef;

typedef enum {
    GPIO_PIN_RESET = 0,
    GPIO_PIN_SET
} GPIO_PinState;

void HAL_GPIO_WritePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin, GPIO_PinState PinState)
{
    (void)GPIOx;
    (void)GPIO_Pin;
    (void)PinState;
    /* SILS: 何もしない */
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin)
{
    (void)GPIOx;
    (void)GPIO_Pin;
    return GPIO_PIN_RESET;
}

void HAL_GPIO_TogglePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin)
{
    (void)GPIOx;
    (void)GPIO_Pin;
    /* SILS: 何もしない */
}

/* ============================================================
 * UART スタブ
 * ============================================================ */
typedef struct {
    uint32_t dummy;
} UART_HandleTypeDef;

typedef enum {
    HAL_OK = 0,
    HAL_ERROR,
    HAL_BUSY,
    HAL_TIMEOUT
} HAL_StatusTypeDef;

HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *huart, 
                                     uint8_t *pData, 
                                     uint16_t Size, 
                                     uint32_t Timeout)
{
    (void)huart;
    (void)Timeout;
    
    /* SILS: 標準出力に出力 */
    for (uint16_t i = 0; i < Size; i++) {
        putchar(pData[i]);
    }
    
    return HAL_OK;
}

HAL_StatusTypeDef HAL_UART_Receive(UART_HandleTypeDef *huart,
                                    uint8_t *pData,
                                    uint16_t Size,
                                    uint32_t Timeout)
{
    (void)huart;
    (void)pData;
    (void)Size;
    (void)Timeout;
    
    /* SILS: 常にタイムアウト */
    return HAL_TIMEOUT;
}
