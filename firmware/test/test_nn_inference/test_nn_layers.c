/**
 * @file test_nn_layers.c
 * @brief Unit tests for NN layer operations
 *
 * Run with: pio test -e native_test
 */

#include <unity.h>
#include <math.h>
#include "nn_types.h"
#include "nn_layers.h"

void setUp(void) {}
void tearDown(void) {}

/**
 * @brief Test ReLU with positive values
 */
void test_relu_positive_values(void) {
    float32_t data[] = {1.0f, 2.0f, 3.0f, 4.0f};
    nn_relu(data, 4);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, data[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, data[1]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.0f, data[2]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.0f, data[3]);
}

/**
 * @brief Test ReLU with negative values
 */
void test_relu_negative_values(void) {
    float32_t data[] = {-1.0f, -2.0f, -0.5f, -100.0f};
    nn_relu(data, 4);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, data[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, data[1]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, data[2]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, data[3]);
}

/**
 * @brief Test ReLU with mixed values
 */
void test_relu_mixed_values(void) {
    float32_t data[] = {-1.0f, 2.0f, -3.0f, 4.0f};
    nn_relu(data, 4);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, data[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, data[1]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, data[2]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.0f, data[3]);
}

/**
 * @brief Test softmax output sums to 1.0
 */
void test_softmax_sum_to_one(void) {
    float32_t data[] = {1.0f, 2.0f, 3.0f, 4.0f};
    nn_softmax(data, 4);

    float32_t sum = 0.0f;
    for (int i = 0; i < 4; i++) {
        sum += data[i];
    }
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, sum);
}

/**
 * @brief Test softmax output probabilities are in [0, 1]
 */
void test_softmax_probabilities_valid(void) {
    float32_t data[] = {1.0f, 2.0f, 3.0f, 4.0f};
    nn_softmax(data, 4);

    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_TRUE(data[i] >= 0.0f);
        TEST_ASSERT_TRUE(data[i] <= 1.0f);
    }
}

/**
 * @brief Test softmax preserves max element position
 */
void test_softmax_preserves_max_position(void) {
    float32_t data[] = {1.0f, 2.0f, 5.0f, 3.0f};
    nn_softmax(data, 4);

    /* After softmax, element at index 2 should still be max */
    TEST_ASSERT_TRUE(data[2] > data[0]);
    TEST_ASSERT_TRUE(data[2] > data[1]);
    TEST_ASSERT_TRUE(data[2] > data[3]);
}

/**
 * @brief Test softmax numerical stability with large values
 */
void test_softmax_numerical_stability(void) {
    float32_t data[] = {1000.0f, 1001.0f, 1002.0f, 1003.0f};
    nn_softmax(data, 4);

    float32_t sum = 0.0f;
    for (int i = 0; i < 4; i++) {
        sum += data[i];
        /* Check no NaN or Inf */
        TEST_ASSERT_FALSE(isnan(data[i]));
        TEST_ASSERT_FALSE(isinf(data[i]));
    }
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, sum);
}

/**
 * @brief Test argmax finds correct index
 */
void test_argmax_finds_max(void) {
    float32_t data[] = {0.1f, 0.2f, 0.5f, 0.2f};
    action_t result = nn_argmax(data, 4);
    TEST_ASSERT_EQUAL_UINT8(2, result);
}

/**
 * @brief Test argmax with first element max
 */
void test_argmax_first_element(void) {
    float32_t data[] = {0.9f, 0.1f, 0.0f, 0.0f};
    action_t result = nn_argmax(data, 4);
    TEST_ASSERT_EQUAL_UINT8(0, result);
}

/**
 * @brief Test argmax with last element max
 */
void test_argmax_last_element(void) {
    float32_t data[] = {0.1f, 0.1f, 0.1f, 0.7f};
    action_t result = nn_argmax(data, 4);
    TEST_ASSERT_EQUAL_UINT8(3, result);
}

/**
 * @brief Test dense layer forward pass
 */
void test_dense_forward_basic(void) {
    /* Input: [1, 2] */
    float32_t input[] = {1.0f, 2.0f};

    /* Weights: [[1, 0], [0, 1], [1, 1]] (3x2 matrix) */
    float32_t weights[] = {
        1.0f, 0.0f,  /* row 0 */
        0.0f, 1.0f,  /* row 1 */
        1.0f, 1.0f   /* row 2 */
    };

    /* Bias: [0.5, 0.5, 0.5] */
    float32_t bias[] = {0.5f, 0.5f, 0.5f};

    float32_t output[3];
    nn_dense_forward(input, weights, bias, output, 2, 3);

    /* Expected: [1*1 + 0*2 + 0.5, 0*1 + 1*2 + 0.5, 1*1 + 1*2 + 0.5] = [1.5, 2.5, 3.5] */
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.5f, output[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.5f, output[1]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.5f, output[2]);
}

/**
 * @brief Test dense layer with zero input
 */
void test_dense_forward_zero_input(void) {
    float32_t input[] = {0.0f, 0.0f};
    float32_t weights[] = {1.0f, 2.0f, 3.0f, 4.0f};  /* 2x2 */
    float32_t bias[] = {0.1f, 0.2f};
    float32_t output[2];

    nn_dense_forward(input, weights, bias, output, 2, 2);

    /* Output should equal bias when input is zero */
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.1f, output[0]);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.2f, output[1]);
}

/**
 * @brief Integration test: dense -> relu -> softmax -> argmax
 */
void test_inference_pipeline(void) {
    /* Simple 2->3->2 network */
    float32_t input[] = {1.0f, 2.0f};

    /* Layer 1: 2 -> 3 */
    float32_t w1[] = {0.5f, 0.5f, -0.5f, 0.5f, 0.5f, -0.5f};
    float32_t b1[] = {0.0f, 0.0f, 0.0f};
    float32_t h1[3];

    nn_dense_forward(input, w1, b1, h1, 2, 3);
    nn_relu(h1, 3);

    /* Layer 2: 3 -> 2 */
    float32_t w2[] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};
    float32_t b2[] = {0.0f, 0.0f};
    float32_t output[2];

    nn_dense_forward(h1, w2, b2, output, 3, 2);
    nn_softmax(output, 2);

    /* Check valid probabilities */
    TEST_ASSERT_TRUE(output[0] >= 0.0f && output[0] <= 1.0f);
    TEST_ASSERT_TRUE(output[1] >= 0.0f && output[1] <= 1.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, output[0] + output[1]);

    /* Get prediction */
    action_t pred = nn_argmax(output, 2);
    TEST_ASSERT_TRUE(pred == 0 || pred == 1);
}

int main(int argc, char** argv) {
    UNITY_BEGIN();

    /* ReLU tests */
    RUN_TEST(test_relu_positive_values);
    RUN_TEST(test_relu_negative_values);
    RUN_TEST(test_relu_mixed_values);

    /* Softmax tests */
    RUN_TEST(test_softmax_sum_to_one);
    RUN_TEST(test_softmax_probabilities_valid);
    RUN_TEST(test_softmax_preserves_max_position);
    RUN_TEST(test_softmax_numerical_stability);

    /* Argmax tests */
    RUN_TEST(test_argmax_finds_max);
    RUN_TEST(test_argmax_first_element);
    RUN_TEST(test_argmax_last_element);

    /* Dense layer tests */
    RUN_TEST(test_dense_forward_basic);
    RUN_TEST(test_dense_forward_zero_input);

    /* Integration test */
    RUN_TEST(test_inference_pipeline);

    return UNITY_END();
}
