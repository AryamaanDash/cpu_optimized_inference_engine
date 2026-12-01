#include "inference/convolution.hpp"
#include "conv2d_workload.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

using inference::Conv2dOptions;
using inference::Conv2dOutput;
using inference::Matrix;
using inference::SpatialSize;
using Convolve = Conv2dOutput (*)(const Matrix&, const Matrix&, const Conv2dOptions&);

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
    throw std::runtime_error("Expected convolution exception");
}

Matrix matrix(std::size_t rows, std::size_t cols, std::initializer_list<float> values) {
    Matrix result(rows, cols);
    check(values.size() == rows * cols, "Incorrect number of fixture values");
    std::copy(values.begin(), values.end(), result.data());
    return result;
}

void check_shape(const Conv2dOutput& output, SpatialSize spatial, std::size_t channels) {
    check(output.spatial.height == spatial.height && output.spatial.width == spatial.width,
          "Incorrect spatial shape");
    check(output.values.rows() == spatial.height * spatial.width && output.values.cols() == channels,
          "Incorrect output matrix shape");
}

void check_exact(const Conv2dOutput& output, SpatialSize spatial, std::size_t channels,
                 std::initializer_list<float> expected) {
    check_shape(output, spatial, channels);
    check(expected.size() == output.values.rows() * channels, "Incorrect fixture shape");
    check(std::equal(expected.begin(), expected.end(), output.values.data()), "Incorrect exact result");
}

void hand_computed(Convolve convolve) {
    const auto input = matrix(6, 1, {1, 2, 3, 4, 5, 6});
    const auto kernel = matrix(4, 1, {1, 2, 3, 4});
    check_exact(convolve(input, kernel, {{2, 3}, {2, 2}}), {1, 2}, 1, {37, 47});
    check_exact(convolve(input, kernel, {{2, 3}, {2, 2}, {2, 2}, {1, 1}}),
                {2, 2}, 1, {4, 18, 8, 17});

    const auto multichannel = matrix(2, 2, {1, 2, -3, 4});
    const auto pointwise = matrix(2, 3, {2, 1, -1, 3, 0, 2});
    check_exact(convolve(multichannel, pointwise, {{1, 2}, {1, 1}}),
                {1, 2}, 3, {8, 1, 3, 6, -3, 11});

    const auto shared = matrix(2, 2, {1, 2, 3, 4});
    auto result = convolve(shared, shared, {{1, 2}, {1, 1}});
    check_exact(result, {1, 2}, 2, {7, 10, 15, 22});
    result.values(0, 0) = 99;
    check(shared(0, 0) == 1, "Output shares operand storage");
}

void check_against_oracle(Convolve convolve, const conv2d_workload::Case& shape) {
    const auto operands = conv2d_workload::make_operands(shape);
    const auto& options = shape.options;
    const auto actual = convolve(operands.input, operands.weights, options);
    // Signed coordinates are sufficient for the bounded fixture sizes below.
    const auto height = static_cast<int>(options.input.height);
    const auto width = static_cast<int>(options.input.width);
    const auto pad_y = static_cast<int>(options.padding.height);
    const auto pad_x = static_cast<int>(options.padding.width);
    const auto ky_count = static_cast<int>(options.kernel.height);
    const auto kx_count = static_cast<int>(options.kernel.width);
    const auto stride_y = static_cast<int>(options.stride.height);
    const auto stride_x = static_cast<int>(options.stride.width);

    // Enumerate valid window starts to derive output dimensions independently.
    std::vector<int> ys, xs;
    for (int y = -pad_y; y + ky_count <= height + pad_y; y += stride_y) {
        ys.push_back(y);
    }
    for (int x = -pad_x; x + kx_count <= width + pad_x; x += stride_x) {
        xs.push_back(x);
    }
    check_shape(actual, {ys.size(), xs.size()}, shape.output_channels);
    for (std::size_t out = 0; out < shape.output_channels; ++out) {
        std::size_t row = 0;
        for (int y : ys) {
            for (int x : xs) {
                double expected = 0;
                for (std::size_t in = 0; in < shape.input_channels; ++in) {
                    for (int ky = 0; ky < ky_count; ++ky) {
                        for (int kx = 0; kx < kx_count; ++kx) {
                            const int iy = y + ky, ix = x + kx;
                            if (iy >= 0 && iy < height && ix >= 0 && ix < width) {
                                const auto input_row = static_cast<std::size_t>(iy * width + ix);
                                const auto tap = static_cast<std::size_t>(ky * kx_count + kx);
                                const auto weight_row = tap * shape.input_channels + in;
                                expected += static_cast<double>(operands.input(input_row, in))
                                            * operands.weights(weight_row, out);
                            }
                        }
                    }
                }
                const double value = actual.values(row, out);
                const double tolerance = 1e-5 + 1e-5 * std::abs(expected);
                if (!(std::abs(value - expected) <= tolerance)) {
                    std::fprintf(stderr, "pixel=%zu channel=%zu actual=%.9g expected=%.9g\n",
                                 row, out, value, expected);
                    throw std::runtime_error("Convolution differs from the double oracle");
                }
                ++row;
            }
        }
    }
}

