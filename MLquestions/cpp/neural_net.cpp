#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

using std::size_t;

using Vector = std::vector<double>;
using Matrix = std::vector<Vector>;

// ============================================================================
// 1. Activation Functions & Derivatives
// ============================================================================
enum class ActivationType {
    RELU,
    LEAKY_RELU,
    SIGMOID,
    TANH,
    SOFTMAX,
    LINEAR
};

class Activation {
public:
    static Vector forward(const Vector& z, ActivationType type) {
        Vector a(z.size());
        switch (type) {
            case ActivationType::RELU:
                for (size_t i = 0; i < z.size(); ++i)
                    a[i] = std::max(0.0, z[i]);
                break;

            case ActivationType::LEAKY_RELU:
                for (size_t i = 0; i < z.size(); ++i)
                    a[i] = z[i] > 0.0 ? z[i] : 0.01 * z[i];
                break;

            case ActivationType::SIGMOID:
                for (size_t i = 0; i < z.size(); ++i)
                    a[i] = 1.0 / (1.0 + std::exp(-std::clamp(z[i], -500.0, 500.0)));
                break;

            case ActivationType::TANH:
                for (size_t i = 0; i < z.size(); ++i)
                    a[i] = std::tanh(z[i]);
                break;

            case ActivationType::SOFTMAX: {
                // Subtract max(z) for numerical stability
                if (z.empty()) {
                    return a;
                }
                double max_val = *std::max_element(z.begin(), z.end());
                double sum = 0.0;
                for (size_t i = 0; i < z.size(); ++i) {
                    a[i] = std::exp(z[i] - max_val);
                    sum += a[i];
                }
                for (size_t i = 0; i < z.size(); ++i)
                    a[i] /= sum;
                break;
            }

            case ActivationType::LINEAR:
                a = z;
                break;
        }
        return a;
    }

    // Element-wise derivative given pre-activation 'z' and post-activation 'a'
    static Vector derivative(const Vector& z, const Vector& a, ActivationType type) {
        Vector deriv(z.size());
        switch (type) {
            case ActivationType::RELU:
                for (size_t i = 0; i < z.size(); ++i)
                    deriv[i] = z[i] > 0.0 ? 1.0 : 0.0;
                break;

            case ActivationType::LEAKY_RELU:
                for (size_t i = 0; i < z.size(); ++i)
                    deriv[i] = z[i] > 0.0 ? 1.0 : 0.01;
                break;

            case ActivationType::SIGMOID:
                for (size_t i = 0; i < z.size(); ++i)
                    deriv[i] = a[i] * (1.0 - a[i]);
                break;

            case ActivationType::TANH:
                for (size_t i = 0; i < z.size(); ++i)
                    deriv[i] = 1.0 - a[i] * a[i];
                break;

            case ActivationType::SOFTMAX:
                throw std::invalid_argument("Softmax requires a Jacobian-vector product.");

            case ActivationType::LINEAR:
                std::fill(deriv.begin(), deriv.end(), 1.0);
                break;
        }
        return deriv;
    }
};

// ============================================================================
// 2. Loss Functions & Gradients
// ============================================================================
enum class LossType {
    MSE,                        // Mean Squared Error (Regression)
    BINARY_CROSS_ENTROPY,       // Binary Classification (use with Sigmoid)
    CATEGORICAL_CROSS_ENTROPY   // Multi-class Classification (use with Softmax)
};

class Loss {
public:
    static bool fusesOutputGradient(LossType loss, ActivationType activation) {
        return (loss == LossType::CATEGORICAL_CROSS_ENTROPY &&
                activation == ActivationType::SOFTMAX) ||
               (loss == LossType::BINARY_CROSS_ENTROPY &&
                activation == ActivationType::SIGMOID);
    }

