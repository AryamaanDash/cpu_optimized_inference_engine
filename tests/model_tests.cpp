#include "inference/model.hpp"
#include "model_workload.hpp"

#include <algorithm>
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
using inference::SequentialModel;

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
    throw std::runtime_error("Expected model exception");
}

Matrix matrix(std::size_t rows, std::size_t cols, std::initializer_list<float> values) {
    Matrix result(rows, cols);
    check(values.size() == rows * cols, "Incorrect number of fixture values");
    std::copy(values.begin(), values.end(), result.data());
    return result;
}

SequentialModel hand_model() {
    return SequentialModel({
        {matrix(2, 3, {2, -1, 0, 3, 2, -4}), {-1, 3, 2}, Activation::relu},
        {matrix(3, 1, {1, -1, 2}), {1}},
        {matrix(1, 2, {2, -1}), {-3, 1}, Activation::relu},
        {matrix(2, 2, {1, 3, -2, 1}), {1, -1}},
    });
}

void hand_computed_and_reuse() {
    const auto model = hand_model();
    check(model.input_features() == 2 && model.output_features() == 2, "Incorrect model widths");
    auto workspace = model.make_workspace(3);
    const auto batch = matrix(3, 2, {1, 2, -1, 1, 0, -1});
    const auto single = matrix(1, 2, {-1, 1});
    Matrix output(3, 2), single_output(1, 2);
    const auto* storage = output.data();

    for (int pass = 0; pass < 2; ++pass) {
        std::fill_n(output.data(), 6, std::numeric_limits<float>::quiet_NaN());
        model.forward_into(batch, output, workspace);
        constexpr std::array expected{2.0f, 2.0f, -11.0f, 5.0f, 22.0f, 62.0f};
        check(std::equal(expected.begin(), expected.end(), output.data()), "Incorrect hand-computed batch");
        check(output.data() == storage, "Forward replaced caller output storage");
        model.forward_into(single, single_output, workspace);
        check(single_output(0, 0) == -11.0f && single_output(0, 1) == 5.0f,
              "Incorrect hand-computed single row");
    }
    check(batch(0, 0) == 1.0f && single(0, 0) == -1.0f, "Forward modified inputs");
}

void check_reference(const Matrix& input, const std::vector<DenseLayer>& layers,
                     const Matrix& actual) {
    for (std::size_t row = 0; row < input.rows(); ++row) {
        std::vector<double> current;
        for (std::size_t i = 0; i < input.cols(); ++i) {
            current.push_back(input(row, i));
        }
        for (const auto& layer : layers) {
            std::vector<double> next(layer.weights.cols());
            for (std::size_t j = 0; j < next.size(); ++j) {
                double value = layer.bias[j];
                for (std::size_t k = 0; k < current.size(); ++k) {
                    value += current[k] * static_cast<double>(layer.weights(k, j));
                }
                next[j] = layer.activation == Activation::relu ? std::max(0.0, value) : value;
            }
            current = std::move(next);
        }
        for (std::size_t j = 0; j < current.size(); ++j) {
            const double tolerance = 1e-5 + 1e-5 * std::abs(current[j]);
            check(std::abs(actual(row, j) - current[j]) <= tolerance,
                  "Model differs from independent double reference");
        }
    }
}

void benchmark_workload_matches_reference() {
    const auto layers = model_workload::make_layers();
    const SequentialModel model(layers);
    auto workspace = model.make_workspace(32);
    for (std::size_t batch : {1, 7, 32, 1}) {
        const auto input = model_workload::make_input(batch);
        Matrix output(batch, model.output_features());
        model.forward_into(input, output, workspace);
        check_reference(input, layers, output);
        const auto allocated = model_workload::allocate_each_layer(input, layers);
        check(std::equal(output.data(), output.data() + batch * output.cols(), allocated.data()),
              "Allocating and reused paths produced different outputs");
    }
}

