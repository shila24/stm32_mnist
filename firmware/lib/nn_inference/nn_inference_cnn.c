/**
 * @file nn_inference_cnn.c
 * @brief CNN Neural Network inference implementation
 *
 * Architecture:
 * - Input: 1x28x28
 * - Conv1: 1->8, 3x3, valid -> 8x26x26
 * - ReLU + MaxPool(2x2) -> 8x13x13
 * - Conv2: 8->16, 3x3, valid -> 16x11x11
 * - ReLU + MaxPool(2x2) -> 16x5x5
 * - Flatten -> 400
 * - FC1: 400->32 + ReLU
 * - FC2: 32->10 + Softmax
 */

#ifdef USE_CNN_MODEL

#include "nn_inference.h"
#include "nn_layers.h"
#include "weights_cnn.h"
#include <stdio.h>
#include <string.h>

/* External timing function */
extern uint32_t nn_get_time_us(void);

/* Intermediate tensor dimensions */
#define CONV1_OUT_H   26   /* 28 - 3 + 1 */
#define CONV1_OUT_W   26
#define POOL1_OUT_H   13   /* 26 / 2 */
#define POOL1_OUT_W   13
#define CONV2_OUT_H   11   /* 13 - 3 + 1 */
#define CONV2_OUT_W   11
#define POOL2_OUT_H   5    /* 11 / 2 */
#define POOL2_OUT_W   5
#define FLATTEN_DIM   (NN_CONV2_CHANNELS * POOL2_OUT_H * POOL2_OUT_W)  /* 16 * 5 * 5 = 400 */

/* Intermediate buffers (static allocation) */
static float32_t conv1_output[NN_CONV1_CHANNELS * CONV1_OUT_H * CONV1_OUT_W];
static float32_t pool1_output[NN_CONV1_CHANNELS * POOL1_OUT_H * POOL1_OUT_W];
static float32_t conv2_output[NN_CONV2_CHANNELS * CONV2_OUT_H * CONV2_OUT_W];
static float32_t pool2_output[NN_CONV2_CHANNELS * POOL2_OUT_H * POOL2_OUT_W];
static float32_t fc1_output[NN_FC1_DIM];
static float32_t fc2_output[NN_OUTPUT_DIM];

nn_error_t nn_infer(const float32_t* input, nn_result_t* result) {
    if (input == NULL || result == NULL) {
        return NN_ERR_NULL_POINTER;
    }

    uint32_t start_time = nn_get_time_us();

    /* Conv1: 1x28x28 -> 8x26x26 */
    nn_conv2d_forward(
        input,
        (const float32_t*)mnist_conv1_weights,
        mnist_conv1_bias,
        conv1_output,
        NN_INPUT_CHANNELS,    /* 1 */
        NN_INPUT_HEIGHT,      /* 28 */
        NN_INPUT_WIDTH,       /* 28 */
        NN_CONV1_CHANNELS,    /* 8 */
        NN_KERNEL_SIZE        /* 3 */
    );
    nn_relu_3d(conv1_output, NN_CONV1_CHANNELS * CONV1_OUT_H * CONV1_OUT_W);

    /* MaxPool1: 8x26x26 -> 8x13x13 */
    nn_maxpool2d_forward(
        conv1_output,
        pool1_output,
        NN_CONV1_CHANNELS,
        CONV1_OUT_H,
        CONV1_OUT_W
    );

    /* Conv2: 8x13x13 -> 16x11x11 */
    nn_conv2d_forward(
        pool1_output,
        (const float32_t*)mnist_conv2_weights,
        mnist_conv2_bias,
        conv2_output,
        NN_CONV1_CHANNELS,    /* 8 */
        POOL1_OUT_H,          /* 13 */
        POOL1_OUT_W,          /* 13 */
        NN_CONV2_CHANNELS,    /* 16 */
        NN_KERNEL_SIZE        /* 3 */
    );
    nn_relu_3d(conv2_output, NN_CONV2_CHANNELS * CONV2_OUT_H * CONV2_OUT_W);

    /* MaxPool2: 16x11x11 -> 16x5x5 */
    nn_maxpool2d_forward(
        conv2_output,
        pool2_output,
        NN_CONV2_CHANNELS,
        CONV2_OUT_H,
        CONV2_OUT_W
    );

    /* FC1: 400 -> 32 + ReLU */
    nn_dense_forward(
        pool2_output,  /* Already flat in memory */
        (const float32_t*)mnist_fc1_weights,
        mnist_fc1_bias,
        fc1_output,
        FLATTEN_DIM,
        NN_FC1_DIM
    );
    nn_relu(fc1_output, NN_FC1_DIM);

    /* FC2: 32 -> 10 + Softmax */
    nn_dense_forward(
        fc1_output,
        (const float32_t*)mnist_fc2_weights,
        mnist_fc2_bias,
        fc2_output,
        NN_FC1_DIM,
        NN_OUTPUT_DIM
    );
    nn_softmax(fc2_output, NN_OUTPUT_DIM);

    /* Get prediction */
    result->action = nn_argmax(fc2_output, NN_OUTPUT_DIM);
    result->confidence = fc2_output[result->action];
    result->inference_us = nn_get_time_us() - start_time;

    return NN_OK;
}

const char* nn_get_info(char* buffer, size_t buffer_size) {
    snprintf(buffer, buffer_size,
        "model=MNIST-CNN,conv=[%d,%d],fc=%d,output=%d,version=1.0",
        NN_CONV1_CHANNELS, NN_CONV2_CHANNELS, NN_FC1_DIM, NN_OUTPUT_DIM);
    return buffer;
}

nn_error_t nn_benchmark(uint32_t iterations, uint32_t* avg_us) {
    if (avg_us == NULL || iterations == 0) {
        return NN_ERR_INVALID_INPUT;
    }

    /* Dummy input (1x28x28) */
    static float32_t dummy_input[NN_INPUT_CHANNELS * NN_INPUT_HEIGHT * NN_INPUT_WIDTH];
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

#endif /* USE_CNN_MODEL */
