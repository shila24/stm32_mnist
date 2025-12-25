#include "stm32h7xx_hal.h"
#include <string.h>

extern "C" {
    void SysTick_Handler(void);
}

class Uart {
public:
    Uart(USART_TypeDef* instance, GPIO_TypeDef* gpio_port,
         uint16_t tx_pin, uint16_t rx_pin, uint8_t alternate)
        : instance_(instance), gpio_port_(gpio_port),
          tx_pin_(tx_pin), rx_pin_(rx_pin), alternate_(alternate) {}

    void init(uint32_t baudrate = 115200) {
        enableClocks();

        GPIO_InitTypeDef gpio = {0};
        gpio.Pin = tx_pin_ | rx_pin_;
        gpio.Mode = GPIO_MODE_AF_PP;
        gpio.Pull = GPIO_NOPULL;
        gpio.Speed = GPIO_SPEED_FREQ_LOW;
        gpio.Alternate = alternate_;
        HAL_GPIO_Init(gpio_port_, &gpio);

        handle_.Instance = instance_;
        handle_.Init.BaudRate = baudrate;
        handle_.Init.WordLength = UART_WORDLENGTH_8B;
        handle_.Init.StopBits = UART_STOPBITS_1;
        handle_.Init.Parity = UART_PARITY_NONE;
        handle_.Init.Mode = UART_MODE_TX_RX;
        handle_.Init.HwFlowCtl = UART_HWCONTROL_NONE;
        handle_.Init.OverSampling = UART_OVERSAMPLING_16;
        HAL_UART_Init(&handle_);
    }

    void send(const char* str) {
        HAL_UART_Transmit(&handle_, (uint8_t*)str, strlen(str), HAL_MAX_DELAY);
    }

    void sendLine(const char* str) {
        send(str);
        send("\r\n");
    }

private:
    USART_TypeDef* instance_;
    GPIO_TypeDef* gpio_port_;
    uint16_t tx_pin_;
    uint16_t rx_pin_;
    uint8_t alternate_;
    UART_HandleTypeDef handle_ = {0};

    void enableClocks() {
        if (instance_ == USART3) {
            __HAL_RCC_USART3_CLK_ENABLE();
        } else if (instance_ == USART2) {
            __HAL_RCC_USART2_CLK_ENABLE();
        }

        if (gpio_port_ == GPIOD) {
            __HAL_RCC_GPIOD_CLK_ENABLE();
        } else if (gpio_port_ == GPIOA) {
            __HAL_RCC_GPIOA_CLK_ENABLE();
        }
    }
};

void SystemClock_Config() {
    HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

    RCC_OscInitTypeDef osc = {0};
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState = RCC_HSI_DIV1;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState = RCC_PLL_NONE;
    HAL_RCC_OscConfig(&osc);

    RCC_ClkInitTypeDef clk = {0};
    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                  | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2
                  | RCC_CLOCKTYPE_D3PCLK1 | RCC_CLOCKTYPE_D1PCLK1;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
    clk.SYSCLKDivider = RCC_SYSCLK_DIV1;
    clk.AHBCLKDivider = RCC_HCLK_DIV1;
    clk.APB3CLKDivider = RCC_APB3_DIV1;
    clk.APB1CLKDivider = RCC_APB1_DIV1;
    clk.APB2CLKDivider = RCC_APB2_DIV1;
    clk.APB4CLKDivider = RCC_APB4_DIV1;
    HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_0);
}

// USART3: PD8(TX), PD9(RX) - ST-Link Virtual COM経由
Uart uart3(USART3, GPIOD, GPIO_PIN_8, GPIO_PIN_9, GPIO_AF7_USART3);

int main() {
    HAL_Init();
    SystemClock_Config();

    uart3.init(115200);

    while (1) {
        uart3.sendLine("Hello, World! (C++)");
        HAL_Delay(1000);
    }
}

extern "C" void SysTick_Handler(void) {
    HAL_IncTick();
}
