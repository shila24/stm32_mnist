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

/**
 * @brief Conv2D forward pass (valid padding, stride=1)
 * @param input Input tensor [in_ch][in_h][in_w]
 * @param weights Kernel weights [out_ch][in_ch][kh][kw]
 * @param bias Bias vector [out_ch]
 * @param output Output tensor [out_ch][out_h][out_w]
 * @param in_ch Input channels
 * @param in_h Input height
 * @param in_w Input width
 * @param out_ch Output channels
 * @param kernel_size Kernel size (square)
 */
static inline void nn_conv2d_forward(
    const float32_t* input,
    const float32_t* weights,
    const float32_t* bias,
    float32_t* output,
    index_t in_ch,
    index_t in_h,
    index_t in_w,
    index_t out_ch,
    index_t kernel_size
) {
    index_t out_h = in_h - kernel_size + 1;
    index_t out_w = in_w - kernel_size + 1;

    for (index_t oc = 0; oc < out_ch; oc++) {
        for (index_t oh = 0; oh < out_h; oh++) {
            for (index_t ow = 0; ow < out_w; ow++) {
                float32_t sum = bias[oc];

                for (index_t ic = 0; ic < in_ch; ic++) {
                    for (index_t kh = 0; kh < kernel_size; kh++) {
                        for (index_t kw = 0; kw < kernel_size; kw++) {
                            index_t ih = oh + kh;
                            index_t iw = ow + kw;
                            index_t input_idx = ic * in_h * in_w + ih * in_w + iw;
                            index_t weight_idx = oc * in_ch * kernel_size * kernel_size +
                                                 ic * kernel_size * kernel_size +
                                                 kh * kernel_size + kw;
                            sum += input[input_idx] * weights[weight_idx];
                        }
                    }
                }

                output[oc * out_h * out_w + oh * out_w + ow] = sum;
            }
        }
    }
}

/**
 * @brief ReLU activation for 3D tensor
 * @param data Input/output data [ch][h][w]
 * @param size Total size (ch * h * w)
 */
static inline void nn_relu_3d(float32_t* data, index_t size) {
    nn_relu(data, size);
}

/**
 * @brief MaxPool2D (2x2, stride 2)
 * @param input Input tensor [ch][in_h][in_w]
 * @param output Output tensor [ch][out_h][out_w]
 * @param channels Number of channels
 * @param in_h Input height
 * @param in_w Input width
 */
static inline void nn_maxpool2d_forward(
    const float32_t* input,
    float32_t* output,
    index_t channels,
    index_t in_h,
    index_t in_w
) {
    index_t out_h = in_h / 2;
    index_t out_w = in_w / 2;

    for (index_t c = 0; c < channels; c++) {
        for (index_t oh = 0; oh < out_h; oh++) {
            for (index_t ow = 0; ow < out_w; ow++) {
                index_t ih = oh * 2;
                index_t iw = ow * 2;

                float32_t max_val = input[c * in_h * in_w + ih * in_w + iw];

                for (index_t ph = 0; ph < 2; ph++) {
                    for (index_t pw = 0; pw < 2; pw++) {
                        float32_t val = input[c * in_h * in_w + (ih + ph) * in_w + (iw + pw)];
                        if (val > max_val) {
                            max_val = val;
                        }
                    }
                }

                output[c * out_h * out_w + oh * out_w + ow] = max_val;
            }
        }
    }
}

/**
 * @brief Flatten 3D tensor to 1D
 * @param input Input tensor [ch][h][w]
 * @param output Output vector
 * @param size Total size
 */
static inline void nn_flatten(const float32_t* input, float32_t* output, index_t size) {
    memcpy(output, input, size * sizeof(float32_t));
}

#endif /* NN_LAYERS_H */
