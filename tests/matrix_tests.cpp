#include "inference/dense.hpp"
#include "inference/matrix.hpp"
#include "matmul_kernels.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <exception>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include <cmath>
#include <sstream>

using inference::Activation;
using inference::dense;
using inference::Matrix;

// Verify the public access contract at compile time.
static_assert(std::is_same_v<decltype(std::declval<Matrix&>()(0, 0)), float&>);
static_assert(std::is_same_v<decltype(std::declval<const Matrix&>()(0, 0)), const float&>);
static_assert(std::is_same_v<decltype(std::declval<Matrix&>().data()), float*>);
static_assert(std::is_same_v<decltype(std::declval<const Matrix&>().data()), const float*>);
static_assert(noexcept(std::declval<const Matrix&>().rows()));
static_assert(noexcept(std::declval<const Matrix&>().cols()));
static_assert(noexcept(std::declval<Matrix&>().data()));
static_assert(noexcept(std::declval<const Matrix&>().data()));
static_assert(!noexcept(std::declval<Matrix&>()(0, 0)));
static_assert(!noexcept(std::declval<const Matrix&>()(0, 0)));

namespace {

using Matmul = Matrix (*)(const Matrix&, const Matrix&);

// Unlike assert(), these checks remain active in Release builds.
void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}


bool nearly_equal(double actual, double expected, double atol, double rtol){
  if(!std::isfinite(actual) || !std::isfinite(expected)){
    return false;
  }
  return std::abs(actual - expected) <= atol + rtol * std::abs(expected);
}

void check_matrix_close(const Matrix& actual, const Matrix& expected, double atol, double rtol) {
    if (actual.rows() != expected.rows() || actual.cols() != expected.cols()) {
        std::ostringstream message;
        message << "Matrix dimensions do not match: actual_shape="
                << actual.rows() << 'x' << actual.cols()
                << ", expected_shape=" << expected.rows() << 'x' << expected.cols();
        throw std::runtime_error(message.str());
    }

    for (std::size_t row = 0; row < actual.rows(); ++row) {
        for (std::size_t col = 0; col < actual.cols(); ++col) {
            const double actual_value = actual(row, col);
            const double expected_value = expected(row, col);
            if (!nearly_equal(actual_value, expected_value, atol, rtol)) {
                std::ostringstream message;
                message.precision(17);
                message << "Matrix mismatch at (" << row << ", " << col
                        << "): actual_shape=" << actual.rows() << 'x' << actual.cols()
                        << ", expected_shape=" << expected.rows() << 'x' << expected.cols()
                        << ", actual=" << actual_value << ", expected=" << expected_value
                        << ", atol=" << atol << ", rtol=" << rtol;
                if (std::isfinite(actual_value) && std::isfinite(expected_value)) {
                    message << ", absolute_error=" << std::abs(actual_value - expected_value)
                            << ", allowed_error=" << atol + rtol * std::abs(expected_value);
                } else {
                    // Numerical error is not meaningful for unexpected NaN/infinity.
                    message << ", nonfinite value rejected"
                            << ", absolute_error=not applicable, allowed_error=not applicable";
                }
                throw std::runtime_error(message.str());
            }
        }
    }
}

template <typename Exception, typename Function>
void expect_throw(Function function, const char* message) {
    try {
        function();
    } catch (const Exception&) {
        return;
    }
    throw std::runtime_error(message);
}

void matrix_comparison() {
    Matrix expected(2, 3);
    expected(0, 0) = 100.0f;
    expected(1, 2) = -2.0f;

    Matrix actual = expected;

    // Identical matrices must pass.
    check_matrix_close(actual, expected, 1e-5, 1e-5);

    // Small differences within tolerance must pass.
    actual(0, 0) += 0.0005f;  // Relative tolerance
    actual(0, 1) = 0.000001f; // Absolute tolerance near zero
    check_matrix_close(actual, expected, 1e-5, 1e-5);

    // A mismatch at the last element must be detected.
    actual = expected;
    actual(1, 2) = -3.0f;
    expect_throw<std::runtime_error>(
        [&] { check_matrix_close(actual, expected, 1e-5, 1e-5); },
        "Comparison accepted an incorrect element");

    // Different dimensions must be rejected before indexing.
    const Matrix wrong_shape(3, 2);
    expect_throw<std::runtime_error>(
        [&] { check_matrix_close(wrong_shape, expected, 1e-5, 1e-5); },
        "Comparison accepted different dimensions");

}

void comparison_tolerances() {
    check(nearly_equal(-2.0, -2.0, 0.0, 0.0), "Exact finite equality failed");
    // Binary fractions make the inclusive boundary checks exactly representable.
    check(nearly_equal(0.125, 0.0, 0.125, 0.0), "Absolute tolerance boundary failed");
    check(!nearly_equal(0.25, 0.0, 0.125, 0.0), "Absolute tolerance accepted excessive error");
    check(nearly_equal(9.0, 8.0, 0.0, 0.125), "Relative tolerance boundary failed");
    check(!nearly_equal(9.25, 8.0, 0.0, 0.125), "Relative tolerance accepted excessive error");
    check(nearly_equal(-9.0, -8.0, 0.0, 0.125), "Relative tolerance failed for negative values");
    check(nearly_equal(9.25, 8.0, 0.25, 0.125), "Combined tolerance boundary failed");
    check(!nearly_equal(9.5, 8.0, 0.25, 0.125), "Combined tolerance accepted excessive error");
}

void matrix_comparison_nonfinite() {
    const Matrix finite(2, 3);
    for (const float value : {std::numeric_limits<float>::quiet_NaN(),
                             std::numeric_limits<float>::infinity(),
                             -std::numeric_limits<float>::infinity()}) {
        Matrix nonfinite = finite;
        nonfinite(1, 2) = value;
        expect_throw<std::runtime_error>(
            [&] { check_matrix_close(nonfinite, finite, 1e-5, 1e-5); },
            "Comparison accepted nonfinite actual value");
        expect_throw<std::runtime_error>(
            [&] { check_matrix_close(finite, nonfinite, 1e-5, 1e-5); },
            "Comparison accepted nonfinite expected value");
        // Even matching infinities must fail the finite-only comparison contract.
        expect_throw<std::runtime_error>(
            [&] { check_matrix_close(nonfinite, nonfinite, 1e-5, 1e-5); },
            "Comparison accepted matching nonfinite values");
    }
}

