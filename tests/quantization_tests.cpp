#include "inference/quantization.hpp"
#include "inference/quantized_model.hpp"
#include "quantization_workload.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <utility>

namespace {

using inference::Activation;
using inference::DenseLayer;
using inference::Matrix;
using inference::QuantizedModel;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Exception, typename Function>
void expect_throw(Function run) {
    try {
        run();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error("Expected quantization exception");
}

void conversion_primitives() {
    using inference::dequantize_int8;
    using inference::int8_scale;
    using inference::quantize_int8;
    const std::array<float, 3> values{-63.5f, 0.0f, 4.0f};
    const std::array<float, 2> zeros{0.0f, -0.0f};
    check(int8_scale(values) == 0.5 && int8_scale(zeros) == 1.0 && int8_scale({}) == 1.0,
          "Incorrect symmetric scale");
    check(quantize_int8(0.25f, 0.5) == 1 && quantize_int8(-0.25f, 0.5) == -1,
          "Ties must round away from zero");
    check(quantize_int8(0.24f, 0.5) == 0 && quantize_int8(-0.24f, 0.5) == 0,
          "Values inside the zero bin must round to zero");
    check(quantize_int8(255.0f, 0.5) == 127 && quantize_int8(-255.0f, 0.5) == -127,
          "Explicit scales must saturate to the symmetric range");
    check(quantize_int8(1.0f, std::numeric_limits<double>::denorm_min()) == 127,
          "Saturation must precede the integer conversion");
    check(dequantize_int8(-127, 0.5) == -63.5f && dequantize_int8(-128, 0.5) == -64.0f,
          "Incorrect signed dequantization");
    for (const float value : {std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::max()}) {
        const std::array extreme{value};
        const double scale = int8_scale(extreme);
        check(quantize_int8(value, scale) == 127 && dequantize_int8(127, scale) == value,
              "Dynamic scale lost a finite FP32 endpoint");
    }
    const auto infinity = std::numeric_limits<double>::infinity();
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    for (const auto scale : {0.0, -1.0, infinity, static_cast<double>(nan)}) {
        expect_throw<std::invalid_argument>([=] { (void)quantize_int8(1.0f, scale); });
        expect_throw<std::invalid_argument>([=] { (void)dequantize_int8(1, scale); });
    }
    expect_throw<std::invalid_argument>([=] { (void)quantize_int8(nan, 1.0); });
    expect_throw<std::invalid_argument>([] {
        const std::array invalid{std::numeric_limits<float>::infinity()};
        (void)int8_scale(invalid);
    });
    expect_throw<std::overflow_error>([] {
        (void)dequantize_int8(127, std::numeric_limits<double>::max());
    });
}

void exact_integer_products() {
    using inference::matmul_int8;
    const std::array<std::int8_t, 6> a{1, -2, 3, 4, 0, -1};
    const std::array<std::int8_t, 6> b{2, 3, -4, 5, 6, -7};
    check(matmul_int8(a, b, 2, 3, 2) == std::vector<std::int32_t>({28, -28, 2, 19}),
          "Incorrect hand-computed signed product");
    for (std::size_t m : {1u, 3u, 9u}) {
        for (std::size_t k : {1u, 7u, 33u, 257u}) {
            for (std::size_t n : {1u, 4u, 17u}) {
                std::vector<std::int8_t> lhs(m * k), rhs(k * n);
                for (std::size_t i = 0; i < lhs.size(); ++i) {
                    lhs[i] = static_cast<std::int8_t>(static_cast<int>((i * 29) % 256) - 128);
                }
                for (std::size_t i = 0; i < rhs.size(); ++i) {
                    rhs[i] = static_cast<std::int8_t>(127 - static_cast<int>((i * 11) % 256));
                }
                const auto actual = matmul_int8(lhs, rhs, m, k, n);
                check(actual.size() == m * n, "Incorrect integer result size");
                for (std::size_t col = 0; col < n; ++col) {
                    for (std::size_t row = 0; row < m; ++row) {
                        std::int64_t expected = 0;
                        for (std::size_t i = 0; i < k; ++i) {
                            expected += static_cast<std::int64_t>(lhs[row * k + i]) * rhs[i * n + col];
                        }
                        check(actual[row * n + col] == expected, "INT32 differs from independent INT64 dot");
                    }
                }
            }
        }
    }
    check(matmul_int8({}, {}, 2, 0, 3) == std::vector<std::int32_t>(6), "Zero-K product must be zero");
    check(matmul_int8({}, b, 0, 3, 2).empty() && matmul_int8(a, {}, 2, 3, 0).empty(),
          "Empty integer product must be empty");
    expect_throw<std::invalid_argument>([&] { (void)matmul_int8(a, b, 3, 3, 2); });
    expect_throw<std::length_error>([] {
        (void)matmul_int8({}, {}, std::numeric_limits<std::size_t>::max(), 0, 2);
    });
    constexpr std::size_t max_k = 131071;
    const std::vector<std::int8_t> boundary(max_k + 1, -128);
    const auto safe = std::span(boundary).first(max_k);
    check(matmul_int8(safe, safe, 1, max_k, 1).front() == 2147467264,
          "Largest safe positive dot product was incorrect");
    expect_throw<std::length_error>([&] { (void)matmul_int8(boundary, boundary, 1, max_k + 1, 1); });
}

Matrix matrix(std::size_t rows, std::size_t cols, std::initializer_list<float> values) {
    Matrix result(rows, cols);
    check(values.size() == rows * cols, "Invalid matrix fixture");
    std::copy(values.begin(), values.end(), result.data());
    return result;
}

void hand_model_and_workspace() {
    std::vector<DenseLayer> layers{
        {matrix(2, 2, {1, 1, -1, 1}), {0, 0}, Activation::relu},
        {matrix(2, 1, {2, -2}), {1}},
    };
    const QuantizedModel model(layers);
    layers[0].weights(0, 0) = 99.0f;
    layers[1].bias[0] = 99.0f;
    auto workspace = model.make_workspace(3);
    check(model.input_features() == 2 && model.output_features() == 1, "Incorrect model shape");
    const auto input = matrix(3, 2, {2, -2, 2, 2, -2, 2});
    Matrix output(3, 1), single_output(1, 1);
    auto* original_storage = output.data();
    for (int pass = 0; pass < 2; ++pass) {
        std::fill_n(output.data(), 3, 123.0f);
        model.forward_into(input, output, workspace);
        check(output(0, 0) == 9 && output(1, 0) == -7 && output(2, 0) == 1 &&
              output.data() == original_storage, "Incorrect hand-computed quantized model");
        model.forward_into(matrix(1, 2, {2, 2}), single_output, workspace);
        check(single_output(0, 0) == -7, "Workspace reuse changed the single-row result");
    }
}

double oracle_scale(const float* data, std::size_t count) {
    double maximum = 0;
    for (std::size_t i = 0; i < count; ++i) {
        maximum = std::max({maximum, static_cast<double>(data[i]), -static_cast<double>(data[i])});
    }
    return maximum > 0 ? maximum / 127.0 : 1.0;
}

int oracle_code(float value, double scale) {
    const auto magnitude = std::min(127.0, std::abs(static_cast<double>(value)) / scale);
    const auto whole = std::floor(magnitude);
    const auto code = static_cast<int>(whole) + (magnitude - whole >= 0.5);
    return value < 0.0f ? -code : code;
}

Matrix reference_model(const Matrix& input, const std::vector<DenseLayer>& layers) {
    Matrix current(input);
    for (const auto& layer : layers) {
        Matrix next(input.rows(), layer.weights.cols());
        const auto input_scale = oracle_scale(current.data(), current.rows() * current.cols());
        const auto weight_scale = oracle_scale(layer.weights.data(), layer.weights.rows() * layer.weights.cols());
        for (std::size_t out = 0; out < next.cols(); ++out) {
            for (std::size_t row = 0; row < next.rows(); ++row) {
                std::int64_t sum = 0;
                for (std::size_t k = 0; k < current.cols(); ++k) {
                    sum += static_cast<std::int64_t>(oracle_code(current(row, k), input_scale)) *
                           oracle_code(layer.weights(k, out), weight_scale);
                }
                const auto value = static_cast<double>(sum) * (input_scale * weight_scale) + layer.bias[out];
                next(row, out) = static_cast<float>(layer.activation == Activation::relu ? std::max(0.0, value) : value);
            }
        }
        current = std::move(next);
    }
    return current;
}

void benchmark_accuracy() {
    const auto layers = model_workload::make_layers();
    const QuantizedModel quantized(layers);
    const inference::SequentialModel fp32(layers);
    auto ws = quantized.make_workspace(32);
    auto fp32_ws = fp32.make_workspace(32);
    for (std::size_t batch : {1u, 7u, 32u}) {
        const auto input = model_workload::make_input(batch);
        Matrix actual(batch, quantized.output_features()), baseline(batch, fp32.output_features());
        quantized.forward_into(input, actual, ws);
        const auto expected = reference_model(input, layers);
        check(quantization_workload::error(expected, actual).max_absolute <= 1e-7,
              "Quantized model differs from independent INT64 model reference");
        fp32.forward_into(input, baseline, fp32_ws);
        const auto error = quantization_workload::error(baseline, actual);
        std::printf("batch=%zu max_absolute=%.9f rmse=%.9f\n", batch, error.max_absolute, error.rmse);
        check(error.max_absolute <= quantization_workload::max_absolute_target &&
              error.rmse <= quantization_workload::rmse_target, "Benchmark model exceeded the FP32 error target");
    }
}

void model_validation_and_retry() {
    expect_throw<std::invalid_argument>([] { (void)QuantizedModel({}); });
    const auto rejects = [](const std::vector<DenseLayer>& layers) {
        expect_throw<std::invalid_argument>([&] { (void)QuantizedModel(layers); });
    };
    rejects({{Matrix(2, 1), {}}});
    rejects({{Matrix(2, 1), {0}, static_cast<Activation>(-1)}});
    rejects({{Matrix(2, 1), {0}}, {Matrix(2, 1), {0}}});
    rejects({{Matrix(1, 1), {std::numeric_limits<float>::infinity()}}});
    rejects({{matrix(1, 1, {std::numeric_limits<float>::quiet_NaN()}), {0}}});
    const std::vector<DenseLayer> wide{{Matrix(131072, 1), {0}}};
    expect_throw<std::length_error>([&] { (void)QuantizedModel(wide); });

    const std::vector<DenseLayer> layers{{matrix(1, 2, {1, std::numeric_limits<float>::max()}), {0, 0}}};
    const QuantizedModel model(layers);
    auto ws = model.make_workspace(2);
    auto too_small = model.make_workspace(0);
    auto input = matrix(1, 1, {2});
    auto output = matrix(1, 2, {7, 8});
    auto bad_output = Matrix(2, 2);
    expect_throw<std::invalid_argument>([&] { model.forward_into(input, output, too_small); });
    expect_throw<std::invalid_argument>([&] { model.forward_into(input, bad_output, ws); });
    expect_throw<std::invalid_argument>([&] { model.forward_into(Matrix(1, 2), output, ws); });
    expect_throw<std::overflow_error>([&] { model.forward_into(input, output, ws); });
    input(0, 0) = std::numeric_limits<float>::infinity();
    expect_throw<std::invalid_argument>([&] { model.forward_into(input, output, ws); });
    check(output(0, 0) == 7 && output(0, 1) == 8, "A failing forward modified caller storage");
    input(0, 0) = 0;
    model.forward_into(input, output, ws);
    check(output(0, 0) == 0 && output(0, 1) == 0, "Workspace failed to recover after invalid input");
    expect_throw<std::length_error>([&] { (void)model.make_workspace(std::numeric_limits<std::size_t>::max()); });

    const std::vector<DenseLayer> zero_hidden{{Matrix(2, 0), {}}, {Matrix(0, 2), {-4, 3}, Activation::relu}};
    const QuantizedModel bias_only(zero_hidden);
    auto ws_zero = bias_only.make_workspace(1);
    bias_only.forward_into(Matrix(1, 2), output, ws_zero);
    check(output(0, 0) == 0 && output(0, 1) == 3, "Empty hidden layer lost bias or ReLU");
    expect_throw<std::invalid_argument>([&] { bias_only.forward_into(output, output, ws_zero); });
    Matrix empty(0, 2);
    bias_only.forward_into(Matrix(0, 2), empty, ws_zero);
    const std::vector<DenseLayer> no_outputs{{Matrix(0, 0), {}}};
    const QuantizedModel empty_model(no_outputs);
    const auto largest = std::numeric_limits<std::size_t>::max();
    auto empty_ws = empty_model.make_workspace(largest);
    Matrix empty_output(largest, 0);
    empty_model.forward_into(Matrix(largest, 0), empty_output, empty_ws);
    check(empty_output.rows() == largest && empty_output.cols() == 0, "Large empty output shape lost");
}

} // namespace

int main() {
    try {
        conversion_primitives();
        exact_integer_products();
        hand_model_and_workspace();
        benchmark_accuracy();
        model_validation_and_retry();
        std::puts("PASS: INT8 conversion, INT64 references, model error target and validation");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: %s\n", error.what());
        return 1;
    }
}
