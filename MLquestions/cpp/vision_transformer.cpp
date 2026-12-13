#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>


// command to compile and run the code:
// g++ -std=c++17 -O3 vision_transformer.cpp -o vit && ./vit ./cifar-10-batches-bin 5


/* Download the CIFAR-10 dataset and run the above command to train the Vision Transformer model for 5 epochs:
wget https://www.cs.toronto.edu/~kriz/cifar-10-binary.tar.gz
tar -xzf cifar-10-binary.tar.gz
./vit ./cifar-10-batches-bin 5          // 5 is the number of epochs that we need to train
*/



// --- Basic Tensor (2D Matrix: [rows x cols]) ---
struct Matrix {
    int rows, cols;
    std::vector<float> data;

    Matrix(int r = 0, int c = 0, float val = 0.0f)
        : rows(r), cols(c), data(r * c, val) {}

    float& operator()(int r, int c) { return data[r * cols + c]; }
    const float& operator()(int r, int c) const { return data[r * cols + c]; }

    void randomInit(float scale = 0.05f) {
        static std::mt19937 gen(42);
        std::normal_distribution<float> dist(0.0f, scale);
        for (auto& x : data) x = dist(gen);
    }
};



// --- Core Math Operations ---
Matrix matmul(const Matrix& A, const Matrix& B) {
    if (A.cols != B.rows) throw std::invalid_argument("Matmul dimension mismatch");
    Matrix C(A.rows, B.cols, 0.0f);
    for (int i = 0; i < A.rows; ++i) {
        for (int k = 0; k < A.cols; ++k) {
            float a_ik = A(i, k);
            for (int j = 0; j < B.cols; ++j) C(i, j) += a_ik * B(k, j);
        }
    }
    return C;
}


/// -----Transpose of a matrix:-----
Matrix transpose(const Matrix& A) {
    Matrix T(A.cols, A.rows);
    for (int i = 0; i < A.rows; ++i)
        for (int j = 0; j < A.cols; ++j)
            T(j, i) = A(i, j);
    return T;
}



// ---Element-wise addition of two matrices:
Matrix add(const Matrix& A, const Matrix& B) {
    Matrix C(A.rows, A.cols);
    for (size_t i = 0; i < A.data.size(); ++i) C.data[i] = A.data[i] + B.data[i];
    return C;
}


// Add bias vector to each row of matrix A:
Matrix addBias(const Matrix& A, const std::vector<float>& bias) {
    Matrix C = A;
    for (int i = 0; i < C.rows; ++i)
        for (int j = 0; j < C.cols; ++j)
            C(i, j) += bias[j];
    return C;
}



// softmax applied row-wise:
void softmaxRows(Matrix& M) {
    for (int i = 0; i < M.rows; ++i) {
        float max_val = -std::numeric_limits<float>::infinity();
        for (int j = 0; j < M.cols; ++j) max_val = std::max(max_val, M(i, j));
        float sum = 0.0f;
        for (int j = 0; j < M.cols; ++j) {
            M(i, j) = std::exp(M(i, j) - max_val);
            sum += M(i, j);
        }
        for (int j = 0; j < M.cols; ++j) M(i, j) /= sum;
    }
}


// GELU activation function:
Matrix gelu(const Matrix& M) {
    Matrix out(M.rows, M.cols);
    const float c = std::sqrt(2.0f / 3.14159265f);
    for (size_t i = 0; i < M.data.size(); ++i) {
        float x = M.data[i];
        out.data[i] = 0.5f * x * (1.0f + std::tanh(c * (x + 0.044715f * x * x * x)));
    }
    return out;
}


// GELU backward function:
Matrix geluBackward(const Matrix& x, const Matrix& grad_out) {
    Matrix grad_x(x.rows, x.cols);
    const float c = std::sqrt(2.0f / 3.14159265f);
    for (size_t i = 0; i < x.data.size(); ++i) {
        float v = x.data[i];
        float inner = c * (v + 0.044715f * v * v * v);
        float t = std::tanh(inner);
        float sech2 = 1.0f - t * t;
        float d_inner = c * (1.0f + 3.0f * 0.044715f * v * v);
        float d_gelu = 0.5f * (1.0f + t) + 0.5f * v * sech2 * d_inner;
        grad_x.data[i] = grad_out.data[i] * d_gelu;
    }
    return grad_x;
}

