// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                          SUPPORT VECTOR MACHINE
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// Linear hard-margin SVM found by brute-force search (same approach as the Python version):
// for decreasing step sizes, walk W = (w, w, w, w) down from a large value, try every sign
// combination of W and a range of b, and keep the (W, b) with the smallest |W| that satisfies
// yi * (xi . W + b) >= 1 for every training point.
// Data: iris setosa (-1) vs versicolor (+1), 4 features, 20% held out for testing.
//
// Usage: ./support_vector_machine [path/to/iris.csv]

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

using Vec = array<double, 4>;
using DataSet = map<int, vector<Vec>>;  // class (-1 / 1) -> feature vectors

double dot(const Vec& a, const Vec& b) {
    double s = 0;
    for (int i = 0; i < 4; ++i) s += a[i] * b[i];
    return s;
}

double norm(const Vec& a) { return sqrt(dot(a, a)); }

class CustomSVM {
public:
    Vec W{};
    double b = 0;
    double maxAttr = 0, minAttr = 0;
    int accuratePredictions = 0, totalPredictions = 0;
    double accuracy = 0;

    void fit(const DataSet& dataset) {
        // |W| -> (W, b)
        map<double, pair<Vec, double>> options;

        maxAttr = -INFINITY;
        minAttr = INFINITY;
        for (auto& [yi, rows] : dataset)
            for (auto& r : rows)
                for (double f : r) {
                    maxAttr = max(maxAttr, f);
                    minAttr = min(minAttr, f);
                }

        vector<double> stepSizes = {maxAttr * 0.1, maxAttr * 0.01, maxAttr * 0.005};
        double latestOptimum = 10 * maxAttr;
        const double bRange = 5, bMultiple = 5;

        // all 16 sign combinations
        vector<Vec> trans;
        for (int m = 15; m >= 0; --m) {
            Vec t;
            for (int i = 0; i < 4; ++i) t[i] = (m >> (3 - i)) & 1 ? 1 : -1;
            trans.push_back(t);
        }

        for (double step : stepSizes) {
            Vec w = {latestOptimum, latestOptimum, latestOptimum, latestOptimum};
            bool optimized = false;

            while (!optimized) {
                for (double bb = -maxAttr * bRange; bb < maxAttr * bRange; bb += step * bMultiple) {
                    for (const auto& t : trans) {
                        Vec wt;
                        for (int i = 0; i < 4; ++i) wt[i] = w[i] * t[i];
                        bool found = true;
                        for (auto& [yi, rows] : dataset) {
                            for (auto& xi : rows)
                                if (!(yi * (dot(xi, wt) + bb) >= 1)) {
                                    found = false;
                                    break;
                                }
                            if (!found) break;
                        }
                        if (found) options[norm(wt)] = {wt, bb};
                    }
                }
                if (w[0] < 0) optimized = true;
                else
                    for (auto& v : w) v -= step;
            }

            if (options.empty()) {
                cerr << "No separating hyperplane found\n";
                return;
            }
            auto& best = options.begin()->second;  // smallest |W|
            W = best.first;
            b = best.second;
            latestOptimum = W[0] + step * 2;
        }
    }

    int predict(const Vec& attrs) const {
        double v = dot(attrs, W) + b;
        return (v > 0) - (v < 0);  // sign
    }

    void test(const DataSet& testSet) {
        accuratePredictions = totalPredictions = 0;
        for (auto& [group, rows] : testSet)
            for (auto& data : rows) {
                if (predict(data) == group) ++accuratePredictions;
                ++totalPredictions;
            }
        accuracy = 100.0 * accuratePredictions / totalPredictions;
        cout << "\nAcurracy : " << accuracy << "%\n";
    }
};

int main(int argc, char* argv[]) {
    string path = argc > 1 ? argv[1] : "../python/data/iris.csv";
    ifstream in(path);
    if (!in) {
        cerr << "Cannot open " << path << "\n";
        return 1;
    }

    vector<pair<Vec, int>> dataset;
    string line;
    while (getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        stringstream ss(line);
        string cell;
        Vec v;
        for (int i = 0; i < 4; ++i) {
            getline(ss, cell, ',');
            v[i] = stod(cell);
        }
        getline(ss, cell, ',');
        int cls;
        if (cell == "Iris-setosa") cls = -1;
        else if (cell == "Iris-versicolor") cls = 1;
        else continue;
        dataset.push_back({v, cls});
    }

    mt19937 rng(random_device{}());
    shuffle(dataset.begin(), dataset.end(), rng);

    // 20% of the available data will be used for testing
    const double testSize = 0.20;
    size_t nTest = size_t(testSize * dataset.size());
    DataSet trainingSet = {{-1, {}}, {1, {}}}, testSet = {{-1, {}}, {1, {}}};
    for (size_t i = 0; i < dataset.size(); ++i)
        (i < dataset.size() - nTest ? trainingSet : testSet)[dataset[i].second].push_back(dataset[i].first);

    CustomSVM svm;
    svm.fit(trainingSet);
    cout << "W = [" << svm.W[0] << ", " << svm.W[1] << ", " << svm.W[2] << ", " << svm.W[3] << "], b = " << svm.b
         << "\n";
    svm.test(testSet);
    return 0;
}
