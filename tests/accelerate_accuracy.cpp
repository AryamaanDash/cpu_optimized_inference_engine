#include "accelerate_workload.hpp"
#include "convolution_kernels.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

using inference::Matrix;

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

double rounding_factor(std::size_t k) {
    // At most 2*K roundings cover separate multiplication and addition. The
    // double term accounts for error in the oracle and its absolute sum.
    const double steps = 2.0 * static_cast<double>(k);
    const auto gamma = [steps](double unit) { return steps * unit / (1.0 - steps * unit); };
    const auto fp32 = gamma(std::numeric_limits<float>::epsilon() / 2.0);
    const auto fp64 = gamma(std::numeric_limits<double>::epsilon() / 2.0);
    return (fp32 + fp64) / (1.0 - fp64);
}

struct Error {
    double max_abs{};
    double squared_sum{};
    double max_bound_fraction{};

    void observe(float actual, double expected, double bound) {
        const double error = std::abs(static_cast<double>(actual) - expected);
        check(error <= bound, "FP32 output exceeded its independent double-reference error bound");
        max_abs = std::max(max_abs, error);
        squared_sum += error * error;
        if (bound > 0) {
            max_bound_fraction = std::max(max_bound_fraction, error / bound);
        }
    }
};

void report(const char* family, std::size_t case_id, std::size_t count, Error engine, Error blas) {
    const double size = static_cast<double>(count);
    std::printf("%s,%zu,%zu,%.12g,%.12g,%.12g,%.12g,%.12g,%.12g\n", family, case_id, count,
                engine.max_abs, blas.max_abs, std::sqrt(engine.squared_sum / size),
                std::sqrt(blas.squared_sum / size), engine.max_bound_fraction, blas.max_bound_fraction);
}

void check_matrix_shape(const Matrix& value, std::size_t rows, std::size_t cols) {
    check(value.rows() == rows && value.cols() == cols, "Unexpected output dimensions");
}

void matmul_accuracy(std::size_t case_id) {
    const auto shape = accelerate_workload::matmul_cases[case_id];
    const auto [m, k, n] = shape;
    const auto [a, b] = parallel_workload::make_operands(shape);
    const auto engine = accelerate_workload::matmul_engine(a, b);
    const auto blas = accelerate_workload::matmul_accelerate(a, b);
    check_matrix_shape(engine, m, n);
    check_matrix_shape(blas, m, n);

    // Transpose B only for the independent double oracle, outside all timing.
    std::vector<double> columns(n * k);
    for (std::size_t col = 0; col < n; ++col) {
        for (std::size_t inner = 0; inner < k; ++inner) {
            columns[col * k + inner] = b(inner, col);
        }
    }
    const auto factor = rounding_factor(k);
    const auto* lhs = a.data();
    const auto* reference = engine.data();
    const auto* comparison = blas.data();
    Error engine_error, blas_error;
    for (std::size_t row = 0; row < m; ++row) {
        for (std::size_t col = 0; col < n; ++col) {
            double expected = 0, sum_abs = 0;
            for (std::size_t inner = 0; inner < k; ++inner) {
                const auto product = lhs[row * k + inner] * columns[col * k + inner];
                expected += product;
                sum_abs += std::abs(product);
            }
            const double bound = factor * sum_abs;
            const auto index = row * n + col;
            engine_error.observe(reference[index], expected, bound);
            blas_error.observe(comparison[index], expected, bound);
        }
    }
    report("matmul", case_id, m * n, engine_error, blas_error);
}