// --- Trainable Layers ---
struct Linear {
    Matrix W;
    std::vector<float> b;
    Matrix last_x;

    Linear(int in_f, int out_f) : W(in_f, out_f), b(out_f, 0.0f) {
        W.randomInit(std::sqrt(2.0f / (in_f + out_f)));
    }

    Matrix forward(const Matrix& x) {
        last_x = x;
        return addBias(matmul(x, W), b);
    }

    Matrix backward(const Matrix& grad_out, float lr) {
        Matrix grad_W = matmul(transpose(last_x), grad_out);
        Matrix grad_x = matmul(grad_out, transpose(W));
        for (int i = 0; i < grad_out.rows; ++i)
            for (int j = 0; j < grad_out.cols; ++j)
                b[j] -= lr * grad_out(i, j);
        for (size_t i = 0; i < W.data.size(); ++i)
            W.data[i] -= lr * grad_W.data[i];
        return grad_x;
    }
};


// layer normalization without storing intermediate states (stateless)
struct LayerNorm {
    int d_model;
    std::vector<float> gamma, beta;
    Matrix last_x, last_x_hat;
    std::vector<float> last_inv_std;
    float eps = 1e-5f;

    LayerNorm(int dim) : d_model(dim), gamma(dim, 1.0f), beta(dim, 0.0f) {}

    Matrix forward(const Matrix& x) {
        last_x = x;
        last_x_hat = Matrix(x.rows, x.cols);
        last_inv_std.resize(x.rows);
        Matrix out(x.rows, x.cols);

        for (int i = 0; i < x.rows; ++i) {
            float mean = 0.0f;
            for (int j = 0; j < x.cols; ++j) mean += x(i, j);
            mean /= x.cols;

            float var = 0.0f;
            for (int j = 0; j < x.cols; ++j) {
                float d = x(i, j) - mean;
                var += d * d;
            }
            var /= x.cols;
            last_inv_std[i] = 1.0f / std::sqrt(var + eps);

            for (int j = 0; j < x.cols; ++j) {
                last_x_hat(i, j) = (x(i, j) - mean) * last_inv_std[i];
                out(i, j) = gamma[j] * last_x_hat(i, j) + beta[j];
            }
        }
        return out;
    }
    // Backward pass for layer normalization:
    Matrix backward(const Matrix& grad_out, float lr) {
        Matrix grad_x(grad_out.rows, grad_out.cols);
        int N = d_model;
        for (int i = 0; i < grad_out.rows; ++i) {
            float sum_dy_gamma = 0.0f, sum_dy_gamma_xhat = 0.0f;
            for (int j = 0; j < N; ++j) {
                float dy = grad_out(i, j);
                gamma[j] -= lr * dy * last_x_hat(i, j);
                beta[j] -= lr * dy;
                float dy_g = dy * gamma[j];
                sum_dy_gamma += dy_g;
                sum_dy_gamma_xhat += dy_g * last_x_hat(i, j);
            }
            for (int j = 0; j < N; ++j) {
                float dy_g = grad_out(i, j) * gamma[j];
                grad_x(i, j) = (last_inv_std[i] / N) *
                    (N * dy_g - sum_dy_gamma - last_x_hat(i, j) * sum_dy_gamma_xhat);
            }
        }
        return grad_x;
    }
};


// Positional encoding for transformer
Matrix positionalEncoding(int seq_len, int d_model) {
    Matrix pe(seq_len, d_model);
    for (int pos = 0; pos < seq_len; ++pos) {
        for (int i = 0; i < d_model; i += 2) {
            float div = std::pow(10000.0f, static_cast<float>(i) / d_model);
            pe(pos, i) = std::sin(pos / div);
            if (i + 1 < d_model) pe(pos, i + 1) = std::cos(pos / div);
        }
    }
    return pe;
}

