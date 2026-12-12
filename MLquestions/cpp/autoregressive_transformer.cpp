#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>


// run the following command to compile and run the code:
// g++ -std=c++17 -O3 -march=native autoregressive_transformer.cpp -o transformer && ./transformer my_book.txt 12 "the quick brown"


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



Matrix transpose(const Matrix& A) {
    Matrix T(A.cols, A.rows);
    for (int i = 0; i < A.rows; ++i)
        for (int j = 0; j < A.cols; ++j)
            T(j, i) = A(i, j);
    return T;
}



Matrix add(const Matrix& A, const Matrix& B) {
    Matrix C(A.rows, A.cols);
    for (size_t i = 0; i < A.data.size(); ++i) C.data[i] = A.data[i] + B.data[i];
    return C;
}


Matrix addBias(const Matrix& A, const std::vector<float>& bias) {
    Matrix C = A;
    for (int i = 0; i < C.rows; ++i)
        for (int j = 0; j < C.cols; ++j)
            C(i, j) += bias[j];
    return C;
}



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



Matrix gelu(const Matrix& M) {
    Matrix out(M.rows, M.cols);
    const float c = std::sqrt(2.0f / 3.14159265f);
    for (size_t i = 0; i < M.data.size(); ++i) {
        float x = M.data[i];
        out.data[i] = 0.5f * x * (1.0f + std::tanh(c * (x + 0.044715f * x * x * x)));
    }
    return out;
}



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


struct Embedding {
    Matrix weights;
    int d_model;
    std::vector<int> last_tokens;

    Embedding(int vocab_size, int dim) : weights(vocab_size, dim), d_model(dim) {
        weights.randomInit(0.05f);
    }

    Matrix forward(const std::vector<int>& tokens) {
        last_tokens = tokens;
        Matrix out(tokens.size(), d_model);
        float scale = std::sqrt(static_cast<float>(d_model));
        for (size_t i = 0; i < tokens.size(); ++i)
            for (int j = 0; j < d_model; ++j)
                out(i, j) = weights(tokens[i], j) * scale;
        return out;
    }

    void backward(const Matrix& grad_out, float lr) {
        float scale = std::sqrt(static_cast<float>(d_model));
        for (size_t i = 0; i < last_tokens.size(); ++i)
            for (int j = 0; j < d_model; ++j)
                weights(last_tokens[i], j) -= lr * grad_out(i, j) * scale;
    }
};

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

// --- Multi-Head Causal Self-Attention ---
struct CausalSelfAttention {
    int d_model, num_heads, d_k;
    Linear W_q, W_k, W_v, W_o;
    std::vector<Matrix> last_Q_h, last_K_h, last_V_h, last_probs;

    CausalSelfAttention(int dim, int heads)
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
            for (int i = 0; i < seq; ++i)
                for (int j = 0; j < seq; ++j)
                    scores(i, j) = (j > i) ? -1e9f : scores(i, j) * scale;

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
                for (int j = 0; j <= i; ++j) dot += g_probs(i, j) * last_probs[h](i, j);
                for (int j = 0; j <= i; ++j)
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

struct TransformerBlock {
    CausalSelfAttention attn;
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

// --- Decoder-Only Language Model ---
class LanguageTransformer {
public:
    Embedding embed;
    std::vector<TransformerBlock> blocks;
    LayerNorm final_norm;
    Linear lm_head;
    int d_model;

    LanguageTransformer(int vocab_size, int dim = 32, int heads = 4, int d_ff = 128, int num_layers = 2)
        : embed(vocab_size, dim), final_norm(dim), lm_head(dim, vocab_size), d_model(dim) {
        for (int i = 0; i < num_layers; ++i)
            blocks.emplace_back(dim, heads, d_ff);
    }

    Matrix forward(const std::vector<int>& tokens) {
        Matrix x = add(embed.forward(tokens), positionalEncoding(tokens.size(), d_model));
        for (auto& b : blocks) x = b.forward(x);
        return lm_head.forward(final_norm.forward(x));
    }

    std::vector<int> generate(std::vector<int> tokens, int max_new_tokens, int context_len) {
        if (tokens.empty() || max_new_tokens < 0 || context_len < 1)
            throw std::invalid_argument("Generation requires a prompt, a nonnegative token count, and a positive context length");

        const auto window_size = static_cast<std::size_t>(context_len);
        std::vector<int> generated;
        for (int step = 0; step < max_new_tokens; ++step) {
            const auto context_size = std::min(tokens.size(), window_size);
            const std::vector<int> context(tokens.end() - context_size, tokens.end());
            const Matrix logits = forward(context);

            // The final row scores the token immediately after the current context.
            const int last_pos = logits.rows - 1;
            int next_id = 0;
            for (int id = 1; id < logits.cols; ++id) {
                if (logits(last_pos, id) > logits(last_pos, next_id))
                    next_id = id;
            }

            generated.push_back(next_id);
            tokens.push_back(next_id);
        }
        return generated;
    }

