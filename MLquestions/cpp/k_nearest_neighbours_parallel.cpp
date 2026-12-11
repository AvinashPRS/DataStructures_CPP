// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                  K NEAREST NEIGHBOURS - IN PARALLEL
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// Same KNN as k_nearest_neighbours.cpp, but the test points are classified by a pool of 8 std::threads
// (the Python version uses multiprocessing.Pool(8).starmap). 10% of the data is held out for testing.
//
// Build: g++ -std=c++17 -O2 -pthread k_nearest_neighbours_parallel.cpp -o k_nearest_neighbours_parallel
// Usage: ./k_nearest_neighbours_parallel [path/to/chronic_kidney_disease.csv]

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace std;

using Features = vector<double>;
using DataSet = map<int, vector<Features>>;  // class -> feature vectors

class CustomKNN {
public:
    int accuratePredictions = 0;
    int totalPredictions = 0;
    double accuracy = 0.0;

    int predict(const DataSet& trainingData, const Features& toPredict, int k = 3) const {
        if ((int)trainingData.size() >= k) {
            cout << "K cannot be smaller than the total voting groups(ie. number of training data points)\n";
            return -1;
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

        vector<pair<int, int>> votes;  // group, count (first-seen order)
        for (int i = 0; i < k; ++i) {
            int g = distributions[i].second;
            auto it = find_if(votes.begin(), votes.end(), [g](auto& v) { return v.first == g; });
            if (it == votes.end()) votes.push_back({g, 1});
            else it->second++;
        }
        return max_element(votes.begin(), votes.end(), [](auto& a, auto& b) { return a.second < b.second; })->first;
    }

    void test(const DataSet& testSet, const DataSet& trainingSet, unsigned nThreads = 8) {
        // flatten the work: (true class, features)
        vector<pair<int, const Features*>> jobs;
        for (const auto& [group, rows] : testSet)
            for (const auto& f : rows) jobs.push_back({group, &f});

        vector<int> predictions(jobs.size());
        atomic<size_t> next{0};

        // 'Parallelization' happens here: each worker pulls the next unclassified test point
        vector<thread> pool;
        for (unsigned t = 0; t < nThreads; ++t) {
            pool.emplace_back([&] {
                for (size_t i; (i = next++) < jobs.size();) predictions[i] = predict(trainingSet, *jobs[i].second, 3);
            });
        }
        for (auto& th : pool) th.join();

        for (size_t i = 0; i < jobs.size(); ++i) {
            ++totalPredictions;
            if (predictions[i] == jobs[i].first) ++accuratePredictions;
        }
        accuracy = 100.0 * accuratePredictions / totalPredictions;
        cout << "\nAcurracy : " << accuracy << "%\n";
    }
};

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

    // 10% of the available data will be used for testing
    const double testSize = 0.1;
    size_t nTest = size_t(testSize * dataset.size());

    DataSet trainingSet = {{2, {}}, {4, {}}};
    DataSet testSet = {{2, {}}, {4, {}}};
    for (size_t i = 0; i < dataset.size(); ++i) {
        const auto& rec = dataset[i];
        Features f(rec.begin(), rec.end() - 1);
        (i < dataset.size() - nTest ? trainingSet : testSet)[int(rec.back())].push_back(f);
    }

    auto s = chrono::steady_clock::now();
    CustomKNN knn;
    knn.test(testSet, trainingSet);
    auto e = chrono::steady_clock::now();
    cout << "Exec Time: " << chrono::duration<double>(e - s).count() << "\n";
    return 0;
}
