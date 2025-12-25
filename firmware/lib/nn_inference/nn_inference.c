/**
 * @file nn_inference.c
 * @brief Neural Network inference common implementation
 */

#include "nn_inference.h"
#include <string.h>

#ifndef UNIT_TEST
#include "stm32h7xx_hal.h"
#else
/* Mock for unit tests */
static uint32_t mock_tick = 0;
static inline uint32_t HAL_GetTick(void) { return mock_tick++; }
#endif

/* Timing helper - exported for use by model-specific implementations */
uint32_t nn_get_time_us(void) {
#ifndef UNIT_TEST
    /* Use DWT cycle counter if available, otherwise HAL_GetTick */
    return HAL_GetTick() * 1000;  /* Convert ms to us (approximate) */
#else
    return mock_tick * 1000;
#endif
}

nn_error_t nn_init(void) {
    /* Nothing to initialize for static weights */
    return NN_OK;
}