    float trainStep(const std::vector<int>& inputs, const std::vector<int>& targets, float lr) {
        Matrix logits = forward(inputs);
        Matrix probs = logits;
        softmaxRows(probs);

        float loss = 0.0f;
        Matrix grad_logits = probs;
        int seq = inputs.size();
        for (int i = 0; i < seq; ++i) {
            int target_id = targets[i];
            loss -= std::log(std::max(probs(i, target_id), 1e-9f));
            grad_logits(i, target_id) -= 1.0f;
            for (int j = 0; j < grad_logits.cols; ++j) grad_logits(i, j) /= seq;
        }

        Matrix grad = final_norm.backward(lm_head.backward(grad_logits, lr), lr);
        for (int i = static_cast<int>(blocks.size()) - 1; i >= 0; --i)
            grad = blocks[i].backward(grad, lr);
        embed.backward(grad, lr);
        return loss / seq;
    }
};

// --- Word-Level Tokenizer & Text File Utilities ---
struct WordTokenizer {
    std::unordered_map<std::string, int> word_to_id;
    std::vector<std::string> id_to_word;

    static std::string cleanWord(const std::string& raw) {
        std::string out;
        for (unsigned char c : raw) {
            if (std::isalnum(c) || c == '\'') out += std::tolower(c);
        }
        return out;
    }

    std::vector<int> fitAndEncode(const std::string& filepath) {
        std::ifstream file(filepath);
        if (!file.is_open()) throw std::runtime_error("Could not open file: " + filepath);

        word_to_id["<unk>"] = 0;
        id_to_word.push_back("<unk>");

        std::vector<int> tokens;
        std::string raw;
        while (file >> raw) {
            std::string w = cleanWord(raw);
            if (w.empty()) continue;
            if (word_to_id.find(w) == word_to_id.end()) {
                word_to_id[w] = static_cast<int>(id_to_word.size());
                id_to_word.push_back(w);
            }
            tokens.push_back(word_to_id[w]);
        }
        return tokens;
    }

    std::vector<int> encodePrompt(const std::string& prompt) const {
        std::istringstream iss(prompt);
        std::vector<int> tokens;
        std::string raw;
        while (iss >> raw) {
            std::string w = cleanWord(raw);
            if (w.empty()) continue;
            auto it = word_to_id.find(w);
            tokens.push_back(it != word_to_id.end() ? it->second : 0);
        }
        return tokens;
    }
};



// main code harness:
int main(int argc, char* argv[]) {
    std::string filepath = (argc > 1) ? argv[1] : "corpus.txt";

    int max_new_tokens = 12;
    if (argc > 2) {
        try {
            std::size_t parsed = 0;
            max_new_tokens = std::stoi(argv[2], &parsed);
            if (parsed != std::string(argv[2]).size() || max_new_tokens < 0)
                throw std::invalid_argument("Invalid token count");
        } catch (const std::exception&) {
            std::cerr << "Token count must be a nonnegative integer.\n";
            return 1;
        }
    }
    const std::string prompt = (argc > 3) ? argv[3] : "the quick brown";

    // Create a fallback sample file if corpus.txt does not exist yet
    std::ifstream check(filepath);
    if (!check.good()) {
        std::ofstream sample(filepath);
        sample << "the quick brown fox jumps over the lazy dog.\n"
               << "the quick brown fox runs through the quiet forest.\n"
               << "the lazy dog sleeps under the warm sun.\n";
        std::cout << "Created sample file: " << filepath << "\n";
    }
    check.close();

    // 1. Tokenize text file
    WordTokenizer tokenizer;
    std::vector<int> corpus = tokenizer.fitAndEncode(filepath);
    if (corpus.size() < 2) {
        std::cerr << "Training corpus must contain at least two words.\n";
        return 1;
    }
    int vocab_size = static_cast<int>(tokenizer.id_to_word.size());
    std::cout << "Loaded " << corpus.size() << " words | Vocab size: " << vocab_size << "\n";

    // 2. Initialize & train Transformer on sliding context windows
    LanguageTransformer model(vocab_size, /*d_model=*/32, /*heads=*/4, /*d_ff=*/128, /*layers=*/2);
    int context_len = 8;
    float lr = 0.05f;

    std::cout << "Training on " << filepath << "...\n";
    for (int epoch = 1; epoch <= 150; ++epoch) {
        float total_loss = 0.0f;
        int steps = 0;
        for (size_t i = 0; i + 1 < corpus.size(); i += context_len) {
            size_t end = std::min(i + context_len, corpus.size() - 1);
            std::vector<int> x(corpus.begin() + i, corpus.begin() + end);
            std::vector<int> y(corpus.begin() + i + 1, corpus.begin() + end + 1);
            total_loss += model.trainStep(x, y, lr);
            steps++;
        }
        if (epoch % 30 == 0) {
            std::cout << "Epoch " << epoch << " | Loss: " << (total_loss / steps) << "\n";
        }
    }

    // 3. Generate a continuation, feeding each predicted token back into the model.
    const auto prompt_ids = tokenizer.encodePrompt(prompt);
    if (prompt_ids.empty()) {
        std::cerr << "Prompt must contain at least one word.\n";
        return 1;
    }

    const auto generated = model.generate(prompt_ids, max_new_tokens, context_len);
    std::cout << "\nPrompt: " << prompt << "\nGenerated (" << generated.size() << " tokens):";
    for (int id : generated)
        std::cout << ' ' << tokenizer.id_to_word[id];
    std::cout << '\n';
    return 0;
}