// --- Multi-Head Self-Attention ---
struct SelfAttention {
    int d_model, num_heads, d_k;
    Linear W_q, W_k, W_v, W_o;
    std::vector<Matrix> last_Q_h, last_K_h, last_V_h, last_probs;

    SelfAttention(int dim, int heads)
        : d_model(dim), num_heads(heads), d_k(dim / heads),
          W_q(dim, dim), W_k(dim, dim), W_v(dim, dim), W_o(dim, dim) {}

    Matrix forward(const Matrix& x) {
        int seq = x.rows;
        Matrix Q = W_q.forward(x);
        Matrix K = W_k.forward(x);
        Matrix V = W_v.forward(x);

        last_Q_h.assign(num_heads, Matrix(seq, d_k));
        last_K_h.assign(num_heads, Matrix(seq, d_k));
        last_V_h.assign(num_heads, Matrix(seq, d_k));
        last_probs.assign(num_heads, Matrix(seq, seq));

        Matrix concat_heads(seq, d_model, 0.0f);
        float scale = 1.0f / std::sqrt(static_cast<float>(d_k));

        for (int h = 0; h < num_heads; ++h) {
            int offset = h * d_k;
            for (int i = 0; i < seq; ++i) {
                for (int j = 0; j < d_k; ++j) {
                    last_Q_h[h](i, j) = Q(i, offset + j);
                    last_K_h[h](i, j) = K(i, offset + j);
                    last_V_h[h](i, j) = V(i, offset + j);
                }
            }
            Matrix scores = matmul(last_Q_h[h], transpose(last_K_h[h]));
            for (float& score : scores.data) score *= scale;

            softmaxRows(scores);
            last_probs[h] = scores;
            Matrix head_out = matmul(scores, last_V_h[h]);

            for (int i = 0; i < seq; ++i)
                for (int j = 0; j < d_k; ++j)
                    concat_heads(i, offset + j) = head_out(i, j);
        }
        return W_o.forward(concat_heads);
    }

    Matrix backward(const Matrix& grad_out, float lr) {
        int seq = grad_out.rows;
        Matrix grad_concat = W_o.backward(grad_out, lr);
        Matrix grad_Q(seq, d_model, 0.0f), grad_K(seq, d_model, 0.0f), grad_V(seq, d_model, 0.0f);
        float scale = 1.0f / std::sqrt(static_cast<float>(d_k));

        for (int h = 0; h < num_heads; ++h) {
            int offset = h * d_k;
            Matrix g_head(seq, d_k);
            for (int i = 0; i < seq; ++i)
                for (int j = 0; j < d_k; ++j)
                    g_head(i, j) = grad_concat(i, offset + j);

            Matrix g_V_h = matmul(transpose(last_probs[h]), g_head);
            Matrix g_probs = matmul(g_head, transpose(last_V_h[h]));

            // Softmax backward
            Matrix g_scores(seq, seq, 0.0f);
            for (int i = 0; i < seq; ++i) {
                float dot = 0.0f;
                for (int j = 0; j < seq; ++j) dot += g_probs(i, j) * last_probs[h](i, j);
                for (int j = 0; j < seq; ++j)
                    g_scores(i, j) = last_probs[h](i, j) * (g_probs(i, j) - dot) * scale;
            }

            Matrix g_Q_h = matmul(g_scores, last_K_h[h]);
            Matrix g_K_h = matmul(transpose(g_scores), last_Q_h[h]);

            for (int i = 0; i < seq; ++i) {
                for (int j = 0; j < d_k; ++j) {
                    grad_Q(i, offset + j) = g_Q_h(i, j);
                    grad_K(i, offset + j) = g_K_h(i, j);
                    grad_V(i, offset + j) = g_V_h(i, j);
                }
            }
        }
        Matrix gx_q = W_q.backward(grad_Q, lr);
        Matrix gx_k = W_k.backward(grad_K, lr);
        Matrix gx_v = W_v.backward(grad_V, lr);
        return add(add(gx_q, gx_k), gx_v);
    }
};

