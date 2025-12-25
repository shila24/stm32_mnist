/**
 * @file nn_layers.h
 * @brief Neural Network layer operations
 */

#ifndef NN_LAYERS_H
#define NN_LAYERS_H

#include "nn_types.h"
#include <math.h>
#include <string.h>

/**
 * @brief ReLU activation function
 * @param data Input/output data array
 * @param size Array size
 */
static inline void nn_relu(float32_t* data, index_t size) {
    for (index_t i = 0; i < size; i++) {
        if (data[i] < 0.0f) {
            data[i] = 0.0f;
        }
    }
}

/**
 * @brief Softmax activation function
 * @param data Input/output data array
 * @param size Array size
 */
static inline void nn_softmax(float32_t* data, index_t size) {
    /* Find max for numerical stability */
    float32_t max_val = data[0];
    for (index_t i = 1; i < size; i++) {
        if (data[i] > max_val) {
            max_val = data[i];
        }
    }

    /* Compute exp and sum */
    float32_t sum = 0.0f;
    for (index_t i = 0; i < size; i++) {
        data[i] = expf(data[i] - max_val);
        sum += data[i];
    }

    /* Normalize */
    for (index_t i = 0; i < size; i++) {
        data[i] /= sum;
    }
}

/**
 * @brief Dense layer forward pass
 * @param input Input vector [in_dim]
 * @param weights Weight matrix [out_dim][in_dim] (row-major)
 * @param bias Bias vector [out_dim]
 * @param output Output vector [out_dim]
 * @param in_dim Input dimension
 * @param out_dim Output dimension
 */
static inline void nn_dense_forward(
    const float32_t* input,
    const float32_t* weights,
    const float32_t* bias,
    float32_t* output,
    index_t in_dim,
    index_t out_dim
) {
    for (index_t i = 0; i < out_dim; i++) {
        float32_t sum = bias[i];
        const float32_t* w_row = weights + i * in_dim;
        for (index_t j = 0; j < in_dim; j++) {
            sum += w_row[j] * input[j];
        }
        output[i] = sum;
    }
}

/**
 * @brief Find argmax of vector
 * @param data Input data array
 * @param size Array size
 * @return Index of maximum value
 */
static inline action_t nn_argmax(const float32_t* data, index_t size) {
    action_t max_idx = 0;
    float32_t max_val = data[0];

    for (index_t i = 1; i < size; i++) {
        if (data[i] > max_val) {
            max_val = data[i];
            max_idx = (action_t)i;
        }
    }

    return max_idx;
}

#endif /* NN_LAYERS_H */