void matrix_comparison_diagnostics() {
    const auto failure_message = [](const Matrix& actual, const Matrix& expected) {
        try {
            check_matrix_close(actual, expected, 0.125, 0.25);
        } catch (const std::runtime_error& error) {
            return std::string(error.what());
        }
        throw std::runtime_error("Expected comparison failure for diagnostic check");
    };

    const std::string shape_message = failure_message(Matrix(3, 2), Matrix(2, 3));
    check(shape_message.find("actual_shape=3x2") != std::string::npos,
          "Shape diagnostic omitted actual dimensions");
    check(shape_message.find("expected_shape=2x3") != std::string::npos,
          "Shape diagnostic omitted expected dimensions");

    Matrix expected(2, 3);
    expected(1, 2) = -2.0f;
    Matrix actual = expected;
    actual(1, 2) = -3.0f;
    const std::string value_message = failure_message(actual, expected);
    for (const char* detail : {"(1, 2)", "actual_shape=2x3", "expected_shape=2x3",
                               "actual=-3", "expected=-2", "atol=0.125", "rtol=0.25",
                               "absolute_error=1", "allowed_error=0.625"}) {
        check(value_message.find(detail) != std::string::npos,
              "Value diagnostic omitted comparison context or numerical error");
    }

    actual(1, 2) = std::numeric_limits<float>::infinity();
    const std::string nonfinite_message = failure_message(actual, expected);
    check(nonfinite_message.find("nonfinite value rejected") != std::string::npos,
          "Nonfinite diagnostic did not explain rejection");
}

void construction() {
    for (const auto& [rows, cols] : {
             std::pair<std::size_t, std::size_t>{2, 3}, {3, 2}, {1, 1}, {1, 7}, {7, 1}}) {
        const Matrix matrix(rows, cols);
        check(matrix.rows() == rows && matrix.cols() == cols, "Incorrect dimensions");
        check(matrix.data() != nullptr, "Nonempty matrix has no storage");
        for (std::size_t row = 0; row < rows; ++row) {
            for (std::size_t col = 0; col < cols; ++col) {
                check(matrix(row, col) == 0.0f, "Elements must start at zero");
            }
        }
    }
}

void row_major_storage() {
    Matrix matrix(2, 3);
    matrix(0, 0) = 1.0f;
    matrix(0, 1) = -2.0f;
    matrix(0, 2) = 3.5f;
    matrix(1, 0) = 4.0f;
    matrix(1, 1) = 5.0f;
    matrix(1, 2) = -6.0f;
    const float expected[] = {1.0f, -2.0f, 3.5f, 4.0f, 5.0f, -6.0f};
    const Matrix& view = matrix;
    for (std::size_t i = 0; i < 6; ++i) {
        check(view.data()[i] == expected[i], "Incorrect row-major layout");
    }
    check(&matrix(1, 0) == matrix.data() + 3, "Mutable indexing must return stored element");
    check(&view(1, 2) == view.data() + 5, "Const indexing must return stored element");
    matrix.data()[4] = 9.0f;
    check(view(1, 1) == 9.0f, "Data pointer writes must affect indexed reads");
}

void bounds() {
    Matrix matrix(2, 3);
    const Matrix& view = matrix;
    const auto largest = std::numeric_limits<std::size_t>::max();
    for (const auto& [row, col] : {
             std::pair<std::size_t, std::size_t>{2, 0}, {0, 3}, {2, 3},
             {largest, 0}, {0, largest}}) {
        // (0, 3) would still fall inside the allocation if only the flat offset were checked.
        expect_throw<std::out_of_range>([&] { (void)matrix(row, col); },
                                        "Mutable indexing accepted invalid coordinates");
        expect_throw<std::out_of_range>([&] { (void)view(row, col); },
                                        "Const indexing accepted invalid coordinates");
    }
}

void empty_shapes() {
    const auto largest = std::numeric_limits<std::size_t>::max();
    for (const auto& [rows, cols] : {
             std::pair<std::size_t, std::size_t>{0, 0}, {0, 3}, {2, 0},
             {0, largest}, {largest, 0}}) {
        Matrix matrix(rows, cols);
        const Matrix& view = matrix;
        check(matrix.rows() == rows && matrix.cols() == cols, "Empty shape was not preserved");
        expect_throw<std::out_of_range>([&] { (void)matrix(0, 0); },
                                        "Empty matrix allowed mutable element access");
        expect_throw<std::out_of_range>([&] { (void)view(0, 0); },
                                        "Empty matrix allowed const element access");
        // An empty vector's data() need not be null; never dereference it here.
    }
}

void oversized_shapes() {
    const auto largest = std::numeric_limits<std::size_t>::max();
    expect_throw<std::length_error>([&] { Matrix matrix(largest, 2); },
                                   "Overflowing element count was not rejected");
    expect_throw<std::length_error>([&] { Matrix matrix(2, largest); },
                                   "Overflow check must handle either dimension");
    const auto max_elements = std::vector<float>{}.max_size();
    if (max_elements < largest) {
        expect_throw<std::length_error>([&] { Matrix matrix(max_elements + 1, 1); },
                                       "Vector capacity limit was not enforced");
    }
}

void copy_construction() {
    Matrix source(2, 3);
    source(1, 2) = 7.0f;
    Matrix copy(source);
    check(copy.rows() == 2 && copy.cols() == 3, "Copy constructor lost shape");
    check(copy(1, 2) == 7.0f, "Copy constructor lost values");
    check(copy.data() != source.data(), "Copy shares owned storage");
    copy(1, 2) = 8.0f;
    check(source(1, 2) == 7.0f, "Changing a copy changed its source");
}

