cmake_minimum_required(VERSION 3.20)

project(INFERENCE_DEMO)

find_package(Threads REQUIRED)

add_library(inference src/matrix.cpp src/matmul_neon.cpp src/matmul_parallel.cpp
                      src/dense.cpp src/model.cpp src/convolution.cpp
                      src/quantization.cpp src/quantized_model.cpp)
target_include_directories(inference PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(inference PUBLIC cxx_std_20)
target_link_libraries(inference PRIVATE Threads::Threads)

add_executable(inference_demo src/main.cpp)
target_compile_features(inference_demo PRIVATE cxx_std_20)

enable_testing()
add_test(NAME smoke COMMAND inference_demo)

add_executable(matrix_tests tests/matrix_tests.cpp)
target_link_libraries(matrix_tests PRIVATE inference)
target_include_directories(matrix_tests PRIVATE src)
add_test(NAME matrix COMMAND matrix_tests)

add_executable(matrix_copy_assignment_tests tests/matrix_copy_assignment_tests.cpp)
target_link_libraries(matrix_copy_assignment_tests PRIVATE inference)
add_test(NAME matrix_copy_assignment COMMAND matrix_copy_assignment_tests)

add_executable(model_tests tests/model_tests.cpp)
target_include_directories(model_tests PRIVATE benchmarks)
target_link_libraries(model_tests PRIVATE inference)
add_test(NAME model COMMAND model_tests)

add_executable(convolution_tests tests/convolution_tests.cpp)
target_include_directories(convolution_tests PRIVATE benchmarks)
target_link_libraries(convolution_tests PRIVATE inference)
add_test(NAME convolution COMMAND convolution_tests)

add_executable(parallel_matmul_tests tests/parallel_matmul_tests.cpp)
target_include_directories(parallel_matmul_tests PRIVATE benchmarks src)
target_link_libraries(parallel_matmul_tests PRIVATE inference Threads::Threads)
add_test(NAME parallel_matmul COMMAND parallel_matmul_tests)

add_executable(quantization_tests tests/quantization_tests.cpp)
target_include_directories(quantization_tests PRIVATE benchmarks)
target_link_libraries(quantization_tests PRIVATE inference)
add_test(NAME quantization COMMAND quantization_tests)

option(INFERENCE_BUILD_BENCHMARKS "Build inference benchmarks" OFF)
option(INFERENCE_BUILD_ACCELERATE_COMPARISON "Build the comparison using macOS 15+ Accelerate" OFF)

if(INFERENCE_BUILD_ACCELERATE_COMPARISON AND
   (NOT INFERENCE_BUILD_BENCHMARKS OR NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin"))
  message(FATAL_ERROR "The Accelerate comparison requires macOS and INFERENCE_BUILD_BENCHMARKS=ON")
endif()

if(INFERENCE_BUILD_BENCHMARKS)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  add_test(NAME benchmark_results_validation
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/benchmark_results_tests.py)
  include(FetchContent)

  set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)

  FetchContent_Declare(
    googlebenchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG v1.9.4
    GIT_SHALLOW TRUE
  )

  FetchContent_MakeAvailable(googlebenchmark)

  add_executable(matmul_bench benchmarks/matmul_bench.cpp)
  target_include_directories(matmul_bench PRIVATE src)
  target_link_libraries(
    matmul_bench
    PRIVATE inference benchmark::benchmark_main
  )

  add_executable(model_bench benchmarks/model_bench.cpp)
  target_link_libraries(model_bench PRIVATE inference benchmark::benchmark_main)

  add_executable(conv2d_bench benchmarks/conv2d_bench.cpp)
  target_link_libraries(conv2d_bench PRIVATE inference benchmark::benchmark_main)

  add_executable(parallel_matmul_bench benchmarks/parallel_matmul_bench.cpp)
  target_include_directories(parallel_matmul_bench PRIVATE src)
  target_link_libraries(parallel_matmul_bench PRIVATE inference benchmark::benchmark_main)

  add_executable(quantization_bench benchmarks/quantization_bench.cpp)
  target_link_libraries(quantization_bench PRIVATE inference benchmark::benchmark_main)

  if(INFERENCE_BUILD_ACCELERATE_COMPARISON)
    find_library(ACCELERATE_FRAMEWORK Accelerate REQUIRED)
    add_library(accelerate_workload STATIC benchmarks/accelerate_workload.cpp)
    target_compile_definitions(accelerate_workload PRIVATE ACCELERATE_NEW_LAPACK)
    target_include_directories(accelerate_workload PUBLIC benchmarks)
    target_link_libraries(accelerate_workload PUBLIC inference PRIVATE "${ACCELERATE_FRAMEWORK}")

    add_executable(accelerate_bench benchmarks/accelerate_bench.cpp)
    target_include_directories(accelerate_bench PRIVATE src)
    target_link_libraries(accelerate_bench PRIVATE accelerate_workload benchmark::benchmark_main)

    add_executable(accelerate_accuracy tests/accelerate_accuracy.cpp)
    target_include_directories(accelerate_accuracy PRIVATE src)
    target_link_libraries(accelerate_accuracy PRIVATE accelerate_workload)
    add_test(NAME accelerate_accuracy COMMAND accelerate_accuracy)
  endif()
endif()