void independent_reference(Convolve convolve) {
    for (const auto& shape : conv2d_workload::cases) {
        check_against_oracle(convolve, shape);
    }
    using conv2d_workload::Case;
    for (const auto& shape : {
             Case{{{1, 1}, {2, 3}, {2, 2}, {2, 3}}, 3, 5},
             Case{{{7, 11}, {4, 2}, {3, 2}, {1, 0}}, 2, 17},
             Case{{{9, 4}, {5, 3}, {2, 3}, {0, 1}}, 5, 3},
             Case{{{3, 2}, {5, 1}}, 4, 2},
             Case{{{2, 3}, {1, 5}}, 2, 4},
             Case{{{1, 1}, {2, 2}}, 1, 2},
         }) {
        check_against_oracle(convolve, shape);
    }
}

void padding_with_nonfinite_weights(Convolve convolve) {
    const auto infinity = std::numeric_limits<float>::infinity();
    const auto input = matrix(1, 1, {2});
    const auto weights = matrix(1, 2, {infinity, -infinity});
    const auto output = convolve(input, weights, {{1, 1}, {1, 1}, {1, 1}, {1, 1}});
    check_shape(output, {3, 3}, 2);
    for (std::size_t row = 0; row < 9; ++row) {
        if (row == 4) {
            check(output.values(row, 0) == infinity && output.values(row, 1) == -infinity,
                  "Incorrect product with infinite weights");
        } else {
            check(std::isnan(output.values(row, 0)) && std::isnan(output.values(row, 1)),
                  "Zero padding must propagate zero times infinity as NaN");
        }
    }
}

void validation(Convolve convolve) {
    const Matrix pixel(1, 1), kernel(1, 1);
    for (const auto& options : {
             Conv2dOptions{{0, 1}, {1, 1}}, Conv2dOptions{{1, 1}, {1, 0}},
             Conv2dOptions{{1, 1}, {1, 1}, {0, 1}}, Conv2dOptions{{2, 1}, {1, 1}},
             Conv2dOptions{{1, 1}, {1, 2}},
         }) {
        expect_throw<std::invalid_argument>([&] { (void)convolve(pixel, kernel, options); });
    }
    expect_throw<std::invalid_argument>([&] { (void)convolve(Matrix(1, 0), kernel, {{1, 1}, {1, 1}}); });
    expect_throw<std::invalid_argument>([&] { (void)convolve(pixel, Matrix(1, 0), {{1, 1}, {1, 1}}); });

    const auto limit = std::numeric_limits<std::size_t>::max();
    for (const auto& options : {
             Conv2dOptions{{1, 1}, {1, 1}, {1, 1}, {limit / 2 + 1, 0}},
             Conv2dOptions{{limit, 2}, {1, 1}}, Conv2dOptions{{1, 1}, {limit, 2}},
             Conv2dOptions{{1, 1}, {1, 1}, {1, 1}, {limit / 2, limit / 2}},
         }) {
        expect_throw<std::length_error>([&] { (void)convolve(pixel, kernel, options); });
    }
    const auto matrix_limit = std::vector<float>{}.max_size();
    expect_throw<std::length_error>([&] {
        (void)convolve(pixel, Matrix(1, 8), {{1, 1}, {1, 1}, {1, 1}, {matrix_limit / 8 + 1, 0}});
    });
}

} // namespace

int main() {
    try {
        for (const auto convolve : {inference::conv2d_reference, inference::conv2d_im2col}) {
            hand_computed(convolve);
            independent_reference(convolve);
            padding_with_nonfinite_weights(convolve);
            validation(convolve);
        }
        expect_throw<std::length_error>([] {
            const auto limit = std::vector<float>{}.max_size();
            (void)inference::conv2d_im2col(Matrix(1, 1), Matrix(16, 1),
                                         {{1, 1}, {4, 4}, {1, 1}, {limit / 16 + 3, 2}});
        });
        std::puts("PASS: direct and im2col convolution, independent reference and geometry");
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: %s\n", error.what());
        return 1;
    }
}
