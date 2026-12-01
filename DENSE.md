# Step 10 — Dense layers and activations

**Step 10 is complete.**

`inference::dense` applies a dense layer to a batch of row-major FP32 inputs.
Each input row is one example. Each weight column is one output unit.

| Operand | Shape |
|---|---|
| Input | `[batch, input_features]` |
| Weights | `[input_features, output_features]` |
| Bias | `[output_features]` |
| Result | `[batch, output_features]` |

```cpp
#include "inference/dense.hpp"
#include <array>

int main() {
    inference::Matrix input(1, 2);
    input(0, 0) = 1.0f;
    input(0, 1) = 2.0f;

    inference::Matrix weights(2, 2);
    weights(0, 0) = 2.0f;
    weights(0, 1) = -1.0f;
    weights(1, 0) = 3.0f;
    weights(1, 1) = -2.0f;

    const std::array<float, 2> bias{-1.0f, 2.0f};
    const auto output = inference::dense(input, weights, bias, inference::Activation::relu);
    // The affine result is [7, -3]. ReLU produces [7, 0].
    return output(0, 0) == 7.0f && output(0, 1) == 0.0f ? 0 : 1;
}
```

The default activation is identity, which returns the affine result. ReLU
clamps nonpositive affine values to positive zero and propagates NaN. The
same bias is added to every row before activation.

The caller owns the input, weights, and bias. Each call returns an owning
matrix. The dense layer accumulates each row with the contiguous `ikj` loop,
then applies bias and activation together to that row. Layout and bias are
validated before multiplication. An empty batch or zero output width
returns the corresponding empty shape. With zero input features, each
output row is the activated bias.

The test suite includes exact examples for batches of one and three and an
independent double-precision reference over 32 deterministic cases. It also
checks edge shapes, parameter validation, output ownership, and ReLU's
handling of zero, infinities, and NaN. [Correctness checks](TESTING.md#step-10-coverage)

CTest passed in ARM64 Debug, Release, and AddressSanitizer/UndefinedBehaviorSanitizer
builds and in an x86-64 Release build under Rosetta.