// --- Feed-Forward Network ---
struct FeedForward {
    Linear fc1, fc2;
    Matrix last_h1;
    FeedForward(int d_model, int d_ff) : fc1(d_model, d_ff), fc2(d_ff, d_model) {}

    Matrix forward(const Matrix& x) {
        last_h1 = fc1.forward(x);
        return fc2.forward(gelu(last_h1));
    }

    Matrix backward(const Matrix& grad_out, float lr) {
        Matrix g_act = fc2.backward(grad_out, lr);
        return fc1.backward(geluBackward(last_h1, g_act), lr);
    }
};


// --- Transformer Block ---
struct TransformerBlock {
    SelfAttention attn;
    FeedForward ffn;
    LayerNorm norm1, norm2;

    TransformerBlock(int d_model, int heads, int d_ff)
        : attn(d_model, heads), ffn(d_model, d_ff), norm1(d_model), norm2(d_model) {}

    Matrix forward(const Matrix& x) {
        Matrix x1 = add(x, attn.forward(norm1.forward(x)));
        return add(x1, ffn.forward(norm2.forward(x1)));
    }

    Matrix backward(const Matrix& grad_out, float lr) {
        Matrix g_norm2 = ffn.backward(grad_out, lr);
        Matrix g_x1 = add(grad_out, norm2.backward(g_norm2, lr));
        Matrix g_norm1 = attn.backward(g_x1, lr);
        return add(g_x1, norm1.backward(g_norm1, lr));
    }
};

constexpr int image_size = 32;
constexpr int patch_size = 4;
constexpr int channels = 3;
constexpr int patch_count = (image_size / patch_size) * (image_size / patch_size);
constexpr int patch_features = patch_size * patch_size * channels;
constexpr int model_dim = 32;
constexpr int plane_size = image_size * image_size;

struct Example {
    std::vector<unsigned char> pixels;  // Planar RGB, as stored by CIFAR-10.
    int label;
};

Matrix patchify(const Example& image) {
    Matrix patches(patch_count, patch_features);
    int token = 0;
    for (int top = 0; top < image_size; top += patch_size) {
        for (int left = 0; left < image_size; left += patch_size) {
            int feature = 0;
            for (int y = top; y < top + patch_size; ++y)
                for (int x = left; x < left + patch_size; ++x)
                    for (int c = 0; c < channels; ++c)
                        patches(token, feature++) =
                            image.pixels[c * plane_size + y * image_size + x] / 127.5f - 1.0f;
            ++token;
        }
    }
    return patches;
}

// --- Vision Transformer Model ---
class VisionTransformer {
    Linear patch_projection{patch_features, model_dim};
    Matrix positions = positionalEncoding(patch_count, model_dim);
    TransformerBlock encoder{model_dim, 4, 64};
    LayerNorm norm{model_dim};
    Linear classifier;

    Matrix forward(const Example& image) {
        const Matrix tokens = add(patch_projection.forward(patchify(image)), positions);
        const Matrix encoded = norm.forward(encoder.forward(tokens));
        Matrix pooled(1, model_dim);
        for (int patch = 0; patch < patch_count; ++patch)
            for (int feature = 0; feature < model_dim; ++feature)
                pooled(0, feature) += encoded(patch, feature) / patch_count;
        return classifier.forward(pooled);
    }

public:
    explicit VisionTransformer(int classes) : classifier(model_dim, classes) {}

    int predict(const Example& image) {
        const Matrix logits = forward(image);
        return static_cast<int>(std::max_element(logits.data.begin(), logits.data.end())
                                - logits.data.begin());
    }