void copy_assignment() {
    Matrix source(2, 3);
    source(1, 2) = -4.0f;
    Matrix destination(1, 1);
    destination = source;
    check(destination.rows() == 2 && destination.cols() == 3, "Copy assignment lost shape");
    check(destination(1, 2) == -4.0f, "Copy assignment lost values");
    source(1, 2) = 11.0f;
    check(destination(1, 2) == -4.0f, "Copy assignment shares storage");
    const Matrix& same = destination;
    destination = same;
    check(destination(1, 2) == -4.0f, "Self-copy assignment lost values");
    destination = Matrix(0, 0);
    check(destination.rows() == 0 && destination.cols() == 0, "Empty assignment lost shape");
}

void copy_outlives_source() {
    Matrix destination(0, 0);
    {
        Matrix source(2, 3);
        source(1, 2) = 12.0f;
        destination = source;
    }
    check(destination(1, 2) == 12.0f, "Copy did not retain owned storage");
}

void check_moved_from(Matrix& matrix) {
    // Intended contract discussed for this class: moving resets the source to 0 x 0.
    // Check dimensions first so a broken implementation is never indexed unsafely.
    check(matrix.rows() == 0 && matrix.cols() == 0, "Moved-from matrix must have shape 0 x 0");
    expect_throw<std::out_of_range>([&] { (void)matrix(0, 0); },
                                    "Moved-from matrix allowed element access");
    matrix = Matrix(1, 1);
    matrix(0, 0) = 3.0f;
    check(matrix(0, 0) == 3.0f, "Moved-from matrix cannot be reassigned");
}

void move_construction() {
    Matrix source(2, 3);
    source(1, 2) = 6.0f;
    Matrix destination(std::move(source));
    check(destination.rows() == 2 && destination.cols() == 3, "Move constructor lost shape");
    check(destination(1, 2) == 6.0f, "Move constructor lost values");
    check_moved_from(source);
}

void move_assignment() {
    Matrix source(2, 3);
    source(1, 2) = 6.0f;
    Matrix destination(4, 1);
    destination = std::move(source);
    check(destination.rows() == 2 && destination.cols() == 3, "Move assignment lost shape");
    check(destination(1, 2) == 6.0f, "Move assignment lost values");
    check_moved_from(source);
}

void matmul_square(Matmul multiply) {
  Matrix a(2, 2);
  Matrix b(2, 2);

  const float a_values[] = {1, 2, 3, 4};
  const float b_values[] = {5, 6 ,7 , 8};
  const float expected[] = {19, 22, 43, 50};

  for(std::size_t i = 0; i < 4; ++i){
    a.data()[i] = a_values[i];
    b.data()[i] = b_values[i];
  }
  const Matrix result = multiply(a, b);

  check(result.rows() == 2 && result.cols() == 2,
      "Square multiplication returned the wrong shape");

  for (std::size_t i = 0; i < 4; ++i){
    check(result.data()[i] == expected[i],
        "Square multiplication returned an incorrect value");
    check(a.data()[i] == a_values[i] && b.data()[i] == b_values[i],
        "Multiplication changed the input values");
  }
}

void matmul_rectangular(Matmul multiply) {

    Matrix a(2, 3);
    Matrix b(3, 2);

    const float a_values[] = {1, 2, 3, 4, 5, 6};
    const float b_values[] = {7, 8, 9, 10, 11, 12};
    const float expected[] = {58, 64, 139, 154};

    for (std::size_t i = 0; i < 6; ++i) {
        a.data()[i] = a_values[i];
        b.data()[i] = b_values[i];
    }

    const Matrix result = multiply(a, b);

    check(result.rows() == 2 && result.cols() == 2,
          "Rectangular multiplication returned the wrong shape");

    for (std::size_t i = 0; i < 4; ++i) {
        check(result.data()[i] == expected[i],
              "Rectangular multiplication returned an incorrect value");
    }

    for (std::size_t i = 0; i < 6; ++i) {
        check(a.data()[i] == a_values[i] &&
              b.data()[i] == b_values[i],
              "Multiplication changed its inputs");
    }
}

void matmul_incompatible_shapes(Matmul multiply) {
  const Matrix a(2, 3);
  const Matrix b(2, 3);
  expect_throw<std::invalid_argument>(
      [&] {
          (void)multiply(a,b);
      },
        "Multiplication accepted incompatible shapes");
}

void matmul_zero_inner_dimension(Matmul multiply) {
  const Matrix a(2, 0);
  const Matrix b(0, 3);

  const Matrix result = multiply(a, b);

  check(result.rows() == 2 && result.cols() == 3,
          "Zero-inner-dimension multiplication returned the wrong shape");

  for (std::size_t row = 0; row < result.rows(); ++row) {
      for (std::size_t col = 0; col < result.cols(); ++col) {
          check(result(row, col) == 0.0f,
          "Zero-inner-dimension multiplication must produce zeros");
        }
    }
}

Matrix matrix_from_values(std::size_t rows, std::size_t cols,
                          std::initializer_list<float> values) {
    Matrix result(rows, cols);
    check(values.size() == rows * cols, "Incorrect number of test fixture values");
    if (values.size() != 0) {
        std::copy(values.begin(), values.end(), result.data());
    }
    return result;
}

void check_product(Matmul multiply, const Matrix& a, const Matrix& b, const Matrix& expected) {
    const Matrix original_a = a;
    const Matrix original_b = b;
    const Matrix actual = multiply(a, b);
    check_matrix_close(actual, expected, 1e-5, 1e-5);
    // Inputs must be preserved exactly, even when output comparisons use tolerance.
    check_matrix_close(a, original_a, 0.0, 0.0);
    check_matrix_close(b, original_b, 0.0, 0.0);
}

void matmul_rectangular_output(Matmul multiply) {
    const Matrix a = matrix_from_values(2, 3, {1, 2, 3, 4, 5, 6});
    const Matrix b = matrix_from_values(3, 5, {
         1,  2,  3,  4,  5,
         6,  7,  8,  9, 10,
        11, 12, 13, 14, 15
    });
    const Matrix expected = matrix_from_values(2, 5, {
         46,  52,  58,  64,  70,
        100, 115, 130, 145, 160
    });
    check_product(multiply, a, b, expected);
}