void convolution_accuracy(std::size_t case_id) {
    const auto& shape = conv2d_workload::cases[case_id];
    const auto& options = shape.options;
    const auto [input, weights] = conv2d_workload::make_operands(shape);
    const auto engine = inference::conv2d_im2col(input, weights, options);
    const auto blas = inference::detail::conv2d_im2col_with(input, weights, options,
                                                          accelerate_workload::matmul_accelerate);
    // Enumerate signed window origins with independent input and tap indexing.
    const auto height = static_cast<int>(options.input.height);
    const auto width = static_cast<int>(options.input.width);
    const auto kh = static_cast<int>(options.kernel.height);
    const auto kw = static_cast<int>(options.kernel.width);
    const auto dy = static_cast<int>(options.stride.height);
    const auto dx = static_cast<int>(options.stride.width);
    const auto py = static_cast<int>(options.padding.height);
    const auto px = static_cast<int>(options.padding.width);
    std::vector<int> ys, xs;
    for (int y = -py; y + kh <= height + py; y += dy) {
        ys.push_back(y);
    }
    for (int x = -px; x + kw <= width + px; x += dx) {
        xs.push_back(x);
    }
    const auto pixels = ys.size() * xs.size();
    for (const auto* result : {&engine, &blas}) {
        check(result->spatial.height == ys.size() && result->spatial.width == xs.size(),
              "Unexpected convolution geometry");
        check_matrix_shape(result->values, pixels, shape.output_channels);
    }
    const double factor = rounding_factor(weights.rows());
    Error engine_error, blas_error;
    for (std::size_t out = 0; out < shape.output_channels; ++out) {
        std::size_t pixel = 0;
        for (int y : ys) {
            for (int x : xs) {
                double expected = 0, sum_abs = 0;
                for (std::size_t in = 0; in < shape.input_channels; ++in) {
                    for (int ky = 0; ky < kh; ++ky) {
                        for (int kx = 0; kx < kw; ++kx) {
                            const auto iy = y + ky, ix = x + kx;
                            if (iy >= 0 && iy < height && ix >= 0 && ix < width) {
                                const auto row = static_cast<std::size_t>(iy * width + ix);
                                const auto tap = static_cast<std::size_t>(ky * kw + kx);
                                const auto weight = tap * shape.input_channels + in;
                                const double product = static_cast<double>(input(row, in)) * weights(weight, out);
                                expected += product;
                                sum_abs += std::abs(product);
                            }
                        }
                    }
                }
                const auto bound = factor * sum_abs;
                engine_error.observe(engine.values(pixel, out), expected, bound);
                blas_error.observe(blas.values(pixel, out), expected, bound);
                ++pixel;
            }
        }
    }
    report("conv2d", case_id, pixels * shape.output_channels, engine_error, blas_error);
}

void adapter_contract() {
    using accelerate_workload::matmul_accelerate;
    check_matrix_shape(matmul_accelerate(Matrix(0, 3), Matrix(3, 2)), 0, 2);
    check_matrix_shape(matmul_accelerate(Matrix(2, 3), Matrix(3, 0)), 2, 0);
    const auto zero_k = matmul_accelerate(Matrix(2, 0), Matrix(0, 3));
    check_matrix_shape(zero_k, 2, 3);
    check(std::all_of(zero_k.data(), zero_k.data() + 6, [](float v) { return v == 0.0f; }),
          "A zero reduction must produce zero-filled output");
    bool rejected = false;
    try {
        (void)matmul_accelerate(Matrix(2, 3), Matrix(4, 2));
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "The Accelerate adapter accepted incompatible dimensions");
}

} // namespace

int main() {
    try {
        check(accelerate_workload::configure_single_thread(), "Could not verify one-thread Accelerate mode");
        adapter_contract();
        std::puts("family,case,output_count,engine_max_abs,accelerate_max_abs,engine_rmse,accelerate_rmse,"
                  "engine_max_bound_fraction,accelerate_max_bound_fraction");
        for (std::size_t i = 0; i < accelerate_workload::matmul_cases.size(); ++i) {
            matmul_accuracy(i);
        }
        for (std::size_t i = 0; i < conv2d_workload::cases.size(); ++i) {
            convolution_accuracy(i);
        }
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: %s\n", error.what());
        return 1;
    }
}
