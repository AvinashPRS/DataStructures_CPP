// ================================================================================================================
// ----------------------------------------------------------------------------------------------------------------
//                                          DECISION TREES (ID3)
// ----------------------------------------------------------------------------------------------------------------
// ================================================================================================================
// Builds an ID3 decision tree (information gain on Shannon entropy) on the titanic subset
// (pclass, sex, embarked -> survived) and prints it as a nested dictionary.
//
// Usage: ./decision_trees [path/to/titanic-subset.csv]

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

using Row = vector<double>;  // features..., class label last

struct TreeNode {
    bool isLeaf = false;
    double classValue = 0;           // valid when isLeaf
    string featureLabel;             // valid when !isLeaf
    map<double, unique_ptr<TreeNode>> children;
};

class CustomDecisionTree {
public:
    double majorityCnt(const vector<double>& classList) const {
        map<double, int> classCount;
        for (double v : classList) classCount[v]++;
        return max_element(classCount.begin(), classCount.end(),
                           [](auto& a, auto& b) { return a.second < b.second; })
            ->first;
    }

    // entropy of the class label (last column)
    double calcShannonEnt(const vector<Row>& dataSet) const {
        map<double, int> labelCounts;
        for (const auto& r : dataSet) labelCounts[r.back()]++;
        double ent = 0.0;
        for (auto& [label, cnt] : labelCounts) {
            double prob = double(cnt) / dataSet.size();
            ent -= prob * log2(prob);
        }
        return ent;
    }

    // rows where column `axis` == value, with that column removed
    vector<Row> splitDataSet(const vector<Row>& dataSet, int axis, double value) const {
        vector<Row> ret;
        for (const auto& r : dataSet) {
            if (r[axis] == value) {
                Row reduced(r.begin(), r.begin() + axis);
                reduced.insert(reduced.end(), r.begin() + axis + 1, r.end());
                ret.push_back(reduced);
            }
        }
        return ret;
    }

    int chooseBestFeatureToSplit(const vector<Row>& dataSet, const vector<string>& labels) const {
        int numFeatures = dataSet[0].size() - 1;
        double baseEntropy = calcShannonEnt(dataSet);
        double bestInfoGain = -1;
        int bestFeature = 0;
        for (int i = 0; i < numFeatures; ++i) {
            set<double> uniqueVals;
            for (const auto& r : dataSet) uniqueVals.insert(r[i]);
            double newEntropy = 0.0;
            for (double v : uniqueVals) {
                auto sub = splitDataSet(dataSet, i, v);
                double prob = double(sub.size()) / dataSet.size();
                newEntropy += prob * calcShannonEnt(sub);
            }
            double infoGain = baseEntropy - newEntropy;
            cout << infoGain << " " << bestInfoGain << "\n";
            if (infoGain > bestInfoGain) {
                bestInfoGain = infoGain;
                bestFeature = i;
            }
        }
        cout << "the best feature to split is " << labels[bestFeature] << "\n";
        return bestFeature;
    }

    unique_ptr<TreeNode> createTree(const vector<Row>& dataSet, vector<string> labels) const {
        if (dataSet.empty()) return nullptr;

        vector<double> classList;
        for (const auto& r : dataSet) classList.push_back(r.back());

        auto node = make_unique<TreeNode>();
        if (count(classList.begin(), classList.end(), classList[0]) == (long)classList.size()) {
            node->isLeaf = true;
            node->classValue = classList[0];
            return node;
        }
        if (dataSet[0].size() == 1) {  // no features left
            node->isLeaf = true;
            node->classValue = majorityCnt(classList);
            return node;
        }

        int bestFeat = chooseBestFeatureToSplit(dataSet, labels);
        node->featureLabel = labels[bestFeat];
        labels.erase(labels.begin() + bestFeat);

        set<double> uniqueVals;
        for (const auto& r : dataSet) uniqueVals.insert(r[bestFeat]);
        for (double v : uniqueVals) {
            node->children[v] = createTree(splitDataSet(dataSet, bestFeat, v), labels);
        }
        return node;
    }

    void print(const TreeNode* node) const {
        if (!node) {
            cout << "None";
            return;
        }
        if (node->isLeaf) {
            cout << node->classValue;
            return;
        }
        cout << "{'" << node->featureLabel << "': {";
        bool first = true;
        for (auto& [v, child] : node->children) {
            cout << (first ? "" : ", ") << v << ": ";
            print(child.get());
            first = false;
        }
        cout << "}}";
    }
};

// sex: male=0, female=1 ; embarked: S=0, C=1, Q=2, missing=1
double encode(const string& s) {
    static const map<string, double> m = {{"male", 0}, {"female", 1}, {"S", 0}, {"C", 1}, {"Q", 2}, {"", 1}};
    auto it = m.find(s);
    return it != m.end() ? it->second : stod(s);
}

int main(int argc, char* argv[]) {
    string path = argc > 1 ? argv[1] : "../python/data/titanic-subset.csv";
    ifstream in(path);
    if (!in) {
        cerr << "Cannot open " << path << "\n";
        return 1;
    }
    string line;
    getline(in, line);  // header
    vector<Row> dataset;
    while (getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        stringstream ss(line);
        string cell;
        Row r;
        while (getline(ss, cell, ',')) r.push_back(encode(cell));
        if (line.back() == ',') r.push_back(encode(""));
        dataset.push_back(r);
    }
    vector<string> labels = {"pclass", "sex", "embarked", "survived"};

    mt19937 rng(random_device{}());
    shuffle(dataset.begin(), dataset.end(), rng);

    CustomDecisionTree tree;
    auto root = tree.createTree(dataset, labels);
    tree.print(root.get());
    cout << "\n";
    return 0;
}