void matmul_scalar(Matmul multiply) {
    check_product(multiply, matrix_from_values(1, 1, {-2.5f}),
                  matrix_from_values(1, 1, {4.0f}),
                  matrix_from_values(1, 1, {-10.0f}));
}

void matmul_dot_product(Matmul multiply) {
    // 1 * 4 + (-2) * 5 + 3 * (-6) = -24.
    check_product(multiply, matrix_from_values(1, 3, {1, -2, 3}),
                  matrix_from_values(3, 1, {4, 5, -6}),
                  matrix_from_values(1, 1, {-24}));
}

void matmul_outer_product(Matmul multiply) {
    check_product(multiply, matrix_from_values(3, 1, {2, -1, 0.5f}),
                  matrix_from_values(1, 5, {3, 0, -2, 4, 1}),
                  matrix_from_values(3, 5, {
                       6, 0, -4,  8,  2,
                      -3, 0,  2, -4, -1,
                    1.5f, 0, -1,  2, 0.5f
                  }));
}

void matmul_mixed_signs_and_fractions(Matmul multiply) {
    check_product(multiply, matrix_from_values(2, 3, {1, -2, 0.5f, 0, 3, -1}),
                  matrix_from_values(3, 5, {
                       2,  0, -1, 4,  1,
                       1, -2,  3, 0,  2,
                      -2,  4,  0, 1, -6
                  }),
                  matrix_from_values(2, 5, {
                      -1,   6, -7, 4.5f, -6,
                       5, -10,  9,   -1, 12
                  }));

    // Decimal fractions exercise rounding; these products cancel near zero.
    check_product(multiply, matrix_from_values(1, 3, {0.1f, 0.2f, -0.3f}),
                  matrix_from_values(3, 2, {1, 2, 1, -1, 1, 0}),
                  matrix_from_values(1, 2, {0, 0}));
}

void matmul_identity(Matmul multiply) {
    const Matrix a = matrix_from_values(2, 3, {1, -2, 0.5f, 0, 3, -1});
    const Matrix identity_2 = matrix_from_values(2, 2, {1, 0, 0, 1});
    const Matrix identity_3 = matrix_from_values(3, 3, {
        1, 0, 0,
        0, 1, 0,
        0, 0, 1
    });
    check_product(multiply, identity_2, a, a);
    check_product(multiply, a, identity_3, a);
}

void matmul_zero_operands(Matmul multiply) {
    const Matrix a = matrix_from_values(2, 3, {1, -2, 0.5f, 0, 3, -1});
    check_product(multiply, a, Matrix(3, 5), Matrix(2, 5));
    check_product(multiply, Matrix(4, 2), a, Matrix(4, 3));
}

void matmul_empty_outputs(Matmul multiply) {
    check_product(multiply, Matrix(0, 3), Matrix(3, 5), Matrix(0, 5));
    check_product(multiply, Matrix(2, 3), Matrix(3, 0), Matrix(2, 0));
    check_product(multiply, Matrix(0, 3), Matrix(3, 0), Matrix(0, 0));
    check_product(multiply, Matrix(0, 0), Matrix(0, 0), Matrix(0, 0));
}

void matmul_incompatible_empty_shapes(Matmul multiply) {
    struct Shapes { std::size_t a_rows, a_cols, b_rows, b_cols; };
    for (const auto& shape : {
             Shapes{0, 3, 2, 0}, Shapes{0, 3, 2, 5},
             Shapes{2, 3, 2, 0}, Shapes{2, 0, 1, 3}}) {
        const Matrix a(shape.a_rows, shape.a_cols);
        const Matrix b(shape.b_rows, shape.b_cols);
        expect_throw<std::invalid_argument>(
            [&] { (void)multiply(a, b); },
            "Multiplication accepted incompatible shapes with empty storage");
    }
}

void matmul_shared_input(Matmul multiply) {
    const Matrix a = matrix_from_values(2, 2, {1, 2, 3, 4});
    const Matrix expected = matrix_from_values(2, 2, {7, 10, 15, 22});
    check_product(multiply, a, a, expected);

    Matrix result = multiply(a, a);
    result(0, 0) = 99.0f;
    check(a(0, 0) == 1.0f, "Multiplication result shares input storage");
}

void matmul_deterministic_cases(Matmul multiply) {
    constexpr std::array<std::size_t, 8> dimensions = {0, 1, 2, 3, 5, 7, 13, 31};
    constexpr std::array<unsigned, 3> seeds = {17u, 12345u, 20260912u};
    for (const unsigned seed : seeds) {
        std::mt19937 random(seed);
        for (const std::size_t m : dimensions) {
            for (const std::size_t k : dimensions) {
                for (const std::size_t n : dimensions) {
                    try {
                        // Separate row/column fixtures avoid Matrix's indexing
                        // and the production kernel's row-col-k traversal.
                        std::vector<std::vector<float>> a_rows(m, std::vector<float>(k));
                        std::vector<std::vector<float>> b_cols(n, std::vector<float>(k));
                        Matrix a(m, k);
                        Matrix b(k, n);
                        // Explicit mapping keeps fixtures reproducible across
                        // standard libraries (no uniform_real_distribution).
                        const auto next_value = [&] {
                            return static_cast<float>(static_cast<int>(random() % 2001) - 1000)
                                   / 1000.0f;
                        };
                        for (std::size_t row = 0; row < m; ++row) {
                            for (std::size_t inner = 0; inner < k; ++inner) {
                                a_rows[row][inner] = next_value();
                                a.data()[row * k + inner] = a_rows[row][inner];
                            }
                        }
                        for (std::size_t col = 0; col < n; ++col) {
                            for (std::size_t inner = 0; inner < k; ++inner) {
                                b_cols[col][inner] = next_value();
                                b.data()[inner * n + col] = b_cols[col][inner];
                            }
                        }

                        // Outer-product oracle: accumulate in double, then
                        // round once to the expected FP32 output matrix.
                        std::vector<std::vector<double>> sums(m, std::vector<double>(n, 0.0));
                        for (std::size_t inner = 0; inner < k; ++inner) {
                            for (std::size_t col = 0; col < n; ++col) {
                                for (std::size_t row = 0; row < m; ++row) {
                                    sums[row][col] += static_cast<double>(a_rows[row][inner])
                                                    * static_cast<double>(b_cols[col][inner]);
                                }
                            }
                        }
                        Matrix expected(m, n);
                        for (std::size_t row = 0; row < m; ++row) {
                            for (std::size_t col = 0; col < n; ++col) {
                                expected.data()[row * n + col] = static_cast<float>(sums[row][col]);
                            }
                        }
                        // The 1e-5 tolerances in check_product are for these
                        // bounded inputs in [-1, 1] and reductions of at most 31.
                        check_product(multiply, a, b, expected);
                    } catch (const std::exception& error) {
                        std::ostringstream message;
                        message << "seed=" << seed << ", M=" << m
                                << ", K=" << k << ", N=" << n << ": " << error.what();
                        throw std::runtime_error(message.str());
                    }
                }
            }
        }
    }
}

