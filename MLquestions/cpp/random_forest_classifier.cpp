// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                      RANDOM FOREST CLASSIFIER
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// The Python version uses sklearn's RandomForestClassifier on a remote CSV (BRFSS health data).
// This is a from-scratch random forest (bootstrap samples + CART trees with Gini impurity,
// sqrt(n_features) candidate features per split, fully grown trees) that follows the same steps:
//   - stratified 70/30 train/test split (seed 50)
//   - missing values imputed with the column mean
//   - 100 trees, report average node count and max depth
//   - recall / precision / ROC AUC against an "always predict 1" baseline, for test and train
//   - confusion matrix (instead of ROC / confusion matrix plots)
//
// Default data: chronic_kidney_disease.csv, label 1 = notckd ("Good Health"), 0 = ckd ("Poor Health").
// Any CSV whose last column is the 0/1 label also works; '?' or empty cells are treated as missing.
//
// Build: g++ -std=c++17 -O2 -pthread random_forest_classifier.cpp -o random_forest_classifier
// Usage: ./random_forest_classifier [path/to/data.csv]

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace std;

const unsigned RSEED = 50;

using Row = vector<double>;

struct TreeNode {
    int feature = -1;          // -1 => leaf
    double threshold = 0;
    double prob = 0;           // P(label == 1) at this node
    unique_ptr<TreeNode> left, right;
};

class DecisionTree {
    unique_ptr<TreeNode> root;
    int maxFeatures;
    mt19937 rng;

    static double gini(int pos, int n) {
        if (n == 0) return 0;
        double p = double(pos) / n;
        return 1 - p * p - (1 - p) * (1 - p);
    }

    unique_ptr<TreeNode> build(const vector<Row>& X, const vector<int>& y, vector<int>& idx, int depth) {
        auto node = make_unique<TreeNode>();
        int n = idx.size(), pos = 0;
        for (int i : idx) pos += y[i];
        node->prob = double(pos) / n;
        ++nodeCount;
        maxDepth = max(maxDepth, depth);
        if (pos == 0 || pos == n) return node;  // pure

        int nFeat = X[0].size();
        vector<int> feats(nFeat);
        iota(feats.begin(), feats.end(), 0);
        shuffle(feats.begin(), feats.end(), rng);

        double bestImp = gini(pos, n);
        int bestFeat = -1;
        double bestThr = 0;
        vector<pair<double, int>> vals(n);
        // like sklearn, keep looking past max_features if no valid split has been found yet
        for (int k = 0; k < nFeat && (k < maxFeatures || bestFeat == -1); ++k) {
            int f = feats[k];
            for (int i = 0; i < n; ++i) vals[i] = {X[idx[i]][f], y[idx[i]]};
            sort(vals.begin(), vals.end());
            int leftPos = 0;
            for (int i = 0; i < n - 1; ++i) {
                leftPos += vals[i].second;
                if (vals[i].first == vals[i + 1].first) continue;
                int ln = i + 1, rn = n - ln;
                double imp = (ln * gini(leftPos, ln) + rn * gini(pos - leftPos, rn)) / n;
                if (imp < bestImp - 1e-12) {
                    bestImp = imp;
                    bestFeat = f;
                    bestThr = (vals[i].first + vals[i + 1].first) / 2;
                }
            }
        }
        if (bestFeat == -1) return node;

        vector<int> li, ri;
        for (int i : idx) (X[i][bestFeat] <= bestThr ? li : ri).push_back(i);
        node->feature = bestFeat;
        node->threshold = bestThr;
        node->left = build(X, y, li, depth + 1);
        node->right = build(X, y, ri, depth + 1);
        return node;
    }

public:
    int nodeCount = 0;
    int maxDepth = 0;

    DecisionTree(int maxFeatures, unsigned seed) : maxFeatures(maxFeatures), rng(seed) {}

    void fit(const vector<Row>& X, const vector<int>& y, vector<int> sampleIdx) {
        root = build(X, y, sampleIdx, 0);
    }

    double predictProba(const Row& x) const {
        const TreeNode* n = root.get();
        while (n->feature != -1) n = x[n->feature] <= n->threshold ? n->left.get() : n->right.get();
        return n->prob;
    }
};

class RandomForestClassifier {
    int nEstimators;
    unsigned seed;

public:
    vector<DecisionTree> estimators;

