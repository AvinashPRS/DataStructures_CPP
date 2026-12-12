#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

// --- Basic Tensor (2D Matrix: [rows x cols]) ---
struct Matrix {
    int rows, cols;
    std::vector<float> data;           // note how the data is stored in a 1D vector for efficiency

    Matrix(int r = 0, int c = 0, float val = 0.0f)
        : rows(r), cols(c), data(r * c, val) {}

    float& operator()(int r, int c) { return data[r * cols + c]; }
    const float& operator()(int r, int c) const { return data[r * cols + c]; }

    void randomInit(float scale = 0.02f) {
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
            for (int j = 0; j < B.cols; ++j) {
                C(i, j) += a_ik * B(k, j);
            }
        }
    }
    return C;
}


// -----Transpose of a matrix:-----
Matrix transpose(const Matrix& A) {
    Matrix T(A.cols, A.rows);
    for (int i = 0; i < A.rows; ++i)
        for (int j = 0; j < A.cols; ++j)
            T(j, i) = A(i, j);
    return T;
}



// ----Element-wise addition of two matrices:
Matrix add(const Matrix& A, const Matrix& B) {
    if (A.rows != B.rows || A.cols != B.cols)
        throw std::invalid_argument("Add dimension mismatch");
    Matrix C(A.rows, A.cols);
    for (size_t i = 0; i < A.data.size(); ++i) C.data[i] = A.data[i] + B.data[i];
    return C;
}


// Add bias vector to each row of matrix A:
Matrix addBias(const Matrix& A, const std::vector<float>& bias) {
    if (A.cols != static_cast<int>(bias.size()))
        throw std::invalid_argument("Bias dimension mismatch");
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
        // apply softmax rowwise:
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
    // note that the activation is applied element-wise:
    for (size_t i = 0; i < M.data.size(); ++i) {         
        float x = M.data[i];
        out.data[i] = 0.5f * x * (1.0f + std::tanh(c * (x + 0.044715f * x * x * x)));
    }
    return out;
}


// --- Neural Network Layers ---
struct Linear {
    Matrix W;
    std::vector<float> b;

    Linear(int in_features, int out_features)
        : W(in_features, out_features), b(out_features, 0.0f) {
        W.randomInit(std::sqrt(2.0f / (in_features + out_features)));
    }

    Matrix forward(const Matrix& x) const {
        return addBias(matmul(x, W), b);
    }
};



// layer normalization without storing intermediate states (stateless)
struct LayerNorm {
    int d_model;
    std::vector<float> gamma, beta;
    float eps = 1e-5f;

    LayerNorm(int dim) : d_model(dim), gamma(dim, 1.0f), beta(dim, 0.0f) {}

    Matrix forward(const Matrix& x) const {
        Matrix out(x.rows, x.cols);
        for (int i = 0; i < x.rows; ++i) {
            float mean = 0.0f;
            for (int j = 0; j < x.cols; ++j) mean += x(i, j);
            mean /= x.cols;

            float var = 0.0f;
            for (int j = 0; j < x.cols; ++j) {
                float diff = x(i, j) - mean;
                var += diff * diff;
            }
            var /= x.cols;
            float inv_std = 1.0f / std::sqrt(var + eps);

            for (int j = 0; j < x.cols; ++j) {
                out(i, j) = gamma[j] * ((x(i, j) - mean) * inv_std) + beta[j];
            }
        }
        return out;
    }
};


// Embedding:
struct Embedding {
    Matrix weights;
    int d_model;

    Embedding(int vocab_size, int dim) : weights(vocab_size, dim), d_model(dim) {
        weights.randomInit();
    }

    Matrix forward(const std::vector<int>& tokens) const {
        Matrix out(tokens.size(), d_model);
        float scale = std::sqrt(static_cast<float>(d_model));
        for (size_t i = 0; i < tokens.size(); ++i) {
            for (int j = 0; j < d_model; ++j) {
                out(i, j) = weights(tokens[i], j) * scale;
            }
        }
        return out;
    }
};


// Positional Encoding:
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



// --- Multi-Head Attention ---
struct MultiHeadAttention {
    int d_model, num_heads, d_k;
    Linear W_q, W_k, W_v, W_o;

    MultiHeadAttention(int dim, int heads)
        : d_model(dim), num_heads(heads), d_k(dim / heads),
          W_q(dim, dim), W_k(dim, dim), W_v(dim, dim), W_o(dim, dim) {
        if (dim % heads != 0) throw std::invalid_argument("d_model must be divisible by num_heads");
    }

    Matrix forward(const Matrix& query, const Matrix& key, const Matrix& value, bool causal_mask = false) const {
        int seq_q = query.rows;
        int seq_k = key.rows;

        Matrix Q = W_q.forward(query);
        Matrix K = W_k.forward(key);
        Matrix V = W_v.forward(value);

        Matrix concat_heads(seq_q, d_model, 0.0f);
        float scale = 1.0f / std::sqrt(static_cast<float>(d_k));

        for (int h = 0; h < num_heads; ++h) {
            int offset = h * d_k;
            // Extract head slices
            Matrix Q_h(seq_q, d_k), K_h(seq_k, d_k), V_h(seq_k, d_k);
            for (int i = 0; i < seq_q; ++i)
                for (int j = 0; j < d_k; ++j) Q_h(i, j) = Q(i, offset + j);
            for (int i = 0; i < seq_k; ++i) {
                for (int j = 0; j < d_k; ++j) {
                    K_h(i, j) = K(i, offset + j);
                    V_h(i, j) = V(i, offset + j);
                }
            }

            // Scaled Dot-Product Attention: softmax((Q_h * K_h^T) / sqrt(d_k)) * V_h
            Matrix scores = matmul(Q_h, transpose(K_h));
            for (int i = 0; i < seq_q; ++i) {
                for (int j = 0; j < seq_k; ++j) {
                    if (causal_mask && j > i) {
                        scores(i, j) = -1e9f;
                    } else {
                        scores(i, j) *= scale;
                    }
                }
            }
            softmaxRows(scores);
            Matrix head_out = matmul(scores, V_h);

            // Write back into concatenated output
            for (int i = 0; i < seq_q; ++i)
                for (int j = 0; j < d_k; ++j)
                    concat_heads(i, offset + j) = head_out(i, j);
        }

        return W_o.forward(concat_heads);
    }
};