void parameter_and_workspace_validation() {
    expect_throw<std::invalid_argument>([] { (void)SequentialModel({}); });
    expect_throw<std::invalid_argument>([] { (void)SequentialModel({{Matrix(2, 2), {0}}}); });
    expect_throw<std::invalid_argument>([] {
        (void)SequentialModel({{Matrix(2, 2), {0, 0}}, {Matrix(3, 1), {0}}});
    });
    expect_throw<std::invalid_argument>([] {
        (void)SequentialModel({{Matrix(2, 1), {0}, static_cast<Activation>(-1)}});
    });

    const auto model = hand_model();
    auto too_small = model.make_workspace(1);
    auto workspace = model.make_workspace(2);
    Matrix input(2, 2), output(2, 2), wrong_output(2, 1);
    output(0, 0) = 42;
    expect_throw<std::invalid_argument>([&] { model.forward_into(input, output, too_small); });
    check(output(0, 0) == 42, "Rejected call modified the output");
    expect_throw<std::invalid_argument>([&] { model.forward_into(Matrix(2, 1), output, workspace); });
    expect_throw<std::invalid_argument>([&] { model.forward_into(input, wrong_output, workspace); });
    expect_throw<std::invalid_argument>([&] { model.forward_into(input, input, workspace); });
    expect_throw<std::length_error>([&] {
        (void)model.make_workspace(std::numeric_limits<std::size_t>::max());
    });
    model.forward_into(input, output, workspace);
}

void empty_shapes_and_single_layer() {
    const auto model = hand_model();
    auto empty_workspace = model.make_workspace(0);
    Matrix empty(0, 2);
    model.forward_into(Matrix(0, 2), empty, empty_workspace);
    check(empty.rows() == 0 && empty.cols() == 2, "Empty batch shape lost");

    const SequentialModel zero_hidden({{Matrix(2, 0), {}}, {Matrix(0, 2), {-2, 5}, Activation::relu}});
    auto zero_workspace = zero_hidden.make_workspace(3);
    Matrix output(3, 2);
    zero_hidden.forward_into(Matrix(3, 2), output, zero_workspace);
    for (std::size_t row = 0; row < output.rows(); ++row) {
        check(output(row, 0) == 0 && output(row, 1) == 5, "Zero hidden width lost bias");
    }

    const SequentialModel single({{matrix(1, 1, {3}), {1}}});
    auto single_workspace = single.make_workspace(1);
    Matrix one(1, 1);
    single.forward_into(matrix(1, 1, {2}), one, single_workspace);
    check(one(0, 0) == 7, "Incorrect single-layer model output");

    const SequentialModel no_output({{Matrix(0, 2), {1, 2}}, {Matrix(2, 0), {}}});
    const auto largest = std::numeric_limits<std::size_t>::max();
    auto unused_workspace = no_output.make_workspace(largest);
    Matrix zero_width(largest, 0);
    no_output.forward_into(Matrix(largest, 0), zero_width, unused_workspace);
    check(zero_width.rows() == largest && zero_width.cols() == 0, "Empty output shape lost");
}

void model_parameter_ownership() {
    std::vector<DenseLayer> layers{{matrix(1, 1, {2}), {1}}};
    const SequentialModel original(layers);
    layers[0].weights(0, 0) = 100;
    layers[0].bias[0] = 100;
    auto model = hand_model();
    model = original;
    SequentialModel moved(std::move(model));
    auto workspace = moved.make_workspace(1);
    Matrix output(1, 1);
    moved.forward_into(matrix(1, 1, {3}), output, workspace);
    check(output(0, 0) == 7, "Model failed to own its parameters after copying and moving");
}

} // namespace

int main() {
    try {
        hand_computed_and_reuse();
        benchmark_workload_matches_reference();
        parameter_and_workspace_validation();
        empty_shapes_and_single_layer();
        model_parameter_ownership();
        std::puts("PASS: sequential model, reference, storage reuse and validation");
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: %s\n", error.what());
        return 1;
    }
}