    RandomForestClassifier(int nEstimators, unsigned seed) : nEstimators(nEstimators), seed(seed) {}

    void fit(const vector<Row>& X, const vector<int>& y) {
        int n = X.size();
        int maxFeatures = max(1, int(sqrt(double(X[0].size()))));
        estimators.clear();
        for (int t = 0; t < nEstimators; ++t) estimators.emplace_back(maxFeatures, seed + t * 7919);

        // n_jobs = -1: train the trees on all hardware threads
        unsigned nThreads = max(1u, thread::hardware_concurrency());
        vector<thread> pool;
        for (unsigned w = 0; w < nThreads; ++w) {
            pool.emplace_back([&, w] {
                for (int t = w; t < nEstimators; t += nThreads) {
                    mt19937 rng(seed * 1000003u + t);
                    uniform_int_distribution<int> pick(0, n - 1);
                    vector<int> bootstrap(n);
                    for (auto& i : bootstrap) i = pick(rng);
                    estimators[t].fit(X, y, bootstrap);
                }
            });
        }
        for (auto& th : pool) th.join();
    }

    double predictProba(const Row& x) const {
        double s = 0;
        for (auto& t : estimators) s += t.predictProba(x);
        return s / estimators.size();
    }

    int predict(const Row& x) const { return predictProba(x) > 0.5 ? 1 : 0; }
};

// ---------------------------------------------------------------- metrics

double recallScore(const vector<int>& yTrue, const vector<int>& yPred) {
    int tp = 0, fn = 0;
    for (size_t i = 0; i < yTrue.size(); ++i)
        if (yTrue[i] == 1) (yPred[i] == 1 ? tp : fn)++;
    return tp + fn ? double(tp) / (tp + fn) : 0;
}

double precisionScore(const vector<int>& yTrue, const vector<int>& yPred) {
    int tp = 0, fp = 0;
    for (size_t i = 0; i < yTrue.size(); ++i)
        if (yPred[i] == 1) (yTrue[i] == 1 ? tp : fp)++;
    return tp + fp ? double(tp) / (tp + fp) : 0;
}

// probability that a random positive is scored above a random negative (ties count 1/2)
double rocAucScore(const vector<int>& yTrue, const vector<double>& scores) {
    vector<size_t> order(yTrue.size());
    iota(order.begin(), order.end(), 0);
    sort(order.begin(), order.end(), [&](size_t a, size_t b) { return scores[a] < scores[b]; });
    double rankSumPos = 0;
    long nPos = 0, nNeg = 0;
    for (size_t i = 0; i < order.size();) {
        size_t j = i;
        while (j < order.size() && scores[order[j]] == scores[order[i]]) ++j;
        double avgRank = (i + 1 + j) / 2.0;  // 1-based average rank of the tie group
        for (size_t k = i; k < j; ++k)
            if (yTrue[order[k]] == 1) rankSumPos += avgRank;
        i = j;
    }
    for (int v : yTrue) (v == 1 ? nPos : nNeg)++;
    if (!nPos || !nNeg) return 0.5;
    return (rankSumPos - nPos * (nPos + 1) / 2.0) / (double(nPos) * nNeg);
}

void evaluateModel(const vector<int>& testLabels, const vector<int>& predictions, const vector<double>& probs,
                   const vector<int>& trainLabels, const vector<int>& trainPredictions,
                   const vector<double>& trainProbs) {
    vector<int> ones(testLabels.size(), 1);
    map<string, double> baseline = {{"recall", recallScore(testLabels, ones)},
                                    {"precision", precisionScore(testLabels, ones)},
                                    {"roc", 0.5}};
    map<string, double> results = {{"recall", recallScore(testLabels, predictions)},
                                   {"precision", precisionScore(testLabels, predictions)},
                                   {"roc", rocAucScore(testLabels, probs)}};
    map<string, double> trainResults = {{"recall", recallScore(trainLabels, trainPredictions)},
                                        {"precision", precisionScore(trainLabels, trainPredictions)},
                                        {"roc", rocAucScore(trainLabels, trainProbs)}};

    cout << fixed << setprecision(2);
    for (string metric : {"recall", "precision", "roc"}) {
        string name = metric;
        name[0] = toupper(name[0]);
        cout << name << " Baseline: " << baseline[metric] << " Test: " << results[metric]
             << " Train: " << trainResults[metric] << "\n";
    }
}

