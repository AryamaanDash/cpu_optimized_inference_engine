#include "model_workload.hpp"

#include <benchmark/benchmark.h>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <new>
#include <utility>

namespace {

struct AllocationStats {
    std::size_t calls{};
    std::size_t bytes{};
};

thread_local AllocationStats* active_stats = nullptr;

class ObserveAllocations {
public:
    explicit ObserveAllocations(AllocationStats& stats) { active_stats = &stats; }
    ~ObserveAllocations() { active_stats = nullptr; }
    ObserveAllocations(const ObserveAllocations&) = delete;
    ObserveAllocations& operator=(const ObserveAllocations&) = delete;
};

} // namespace

// Float vectors request ordinary scalar allocations. Collect counts and bytes
// in a separate forward call before entering the timed loop.
void* operator new(std::size_t size) {
    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        if (active_stats) {
            ++active_stats->calls;
            active_stats->bytes += size;
        }
        return memory;
    }
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

#if defined(__cpp_sized_deallocation)
void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}
#endif

namespace {

void publish(benchmark::State& state, AllocationStats forward, AllocationStats setup,
             std::size_t peak_activation_bytes) {
    state.counters["Allocations"] = static_cast<double>(forward.calls);
    state.counters["AllocatedBytes"] = static_cast<double>(forward.bytes);
    state.counters["SetupAllocations"] = static_cast<double>(setup.calls);
    state.counters["SetupBytes"] = static_cast<double>(setup.bytes);
    state.counters["PeakActivationBytes"] = static_cast<double>(peak_activation_bytes);
}

void BM_ModelAllocateEachLayer(benchmark::State& state) {
    const auto batch = static_cast<std::size_t>(state.range(0));
    const auto layers = model_workload::make_layers();
    const auto input = model_workload::make_input(batch);
    AllocationStats forward;
    {
        const ObserveAllocations observe(forward);
        const auto output = model_workload::allocate_each_layer(input, layers);
        benchmark::DoNotOptimize(output.data());
        benchmark::ClobberMemory();
    }
    std::size_t peak_width = 0, previous_width = 0, total_width = 0;
    for (const auto& layer : layers) {
        const auto width = layer.weights.cols();
        peak_width = std::max(peak_width, previous_width + width);
        total_width += width;
        previous_width = width;
    }
    if (forward.calls != layers.size() || forward.bytes != batch * total_width * sizeof(float)) {
        state.SkipWithError("Unexpected per-layer allocation count or size");
        return;
    }
    for (auto _ : state) {
        const auto output = model_workload::allocate_each_layer(input, layers);
        benchmark::DoNotOptimize(output.data());
        benchmark::ClobberMemory();
    }
    publish(state, forward, {}, batch * peak_width * sizeof(float));
}

void BM_ModelReuseWorkspace(benchmark::State& state) {
    const auto batch = static_cast<std::size_t>(state.range(0));
    const inference::SequentialModel model(model_workload::make_layers());
    const auto input = model_workload::make_input(batch);
    using inference::Matrix;
    using inference::SequentialModel;
    struct Storage {
        SequentialModel::Workspace workspace;
        Matrix output;
    };
    AllocationStats setup;
    auto storage = [&] {
        const ObserveAllocations observe(setup);
        return Storage{model.make_workspace(batch), Matrix(batch, model.output_features())};
    }();
    AllocationStats forward;
    {
        const ObserveAllocations observe(forward);
        model.forward_into(input, storage.output, storage.workspace);
        benchmark::DoNotOptimize(storage.output.data());
        benchmark::ClobberMemory();
    }
    if (forward.calls != 0 || setup.calls != 3) {
        state.SkipWithError("Unexpected workspace or forward allocation count");
        return;
    }
    for (auto _ : state) {
        model.forward_into(input, storage.output, storage.workspace);
        benchmark::DoNotOptimize(storage.output.data());
        benchmark::ClobberMemory();
    }
    publish(state, forward, setup, setup.bytes);
}

BENCHMARK(BM_ModelAllocateEachLayer)->ArgName("batch")->Arg(1)->Arg(32)->Unit(benchmark::kMicrosecond);
BENCHMARK(BM_ModelReuseWorkspace)->ArgName("batch")->Arg(1)->Arg(32)->Unit(benchmark::kMicrosecond);

} // namespace