// Conservative forward-error bound for bounded, normal FP32 inputs and ordinary
// round-to-nearest arithmetic (no fast-math). At most 2*K roundings per dot
// product covers separate multiply/add as well as FMA. Double products of these
// FP32 fixtures are exact; account for double summation and for rounding in the
// computed sum of absolute products. Compare directly with double, without a
// final FP32 rounding of the oracle. This remains meaningful under cancellation.
double dot_error_bound(std::size_t k, double sum_abs) {
    const double steps = 2.0 * static_cast<double>(k);
    const auto gamma = [steps](double unit_roundoff) {
        const double product = steps * unit_roundoff;
        check(product < 1.0, "Reduction exceeds error-bound domain");
        return product / (1.0 - product);
    };
    const double float_gamma = gamma(std::numeric_limits<float>::epsilon() / 2.0);
    const double double_gamma = gamma(std::numeric_limits<double>::epsilon() / 2.0);
    return (float_gamma + double_gamma) * sum_abs / (1.0 - double_gamma);
}

void check_dot(double actual, double expected, double sum_abs, std::size_t k) {
    const double allowed = dot_error_bound(k, sum_abs);
    if (!nearly_equal(actual, expected, allowed, 0.0)) {
        std::ostringstream message;
        message.precision(17);
        message << "Dot product mismatch: actual=" << actual << ", expected=" << expected
                << ", absolute_error=" << std::abs(actual - expected)
                << ", allowed_error=" << allowed << ", sum_abs=" << sum_abs << ", K=" << k;
        throw std::runtime_error(message.str());
    }
}

void dot_error_bound_checks() {
    check_dot(0.0, 0.0, 0.0, 0);
    check(dot_error_bound(1024, 100.0) > dot_error_bound(256, 100.0),
          "Error bound must reflect reduction length");
    check(dot_error_bound(256, 200.0) > dot_error_bound(256, 100.0),
          "Error bound must reflect absolute product sum");
    const double bound = dot_error_bound(1024, 1024.0);
    check_dot(bound / 2.0, 0.0, 1024.0, 1024);
    expect_throw<std::runtime_error>(
        [&] { check_dot(bound * 2.0, 0.0, 1024.0, 1024); },
        "Error bound accepted excessive cancellation error");
    expect_throw<std::runtime_error>(
        [] { check_dot(0.001, 0.0, 0.0, 1024); },
        "Zero products accepted nonzero output");
    expect_throw<std::runtime_error>(
        [] { check_dot(std::numeric_limits<double>::quiet_NaN(), 0.0, 1.0, 256); },
        "Error bound accepted NaN");
}

struct Shape { std::size_t m, k, n; };

template <typename Multiply>
void check_oracle_shape(Multiply multiply, Shape shape) {
    const auto [m, k, n] = shape;
    // Two random fixtures, exact benchmark inputs, and cancellation-heavy
    // binary fractions. The latter sum to zero for even K and one residual
    // product for odd K, so relative-only tolerances would be inappropriate.
    for (unsigned pattern = 0; pattern < 4; ++pattern) {
        try {
            const unsigned seed = pattern == 0 ? 17u : 20260912u;
            std::mt19937 random(seed);
            const auto next_value = [&] {
                return static_cast<float>(static_cast<int>(random() % 2001) - 1000)
                       / 1000.0f;
            };
            std::vector<std::vector<float>> a_rows(m, std::vector<float>(k));
            std::vector<std::vector<float>> b_cols(n, std::vector<float>(k));
            Matrix a(m, k), b(k, n);
            for (std::size_t row = 0; row < m; ++row) {
                for (std::size_t inner = 0; inner < k; ++inner) {
                    float value = pattern < 2 ? next_value()
                        : pattern == 2 ? static_cast<float>(static_cast<int>((row * k + inner) % 17) - 8) / 8.0f
                        : static_cast<float>(row % 7 + 1) / 8.0f;
                    a_rows[row][inner] = value;
                    a.data()[row * k + inner] = value;
                }
            }
            for (std::size_t col = 0; col < n; ++col) {
                for (std::size_t inner = 0; inner < k; ++inner) {
                    float value = pattern < 2 ? next_value()
                        : pattern == 2 ? static_cast<float>(static_cast<int>((inner * n + col) % 13) - 6) / 6.0f
                        : (inner % 2 == 0 ? 1.0f : -1.0f) * static_cast<float>(col % 7 + 1) / 8.0f;
                    b_cols[col][inner] = value;
                    b.data()[inner * n + col] = value;
                }
            }
            const Matrix original_a = a, original_b = b;
            const Matrix actual = multiply(a, b);
            check(actual.rows() == m && actual.cols() == n, "Incorrect large-product shape");
            check_matrix_close(a, original_a, 0.0, 0.0);
            check_matrix_close(b, original_b, 0.0, 0.0);
            for (std::size_t col = 0; col < n; ++col) {
                for (std::size_t row = 0; row < m; ++row) {
                    double expected = 0.0, sum_abs = 0.0;
                    for (std::size_t inner = 0; inner < k; ++inner) {
                        const double product = static_cast<double>(a_rows[row][inner])
                                               * static_cast<double>(b_cols[col][inner]);
                        expected += product;
                        sum_abs += std::abs(product);
                    }
                    try {
                        check_dot(actual(row, col), expected, sum_abs, k);
                        if (pattern == 3) {
                            const double exact = k % 2 == 0 ? 0.0
                                : static_cast<double>(a_rows[row][0]) * b_cols[col][0];
                            check(actual(row, col) == exact,
                                  "Exactly representable cancellation fixture failed");
                        }
                    } catch (const std::exception& error) {
                        std::ostringstream message;
                        message << "element=(" << row << ',' << col << "): " << error.what();
                        throw std::runtime_error(message.str());
                    }
                }
            }
        } catch (const std::exception& error) {
            std::ostringstream message;
            message << "M=" << m << ", K=" << k << ", N=" << n
                    << ", pattern=" << pattern << ": " << error.what();
            throw std::runtime_error(message.str());
        }
    }
}