    float train_step(const Example& image, float learning_rate) {
        Matrix probabilities = forward(image);
        softmaxRows(probabilities);
        const float loss = -std::log(std::max(probabilities(0, image.label), 1e-9f));
        probabilities(0, image.label) -= 1.0f;
        const Matrix pooled_grad = classifier.backward(probabilities, learning_rate);

        // Every patch contributed 1 / patch_count to the pooled vector.
        Matrix patch_grad(patch_count, model_dim);
        for (int patch = 0; patch < patch_count; ++patch)
            for (int feature = 0; feature < model_dim; ++feature)
                patch_grad(patch, feature) = pooled_grad(0, feature) / patch_count;

        patch_projection.backward(
            encoder.backward(norm.backward(patch_grad, learning_rate), learning_rate),
            learning_rate);
        return loss;
    }
};

void load_cifar_batch(const std::string& path, std::vector<Example>& examples) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Cannot open " + path);
    char label;
    while (file.get(label)) {
        Example example{std::vector<unsigned char>(channels * plane_size),
                        static_cast<unsigned char>(label)};
        if (example.label >= 10 ||
            !file.read(reinterpret_cast<char*>(example.pixels.data()), example.pixels.size()))
            throw std::runtime_error("Invalid CIFAR-10 record in " + path);
        examples.push_back(std::move(example));
    }
    if (!file.eof()) throw std::runtime_error("Read failed for " + path);
}

std::vector<Example> make_stripe_images(int count, std::mt19937& rng) {
    std::uniform_int_distribution<int> offset(0, 7);
    std::uniform_int_distribution<int> noise(-20, 20);
    std::vector<Example> examples;
    for (int i = 0; i < count; ++i) {
        Example image{std::vector<unsigned char>(channels * plane_size), i % 2};
        const int phase = offset(rng);
        for (int c = 0; c < channels; ++c)
            for (int y = 0; y < image_size; ++y)
                for (int x = 0; x < image_size; ++x) {
                    const int coordinate = image.label == 0 ? y : x;
                    const int brightness = ((coordinate + phase) / 4) % 2 ? 215 : 40;
                    image.pixels[c * plane_size + y * image_size + x] = brightness + noise(rng);
                }
        examples.push_back(std::move(image));
    }
    return examples;
}


// main code harness:
int main(int argc, char** argv) {
    try {
        const bool use_cifar = argc > 1;
        const int epochs = argc > 2 ? std::stoi(argv[2]) : (use_cifar ? 1 : 5);
        if (epochs < 1) throw std::invalid_argument("Epochs must be positive.");
        std::mt19937 rng(42);
        std::vector<Example> train, test;
        std::vector<std::string> names;
        if (use_cifar) {
            const std::string root = argv[1];
            for (int batch = 1; batch <= 5; ++batch)
                load_cifar_batch(root + "/data_batch_" + std::to_string(batch) + ".bin", train);
            load_cifar_batch(root + "/test_batch.bin", test);
            names = {"airplane", "automobile", "bird", "cat", "deer",
                     "dog", "frog", "horse", "ship", "truck"};
        } else {
            train = make_stripe_images(160, rng);
            test = make_stripe_images(80, rng);
            names = {"horizontal stripes", "vertical stripes"};
        }
        if (train.empty() || test.empty())
            throw std::runtime_error("Both training and test images are required.");

        VisionTransformer model(static_cast<int>(names.size()));
        std::cout << train.size() << " training images, " << test.size() << " test images\n";
        for (int epoch = 0; epoch < epochs; ++epoch) {
            std::shuffle(train.begin(), train.end(), rng);
            double loss = 0.0;
            for (const auto& image : train) loss += model.train_step(image, 0.003f);
            std::cout << "Epoch " << epoch + 1 << " mean loss " << loss / train.size() << '\n';
        }
        std::size_t correct = 0;
        for (const auto& image : test) correct += model.predict(image) == image.label;
        std::cout << "Test accuracy " << (100.0 * correct / test.size()) << "%\n"
                  << "Example prediction " << names[model.predict(test.front())]
                  << " (label " << names[test.front().label] << ")\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}