    static double compute(const Vector& y_pred, const Vector& y_true, LossType type) {
        if (y_pred.empty() || y_pred.size() != y_true.size()) {
            throw std::invalid_argument("Prediction and target must have equal, nonzero sizes.");
        }
        const double eps = 1e-12;
        double loss = 0.0;

        switch (type) {
            case LossType::MSE:
                for (size_t i = 0; i < y_pred.size(); ++i) {
                    double diff = y_pred[i] - y_true[i];
                    loss += diff * diff;
                }
                return loss / static_cast<double>(y_pred.size());

            case LossType::BINARY_CROSS_ENTROPY:
                for (size_t i = 0; i < y_pred.size(); ++i) {
                    double p = std::clamp(y_pred[i], eps, 1.0 - eps);
                    loss += -(y_true[i] * std::log(p) + (1.0 - y_true[i]) * std::log(1.0 - p));
                }
                return loss / static_cast<double>(y_pred.size());

            case LossType::CATEGORICAL_CROSS_ENTROPY:
                for (size_t i = 0; i < y_pred.size(); ++i) {
                    double p = std::clamp(y_pred[i], eps, 1.0 - eps);
                    loss += -y_true[i] * std::log(p);
                }
                return loss;
        }
        return 0.0;
    }

    // Returns dL/da (or dL/dz directly when Softmax + CCE are paired)
    static Vector gradient(const Vector& y_pred, const Vector& y_true, LossType lossType, ActivationType outAct) {
        if (y_pred.empty() || y_pred.size() != y_true.size()) {
            throw std::invalid_argument("Prediction and target must have equal, nonzero sizes.");
        }
        const double eps = 1e-12;
        Vector grad(y_pred.size());

        // Simplified combined gradient for Softmax + Categorical Cross-Entropy: dL/dz = y_pred - y_true
        if (lossType == LossType::CATEGORICAL_CROSS_ENTROPY && outAct == ActivationType::SOFTMAX) {
            for (size_t i = 0; i < y_pred.size(); ++i)
                grad[i] = y_pred[i] - y_true[i];
            return grad;
        }

        // Simplified combined gradient for Sigmoid + Binary Cross-Entropy: dL/dz = y_pred - y_true
        if (lossType == LossType::BINARY_CROSS_ENTROPY && outAct == ActivationType::SIGMOID) {
            for (size_t i = 0; i < y_pred.size(); ++i)
                grad[i] = (y_pred[i] - y_true[i]) / static_cast<double>(y_pred.size());
            return grad;
        }

        // General dL/da gradients
        switch (lossType) {
            case LossType::MSE:
                for (size_t i = 0; i < y_pred.size(); ++i)
                    grad[i] = 2.0 * (y_pred[i] - y_true[i]) / static_cast<double>(y_pred.size());
                break;

            case LossType::BINARY_CROSS_ENTROPY:
                for (size_t i = 0; i < y_pred.size(); ++i) {
                    double p = std::clamp(y_pred[i], eps, 1.0 - eps);
                    grad[i] = ((p - y_true[i]) / (p * (1.0 - p))) / static_cast<double>(y_pred.size());
                }
                break;

            case LossType::CATEGORICAL_CROSS_ENTROPY:
                for (size_t i = 0; i < y_pred.size(); ++i) {
                    double p = std::clamp(y_pred[i], eps, 1.0 - eps);
                    grad[i] = -y_true[i] / p;
                }
                break;
        }
        return grad;
    }
};

// ============================================================================
// 3. Dense (Fully Connected) Layer
// ============================================================================
class DenseLayer {
public:
    size_t input_size;
    size_t output_size;
    ActivationType activation;

    Matrix weights; // [output_size][input_size]
    Vector biases;  // [output_size]

    // Cached values for backpropagation
    Vector last_input;
    Vector last_z;
    Vector last_a;