void matmul_large_reductions(Matmul multiply) {
    // Every baseline and memory-access benchmark shape plus longer reductions.
    // Keep the oracle independent of production indexing and traversal.
    for (const auto [m, k, n] : {
             Shape{1, 1, 1}, Shape{32, 32, 32}, Shape{128, 128, 128},
             Shape{512, 512, 512}, Shape{129, 257, 131}, Shape{256, 256, 256}, Shape{63, 65, 67}, Shape{1, 256, 256},
             Shape{256, 256, 1}, Shape{3, 255, 5}, Shape{5, 257, 3},
             Shape{1, 1024, 17}, Shape{17, 1024, 1}, Shape{3, 1025, 7},
             Shape{1, 64, 64}, Shape{64, 64, 1}, Shape{1, 128, 128}, Shape{128, 128, 1}, Shape{1, 255, 255}, Shape{255, 255, 1}, Shape{1, 257, 257}, Shape{257, 257, 1}, Shape{1, 512, 512}, Shape{512, 512, 1}, Shape{1, 1024, 1024}, Shape{1024, 1024, 1},
             Shape{32, 256, 1}, Shape{32, 256, 4}, Shape{32, 256, 16}, Shape{32, 256, 17}, Shape{32, 256, 64}, Shape{32, 256, 255}, Shape{32, 256, 256}, Shape{32, 256, 257}, Shape{32, 256, 512}, Shape{32, 256, 1024}}) {
        check_oracle_shape(multiply, {m, k, n});
    }
}

template <std::size_t BM, std::size_t BK, std::size_t BN>
Matrix blocked(const Matrix& a, const Matrix& b) {
    return inference::matmul_blocked(a, b, {BM, BK, BN});
}

void blocked_boundaries() {
    for (const auto tiles : {inference::MatmulTiles{8, 32, 64},
                             inference::MatmulTiles{16, 32, 64},
                             inference::MatmulTiles{16, 64, 64}}) {
        const auto multiply = [tiles](const Matrix& a, const Matrix& b) {
            return inference::matmul_blocked(a, b, tiles);
        };
        // Cross-product covers isolated and simultaneous boundary remainders.
        for (auto m : {tiles.bm - 1, tiles.bm, tiles.bm + 1, 2 * tiles.bm + 1}) {
            for (auto k : {tiles.bk - 1, tiles.bk, tiles.bk + 1, 2 * tiles.bk + 1}) {
                for (auto n : {tiles.bn - 1, tiles.bn, tiles.bn + 1, 2 * tiles.bn + 1}) {
                    try {
                        check_oracle_shape(multiply, {m, k, n});
                    } catch (const std::exception& error) {
                        std::ostringstream message;
                        message << "tiles=" << tiles.bm << ',' << tiles.bk << ',' << tiles.bn
                                << ": " << error.what();
                        throw std::runtime_error(message.str());
                    }
                }
            }
        }
    }
    const auto largest = std::numeric_limits<std::size_t>::max();
    for (const auto tiles : {inference::MatmulTiles{1, 1, 1},
                             inference::MatmulTiles{3, 5, 7},
                             inference::MatmulTiles{largest, largest, largest}}) {
        check_oracle_shape([tiles](const Matrix& a, const Matrix& b) {
            return inference::matmul_blocked(a, b, tiles);
        }, {7, 11, 13});
    }
}

void blocked_invalid_and_empty() {
    for (const auto tiles : {inference::MatmulTiles{0, 32, 64},
                             inference::MatmulTiles{8, 0, 64},
                             inference::MatmulTiles{8, 32, 0}}) {
        for (auto shape : {Shape{2, 3, 4}, Shape{0, 3, 4}, Shape{2, 0, 4}, Shape{2, 3, 0}}) {
            expect_throw<std::invalid_argument>([&] {
                (void)inference::matmul_blocked(Matrix(shape.m, shape.k),
                                              Matrix(shape.k, shape.n), tiles);
            }, "Zero tile size accepted");
        }
    }
    const auto largest = std::numeric_limits<std::size_t>::max();
    const auto result = inference::matmul_blocked(Matrix(largest, 0), Matrix(0, 0), {1, 1, 1});
    check(result.rows() == largest && result.cols() == 0, "Huge empty shape lost");
    expect_throw<std::length_error>([&] {
        (void)inference::matmul_blocked(Matrix(largest, 0), Matrix(0, 2), {1, 1, 1});
    }, "Oversized output accepted");
}

void neon_tile_and_lane_boundaries() {
    // Every right-edge remainder around a 16-column tile, including all lane tails.
    for (std::size_t m : {1, 3, 4, 5, 7, 8, 9}) {
        for (std::size_t k : {1, 4, 5, 33}) {
            for (std::size_t n = 1; n <= 33; ++n) {
                check_oracle_shape(inference::matmul_neon, {m, k, n});
            }
        }
    }
}

