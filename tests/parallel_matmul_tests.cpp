#include "inference/matrix.hpp"
#include "matmul_kernels.hpp"
#include "parallel_workload.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <future>
#include <limits>
#include <stdexcept>

namespace {

using inference::Matrix;
using inference::matmul_neon;
using inference::matmul_parallel;
using inference::detail::parallel_worker_count;
using parallel_workload::Shape;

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
    throw std::runtime_error("Expected parallel matmul exception");
}

void check_equal(const Matrix& actual, const Matrix& expected) {
    check(actual.rows() == expected.rows() && actual.cols() == expected.cols(), "Incorrect shape");
    const auto count = actual.rows() * actual.cols();
    if (count != 0) {
        check(std::equal(actual.data(), actual.data() + count, expected.data()), "Matrix values differ");
    }
}

void independent_reference() {
    for (const auto shape : {
             Shape{1, 9, 16}, Shape{4, 8, 16}, Shape{5, 7, 17}, Shape{9, 17, 3},
             Shape{15, 3, 1}, Shape{31, 1, 19}, Shape{33, 65, 31}, Shape{129, 33, 17},
         }) {
        const auto [m, k, n] = shape;
        const auto [a, b] = parallel_workload::make_operands(shape);
        for (const auto limit : {1u, 2u, 4u, 8u, 11u}) {
            const auto result = matmul_parallel(a, b, limit);
            check(result.rows() == m && result.cols() == n, "Incorrect oracle shape");
            for (std::size_t j = 0; j < n; ++j) {
                for (std::size_t i = 0; i < m; ++i) {
                    double expected = 0;
                    for (std::size_t inner = 0; inner < k; ++inner) {
                        expected += static_cast<double>(a(i, inner)) * b(inner, j);
                    }
                    const double tolerance = 1e-5 + 1e-5 * std::abs(expected);
                    check(std::abs(result(i, j) - expected) <= tolerance,
                          "Parallel matmul differs from the independent double oracle");
                }
            }
        }
    }
}

void benchmark_shapes() {
    for (const auto shape : parallel_workload::shapes) {
        const auto [a, b] = parallel_workload::make_operands(shape);
        const auto expected = matmul_neon(a, b);
        for (const auto limit : parallel_workload::worker_limits) {
            check_equal(matmul_parallel(a, b, static_cast<std::size_t>(limit)), expected);
        }
    }
}

void concurrent_calls() {
    // Pass the same Matrix as both read-only operands across independent calls.
    const auto operands = parallel_workload::make_operands({65, 65, 65});
    const auto& a = operands.a;
    const Matrix original = a;
    const auto expected = matmul_neon(a, a);
    const auto run = [&](std::size_t limit) {
        for (int pass = 0; pass < 12; ++pass) {
            auto result = matmul_parallel(a, a, limit);
            check_equal(result, expected);
            result(0, 0) = 777.0f;
        }
    };
    auto first = std::async(std::launch::async, run, 2);
    auto second = std::async(std::launch::async, run, 4);
    run(3);
    first.get();
    second.get();
    check_equal(a, original);
}

void shapes_and_limits() {
    check(parallel_worker_count(1, 100) == 1 && parallel_worker_count(4, 100) == 1,
          "A single row group must run serially");
    check(parallel_worker_count(0, 100) == 0 && parallel_worker_count(5, 100) <= 2,
          "Worker count must fit the number of row groups");
    const auto largest = std::numeric_limits<std::size_t>::max();
    const auto [a, b] = parallel_workload::make_operands({5, 7, 3});
    check_equal(matmul_parallel(a, b, largest), matmul_neon(a, b));
    check_equal(matmul_parallel(Matrix(0, 5), Matrix(5, 7), 11), Matrix(0, 7));
    check_equal(matmul_parallel(Matrix(9, 5), Matrix(5, 0), 11), Matrix(9, 0));
    check_equal(matmul_parallel(Matrix(9, 0), Matrix(0, 7), 11), Matrix(9, 7));
    const auto empty = matmul_parallel(Matrix(largest, 0), Matrix(0, 0), 11);
    check(empty.rows() == largest && empty.cols() == 0, "Large empty shape lost");
    expect_throw<std::invalid_argument>([&] { (void)matmul_parallel(a, b, 0); });
    expect_throw<std::invalid_argument>([] { (void)matmul_parallel(Matrix(9, 5), Matrix(6, 0), 4); });
    expect_throw<std::invalid_argument>([] { (void)matmul_parallel(Matrix(9, 5), Matrix(6, 1), 4); });
    expect_throw<std::length_error>([&] {
        (void)matmul_parallel(Matrix(largest, 0), Matrix(0, 2), 4);
    });
}

} // namespace

int main() {
    try {
        independent_reference();
        benchmark_shapes();
        concurrent_calls();
        shapes_and_limits();
        std::printf("PASS: independent oracle, benchmark shapes, concurrent calls and validation (worker cap %zu)\n",
                    parallel_worker_count(65, 11));
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: %s\n", error.what());
        return 1;
    }
}