    DenseLayer(size_t in_size, size_t out_size, ActivationType act, unsigned int seed = 42)
        : input_size(in_size), output_size(out_size), activation(act),
          weights(out_size, Vector(in_size)), biases(out_size, 0.0) {

        if (in_size == 0 || out_size == 0) {
            throw std::invalid_argument("Layer dimensions must be positive.");
        }
        std::mt19937 gen(seed);
        // He initialization for ReLU variants, fan-in scaling for other activations
        double stddev = (act == ActivationType::RELU || act == ActivationType::LEAKY_RELU)
                            ? std::sqrt(2.0 / static_cast<double>(in_size))
                            : std::sqrt(1.0 / static_cast<double>(in_size));

        std::normal_distribution<double> dist(0.0, stddev);
        for (size_t i = 0; i < output_size; ++i) {
            for (size_t j = 0; j < input_size; ++j) {
                weights[i][j] = dist(gen);
            }
        }
    }

    Vector forward(const Vector& input) {
        if (input.size() != input_size) {
            throw std::invalid_argument("Input size must match layer input size.");
        }
        last_input = input;
        last_z.assign(output_size, 0.0);

        for (size_t i = 0; i < output_size; ++i) {
            double sum = biases[i];
            for (size_t j = 0; j < input_size; ++j) {
                sum += weights[i][j] * input[j];
            }
            last_z[i] = sum;
        }

        last_a = Activation::forward(last_z, activation);
        return last_a;
    }

    // Receives dL/da (or dL/dz if already_dz is true), updates weights, and returns dL/dx
    Vector backward(const Vector& upstream_grad, double lr, bool already_dz = false) {
        if (last_input.empty()) {
            throw std::logic_error("Call forward before backward.");
        }
        if (upstream_grad.size() != output_size) {
            throw std::invalid_argument("Gradient size must match layer output size.");
        }
        Vector dz(output_size);

        if (already_dz) {
            dz = upstream_grad;
        } else if (activation == ActivationType::SOFTMAX) {
            const double projection = std::inner_product(
                last_a.begin(), last_a.end(), upstream_grad.begin(), 0.0);
            for (size_t i = 0; i < output_size; ++i) {
                dz[i] = last_a[i] * (upstream_grad[i] - projection);
            }
        } else {
            Vector act_deriv = Activation::derivative(last_z, last_a, activation);
            for (size_t i = 0; i < output_size; ++i) {
                dz[i] = upstream_grad[i] * act_deriv[i];
            }
        }

        // Compute gradient w.r.t. input (dL/dx = W^T * dz) before modifying weights
        Vector input_grad(input_size, 0.0);
        for (size_t i = 0; i < output_size; ++i) {
            for (size_t j = 0; j < input_size; ++j) {
                input_grad[j] += weights[i][j] * dz[i];
            }
        }

        // SGD parameter update: W = W - lr * (dz * x^T), b = b - lr * dz
        for (size_t i = 0; i < output_size; ++i) {
            for (size_t j = 0; j < input_size; ++j) {
                weights[i][j] -= lr * dz[i] * last_input[j];
            }
            biases[i] -= lr * dz[i];
        }

        return input_grad;
    }
};

// ============================================================================
// 4. Feed-Forward Neural Network Container
// ============================================================================
class NeuralNetwork {
public:
    explicit NeuralNetwork(LossType loss) : loss_type(loss) {}

    void addLayer(size_t in_size, size_t out_size, ActivationType activation,
                  unsigned int seed = 42) {
        if (!layers.empty() && layers.back().output_size != in_size) {
            throw std::invalid_argument("Layer input size must match previous layer output size.");
        }
        layers.emplace_back(in_size, out_size, activation, seed);
    }

    Vector predict(const Vector& input) {
        Vector current = input;
        for (auto& layer : layers) {
            current = layer.forward(current);
        }
        return current;
    }

    double trainStep(const Vector& input, const Vector& target, double learning_rate) {
        if (layers.empty()) {
            throw std::logic_error("Add a layer before training.");
        }
        const Vector prediction = predict(input);
        const double loss = Loss::compute(prediction, target, loss_type);
        const ActivationType output_activation = layers.back().activation;
        const bool fused = Loss::fusesOutputGradient(loss_type, output_activation);

        Vector gradient = Loss::gradient(prediction, target, loss_type, output_activation);
        auto layer = layers.rbegin();
        gradient = layer->backward(gradient, learning_rate, fused);
        for (++layer; layer != layers.rend(); ++layer) {
            gradient = layer->backward(gradient, learning_rate);
        }
        return loss;
    }