void contiguous_matmul_output_dimensions(Matmul multiply) {
    const auto largest = std::numeric_limits<std::size_t>::max();
    const auto result = multiply(Matrix(largest, 0), Matrix(0, 0));
    check(result.rows() == largest && result.cols() == 0, "Huge empty shape lost");
    expect_throw<std::length_error>([&] {
        (void)multiply(Matrix(largest, 0), Matrix(0, 2));
    }, "Oversized output accepted");
}

void contiguous_matmul_empty_and_oversized() {
    contiguous_matmul_output_dimensions(inference::matmul_neon);
    contiguous_matmul_output_dimensions(inference::detail::matmul_ikj_contiguous);
}

void dense_hand_computed() {
    const auto weights = matrix_from_values(2, 3, {2, -1, 0, 3, 2, -4});
    const std::array<float, 3> bias{-1, 3, 2};
    const auto single = matrix_from_values(1, 2, {1, 2});
    check_matrix_close(dense(single, weights, bias),
                       matrix_from_values(1, 3, {7, 6, -6}), 0, 0);
    check_matrix_close(dense(single, weights, bias, Activation::relu),
                       matrix_from_values(1, 3, {7, 6, 0}), 0, 0);

    const auto batch = matrix_from_values(3, 2, {1, 2, -1, 1, 0, -1});
    check_matrix_close(dense(batch, weights, bias),
                       matrix_from_values(3, 3, {7, 6, -6, 0, 6, -2, -4, 1, 6}), 0, 0);
    check_matrix_close(dense(batch, weights, bias, Activation::relu),
                       matrix_from_values(3, 3, {7, 6, 0, 0, 6, 0, 0, 1, 6}), 0, 0);
}

void dense_against_independent_reference() {
    constexpr std::array shapes{Shape{1, 1, 1}, Shape{1, 7, 5}, Shape{1, 127, 17},
                                Shape{2, 3, 7}, Shape{5, 17, 3}, Shape{8, 65, 9},
                                Shape{9, 127, 17}, Shape{4, 7, 1}};
    for (const unsigned seed : {17u, 20260912u}) {
        std::mt19937 random(seed);
        const auto next_value = [&] {
            return static_cast<float>(static_cast<int>(random() % 2001) - 1000) / 1000.0f;
        };
        for (const auto [batch, features, outputs] : shapes) {
            Matrix input(batch, features), weights(features, outputs);
            std::vector<std::vector<float>> input_rows(batch, std::vector<float>(features));
            std::vector<std::vector<float>> output_weights(outputs, std::vector<float>(features));
            std::vector<float> bias(outputs);
            for (std::size_t row = 0; row < batch; ++row) {
                for (std::size_t feature = 0; feature < features; ++feature) {
                    input(row, feature) = input_rows[row][feature] = next_value();
                }
            }
            for (std::size_t unit = 0; unit < outputs; ++unit) {
                bias[unit] = next_value();
                for (std::size_t feature = 0; feature < features; ++feature) {
                    weights(feature, unit) = output_weights[unit][feature] = next_value();
                }
            }
            const Matrix original_input = input, original_weights = weights;
            const auto original_bias = bias;
            for (const auto activation : {Activation::identity, Activation::relu}) {
                const auto actual = dense(input, weights, bias, activation);
                check(actual.rows() == batch && actual.cols() == outputs, "Incorrect dense shape");
                for (std::size_t row = 0; row < batch; ++row) {
                    for (std::size_t unit = 0; unit < outputs; ++unit) {
                        double expected = original_bias[unit];
                        double sum_abs = std::abs(expected);
                        for (std::size_t feature = 0; feature < features; ++feature) {
                            const double product = static_cast<double>(input_rows[row][feature])
                                                   * output_weights[unit][feature];
                            expected += product;
                            sum_abs += std::abs(product);
                        }
                        if (activation == Activation::relu) {
                            expected = std::max(0.0, expected);
                        }
                        try {
                            // The extra term covers FP32 bias addition. ReLU cannot increase the error.
                            check_dot(actual(row, unit), expected, sum_abs, features + 1);
                        } catch (const std::exception& error) {
                            std::ostringstream message;
                            message << "seed=" << seed << ", batch=" << batch
                                    << ", features=" << features << ", outputs=" << outputs
                                    << ", relu=" << (activation == Activation::relu)
                                    << ", element=(" << row << ',' << unit << "): " << error.what();
                            throw std::runtime_error(message.str());
                        }
                    }
                }
                check_matrix_close(input, original_input, 0, 0);
                check_matrix_close(weights, original_weights, 0, 0);
                check(bias == original_bias, "Dense modified bias");
            }
        }
    }
}

void dense_empty_shapes_and_validation() {
    const std::array<float, 3> bias{-2, 0, 4};
    const auto empty_batch = dense(Matrix(0, 2), Matrix(2, 3), bias);
    check(empty_batch.rows() == 0 && empty_batch.cols() == 3, "Empty batch shape lost");
    const auto no_outputs = dense(Matrix(2, 3), Matrix(3, 0), {}, Activation::relu);
    check(no_outputs.rows() == 2 && no_outputs.cols() == 0, "Zero output shape lost");
    check_matrix_close(dense(Matrix(2, 0), Matrix(0, 3), bias),
                       matrix_from_values(2, 3, {-2, 0, 4, -2, 0, 4}), 0, 0);
    check_matrix_close(dense(Matrix(2, 0), Matrix(0, 3), bias, Activation::relu),
                       matrix_from_values(2, 3, {0, 0, 4, 0, 0, 4}), 0, 0);

    for (std::size_t batch : {0, 1}) {
        expect_throw<std::invalid_argument>([&] {
            (void)dense(Matrix(batch, 2), Matrix(1, 3), bias);
        }, "Dense accepted incompatible input features");
        expect_throw<std::invalid_argument>([&] {
            (void)dense(Matrix(batch, 2), Matrix(2, 4), bias);
        }, "Dense accepted too few bias values");
        expect_throw<std::invalid_argument>([&] {
            (void)dense(Matrix(batch, 2), Matrix(2, 2), bias);
        }, "Dense accepted too many bias values");
        expect_throw<std::invalid_argument>([&] {
            (void)dense(Matrix(batch, 2), Matrix(2, 3), bias, static_cast<Activation>(-1));
        }, "Dense accepted an invalid activation");
    }
    const auto largest = std::numeric_limits<std::size_t>::max();
    const auto huge_empty = dense(Matrix(largest, 0), Matrix(0, 0), {});
    check(huge_empty.rows() == largest && huge_empty.cols() == 0, "Huge empty shape lost");
    expect_throw<std::length_error>([&] {
        (void)dense(Matrix(largest, 0), Matrix(0, 3), bias);
    }, "Dense accepted an oversized output");
}

