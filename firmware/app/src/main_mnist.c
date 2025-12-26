/**
 * @file main_mnist.c
 * @brief MNIST inference main application
 *
 * Build with: pio run -e mnist
 */

#include "stm32h7xx_hal.h"
#include "nn_inference.h"

/* Include model-specific weights */
#if defined(USE_MLP_MODEL)
#include "weights_mlp.h"
#elif defined(USE_CNN_MODEL)
#include "weights_cnn.h"
#else
#error "Define USE_MLP_MODEL or USE_CNN_MODEL"
#endif
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* UART handle (USART3: PD8=TX, PD9=RX - ST-Link VCP) */
UART_HandleTypeDef huart3;

/* Command buffer */
#define CMD_BUFFER_SIZE 8192
static char cmd_buffer[CMD_BUFFER_SIZE];
static uint16_t cmd_index = 0;

/* Function prototypes */
static void SystemClock_Config(void);
static void UART3_Init(void);
static void Error_Handler(void);
static void process_command(const char* cmd);
static void uart_send(const char* str);

/**
 * @brief Main entry point
 */
int main(void) {
    /* Initialize HAL */
    HAL_Init();
    SystemClock_Config();
    UART3_Init();

    /* Initialize NN */
    nn_init();

    /* Send READY message and immediately enter command loop */
    uart_send("READY:STM32H753ZI MNIST Inference\r\n");

    uint8_t rx_byte;

    /* Main command loop */
    while (1) {
        /* Receive character */
        if (HAL_UART_Receive(&huart3, &rx_byte, 1, 10) == HAL_OK) {
            if (rx_byte == '\n' || rx_byte == '\r') {
                if (cmd_index > 0) {
                    cmd_buffer[cmd_index] = '\0';
                    process_command(cmd_buffer);
                    cmd_index = 0;
                }
            } else if (cmd_index < CMD_BUFFER_SIZE - 1) {
                cmd_buffer[cmd_index++] = (char)rx_byte;
            }
        }
    }
}

/**
 * @brief Process received command
 * @param cmd Command string
 */
static void process_command(const char* cmd) {
    char response[256];

    if (strcmp(cmd, "PING") == 0) {
        uart_send("PONG\r\n");
    }
    else if (strcmp(cmd, "INFO") == 0) {
        char info[128];
        nn_get_info(info, sizeof(info));
        snprintf(response, sizeof(response), "OK:INFO:%s\r\n", info);
        uart_send(response);
    }
    else if (strncmp(cmd, "INFER ", 6) == 0) {
        /* Parse input data */
        static float input[NN_INPUT_DIM];
        const char* data_str = cmd + 6;
        char* data_copy = strdup(data_str);
        char* token;
        int idx = 0;

        token = strtok(data_copy, ",");
        while (token != NULL && idx < NN_INPUT_DIM) {
            input[idx++] = (float)atof(token);
            token = strtok(NULL, ",");
        }
        free(data_copy);

        if (idx != NN_INPUT_DIM) {
            snprintf(response, sizeof(response),
                "ERR:E002:Invalid input dimension (got %d, expected %d)\r\n",
                idx, NN_INPUT_DIM);
            uart_send(response);
            return;
        }

        /* Run inference */
        nn_result_t result;
        nn_error_t err = nn_infer(input, &result);

        if (err == NN_OK) {
            /* Convert confidence to integer (x10000) for printf compatibility */
            int conf_int = (int)(result.confidence * 10000.0f);
            snprintf(response, sizeof(response),
                "OK:INFER:action=%d,conf=%d.%04d,time_us=%lu\r\n",
                result.action, conf_int / 10000, conf_int % 10000,
                (unsigned long)result.inference_us);
        } else {
            snprintf(response, sizeof(response), "ERR:E003:Inference failed\r\n");
        }
        uart_send(response);
    }
    else if (strncmp(cmd, "BENCH ", 6) == 0) {
        uint32_t iterations = (uint32_t)atoi(cmd + 6);
        if (iterations == 0) iterations = 100;

        uint32_t avg_us;
        nn_benchmark(iterations, &avg_us);

        snprintf(response, sizeof(response),
            "OK:BENCH:iterations=%lu,avg_us=%lu\r\n",
            (unsigned long)iterations, (unsigned long)avg_us);
        uart_send(response);
    }
    else {
        uart_send("ERR:E001:Unknown command\r\n");
    }
}

/**
 * @brief Send string via UART
 * @param str String to send
 */
static void uart_send(const char* str) {
    HAL_UART_Transmit(&huart3, (uint8_t*)str, strlen(str), HAL_MAX_DELAY);
}

/**
 * @brief Initialize UART3 (PD8=TX, PD9=RX - ST-Link VCP)
 */
static void UART3_Init(void) {
    __HAL_RCC_USART3_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    huart3.Instance = USART3;
    huart3.Init.BaudRate = 115200;
    huart3.Init.WordLength = UART_WORDLENGTH_8B;
    huart3.Init.StopBits = UART_STOPBITS_1;
    huart3.Init.Parity = UART_PARITY_NONE;
    huart3.Init.Mode = UART_MODE_TX_RX;
    huart3.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart3.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&huart3) != HAL_OK) {
        Error_Handler();
    }
}

/**
 * @brief System Clock Configuration (HSI 64MHz, no PLL)
 *
 * Uses internal HSI oscillator for standalone operation without ST-Link.
 * SYSCLK = 64MHz, HCLK = 64MHz, APBx = 64MHz
 */
static void SystemClock_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    /* Supply configuration */
    HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

    /* Configure HSI (64MHz internal oscillator) */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState = RCC_HSI_DIV1;  /* 64MHz */
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    /* Configure clocks: SYSCLK = HSI = 64MHz */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2
                                | RCC_CLOCKTYPE_D3PCLK1 | RCC_CLOCKTYPE_D1PCLK1;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
    RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV1;
    RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV1;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV1;
    RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK) {
        Error_Handler();
    }
}

/**
 * @brief Error Handler
 */
static void Error_Handler(void) {
    __disable_irq();
    while (1) {}
}

/**
 * @brief SysTick interrupt handler (required for HAL timing)
 */
void SysTick_Handler(void) {
    HAL_IncTick();
}
