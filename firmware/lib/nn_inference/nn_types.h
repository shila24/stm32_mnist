/**
 * @file nn_types.h
 * @brief Neural Network type definitions
 */

#ifndef NN_TYPES_H
#define NN_TYPES_H

#include <stdint.h>
#include <stdbool.h>

/* Basic types */
typedef float float32_t;
typedef int32_t index_t;
typedef uint8_t action_t;

/* Inference result */
typedef struct {
    action_t action;        /* Predicted class (0-9) */
    float32_t confidence;   /* Confidence score (0.0-1.0) */
    uint32_t inference_us;  /* Inference time in microseconds */
} nn_result_t;

/* Error codes */
typedef enum {
    NN_OK = 0,
    NN_ERR_INVALID_INPUT,
    NN_ERR_DIMENSION_MISMATCH,
    NN_ERR_NULL_POINTER,
    NN_ERR_UNKNOWN
} nn_error_t;

#endif /* NN_TYPES_H */