void dense_shared_operands_and_output_ownership() {
    const auto shared = matrix_from_values(2, 2, {1, 2, 3, 4});
    const std::span<const float> bias(shared.data(), shared.cols());
    const auto expected = matrix_from_values(2, 2, {8, 12, 16, 24});
    auto first = dense(shared, shared, bias);
    check_matrix_close(first, expected, 0, 0);
    const auto second = dense(shared, shared, bias);
    first(0, 0) = 99;
    check_matrix_close(shared, matrix_from_values(2, 2, {1, 2, 3, 4}), 0, 0);
    check_matrix_close(second, expected, 0, 0);
}

void dense_relu_special_values() {
    const auto inf = std::numeric_limits<float>::infinity();
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    const std::array<float, 4> bias{-inf, inf, nan, -0.0f};
    const auto result = dense(Matrix(1, 0), Matrix(0, bias.size()), bias, Activation::relu);
    check(result(0, 0) == 0.0f && !std::signbit(result(0, 0)), "ReLU must clamp -infinity to +0");
    check(result(0, 1) == inf, "ReLU must preserve +infinity");
    check(std::isnan(result(0, 2)), "ReLU must propagate NaN");
    check(result(0, 3) == 0.0f && !std::signbit(result(0, 3)), "ReLU must return +0 at zero");
}

} // namespace

int main() {
    struct Test {
        const char* name;
        void (*run)();
    };
    const Test tests[] = {
        {"blocked tile boundaries", blocked_boundaries},
        {"blocked invalid and empty", blocked_invalid_and_empty},
        {"NEON tile and lane boundaries", neon_tile_and_lane_boundaries},
        {"contiguous matmul empty and oversized output", contiguous_matmul_empty_and_oversized},
        {"dense hand-computed single row and batch", dense_hand_computed},
        {"dense 32 deterministic cases against double oracle", dense_against_independent_reference},
        {"dense empty shapes and validation", dense_empty_shapes_and_validation},
        {"dense shared operands and output ownership", dense_shared_operands_and_output_ownership},
        {"dense ReLU special values", dense_relu_special_values},
        {"long-reduction error bound", dot_error_bound_checks},
        {"construction and zero initialization", construction},
        {"row-major storage and const/mutable access", row_major_storage},
        {"bounds checking", bounds},
        {"empty shapes", empty_shapes},
        {"oversized shapes", oversized_shapes},
        {"copy construction", copy_construction},
        {"copy assignment", copy_assignment},
        {"copy outlives source", copy_outlives_source},
        {"move construction", move_construction},
        {"move assignment", move_assignment},
        {"matrix comparison helper", matrix_comparison},
        {"comparison absolute and relative tolerance boundaries", comparison_tolerances},
        {"matrix comparison rejects nonfinite values", matrix_comparison_nonfinite},
        {"matrix comparison failure diagnostics", matrix_comparison_diagnostics},
    };
    struct KernelTest {
        const char* name;
        void (*run)(Matmul);
    };
    const KernelTest kernel_tests[] = {
        {"matmul 144 benchmark and long-reduction oracle cases", matmul_large_reductions},
        {"matmul square", matmul_square},
        {"matmul rectangular", matmul_rectangular},
        {"matmul incompatible shapes", matmul_incompatible_shapes},
        {"matmul_zero_inner_dimension", matmul_zero_inner_dimension},
        {"matmul rectangular output", matmul_rectangular_output},
        {"matmul scalar", matmul_scalar},
        {"matmul dot product", matmul_dot_product},
        {"matmul outer product", matmul_outer_product},
        {"matmul mixed signs, fractions, and cancellation", matmul_mixed_signs_and_fractions},
        {"matmul left and right identity", matmul_identity},
        {"matmul zero operands", matmul_zero_operands},
        {"matmul empty outputs", matmul_empty_outputs},
        {"matmul incompatible empty shapes", matmul_incompatible_empty_shapes},
        {"matmul shared input and output ownership", matmul_shared_input},
        {"matmul 1536 deterministic cases against double oracle", matmul_deterministic_cases},
    };
    int failures = 0;
    for (const auto& test : tests) {
        try {
            test.run();
            std::cout << "PASS: " << test.name << '\n';
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "FAIL: " << test.name << ": " << error.what() << '\n';
        } catch (...) {
            ++failures;
            std::cerr << "FAIL: " << test.name << ": unknown exception\n";
        }
    }
    struct Implementation { const char* name; Matmul multiply; };
    for (const auto& implementation : {
             Implementation{"reference", inference::matmul_reference},
             Implementation{"ikj", inference::matmul_ikj},
             Implementation{"ikj_contiguous", inference::detail::matmul_ikj_contiguous},
             Implementation{"neon", inference::matmul_neon},
             Implementation{"blocked_8_32_64", blocked<8, 32, 64>},
             Implementation{"blocked_16_32_64", blocked<16, 32, 64>},
             Implementation{"blocked_16_64_64", blocked<16, 64, 64>}}) {
        for (const auto& test : kernel_tests) {
            try {
                test.run(implementation.multiply);
                std::cout << "PASS: " << implementation.name << ": " << test.name << '\n';
            } catch (const std::exception& error) {
                ++failures;
                std::cerr << "FAIL: " << implementation.name << ": " << test.name
                          << ": " << error.what() << '\n';
            } catch (...) {
                ++failures;
                std::cerr << "FAIL: " << implementation.name << ": " << test.name
                          << ": unknown exception\n";
            }
        }
    }
    std::cout << failures << " failed test(s)\n";
    return failures == 0 ? 0 : 1;
}
