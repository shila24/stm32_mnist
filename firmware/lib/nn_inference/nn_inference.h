/**
 * @file nn_inference.h
 * @brief Neural Network inference interface for MNIST
 */

#ifndef NN_INFERENCE_H
#define NN_INFERENCE_H

#include "nn_types.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize NN inference engine
 * @return NN_OK on success
 */
nn_error_t nn_init(void);

/**
 * @brief Run inference on input data
 * @param input Input vector (784 elements, normalized 0.0-1.0)
 * @param result Output result structure
 * @return NN_OK on success
 */
nn_error_t nn_infer(const float32_t* input, nn_result_t* result);

/**
 * @brief Get model information string
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @return Pointer to buffer
 */
const char* nn_get_info(char* buffer, size_t buffer_size);

/**
 * @brief Run benchmark
 * @param iterations Number of iterations
 * @param avg_us Output average time in microseconds
 * @return NN_OK on success
 */
nn_error_t nn_benchmark(uint32_t iterations, uint32_t* avg_us);

#ifdef __cplusplus
}
#endif

#endif /* NN_INFERENCE_H */
