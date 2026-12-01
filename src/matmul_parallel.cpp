#include "matmul_kernels.hpp"

#include <algorithm>
#include <stdexcept>
#include <thread>
#include <vector>

namespace inference {
namespace {

std::size_t row_groups(std::size_t rows) noexcept {
    return rows / detail::neon_tile_rows + (rows % detail::neon_tile_rows != 0);
}

} // namespace

std::size_t detail::parallel_worker_count(std::size_t rows, std::size_t max_workers) noexcept {
    const auto workers = std::min(row_groups(rows), max_workers);
    if (workers < 2) {
        return workers;
    }
    static const auto hardware_workers = std::max(1u, std::thread::hardware_concurrency());
    return std::min(workers, static_cast<std::size_t>(hardware_workers));
}

Matrix matmul_parallel(const Matrix& a, const Matrix& b, std::size_t max_workers) {
    if (max_workers == 0) {
        throw std::invalid_argument("Matrix multiplication needs at least one worker");
    }
    const auto rows = a.rows(), inner = a.cols(), cols = b.cols();
    if (inner != b.rows()) {
        throw std::invalid_argument("Columns of first matrix must match rows of second matrix");
    }

    Matrix result(rows, cols);
    if (rows == 0 || inner == 0 || cols == 0) {
        return result;
    }
    const auto* a_data = a.data();
    const auto* b_data = b.data();
    auto* output = result.data();
    const auto run = [=](std::size_t first, std::size_t last) noexcept {
        detail::accumulate_neon_rows(a_data + first * inner, b_data, output + first * cols,
                                     last - first, inner, cols);
    };
    const auto participants = detail::parallel_worker_count(rows, max_workers);
    if (participants == 1) {
        run(0, rows);
        return result;
    }
    const auto groups = row_groups(rows);
    const auto per_worker = groups / participants;
    const auto remainder = groups % participants;
    {
        // The caller gets the final band, including any partial four-row tile.
        // Automatic joins also keep result storage alive if worker creation fails.
        std::vector<std::jthread> workers;
        workers.reserve(participants - 1);
        std::size_t first = 0;
        for (std::size_t i = 0; i + 1 < participants; ++i) {
            const auto last = first + (per_worker + (i < remainder)) * detail::neon_tile_rows;
            workers.emplace_back(run, first, last);
            first = last;
        }
        run(first, rows);
    }
    return result;
}

} // namespace inference
