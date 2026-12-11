// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                          K NEAREST NEIGHBOURS
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// KNN classifier on the UCI chronic kidney disease dataset (class 2 = notckd, 4 = ckd).
// 20% of the shuffled data is held out for testing.
//
// Usage: ./k_nearest_neighbours [path/to/chronic_kidney_disease.csv]

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

using Features = vector<double>;
using DataSet = map<int, vector<Features>>;  // class -> feature vectors

class CustomKNN {
public:
    int accuratePredictions = 0;
    int totalPredictions = 0;
    double accuracy = 0.0;

    // returns {predicted class, confidence}
    pair<int, double> predict(const DataSet& trainingData, const Features& toPredict, int k = 3) const {
        if ((int)trainingData.size() >= k) {
            cout << "K cannot be smaller than the total voting groups(ie. number of training data points)\n";
            return {-1, 0.0};
        }

        vector<pair<double, int>> distributions;
        for (const auto& [group, rows] : trainingData) {
            for (const auto& features : rows) {
                double d = 0;
                for (size_t i = 0; i < features.size(); ++i) d += pow(features[i] - toPredict[i], 2);
                distributions.push_back({sqrt(d), group});
            }
        }
        partial_sort(distributions.begin(), distributions.begin() + k, distributions.end());

        // majority vote among the k nearest (ties -> first seen, like Counter.most_common)
        vector<pair<int, int>> votes;  // group, count (in first-seen order)
        for (int i = 0; i < k; ++i) {
            int g = distributions[i].second;
            auto it = find_if(votes.begin(), votes.end(), [g](auto& v) { return v.first == g; });
            if (it == votes.end()) votes.push_back({g, 1});
            else it->second++;
        }
        auto best = max_element(votes.begin(), votes.end(), [](auto& a, auto& b) { return a.second < b.second; });
        return {best->first, double(best->second) / k};
    }

    void test(const DataSet& testSet, const DataSet& trainingSet) {
        for (const auto& [group, rows] : testSet) {
            for (const auto& data : rows) {
                auto [predictedClass, confidence] = predict(trainingSet, data, 3);
                if (predictedClass == group) {
                    ++accuratePredictions;
                } else {
                    cout << "Wrong classification with confidence " << confidence * 100 << " and class "
                         << predictedClass << "\n";
                }
                ++totalPredictions;
            }
        }
        accuracy = 100.0 * accuratePredictions / totalPredictions;
        cout << "\nAcurracy : " << accuracy << "%\n";
    }
};

// '?' -> -999999, yes/notpresent/abnormal/poor/ckd -> 4, no/present/normal/good/notckd -> 2
double modData(const string& s) {
    static const map<string, double> m = {
        {"?", -999999}, {"yes", 4},    {"no", 2},   {"notpresent", 4}, {"present", 2},
        {"abnormal", 4}, {"normal", 2}, {"poor", 4}, {"good", 2},       {"ckd", 4}, {"notckd", 2}};
    auto it = m.find(s);
    return it != m.end() ? it->second : stod(s);
}

vector<vector<double>> loadDataset(const string& path) {
    ifstream in(path);
    if (!in) {
        cerr << "Cannot open " << path << "\n";
        exit(1);
    }
    vector<vector<double>> dataset;
    string line;
    getline(in, line);  // header
    while (getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        stringstream ss(line);
        string cell;
        vector<double> row;
        while (getline(ss, cell, ',')) row.push_back(modData(cell));
        dataset.push_back(row);
    }
    return dataset;
}

int main(int argc, char* argv[]) {
    string path = argc > 1 ? argv[1] : "../python/data/chronic_kidney_disease.csv";
    auto dataset = loadDataset(path);

    mt19937 rng(random_device{}());
    shuffle(dataset.begin(), dataset.end(), rng);

    // 20% of the available data will be used for testing
    const double testSize = 0.2;
    size_t nTest = size_t(testSize * dataset.size());

    DataSet trainingSet = {{2, {}}, {4, {}}};
    DataSet testSet = {{2, {}}, {4, {}}};

    for (size_t i = 0; i < dataset.size(); ++i) {
        const auto& rec = dataset[i];
        Features f(rec.begin(), rec.end() - 1);  // all elements except the class
        int cls = int(rec.back());
        (i < dataset.size() - nTest ? trainingSet : testSet)[cls].push_back(f);
    }

    auto s = chrono::steady_clock::now();
    CustomKNN knn;
    knn.test(testSet, trainingSet);
    auto e = chrono::steady_clock::now();
    cout << "Exec Time: " << chrono::duration<double>(e - s).count() << "\n";
    return 0;
}
