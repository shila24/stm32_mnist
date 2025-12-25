/**
 * @file nn_inference.c
 * @brief Neural Network inference implementation
 */

#include "nn_inference.h"
#include "nn_layers.h"
#include "weights.h"
#include <stdio.h>
#include <string.h>

#ifndef UNIT_TEST
#include "stm32h7xx_hal.h"
#else
/* Mock for unit tests */
static uint32_t mock_tick = 0;
static inline uint32_t HAL_GetTick(void) { return mock_tick++; }
#endif

/* Intermediate buffers (static allocation) */
static float32_t layer1_output[NN_HIDDEN1_DIM];
static float32_t layer2_output[NN_HIDDEN2_DIM];
static float32_t layer3_output[NN_OUTPUT_DIM];

/* Timing helper */
static uint32_t get_time_us(void) {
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

nn_error_t nn_infer(const float32_t* input, nn_result_t* result) {
    if (input == NULL || result == NULL) {
        return NN_ERR_NULL_POINTER;
    }

    uint32_t start_time = get_time_us();

    /* Layer 1: Input(784) -> Hidden1(128) + ReLU */
    nn_dense_forward(
        input,
        (const float32_t*)mnist_layer1_weights,
        mnist_layer1_bias,
        layer1_output,
        NN_INPUT_DIM,
        NN_HIDDEN1_DIM
    );
    nn_relu(layer1_output, NN_HIDDEN1_DIM);

    /* Layer 2: Hidden1(128) -> Hidden2(64) + ReLU */
    nn_dense_forward(
        layer1_output,
        (const float32_t*)mnist_layer2_weights,
        mnist_layer2_bias,
        layer2_output,
        NN_HIDDEN1_DIM,
        NN_HIDDEN2_DIM
    );
    nn_relu(layer2_output, NN_HIDDEN2_DIM);

    /* Layer 3: Hidden2(64) -> Output(10) + Softmax */
    nn_dense_forward(
        layer2_output,
        (const float32_t*)mnist_layer3_weights,
        mnist_layer3_bias,
        layer3_output,
        NN_HIDDEN2_DIM,
        NN_OUTPUT_DIM
    );
    nn_softmax(layer3_output, NN_OUTPUT_DIM);

    /* Get prediction */
    result->action = nn_argmax(layer3_output, NN_OUTPUT_DIM);
    result->confidence = layer3_output[result->action];
    result->inference_us = get_time_us() - start_time;

    return NN_OK;
}

const char* nn_get_info(char* buffer, size_t buffer_size) {
    snprintf(buffer, buffer_size,
        "model=MNIST-MLP,input=%d,hidden1=%d,hidden2=%d,output=%d,version=1.0",
        NN_INPUT_DIM, NN_HIDDEN1_DIM, NN_HIDDEN2_DIM, NN_OUTPUT_DIM);
    return buffer;
}

nn_error_t nn_benchmark(uint32_t iterations, uint32_t* avg_us) {
    if (avg_us == NULL || iterations == 0) {
        return NN_ERR_INVALID_INPUT;
    }

    /* Dummy input */
    static float32_t dummy_input[NN_INPUT_DIM];
    memset(dummy_input, 0, sizeof(dummy_input));

    nn_result_t result;
    uint32_t total_us = 0;

    for (uint32_t i = 0; i < iterations; i++) {
        nn_infer(dummy_input, &result);
        total_us += result.inference_us;
    }

    *avg_us = total_us / iterations;
    return NN_OK;
}
