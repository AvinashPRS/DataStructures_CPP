// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                          LOGISTIC REGRESSION
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// Regularized logistic regression trained with batch gradient descent on the Stanford ML course
// dataset (featureOne, featureTwo, label). A bias column is prepended to X; theta[0] is not regularized.
//
// The Python version does not run as written (sigmoid_function lacks `self`, theta update overwrites
// theta with the gradient, uses a removed sklearn module). This version implements what it intends.
//
// Usage: ./logistic_regression [path/to/logistic_regression_data.txt]

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

using Matrix = vector<vector<double>>;

class CustomLogisticRegression {
public:
    double tolerance;
    vector<double> cost;
    double alpha = 0.1;
    double lambd = 0.25;
    int iter = 2500;
    Matrix x;           // m x n (first column = 1)
    vector<double> y;   // m
    vector<double> theta;

    CustomLogisticRegression(Matrix x, vector<double> y, double tolerance = 0.00001)
        : tolerance(tolerance), x(move(x)), y(move(y)) {
        mt19937 rng(0);
        uniform_real_distribution<double> u(0.0, 1.0);
        theta.resize(this->x[0].size());
        for (auto& t : theta) t = u(rng);
    }

    static double sigmoid(double z) { return 1.0 / (1.0 + exp(-z)); }

    double hypothesis(const vector<double>& row) const {
        double z = 0;
        for (size_t j = 0; j < row.size(); ++j) z += row[j] * theta[j];
        return sigmoid(z);
    }

    // J = 1/m * sum(-y log h - (1-y) log(1-h)) + lambda/(2m) * sum(theta[1:]^2)
    double costFn() const {
        size_t m = x.size();
        double J = 0;
        for (size_t i = 0; i < m; ++i) {
            double h = min(max(hypothesis(x[i]), 1e-15), 1 - 1e-15);
            J += -y[i] * log(h) - (1.0 - y[i]) * log(1.0 - h);
        }
        double reg = 0;
        for (size_t j = 1; j < theta.size(); ++j) reg += theta[j] * theta[j];
        return J / m + lambd / (2.0 * m) * reg;
    }

    vector<double> gradients() const {
        size_t m = x.size(), n = theta.size();
        vector<double> g(n, 0.0);
        for (size_t i = 0; i < m; ++i) {
            double err = hypothesis(x[i]) - y[i];
            for (size_t j = 0; j < n; ++j) g[j] += x[i][j] * err;
        }
        for (size_t j = 0; j < n; ++j) {
            g[j] /= m;
            if (j > 0) g[j] += lambd / m * theta[j];  // do not regularize the bias
        }
        return g;
    }

    // batch gradient descent
    void descent() {
        for (int i = 0; i < iter; ++i) {
            cost.push_back(costFn());
            auto g = gradients();
            for (size_t j = 0; j < theta.size(); ++j) theta[j] -= alpha * g[j];
            if (i > 0 && fabs(cost[i - 1] - cost[i]) < tolerance) break;
        }
    }

    int predict(const vector<double>& row) const { return hypothesis(row) >= 0.5 ? 1 : 0; }

    double accuracy(const Matrix& xs, const vector<double>& ys) const {
        int ok = 0;
        for (size_t i = 0; i < xs.size(); ++i) ok += predict(xs[i]) == int(ys[i]);
        return 100.0 * ok / xs.size();
    }
};

int main(int argc, char* argv[]) {
    string path = argc > 1 ? argv[1] : "../python/data/logistic_regression_data.txt";
    ifstream in(path);
    if (!in) {
        cerr << "Cannot open " << path << "\n";
        return 1;
    }
    Matrix X;
    vector<double> Y;
    string line;
    while (getline(in, line)) {
        if (line.empty() || line == "\r") continue;
        stringstream ss(line);
        string a, b, c;
        getline(ss, a, ',');
        getline(ss, b, ',');
        getline(ss, c, ',');
        X.push_back({1.0, stod(a), stod(b)});
        Y.push_back(stod(c));
    }

    // shuffle and split: 10% test (random_state = 0)
    vector<size_t> idx(X.size());
    for (size_t i = 0; i < idx.size(); ++i) idx[i] = i;
    mt19937 rng(0);
    shuffle(idx.begin(), idx.end(), rng);
    size_t nTest = max<size_t>(1, X.size() / 10);
    Matrix xTrain, xTest;
    vector<double> yTrain, yTest;
    for (size_t k = 0; k < idx.size(); ++k) {
        if (k < nTest) {
            xTest.push_back(X[idx[k]]);
            yTest.push_back(Y[idx[k]]);
        } else {
            xTrain.push_back(X[idx[k]]);
            yTrain.push_back(Y[idx[k]]);
        }
    }

    CustomLogisticRegression glm(xTrain, yTrain);
    glm.descent();

    cout << "Iterations run: " << glm.cost.size() << "\n";
    cout << "Initial cost: " << glm.cost.front() << "  Final cost: " << glm.cost.back() << "\n";
    cout << "Theta: [";
    for (size_t j = 0; j < glm.theta.size(); ++j) cout << (j ? ", " : "") << glm.theta[j];
    cout << "]\n";
    cout << "Train accuracy: " << glm.accuracy(xTrain, yTrain) << "%\n";
    cout << "Test accuracy:  " << glm.accuracy(xTest, yTest) << "%\n";
    return 0;
}