void printConfusionMatrix(const vector<int>& yTrue, const vector<int>& yPred, const vector<string>& classes) {
    int cm[2][2] = {{0, 0}, {0, 0}};
    for (size_t i = 0; i < yTrue.size(); ++i) cm[yTrue[i]][yPred[i]]++;
    cout << "\nConfusion matrix, without normalization (rows = true, cols = predicted)\n";
    cout << setw(14) << "" << setw(14) << classes[0] << setw(14) << classes[1] << "\n";
    for (int i = 0; i < 2; ++i) cout << setw(14) << classes[i] << setw(14) << cm[i][0] << setw(14) << cm[i][1] << "\n";
}

// ---------------------------------------------------------------- data

double parseCell(const string& s) {
    static const map<string, double> m = {{"yes", 1},    {"no", 0},       {"present", 1}, {"notpresent", 0},
                                          {"normal", 1}, {"abnormal", 0}, {"good", 1},    {"poor", 0},
                                          {"ckd", 0},    {"notckd", 1}};
    if (s.empty() || s == "?") return NAN;
    auto it = m.find(s);
    return it != m.end() ? it->second : stod(s);
}

int main(int argc, char* argv[]) {
    string path = argc > 1 ? argv[1] : "../python/data/chronic_kidney_disease.csv";
    ifstream in(path);
    if (!in) {
        cerr << "Cannot open " << path << "\n";
        return 1;
    }

    vector<Row> X;
    vector<int> labels;
    string line;
    getline(in, line);  // header
    while (getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        stringstream ss(line);
        string cell;
        Row r;
        while (getline(ss, cell, ',')) r.push_back(parseCell(cell));
        labels.push_back(int(r.back()));  // extract the labels
        r.pop_back();
        X.push_back(r);
    }

    // stratified 70/30 split
    mt19937 rng(RSEED);
    vector<int> pos, neg;
    for (int i = 0; i < (int)labels.size(); ++i) (labels[i] ? pos : neg).push_back(i);
    shuffle(pos.begin(), pos.end(), rng);
    shuffle(neg.begin(), neg.end(), rng);
    vector<int> trainIdx, testIdx;
    for (auto* group : {&pos, &neg}) {
        size_t nTest = size_t(round(group->size() * 0.3));
        for (size_t i = 0; i < group->size(); ++i) ((i < nTest) ? testIdx : trainIdx).push_back((*group)[i]);
    }

    vector<Row> train, test;
    vector<int> trainLabels, testLabels;
    for (int i : trainIdx) train.push_back(X[i]), trainLabels.push_back(labels[i]);
    for (int i : testIdx) test.push_back(X[i]), testLabels.push_back(labels[i]);

    // imputation of missing values with each set's own column mean
    auto impute = [](vector<Row>& d) {
        for (size_t c = 0; c < d[0].size(); ++c) {
            double s = 0;
            int n = 0;
            for (auto& r : d)
                if (!isnan(r[c])) s += r[c], ++n;
            double mean = n ? s / n : 0;
            for (auto& r : d)
                if (isnan(r[c])) r[c] = mean;
        }
    };
    impute(train);
    impute(test);

    // create the model with 100 trees and fit on training data
    RandomForestClassifier model(100, RSEED);
    model.fit(train, trainLabels);

    double nodes = 0, depths = 0;
    for (auto& t : model.estimators) nodes += t.nodeCount, depths += t.maxDepth;
    cout << "Average number of nodes " << int(nodes / model.estimators.size()) << "\n";
    cout << "Average maximum depth " << int(depths / model.estimators.size()) << "\n";

    vector<int> trainPred, testPred;
    vector<double> trainProbs, testProbs;
    for (auto& r : train) trainProbs.push_back(model.predictProba(r)), trainPred.push_back(model.predict(r));
    for (auto& r : test) testProbs.push_back(model.predictProba(r)), testPred.push_back(model.predict(r));

    evaluateModel(testLabels, testPred, testProbs, trainLabels, trainPred, trainProbs);
    printConfusionMatrix(testLabels, testPred, {"Poor Health", "Good Health"});
    return 0;
}