// --- Position-Wise Feed-Forward Network ---
struct FeedForward {
    Linear fc1, fc2;
    FeedForward(int d_model, int d_ff) : fc1(d_model, d_ff), fc2(d_ff, d_model) {}

    Matrix forward(const Matrix& x) const {
        return fc2.forward(gelu(fc1.forward(x)));
    }
};

// --- Encoder & Decoder Blocks (Pre-LN Architecture) ---
struct EncoderLayer {
    MultiHeadAttention self_attn;
    FeedForward ffn;
    LayerNorm norm1, norm2;

    EncoderLayer(int d_model, int heads, int d_ff)
        : self_attn(d_model, heads), ffn(d_model, d_ff), norm1(d_model), norm2(d_model) {}

    Matrix forward(const Matrix& x) const {
        Matrix n1 = norm1.forward(x);
        Matrix x1 = add(x, self_attn.forward(n1, n1, n1, false));
        Matrix n2 = norm2.forward(x1);
        return add(x1, ffn.forward(n2));
    }
};


// --- Decoder Layer ---
struct DecoderLayer {
    MultiHeadAttention self_attn, cross_attn;
    FeedForward ffn;
    LayerNorm norm1, norm2, norm3;

    DecoderLayer(int d_model, int heads, int d_ff)
        : self_attn(d_model, heads), cross_attn(d_model, heads),
          ffn(d_model, d_ff), norm1(d_model), norm2(d_model), norm3(d_model) {}

    Matrix forward(const Matrix& x, const Matrix& enc_out) const {
        Matrix n1 = norm1.forward(x);
        Matrix x1 = add(x, self_attn.forward(n1, n1, n1, true)); // Causal self-attention

        Matrix n2 = norm2.forward(x1);
        Matrix x2 = add(x1, cross_attn.forward(n2, enc_out, enc_out, false)); // Cross-attention

        Matrix n3 = norm3.forward(x2);
        return add(x2, ffn.forward(n3));
    }
};



// --- Full Encoder-Decoder Transformer ---
class Transformer {
public:
    Embedding src_embed, tgt_embed;
    std::vector<EncoderLayer> encoder_layers;
    std::vector<DecoderLayer> decoder_layers;
    LayerNorm enc_norm, dec_norm;
    Linear lm_head;
    int d_model;

    Transformer(int src_vocab, int tgt_vocab, int dim = 64, int heads = 4, int d_ff = 256, int num_layers = 2)
        : src_embed(src_vocab, dim), tgt_embed(tgt_vocab, dim),
          enc_norm(dim), dec_norm(dim), lm_head(dim, tgt_vocab), d_model(dim) {
        for (int i = 0; i < num_layers; ++i) {
            encoder_layers.emplace_back(dim, heads, d_ff);
            decoder_layers.emplace_back(dim, heads, d_ff);
        }
    }

    Matrix encode(const std::vector<int>& src_tokens) const {
        Matrix x = add(src_embed.forward(src_tokens), positionalEncoding(src_tokens.size(), d_model));
        for (const auto& layer : encoder_layers) x = layer.forward(x);
        return enc_norm.forward(x);
    }

    Matrix decode(const std::vector<int>& tgt_tokens, const Matrix& enc_out) const {
        Matrix x = add(tgt_embed.forward(tgt_tokens), positionalEncoding(tgt_tokens.size(), d_model));
        for (const auto& layer : decoder_layers) x = layer.forward(x, enc_out);
        return lm_head.forward(dec_norm.forward(x)); // Returns logits [tgt_len x tgt_vocab]
    }

    Matrix forward(const std::vector<int>& src_tokens, const std::vector<int>& tgt_tokens) const {
        Matrix enc_out = encode(src_tokens);
        return decode(tgt_tokens, enc_out);
    }
};




// ------- Test Run ---------
int main(int argc, char** argv) {
    int src_vocab = 100, tgt_vocab = 100;
    Transformer model(src_vocab, tgt_vocab, /*d_model=*/64, /*heads=*/4, /*d_ff=*/256, /*layers=*/2);

    std::vector<int> src_tokens = {1, 14, 27, 8, 2};
    std::vector<int> tgt_tokens = {1, 42, 19};

    Matrix logits = model.forward(src_tokens, tgt_tokens);
    softmaxRows(logits); // Convert last-step logits to probabilities

    int last_pos = logits.rows - 1;
    int predicted_token = 0;
    for (int j = 1; j < logits.cols; ++j) {
        if (logits(last_pos, j) > logits(last_pos, predicted_token)) {
            predicted_token = j;
        }
    }

    std::cout << "Logits shape: [" << logits.rows << " x " << logits.cols << "]\n";
    std::cout << "Next predicted token ID: " << predicted_token
              << " (prob: " << logits(last_pos, predicted_token) << ")\n";
    return 0;
}