    void fit(const Matrix& inputs, const Matrix& targets, int epochs,
             double learning_rate, int log_every = 500) {
        if (inputs.empty() || inputs.size() != targets.size()) {
            throw std::invalid_argument("Provide one target per input and at least one sample.");
        }
        for (int epoch = 1; epoch <= epochs; ++epoch) {
            double total_loss = 0.0;
            for (size_t i = 0; i < inputs.size(); ++i) {
                total_loss += trainStep(inputs[i], targets[i], learning_rate);
            }
            if (log_every > 0 && epoch % log_every == 0) {
                std::cout << "Epoch " << epoch << " | Loss: "
                          << total_loss / inputs.size() << '\n';
            }
        }
    }

private:
    std::vector<DenseLayer> layers;
    LossType loss_type;
};

// ============================================================================
// 5. Demonstrations (Binary Classification, Multi-Class, & Regression)
// ============================================================================
namespace {

void demoXor() {
    std::cout << "=== 1. XOR Binary Classification (BCE + Sigmoid) ===\n";
    NeuralNetwork xor_net(LossType::BINARY_CROSS_ENTROPY);
    xor_net.addLayer(2, 4, ActivationType::TANH, 101);
    xor_net.addLayer(4, 1, ActivationType::SIGMOID, 102);
    Matrix xor_X = {{0, 0}, {0, 1}, {1, 0}, {1, 1}};
    Matrix xor_Y = {{0}, {1}, {1}, {0}};
    xor_net.fit(xor_X, xor_Y, 3000, 0.1, 1000);
    for (size_t i = 0; i < xor_X.size(); ++i) {
        Vector pred = xor_net.predict(xor_X[i]);
        std::cout << "Input: (" << xor_X[i][0] << ", " << xor_X[i][1]
        << ") -> Pred: " << pred[0] << " (Target: " << xor_Y[i][0] << ")\n";
    }
}

void demoClassification() {
    std::cout << "\n=== 2. 3-Class Classification (CCE + Softmax) ===\n";
    NeuralNetwork cls_net(LossType::CATEGORICAL_CROSS_ENTROPY);
    cls_net.addLayer(2, 6, ActivationType::RELU, 201);
    cls_net.addLayer(6, 3, ActivationType::SOFTMAX, 202);
    Matrix cls_X = {{0.1, 0.2}, {0.9, 0.8}, {0.1, 0.9}};
    Matrix cls_Y = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; // One-hot targets
    cls_net.fit(cls_X, cls_Y, 1500, 0.05, 500);
    for (size_t i = 0; i < cls_X.size(); ++i) {
        Vector p = cls_net.predict(cls_X[i]);
        std::cout << "Sample " << i << " Probs: [" << p[0] << ", " << p[1] << ", " << p[2] << "]\n";
    }
}

void demoRegression() {
    std::cout << "\n=== 3. Regression y = 2x1 + 3x2 (MSE + Linear) ===\n";
    NeuralNetwork reg_net(LossType::MSE);
    reg_net.addLayer(2, 8, ActivationType::LEAKY_RELU, 301);
    reg_net.addLayer(8, 1, ActivationType::LINEAR, 302);
    Matrix reg_X = {{1.0, 1.0}, {2.0, 1.0}, {1.0, 3.0}, {3.0, 2.0}};
    Matrix reg_Y = {{5.0}, {7.0}, {11.0}, {12.0}};
    reg_net.fit(reg_X, reg_Y, 2000, 0.01, 1000);
    Vector test_pred = reg_net.predict({2.0, 3.0}); // Expected: 2(2) + 3(3) = 13.0
    std::cout << "Predict (2.0, 3.0): " << test_pred[0] << " (Expected: 13.0)\n";
}

}  // namespace


// main code harenss:
int main(int argc, char* argv[]) {
    demoXor();
    demoClassification();
    demoRegression();
}
